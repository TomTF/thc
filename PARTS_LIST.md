# Parts list ESP32-THC — board Rev A

**Project:** torch height controller for a plasma CNC (see `BUILD_GUIDE.md` and `pcb/README.md`)
**As of:** 2026-11-19 — ordering route: component kit (Amazon) + DigiKey + ESP32 and display (Amazon) + board (JLCPCB). Whatever is still missing after that is listed under "Still open".
The search terms have **not been rechecked for availability**. At Reichelt/Mouser, cross-check briefly before ordering. The complete BOM generated from the schematic is in `pcb/fabrication/THC_BOM.csv`.

---

## ✅ ESP32 (Amazon, ordered on 2026-11-13)

| Part | Product | Note |
|---|---|---|
| ESP32 DevKit (WROOM-32), **30 pins** | [ESP32 NodeMCU USB-C, 2-pack (CH340), €14.10](https://www.amazon.de/dp/B0DB8CYQBS) | Pin order checked on the product picture: EN, VP, VN, D34 … GND, VIN and D23, D22, TX0 … GND, 3V3 = DOIT layout, matches J1/J2. 30 pins. The **38-pin variants** and the Espressif DevKitC (DigiKey) do **not** fit. On receipt, check the pin order (DOIT) and **measure the row spacing:** 25.4 mm → J2, 22.86 mm → J3 |

## ✅ Display (Amazon)

| Part | Product | Note |
|---|---|---|
| OLED 2.42″ SSD1309, 128×64, I2C, white | [Hailege H-1-1750-IIC-W, €18.14](https://www.amazon.de/dp/B0CJY3VS12) | Variant **IIC** (4 pins), 3–5 V. Pin order on the module GND, VDD, SCL, SDA → by name to J5 (2, 1, 4, 3). Address probably 0x3C, check with an I2C scan at first start. Replaces the 0.96″ OLED. |

## ⏳ Still open (as of 2026-12-04)

| Part | Note |
|---|---|
| **ADS1115 module with 10 pins in a single row** (VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3, "HW-198", blue) | [3 pcs, €9.06](https://www.amazon.de/dp/B0G81ZNN18) or [1 pc ARCELI, €5.53](https://www.amazon.de/dp/B07RGHK4PT), pin order checked on the product picture (2026-12-04). Plugs directly into J4. **Replaces the Adafruit 1085 from the DigiKey order:** its current version (STEMMA QT, since 2022) has two rows of 6 and does not fit J4. Solder in the pin header so the pins stick out on the underside (components on top). |
| Rotary encoder: KY-040 module, 20 pulses / 20 detents | e.g. [5 pcs with knob, €5.96](https://www.amazon.de/dp/B0H6PN39NY). Run it on **3.3 V**. Details: `CONTROL_PANEL.md` |
| ~~Adapter for the control panel~~ | Not needed: split the ribbon cable at the control panel and solder it directly to OLED/KY-040 (`CONTROL_PANEL.md`, variant A). Heat shrink + cable ties are enough. |
| M3 standoffs, **at least one of them nylon** (H5, measurement island) | Nylon set e.g. [YIXISI, 280 pcs](https://www.amazon.de/dp/B0942FV9GQ) |
| Metal enclosure inside ≥ 155 × 105 × 50 mm + brass cable glands M12/M16 | + enclosure or front panel for the control panel (OLED module about 70 × 43 mm) |
| Shielded cable LIYCY 2×0.5 mm² (arc voltage, 2–5 m) + control cable to the Corgi | Shield to PE at the plasma end only |
| Hypertherm CPC cable with open ends | see "Order 3" below, if not already on hand |
| E-stop auxiliary contact (normally closed) for CPC 3 | matching the existing E-stop button |
| Isopropanol + brush | Remove flux residue after soldering (especially around U10/the measurement island) |

## 🧰 Component kit (Amazon, being bought)

[1780-piece electronic component assortment](https://www.amazon.de/dp/B0GWD7W58T) (variant "1780 Stück" (1780 pieces), €43.36 on 2026-11-13).
According to the product pictures it covers these board parts. They have been removed from the DigiKey list:

| Ref | Value | In kit | Note |
|---|---|---|---|
| R2, R4, R6, R8, R13, R17, R19, R32–R34 | 10 kΩ | 20 pcs | |
| R3, R5, R7, R9 | 20 kΩ | 20 pcs | |
| R1, R12, R14 | 1 kΩ | 20 pcs | |
| R21, R26–R29 | 4.7 kΩ | 20 pcs | |
| R15, R30 / R24, R25 / R16 / R20 | 47 kΩ / 100 kΩ / 470 Ω / 150 Ω | 20 pcs each | Metal film 1 % |
| C3, C5, C10, C13–C15 | 100 nF | 10 pcs | Ceramic, pitch possibly 2.5 mm → bend the legs open |
| C9 | 10 nF | 10 pcs | Ceramic, probably not C0G. Good enough for the measurement filter. |
| C6 | 100 µF | 10 pcs (16 V) | Start filter; C4 (also 100 µF) comes as a brand-name part from DigiKey |
| C11, C12 | 10 µF | 10 pcs (50 V) | |
| D1 | 1N5819 | 10 pcs | |
| D11 / D3 | LED 3 mm red / green | 10 pcs each | According to the kit the green LED needs 3.0–3.4 V → D3 lights a bit dimmer with R1 = 1 kΩ (~1.8 mA). |
| U4–U6 (partly) | PC817 | 2 pcs | DigiKey supplies the third one (+ spare). |
| J4 | Female header 1×10 | 1 × 40-pin | cut to 10 pins; not enough for J1/J2 (2 × 15) |

**Not in the kit, still from DigiKey:** 33 Ω (R10, R11), 180 Ω (R18) and **47 µF / 50 V for C1**. The kit only has 47 µF
rated 16 V, and C1 sits on the 24 V: never fit the 16 V type there.

**Deliberately from DigiKey instead of the kit:** the electrolytic capacitors of the 5 V supply, **C2 (22 µF)** and **C4 (100 µF)**, as Panasonic brand-name parts,
because they run continuously for years. The kit capacitors of the same values stay as stock.

## 📦 DigiKey: everything the kit does not cover

Upload `digikey_order.csv` at DigiKey under **"Upload a List"** (BOM Manager; German site: "Liste hochladen"). It now only contains what
the kit does not cover, plus the supply capacitors as brand-name parts (20 lines): the special ICs, optocouplers, PhotoMOS,
PTC, terminals, female headers, IC socket, boxed header with cable parts, R10/R11/R18, C1, C2, C4 and the ADS1115 module,
each **with a small reserve**.

- **Screw terminals:** 14 × 2-pin (Phoenix 1729128, MKDSN 1,5/2-5,08). The 4- and 6-pin terminals are built by plugging these
  together (dovetail guide on the side). Double-check in the cart; if they cannot be plugged
  together, choose the matching 4-/6-pin variants.
- **Total** roughly €85 with reserve and ADS1115 module (estimate) → just above the limit for free shipping (€75).
  Without the ADS1115 module it would be around €70 plus shipping.
- **Not from DigiKey:** ESP32 (see above: DigiKey has no 30-pin DOIT board, only the Espressif DevKitC with 38 pins),
  OLED, rotary encoder, nylon standoffs, enclosure, shielded cable.

## ❌ Dropped compared to the perfboard version

LM2596 buck module, relay module, ready-made ISO1540 module, 74HCT257, perfboards — everything is on the board now.
After the simplification and the review, these are also dropped: 74HC14, relay G5LE/SRD, BC337, P6KE33CA, BAT85, 1N4148, R-78E5.0, B0505S.
**Caution:** the **ISO1541**, previously named as an alternative, does **NOT fit** (there the clock only goes in one direction). It must be an **ISO1540**.
Likewise the **B0505S no longer fits** the U8 footprint (different package and different pin order) — it must be a **Traco TMA 0505S**.

---

## 🏭 Order 0: board

| What | File | Parameters |
|---|---|---|
| PCB 150 × 100 mm | `pcb/fabrication/THC_gerber.zip` | 2 layers, FR4 1.6 mm, 35 µm Cu, HASL (lead-free), green solder mask, white silkscreen. **Note the milling/slot on Edge.Cuts** (isolation slot under U10) |

Suppliers e.g. JLCPCB, PCBWay (cheap, delivery ~1–2 weeks) or Aisler (Germany, faster, more expensive).

---

## 🗄️ Superseded: earlier variant with assortments (as of 2026-11-12)

> Replaced by the component kit and the DigiKey list above. For reference only.

Three orders cover everything. Together the assortments cost around €70 instead of about €8 for the
individual parts, so they are mainly worth it as stock for later projects.

### A) Amazon: assortments

| Assortment | covers | missing / note |
|---|---|---|
| [Miuzei 1/4 W metal film 1 %, 52 values, 1475 pcs](https://www.amazon.de/dp/B0B2CY3SW3) (~€14) | 33 Ω, 150 Ω, 470 Ω, 1k, 4k7, 10k (50 pcs), 47k, 100k | **180 Ω and 20 kΩ missing** → Reichelt (B) |
| [BOJACK ceramic 15 values, 600 pcs](https://www.amazon.de/dp/B07PP7SFY8) (~€11) | 100 nF (6×), 10 nF ±5 % for C9 | 40 pcs per value |
| [BOJACK electrolytics 24 values, 630 pcs](https://www.amazon.de/dp/B07PN5P64W) (~€17) | 47 µF/50 V (C1), 22 µF/25 V (C2), 100 µF/16 V (C4, C6), 10 µF/25 V (C11, C12) | Capacitors smaller than the footprint (e.g. C1 6×11 mm instead of Ø 8 mm) → bend the legs open slightly |
| [glarks DIP socket assortment 6–40 pin, 122 pcs](https://www.amazon.de/dp/B01GOLSUAU) (~€11) | DIP-16 socket for U2 | no DIP-4 → solder the optocouplers in directly |
| [Female header 1×40, 2.54 mm, 10 pcs](https://www.amazon.de/dp/B0GSVXY9ZB) (~€11) | Cut J1, J2/J3 (1×15), J4 (1×10) | flat sockets, not precision round sockets (the ESP32 pins are square) |
| [YIXISI M3 nylon spacers, 280 pcs](https://www.amazon.de/dp/B0942FV9GQ) (~€8) | all 5 mounting holes | Nylon is mandatory for H5, not critical for H1–H4 |

### B) Reichelt: individual parts (search term = Reichelt article number)

| Ref | Article | Qty | Status |
|---|---|---|---|
| U8 | `TMA 0505S` | 1 | in stock, €4.99 |
| U7 | `PAN AQY212EH` (instead of TLP222A, same pinout) | 1 | in stock, €2.00 |
| U4–U6 | `LTV 817` (= PC817) | 3 | in stock, €0.16 |
| F1 | `BOU MF-R050` | 1 | in stock, €0.30 |
| D1 | `1N 5819 TSC` | 1 | in stock, €0.10 |
| D3 / D11 | `LED 3MM GN` / `LED 3MM RT` | 1 each | in stock, €0.07 |
| R18 / R3, R5, R7, R9 | `METALL 180` / `METALL 20,0K` | 1 / 4 | in stock |
| X1, X7 / X4, X5 / X2, X3 | `MKDS 1,5 2 5,08` / `MKDS 1,5 4 5,08` / `MKDS 1,5 6 5,08` (original Phoenix) | 2 each | in stock, together ~€9.80 |
| J5 + cable | `WSL 10G`, `PFL 10` (2×), `AWG 28-10F 3M` | | PFL/cable in stock, WSL without stock information |

Not at Reichelt: **ISO1540** and **74ACT157** (not in the range), **LP 2950 ACZ3,3** and **TSR 1-2450** (currently sold out;
`TSRN 1-2450` is available for €14.10, check the pinout in the datasheet before buying). The `AKL 101-02` terminals
only from 2027-01-19 → use the Phoenix terminals above. The `74HCT 257` is pin compatible but only drives ~4 mA instead of 24 mA → stopgap only.

### C) DigiKey: the four special ICs (all in stock)

| Ref | Article | Status |
|---|---|---|
| U2 | [TI CD74ACT157E](https://www.digikey.de/de/products/detail/texas-instruments/CD74ACT157E/375664) | 358 pcs, €1.57 |
| U10 | [TI ISO1540DR](https://www.digikey.de/de/products/detail/texas-instruments/ISO1540DR/3587222) | 78 pcs, €4.15 |
| U9 | [onsemi LP2950ACZ-3.3G](https://www.digikey.de/de/products/detail/onsemi/LP2950ACZ-3-3G/1476894) (same TO-92 pin order) | 2,152 pcs, €0.78 |
| U1 | [Traco TSR 1-2450](https://www.digikey.de/de/products/detail/traco-power/TSR-1-2450/9383780) | 28,682 pcs, €5.57 |

DigiKey only ships free from €75. Alternative for ISO1540DR (C179739) and LP2950ACZ-3.3G (C233209):
**LCSC**, which can be shipped together with the JLCPCB board order. The CD74ACT157E is currently not available there, though.

---

## 🛒 Reference: complete parts list (Reichelt or similar)

> For reference. Ordering is done via the kit and the DigiKey list above.

### Semiconductors and ICs

| Ref | Part | Qty | Search term | Watch out for |
|---|---|---|---|---|
| U2 | **74ACT157** DIP-16 | 1 (+1) | TI **CD74ACT157E** (Mouser/DigiKey), Reichelt `74ACT 157` | ACT (±24 mA)! Stopgap 74HCT157/257 |
| — | IC socket DIP-16 | 1 | `GS 16P` | recommended |
| U4–U6 | Optocoupler PC817 | 3 (+2) | `PC817` | DIP-4 |
| U7 | **PhotoMOS relay TLP222A** (Toshiba) | 1 (+1) | `TLP 222A` · alternative Panasonic `AQY212EH` | DIP-4, 60 V / 0.5 A. Replaces the earlier relay |
| — | DIP-4 sockets | 4 | `GS 4` (optional) | makes swapping easier |
| U10 | **ISO1540D** (TI, SOIC-8) | 1 | Mouser/DigiKey/LCSC: `ISO1540DR` | **not ISO1541!** The only SMD part, easy to solder by hand |
| U8 | **Traco TMA 0505S** (isolated 5→5 V, 1 W) | 1 | `TMA 0505S` | 1 kV. **B0505S/NME do not fit** |
| U9 | LP2950-3.3, TO-92 | 1 | `LP 2950 ACZ3,3` | Voltage regulator, measurement side |
| U1 | **Traco TSR 1-2450** | 1 | `TSR 1-2450` | Switching regulator 6.5–36 V → 5 V, 7805 format |
| D1 | 1N5819 | 1 | `1N 5819` | Reverse polarity protection |
| D3 / D11 | LED 3 mm green / **red** | 1 each | `LED 3MM GN` / `LED 3MM RT` | D11 red (low forward voltage matters) |
| F1 | PTC fuse 0.5 A, radial | 1 | `MF-R 050` / `RXEF 050` | ≥ 30 V, pitch 5.1 mm |

### Passive components

| Part | Values (qty) | Search term | Note |
|---|---|---|---|
| Metal film resistors 0207, 1 % | 33 Ω (2), 150 Ω (1), 180 Ω (1), 470 Ω (1), 1 kΩ (3), 4.7 kΩ (5), 10 kΩ (10), 20 kΩ (4), 47 kΩ (2), 100 kΩ (2) | `METALL 10,0K` etc. | Pitch 10.16 mm. Packs of 10 are cheaper than single pieces |
| Ceramic capacitors 5 mm pitch | 100 nF (6) | `KERKO 100N` | Decoupling capacitors |
| C9: 10 nF **C0G/NP0** 5 mm pitch | 1 | `KERKO 10N NP0` or film `MKS-2 10N` | Measurement filter, temperature stable |
| Radial electrolytics | 47 µF/50 V Ø8 pitch 3.5 (1), 22 µF/25 V Ø6.3 pitch 2.5 (1), 100 µF/16 V Ø6.3 pitch 2.5 (2), 10 µF/16 V Ø5 pitch 2 (2) | `RAD 47/50` etc. | Mind diameter/pitch; one 100 µF capacitor is the start filter C6 |

### Connectors and mechanics

| Ref | Part | Qty | Search term | Note |
|---|---|---|---|---|
| X1, X7 | Screw terminal 2-pin, 5.08 mm pitch | 2 | `AKL 101-02` / Phoenix `MKDS 1,5/ 2-5,08` | |
| X4, X5 | Screw terminal 4-pin, 5.08 mm pitch | 2 | `MKDS 1,5/ 4-5,08` | or 2× 2-pin plugged together |
| X2, X3 | Screw terminal 6-pin, 5.08 mm pitch | 2 | `MKDS 1,5/ 6-5,08` | or 3× 2-pin |
| J1 + J2/J3 | Female header 1×15, 2.54 mm pitch | 2 | `BL 1X15G 2,54` | ESP32 pluggable |
| J4 | Female header 1×10, 2.54 mm pitch | 1 | `BL 1X10G 2,54` | ADS1115 module |
| J5 | Boxed header 2×5, straight | 1 | `WSL 10G` | Control panel |
| — | IDC socket 10-pin + ribbon cable | 2 + 0.5 m | `PFL 10` / `AWG 28-10F` | Cable to the control panel |
| — | Standoffs M3 × 10 + screws | 4 | `DI 10MM` | Board in the enclosure |
| — | **Nylon** standoff M3 + nylon screw | 1 | `DI 10MM PA` | for H5 on the measurement island |
| — | E-stop auxiliary contact (normally closed) | 1 | matching the existing E-stop button | in the line CPC 3 |

### Modules and control panel (as before)

| Part | Qty | Search term | Note |
|---|---|---|---|
| ADS1115 module | 1 | `HW-198` / `DEBO ADC 16BIT` (Joy-IT) | **10 pins in a single row:** VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3. The current Adafruit 1085 (2 × 6 pins) does **not** fit. |
| OLED 2.42″ SSD1309 I2C | 1 | see "Display" at the top | Replaces the 0.96″ SSD1306 planned earlier; 4-pin I2C, address probably 0x3C |
| Rotary encoder EC11 with button + knob | 1 | `STEC11B03` / `KY-040` | KY-040 on **3.3 V** only |
| Shielded cable 2×0.5 mm² | 2–5 m | `LIYCY 2x0,5` | Shield to PE at the plasma end only |
| Metal enclosure | 1 | `Hammond Alu` | **inside ≥ 155 × 105 mm**, height ≥ 50 mm |
| Cable glands brass M12/M16 | 5–6 | `Kabelverschraubung M12 Messing` (German shop search term: brass cable gland M12) | |

---

## 🏭 Order 3: Hypertherm dealer (unchanged)

| Part | Watch out for |
|---|---|
| CPC machine interface cable | Version with open ends, suitable length. Color code: green/black = torch start, red/black = transfer/arc OK, white(+)/black(−) = divided voltage |
| Voltage divider board (only if not fitted) | Leave the DIP switch on **50:1** |

---

## Short checklist before sending the order

- [ ] **ISO1540** (not ISO1541) and **TMA 0505S** (not B0505S) in the cart?
- [ ] PhotoMOS **TLP222A** (or AQY212EH) and a **red** LED for D11?
- [ ] Multiplexer **74ACT157** / CD74ACT157E (not HC/LS)?
- [ ] Electrolytic capacitors with matching diameter/pitch?
- [ ] Row spacing of the ESP32 board measured (J2 or J3)?
- [ ] Enclosure inside ≥ 155 × 105 mm?
