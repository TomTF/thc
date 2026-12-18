# Einkaufsliste ESP32-THC — Platine Rev A

**Projekt:** Torch Height Controller für Plasma-CNC (siehe `THC_Baudokument.md` und `pcb/README.md`)
**Stand:** 19.11.2026 — Bestellweg: Bauteile-Kit (Amazon) + DigiKey + ESP32 und Display (Amazon) + Platine (JLCPCB). Was danach noch fehlt, steht unter „Noch offen“.
Die Suchbegriffe sind **nicht neu auf Verfügbarkeit geprüft**. Bei Reichelt/Mouser vor dem Bestellen kurz gegenchecken. Die vollständige, aus dem Schaltplan erzeugte Stückliste steht in `pcb/fertigung/THC_BOM.csv`.

---

## ✅ ESP32 (Amazon, bestellt am 13.11.2026)

| Teil | Produkt | Hinweis |
|---|---|---|
| ESP32 DevKit (WROOM-32), **30 Pins** | [ESP32 NodeMCU USB-C, 2er-Pack (CH340), 14,10 €](https://www.amazon.de/dp/B0DB8CYQBS) | Pinfolge laut Produktbild geprüft: EN, VP, VN, D34 … GND, VIN bzw. D23, D22, TX0 … GND, 3V3 = DOIT-Layout, passt zu J1/J2. 30 Pins. Die **38-Pin-Varianten** und das Espressif DevKitC (DigiKey) passen **nicht**. Nach Erhalt Pinfolge (DOIT) prüfen und **Reihenabstand messen:** 25,4 mm → J2, 22,86 mm → J3 |

## ✅ Display (Amazon)

| Teil | Produkt | Hinweis |
|---|---|---|
| OLED 2,42″ SSD1309, 128×64, I2C, weiß | [Hailege H-1-1750-IIC-W, 18,14 €](https://www.amazon.de/dp/B0CJY3VS12) | Variante **IIC** (4 Pins), 3–5 V. Pinfolge am Modul GND, VDD, SCL, SDA → nach Namen an J5 (2, 1, 4, 3). Adresse vermutlich 0x3C, beim ersten Start per I2C-Scan prüfen. Ersetzt das 0,96″-OLED. |

## ⏳ Noch offen (Stand 04.12.2026)

| Teil | Hinweis |
|---|---|
| **ADS1115-Modul mit 10 Pins in einer Reihe** (VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3, „HW-198“, blau) | [3 Stück, 9,06 €](https://www.amazon.de/dp/B0G81ZNN18) oder [1 Stück ARCELI, 5,53 €](https://www.amazon.de/dp/B07RGHK4PT), Pinfolge auf dem Produktbild geprüft (04.12.2026). Steckt direkt in J4. **Ersetzt das Adafruit 1085 aus der DigiKey-Bestellung:** Dessen aktuelle Version (STEMMA QT, seit 2022) hat zwei 6er-Reihen und passt nicht in J4. Stiftleiste so einlöten, dass die Pins auf der Unterseite herausstehen (Bauteile oben). |
| Drehencoder: KY-040-Modul, 20 Impulse / 20 Rastungen | z. B. [5 Stück mit Knopf, 5,96 €](https://www.amazon.de/dp/B0H6PN39NY). An **3,3 V** betreiben. Details: `Bedienteil.md` |
| ~~Adapter fürs Bedienteil~~ | Nicht nötig: Flachbandkabel am Bedienteil direkt aufteilen und an OLED/KY-040 löten (`Bedienteil.md`, Variante A). Schrumpfschlauch + Kabelbinder genügen. |
| M3-Abstandsbolzen, davon **mindestens einer aus Nylon** (H5, Messinsel) | Nylon-Set z. B. [YIXISI, 280 Stück](https://www.amazon.de/dp/B0942FV9GQ) |
| Metallgehäuse innen ≥ 155 × 105 × 50 mm + Messing-Kabelverschraubungen M12/M16 | + Gehäuse oder Frontplatte fürs Bedienteil (OLED-Modul ca. 70 × 43 mm) |
| Geschirmtes Kabel LIYCY 2×0,5 mm² (Lichtbogenspannung, 2–5 m) + Steuerleitung zum Corgi | Schirm nur plasmaseitig auf PE |
| Hypertherm-CPC-Kabel mit offenen Enden | siehe „Bestellung 3“ unten, falls noch nicht vorhanden |
| Not-Aus-Hilfskontakt (Öffner) für CPC 3 | passend zum vorhandenen Not-Aus-Taster |
| Isopropanol + Pinsel | Flussmittelreste nach dem Löten entfernen (vor allem um U10/die Messinsel) |

## 🧰 Bauteile-Kit (Amazon, wird besorgt)

[1780-Stück-Elektronik-Bauteile-Sortiment](https://www.amazon.de/dp/B0GWD7W58T) (Variante „1780 Stück“, 43,36 € am 13.11.2026).
Laut Produktbildern deckt es diese Platinenteile ab. Sie sind aus der DigiKey-Liste gestrichen:

| Ref | Wert | Im Kit | Hinweis |
|---|---|---|---|
| R2, R4, R6, R8, R13, R17, R19, R32–R34 | 10 kΩ | 20 Stück | |
| R3, R5, R7, R9 | 20 kΩ | 20 Stück | |
| R1, R12, R14 | 1 kΩ | 20 Stück | |
| R21, R26–R29 | 4,7 kΩ | 20 Stück | |
| R15, R30 / R24, R25 / R16 / R20 | 47 kΩ / 100 kΩ / 470 Ω / 150 Ω | je 20 Stück | Metallschicht 1 % |
| C3, C5, C10, C13–C15 | 100 nF | 10 Stück | Keramik, Raster ggf. 2,5 mm → Beinchen aufbiegen |
| C9 | 10 nF | 10 Stück | Keramik, vermutlich nicht C0G. Für den Messfilter reicht das. |
| C6 | 100 µF | 10 Stück (16 V) | Startfilter; C4 (ebenfalls 100 µF) kommt als Markenware von DigiKey |
| C11, C12 | 10 µF | 10 Stück (50 V) | |
| D1 | 1N5819 | 10 Stück | |
| D11 / D3 | LED 3 mm rot / grün | je 10 Stück | Die grüne LED braucht laut Kit 3,0–3,4 V → D3 leuchtet mit R1 = 1 kΩ etwas schwächer (~1,8 mA). |
| U4–U6 (teilweise) | PC817 | 2 Stück | Den dritten (+ Ersatz) liefert DigiKey. |
| J4 | Buchsenleiste 1×10 | 1 × 40-polig | auf 10 Pins kürzen; für J1/J2 (2 × 15) reicht sie nicht |

**Nicht im Kit und weiter bei DigiKey:** 33 Ω (R10, R11), 180 Ω (R18) und **47 µF / 50 V für C1**. Das Kit hat 47 µF nur
mit 16 V, und C1 liegt an den 24 V: dort auf keinen Fall den 16-V-Typ einsetzen.

**Bewusst von DigiKey statt aus dem Kit:** die Elkos der 5-V-Versorgung **C2 (22 µF)** und **C4 (100 µF)** als Panasonic-Markenware,
weil sie jahrelang im Dauerbetrieb laufen. Die Kit-Elkos gleicher Werte bleiben als Vorrat.

## 📦 DigiKey: alles, was das Kit nicht abdeckt

`Bestellung_DigiKey.csv` bei DigiKey unter **„Liste hochladen“** (BOM-Manager) hochladen. Sie enthält nur noch, was
das Kit nicht abdeckt, plus die Versorgungs-Elkos als Markenware (20 Positionen): die Spezial-ICs, Optokoppler, PhotoMOS,
PTC, Klemmen, Buchsenleisten, Fassung, Wannenstecker mit Kabelteilen, R10/R11/R18, C1, C2, C4 und das ADS1115-Modul,
jeweils **mit kleinem Vorrat**.

- **Schraubklemmen:** 14 × 2-polig (Phoenix 1729128, MKDSN 1,5/2-5,08). Die 4- und 6-poligen Klemmen werden daraus
  zusammengesteckt (seitliche Schwalbenschwanz-Führung). Im Warenkorb kurz gegenprüfen; falls sie sich nicht
  aneinanderstecken lassen, die passenden 4-/6-poligen Varianten wählen.
- **Summe** grob 85 € mit Vorrat und ADS1115-Modul (Schätzung) → knapp über der Grenze für kostenlosen Versand (75 €).
  Ohne das ADS1115-Modul wären es rund 70 € plus Versand.
- **Nicht bei DigiKey:** ESP32 (siehe oben: DigiKey führt kein 30-Pin-DOIT-Board, nur das Espressif DevKitC mit 38 Pins),
  OLED, Drehencoder, Nylon-Abstandsbolzen, Gehäuse, geschirmtes Kabel.

## ❌ Entfällt gegenüber der Lochraster-Version

LM2596-Buck-Modul, Relaismodul, ISO1540-Fertigmodul, 74HCT257, Lochrasterplatinen — alles ist jetzt auf der Platine.
Nach der Vereinfachung und dem Review entfallen außerdem: 74HC14, Relais G5LE/SRD, BC337, P6KE33CA, BAT85, 1N4148, R-78E5.0, B0505S.
**Achtung:** Der früher als Alternative genannte **ISO1541 passt NICHT** (der Takt geht dort nur in eine Richtung). Es muss ein **ISO1540** sein.
Ebenso passt der **B0505S nicht** mehr auf den Platz von U8 (anderes Gehäuse und andere Pinfolge) — es muss ein **Traco TMA 0505S** sein.

---

## 🏭 Bestellung 0: Platine

| Was | Datei | Parameter |
|---|---|---|
| Leiterplatte 150 × 100 mm | `pcb/fertigung/THC_gerber.zip` | 2 Lagen, FR4 1,6 mm, 35 µm Cu, HASL (bleifrei), Lötstopp grün, Bestückungsdruck weiß. **Fräsung/Schlitz auf Edge.Cuts beachten** (Trennschlitz unter U10) |

Anbieter z. B. JLCPCB, PCBWay (günstig, Lieferung ~1–2 Wochen) oder Aisler (DE, schneller, teurer).

---

## 🗄️ Überholt: frühere Variante mit Sortimenten (Stand 12.11.2026)

> Ersetzt durch das Bauteile-Kit und die DigiKey-Liste oben. Nur noch zum Nachschlagen.

Drei Bestellungen decken alles ab. Die Sortimente kosten zusammen rund 70 € statt etwa 8 € für die
Einzelteile, lohnen sich also vor allem als Vorrat für spätere Projekte.

### A) Amazon: Sortimente

| Sortiment | deckt ab | fehlt / Hinweis |
|---|---|---|
| [Miuzei 1/4 W Metallschicht 1 %, 52 Werte, 1475 Stück](https://www.amazon.de/dp/B0B2CY3SW3) (~14 €) | 33 Ω, 150 Ω, 470 Ω, 1k, 4k7, 10k (50 Stück), 47k, 100k | **180 Ω und 20 kΩ fehlen** → Reichelt (B) |
| [BOJACK Keramik 15 Werte, 600 Stück](https://www.amazon.de/dp/B07PP7SFY8) (~11 €) | 100 nF (6×), 10 nF ±5 % für C9 | 40 Stück je Wert |
| [BOJACK Elkos 24 Werte, 630 Stück](https://www.amazon.de/dp/B07PN5P64W) (~17 €) | 47 µF/50 V (C1), 22 µF/25 V (C2), 100 µF/16 V (C4, C6), 10 µF/25 V (C11, C12) | Elkos kleiner als der Footprint (z. B. C1 6×11 mm statt Ø 8 mm) → Beinchen leicht aufbiegen |
| [glarks DIP-Sockel-Sortiment 6–40 Pin, 122 Stück](https://www.amazon.de/dp/B01GOLSUAU) (~11 €) | Fassung DIP-16 für U2 | keine DIP-4 → Optokoppler direkt einlöten |
| [Buchsenleiste 1×40, 2,54 mm, 10 Stück](https://www.amazon.de/dp/B0GSVXY9ZB) (~11 €) | J1, J2/J3 (1×15), J4 (1×10) zuschneiden | flache Buchsen, keine Präzisions-Rundbuchsen (ESP32-Stifte sind vierkantig) |
| [YIXISI M3-Nylon-Abstandshalter, 280 Stück](https://www.amazon.de/dp/B0942FV9GQ) (~8 €) | alle 5 Befestigungslöcher | Nylon überall ist für H5 Pflicht, für H1–H4 unkritisch |

### B) Reichelt: Einzelteile (Suchbegriff = Reichelt-Artikelnummer)

| Ref | Artikel | Menge | Stand |
|---|---|---|---|
| U8 | `TMA 0505S` | 1 | ab Lager, 4,99 € |
| U7 | `PAN AQY212EH` (statt TLP222A, gleiche Pinbelegung) | 1 | ab Lager, 2,00 € |
| U4–U6 | `LTV 817` (= PC817) | 3 | ab Lager, 0,16 € |
| F1 | `BOU MF-R050` | 1 | ab Lager, 0,30 € |
| D1 | `1N 5819 TSC` | 1 | ab Lager, 0,10 € |
| D3 / D11 | `LED 3MM GN` / `LED 3MM RT` | je 1 | ab Lager, 0,07 € |
| R18 / R3, R5, R7, R9 | `METALL 180` / `METALL 20,0K` | 1 / 4 | ab Lager |
| X1, X7 / X4, X5 / X2, X3 | `MKDS 1,5 2 5,08` / `MKDS 1,5 4 5,08` / `MKDS 1,5 6 5,08` (Phoenix original) | je 2 | ab Lager, zusammen ~9,80 € |
| J5 + Kabel | `WSL 10G`, `PFL 10` (2×), `AWG 28-10F 3M` | | PFL/Kabel ab Lager, WSL ohne Lagerangabe |

Nicht bei Reichelt: **ISO1540** und **74ACT157** (nicht im Sortiment), **LP 2950 ACZ3,3** und **TSR 1-2450** (z. Zt. ausverkauft;
`TSRN 1-2450` ist für 14,10 € lieferbar, Pinbelegung vor dem Kauf im Datenblatt gegenprüfen). Die `AKL 101-02`-Klemmen
erst ab 19.1.2027 → oben die Phoenix-Klemmen. Der `74HCT 257` ist pinkompatibel, treibt aber nur ~4 mA statt 24 mA → nur Notbehelf.

### C) DigiKey: die vier Spezial-ICs (alle ab Lager)

| Ref | Artikel | Stand |
|---|---|---|
| U2 | [TI CD74ACT157E](https://www.digikey.de/de/products/detail/texas-instruments/CD74ACT157E/375664) | 358 Stück, 1,57 € |
| U10 | [TI ISO1540DR](https://www.digikey.de/de/products/detail/texas-instruments/ISO1540DR/3587222) | 78 Stück, 4,15 € |
| U9 | [onsemi LP2950ACZ-3.3G](https://www.digikey.de/de/products/detail/onsemi/LP2950ACZ-3-3G/1476894) (gleiche TO-92-Pinfolge) | 2 152 Stück, 0,78 € |
| U1 | [Traco TSR 1-2450](https://www.digikey.de/de/products/detail/traco-power/TSR-1-2450/9383780) | 28 682 Stück, 5,57 € |

DigiKey liefert erst ab 75 € versandkostenfrei. Alternative für ISO1540DR (C179739) und LP2950ACZ-3.3G (C233209):
**LCSC**, das sich mit der JLCPCB-Platinenbestellung zusammen verschicken lässt. Der CD74ACT157E ist dort aber derzeit nicht lieferbar.

---

## 🛒 Referenz: vollständige Bauteilliste (Reichelt o. ä.)

> Zum Nachschlagen. Bestellt wird über das Kit und die DigiKey-Liste oben.

### Halbleiter und ICs

| Ref | Teil | Menge | Suchbegriff | Worauf achten |
|---|---|---|---|---|
| U2 | **74ACT157** DIP-16 | 1 (+1) | TI **CD74ACT157E** (Mouser/DigiKey), Reichelt `74ACT 157` | ACT (±24 mA)! Notbehelf 74HCT157/257 |
| — | IC-Fassung DIP-16 | 1 | `GS 16P` | empfohlen |
| U4–U6 | Optokoppler PC817 | 3 (+2) | `PC817` | DIP-4 |
| U7 | **PhotoMOS-Relais TLP222A** (Toshiba) | 1 (+1) | `TLP 222A` · Alternative Panasonic `AQY212EH` | DIP-4, 60 V / 0,5 A. Ersetzt das frühere Relais |
| — | DIP-4-Fassungen | 4 | `GS 4` (optional) | erleichtert Tausch |
| U10 | **ISO1540D** (TI, SOIC-8) | 1 | Mouser/DigiKey/LCSC: `ISO1540DR` | **nicht ISO1541!** Einziges SMD-Teil, gut von Hand lötbar |
| U8 | **Traco TMA 0505S** (isoliert 5→5 V, 1 W) | 1 | `TMA 0505S` | 1 kV. **B0505S/NME passen nicht** |
| U9 | LP2950-3.3, TO-92 | 1 | `LP 2950 ACZ3,3` | Spannungsregler Messseite |
| U1 | **Traco TSR 1-2450** | 1 | `TSR 1-2450` | Schaltregler 6,5–36 V → 5 V, 7805-Format |
| D1 | 1N5819 | 1 | `1N 5819` | Verpolschutz |
| D3 / D11 | LED 3 mm grün / **rot** | je 1 | `LED 3MM GN` / `LED 3MM RT` | D11 rot (niedrige Durchlassspannung wichtig) |
| F1 | PTC-Sicherung 0,5 A, radial | 1 | `MF-R 050` / `RXEF 050` | ≥ 30 V, Raster 5,1 mm |

### Passive Bauteile

| Teil | Werte (Menge) | Suchbegriff | Hinweis |
|---|---|---|---|
| Metallschicht-Widerstände 0207, 1 % | 33 Ω (2), 150 Ω (1), 180 Ω (1), 470 Ω (1), 1 kΩ (3), 4,7 kΩ (5), 10 kΩ (10), 20 kΩ (4), 47 kΩ (2), 100 kΩ (2) | `METALL 10,0K` usw. | Raster 10,16 mm. Je 10er-Pack ist günstiger als Einzelstücke |
| Keramik-Kondensatoren RM 5 | 100 nF (6) | `KERKO 100N` | Abblock-Kondensatoren |
| C9: 10 nF **C0G/NP0** RM 5 | 1 | `KERKO 10N NP0` oder Folie `MKS-2 10N` | Messfilter, temperaturstabil |
| Elkos radial | 47 µF/50 V Ø8 RM 3,5 (1), 22 µF/25 V Ø6,3 RM 2,5 (1), 100 µF/16 V Ø6,3 RM 2,5 (2), 10 µF/16 V Ø5 RM 2 (2) | `RAD 47/50` usw. | Durchmesser/Raster beachten; ein 100-µF-Elko ist der Startfilter C6 |

### Steckverbinder und Mechanik

| Ref | Teil | Menge | Suchbegriff | Hinweis |
|---|---|---|---|---|
| X1, X7 | Schraubklemme 2-pol. RM 5,08 | 2 | `AKL 101-02` / Phoenix `MKDS 1,5/ 2-5,08` | |
| X4, X5 | Schraubklemme 4-pol. RM 5,08 | 2 | `MKDS 1,5/ 4-5,08` | oder 2× 2-pol. aneinandergesteckt |
| X2, X3 | Schraubklemme 6-pol. RM 5,08 | 2 | `MKDS 1,5/ 6-5,08` | oder 3× 2-pol. |
| J1 + J2/J3 | Buchsenleiste 1×15, RM 2,54 | 2 | `BL 1X15G 2,54` | ESP32 steckbar |
| J4 | Buchsenleiste 1×10, RM 2,54 | 1 | `BL 1X10G 2,54` | ADS1115-Modul |
| J5 | Wannenstecker 2×5, gerade | 1 | `WSL 10G` | Bedienteil |
| — | Pfostenbuchse 10-pol. + Flachband | 2 + 0,5 m | `PFL 10` / `AWG 28-10F` | Kabel zum Bedienteil |
| — | Abstandsbolzen M3 × 10 + Schrauben | 4 | `DI 10MM` | Platine im Gehäuse |
| — | **Nylon**-Abstandsbolzen M3 + Nylonschraube | 1 | `DI 10MM PA` | für H5 auf der Messinsel |
| — | Not-Aus-Hilfskontakt (Öffner) | 1 | passend zum vorhandenen Not-Aus-Taster | in die Leitung CPC 3 |

### Module und Bedienteil (wie bisher)

| Teil | Menge | Suchbegriff | Hinweis |
|---|---|---|---|
| ADS1115-Modul | 1 | `HW-198` / `DEBO ADC 16BIT` (Joy-IT) | **10 Pins in einer Reihe:** VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3. Das aktuelle Adafruit 1085 (2 × 6 Pins) passt **nicht**. |
| OLED SSD1306 0,96″ I2C | 1 | `SSD1306 OLED 0,96` | 4-Pin-I2C-Variante, 0x3C |
| Drehencoder EC11 mit Taster + Knopf | 1 | `STEC11B03` / `KY-040` | KY-040 nur an **3,3 V** |
| Geschirmtes Kabel 2×0,5 mm² | 2–5 m | `LIYCY 2x0,5` | Schirm nur plasmaseitig auf PE |
| Metallgehäuse | 1 | `Hammond Alu` | **innen ≥ 155 × 105 mm**, Höhe ≥ 50 mm |
| Kabelverschraubungen Messing M12/M16 | 5–6 | `Kabelverschraubung M12 Messing` | |

---

## 🏭 Bestellung 3: Hypertherm-Händler (unverändert)

| Teil | Worauf achten |
|---|---|
| CPC-Maschinenschnittstellenkabel | Ausführung mit offenen Enden, Länge passend. Farbcode: Grün/Schwarz = Torch Start, Rot/Schwarz = Transfer/Arc-OK, Weiß(+)/Schwarz(−) = geteilte Spannung |
| Spannungsteiler-Board (nur falls nicht verbaut) | DIP-Schalter auf **50:1** lassen |

---

## Kurz-Checkliste vor dem Abschicken

- [ ] **ISO1540** (nicht ISO1541) und **TMA 0505S** (nicht B0505S) im Warenkorb?
- [ ] PhotoMOS **TLP222A** (oder AQY212EH) und **rote** LED für D11?
- [ ] Multiplexer **74ACT157** / CD74ACT157E (nicht HC/LS)?
- [ ] Elkos mit passendem Durchmesser/Raster?
- [ ] Reihenabstand des ESP32-Boards gemessen (J2 oder J3)?
- [ ] Gehäuse innen ≥ 155 × 105 mm?
