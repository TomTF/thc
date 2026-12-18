# THC-Konzeptprüfung (vor dem PCB-Entwurf)

**Stand:** 11.11.2026 · geprüft: `THC_Baudokument.md`, `THC_Verdrahtungsplan.html`, `Einkaufsliste.md`, `fluidnc_plasma_snippet.yaml`, komplette Firmware (`firmware/`)
**Gegengeprüft an Quellen:** FluidNC-Source (`Spindles/PlasmaSpindle.h/.cpp`), ESP32Encoder 0.11.7-Source, Elecrow-Produktseite Corgi

## Umsetzungsstand (12.11.2026)

| Punkt | Status |
|---|---|
| K1 PCNT-Grenzwert-Reset | ✅ behoben (`unwrap()`, Plausibilitätslimit) |
| K2 PCNT-Unit-Konflikt | ✅ behoben (Encoder per GPIO-Interrupt, ESP32Encoder entfernt) |
| K3 Rückzug im Schnitt | ✅ behoben (M63 → HOLD, richtungsabhängiger Offset-Abbau) |
| H1 Torch-Start | ✅ PhotoMOS-Halbleiterrelais auf der Platine, nur bei aktivem HIGH, Startfilter gegen Boot-Spitzen |
| H2 Mux-Treiberstrom | ✅ 74ACT157 |
| H3 Not-Aus | ✅ eigener Öffner in der Startleitung CPC 3 (deckt auch einen defekten PhotoMOS ab) |
| W1 I2C-Bus | ✅ ADS1115 auf eigenem Bus (GPIO18/19), Fehlererkennung → HOLD |
| W2 Mux-Umschaltung | ✅ Ruheprüfung, DIR-Vorbelegung, Rücklesen, Zähler für Grenzfälle |
| W3 Watchdog | ✅ Task-WDT (Neustart → Pulldown) + Mux-Rücklesen mit verriegeltem Fehler; Hardware-Watchdog zugunsten der Einfachheit entfernt |
| W4 Enable-Eingang | ✅ universeller Optokoppler-Eingang |
| W5 ADC-Schutz | ✅ Strombegrenzung über R24 (Klemmdioden entfernt: Leckstrom), LP2950 auf der Messseite, ADC-Konfigurationsprüfung |
| W6 Corner-Lock | ✅ X/Y-Abgriff auf der Platine + Firmware (Menü „Steps/mm XY“) |
| W7 FluidNC-Snippet | ✅ auf `PlasmaSpindle:` umgestellt — **an der Maschine testen** |
| Kleinigkeiten | ✅ Vmax-Clamp, NVS nur bei AUS, Doku Pierce-Delay/KY-040 |

Die Firmware kompiliert fehlerfrei und besteht den PC-Simulationstest (90 Prüfungen). Auf echter Hardware ist sie noch **nicht** getestet.

## Unabhängige Reviews (12.11.2026)

Zwei Runden mit je einem anderen KI-Modell für Hardware und Firmware, ohne Vorgabe der eigenen Einschätzung.

| Befund | Ergebnis |
|---|---|
| Schrittgenerator pendelt nach jedem Ziel um ±1 Schritt (518 Pulse für 1 Schritt) | **bestätigt** im PC-Test, behoben (Stopp am Ziel, Q28-Festkomma) |
| ADS1115 nach Störung im Einzelmessungs-Modus → eingefrorener Messwert | behoben (Konfiguration jede Sekunde zurücklesen) |
| Gleiche Grenze nach oben und unten (8 mm) → Düse kann ins Blech | behoben (nach unten 3 mm) |
| Mux-Fehler nicht verriegelt, Umschaltversuche alle 5 ms | **bestätigt** im PC-Test, behoben (Verriegelung, Quittierung 2 s) |
| R-78E nur bis 28 V | U1 → TSR 1-2450 (36 V) |
| Mux-Eingänge schweben bei ESP32-Reset | Pulldowns R15/R30 |
| Leistungsrelais braucht ~100 mA Mindestlast, Startkreis hat wenige mA | PhotoMOS statt Relais |
| Not-Aus-Klemme X6 führte 5 V aus der Platine; deckt verklebtes Relais nicht ab | Not-Aus in die Startleitung CPC 3 |
| Isolation am DC/DC nur 0,8 mm zwischen den Pins | TMA 0505S (3,6 mm) |
| BAT85-Leckstrom verfälscht die Messung | D12/D13 entfernt |
| Startfilter ohne Entladewiderstand, zu wenig LED-Strom bei schwachem Ausgang | R21 4,7 kΩ, R20 150 Ω, C6 100 µF, rote LED |
| Fertigungsdaten veraltet | Export als Skript (`pcb/gen/export_fab.sh`) |

Offen (nur am Prüfstand prüfbar): echtes I2C-Verhalten, Nebenläufigkeit, ein FluidNC-Schritt exakt im Umschaltmoment, Leistungsfähigkeit des Corgi-Ausgangs für TRCH+, Eingangsschaltung des Corgi für AOK.

**Fazit:** Das Grundkonzept stimmt: Step/Dir-Mux mit Fail-Safe-Pulldown, isolierte Messung über ADS1115 und I2C-Isolator, PCNT-Mitzählung und Rückzug vor der Übergabe. Es gibt aber **3 kritische Firmware-Fehler** (zwei davon können zum Crash in das Blech führen) und **2 Hardware-Fehler** in der Torch-Start- und Enable-Ansteuerung, weil der Corgi keine MOSFET-Ausgänge hat. Mehrere Punkte lassen sich direkt im PCB lösen.

---

## 🔴 Kritisch

### K1 — PCNT-Zähler: Grenzwert-Reset erzeugt einen Phantom-Sprung von ±32 767 Schritten
`step_engine.cpp:50-65`: Die Delta-Rechnung geht von einem 16-Bit-**Wrap** aus. Der ESP32-PCNT springt beim Erreichen von `counter_h_lim`/`l_lim` aber **auf 0 zurück**. Daraus wird `(int16)(0 − 32767) = −32767`.
- Im Zustand AUS ist das nur ein Buchhaltungsfehler.
- In AKTIV/RÜCKZUG geht der Wert per `moveRelative(fnDelta)` an den Schrittgenerator. Bei 400 Schritten/mm will der THC dann **≈ 82 mm** fahren.
- Das passiert, wenn die Z-Maschinenposition seit dem Boot mehr als 82 mm überstreicht und genau dann FluidNC-Schritte durchgereicht werden, zum Beispiel beim `G0 Z15` direkt nach `M63`.

**Fix:** H_LIM/L_LIM-Event mit eigener ISR in einen 32-Bit-Akkumulator zählen oder den Zähler nach jedem Lesen konsistent zurücksetzen. Dazu eine Plausibilitätsgrenze für `fnDelta` pro 5-ms-Zyklus (z. B. > 2000 → Fehler, Mux auf FluidNC).

### K2 — PCNT-Unit 0 doppelt belegt (Encoder ↔ Z-Step-Zähler)
ESP32Encoder 0.11.7 nimmt automatisch die erste freie Unit: `unit = (pcnt_unit_t) index`, also **Unit 0**. Außerdem installiert die Bibliothek einen ISR-Service mit H_LIM/L_LIM-Events auf Unit 0 (das ist im Bibliotheks-Quellcode belegt). `Ui::begin()` läuft vor `StepEngine::begin()`. `pcntInit()` überschreibt danach Unit 0 mit den Z-Step-Pins.
→ Der Encoder ist tot, und die Encoder-ISR greift in den Step-Zähler ein. Das Problem wirkt zusammen mit K1.

**Fix:** Für den Step-Zähler eine feste Unit wie `PCNT_UNIT_7` nehmen. Besser ist ein einheitlicher Treiber: den Encoder per GPIO-Interrupt auswerten statt über PCNT.

### K3 — `M63` mitten im Schnitt löst einen Rückzug bei brennendem Bogen aus → Brenner taucht ins Blech
`thc_controller.cpp:122` + `134-145`: Fällt nur Enable weg, geht der THC sofort auf RÜCKZUG und fährt den Offset mit bis zu 12 mm/s auf 0. Das Baudokument empfiehlt aber ausdrücklich `M63` **vor Ecken und kleinen Konturen**, also während des Schnitts. Hat der THC wegen eines welligen Blechs +5 mm nach oben korrigiert, fährt er den Brenner beim `M63` 5 mm nach unten ins Material.
Dasselbe passiert bei Bogenabriss oder Schnittende: Ein **positiver** Offset wird mit abgeschaltetem Bogen aktiv **abwärts** gefahren. Hochgestellte Teile können so zur Kollision führen.

**Fix (Zustandslogik):**
- Enable weg und Arc-OK noch aktiv → **HOLD**: Höhe einfrieren, FluidNC-Schritte weiter durchreichen, kein Rückzug.
- Erst wenn der Bogen aus ist: Offset < 0 (der THC hat abgesenkt) → sofort hochfahren, das ist sicher. Offset > 0 (der THC hat angehoben) → **nicht aktiv abwärts fahren**, sondern mit der nächsten Aufwärtsbewegung von FluidNC verrechnen (diese Schritte unterdrücken, bis der Offset 0 ist). Danach erst den Mux umschalten.

---

## 🟠 Hardware-Fehler

### H1 — Corgi hat **keine MOSFET-Ausgänge**, sondern 4× 5-V-Logikausgänge
Laut Elecrow sind das *„four 5V channels … Digital or PWM“*. Die Doku geht für Torch-Start von einem „Corgi-MOSFET-Ausgang“ aus. Mit dem bestellten **Low-Trigger-Relaismodul** heißt das:
- Ausgang LOW (also Ruhezustand oder M5) → Relais **an** → **Brenner zündet**.
- Wird das mit `:low` in FluidNC invertiert, ist der Pin während Boot/Reset bis zum Laden der Konfiguration undefiniert oder low. Dann ist ein **Zünden beim Einschalten** möglich.

**Fix (PCB):** Ein eigener Relaistreiber, **High-aktiv**: 5-V-Logik → Optokoppler → Transistor → Relais mit Freilaufdiode. Pulldown am Eingang, Relais zieht nur bei aktivem HIGH an. Ein **Not-Aus-Kontakt in Serie zur Relaisspule** bekommt eine Klemme (siehe H3).

### H2 — 74HCT157 treibt Optokoppler-Eingänge von Schritttreibern nur knapp
HCT ist für ±4 mA spezifiziert. Typische Treiber (DM542, TB6600, CL57T) ziehen 7–16 mA pro Eingang, damit sackt der High-Pegel deutlich ab.
**Fix (PCB):** **74ACT157** (±24 mA, TTL-Eingangsschwelle, versteht also 3,3 V vom ESP32 sicher). Alternativ den HCT157 + 74ACT244 als Ausgangstreiber.

### H3 — Not-Aus trennt den Torch-Start-Kreis nicht
Das Baudokument fordert es (Abschnitt 8), die Verdrahtung sieht es aber nicht vor. **Fix (PCB):** Eine Klemme „E-STOP“ in Serie zur Relaisspule, mit Brücke für den Betrieb ohne Not-Aus-Kette.

---

## 🟡 Wichtig

| # | Thema | Problem | Fix |
|---|---|---|---|
| W1 | Gemeinsamer I2C-Bus | Das OLED auf Core 1 und der ADS1115 auf Core 0 teilen sich `Wire`. Das ergibt Jitter in der Regelschleife und Lock-Konkurrenz. Hängt der Bus (Plasma-Störung auf der isolierten Seite), fällt auch die Anzeige aus und die Schleife wartet jedes Mal den Wire-Timeout ab. | **PCB:** ADS1115/Isolator auf einen **eigenen I2C-Bus** (Wire1, GPIO18/19). Firmware: Lesefehler → HOLD, Bus-Recovery. |
| W2 | Mux-Umschaltung nicht atomar | Kommen zwischen PCNT-Lesen und SELECT-Schreiben FluidNC-Schritte an, gehen sie verloren oder werden doppelt ausgeführt. Außerdem: Ist der FluidNC-STEP **invertiert** (Ruhepegel high), erzeugt jede Umschaltung eine Flanke. | Firmware: nur umschalten, wenn PCNT ≥ 20 ms ruhig ist, und Read-Switch-Read in einem kritischen Abschnitt. Doku: FluidNC-Step muss aktiv-high sein. |
| W3 | Kein Watchdog | Hängt der Regel-Task bei Mux = THC, „gehört“ die Z-Achse einem toten ESP32. Der Pulldown greift nur bei Reset. | Firmware: Task-WDT → Reset → Pulldown. **PCB optional:** Heartbeat-Monoflop (74HC123) am SELECT, damit der Mux auch ohne Reset zurückfällt. |
| W4 | Enable-Eingang | Der Corgi-Ausgang ist 5-V-Logik, die bisherige Verdrahtung passt also. Ein universeller Eingang ist trotzdem robuster. | **PCB:** LED-Anode und -Kathode einzeln auf die Klemme legen, Vorwiderstand onboard. Damit funktionieren 5 V/12 V/24 V und Open-Drain. |
| W5 | ADC-Eingang ungeschützt | Bei falscher DIP-Stellung (20:1) oder Transienten liegt AIN0 über VDD+0,3 V. | **PCB:** Klemmdioden (BAV199) zu 5V_iso/GND_iso, TVS am Klemmeneingang. |
| W6 | Anti-Dive nur über dV/dt | Langsame Eckenverzögerungen erkennt das schlecht. | **PCB:** X- und Y-STEP zusätzlich abgreifen (Pegelwandler). Die Firmware kann damit später die echte XY-Geschwindigkeit messen und eine „Corner Lock“ bei Geschwindigkeitseinbruch auslösen (Standard bei kommerziellen THCs). |
| W7 | FluidNC-Konfiguration | In FluidNC heißt der Spindeltyp `PlasmaSpindle` und ist als *experimental* markiert. Der Abschnitt `plasma:` im Snippet ist sehr wahrscheinlich der falsche Schlüssel. Wichtig: **Fällt Arc-OK während des Schnitts weg, löst FluidNC selbst einen Alarm (AbortCycle) aus.** Ist Arc-OK schon vor M3 aktiv → Alarm. `arc_wait_ms` erlaubt 0–3000. | Snippet auf `PlasmaSpindle:` umstellen und an der Maschine testen. `off_on_alarm` ist im Header nicht als Key belegt, das bitte prüfen. |

## ⚪ Kleinigkeiten

- **Schrittgenerator:** Vmax ist nicht auf 20 kHz begrenzt. Das Menü erlaubt 50 mm/s × 6400 Schritte/mm, dann wird die Low-Zeit der Pulse ≈ 1 µs. Clamp auf 0,5 Schritte/Tick.
- **NVS-Speichern im Schnitt:** Die Sollspannung wird 3 s nach dem Drehen automatisch gespeichert. Ein Flash-Write hält den Cache beider Kerne an. Speichern nur im Zustand AUS.
- **Pierce-Delay:** Der Timer startet laut Code bei *Enable UND Arc-OK*, also nach `M62`. Die Doku sagt „nach Arc-OK“. Er addiert sich zum `G4` im G-Code.
- **KY-040-Encodermodul:** Hat Pullups auf seinen `+`-Pin, der muss an **3,3 V**, nicht an 5 V.
- **ADS1115-Eingangsimpedanz** (~3 MΩ differenziell bei ±4,096 V): An der 50-kΩ-Quelle ergibt das ≈ 1,5 % Verstärkungsfehler. Die Kalibrierung über V-Skal deckt das ab.

## ✅ Geprüft und in Ordnung

- Regelrichtung, P-Regler in Geschwindigkeitsform, Totband und Offsetbegrenzung
- Mux-Fail-Safe über den 10-kΩ-Pulldown. GPIO4 ist kein Strapping-Pin.
- Pegelwandler 10k/20k für GPIO36/39. Der PCNT-Glitchfilter (1,25 µs) unterdrückt auch das bekannte 80-ns-Glitch-Erratum dieser Pins.
- Arc-OK-Schleife: 5 V, 180 Ω, 2× PC817 in Serie → ≈ 14 mA
- Messkette 50:1 × 2:1 = 100:1. Leerlauf ≈ 2,6–3 V am ADC liegt im Bereich ±4,096 V. Tiefpass ≈ 320 Hz.
- Galvanische Trennung über B0505S + ISO1540, Schirm einseitig
- Pinbelegung: Alle verwendeten GPIOs sind auf dem bestellten 30-Pin-NodeMCU vorhanden. GPIO18/19 sind für einen zweiten I2C-Bus frei.
