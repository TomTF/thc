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
| `include/texts.h`, `src/texts.cpp` | Every text the device shows or sends (OLED, serial console, WebSocket errors), German and English side by side |
| `src/console.cpp` | Parsing of the serial console commands (without hardware access, checked in the PC test) |
| `test_host/` | PC simulation test, tests of the remote access protocol, the texts and the console commands (see below) |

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
  `wifi <name> <password>` (name with spaces in quotes), `wifi off` (or `wifi aus`), `wifi` shows the status.
  The THC saves and restarts, but only in state OFF (AUS). All commands: see [Serial console](#serial-console).
- **Interface:** `ws://thc-plasma.local:81/`, text messages with flat JSON (details in `include/remote.h`):
  - Status 10× per second: state, hold reason, voltage, target, offset, EN/ARC, ADC/mux error, RSSI.
  - `{"cmd":"get","id":1}` returns the settings.
  - `{"cmd":"set","id":2,"targetVolts":128.5}` sets values.
  - `{"cmd":"set","id":3,"lang":"de"}` sets the device language (`"de"` or `"en"`); the settings reply carries `"lang"`.
  - `state` in the status and the `error` texts follow the device language. The JSON keys, `code` and the
    `hold` codes (`EN`, `DIVE`, `ECKE`, `SPG`, `ADC`) are the same in both languages; clients should
    switch on `code` and `hold`, not on `state`.
- **Rules for setting values:**
  - Values are only accepted in state **OFF** (AUS) and with the menu closed; otherwise an error response comes back.
  - All or nothing: if one value is invalid, none is applied.
  - As with the menu, saving only happens in state OFF (AUS).
- **Adjustable over the network** are only process values: target, deadband, gain, Vmax, pierce time, max. up/down,
  anti-dive, corner, and the language. Calibration (steps/mm, voltage scale, acceleration) stays on the knob.
- **Still to be checked on the device:**
  - Does the step timer on core 1 run without dropouts while Wi-Fi is active?
  - Does Wi-Fi have reception while the plasma is running? If not: ESP32 board with external antenna (WROOM-32U)
    in the same 30-pin layout.

## Serial console

115200 baud, line ending LF. German and English command words both work, in any case.

| Command | German | Does |
|---|---|---|
| `help` (or `?`) | `hilfe` | list the commands |
| `wifi` | `wifi` (or `wlan`) | show the Wi-Fi status |
| `wifi <name> <password>` | same | store the credentials and restart (only in state OFF) |
| `wifi "name with spaces" <password>` | same | as above; a quoted name is always a name, even `"off"` |
| `wifi off` | `wifi aus` | delete the credentials, Wi-Fi off, restart (only in state OFF) |
| `lang` | `sprache` | show the language |
| `lang de` / `lang en` | `sprache de` / `sprache en` | set the language (also `deutsch`, `english`) |

Every 500 ms the THC also prints a status line, e.g.
`state=ACTIVE V=128.3 soll=128.0 off=0.42mm EN=1 ARC=1 dVdt=3 vXY=1850 mux=1/1 amb=0`.
Its keys stay the same in both languages, so logs can be read by scripts; only the value of `state` follows the language.

## Language

All device texts exist in German and English: OLED, serial console, and the error texts sent to Kerf. They are
collected in [`include/texts.h`](include/texts.h), one line per text with both languages side by side.

- **Switch:** menu item 15 "Sprache/Language" (the name is the same in both languages), serial `lang de|en`
  (`sprache de|en`), or over the WebSocket `{"cmd":"set","lang":"de"}`. The choice is stored in NVS (key `lang`),
  like the other settings, once the THC is off.
- **Default:** a device without a stored language starts in the build default. The repo builds with English:
  `-DTHC_DEFAULT_LANG=en` in [`platformio.ini`](platformio.ini). To build with German as the default, change that line to
  `-DTHC_DEFAULT_LANG=de`. A device that already has settings in NVS but no `lang` key yet (firmware from before the
  language setting) also starts in the build default; switch it once in the menu and it stays.
- **OLED space:** the display is 128 × 64 with the built-in 6 px font, so every OLED text has a character limit
  (noted per line in `texts.h`, checked by `test_host/test_texts.cpp`). OLED texts are plain ASCII, hence `RUECKZUG`
  and `Druecken`.

## State machine

The OLED shows the state in the device language:

| State | English | German | Meaning |
|---|---|---|---|
| PASSTHROUGH | OFF | AUS | THC off, mux = FluidNC |
| WAIT_ARC | WAIT ARC | WARTE ARC | enable set, waiting for arc OK |
| PIERCE_DELAY | PIERCE | PIERCE | arc OK, waiting for the pierce time |
| ACTIVE | ACTIVE | AKTIV | height control running, mux = THC |
| HOLD | HOLD EN / DIVE / CORNER / VOLT / ADC | HOLD EN / DIVE / ECKE / SPG / ADC | height frozen, with the reason |
| RETRACT | RETRACT | RUECKZUG | arc off: offset is removed, then mux back to FluidNC |

Hold reasons: EN = enable dropped (`M63` during the cut), DIVE = anti-dive, CORNER (ECKE) = corner lock,
VOLT (SPG) = voltage implausible, ADC = measurement fault.

```
OFF (mux=FluidNC) --enable--> WAIT ARC --arc OK--> PIERCE --delay + Z idle--> ACTIVE (mux=THC)
ACTIVE <-> HOLD   (reason: EN = M63 during the cut, DIVE, CORNER, VOLT, ADC)
ACTIVE/HOLD --arc off--> RETRACT --offset 0 + Z idle--> OFF / WAIT ARC
RETRACT --enable + arc (new cut)--> PIERCE (mux stays THC, remaining offset is carried over)
```

**Important changes in behavior compared to the first version:**

- **`M63` during the cut freezes the height** (HOLD EN) instead of moving the offset back. Before,
  the torch could dive into the sheet with a positive offset.
- **Offset removal after arc off depends on direction:** if the THC has lowered (offset < 0),
  it moves up immediately. If it has raised (offset > 0), it **never actively moves down**,
  but shortens FluidNC's next upward move (`G0 Z15` after `M5`) by the offset.
  Until then the mux stays on THC, and all FluidNC Z steps are passed on.
- **Mux changeover** only once Z has been idle for 20 ms. The SELECT level is read back.
  If it does not match → mux fault (OLED "MUX FAULT", serial log `MUX!`), mux to FluidNC.
- **PCNT limit reset corrected** (before: phantom jump of ±32,767 steps). In addition
  there is a plausibility limit: more than 4000 FluidNC steps per 5 ms → error, mux to FluidNC.
- **Rotary encoder via GPIO interrupt:** before, the ESP32Encoder library used the same
  PCNT unit as the step counter.
- **Task watchdog:** if the control loop hangs > 1 s, the ESP32 restarts; the pulldown on the
  board sets the mux to FluidNC in the process.
- **Mux errors are latched:** if the read-back does not match, the firmware switches back to FluidNC and
  locks the THC until the knob is **held for 2 s** (or a restart). The OLED shows "MUX FAULT" and "Hold button 2 s"
  (German "MUX-FEHLER", "Taste 2 s halten"). If a correction was lost in the process, it shows
  "MUX FAULT: REHOME Z" (German "MUX-FEHLER: Z NEU REF") — then home or touch off Z again.
- **Step generator without oscillation:** at the target, with less than one step of braking distance, it stops immediately
  (before, it oscillated by ±1 step; found in the independent review, confirmed in the PC test).
- **ADC monitoring:** the ADS1115 configuration is read back every second; if it restarts in
  single-shot mode after interference, it is re-initialized (HOLD ADC until then).
- **Downward limit:** the THC moves at most "Max. down" (Max. runter, 3 mm) below the height at the start of the cut —
  protection against wrong scaling, wrong `DIR_UP_LEVEL` or a faulty measurement.
- **Menu only when the THC is off;** settings are only applied at the end of the menu and checked for plausibility on load.
- **NVS save only in state OFF** (AUS) (flash writes would otherwise disturb the control loop).
- Step rate of the generator internally limited to 20 kHz.

## Settings menu (encoder) and parameters

Short press on the knob while the THC is OFF opens the menu: turn = change the value, press = next item.
Pressing on the last item saves everything (in NVS, as soon as the THC is off). If the THC becomes active while the
menu is open, the menu closes without applying anything. Defaults and limits: `include/thc_settings.h`.

| # | Menu item (English) | German | Unit | Range | Default |
|---|---|---|---|---|---|
| 1 | Deadband | Totband | V | 0.2–10 | 1.5 |
| 2 | Gain | Gain | mm/s/V | 0.05–2 | 0.35 |
| 3 | Vmax | Vmax | mm/s | 1–50 | 12 |
| 4 | Acceleration | Beschleunigung | mm/s² | 50–2000 | 400 |
| 5 | Z rapid | Z-Eilgang | mm/s | 5–100 | 40 |
| 6 | Steps/mm Z | Steps/mm Z | | 10–6400 | 400 |
| 7 | Max. up | Max. hoch | mm | 1–30 | 8 |
| 8 | Max. down | Max. runter | mm | 0.5–10 | 3 |
| 9 | Pierce time | Pierce-Zeit | ms | 0–5000 | 500 |
| 10 | V scale | V-Skalierung | V/V | 10–300 | 100 |
| 11 | V offset | V-Offset | V | −20–20 | 0 |
| 12 | Anti-dive | Anti-Dive | V/s | 5–500 | 40 |
| 13 | Steps/mm XY | Steps/mm XY | | 0–6400 | 0 |
| 14 | Corner | Ecke | % | 0–100 | 80 |
| 15 | Sprache/Language | Sprache/Language | | Deutsch, English | build default |

- **Target voltage**: from the Hypertherm cut chart. Set on the main screen with the knob (0.5 V steps), not in the menu.
- **Deadband**: ±1.5 V — no correction inside this band, prevents jitter.
- **Gain**: 0.35 mm/s per volt of deviation — reduce if it oscillates.
- **Vmax**: max. correction speed of the controller (12 mm/s).
- **Acceleration**: acceleration of the step generator (400 mm/s²). Should be ≥ the Z acceleration in FluidNC.
- **Max. up / Max. down**: allowed travel from the start of the cut (8 mm / 3 mm).
- **Z rapid**: speed at which FluidNC Z moves are passed on while mux = THC (40 mm/s).
  Should be ≥ the Z rapid speed in FluidNC, otherwise Z lags behind.
- **Steps/mm Z**: MUST be identical to the FluidNC value of the Z axis.
- **V scale**: total divider ratio. Hypertherm 50:1 × pre-divider 2:1 = 100. **V offset** corrects a zero error.
- **Pierce time**: additional wait time of the THC, counted from *enable AND arc OK* (i.e. from `M62`),
  on top of the `G4` in the G-code.
- **Anti-dive**: a voltage rise faster than this freezes the height (HOLD DIVE).
- **Steps/mm XY**: steps/mm of the X/Y axis (both assumed equal). **0 = corner lock off.**
  Only set it if X-/Y-STEP are connected to X2.3/X2.4!
- **Corner**: corner lock freezes the height when the XY speed drops below this fraction
  of the highest speed of the current cut (default 80 %).

## Display

Main screen (128 × 64), see the picture in the [main README](../README.md#pictures):

- **Top left:** state, outlined when OFF, filled while the THC is engaged (e.g. `ACTIVE`, `HOLD CORNER`).
- **Top right:** `EN` and `ARC` fields, filled when the input is active. A dot to their left: a changed setting
  will be saved as soon as the THC is off.
- **Middle:** target voltage on the left (`SET V`, German `SOLL`; inverted while you turn the knob), arc voltage
  on the right (`ARC V`, German `IST`). `ADC!` blinks next to it on a measurement fault, the value then reads `--.-`.
- **Bar:** deviation arc − target, ±10 V over the half width, with marks for the deadband.
- **Bottom:** Z offset with direction arrow, XY speed (only with Steps/mm XY > 0).
- **Mux fault:** a box replaces bar and footer: "MUX FAULT" / "Hold button 2 s"
  (German "MUX-FEHLER" / "Taste 2 s halten"), or "MUX FAULT: REHOME Z" if the Z position was lost.

Serial log (every 500 ms): state, voltage, target, offset, EN/ARC, dV/dt, XY speed, mux target/actual, number of
"ambiguous" changeovers (`amb`, should stay 0), `ADC!`/`MUX!` on faults.

## First commissioning (short version — details in the build guide)

1. Without plasma: enable by hand, bridge arc OK, wait for `ACTIVE` (AKTIV), with a power supply on the measurement input
   check the Z reaction (direction! invert `DIR_UP_LEVEL` if needed).
2. Reset test: in state `ACTIVE` (AKTIV), reset the ESP32 with the EN button → Z must immediately be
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
without glitch edges and with pulse/direction timings met. It also reads the state names in both languages.

Two more tests: `test_remote.cpp` (WebSocket protocol, incl. the `lang` key and error texts in both languages) and
`test_texts.cpp` (every OLED text fits its space in both languages and is plain ASCII, both languages use the same
printf placeholders, no WebSocket text breaks the JSON, and the serial commands in German and English).
Status: 96 + 30 + 304 checks, 0 failures.

```bash
sh test_host/run_tests.sh                                  # needs only g++ (e.g. MinGW)
FLAGS=-DTHC_DEFAULT_LANG=de sh test_host/run_tests.sh      # same with German as the build default
sh test_host/ui_preview/run_ui_preview.sh                  # OLED screens as images, both languages
```

`run_ui_preview.sh` needs Python with Pillow and the Adafruit GFX library: run `pio run` once, or point
`GFX=<folder of the Adafruit GFX Library>` at a copy.

Not covered (test on the bench with an oscilloscope): real I2C behavior, UI/menu, concurrency of the
two cores, a FluidNC step exactly at the moment of changeover, driver minimum pulse widths.
