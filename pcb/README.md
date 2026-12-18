# THC board Rev A

Carrier board for the ESP32 THC: 150 × 100 mm, 2 layers, 68 parts (J2/J3 of them alternatives) plus plug-in modules
(ESP32 DevKit, ADS1115 module). The only SMD part is the I2C isolator ISO1540 (SOIC-8, easy to solder by hand).
An illustrated explanation of all blocks for beginners is in `../board_explained.html`.

## Files

| File | Content |
|---|---|
| `THC.kicad_pro` / `.kicad_sch` / `.kicad_pcb` | KiCad 10 project (schematic + layout) |
| `THC.kicad_dru` | Extra rules: 2.5 mm measurement side ↔ rest, 1.5 mm start circuit CPC 3/4 ↔ rest |
| `THC_schematic.pdf` | Schematic for printing |
| `fabrication/THC_gerber.zip` | Gerber + drill data for the PCB maker |
| `fabrication/THC_BOM.csv` | Bill of materials (from the schematic) |
| `fabrication/THC_top.png`, `THC_bottom.png` | Top/bottom view |
| `fabrication/THC_assembly.pdf` | Assembly drawing (silkscreen + outlines) |
| `gen/` | Generator scripts (see below) |

## Board layout

```
 ┌──────────────────────────────────────────────────────────────────────────┐
 │ X2 Corgi STEP ▸ level shift    ESP32 DevKit     X1 24V ▸ PTC ▸ diode      │
 │                                (USB top)        cap ▸ regulator ▸ 5 V LED │
 │ X4 Z driver  ◂ Mux 74ACT157                                               │
 │                   + control resistors            Arc OK U5 ◂┐   X5 Plasma │
 │                                                  PhotoMOS U7 ▸┘    CPC    │
 │ X3 Corgi control  ▸ enable U4,                ┌── ISOLATED ─────────────┤
 │    start filter + LED, arc OK output U6       │ LDO, divider     X7 arc   │
 │                  J5 control panel   U8 / U10 ═╡ ADS1115 module   voltage  │
 └───────────────────────────────────────────────┴──────────────────────────┘
```

All Corgi and Z driver terminals are stacked along the left edge, with the electronics for each terminal right
next to it (the level shifter resistors at the height of their terminal pin). The plasma side is on the right: X5 with
PhotoMOS and arc OK optocoupler, below it the isolated measurement island with X7. The power supply is at the top right,
the control panel connector (J5) at the bottom in the middle. No part sits under the ESP32 or the ADS1115 module.
The **isolated measurement island** at the bottom right is separated from the rest by a silkscreen line, a ≥ 4 mm wide
copper clearance, a track keep-out channel and a milled slot under U10. Only the DC/DC converter U8
(TMA 0505S, 3.6 mm creepage distance) and the isolator U10 bridge the boundary.

## Terminal assignments

| Terminal | Pin | Signal | Connection |
|---|---|---|---|
| **X1** 24V IN | 1 / 2 | +24 V / GND | Machine power supply (6.5–36 V allowed) |
| **X2** Corgi STEP | 1 | Z-STEP | Corgi Z step (5 V) |
| | 2 | Z-DIR | Corgi Z dir |
| | 3 | X-STEP | Corgi X step (in parallel with the X driver, optional for corner lock) |
| | 4 | Y-STEP | Corgi Y step (optional) |
| | 5, 6 | GND | Corgi GND |
| **X4** Z driver | 1 | PUL | Driver PUL+ (or STEP) |
| | 2 | DIR | Driver DIR+ |
| | 3 | GND | Driver PUL− / DIR− (common cathode) |
| | 4 | +5V | Reserve, normally unused (drivers with common anode only are not supported) |
| **X3** Corgi control | 1 / 2 | EN+ / EN− | Corgi user out 0 (`M62/M63 P0`) / Corgi GND |
| | 3 / 4 | TRCH+ / TRCH− | Corgi `PlasmaSpindle: enable_pin` / Corgi GND |
| | 5 / 6 | AOK-C / AOK-E | Corgi input `arc_ok_pin` / Corgi GND |
| **X5** Plasma CPC | 1 / 2 | CPC3 / CPC4 | Torch start (PhotoMOS contact, potential-free). **E-stop NC contact in the line CPC 3 → X5.1** |
| | 3 / 4 | CPC12 / CPC14 | Arc transfer (contact in the Powermax) |
| **X7** arc voltage | 1 / 2 | CPC6+ / CPC5− | Divided voltage, shielded cable (shield to PE at the plasma unit only) |

**E-stop:** a separate, potential-free normally closed contact of the E-stop button (auxiliary contact, not the
24 V chain itself) goes in series into the line CPC 3 → X5.1, twisted with the return line. That way the
E-stop shuts off the torch independently of board, PhotoMOS and Corgi — even if the PhotoMOS were defective (failed shorted).

**J5 control panel** (boxed header 2×5, pin 1 = triangle):

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | +3V3 | 2 | GND |
| 3 | SDA (OLED) | 4 | SCL (OLED) |
| 5 | Encoder A | 6 | Encoder B |
| 7 | Encoder button | 8 | GND (encoder C + button) |
| 9 | +3V3 | 10 | GND |

OLED (2.42″ SSD1309, I2C): VDD → 1, GND → 2, SDA → 3, SCL → 4. The board has no pull-ups on SDA/SCL; most OLED
modules have their own. If the display shows errors or stays dark, add 2 × 4.7 kΩ to +3V3 at the display
(see [CONTROL_PANEL.md](../CONTROL_PANEL.md)). KY-040 encoder module: CLK → 5, DT → 6, SW → 7, GND → 8, + → 9.
A bare EC11 works too: A → 5, B → 6, C (middle) → 8, button → 7 and 10 (pull-ups R32–R34 are on the board).

## Assembly order

1. **U10 ISO1540** (SMD) first: pin 1 (dot) towards the measurement side, i.e. to the right towards the island. Tin one pad,
   align the chip, solder the rest, check for bridges under a magnifier.
2. Low parts: resistors, diode D1 (ring = cathode = "K" in the silkscreen), ceramic caps.
   **R24/R25 (100 k 1 %)** and **C9 (C0G)** are the measurement divider, do not mix them up.
3. IC sockets, optocouplers U4–U6 and PhotoMOS U7 (dot/notch = pin 1, see silkscreen), LP2950 U9,
   LEDs (long leg = anode; D3 green, D11 red).
4. Electrolytic capacitors (minus stripe opposite the "+"), TSR 1-2450 (U1), TMA 0505S (U8, pin 1 = dot), polyfuse F1.
5. Female headers: J1 and **either J2 (board with 25.4 mm row spacing) or J3 (22.86 mm)**. Plug in and align the
   ESP32 board first, then solder. J4 for the ADS1115 module: component side up,
   **VDD on the left** (square pad = pin 1 = 3V3_ISO, as in the silkscreen); the module board points upwards
   and lies over the measurement island.
6. Screw terminals (wire entry towards the board edge), boxed header J5.
7. **74ACT157** (U2) into the socket.
8. Mounting: 5 M3 standoffs; **H5 on the measurement island only with a nylon screw and nylon standoff.**

## Checks before first power-up (no ESP32, no modules)

| Measurement (unpowered) | Expected |
|---|---|
| X1.1 ↔ X1.2 | no short |
| GND ↔ GND_ISO (e.g. X1.2 ↔ X7.2) | **open / > 10 MΩ** — otherwise the isolation is compromised! |
| GND_ISO ↔ mounting holes | open |
| X5.1 ↔ X5.2 | open (PhotoMOS off) |

| Measurement (24 V on X1, without ESP32/ADS) | Expected |
|---|---|
| green LED | on |
| +5 V (X4.4 ↔ X4.3) | 4.9–5.1 V |
| U9 output (J4 pin 1 ↔ J4 pin 2) | 3.3 V (measure against GND_ISO!) |
| 5 V on X3.3 (+) / X3.4 (−) | red LED on, X5.1 ↔ X5.2 continuity (ohmmeter: a few Ω) |
| X3.3 open again | red LED off, X5.1 ↔ X5.2 open |
| Corgi connected, restart the Corgi (reset/off-on) | red LED stays dark — no ignition pulse during boot |

Then plug in the ESP32 and the ADS1115 module, flash the firmware and go through the commissioning from the build guide
(section 7). **Before connecting to the Powermax:** press the E-stop → CPC 3 ↔ CPC 4 at the cable end
must be open even with M3 active.

## Check before ordering

- **ESP32 pin order:** the board expects the DOIT DevKit V1 30-pin layout (left from the top, antenna at the top:
  EN, VP, VN, D34, D35, D32, D33, D25, D26, D27, D14, D12, D13, GND, VIN · right: D23, D22, TX0, RX0, D21, D19,
  D18, D5, TX2, RX2, D4, D2, D15, GND, 3V3). Compare with your own board; measure the row spacing.
  Check whether the board has a diode between USB 5 V and VIN (otherwise disconnect the 24 V while flashing).
- **ADS1115 module:** pin order VDD, GND, SCL, SDA, ADDR, ALRT, A0, A1, A2, A3.
- **Corgi output for TRCH+:** must briefly supply ~30 mA at switch-on and ~8 mA continuously (the red LED lights up brightly).
  Corgi input for AOK-C: pull-up input (the optocoupler only sinks 3–7 mA to GND).
- **Z driver input:** the board drives PUL+/DIR+ with 5 V against GND (common cathode).

## Verification status (2026-11-12)

- ERC schematic: 0 violations
- Schematic: drawn by function blocks (power supply, level shifters, ESP32, multiplexer, control signals, measurement side, control panel) with real wires; labels with arrow frames only for signals between the blocks
- DRC board: **0 violations, 0 unconnected items**, incl. the rules "2.5 mm measurement side ↔ rest" and "1.5 mm start circuit ↔ rest"
- Schematic ↔ board (parity): 0 differences; netlist: all 217 pin assignments from `design.py` confirmed
- Pinouts of all ICs/modules checked against datasheets (relays dropped; PhotoMOS TLP222A, TMA 0505S, TSR 1-2450 confirmed)
- Two independent review rounds (hardware and firmware, each with a different AI model); all findings incorporated
- Layout rearranged by function blocks (2026-11-12): 10 vias, clearances confirmed by DRC
- Tracks: 2 layers, signal 0.4 mm, power 0.8 mm, clearance ≥ 0.3 mm, edge ≥ 1 mm, vias 1.0/0.5 mm

## Regenerating

Schematic and board are generated from `gen/design.py` (one source for both). Where each part sits in the schematic
and how the wires run is defined in `gen/layout_sch.py` (helper tools for it in `gen/schlib.py`); it also writes
`gen/netnames.json` so the board's net names exactly match the schematic (nets that are only named inside one block
are called `/NAME` in KiCad).

```bash
"<KiCad>/bin/python.exe" gen/gen_sch.py                      # schematic (run before gen_pcb.py)
"<KiCad>/bin/python.exe" gen/gen_pcb.py                      # board (placement, without tracks)
"<KiCad>/bin/python.exe" gen/route.py <Freerouting folder> 80   # autorouting (Freerouting 2.5, MSI variant)
"<KiCad>/bin/python.exe" gen/finish_pcb.py                   # copper zones
sh gen/export_fab.sh                                         # Gerber, BOM, PDFs, renders
"<KiCad>/bin/python.exe" gen/gen_assembly.py THC.kicad_pcb ../assembly.html   # interactive assembly plan
```

Autorouting is not deterministic: if the DRC reports violations afterwards, run `route.py` again.
For small changes it is usually easier to work directly in KiCad (schematic → "Update PCB from Schematic").
But then do not run the generator scripts any more, or the manual changes will be overwritten.
