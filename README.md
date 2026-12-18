# ESP32-THC: torch height control for a plasma CNC

A self-built torch height control (THC) for a plasma CNC with a Hypertherm Powermax 45 SYNC and an Elecrow Corgi board running FluidNC.

The THC measures the arc voltage at the divided output of the Powermax (CPC port, internal divider 50:1, divided again 2:1 on the board). An ADS1115 measures it on a galvanically isolated measurement island. If the voltage is above the target value from the cut chart, the torch is too high and the THC moves Z down; if it is below, it moves Z up.

FluidNC has no THC input. That is why the board sits between the Corgi and the Z driver: a 74ACT157 normally passes the Z steps from FluidNC straight through. When the G-code enables the THC with `M62 P0`, the ESP32 generates the Z steps itself, counts the FluidNC steps with a hardware counter and passes them on. After the cut it removes its correction again and hands the axis back, without FluidNC losing its Z position.

Over Wi-Fi the THC sends its state via WebSocket to [Kerf](https://github.com/TomTF/kerf).

**Status:** Board and firmware are designed, and the firmware passes the PC simulation test. The THC has not yet been tested on real hardware (see [Status](#status)).

## Pictures

| Top | Bottom |
|---|---|
| <img src="pcb/fabrication/THC_top.png" alt="THC board Rev A, top side" width="420"> | <img src="pcb/fabrication/THC_bottom.png" alt="THC board Rev A, bottom side" width="420"> |

Board Rev A, 150 × 100 mm, 2 layers, through-hole parts and plug-in modules only, except for the ISO1540. The isolated measurement island is at the bottom right. Schematic as PDF: [pcb/THC_schematic.pdf](pcb/THC_schematic.pdf).

<img src="docs/oled_screens.png" alt="OLED screens in English: start screen, main screen in OFF, ACTIVE and HOLD CORNER, mux fault, and the settings menu with the language item" width="700">

The OLED screens, rendered on the PC with `firmware/test_host/ui_preview/` (see [Tests on the PC](#tests-on-the-pc)). The device texts are in English or German, switchable on the device ([German screens](docs/oled_screens_de.png)). These docs use the English texts and give the German ones in brackets where it helps.

## Features

**Control** ([thc_controller.cpp](firmware/src/thc_controller.cpp), default values from [thc_settings.h](firmware/include/thc_settings.h))

- Control loop at 200 Hz, ADS1115 at 860 samples/s, exponential moving average (EMA) as filter.
- P controller with deadband: gain 0.35 mm/s per volt of deviation, deadband ±1.5 V, at most 12 mm/s.
- States: OFF → WAIT ARC → PIERCE → ACTIVE ⇄ HOLD → RETRACT → OFF (German: AUS, WARTE ARC, PIERCE, AKTIV, HOLD, RUECKZUG).
- Travel from the start of the cut is limited: at most 8 mm up and 3 mm down.
- HOLD freezes the height. Triggers: `M63 P0` during the cut (HOLD EN), voltage jump above 40 V/s (HOLD DIVE), XY speed below 80 % of the cutting speed (HOLD CORNER, German ECKE), voltage outside 50–250 V (HOLD VOLT, German SPG), measurement error (HOLD ADC).
- After arc off: if the THC has lowered the torch, it moves up immediately. If it has raised the torch, it never actively moves down; instead it shortens FluidNC's next upward move (`G0 Z15` after `M5`) by its offset.

**Step generator** ([step_engine.cpp](firmware/src/step_engine.cpp))

- Timer interrupt at 40 kHz, integer math (Q28 fixed point), acceleration ramp, at most 20,000 steps/s.
- PCNT hardware counters for Z step/dir from FluidNC and for X/Y step (corner lock).
- The switch only changes over once Z has been idle for 20 ms. The SELECT level is read back via GPIO13.

**Control panel** ([ui.cpp](firmware/src/ui.cpp), [CONTROL_PANEL.md](CONTROL_PANEL.md))

- OLED with 128 × 64 pixels (I2C) and rotary encoder with push button, remote-mounted via a 10-pin ribbon cable on J5.
- Main screen: state, target and actual voltage, offset, XY speed. Target voltage set with the knob in 0.5 V steps.
- Menu with 15 items (14 settings plus the language), only when the THC is off. Settings are saved to flash (NVS), also only when the THC is off.
- Texts in English or German: menu item "Sprache/Language", serial command `lang de|en`, or over the WebSocket. A new device starts in English; see [Language](firmware/README.md#language) for building with German as the default.

**Wi-Fi and Kerf** ([net.cpp](firmware/src/net.cpp), [remote.h](firmware/include/remote.h))

- Optional. Without stored credentials, Wi-Fi stays off.
- WebSocket `ws://thc-plasma.local:81/`, flat JSON: status 10 times per second, `get` and `set` for process values.
- Values from the network are only accepted when the THC is off and the menu is closed. Calibration values (steps/mm, voltage scale, acceleration) can only be set with the knob.
- Control loop and step timer run on core 1, Wi-Fi on core 0.

**Safety behavior**

- A 10 kΩ pulldown sets the switch to FluidNC whenever the ESP32 is unpowered, booting or stuck in reset.
- Task watchdog: if the control loop hangs for more than 1 s, the ESP32 restarts and the switch falls back to FluidNC.
- If the SELECT level read back does not match, the firmware switches to FluidNC and locks the THC until the knob is held for 2 s.
- More than 4000 FluidNC steps in 5 ms count as a counter error and also switch to FluidNC.
- The ADS1115 configuration is read back every second and rewritten if needed. Until then the THC is in HOLD.
- Torch start through a PhotoMOS relay that only switches on an active HIGH, with an RC start filter (about 15 ms) against level spikes while the Corgi boots.

## Overview

```mermaid
flowchart LR
  PM["Powermax 45 SYNC<br/>CPC port"]
  CORGI["Corgi with FluidNC"]
  ZDRV["Z stepper driver"]
  KERF["Kerf"]

  subgraph THC["THC board Rev A"]
    DIV["X7: pre-divider 2:1<br/>R24/R25, C9"]
    ADC["ADS1115<br/>isolated measurement island"]
    ISO["ISO1540<br/>I2C isolator"]
    ESP["ESP32 DevKit"]
    MUX["74ACT157<br/>step/dir switch"]
    OPTO["Optocouplers<br/>U4, U5, U6"]
    SSR["Start filter +<br/>PhotoMOS U7"]
    UI["OLED + rotary encoder<br/>(J5)"]
  end

  PM -- "CPC 5/6: arc voltage, divided 50:1" --> DIV --> ADC --> ISO -- "I2C bus 1" --> ESP
  PM -- "CPC 12/14: arc OK" --> OPTO
  OPTO -- "arc OK" --> ESP
  OPTO -- "arc_ok_pin" --> CORGI
  CORGI -- "user out 0: M62/M63 P0" --> OPTO
  OPTO -- "THC enable" --> ESP
  CORGI -- "enable_pin: torch start" --> SSR -- "CPC 3/4, E-stop NC contact in CPC 3" --> PM
  CORGI -- "Z step/dir (input A)" --> MUX
  CORGI -- "Z/X/Y step for counting" --> ESP
  ESP -- "Z step/dir (input B)" --> MUX
  ESP -- "SELECT, pulldown = FluidNC" --> MUX
  MUX -- "X4" --> ZDRV
  UI --- ESP
  ESP -. "Wi-Fi, WebSocket port 81" .-> KERF
```

The measurement island is powered through an isolated DC/DC converter (TMA 0505S) and an LP2950 at 3.3 V. Z enable runs directly from the Corgi to the driver. All pins and terminals are listed in the [build guide](BUILD_GUIDE.md) (section 3) and in [pcb/README.md](pcb/README.md).

## What is where

| Path | Content |
|---|---|
| [BUILD_GUIDE.md](BUILD_GUIDE.md) | Full description: operating principle, Powermax interface, electronics block by block, pinout, FluidNC and CAM workflow, commissioning, safety |
| [DESIGN_REVIEW.md](DESIGN_REVIEW.md) | Review of the concept before the board layout: errors found, what has been implemented, what is still open |
| [PARTS_LIST.md](PARTS_LIST.md) | What to order where (component kit, DigiKey, modules, board, Hypertherm cable), with checklist |
| [digikey_order.csv](digikey_order.csv) | Upload file for the DigiKey BOM manager |
| [CONTROL_PANEL.md](CONTROL_PANEL.md) | Display and rotary encoder on J5, ribbon cable pinout |
| [fluidnc_plasma_snippet.yaml](fluidnc_plasma_snippet.yaml) | Excerpt for the FluidNC configuration and example G-code |
| [assembly.html](assembly.html) | Interactive assembly plan, step by step, with value and orientation for each part |
| [wiring.html](wiring.html) | Wiring terminal by terminal in 7 stations, cable list, enclosure, troubleshooting |
| [board_explained.html](board_explained.html) | Explanation of every part and signal path for beginners |
| [circuit_live.html](circuit_live.html) | Each block as an interactive circuit with calculated voltages and currents |
| [firmware/](firmware/) | PlatformIO project (Arduino framework, espressif32 6.7.0), description in [firmware/README.md](firmware/README.md) |
| [firmware/include/thc_config.h](firmware/include/thc_config.h) | Pinout, signal polarity (`DIR_UP_LEVEL`), timings and limits |
| [firmware/test_host/](firmware/test_host/) | PC simulation test and preview of the OLED screens |
| [pcb/](pcb/) | KiCad 10 project (schematic, board, extra rules for isolation clearances), schematic PDF, description in [pcb/README.md](pcb/README.md) |
| [pcb/fabrication/](pcb/fabrication/) | Gerber and drill data ([THC_gerber.zip](pcb/fabrication/THC_gerber.zip), individual files in `gerber/`), BOM [THC_BOM.csv](pcb/fabrication/THC_BOM.csv), assembly drawing [THC_assembly.pdf](pcb/fabrication/THC_assembly.pdf), renders |
| [pcb/gen/](pcb/gen/) | Python generators: `design.py` describes the circuit, from which `gen_sch.py` and `gen_pcb.py` generate schematic and board. `route.py` routes with Freerouting (`THC.dsn`/`THC.ses` are the exchange files), `finish_pcb.py` adds the copper zones, `export_fab.sh` creates the fabrication data, `gen_assembly.py` and `gen_explainer.py` the two HTML documents |
| [docs/](docs/) | Images for this README |

Open the HTML documents locally in a browser (double-click). GitHub only shows their source, so clone the repo or download the file. They need no server; only the fonts are loaded from Google Fonts.

## Build your own

### 1. Order parts

- The complete BOM of the board is [pcb/fabrication/THC_BOM.csv](pcb/fabrication/THC_BOM.csv).
- How it is split up for ordering is described in [PARTS_LIST.md](PARTS_LIST.md): resistors, capacitors, LEDs and PC817 from a component kit, the rest via [digikey_order.csv](digikey_order.csv) (at DigiKey under "Upload a List").
- The last line of the DigiKey list (Adafruit 1085) **does not fit** J4. Delete it and use an ADS1115 module with 10 pins in a single row (VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3, e.g. "HW-198").
- Not on the BOM: ESP32 DevKit with 30 pins in the DOIT layout (measure the row spacing: 25.4 mm → J2, 22.86 mm → J3), OLED, rotary encoder (KY-040, 20 pulses / 20 detents), Hypertherm CPC cable with open ends, E-stop auxiliary contact (normally closed), shielded cable LIYCY 2 × 0.5 mm², metal enclosure with at least 155 × 105 × 50 mm inside, M3 standoffs, one of them nylon.
- Critical parts: **ISO1540** (not ISO1541), **TMA 0505S** (not B0505S), **74ACT157** (not HC/HCT), PhotoMOS **TLP222A** or AQY212EH.

### 2. Have the board made

Upload [pcb/fabrication/THC_gerber.zip](pcb/fabrication/THC_gerber.zip) to a PCB maker (e.g. JLCPCB, PCBWay, Aisler): 150 × 100 mm, 2 layers, FR4 1.6 mm, 35 µm copper, HASL. The isolation slot under U10 is on the Edge.Cuts layer and must be milled as well.

### 3. Assemble

- Interactive: [assembly.html](assembly.html), for printing: [THC_assembly.pdf](pcb/fabrication/THC_assembly.pdf).
- Order and notes: [pcb/README.md, section "Assembly order"](pcb/README.md#assembly-order). The ISO1540 (the only SMD part) goes on first. The ADS1115 module plugs in with VDD on the left; mounting hole H5 on the measurement island takes nylon only.
- Before powering up for the first time, do the measurements from [pcb/README.md](pcb/README.md#checks-before-first-power-up-no-esp32-no-modules). The most important one: GND ↔ GND_ISO must be open (above 10 MΩ).

### 4. Flash the firmware

With [PlatformIO](https://platformio.org/) (VS Code extension or CLI):

```bash
cd firmware
pio run                 # compile
pio run -t upload       # flash to the ESP32 DevKit
pio device monitor      # status output, 115200 baud
```

First check whether the ESP32 board has a diode between USB 5 V and VIN. If not, disconnect the 24 V while flashing.

### 5. Set up Wi-Fi (optional)

Only needed if you want to use Kerf. In the serial console (115200 baud, line ending LF):

```text
wifi <name> <password>
wifi "name with spaces" <password>
wifi off        # delete credentials, Wi-Fi off (German: wifi aus)
wifi            # show status
help            # all commands (German: hilfe)
```

The credentials are stored in the ESP32's flash (NVS), not in the source code. The THC only takes them over in state OFF and then restarts. After that it can be reached at `ws://thc-plasma.local:81/`. The console accepts German and English command words; the full list is in [firmware/README.md](firmware/README.md#serial-console).

### 6. Wire it up

- Step by step: [wiring.html](wiring.html).
- Terminal assignments as a table: [pcb/README.md](pcb/README.md#terminal-assignments).
- Display and encoder: [CONTROL_PANEL.md](CONTROL_PANEL.md).
- Run the measurement cable (X7 ↔ CPC 5/6) shielded, with the shield connected to PE at the plasma unit only.

### 7. Configure FluidNC

Merge [fluidnc_plasma_snippet.yaml](fluidnc_plasma_snippet.yaml) into the Corgi configuration. It contains `PlasmaSpindle:` (torch start and arc OK) and `user_outputs.digital0_pin` for the THC enable.

- The `gpio.XX` entries are placeholders. Fill in the pins from your Corgi configuration.
- Leave the step pins active HIGH, so no `:low` on `step_pin`. Otherwise every changeover of the switch creates an edge.
- `Steps/mm Z` in the THC menu must equal the Z axis value in FluidNC.
- The CAM post processor must emit `M62 P0` (THC on) and `M63 P0` (freeze/off) for each cut and always retract upwards after `M5`. Sequence and rules: [build guide, section 6](BUILD_GUIDE.md#6-fluidnc-configuration-and-cam).

### 8. Commissioning and tuning

The full procedure is in the [build guide, section 7](BUILD_GUIDE.md#7-commissioning). In short:

1. Without plasma: power supply, I2C devices in the serial log, Z can be jogged from FluidNC (also with the ESP32 unpowered).
2. Calibrate: bench power supply on the measurement input, adjust the reading with the menu items "V scale" (V-Skalierung, 100) and "V offset" (V-Offset).
3. Direction: a voltage above target must move Z down. If not, invert `DIR_UP_LEVEL` in [thc_config.h](firmware/include/thc_config.h).
4. Reset test: reset the ESP32 in state ACTIVE (AKTIV); Z must immediately be movable from FluidNC again.
5. E-stop test: E-stop pressed, `M3` → no continuity between CPC 3 and CPC 4.
6. Dry run without torch: Z position in FluidNC the same before and after the program, `amb=0` in the log.
7. First cut, carefully: Gain 0.2, Deadband 3 V, Max. up 5 mm. Then raise the gain until the kerf is even without Z pumping.

The target voltage comes from the Powermax cut chart (material, sheet thickness, current, consumables).

## Tests on the PC

The simulation compiles the real files `step_engine.cpp` and `thc_controller.cpp` against mocked ESP32 hardware and simulates FluidNC, the switch, the Z motor and a sheet with changing height. A second test checks the WebSocket protocol (`remote.cpp`), a third the device texts in both languages (do they fit the display?) and the serial commands. All you need is `g++` (on Windows e.g. MinGW):

```bash
sh firmware/test_host/run_tests.sh
```

Expected output at the end: `96 checks, 0 failures`, `Remote access: 30 checks, 0 failures` and `Texts and console: 304 checks, 0 failures`.

The OLED screens can also be rendered on the PC, in both languages (needs Python with Pillow, and one `pio run` first so the Adafruit GFX library is present):

```bash
sh firmware/test_host/ui_preview/run_ui_preview.sh
```

Not covered: real I2C behavior, operating the menu with the knob, the interaction of both cores, a FluidNC step exactly at the moment of changeover, minimum pulse widths of the driver. That can only be tested on the bench.

## Status

As of December 2026.

**Done**

- Schematic and board Rev A: ERC and DRC without errors, including the clearance rules for the measurement island and the start circuit (verification status in [pcb/README.md](pcb/README.md#verification-status-2026-11-12)).
- Fabrication data, BOM, assembly plan.
- Firmware with Wi-Fi interface for Kerf, texts in English and German. PC tests: 96 + 30 + 304 checks without failures.
- Two independent review rounds for hardware and firmware, findings incorporated ([DESIGN_REVIEW.md](DESIGN_REVIEW.md)).

**Not done yet**

- The THC has not been built yet and not tested on the machine. The machine itself is not finished yet either.
- Some parts have not been ordered yet (see [PARTS_LIST.md](PARTS_LIST.md), "Still open").

**Open points that can only be settled on the bench or on the machine**

- Real I2C behavior, interaction of the two cores, a FluidNC step exactly at the moment of changeover.
- Does the Corgi output supply enough current for TRCH+ (briefly about 30 mA, continuously about 8 mA)? Does the Corgi input suit AOK (pull-up input, the optocoupler sinks 3–7 mA)?
- FluidNC snippet: `PlasmaSpindle` is marked experimental in FluidNC, and the key `off_on_alarm` is unverified.
- Does the step timer run without dropouts while Wi-Fi is active? Does Wi-Fi have reception inside the metal enclosure while the plasma is running?
- Control direction (`DIR_UP_LEVEL`) and I2C address of the display.

**Notes on the documents**

- The display is a 2.42″ OLED with SSD1309 ([CONTROL_PANEL.md](CONTROL_PANEL.md), [PARTS_LIST.md](PARTS_LIST.md)). It has 128 × 64 pixels and I2C like the common 0.96″ SSD1306 modules; the firmware uses the Adafruit SSD1306 driver. SSD1309 modules usually work with it; this is still to be confirmed on the bench.
- The firmware details (menu, console commands, protocol) are in [firmware/README.md](firmware/README.md); the build guide only gives the overview.

## Safety

- **High voltage:** The raw arc voltage inside the Powermax is up to about 300 V DC (open circuit) and is lethal. The THC connects only to the divided output of the CPC port (pins 5/6, internal divider 50:1), never directly to the electrode or workpiece. Work on the CPC connection only with the mains plug pulled. Hypertherm requires qualified personnel for the machine interface.
- **Isolation:** The divider in the Powermax is not isolated. The isolation is done by the measurement island on the board (TMA 0505S, ISO1540, at least 4 mm copper clearance, milled slot). GND_ISO must never be connected to GND; H5 takes a nylon screw only.
- **Interference:** The Powermax 45 SYNC starts by blowback, not by high frequency. The cutting current still causes heavy interference: put the electronics in a metal enclosure, shield the measurement cable, route signal cables separately from motor and ground cables. Other plasma sources, especially those with HF start, are not covered here.
- **E-stop in hardware:** A separate normally closed contact of the E-stop belongs in the start line CPC 3. It shuts off the torch independently of the board, the Corgi and the PhotoMOS. Test it before the first cut. Leave `off_on_alarm: true` in FluidNC.
- **Network:** The WebSocket interface has no authentication. Anyone on the same network can read the status and, while the THC is off, change process values. Only run it on your own network.
- **Your own risk:** This is a hobby project, not yet tested on real hardware. Build and use at your own risk, without warranty.

## License

- Firmware as well as test and generator scripts ([firmware/](firmware/), [pcb/gen/](pcb/gen/)): MIT, see [LICENSE-MIT](LICENSE-MIT).
- Hardware, i.e. schematic, board and fabrication data ([pcb/](pcb/) except `pcb/gen/`), plus the build and wiring documents: CERN Open Hardware Licence Version 2 – Permissive (CERN-OHL-P-2.0), see [LICENSE-CERN-OHL-P](LICENSE-CERN-OHL-P).

The overview is in [LICENSE](LICENSE).
