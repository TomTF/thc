# ESP32 Torch Height Controller (THC)

**Für:** Plasma-CNC mit Hypertherm Powermax 45 SYNC und FluidNC auf Corgi-Controller
**Konzept:** Externer THC mit Step/Dir-Injektion, aktivierbar über Enable-Leitung (M62/M63 aus dem CAM-Postprozessor)

---

## 1. Funktionsprinzip

Die Lichtbogenspannung ist beim Plasmaschneiden nahezu proportional zur Bogenlänge, also zum Abstand Brenner–Blech. Der THC misst die (vom Plasmagerät heruntergeteilte) Lichtbogenspannung, vergleicht sie mit der Sollspannung aus dem Hypertherm-Cut-Chart und korrigiert die Z-Achse:

- **Ist-Spannung > Soll** → Bogen zu lang → Brenner zu **hoch** → Z **abwärts**
- **Ist-Spannung < Soll** → Bogen zu kurz → Brenner zu **tief** → Z **aufwärts**

### Warum Step/Dir-Injektion?

FluidNC hat keinen THC-Eingang. Der ESP32-THC sitzt deshalb **zwischen** Corgi und Z-Treiber:

```
                             ┌──────────────────────────────┐
  Corgi Z-Step/Dir ──────────┤ A                            │
                             │   74ACT157 (2:1-Multiplexer) ├────► Z-Schrittmotortreiber
  ESP32 Z-Step/Dir ──────────┤ B                            │
                             │   SELECT ◄── ESP32 (GPIO4)   │
                             └──────────────────────────────┘
```

- **THC inaktiv:** Multiplexer leitet die Corgi-Signale in Hardware durch (auch bei ESP32-Absturz oder stromlos: ein externer Pulldown hält den Mux auf „Durchleitung“; hängt die Firmware, startet ein Watchdog den ESP32 neu).
- **THC aktiv:** Der ESP32 erzeugt die Z-Pulse selbst. Er zählt dabei **alle** von FluidNC kommenden Z-Schritte per Hardware-Zähler (PCNT) mit und reicht sie weiter, und er protokolliert seine eigene Korrektur als Offset.
- **Bei Deaktivierung** (M63, Bogenabriss, Schnittende) fährt der THC seinen Korrektur-Offset vollständig zurück und schaltet erst dann auf Durchleitung zurück. **FluidNC verliert dadurch nie die Z-Position** — kein Nachhomen nötig.

### Gesamtsystem

```
 ┌────────────────┐   Torch Start (PhotoMOS, potenzialfrei) ┌──────────────────────┐
 │                │ ◄──────────────────────────────────────  │                      │
 │  Hypertherm    │   Arc-OK / Transfer (Kontakt 12/14)      │   Corgi / FluidNC    │
 │  Powermax 45   │ ─────────────────┬─────────────────────► │  (plasma: arc_ok)    │
 │  SYNC          │                  │                       │                      │
 │  CPC-Port      │                  │                       │  User-Out 0 (M62/63) │
 └───────┬────────┘                  │                       └──────┬───────┬───────┘
         │ geteilte Bogenspannung    │                              │       │ Z-Step/Dir
         │ 50:1 (Pin 6+ / 5−)        ▼                              ▼       ▼
         │                    ┌─────────────────────────────────────────────────┐
         └──────────────────► │                ESP32-THC                        │
           (geschirmt!)       │  ADS1115 (galv. getrennt) · OLED · Encoder      │
                              │  Zustandsmaschine · P-Regler · Anti-Dive        │
                              └──────────────────────┬──────────────────────────┘
                                                     │ Z-Step/Dir (Mux)
                                                     ▼
                                             Z-Schrittmotortreiber
```

---

## 2. Schnittstelle Hypertherm Powermax 45 SYNC

Der Powermax 45 SYNC braucht die **CPC-Maschinenschnittstelle** (bei den Varianten 088571/088572/088583 ab Werk; das interne **Spannungsteiler-Board** ist nur bei manchen Varianten enthalten — prüfen und ggf. von Hypertherm nachrüsten lassen). Zusätzlich brauchst du das Hypertherm-**Maschinenschnittstellenkabel** (CPC-Stecker, Ausführung mit offenen Enden/Flachsteckern oder D-Sub).

### CPC-Port — verwendete Signale

| CPC-Pin | Signal | Richtung | Anschluss an |
|---|---|---|---|
| 3 + 4 | **Torch Start** (Zündung), 18 V DC Leerlauf, potenzialfreier Kontakt nötig | Eingang | PhotoMOS-Kontakt auf der THC-Platine, angesteuert vom Corgi (FluidNC `PlasmaSpindle: enable_pin`); Not-Aus-Öffner in Reihe |
| 5 (−) + 6 (+) | **Geteilte Bogenspannung** vom internen Teiler | Ausgang | THC-Analogeingang (geschirmtes Kabel!) |
| 12 + 14 | **Arc Transfer / Arc-OK** (Relaiskontakt, max. 120 V AC / 1 A) | Ausgang | Optokoppler-Schleife → ESP32 **und** Corgi |
| 13 | Schutzleiter | — | — |

> **Bitte verifizieren:** Pinbelegung vor dem Anschließen mit dem Anschlussplan im Hypertherm-Handbuch (Powermax45 SYNC Operator Manual 811470 bzw. SYNC Mechanized Cutting Guide 810480) abgleichen. Das Hypertherm-Kabel ist farbcodiert (Grün/Schwarz = Start, Rot/Schwarz = Transfer, Weiß+/Schwarz− = Spannung).

### Interner Spannungsteiler

- Verhältnisse per DIP-Schalter (an der Lüfterseite): 20:1, 21.1:1, 30:1, 40:1, **50:1 (Werkseinstellung — so lassen)**
- Maximal ~**15 V** am Ausgang (Leerlauf), im Schnitt typ. 2–4 V bei 50:1
- Der Teiler ist ein **nicht isolierter** ohmscher Teiler der rohen Bogenspannung → deshalb wird die Messung im THC **galvanisch getrennt** (siehe Abschnitt 3)

### Sollspannung

Die Sollspannung kommt aus dem **Cut-Chart** im Handbuch (je Material, Blechdicke, Stromstärke, Verschleißteilsatz), typisch grob 120–135 V bei 45 A auf Baustahl. Am THC per Drehencoder in 0,5-V-Schritten einstellbar. Faustregel bei verschlissenen Elektroden: Spannung steigt → Sollwert leicht anheben, sonst taucht der Brenner.

---

## 3. THC-Elektronik (Platine Rev A)

Die komplette Elektronik sitzt auf einer eigenen Platine (`pcb/`, 150 × 100 mm, 2 Lagen, 68 Bauteile, THT + steckbare Module). Schaltplan: `pcb/THC_Schaltplan.pdf`; Bestückung und Klemmenbelegung: `pcb/README.md`; bebilderte Erklärung für Einsteiger: `THC_Platine_verstehen.html`. Die folgenden Abschnitte erklären die Funktionsblöcke.

### 3.1 Analog-Frontend (galvanisch getrennt)

Die geteilte Bogenspannung (0…~6 V im Schnitt, bis 15 V Leerlauf) wird auf der **isolierten Messseite** von einem ADS1115-Modul (16 Bit, 860 SPS) gemessen. Die Trennung erfolgt digital auf dem I2C-Bus:

```
X7.1 CPC 6 (+) ──[R24 100k]──┬──────────┬── ADS1115 A0        ADS1115-Modul (J4, 0x48)
                             │          │                     VDD = 3V3_ISO
                         [R25 100k] [C9 10n C0G]
                             │          │
X7.2 CPC 5 (−) ──────────────┴──────────┴── A1 = GND_ISO
                                                   │ SDA/SCL_ISO
5 V ──► U8 TMA 0505S (1 kV) ──► 5V_ISO ──► U9 LP2950-3.3 ──► 3V3_ISO
                                     U10 ISO1540 (Chip, Schlitz darunter)
                                                   │ SDA1/SCL1
                                     ESP32 GPIO18/19 (eigener I2C-Bus!)
```

- **R24/R25 = 100 kΩ (1 %)** bilden einen 2:1-Vorteiler → Gesamtverhältnis **100:1** (Firmware-Parameter `V-Skal = 100`). 80–200 V Bogenspannung liegen so als 0,8–2,0 V am ADC. R24 begrenzt bei Überspannung den Strom in den ADC-Eingang auf ~0,1 mA — die internen Schutzdioden des ADS1115 reichen dafür; externe Klemmdioden würden mit ihrem Leckstrom die Messung verfälschen.
- **LP2950 auf der Messseite:** Der ungeregelte DC/DC-Wandler liefert bei der geringen Last deutlich über 5 V. Der Regler hält ADS1115 und Isolator sicher auf 3,3 V.
- **TMA 0505S:** Zwischen Eingangs- und Ausgangspins liegen 3,6 mm Kriechstrecke (Pins 3 und 5 fehlen im Gehäuse).
- **Eigener I2C-Bus (Wire1, GPIO18/19):** Das OLED hängt am anderen Bus. Ein gestörter Messbus legt so die Anzeige nicht lahm, und OLED-Zugriffe blockieren die Regelschleife nicht. Die Firmware prüft die ADC-Konfiguration jede Sekunde und startet ihn bei Bedarf neu.
- **Trennung auf der Platine:** Insel unten rechts. Abstand der Kupferflächen GND ↔ GND_ISO ≥ 4 mm, Leiterbahn-Sperrgraben, Frässchlitz unter dem ISO1540. DRC-Regel: 2,5 mm zwischen Messseite und Rest. Das Befestigungsloch H5 auf der Insel nur mit Nylon-Schraube.
- Zuleitung: **geschirmtes 2-adriges Kabel**, Schirm nur an der Plasmagerät-Seite auf Schutzleiter.

### 3.2 Digitale Ein-/Ausgänge

Die Steuersignale zum Corgi laufen über Optokoppler (PC817) bzw. ein PhotoMOS-Halbleiterrelais. Die Corgi-Ausgänge sind **5-V-Logikausgänge** (keine MOSFETs).

| Signal | Klemme | Schaltung |
|---|---|---|
| THC-Enable (User-Out 0, `M62/M63 P0`) | X3.1 EN+ / X3.2 EN− | 470 Ω + PC817 (U4) → GPIO26 (10k-Pullup) |
| Torch-Start (`PlasmaSpindle: enable_pin`) | X3.3 TRCH+ / X3.4 TRCH− | 150 Ω → Startfilter C6 100 µF ∥ R21 4,7 kΩ → rote LED D11 → LED des PhotoMOS U7 (TLP222A) |
| Torch-Start-Kontakt zum Powermax | X5.1 CPC3 / X5.2 CPC4 | Ausgang des PhotoMOS U7 — **potenzialfreier Kontakt**, 60 V / 0,5 A, ≤ 2 Ω |
| Arc-OK an FluidNC | X3.5 AOK-C / X3.6 AOK-E | Transistor von PC817 (U6), Kollektor → Corgi-Eingang, Emitter → Corgi-GND |
| Arc-OK-Kontakt vom Powermax | X5.3 CPC12 / X5.4 CPC14 | 5 V → 180 Ω → Kontakt → LEDs von U5 und U6 in Serie (≈ 14 mA) |
| Not-Aus | — (extern) | Eigener Öffner-Kontakt des Not-Aus **in der Leitung CPC 3 → X5.1** |

- **Warum PhotoMOS statt Relais:** Der Startkreis des Powermax führt nur 18 V und wenige mA. Normale Leistungsrelais brauchen ~100 mA Mindestlast, sonst oxidieren die Kontakte und der Brenner zündet irgendwann nicht mehr. Der PhotoMOS ist ein elektrisch gleichwertiger, potenzialfreier Kontakt (zwei MOSFETs, bidirektional, ~1 µA Leckstrom) ohne Mechanik — und ersetzt Relais, Transistor, Freilaufdiode und drei Widerstände.
- **Startfilter:** C6 muss sich erst über R20 auf ~3 V aufladen, bevor die LED-Kette leitet (≈ 15 ms). Kurze Pegelspitzen eines Corgi-Ausgangs beim Hochfahren zünden den Brenner nicht. R21 entlädt C6, damit der Filter auch nach dem Abschalten oder bei offenem Kabel wirkt. Der Corgi-Ausgang muss beim Einschalten kurz ~30 mA und dauerhaft ~8 mA liefern (rote LED leuchtet hell).
- **Not-Aus im Startkreis:** Ein Öffner direkt in der Leitung zum Powermax schaltet den Brenner ab, unabhängig von Platine, Corgi und PhotoMOS — auch ein durchlegierter PhotoMOS wird so abgedeckt. Ohne Not-Aus-Kontakt: die Leitung direkt durchverbinden.
- Für 12/24-V-Signale statt 5 V: R16 auf 1,5 kΩ bzw. 2,7 kΩ erhöhen (Enable); der Torch-Eingang ist für 5 V ausgelegt.

### 3.3 Step/Dir-Pfad

```
X2.1 Corgi Z-STEP ──┬──────────────────────► U2 74ACT157 1A ─┐
                    └─[10k]─┬─► GPIO36 (PCNT)                │ 1Y ─[33Ω]─► X4.1 PUL
                          [20k]─► GND                        │ 2Y ─[33Ω]─► X4.2 DIR
X2.2 Corgi Z-DIR  ──┬──────────────────────► 2A              │ X4.3 GND, X4.4 +5V
                    └─[10k/20k]─► GPIO39                     │
X2.3/X2.4 X-/Y-STEP ─[10k/20k]─► GPIO34/35 (Corner-Lock)     │
GPIO16 / GPIO17 ──┬────────────────────────► 1B / 2B ────────┘
                [47k] (R15/R30) ─► GND: fester Pegel, solange der ESP32 im Reset ist
GPIO4 ─[1k]─┬─────────────► SELECT (LOW = A = FluidNC)
          [10k]─► GND
            └─[1k]─► GPIO13 (Rücklesen)
```

- **74ACT157** (±24 mA): Er treibt die Optokoppler-Eingänge von DM542/TB6600/CL57T sicher. Notbehelf ist ein 74HCT157 oder 74HCT257 (nur ±4 mA). TI liefert den DIP als **CD74ACT157E**.
- **Fail-Safe:** Der 10-kΩ-Pulldown stellt die Weiche auf FluidNC, sobald der ESP32 schweigt (stromlos, Boot, Reset). Hängt die Firmware, startet der Task-Watchdog den ESP32 nach 1 s neu. Über GPIO13 prüft die Firmware, ob die Weiche wirklich umgestellt hat; bei einem Fehler sperrt sie den THC, bis der Drehknopf 2 s gedrückt wird.
- **FluidNC-Step muss aktiv HIGH sein** (Ruhepegel LOW). Sonst erzeugt jede Mux-Umschaltung eine Flanke.
- Das Z-**Enable**-Signal läuft unverändert direkt vom Corgi zum Treiber (wird nicht gemuxt).

### 3.4 Bedienung / Anzeige / Versorgung

- **Versorgung:** X1 24 V → Polyfuse 0,5 A → Verpolschutz 1N5819 → **Traco TSR 1-2450** (Schaltregler, 6,5–36 V Eingang, Pinout wie 7805, kein Abgleich nötig) → 5 V. Die 3,3 V liefert der Regler des ESP32-DevKits (für Logik, Isolator Seite 2, OLED).
- **Bedienteil abgesetzt** über 10-poligen Wannenstecker J5 und Flachbandkabel (bis etwa 1 m, siehe `Bedienteil.md`): OLED 2,42″ SSD1309 (I2C, vermutlich 0x3C) und Drehencoder EC11. Pinbelegung in `pcb/README.md`. Die I2C-Pull-ups sitzen auf dem OLED-Modul, die Encoder-Pull-ups (10k) auf der Hauptplatine. **Ein KY-040-Modul nur an 3,3 V betreiben.**
- Grüne LED = 5 V vorhanden. Rote LED = Brenner-Start aktiv. Onboard-LED des ESP32 (GPIO2): aus = THC aus · blinkt = wartet/hold/Rückzug · an = regelt aktiv · schnell blinkend = Mux-Fehler.

### 3.5 Komplette ESP32-Pinbelegung

| GPIO | Funktion | Richtung | Bemerkung |
|---|---|---|---|
| 21 / 22 | I2C-Bus 0: OLED | — | über J5 |
| 18 / 19 | I2C-Bus 1: ADS1115 (0x48) hinter ISO1540 | — | eigener Bus |
| 32 / 33 / 25 | Encoder A / B / Taster | Eingang | 10k-Pullups auf der Platine |
| 26 | THC-Enable (Opto) | Eingang | aktiv low |
| 27 | Arc-OK (Opto) | Eingang | aktiv low |
| 36 / 39 | Z-Step / Z-Dir von FluidNC | Eingang | 10k/20k-Teiler, PCNT |
| 34 / 35 | X-Step / Y-Step von FluidNC | Eingang | 10k/20k-Teiler, PCNT (Corner-Lock) |
| 16 / 17 | Z-Step / Z-Dir vom THC | Ausgang | zum Mux-Eingang B (47k-Pulldowns) |
| 4 | Mux SELECT | Ausgang | 10k-Pulldown |
| 13 | Mux-Rücklesen | Eingang | SELECT-Pegel |
| 2 | Status-LED | Ausgang | onboard |

---

## 4. Stückliste (BOM)

Die vollständige Stückliste der Platine erzeugt KiCad aus dem Schaltplan: `pcb/fertigung/THC_BOM.csv`. Die Bestellung steht in `Einkaufsliste.md`. Dazu kommen:

| Bauteil | Hinweis |
|---|---|
| Platine (Gerber `pcb/fertigung/THC_gerber.zip`) | z. B. JLCPCB/Aisler/PCBWay, 2 Lagen, 1,6 mm, HASL |
| ESP32 DevKit 30-Pin (vorhanden) | Reihenabstand messen: 25,4 mm → J2, 22,86 mm → J3 bestücken |
| ADS1115-Modul (HW-198, Joy-IT DEBO ADC 16BIT o. ä.) | 10 Pins in einer Reihe: VDD GND SCL SDA ADDR ALRT A0…A3. Adafruit 1085 (aktuelle Version, 2 × 6 Pins) passt nicht |
| OLED 2,42″ SSD1309 I2C + EC11-Encoder | Frontplatte, über Flachband an J5 |
| Not-Aus-Hilfskontakt (Öffner) | für die Leitung CPC 3 |
| Geschirmtes Kabel, Metallgehäuse, Kabelverschraubungen | Gehäuse innen ≥ 155 × 105 mm |
| Hypertherm-Maschinenschnittstellenkabel CPC | wie bisher |

---

## 5. Firmware (Ordner `firmware/`)

PlatformIO-Projekt (Arduino-Framework). Aufbau und Bedienung: siehe `firmware/README.md`. Kernpunkte:

- **40-kHz-Schrittgenerator** in einer Timer-ISR (reine Integer-Mathematik, Q28-Festkomma) mit Beschleunigungsrampe, max. 20.000 Schritte/s
- **PCNT-Hardwarezähler** für Z (richtungsrichtig) sowie X/Y (Corner-Lock). Der Grenzwert-Reset wird korrigiert, und jede Umschaltung wird plausibilisiert
- **Zustandsmaschine:** AUS → WARTE ARC → PIERCE → AKTIV ⇄ HOLD → RÜCKZUG → AUS
- **`M63` im Schnitt = HOLD** (Höhe einfrieren). Der Offset wird erst nach Bogen-Aus abgebaut, und zwar **nie aktiv nach unten**
- **P-Regler** mit Totband; Auslenkung nach oben max. 8 mm, **nach unten max. 3 mm** (einstellbar)
- **Anti-Dive** über dV/dt **und Corner-Lock** über die gemessene XY-Geschwindigkeit
- **Sicherheit:** Task-Watchdog (Neustart → Pulldown schaltet auf FluidNC), Mux-Rücklesen mit verriegeltem Fehler, ADC-Konfigurationsprüfung
- Alle Parameter im OLED-Menü einstellbar (nur bei THC aus), Speicherung im Flash (NVS, mit Plausibilitätsgrenzen). Statuslog über USB-Serial (115200)
- **PC-Simulationstest** (`firmware/test_host/`): kompiliert die echte Zustandsmaschine und den Schrittgenerator gegen nachgebildete Hardware und prüft 90 Punkte (Positionstreue, Rückzug, Zählerüberlauf, Signalzeiten …)

Die Firmware kompiliert fehlerfrei (PlatformIO, espressif32 6.7.0). Die Regelschleife läuft auf Core 1, WLAN und WebSocket (`net.cpp`, `remote.cpp`) auf Core 0, damit das Netz die Regelung nicht stört.

---

## 6. FluidNC-Konfiguration und CAM

Datei `fluidnc_plasma_snippet.yaml` enthält den Konfigurationsausschnitt (Plasma-Spindel `PlasmaSpindle:` mit `enable_pin`/`arc_ok_pin`/`arc_wait_ms` sowie `user_outputs.digital0_pin` für die THC-Enable-Leitung) und ein kommentiertes G-Code-Beispiel.

**Ablauf pro Schnitt (vom Postprozessor zu erzeugen):**

1. `G38.2` Blech antasten (Floating-Head-Schalter oder ohmsche Antastung), `G92 Z0`
2. `G0 Z<Zündhöhe>` (Cut-Chart)
3. `M3` → FluidNC zündet und **wartet selbst auf Arc-OK**
4. `G4 P<Pierce-Delay>` (Cut-Chart), dann `G1 Z<Schnitthöhe>`
5. **`M62 P0`** → THC aktiv (der THC wartet intern zusätzlich Arc-OK + eigenes Pierce-Delay ab — ein „zu frühes" M62 ist harmlos)
6. Kontur schneiden
7. **`M63 P0`** → THC aus (Höhe eingefroren), `M5`, **Freifahrt nach oben** (`G0 Z15`): Dabei verrechnet der THC einen positiven Offset

**CAM-Regeln (SheetCam & Co.):**

- THC **einfrieren** (`M63`, der THC hält dann die Höhe) bei: Lochschnitten/Konturen kleiner ~32 mm, sehr kurzen Segmenten, Eckenclustern — dort sinkt die Vorschubgeschwindigkeit, die Spannung steigt, und ohne Sperre taucht der Brenner (das Anti-Dive der Firmware ist nur das zweite Sicherheitsnetz)
- Schnittgeschwindigkeit, Schnitthöhe, Zündhöhe, Pierce-Delay und **Sollspannung** immer aus dem Hypertherm-Cut-Chart übernehmen

---

## 7. Inbetriebnahme

1. **Elektrik prüfen (ohne Plasma):** Versorgung, I2C-Geräte gefunden (Serial-Log), Mux-Grundstellung = Durchleitung (Z jogbar von FluidNC, auch mit ESP32 stromlos).
2. **Kalibrierung:** Labornetzteil (z. B. 3,00 V) an den Teilereingang des THC (statt CPC 5/6) → Anzeige muss 3,00 V × 100 = 300 V… bzw. bei realistischen 1,3 V → 130 V zeigen; sonst `V-Skal`/`V-Offset` im Menü anpassen. Alternativ im echten Schnitt gegen ein Multimeter am Teilerausgang abgleichen.
3. **Richtungstest (ohne Plasma):** Enable von Hand setzen, Arc-OK-Schleife brücken, am ADC-Eingang eine Spannung über Soll anlegen → Z muss **abwärts** fahren. Fährt sie aufwärts: `DIR_UP_LEVEL` in `thc_config.h` invertieren.
4. **Reset-Test (ohne Plasma):** THC per Enable + gebrückter Arc-OK-Schleife in `AKTIV` bringen, dann den ESP32 per EN-Taster resetten → Z muss sofort wieder von FluidNC joggbar sein.
5. **Trockenlauf:** Schnittprogramm ohne Brenner; Mux-Umschaltung, Rückzug und Positions-Treue prüfen (Z-Position in FluidNC vor/nach identisch).
6. **Erster Schnitt:** konservativ starten — Gain 0,2, Totband 3 V, MaxOffset 5 mm — dann Gain erhöhen, bis die Schnittfuge gleichmäßig bleibt, ohne dass Z „pumpt".

---

## 8. Sicherheit

- Die **rohe Bogenspannung liegt bei bis zu ~300 V DC** (Leerlauf) und ist tödlich. Nur am geteilten CPC-Ausgang arbeiten, niemals direkt an Elektrode/Werkstück messen. Arbeiten am CPC-Anschluss nur bei gezogenem Netzstecker.
- Der Powermax zündet per **Blowback** (kein HF-Zünder) — trotzdem gilt: THC-Elektronik ins **Metallgehäuse**, Messleitung geschirmt, Signalkabel getrennt von Motor- und Massekabeln verlegen, sternförmige Masseführung.
- `off_on_alarm: true` in FluidNC lassen: jeder Alarm schaltet den Brenner ab. Der Not-Aus muss die Maschine **und** den Torch-Start-Kreis trennen — unabhängig vom THC.
- Mux-Pulldown und Task-Watchdog (Abschnitt 3.3) sind Sicherheitsdetails: Ohne sie könnte ein abgestürzter ESP32 die Z-Achse „besitzen“.
- Der Not-Aus braucht einen eigenen Öffner-Kontakt in der Startleitung CPC 3 (Abschnitt 3.2). Er schaltet den Brenner unabhängig von Platine und Corgi ab — vor dem ersten Schnitt testen: Not-Aus gedrückt, `M3` → kein Durchgang CPC 3 ↔ CPC 4.
- Ich bin kein Ersatz für eine Elektrofachkraft — Netz- und Plasmaseite im Zweifel prüfen lassen; laut Hypertherm soll die Maschinenschnittstelle von qualifiziertem Personal installiert werden.

---

## 9. Quellen

- Hypertherm *Powermax45/65/85/105 SYNC Mechanized Cutting Guide* 810480 (CPC-Signale, Teilerverhältnisse, DIP-Schalter)
- Hypertherm *Powermax45 SYNC Operator Manual* 811470 (Cut-Charts, Sollspannungen)
- FluidNC-Wiki: Corgi-Controller, *Plasma Spindle and THC*, *User Outputs* (M62–M65)
- Elecrow-Produktseite Corgi (I/O-Spezifikation: 5-V-Step/Dir, MOSFET-/5-V-Ausgänge, 8 Eingänge)
