# Control panel: display + rotary encoder on J5

As of 2026-11-19. Display: Hailege 2.42″ SSD1309 I2C (see `PARTS_LIST.md`).

```
 THC board                   10-pin ribbon cable, ≤ 1 m             Control panel (printed enclosure)
┌──────────────┐   IDC socket ══════════════════════ IDC socket   ┌───────────────────────────────┐
│ J5 boxed     │◄──┘                                          └──►│ Variant B: adapter (optional) │
│ header 2×5   │                                                  │  boxed header 2×5             │
└──────────────┘                                                  │  pin header 1×4 ──Dupont──► OLED
                                                                  │  pin header 1×5 ──Dupont──► KY-040
                                                                  │  2× 4.7 kΩ (I2C pull-ups)     │
                                                                  │  3× 10 nF (optional)          │
                                                                  └───────────────────────────────┘
```

## 1. Rotary encoder

### What it has to do

| Requirement | Why |
|---|---|
| **Incremental encoder (quadrature) with push button**, 5 connections | A/B for turning, button for menu/acknowledge |
| **One full pulse cycle per detent** (e.g. 20 pulses / 20 detents) | The firmware counts 4 edges = 1 detent (`ui.cpp`, `encDelta()`). Encoders with "15 pulses / 30 detents" would only count every second detent. |
| Operation on **3.3 V** | The ESP32 inputs do not tolerate 5 V. |
| Panel mount | Threaded bushing M7 × 0.75 with nut, through a 7 mm hole in the front panel |

### Recommendation: KY-040 module

The KY-040 is an EC11 encoder (20 pulses / 20 detents) on a small board with a pin header and
pull-ups for A/B. It meets all the points and can be screwed through the front panel.

- Example: [5× KY-040 with knob, €5.96](https://www.amazon.de/dp/B0H6PN39NY) (20 pulses/revolution according to the listing).
  Any other KY-040 fits just as well. A pack of five is worth it for spares.
- 6 mm shaft with a flat (D shape). You can also print the knob yourself; make it large (≥ 25 mm) and knurled
  so it can be used with gloves.

**Connections on the KY-040:**

| KY-040 | Function | to J5 | ESP32 |
|---|---|---|---|
| GND | Ground | Pin 8 | GND |
| + | Supply | Pin 9 | **3.3 V** (not 5 V!) |
| SW | Button, closes to GND | Pin 7 | GPIO25 |
| DT | Track B | Pin 6 | GPIO33 |
| CLK | Track A | Pin 5 | GPIO32 |

- The button on the KY-040 has **no pull-up of its own**. R34 on the THC board provides it, as do R32/R33 for A/B.
- If the target value **decreases** when turning clockwise: swap DT and CLK at the adapter.

## 2. Breakout / adapter in the control panel

An adapter is **not needed**. The cable can be split directly (variant A). The adapter (variant B)
is only more convenient if you want OLED and encoder to be pluggable.

### J5 pinout = wires in the ribbon cable

On a ribbon cable, **wire n = pin n**. On the rainbow cable already on hand, **wire 1 is brown**, then red, orange,
yellow, green, blue, violet, gray, white, black (same color code as resistors). Brown wire to pin 1 (triangle on the
socket). On a gray cable, wire 1 is the one marked red.

**Caution:** The colors say nothing about plus and minus. **Red (wire 2) is GND**; plus is brown (1) and white (9).

| Pin / wire | Color | Signal | goes to |
|---|---|---|---|
| 1 | brown | +3V3 | OLED VDD + pull-ups |
| 2 | red | GND | OLED GND |
| 3 | orange | SDA0 (GPIO21) | OLED SDA |
| 4 | yellow | SCL0 (GPIO22) | OLED SCL |
| 5 | green | ENC_A (GPIO32) | KY-040 CLK |
| 6 | blue | ENC_B (GPIO33) | KY-040 DT |
| 7 | violet | ENC_SW (GPIO25) | KY-040 SW |
| 8 | gray | GND | KY-040 GND |
| 9 | white | +3V3 | KY-040 + |
| 10 | black | GND | cut off in variant A; connect to pin 2/8 in variant B |

### Variant A: split the cable directly (recommended, no extra parts)

Crimp an IDC socket only on the THC end. At the control panel end:

1. Split the ribbon cable into two strands over about 10 cm (utility knife in the groove between wire 4 yellow and wire 5 green):
   **wires 1–4 (brown–yellow) → OLED**, **wires 5–9 (green–white) → KY-040**. Cut off wire 10 (black).
2. Strip the wire ends by 3 mm, tin them and solder them directly to the pin headers of the modules
   (assignment as in the table above). One piece of heat shrink per solder joint.
3. **Strain relief:** fix the cable to the enclosure in front of the modules with a cable tie or a printed clamp.
   Otherwise the thin strands (AWG 28) break at the solder joint.

**I2C pull-ups:** test without additional resistors first. Most OLED modules have their own. If the
display shows errors or stays dark:
- solder 2× 4.7 kΩ directly to the OLED's pin header: from VDD to SCL (adjacent pin) and from VDD to SDA
  (the pin after that), or
- lower the I2C clock to 100 kHz in the firmware (see "Cable" below).

Leave out the 10 nF capacitors on the encoder in this variant. The firmware handles bouncing correctly by itself.

### Variant B: adapter on perfboard (pluggable)

Piece of perfboard about 30 × 40 mm:

| Part | Source |
|---|---|
| Boxed header 2×5 (3M 302-S101) | second one from the DigiKey order |
| Pin header 1×4 → OLED, pin header 1×5 → encoder | break off a 1×40 pin header |
| 2× 4.7 kΩ: SDA → +3V3 and SCL → +3V3 | kit |
| optional 3× 10 nF: CLK, DT, SW each to GND, directly at the pin header | kit |
| 9 Dupont cables female–female, 10–20 cm | to the OLED and the KY-040 |

Wire it on the solder side with short wire links according to the table above. Connect pins 2, 8 and 10 (GND)
together, likewise pins 1 and 9 (+3V3).

**Why the pull-ups:** there are none for SDA0/SCL0 on the THC board. The OLED module usually has its own, but
they are often too weak for 1 m of cable at 400 kHz. With an extra 4.7 kΩ (in parallel with those on the module) the
edges stay steep enough. The ESP32 can easily sink the current (≤ 2 mA).

**Why the 10 nF:** together with the 10 kΩ pull-ups on the THC board they smooth interference spikes on the long
cable (time constant 0.1 ms; when turning, the edges come at most every few milliseconds). The firmware
already copes with bouncing by itself; the capacitors are a reserve for the plasma environment.

### Cable

- **Length ≤ 1 m if possible.** If needed, test 1.5 m (the whole DigiKey reel). If the display then shows errors,
  lower the I2C clock in the firmware from 400 kHz to 100 kHz (`ui.cpp`, `Wire.begin(...)`). That makes the
  display a little slower; the control is not affected (it runs in its own task, with measurement on
  a separate I2C bus).
- Do not run the ribbon cable parallel to the torch lead or the motor cables.
- Do not power the OLED with 5 V bypassing pins 1/2: the I2C levels go directly to the ESP32.

## First test

1. Without display and encoder: switch on the THC, check with a multimeter at the IDC socket: pin 1/9 = 3.3 V
   against pin 2, pin 5/6/7 = 3.3 V (pull-ups).
2. Plug in adapter, OLED and encoder. After power-up the OLED briefly shows the start screen: "THC", below it
   "Plasma height control" (German: "Plasma-Hoehenregelung") and "ESP32 / Powermax 45". Then the main screen follows.
3. If it stays dark: check the SDA/SCL wiring (swapped?), then the I2C address with a scan (expected 0x3C).
4. Turn the encoder: the target voltage changes by 0.5 V per detent. If it only changes on every second
   detent, the encoder type is wrong (see requirements above).
5. Short press on the button (THC off) → the menu opens. The last item, "Sprache/Language", switches the
   device texts between German and English (see [firmware/README.md](firmware/README.md#language)).
