# ESP32 Torch Height Controller (THC)

**For:** plasma CNC with Hypertherm Powermax 45 SYNC and FluidNC on a Corgi controller
**Concept:** external THC with step/dir injection, enabled via an enable line (M62/M63 from the CAM post processor)

---

## 1. Operating principle

In plasma cutting, the arc voltage is nearly proportional to the arc length, i.e. to the distance between torch and sheet. The THC measures the arc voltage (divided down by the plasma unit), compares it with the target voltage from the Hypertherm cut chart and corrects the Z axis:

- **Actual voltage > target** → arc too long → torch too **high** → Z **down**
- **Actual voltage < target** → arc too short → torch too **low** → Z **up**

### Why step/dir injection?

FluidNC has no THC input. The ESP32 THC therefore sits **between** the Corgi and the Z driver:

```
                             ┌──────────────────────────────┐
  Corgi Z step/dir ──────────┤ A                            │
                             │   74ACT157 (2:1 multiplexer) ├────► Z stepper driver
  ESP32 Z step/dir ──────────┤ B                            │
                             │   SELECT ◄── ESP32 (GPIO4)   │
                             └──────────────────────────────┘
```

- **THC inactive:** the multiplexer passes the Corgi signals through in hardware (also when the ESP32 has crashed or is unpowered: an external pulldown holds the mux on "pass-through"; if the firmware hangs, a watchdog restarts the ESP32).
- **THC active:** the ESP32 generates the Z pulses itself. While doing so it counts **all** Z steps coming from FluidNC with a hardware counter (PCNT) and passes them on, and it keeps track of its own correction as an offset.
- **On deactivation** (M63, arc loss, end of cut) the THC fully moves back its correction offset and only then switches back to pass-through. **FluidNC therefore never loses its Z position** — no re-homing needed.

### Complete system

```
 ┌────────────────┐   Torch start (PhotoMOS, floating)      ┌──────────────────────┐
 │                │ ◄──────────────────────────────────────  │                      │
 │  Hypertherm    │   Arc OK / transfer (contact 12/14)      │   Corgi / FluidNC    │
 │  Powermax 45   │ ─────────────────┬─────────────────────► │  (plasma: arc_ok)    │
 │  SYNC          │                  │                       │                      │
 │  CPC port      │                  │                       │  user out 0 (M62/63) │
 └───────┬────────┘                  │                       └──────┬───────┬───────┘
         │ divided arc voltage       │                              │       │ Z step/dir
         │ 50:1 (pin 6+ / 5−)        ▼                              ▼       ▼
         │                    ┌─────────────────────────────────────────────────┐
         └──────────────────► │                ESP32 THC                        │
           (shielded!)        │  ADS1115 (isolated) · OLED · encoder            │
                              │  State machine · P controller · anti-dive       │
                              └──────────────────────┬──────────────────────────┘
                                                     │ Z step/dir (mux)
                                                     ▼
                                             Z stepper driver
```

---

## 2. Hypertherm Powermax 45 SYNC interface

The Powermax 45 SYNC needs the **CPC machine interface** (factory-fitted on variants 088571/088572/088583; the internal **voltage divider board** is only included in some variants — check, and have Hypertherm retrofit it if needed). You also need the Hypertherm **machine interface cable** (CPC connector, version with open ends/spade terminals or D-sub).

### CPC port — signals used

| CPC pin | Signal | Direction | Connects to |
|---|---|---|---|
| 3 + 4 | **Torch start** (ignition), 18 V DC open circuit, needs a potential-free contact | Input | PhotoMOS contact on the THC board, driven by the Corgi (FluidNC `PlasmaSpindle: enable_pin`); E-stop NC contact in series |
| 5 (−) + 6 (+) | **Divided arc voltage** from the internal divider | Output | THC analog input (shielded cable!) |
| 12 + 14 | **Arc transfer / arc OK** (relay contact, max. 120 V AC / 1 A) | Output | Optocoupler loop → ESP32 **and** Corgi |
| 13 | Protective earth | — | — |

> **Please verify:** Before connecting, check the pinout against the connection diagram in the Hypertherm manual (Powermax45 SYNC Operator Manual 811470 or SYNC Mechanized Cutting Guide 810480). The Hypertherm cable is color-coded (green/black = start, red/black = transfer, white+/black− = voltage).

### Internal voltage divider

- Ratios set by DIP switch (on the fan side): 20:1, 21.1:1, 30:1, 40:1, **50:1 (factory setting — leave it there)**
- Maximum ~**15 V** at the output (open circuit), typically 2–4 V while cutting at 50:1
- The divider is a **non-isolated** resistive divider of the raw arc voltage → that is why the measurement in the THC is **galvanically isolated** (see section 3)

### Target voltage

The target voltage comes from the **cut chart** in the manual (per material, sheet thickness, current, consumable set), roughly 120–135 V at 45 A on mild steel. It can be set on the THC with the rotary encoder in 0.5 V steps. Rule of thumb for worn electrodes: the voltage rises → raise the target slightly, otherwise the torch dives.

---

## 3. THC electronics (board Rev A)

All electronics sit on a dedicated board (`pcb/`, 150 × 100 mm, 2 layers, 68 parts, THT + plug-in modules). Schematic: `pcb/THC_schematic.pdf`; assembly and terminal assignments: `pcb/README.md`; illustrated explanation for beginners: `board_explained.html`. The following sections explain the function blocks.

### 3.1 Analog front end (galvanically isolated)

The divided arc voltage (0…~6 V while cutting, up to 15 V open circuit) is measured on the **isolated measurement side** by an ADS1115 module (16 bit, 860 SPS). The isolation is done digitally on the I2C bus:

```
X7.1 CPC 6 (+) ──[R24 100k]──┬──────────┬── ADS1115 A0        ADS1115 module (J4, 0x48)
                             │          │                     VDD = 3V3_ISO
                         [R25 100k] [C9 10n C0G]
                             │          │
X7.2 CPC 5 (−) ──────────────┴──────────┴── A1 = GND_ISO
                                                   │ SDA/SCL_ISO
5 V ──► U8 TMA 0505S (1 kV) ──► 5V_ISO ──► U9 LP2950-3.3 ──► 3V3_ISO
                                     U10 ISO1540 (chip, slot underneath)
                                                   │ SDA1/SCL1
                                     ESP32 GPIO18/19 (separate I2C bus!)
```

- **R24/R25 = 100 kΩ (1 %)** form a 2:1 pre-divider → total ratio **100:1** (menu item "V scale" = 100, German "V-Skalierung"). 80–200 V arc voltage thus appear as 0.8–2.0 V at the ADC. On overvoltage, R24 limits the current into the ADC input to ~0.1 mA — the internal protection diodes of the ADS1115 are enough for that; external clamp diodes would distort the measurement with their leakage current.
- **LP2950 on the measurement side:** at this low load, the unregulated DC/DC converter delivers well above 5 V. The regulator keeps the ADS1115 and the isolator safely at 3.3 V.
- **TMA 0505S:** there is 3.6 mm creepage distance between input and output pins (pins 3 and 5 are missing from the package).
- **Separate I2C bus (Wire1, GPIO18/19):** the OLED is on the other bus. That way a disturbed measurement bus does not take down the display, and OLED accesses do not block the control loop. The firmware checks the ADC configuration every second and restarts it if needed.
- **Isolation on the board:** island at the bottom right. Clearance between the GND and GND_ISO copper areas ≥ 4 mm, track keep-out channel, milled slot under the ISO1540. DRC rule: 2.5 mm between measurement side and the rest. Mounting hole H5 on the island only with a nylon screw.
- Feed line: **shielded 2-core cable**, shield connected to protective earth at the plasma unit end only.

### 3.2 Digital inputs/outputs

The control signals to the Corgi go through optocouplers (PC817) or a PhotoMOS solid-state relay. The Corgi outputs are **5 V logic outputs** (not MOSFETs).

| Signal | Terminal | Circuit |
|---|---|---|
| THC enable (user out 0, `M62/M63 P0`) | X3.1 EN+ / X3.2 EN− | 470 Ω + PC817 (U4) → GPIO26 (10k pullup) |
| Torch start (`PlasmaSpindle: enable_pin`) | X3.3 TRCH+ / X3.4 TRCH− | 150 Ω → start filter C6 100 µF ∥ R21 4.7 kΩ → red LED D11 → LED of the PhotoMOS U7 (TLP222A) |
| Torch start contact to the Powermax | X5.1 CPC3 / X5.2 CPC4 | Output of the PhotoMOS U7 — **potential-free contact**, 60 V / 0.5 A, ≤ 2 Ω |
| Arc OK to FluidNC | X3.5 AOK-C / X3.6 AOK-E | Transistor of PC817 (U6), collector → Corgi input, emitter → Corgi GND |
| Arc OK contact from the Powermax | X5.3 CPC12 / X5.4 CPC14 | 5 V → 180 Ω → contact → LEDs of U5 and U6 in series (≈ 14 mA) |
| E-stop | — (external) | Separate normally closed contact of the E-stop **in the line CPC 3 → X5.1** |

- **Why PhotoMOS instead of a relay:** the Powermax start circuit only carries 18 V and a few mA. Normal power relays need ~100 mA minimum load, otherwise the contacts oxidize and at some point the torch no longer fires. The PhotoMOS is an electrically equivalent, potential-free contact (two MOSFETs, bidirectional, ~1 µA leakage current) without mechanics — and it replaces relay, transistor, flyback diode and three resistors.
- **Start filter:** C6 first has to charge through R20 to ~3 V before the LED chain conducts (≈ 15 ms). Short level spikes on a Corgi output during boot do not fire the torch. R21 discharges C6 so the filter also works after switching off or with an open cable. The Corgi output must briefly supply ~30 mA at switch-on and ~8 mA continuously (the red LED lights up brightly).
- **E-stop in the start circuit:** a normally closed contact directly in the line to the Powermax shuts off the torch, independently of board, Corgi and PhotoMOS — this also covers a PhotoMOS that has failed shorted. Without an E-stop contact: connect the line straight through.
- For 12/24 V signals instead of 5 V: increase R16 to 1.5 kΩ or 2.7 kΩ respectively (enable); the torch input is designed for 5 V.

### 3.3 Step/dir path

```
X2.1 Corgi Z-STEP ──┬──────────────────────► U2 74ACT157 1A ─┐
                    └─[10k]─┬─► GPIO36 (PCNT)                │ 1Y ─[33Ω]─► X4.1 PUL
                          [20k]─► GND                        │ 2Y ─[33Ω]─► X4.2 DIR
X2.2 Corgi Z-DIR  ──┬──────────────────────► 2A              │ X4.3 GND, X4.4 +5V
                    └─[10k/20k]─► GPIO39                     │
X2.3/X2.4 X-/Y-STEP ─[10k/20k]─► GPIO34/35 (corner lock)     │
GPIO16 / GPIO17 ──┬────────────────────────► 1B / 2B ────────┘
                [47k] (R15/R30) ─► GND: defined level while the ESP32 is in reset
GPIO4 ─[1k]─┬─────────────► SELECT (LOW = A = FluidNC)
          [10k]─► GND
            └─[1k]─► GPIO13 (read-back)
```

- **74ACT157** (±24 mA): it drives the optocoupler inputs of DM542/TB6600/CL57T reliably. A 74HCT157 or 74HCT257 (only ±4 mA) will do as a stopgap. TI supplies the DIP version as **CD74ACT157E**.
- **Fail-safe:** the 10 kΩ pulldown sets the switch to FluidNC as soon as the ESP32 goes silent (unpowered, booting, reset). If the firmware hangs, the task watchdog restarts the ESP32 after 1 s. Via GPIO13 the firmware checks whether the switch really changed over; on an error it locks the THC until the knob is held for 2 s.
- **The FluidNC step must be active HIGH** (idle level LOW). Otherwise every mux changeover creates an edge.
- The Z **enable** signal runs unchanged directly from the Corgi to the driver (it is not muxed).

### 3.4 Controls / display / power supply

- **Power supply:** X1 24 V → polyfuse 0.5 A → reverse polarity protection 1N5819 → **Traco TSR 1-2450** (switching regulator, 6.5–36 V input, 7805 pinout, no adjustment needed) → 5 V. The 3.3 V comes from the regulator on the ESP32 DevKit (for logic, isolator side 2, OLED).
- **Control panel remote-mounted** via the 10-pin boxed header J5 and a ribbon cable (up to about 1 m, see `CONTROL_PANEL.md`): OLED 2.42″ SSD1309 (I2C, probably 0x3C) and rotary encoder EC11. Pinout in `pcb/README.md`. The I2C pull-ups are on the OLED module, the encoder pull-ups (10k) on the main board. **Run a KY-040 module on 3.3 V only.**
- Green LED = 5 V present. Red LED = torch start active. ESP32 onboard LED (GPIO2): off = THC off · blinking = waiting/hold/retract · on = actively controlling · fast blinking = mux error.

### 3.5 Complete ESP32 pinout

| GPIO | Function | Direction | Note |
|---|---|---|---|
| 21 / 22 | I2C bus 0: OLED | — | via J5 |
| 18 / 19 | I2C bus 1: ADS1115 (0x48) behind ISO1540 | — | separate bus |
| 32 / 33 / 25 | Encoder A / B / button | Input | 10k pullups on the board |
| 26 | THC enable (opto) | Input | active low |
| 27 | Arc OK (opto) | Input | active low |
| 36 / 39 | Z step / Z dir from FluidNC | Input | 10k/20k divider, PCNT |
| 34 / 35 | X step / Y step from FluidNC | Input | 10k/20k divider, PCNT (corner lock) |
| 16 / 17 | Z step / Z dir from the THC | Output | to mux input B (47k pulldowns) |
| 4 | Mux SELECT | Output | 10k pulldown |
| 13 | Mux read-back | Input | SELECT level |
| 2 | Status LED | Output | onboard |

---

## 4. Bill of materials (BOM)

KiCad generates the complete BOM of the board from the schematic: `pcb/fabrication/THC_BOM.csv`. How to order is described in `PARTS_LIST.md`. In addition you need:

| Part | Note |
|---|---|
| Board (Gerber `pcb/fabrication/THC_gerber.zip`) | e.g. JLCPCB/Aisler/PCBWay, 2 layers, 1.6 mm, HASL |
| ESP32 DevKit 30-pin (already on hand) | Measure the row spacing: 25.4 mm → fit J2, 22.86 mm → fit J3 |
| ADS1115 module (HW-198, Joy-IT DEBO ADC 16BIT or similar) | 10 pins in a single row: VDD GND SCL SDA ADDR ALRT A0…A3. Adafruit 1085 (current version, 2 × 6 pins) does not fit |
| OLED 2.42″ SSD1309 I2C + EC11 encoder | Front panel, via ribbon cable to J5 |
| E-stop auxiliary contact (normally closed) | for the line CPC 3 |
| Shielded cable, metal enclosure, cable glands | Enclosure inside ≥ 155 × 105 mm |
| Hypertherm CPC machine interface cable | as before |

---

## 5. Firmware (folder `firmware/`)

PlatformIO project (Arduino framework). Structure and operation: see `firmware/README.md`. Key points:

- **40 kHz step generator** in a timer ISR (pure integer math, Q28 fixed point) with acceleration ramp, max. 20,000 steps/s
- **PCNT hardware counters** for Z (direction-aware) and X/Y (corner lock). The limit reset is corrected, and every changeover is checked for plausibility
- **State machine:** OFF → WAIT ARC → PIERCE → ACTIVE ⇄ HOLD → RETRACT → OFF (German on the OLED: AUS, WARTE ARC, PIERCE, AKTIV, HOLD, RUECKZUG)
- **`M63` during the cut = HOLD** (freeze height). The offset is only removed after arc off, and **never by actively moving down**
- **P controller** with deadband; travel upwards max. 8 mm, **downwards max. 3 mm** (adjustable)
- **Anti-dive** via dV/dt **and corner lock** via the measured XY speed
- **Safety:** task watchdog (restart → pulldown switches to FluidNC), mux read-back with latched error, ADC configuration check
- All parameters adjustable in the OLED menu (only when the THC is off), stored in flash (NVS, with plausibility limits). Status log and console commands over USB serial (115200)
- **Wi-Fi (optional):** WebSocket for Kerf (status 10× per second, process values settable while the THC is off). Credentials via the serial console (`wifi <name> <password>`)
- **Texts in English or German:** menu item "Sprache/Language", serial `lang de|en`; a new device starts in English (build flag `THC_DEFAULT_LANG`)
- **PC tests** (`firmware/test_host/`): compile the real state machine and step generator against mocked hardware (position accuracy, retract, counter overflow, signal timing …), plus the WebSocket protocol, the texts and the console commands

The firmware is built with PlatformIO (espressif32 6.7.0). The control loop runs on core 1, Wi-Fi and WebSocket (`net.cpp`, `remote.cpp`) on core 0, so the network does not disturb the control.

---

## 6. FluidNC configuration and CAM

The file `fluidnc_plasma_snippet.yaml` contains the configuration excerpt (plasma spindle `PlasmaSpindle:` with `enable_pin`/`arc_ok_pin`/`arc_wait_ms` as well as `user_outputs.digital0_pin` for the THC enable line) and a commented G-code example.

**Sequence per cut (to be generated by the post processor):**

1. `G38.2` probe the sheet (floating head switch or ohmic sensing), `G92 Z0`
2. `G0 Z<pierce height>` (cut chart)
3. `M3` → FluidNC fires the torch and **waits for arc OK itself**
4. `G4 P<pierce delay>` (cut chart), then `G1 Z<cut height>`
5. **`M62 P0`** → THC active (the THC also waits internally for arc OK + its own pierce delay — an M62 that comes "too early" is harmless)
6. Cut the contour
7. **`M63 P0`** → THC off (height frozen), `M5`, **retract upwards** (`G0 Z15`): the THC offsets a positive offset against this move

**CAM rules (SheetCam & co.):**

- **Freeze** the THC (`M63`, the THC then holds the height) for: holes/contours smaller than ~32 mm, very short segments, clusters of corners — there the feed rate drops, the voltage rises, and without a lock the torch dives (the firmware's anti-dive is only the second safety net)
- Always take cutting speed, cut height, pierce height, pierce delay and **target voltage** from the Hypertherm cut chart

---

## 7. Commissioning

1. **Check the electrics (without plasma):** power supply, I2C devices found (serial log), mux default = pass-through (Z can be jogged from FluidNC, also with the ESP32 unpowered).
2. **Calibration:** bench power supply (e.g. 3.00 V) on the divider input of the THC (instead of CPC 5/6) → the display must show 3.00 V × 100 = 300 V…, or with a realistic 1.3 V → 130 V; otherwise adjust "V scale" (V-Skalierung) / "V offset" (V-Offset) in the menu. Alternatively, calibrate during a real cut against a multimeter on the divider output.
3. **Direction test (without plasma):** set enable by hand, bridge the arc OK loop, apply a voltage above target to the ADC input → Z must move **down**. If it moves up: invert `DIR_UP_LEVEL` in `thc_config.h`.
4. **Reset test (without plasma):** bring the THC into `ACTIVE` (AKTIV) with enable + bridged arc OK loop, then reset the ESP32 with the EN button → Z must immediately be joggable from FluidNC again.
5. **Dry run:** cutting program without torch; check mux changeover, retract and position accuracy (Z position in FluidNC identical before/after).
6. **First cut:** start conservatively — Gain 0.2, Deadband 3 V, Max. up 5 mm — then raise the gain until the kerf stays even without Z "pumping".

---

## 8. Safety

- The **raw arc voltage is up to ~300 V DC** (open circuit) and is lethal. Only work on the divided CPC output, never measure directly at the electrode/workpiece. Work on the CPC connection only with the mains plug pulled.
- The Powermax starts by **blowback** (no HF igniter) — still: put the THC electronics in a **metal enclosure**, shield the measurement cable, route signal cables separately from motor and ground cables, star grounding.
- Leave `off_on_alarm: true` in FluidNC: every alarm shuts off the torch. The E-stop must disconnect the machine **and** the torch start circuit — independently of the THC.
- Mux pulldown and task watchdog (section 3.3) are safety details: without them a crashed ESP32 could "own" the Z axis.
- The E-stop needs its own normally closed contact in the start line CPC 3 (section 3.2). It shuts off the torch independently of board and Corgi — test before the first cut: E-stop pressed, `M3` → no continuity CPC 3 ↔ CPC 4.
- I am no substitute for a qualified electrician — if in doubt, have the mains and plasma side checked; according to Hypertherm the machine interface should be installed by qualified personnel.

---

## 9. Sources

- Hypertherm *Powermax45/65/85/105 SYNC Mechanized Cutting Guide* 810480 (CPC signals, divider ratios, DIP switches)
- Hypertherm *Powermax45 SYNC Operator Manual* 811470 (cut charts, target voltages)
- FluidNC wiki: Corgi controller, *Plasma Spindle and THC*, *User Outputs* (M62–M65)
- Elecrow product page Corgi (I/O specification: 5 V step/dir, MOSFET/5 V outputs, 8 inputs)
