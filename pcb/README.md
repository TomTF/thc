# THC-Platine Rev A

Trägerplatine für den ESP32-THC: 150 × 100 mm, 2 Lagen, 68 Bauteile (davon J2/J3 alternativ) plus steckbare Module
(ESP32-DevKit, ADS1115-Modul). Einziges SMD-Teil ist der I2C-Isolator ISO1540 (SOIC-8, gut von Hand lötbar).
Eine bebilderte Erklärung aller Blöcke für Einsteiger steht in `../THC_Platine_verstehen.html`.

## Dateien

| Datei | Inhalt |
|---|---|
| `THC.kicad_pro` / `.kicad_sch` / `.kicad_pcb` | KiCad-10-Projekt (Schaltplan + Layout) |
| `THC.kicad_dru` | Zusatzregeln: 2,5 mm Messseite ↔ Rest, 1,5 mm Startkreis CPC 3/4 ↔ Rest |
| `THC_Schaltplan.pdf` | Schaltplan zum Ausdrucken |
| `fertigung/THC_gerber.zip` | Gerber + Bohrdaten für den Leiterplattenhersteller |
| `fertigung/THC_BOM.csv` | Stückliste (aus dem Schaltplan) |
| `fertigung/THC_top.png`, `THC_bottom.png` | Ansicht von oben/unten |
| `fertigung/THC_Bestueckung.pdf` | Bestückungsplan (Bestückungsdruck + Umrisse) |
| `gen/` | Generator-Skripte (siehe unten) |

## Aufbau der Platine

```
 ┌──────────────────────────────────────────────────────────────────────────┐
 │ X2 Corgi STEP ▸ Pegelwandler   ESP32-DevKit     X1 24V ▸ PTC ▸ Diode      │
 │                                (USB oben)       Elko ▸ Regler ▸ 5 V  LED  │
 │ X4 Z-Treiber ◂ Mux 74ACT157                                               │
 │                   + Steuerwiderstände            Arc-OK U5 ◂┐   X5 Plasma │
 │                                                  PhotoMOS U7 ▸┘    CPC    │
 │ X3 Corgi Steuerung ▸ Freigabe U4,             ┌── ISOLIERT ─────────────┤
 │    Startfilter + LED, Arc-OK-Ausgang U6       │ Regler, Teiler   X7 Bogen-│
 │                     J5 Bedienteil   U8 / U10 ═╡ ADS1115-Modul    spannung │
 └───────────────────────────────────────────────┴──────────────────────────┘
```

Alle Corgi- und Z-Treiber-Klemmen liegen untereinander an der linken Kante, die Elektronik jeder Klemme direkt
daneben (die Pegelwandler-Widerstände auf Höhe ihres Klemmenpins). Rechts liegt die Plasmaseite: X5 mit
PhotoMOS und Arc-OK-Optokoppler, darunter die isolierte Messinsel mit X7. Die Versorgung sitzt oben rechts,
das Bedienteil (J5) unten in der Mitte. Kein Bauteil liegt unter dem ESP32- oder dem ADS1115-Modul.
Die **isolierte Messinsel** unten rechts ist durch eine Silkscreen-Linie, einen ≥ 4 mm breiten Kupferabstand,
einen Leiterbahn-Sperrgraben und einen Frässchlitz unter U10 vom Rest getrennt. Nur der DC/DC-Wandler U8
(TMA 0505S, 3,6 mm Kriechstrecke) und der Isolator U10 überbrücken die Grenze.

## Klemmenbelegung

| Klemme | Pin | Signal | Anschluss |
|---|---|---|---|
| **X1** 24V IN | 1 / 2 | +24 V / GND | Maschinennetzteil (6,5–36 V zulässig) |
| **X2** Corgi STEP | 1 | Z-STEP | Corgi Z-Step (5 V) |
| | 2 | Z-DIR | Corgi Z-Dir |
| | 3 | X-STEP | Corgi X-Step (parallel zum X-Treiber, optional für Corner-Lock) |
| | 4 | Y-STEP | Corgi Y-Step (optional) |
| | 5, 6 | GND | Corgi GND |
| **X4** Z-Treiber | 1 | PUL | Treiber PUL+ (bzw. STEP) |
| | 2 | DIR | Treiber DIR+ |
| | 3 | GND | Treiber PUL− / DIR− (gemeinsame Kathode) |
| | 4 | +5V | Reserve, normalerweise frei (Treiber mit nur gemeinsamer Anode werden nicht unterstützt) |
| **X3** Corgi Steuerung | 1 / 2 | EN+ / EN− | Corgi User-Out 0 (`M62/M63 P0`) / Corgi GND |
| | 3 / 4 | TRCH+ / TRCH− | Corgi `PlasmaSpindle: enable_pin` / Corgi GND |
| | 5 / 6 | AOK-C / AOK-E | Corgi Eingang `arc_ok_pin` / Corgi GND |
| **X5** Plasma CPC | 1 / 2 | CPC3 / CPC4 | Torch Start (PhotoMOS-Kontakt, potenzialfrei). **Not-Aus-Öffner in die Leitung CPC 3 → X5.1** |
| | 3 / 4 | CPC12 / CPC14 | Arc Transfer (Kontakt im Powermax) |
| **X7** Bogenspannung | 1 / 2 | CPC6+ / CPC5− | geteilte Spannung, geschirmtes Kabel (Schirm nur am Plasmagerät auf PE) |

**Not-Aus:** Ein eigener, potenzialfreier Öffner-Kontakt des Not-Aus-Tasters (Hilfskontakt, nicht die
24-V-Kette selbst) kommt in Reihe in die Leitung CPC 3 → X5.1, verdrillt mit der Rückleitung. So schaltet der
Not-Aus den Brenner unabhängig von Platine, PhotoMOS und Corgi ab — auch wenn der PhotoMOS defekt (durchlegiert) wäre.

**J5 Bedienteil** (Wannenstecker 2×5, Pin 1 = Dreieck):

| Pin | Signal | Pin | Signal |
|---|---|---|---|
| 1 | +3V3 | 2 | GND |
| 3 | SDA (OLED) | 4 | SCL (OLED) |
| 5 | Encoder A | 6 | Encoder B |
| 7 | Encoder-Taster | 8 | GND (Encoder C + Taster) |
| 9 | +3V3 | 10 | GND |

OLED: VCC → 1, GND → 2, SDA → 3, SCL → 4 (das OLED-Modul muss eigene I2C-Pull-ups haben — bei fast allen
0,96″-Modulen der Fall). EC11: A → 5, B → 6, C (Mitte) → 8, Taster → 7 und 10.

## Bestückung — Reihenfolge

1. **U10 ISO1540** (SMD) zuerst: Pin 1 (Punkt) zur Messseite hin, also nach rechts zur Insel. Ein Pad verzinnen,
   Chip ausrichten, Rest löten, unter der Lupe auf Brücken prüfen.
2. Niedrige Bauteile: Widerstände, Diode D1 (Ring = Kathode = „K“ im Bestückungsdruck), Keramik-Cs.
   **R24/R25 (100 k 1 %)** und **C9 (C0G)** sind der Messteiler, nicht verwechseln.
3. IC-Fassungen, Optokoppler U4–U6 und PhotoMOS U7 (Punkt/Kerbe = Pin 1, siehe Bestückungsdruck), LP2950 U9,
   LEDs (langes Bein = Anode; D3 grün, D11 rot).
4. Elkos (Minus-Streifen gegenüber dem „+“), TSR 1-2450 (U1), TMA 0505S (U8, Pin 1 = Punkt), Polyfuse F1.
5. Buchsenleisten: J1 und **entweder J2 (Board mit 25,4 mm Reihenabstand) oder J3 (22,86 mm)**. Vorher das
   ESP32-Board einstecken und ausrichten, dann löten. J4 für das ADS1115-Modul: Bauteilseite nach oben,
   **VDD links** (eckiges Pad = Pin 1 = 3V3_ISO, wie im Bestückungsdruck), die Modulplatine ragt nach oben
   und liegt auf der Messinsel.
6. Schraubklemmen (Drahteinführung zur Platinenkante), Wannenstecker J5.
7. **74ACT157** (U2) in die Fassung.
8. Montage: 5 Abstandsbolzen M3; **H5 auf der Messinsel nur mit Nylon-Schraube und Nylon-Bolzen.**

## Prüfung vor dem ersten Einschalten (ohne ESP32, ohne Module)

| Messung (stromlos) | Erwartung |
|---|---|
| X1.1 ↔ X1.2 | kein Kurzschluss |
| GND ↔ GND_ISO (z. B. X1.2 ↔ X7.2) | **offen / > 10 MΩ** — sonst Isolation verletzt! |
| GND_ISO ↔ Montagelöcher | offen |
| X5.1 ↔ X5.2 | offen (PhotoMOS aus) |

| Messung (24 V an X1, ohne ESP32/ADS) | Erwartung |
|---|---|
| grüne LED | an |
| +5 V (X4.4 ↔ X4.3) | 4,9–5,1 V |
| U9 Ausgang (J4 Pin 1 ↔ J4 Pin 2) | 3,3 V (gegen GND_ISO messen!) |
| 5 V an X3.3 (+) / X3.4 (−) | rote LED an, X5.1 ↔ X5.2 Durchgang (Ohmmeter: wenige Ω) |
| X3.3 wieder offen | rote LED aus, X5.1 ↔ X5.2 offen |
| Corgi angeschlossen, Corgi neu starten (Reset/Aus-Ein) | rote LED bleibt dunkel — kein Zündimpuls beim Hochfahren |

Danach ESP32 und ADS1115-Modul einstecken, Firmware flashen und die Inbetriebnahme aus dem Baudokument
(Abschnitt 7) durchgehen. **Vor dem Anschluss an den Powermax:** Not-Aus drücken → CPC 3 ↔ CPC 4 am Kabelende
muss auch bei aktivem M3 offen sein.

## Vor der Bestellung prüfen

- **ESP32-Pinfolge:** Die Platine erwartet die DOIT-DevKit-V1-30-Pin-Belegung (links von oben, Antenne oben:
  EN, VP, VN, D34, D35, D32, D33, D25, D26, D27, D14, D12, D13, GND, VIN · rechts: D23, D22, TX0, RX0, D21, D19,
  D18, D5, TX2, RX2, D4, D2, D15, GND, 3V3). Mit dem eigenen Board vergleichen; Reihenabstand messen.
  Prüfen, ob das Board eine Diode zwischen USB-5 V und VIN hat (sonst beim Flashen die 24 V abklemmen).
- **ADS1115-Modul:** Pinfolge VDD, GND, SCL, SDA, ADDR, ALRT, A0, A1, A2, A3.
- **Corgi-Ausgang für TRCH+:** muss beim Einschalten kurz ~30 mA und dauerhaft ~8 mA liefern (rote LED leuchtet hell).
  Corgi-Eingang für AOK-C: Pull-up-Eingang (der Optokoppler zieht nur 3–7 mA nach GND).
- **Z-Treiber-Eingang:** Die Platine treibt PUL+/DIR+ mit 5 V gegen GND (gemeinsame Kathode).

## Prüfstatus (12.11.2026)

- ERC Schaltplan: 0 Verstöße
- Schaltplan: nach Funktionsblöcken gezeichnet (Versorgung, Pegelwandler, ESP32, Multiplexer, Steuersignale, Messseite, Bedienteil) mit echten Leitungen; Labels mit Pfeilrahmen nur für Signale zwischen den Blöcken
- DRC Platine: **0 Verstöße, 0 offene Verbindungen**, inkl. Regeln „2,5 mm Messseite ↔ Rest“ und „1,5 mm Startkreis ↔ Rest“
- Schaltplan ↔ Platine (Parität): 0 Abweichungen; Netzliste: alle 217 Pin-Zuordnungen aus `design.py` bestätigt
- Pinbelegungen aller ICs/Module gegen Datenblätter geprüft (Relais entfallen; PhotoMOS TLP222A, TMA 0505S, TSR 1-2450 bestätigt)
- Zwei unabhängige Review-Runden (Hardware und Firmware, je ein anderes KI-Modell); alle Befunde eingearbeitet
- Layout nach Funktionsblöcken neu angeordnet (12.11.2026): 10 Vias, Abstände per DRC bestätigt
- Leiterbahnen: 2 Lagen, Signal 0,4 mm, Versorgung 0,8 mm, Abstand ≥ 0,3 mm, Rand ≥ 1 mm, Vias 1,0/0,5 mm

## Neu erzeugen

Schaltplan und Platine werden aus `gen/design.py` erzeugt (eine Quelle für beide). Wo im Schaltplan welches Bauteil
liegt und wie die Leitungen laufen, steht in `gen/layout_sch.py` (Werkzeuge dafür in `gen/schlib.py`); es schreibt
auch `gen/netnames.json`, damit die Netznamen der Platine exakt zum Schaltplan passen (nur innerhalb eines Blocks
benannte Netze heißen in KiCad `/NAME`).

```bash
"<KiCad>/bin/python.exe" gen/gen_sch.py                      # Schaltplan (vor gen_pcb.py ausführen)
"<KiCad>/bin/python.exe" gen/gen_pcb.py                      # Platine (Platzierung, ohne Leiterbahnen)
"<KiCad>/bin/python.exe" gen/route.py <Freerouting-Ordner> 80   # Autorouting (Freerouting 2.5, MSI-Variante)
"<KiCad>/bin/python.exe" gen/finish_pcb.py                   # Kupferflächen
sh gen/export_fab.sh                                         # Gerber, Stückliste, PDFs, Ansichten
"<KiCad>/bin/python.exe" gen/gen_bestueckung.py THC.kicad_pcb ../THC_Bestueckung.html   # interaktiver Bestückungsplan
```

Das Autorouting ist nicht deterministisch: Meldet der DRC danach Verstöße, `route.py` noch einmal laufen lassen.
Bei kleinen Änderungen ist es meist einfacher, direkt in KiCad zu arbeiten (Schaltplan → „Platine aktualisieren“).
Dann aber nicht mehr die Generator-Skripte laufen lassen, sonst werden die Handänderungen überschrieben.
