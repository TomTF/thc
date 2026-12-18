# ESP32-THC firmware

Torch height controller for a plasma CNC — Hypertherm Powermax 45 SYNC + FluidNC (Corgi).
Matches the **THC board Rev A** (`../pcb/`).

## Build & flash

```bash
# PlatformIO (VS Code extension or CLI)
pio run                 # compile
pio run -t upload       # flash to the ESP32 DevKit
pio device monitor      # status output (115200 baud)
```

## Files

| File | Content |
|---|---|
| `include/thc_config.h` | **Pinout** (board Rev A), polarity, control frequencies |
| `include/thc_settings.h` | Runtime parameters (stored in NVS) |
| `src/step_engine.cpp` | 40 kHz step generator (ISR, Q28 fixed point), PCNT step counting Z/X/Y, mux changeover |
| `src/arc_sensor.cpp` | ADS1115 on its own I2C bus (Wire1), error detection, filter |
| `src/thc_controller.cpp` | State machine, P controller, anti-dive, corner lock, offset removal |
| `src/ui.cpp` | OLED + rotary encoder (GPIO interrupt), settings menu |
| `src/ui_draw.cpp` | Screen layout (main screen, menu, splash screen), without hardware access |
| `src/main.cpp` | Setup, tasks, task watchdog |
| `src/net.cpp` | Wi-Fi, mDNS `thc-plasma.local`, WebSocket (port 81) for Kerf |
| `src/remote.cpp` | Protocol for Kerf: status as JSON, settings validation (without hardware access, checked in the PC test) |
| `test_host/` | PC simulation test and test of the remote access protocol (see below) |

## Pinout (board Rev A)

| GPIO | Function | Note |
|---|---|---|
| 21 / 22 | I2C bus 0: OLED | via control panel connector J5 |
| 18 / 19 | I2C bus 1: ADS1115 behind ISO1540 | separate bus, control loop only |
| 32 / 33 / 25 | Encoder A / B / button | 10k pullups R32–R34 on the board; 10 nF optional on the control panel adapter (see `../CONTROL_PANEL.md`) |
| 26 | THC enable (opto) | active low |
| 27 | Arc OK (opto) | active low |
| 36 / 39 | Z-STEP / Z-DIR from FluidNC | 10k/20k divider, PCNT unit 0 |
| 34 / 35 | X-STEP / Y-STEP from FluidNC | 10k/20k divider, PCNT unit 1/2 (corner lock) |
| 16 / 17 | Z-STEP / Z-DIR from the THC | to mux input B |
| 4 | Mux SELECT | 10k pulldown (default FluidNC) |
| 13 | Mux read-back | actual SELECT level |
| 2 | Status LED | onboard |

## Wi-Fi and Kerf (concept stage 2)

- **Split:** control loop and step timer on **core 1**, Wi-Fi stack and net task on **core 0**.
  Without Wi-Fi credentials, Wi-Fi stays off and the THC behaves as before.
- **Setup** via the serial console (115200 baud, line ending LF):
  `wifi <name> <password>` (name with spaces in quotes), `wifi aus` ("aus" = off), `wifi` shows the status.
  The THC saves and restarts, but only in state AUS (off).
- **Interface:** `ws://thc-plasma.local:81/`, text messages with flat JSON (details in `include/remote.h`):
  - Status 10× per second: state, hold reason, voltage, target, offset, EN/ARC, ADC/mux error, RSSI.
  - `{"cmd":"get","id":1}` returns the settings.
  - `{"cmd":"set","id":2,"targetVolts":128.5}` sets values.
- **Rules for setting values:**
  - Values are only accepted in state **AUS** (off) and with the menu closed; otherwise an error response comes back.
  - All or nothing: if one value is invalid, none is applied.
  - As with the menu, saving only happens in state AUS (off).
- **Adjustable over the network** are only process values: target, deadband, gain, Vmax, pierce time, max. up/down,
  anti-dive, corner. Calibration (steps/mm, voltage scale, acceleration) stays on the knob.
- **Still to be checked on the device:**
  - Does the step timer on core 1 run without dropouts while Wi-Fi is active?
  - Does Wi-Fi have reception while the plasma is running? If not: ESP32 board with external antenna (WROOM-32U)
    in the same 30-pin layout.

## State machine

The state names are the German texts shown on the OLED: AUS = off, WARTE ARC = wait for arc, AKTIV = active,
RUECKZUG = retract; hold reasons: EN = enable, DIVE = anti-dive, ECKE = corner, SPG = voltage, ADC = measurement error.

```
AUS (Mux=FluidNC) --Enable--> WARTE ARC --Arc-OK--> PIERCE --Delay + Z idle--> AKTIV (Mux=THC)
AKTIV <-> HOLD   (reason: EN = M63 during the cut, DIVE, ECKE, SPG, ADC)
AKTIV/HOLD --arc off--> RUECKZUG --Offset 0 + Z idle--> AUS / WARTE ARC
RUECKZUG --Enable + Arc (new cut)--> PIERCE (Mux stays THC, remaining offset is carried over)
```

**Important changes in behavior compared to the first version:**

- **`M63` during the cut freezes the height** (HOLD EN) instead of moving the offset back. Before,
  the torch could dive into the sheet with a positive offset.
- **Offset removal after arc off depends on direction:** if the THC has lowered (offset < 0),
  it moves up immediately. If it has raised (offset > 0), it **never actively moves down**,
  but shortens FluidNC's next upward move (`G0 Z15` after `M5`) by the offset.
  Until then the mux stays on THC, and all FluidNC Z steps are passed on.
- **Mux changeover** only once Z has been idle for 20 ms. The SELECT level is read back.
  If it does not match → error `MUX!`, mux to FluidNC.
- **PCNT limit reset corrected** (before: phantom jump of ±32,767 steps). In addition
  there is a plausibility limit: more than 4000 FluidNC steps per 5 ms → error, mux to FluidNC.
- **Rotary encoder via GPIO interrupt:** before, the ESP32Encoder library used the same
  PCNT unit as the step counter.
- **Task watchdog:** if the control loop hangs > 1 s, the ESP32 restarts; the pulldown on the
  board sets the mux to FluidNC in the process.
- **Mux errors are latched:** if the read-back does not match, the firmware switches back to FluidNC and
  locks the THC until the knob is **held for 2 s** (or a restart). If a correction was lost in the process,
  the OLED shows "Z neu ref.!" (re-reference Z) — then re-reference Z.
- **Step generator without oscillation:** at the target, with less than one step of braking distance, it stops immediately
  (before, it oscillated by ±1 step; found in the independent review, confirmed in the PC test).
- **ADC monitoring:** the ADS1115 configuration is read back every second; if it restarts in
  single-shot mode after interference, it is re-initialized (HOLD ADC until then).
- **Downward limit:** the THC moves at most `Max runter` (max. down, 3 mm) below the height at the start of the cut —
  protection against wrong scaling, wrong `DIR_UP_LEVEL` or a faulty measurement.
- **Menu only when the THC is off;** settings are only applied at the end of the menu and checked for plausibility on load.
- **NVS save only in state AUS** (off) (flash writes would otherwise disturb the control loop).
- Step rate of the generator internally limited to 20 kHz.

## Important parameters (encoder menu or `thc_settings.h`)

- **Target voltage**: from the Hypertherm cut chart. On the main screen via the encoder (0.5 V steps).
- **Totband** (deadband): ±1.5 V default — prevents jitter.
- **Gain**: 0.35 mm/s per volt of deviation — reduce if it oscillates.
- **Vmax**: max. correction speed of the controller (12 mm/s).
- **Accel**: acceleration of the step generator (400 mm/s²). Should be ≥ the Z acceleration in FluidNC.
- **Max hoch / Max runter** (max. up / max. down): allowed travel from the start of the cut (8 mm / 3 mm).
- **Z-Eilg** (Z rapid): speed at which FluidNC Z moves are passed on while mux = THC
  (40 mm/s). Should be ≥ the Z rapid speed in FluidNC, otherwise Z lags behind.
- **Steps/mm Z**: MUST be identical to the FluidNC value of the Z axis.
- **V-Skal** (voltage scale): total divider ratio. Hypertherm 50:1 × pre-divider 2:1 = 100.
- **Pierce [ms]**: additional wait time of the THC, counted from *enable AND arc OK* (i.e. from `M62`),
  on top of the `G4` in the G-code.
- **Steps/mm XY**: steps/mm of the X/Y axis (both assumed equal). **0 = corner lock off.**
  Only set it if X-/Y-STEP are connected to X2.3/X2.4!
- **Ecke [%]** (corner): corner lock freezes the height when the XY speed drops below this fraction
  of the highest speed of the current cut (default 80 %).

## Display

Line 1: state (incl. hold reason), on the right `MUX!` on a mux error.
Bottom: `EN`/`ARC` inputs, `ADC!` on a measurement error, `*` = settings will be saved as soon as the THC is off.
Serial log (every 500 ms): state, voltage, offset, XY speed, mux target/actual, number of
"ambiguous" changeovers (`amb`, should stay 0).

## First commissioning (short version — details in the build guide)

1. Without plasma: enable by hand, bridge arc OK, wait for `AKTIV` (active), with a power supply on the measurement input
   check the Z reaction (direction! invert `DIR_UP_LEVEL` if needed).
2. Reset test: in state `AKTIV` (active), reset the ESP32 with the EN button → Z must immediately be
   joggable from FluidNC again.
3. Dry run: FluidNC program without torch, watch the mux changeover and `amb=0`,
   Z position identical before/after.
4. First cut with conservative gain (0.2) and a wide deadband (3 V).

## PC simulation test

`test_host/` compiles the **real** files `step_engine.cpp` and `thc_controller.cpp` against mocked
ESP32 hardware and simulates FluidNC, the multiplexer, the Z motor and a sheet with varying height.
Among other things it checks: generator without overshoot/oscillation, flat/rising/falling sheet, M63 during the cut,
arc loss, remaining offset with a new cut, PCNT overflow during retract, anti-dive, corner lock, defective mux,
error latching, downward limit — and at the end, that FluidNC and the motor always have the same Z position,
without glitch edges and with pulse/direction timings met. Status: 90 checks, 0 failures.

```bash
sh test_host/run_tests.sh      # needs only g++ (e.g. MinGW)
sh test_host/ui_preview/run_ui_preview.sh   # OLED screens as images (after one "pio run")
```

Not covered (test on the bench with an oscilloscope): real I2C behavior, UI/menu, concurrency of the
two cores, a FluidNC step exactly at the moment of changeover, driver minimum pulse widths.
