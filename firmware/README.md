# ESP32-THC Firmware

Torch Height Controller für Plasma-CNC — Hypertherm Powermax 45 SYNC + FluidNC (Corgi).
Passend zur **THC-Platine Rev A** (`../pcb/`).

## Bauen & Flashen

```bash
# PlatformIO (VS Code-Erweiterung oder CLI)
pio run                 # kompilieren
pio run -t upload       # auf ESP32 DevKit flashen
pio device monitor      # Statusausgabe (115200 Baud)
```

## Dateien

| Datei | Inhalt |
|---|---|
| `include/thc_config.h` | **Pinbelegung** (Platine Rev A), Polarität, Regelfrequenzen |
| `include/thc_settings.h` | Laufzeitparameter (NVS-gespeichert) |
| `src/step_engine.cpp` | 40-kHz-Schrittgenerator (ISR, Q28-Festkomma), PCNT-Mitzählung Z/X/Y, Mux-Umschaltung |
| `src/arc_sensor.cpp` | ADS1115 auf eigenem I2C-Bus (Wire1), Fehlererkennung, Filter |
| `src/thc_controller.cpp` | Zustandsmaschine, P-Regler, Anti-Dive, Corner-Lock, Offset-Abbau |
| `src/ui.cpp` | OLED + Drehencoder (GPIO-Interrupt), Einstellmenü |
| `src/ui_draw.cpp` | Bildschirmaufbau (Hauptanzeige, Menü, Startbild), ohne Hardwarezugriff |
| `src/main.cpp` | Setup, Tasks, Task-Watchdog |
| `src/net.cpp` | WLAN, mDNS `thc-plasma.local`, WebSocket (Port 81) für Kerf |
| `src/remote.cpp` | Protokoll für Kerf: Status als JSON, Einstellungen prüfen (ohne Hardwarezugriff, im PC-Test geprüft) |
| `test_host/` | PC-Simulationstest und Test des Fernzugriff-Protokolls (siehe unten) |

## Pinbelegung (Platine Rev A)

| GPIO | Funktion | Bemerkung |
|---|---|---|
| 21 / 22 | I2C-Bus 0: OLED | über Bedienstecker J5 |
| 18 / 19 | I2C-Bus 1: ADS1115 hinter ISO1540 | eigener Bus, nur Regelschleife |
| 32 / 33 / 25 | Encoder A / B / Taster | 10k-Pullups R32–R34 auf der Platine; 10 nF optional am Bedienteil-Adapter (siehe `../Bedienteil.md`) |
| 26 | THC-Enable (Opto) | aktiv low |
| 27 | Arc-OK (Opto) | aktiv low |
| 36 / 39 | Z-STEP / Z-DIR von FluidNC | 10k/20k-Teiler, PCNT Unit 0 |
| 34 / 35 | X-STEP / Y-STEP von FluidNC | 10k/20k-Teiler, PCNT Unit 1/2 (Corner-Lock) |
| 16 / 17 | Z-STEP / Z-DIR vom THC | zum Mux-Eingang B |
| 4 | Mux SELECT | 10k-Pulldown (Grundstellung FluidNC) |
| 13 | Mux-Rücklesen | tatsächlicher SELECT-Pegel |
| 2 | Status-LED | onboard |

## WLAN und Kerf (Konzept Stufe 2)

- **Aufteilung:** Regelschleife und Schritt-Timer auf **Core 1**, WLAN-Stack und Net-Task auf **Core 0**.
  Ohne WLAN-Zugangsdaten bleibt das WLAN aus, und der THC verhält sich wie vorher.
- **Einrichten** über die serielle Konsole (115200 Baud, Zeilenende LF):
  `wifi <Name> <Passwort>` (Name mit Leerzeichen in Anführungszeichen), `wifi aus`, `wifi` zeigt den Zustand.
  Der THC speichert und startet neu, aber nur im Zustand AUS.
- **Schnittstelle:** `ws://thc-plasma.local:81/`, Textnachrichten mit flachem JSON (Details in `include/remote.h`):
  - Status 10× pro Sekunde: Zustand, Hold-Grund, Spannung, Soll, Offset, EN/ARC, ADC/Mux-Fehler, RSSI.
  - `{"cmd":"get","id":1}` liefert die Einstellungen.
  - `{"cmd":"set","id":2,"targetVolts":128.5}` setzt Werte.
- **Regeln für das Setzen:**
  - Werte werden nur im Zustand **AUS** und bei geschlossenem Menü angenommen, sonst kommt eine Fehlerantwort.
  - Es gilt alles oder nichts: Ist ein Wert ungültig, wird keiner übernommen.
  - Gespeichert wird wie beim Menü erst im Zustand AUS.
- **Über das Netz einstellbar** sind nur Prozessgrößen: Soll, Totband, Gain, Vmax, Pierce-Zeit, Max. hoch/runter,
  Anti-Dive, Ecke. Die Kalibrierung (Schritte/mm, V-Skalierung, Beschleunigung) bleibt am Drehknopf.
- **Noch am Gerät zu prüfen:**
  - Läuft der Schritt-Timer auf Core 1 ohne Aussetzer, während das WLAN arbeitet?
  - Hat das WLAN bei laufendem Plasma Empfang? Falls nicht: ESP32-Board mit externer Antenne (WROOM-32U)
    im selben 30-Pin-Layout.

## Zustandsmaschine

```
AUS (Mux=FluidNC) --Enable--> WARTE ARC --Arc-OK--> PIERCE --Delay + Z ruhig--> AKTIV (Mux=THC)
AKTIV <-> HOLD   (Grund: EN = M63 im Schnitt, DIVE, ECKE, SPG, ADC)
AKTIV/HOLD --Bogen aus--> RUECKZUG --Offset 0 + Z ruhig--> AUS / WARTE ARC
RUECKZUG --Enable + Arc (neuer Schnitt)--> PIERCE (Mux bleibt THC, Rest-Offset wird übernommen)
```

**Wichtige Verhaltensänderungen gegenüber der ersten Version:**

- **`M63` im Schnitt friert die Höhe ein** (HOLD EN) statt den Offset zurückzufahren. Vorher
  konnte der Brenner bei positivem Offset ins Blech tauchen.
- **Offset-Abbau nach Bogen-Aus ist richtungsabhängig:** Hat der THC abgesenkt (Offset < 0),
  fährt er sofort hoch. Hat er angehoben (Offset > 0), fährt er **nie aktiv nach unten**,
  sondern kürzt die nächste Aufwärtsbewegung von FluidNC (`G0 Z15` nach `M5`) um den Offset.
  Bis dahin bleibt der Mux auf THC, und alle FluidNC-Z-Schritte werden weitergereicht.
- **Mux-Umschaltung** erst, wenn Z seit 20 ms ruhig ist. Der SELECT-Pegel wird zurückgelesen.
  Passt er nicht → Fehler `MUX!`, Mux auf FluidNC.
- **PCNT-Grenzwert-Reset korrigiert** (vorher: Phantom-Sprung von ±32 767 Schritten). Zusätzlich
  gilt ein Plausibilitätslimit: mehr als 4000 FluidNC-Schritte pro 5 ms → Fehler, Mux auf FluidNC.
- **Drehencoder per GPIO-Interrupt:** Vorher belegte die ESP32Encoder-Bibliothek dieselbe
  PCNT-Unit wie der Schrittzähler.
- **Task-Watchdog:** Hängt die Regelschleife > 1 s, startet der ESP32 neu; der Pulldown auf der
  Platine stellt den Mux dabei auf FluidNC.
- **Mux-Fehler sind verriegelt:** Passt das Rücklesen nicht, schaltet die Firmware auf FluidNC zurück und
  sperrt den THC, bis der Drehknopf **2 s gedrückt** wird (oder Neustart). Ging dabei eine Korrektur verloren,
  zeigt das OLED „Z neu ref.!“ — dann Z neu referenzieren.
- **Schrittgenerator ohne Pendeln:** Am Ziel mit weniger als einem Schritt Bremsweg hält er sofort an
  (vorher pendelte er um ±1 Schritt; gefunden im unabhängigen Review, bestätigt im PC-Test).
- **ADC-Überwachung:** Die Konfiguration des ADS1115 wird jede Sekunde zurückgelesen; startet er nach
  einer Störung im Einzelmessungs-Modus, wird er neu initialisiert (bis dahin HOLD ADC).
- **Grenze nach unten:** Der THC fährt höchstens `Max runter` (3 mm) unter die Höhe bei Schnittbeginn —
  Schutz bei falscher Skalierung, falschem `DIR_UP_LEVEL` oder Fehlmessung.
- **Menü nur bei THC aus;** Einstellungen werden erst am Menüende übernommen und beim Laden plausibilisiert.
- **NVS-Speichern nur im Zustand AUS** (Flash-Writes stören sonst die Regelschleife).
- Schrittrate des Generators intern auf 20 kHz begrenzt.

## Wichtige Parameter (Encoder-Menü oder `thc_settings.h`)

- **Sollspannung**: aus dem Hypertherm-Cut-Chart. Am Hauptbildschirm per Encoder (0,5-V-Schritte).
- **Totband**: ±1,5 V Standard — verhindert Zappeln.
- **Gain**: 0,35 mm/s pro Volt Abweichung — bei Schwingen verringern.
- **Vmax**: max. Korrekturgeschwindigkeit des Reglers (12 mm/s).
- **Accel**: Beschleunigung des Schrittgenerators (400 mm/s²). Sollte ≥ der Z-Beschleunigung in FluidNC sein.
- **Max hoch / Max runter**: erlaubte Auslenkung ab Schnittbeginn (8 mm / 3 mm).
- **Z-Eilg**: Geschwindigkeit, mit der FluidNC-Z-Bewegungen bei Mux = THC weitergereicht werden
  (40 mm/s). Sollte ≥ der Z-Eilganggeschwindigkeit in FluidNC sein, sonst hinkt Z nach.
- **Steps/mm Z**: MUSS identisch zum FluidNC-Wert der Z-Achse sein.
- **V-Skal**: Teilerverhältnis gesamt. Hypertherm 50:1 × Vorteiler 2:1 = 100.
- **Pierce [ms]**: zusätzliche Wartezeit des THC, gezählt ab *Enable UND Arc-OK* (also ab `M62`),
  zusätzlich zum `G4` im G-Code.
- **Steps/mm XY**: Schritte/mm der X/Y-Achse (beide gleich angenommen). **0 = Corner-Lock aus.**
  Nur setzen, wenn X-/Y-STEP an X2.3/X2.4 angeschlossen sind!
- **Ecke [%]**: Corner-Lock friert die Höhe ein, wenn die XY-Geschwindigkeit unter diesen Anteil
  der höchsten Geschwindigkeit des aktuellen Schnitts fällt (Standard 80 %).

## Anzeige

Zeile 1: Zustand (inkl. Hold-Grund), rechts `MUX!` bei Mux-Fehler.
Unten: `EN`/`ARC`-Eingänge, `ADC!` bei Messfehler, `*` = Einstellungen werden gespeichert, sobald der THC aus ist.
Serial-Log (alle 500 ms): Zustand, Spannung, Offset, XY-Geschwindigkeit, Mux Soll/Ist, Zahl der
„uneindeutigen“ Umschaltungen (`amb`, sollte 0 bleiben).

## Erstinbetriebnahme (Kurzfassung — Details im Baudokument)

1. Ohne Plasma: Enable per Hand, Arc-OK brücken, `AKTIV` abwarten, mit Netzteil am Messeingang
   die Z-Reaktion prüfen (Richtung! `DIR_UP_LEVEL` ggf. drehen).
2. Reset-Test: im Zustand `AKTIV` den ESP32 per EN-Taster resetten → Z muss sofort wieder
   von FluidNC joggbar sein.
3. Trockenlauf: FluidNC-Programm ohne Brenner, Mux-Umschaltung und `amb=0` beobachten,
   Z-Position vor/nach identisch.
4. Erster Schnitt mit konservativem Gain (0,2) und großem Totband (3 V).

## PC-Simulationstest

`test_host/` kompiliert die **echten** Dateien `step_engine.cpp` und `thc_controller.cpp` gegen nachgebildete
ESP32-Hardware und simuliert FluidNC, den Multiplexer, den Z-Motor und ein Blech mit veränderlicher Höhe.
Geprüft werden u. a.: Generator ohne Überschwingen/Pendeln, ebenes/steigendes/sinkendes Blech, M63 im Schnitt,
Bogenabriss, Rest-Offset mit neuem Schnitt, PCNT-Überlauf im Rückzug, Anti-Dive, Corner-Lock, defekter Mux,
Fehlerverriegelung, Grenze nach unten — und am Ende, dass FluidNC und Motor immer dieselbe Z-Position haben,
ohne Störflanken und mit eingehaltenen Puls-/Richtungszeiten. Stand: 90 Prüfungen, 0 Fehler.

```bash
sh test_host/run_tests.sh      # braucht nur g++ (z. B. MinGW)
sh test_host/ui_preview/run_ui_preview.sh   # OLED-Bildschirme als Bilder (nach einmal "pio run")
```

Nicht abgedeckt (am Prüfstand mit Oszilloskop testen): echtes I2C-Verhalten, UI/Menü, Nebenläufigkeit der
beiden Kerne, ein FluidNC-Schritt exakt im Umschaltmoment, Treiber-Mindestpulsbreiten.
