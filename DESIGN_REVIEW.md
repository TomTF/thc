# THC design review (before the PCB layout)

**As of:** 2026-11-11 · reviewed: `BUILD_GUIDE.md`, `wiring.html`, `PARTS_LIST.md`, `fluidnc_plasma_snippet.yaml`, complete firmware (`firmware/`)
**Cross-checked against sources:** FluidNC source (`Spindles/PlasmaSpindle.h/.cpp`), ESP32Encoder 0.11.7 source, Elecrow product page Corgi

The finding codes are K = critical, H = hardware error, W = important.

## Implementation status (2026-11-12)

| Item | Status |
|---|---|
| K1 PCNT limit reset | ✅ fixed (`unwrap()`, plausibility limit) |
| K2 PCNT unit conflict | ✅ fixed (encoder via GPIO interrupt, ESP32Encoder removed) |
| K3 Retract during the cut | ✅ fixed (M63 → HOLD, direction-dependent offset removal) |
| H1 Torch start | ✅ PhotoMOS solid-state relay on the board, only on active HIGH, start filter against boot spikes |
| H2 Mux drive current | ✅ 74ACT157 |
| H3 E-stop | ✅ separate NC contact in the start line CPC 3 (also covers a defective PhotoMOS) |
| W1 I2C bus | ✅ ADS1115 on its own bus (GPIO18/19), error detection → HOLD |
| W2 Mux changeover | ✅ idle check, DIR preset, read-back, counter for edge cases |
| W3 Watchdog | ✅ task WDT (restart → pulldown) + mux read-back with latched error; hardware watchdog removed for simplicity |
| W4 Enable input | ✅ universal optocoupler input |
| W5 ADC protection | ✅ current limiting via R24 (clamp diodes removed: leakage current), LP2950 on the measurement side, ADC configuration check |
| W6 Corner lock | ✅ X/Y tap on the board + firmware (menu "Steps/mm XY") |
| W7 FluidNC snippet | ✅ changed to `PlasmaSpindle:` — **test on the machine** |
| Minor items | ✅ Vmax clamp, NVS only in AUS (off), docs on pierce delay/KY-040 |

The firmware compiles without errors and passes the PC simulation test (90 checks). It has **not** yet been tested on real hardware.

## Independent reviews (2026-11-12)

Two rounds, each with a different AI model for hardware and firmware, without giving it our own assessment.

| Finding | Result |
|---|---|
| Step generator oscillates by ±1 step after every target (518 pulses for 1 step) | **confirmed** in the PC test, fixed (stop at target, Q28 fixed point) |
| ADS1115 in single-shot mode after interference → frozen reading | fixed (read back configuration every second) |
| Same limit up and down (8 mm) → nozzle can go into the sheet | fixed (3 mm down) |
| Mux error not latched, changeover attempts every 5 ms | **confirmed** in the PC test, fixed (latch, acknowledge by 2 s press) |
| R-78E only up to 28 V | U1 → TSR 1-2450 (36 V) |
| Mux inputs float during ESP32 reset | Pulldowns R15/R30 |
| Power relay needs ~100 mA minimum load, start circuit has a few mA | PhotoMOS instead of relay |
| E-stop terminal X6 carried 5 V from the board; does not cover a welded relay | E-stop in the start line CPC 3 |
| Isolation on the DC/DC only 0.8 mm between the pins | TMA 0505S (3.6 mm) |
| BAT85 leakage current distorts the measurement | D12/D13 removed |
| Start filter without discharge resistor, too little LED current with a weak output | R21 4.7 kΩ, R20 150 Ω, C6 100 µF, red LED |
| Fabrication data out of date | Export as a script (`pcb/gen/export_fab.sh`) |

Open (can only be checked on the bench): real I2C behavior, concurrency, a FluidNC step exactly at the moment of changeover, drive capability of the Corgi output for TRCH+, input circuit of the Corgi for AOK.

**Conclusion:** The basic concept is sound: step/dir mux with fail-safe pulldown, isolated measurement via ADS1115 and I2C isolator, PCNT step counting and retract before handover. But there are **3 critical firmware errors** (two of which can lead to a crash into the sheet) and **2 hardware errors** in the torch start and enable drive, because the Corgi has no MOSFET outputs. Several points can be solved directly in the PCB.

---

## 🔴 Critical

### K1 — PCNT counter: limit reset causes a phantom jump of ±32,767 steps
`step_engine.cpp:50-65`: the delta calculation assumes a 16-bit **wrap**. The ESP32 PCNT, however, **jumps back to 0** when it reaches `counter_h_lim`/`l_lim`. This results in `(int16)(0 − 32767) = −32767`.
- In state AUS (off) this is only a bookkeeping error.
- In ACTIVE/RETRACT (AKTIV/RUECKZUG) the value goes to the step generator via `moveRelative(fnDelta)`. At 400 steps/mm the THC then wants to move **≈ 82 mm**.
- This happens when the Z machine position has swept more than 82 mm since boot and FluidNC steps are being passed through at exactly that moment, for example on the `G0 Z15` right after `M63`.

**Fix:** count the H_LIM/L_LIM event with its own ISR into a 32-bit accumulator, or reset the counter consistently after every read. Plus a plausibility limit for `fnDelta` per 5 ms cycle (e.g. > 2000 → error, mux to FluidNC).

### K2 — PCNT unit 0 used twice (encoder ↔ Z step counter)
ESP32Encoder 0.11.7 automatically takes the first free unit: `unit = (pcnt_unit_t) index`, i.e. **unit 0**. The library also installs an ISR service with H_LIM/L_LIM events on unit 0 (this is visible in the library source code). `Ui::begin()` runs before `StepEngine::begin()`. `pcntInit()` then overwrites unit 0 with the Z step pins.
→ The encoder is dead, and the encoder ISR interferes with the step counter. This problem combines with K1.

**Fix:** use a fixed unit for the step counter, such as `PCNT_UNIT_7`. Better is a uniform driver: read the encoder via GPIO interrupt instead of PCNT.

### K3 — `M63` in the middle of a cut triggers a retract with the arc burning → torch dives into the sheet
`thc_controller.cpp:122` + `134-145`: if only enable drops, the THC immediately goes to RETRACT (RUECKZUG) and moves the offset to 0 at up to 12 mm/s. The build guide, however, explicitly recommends `M63` **before corners and small contours**, i.e. during the cut. If the THC has corrected +5 mm upwards because of a wavy sheet, it moves the torch 5 mm down into the material on `M63`.
The same happens on arc loss or end of cut: a **positive** offset is actively moved **downwards** with the arc off. Tipped-up parts can then cause a collision.

**Fix (state logic):**
- Enable gone and arc OK still active → **HOLD**: freeze the height, keep passing FluidNC steps through, no retract.
- Only once the arc is off: offset < 0 (the THC has lowered) → move up immediately, that is safe. Offset > 0 (the THC has raised) → **do not actively move down**, but offset it against FluidNC's next upward move (suppress these steps until the offset is 0). Only then switch the mux.

---

## 🟠 Hardware errors

### H1 — Corgi has **no MOSFET outputs**, but 4× 5 V logic outputs
According to Elecrow these are *"four 5V channels … Digital or PWM"*. The docs assume a "Corgi MOSFET output" for torch start. With the ordered **low-trigger relay module** this means:
- Output LOW (i.e. idle state or M5) → relay **on** → **torch fires**.
- If this is inverted with `:low` in FluidNC, the pin is undefined or low during boot/reset until the configuration is loaded. Then **firing at power-up** is possible.

**Fix (PCB):** a dedicated relay driver, **active high**: 5 V logic → optocoupler → transistor → relay with flyback diode. Pulldown at the input, relay only pulls in on an active HIGH. An **E-stop contact in series with the relay coil** gets a terminal (see H3).

### H2 — 74HCT157 drives optocoupler inputs of step drivers only marginally
HCT is specified for ±4 mA. Typical drivers (DM542, TB6600, CL57T) draw 7–16 mA per input, so the high level sags considerably.
**Fix (PCB):** **74ACT157** (±24 mA, TTL input threshold, so it reliably understands 3.3 V from the ESP32). Alternatively the HCT157 + 74ACT244 as output driver.

### H3 — E-stop does not disconnect the torch start circuit
The build guide requires it (section 8), but the wiring does not provide for it. **Fix (PCB):** a terminal "E-STOP" in series with the relay coil, with a jumper for operation without an E-stop chain.

---

## 🟡 Important

| # | Topic | Problem | Fix |
|---|---|---|---|
| W1 | Shared I2C bus | The OLED on core 1 and the ADS1115 on core 0 share `Wire`. This causes jitter in the control loop and lock contention. If the bus hangs (plasma interference on the isolated side), the display fails too and the loop waits for the Wire timeout every time. | **PCB:** ADS1115/isolator on a **separate I2C bus** (Wire1, GPIO18/19). Firmware: read error → HOLD, bus recovery. |
| W2 | Mux changeover not atomic | If FluidNC steps arrive between reading PCNT and writing SELECT, they are lost or executed twice. Also: if the FluidNC STEP is **inverted** (idle level high), every changeover creates an edge. | Firmware: only switch when PCNT has been idle for ≥ 20 ms, and do read-switch-read in a critical section. Docs: FluidNC step must be active high. |
| W3 | No watchdog | If the control task hangs with mux = THC, the Z axis "belongs" to a dead ESP32. The pulldown only takes effect on reset. | Firmware: task WDT → reset → pulldown. **PCB optional:** heartbeat monoflop (74HC123) on SELECT, so the mux also falls back without a reset. |
| W4 | Enable input | The Corgi output is 5 V logic, so the previous wiring works. A universal input is still more tolerant. | **PCB:** bring LED anode and cathode out to the terminal separately, series resistor on board. Then 5 V/12 V/24 V and open drain all work. |
| W5 | ADC input unprotected | With the wrong DIP setting (20:1) or transients, AIN0 is above VDD+0.3 V. | **PCB:** clamp diodes (BAV199) to 5V_iso/GND_iso, TVS at the terminal input. |
| W6 | Anti-dive only via dV/dt | It does not detect slow deceleration at corners well. | **PCB:** also tap X and Y STEP (level shifter). The firmware can later use this to measure the real XY speed and trigger a "corner lock" when the speed drops (standard on commercial THCs). |
| W7 | FluidNC configuration | In FluidNC the spindle type is called `PlasmaSpindle` and is marked *experimental*. The section `plasma:` in the snippet is very likely the wrong key. Important: **if arc OK drops during the cut, FluidNC raises an alarm itself (AbortCycle).** If arc OK is already active before M3 → alarm. `arc_wait_ms` allows 0–3000. | Change the snippet to `PlasmaSpindle:` and test on the machine. `off_on_alarm` does not appear as a key in the header; please check. |

## ⚪ Minor items

- **Step generator:** Vmax is not limited to 20 kHz. The menu allows 50 mm/s × 6400 steps/mm, which makes the low time of the pulses ≈ 1 µs. Clamp to 0.5 steps/tick.
- **NVS save during the cut:** the target voltage is saved automatically 3 s after turning the knob. A flash write stalls the cache of both cores. Save only in state AUS (off).
- **Pierce delay:** according to the code the timer starts on *enable AND arc OK*, i.e. after `M62`. The docs say "after arc OK". It adds to the `G4` in the G-code.
- **KY-040 encoder module:** has pullups to its `+` pin, which must go to **3.3 V**, not 5 V.
- **ADS1115 input impedance** (~3 MΩ differential at ±4.096 V): with the 50 kΩ source this gives ≈ 1.5 % gain error. Calibration via the menu item "V scale" (V-Skalierung) covers this.

## ✅ Checked and OK

- Control direction, P controller in velocity form, deadband and offset limit
- Mux fail-safe via the 10 kΩ pulldown. GPIO4 is not a strapping pin.
- Level shifter 10k/20k for GPIO36/39. The PCNT glitch filter (1.25 µs) also suppresses the known 80 ns glitch erratum of these pins.
- Arc OK loop: 5 V, 180 Ω, 2× PC817 in series → ≈ 14 mA
- Measurement chain 50:1 × 2:1 = 100:1. Open circuit ≈ 2.6–3 V at the ADC is within the ±4.096 V range. Low-pass ≈ 320 Hz.
- Galvanic isolation via B0505S + ISO1540, shield grounded at one end
- Pinout: all GPIOs used are present on the ordered 30-pin NodeMCU. GPIO18/19 are free for a second I2C bus.
