# ESP32-THC: Brennerhöhenregelung für Plasma-CNC

> **English summary:** A self-built torch height control (THC) for a plasma CNC with a Hypertherm Powermax 45 SYNC and an Elecrow Corgi board running FluidNC. An ESP32 measures the divided arc voltage through an isolated ADS1115 and corrects the Z axis by taking over the Z step/dir signals through a hardware multiplexer, without FluidNC losing its Z position. This repo holds the KiCad board, the firmware (PlatformIO), and the build and wiring docs, all in German.

Der THC misst die Lichtbogenspannung am geteilten Ausgang des Powermax (CPC-Port, interner Teiler 50:1, auf der Platine noch einmal 2:1). Ein ADS1115 misst sie auf einer galvanisch getrennten Messinsel. Liegt die Spannung über dem Sollwert aus dem Cut-Chart, steht der Brenner zu hoch, und der THC fährt Z nach unten, liegt sie darunter, fährt er Z nach oben.

FluidNC hat keinen THC-Eingang. Deshalb sitzt die Platine zwischen Corgi und Z-Treiber: Ein 74ACT157 leitet normalerweise die Z-Schritte von FluidNC durch. Gibt der G-Code mit `M62 P0` den THC frei, erzeugt der ESP32 die Z-Schritte selbst, zählt die Schritte von FluidNC per Hardware-Zähler mit und reicht sie weiter. Nach dem Schnitt baut er seine Korrektur wieder ab und gibt die Achse zurück, ohne dass FluidNC die Z-Position verliert.

Über WLAN schickt der THC seinen Zustand per WebSocket an [Kerf](https://github.com/TomTF/kerf).

**Stand:** Platine und Firmware sind entworfen, die Firmware besteht den PC-Simulationstest. Auf echter Hardware ist der THC noch nicht getestet (siehe [Stand](#stand)).

## Bilder

| Oberseite | Unterseite |
|---|---|
| <img src="pcb/fertigung/THC_top.png" alt="THC-Platine Rev A, Oberseite" width="420"> | <img src="pcb/fertigung/THC_bottom.png" alt="THC-Platine Rev A, Unterseite" width="420"> |

Platine Rev A, 150 × 100 mm, 2 Lagen, bis auf den ISO1540 nur bedrahtete Bauteile und steckbare Module. Die isolierte Messinsel liegt unten rechts. Schaltplan als PDF: [pcb/THC_Schaltplan.pdf](pcb/THC_Schaltplan.pdf).

<img src="docs/oled_bildschirme.png" alt="OLED-Bildschirme: Startbild, Hauptanzeige in AUS, AKTIV, HOLD, Mux-Fehler und Menü" width="700">

Die OLED-Bildschirme, am PC gerendert mit `firmware/test_host/ui_preview/` (siehe [Tests am PC](#tests-am-pc)).

## Funktionen

**Regelung** ([thc_controller.cpp](firmware/src/thc_controller.cpp), Standardwerte aus [thc_settings.h](firmware/include/thc_settings.h))

- Regelschleife mit 200 Hz, ADS1115 mit 860 Messungen/s, exponentieller Mittelwert (EMA) als Filter.
- P-Regler mit Totband: Gain 0,35 mm/s pro Volt Abweichung, Totband ±1,5 V, höchstens 12 mm/s.
- Zustände: AUS → WARTE ARC → PIERCE → AKTIV ⇄ HOLD → RÜCKZUG → AUS.
- Auslenkung ab Schnittbeginn begrenzt: höchstens 8 mm nach oben und 3 mm nach unten.
- HOLD friert die Höhe ein. Auslöser: `M63 P0` im Schnitt (EN), Spannungssprung über 40 V/s (Anti-Dive), XY-Geschwindigkeit unter 80 % der Schnittgeschwindigkeit (Corner-Lock), Spannung außerhalb 50–250 V (SPG), Messfehler (ADC).
- Nach Bogen-Aus: Hat der THC abgesenkt, fährt er sofort hoch. Hat er angehoben, fährt er nie aktiv nach unten, sondern kürzt die nächste Aufwärtsbewegung von FluidNC (`G0 Z15` nach `M5`) um seinen Offset.

**Schrittgenerator** ([step_engine.cpp](firmware/src/step_engine.cpp))

- Timer-Interrupt mit 40 kHz, Integer-Rechnung (Q28-Festkomma), Beschleunigungsrampe, höchstens 20.000 Schritte/s.
- PCNT-Hardwarezähler für Z-Step/Dir von FluidNC und für X-/Y-Step (Corner-Lock).
- Umschalten der Weiche erst, wenn Z seit 20 ms ruhig ist. Der SELECT-Pegel wird über GPIO13 zurückgelesen.

**Bedienteil** ([ui.cpp](firmware/src/ui.cpp), [Bedienteil.md](Bedienteil.md))

- OLED mit 128 × 64 Pixeln (I2C) und Drehencoder mit Taster, abgesetzt über ein 10-poliges Flachbandkabel an J5.
- Hauptanzeige: Zustand, Soll- und Istspannung, Offset, XY-Geschwindigkeit. Sollspannung per Drehknopf in 0,5-V-Schritten.
- Menü mit 14 Einstellungen, nur bei THC aus. Gespeichert wird im Flash (NVS), ebenfalls nur bei THC aus.

**WLAN und Kerf** ([net.cpp](firmware/src/net.cpp), [remote.h](firmware/include/remote.h))

- Optional. Ohne eingerichtete Zugangsdaten bleibt das WLAN aus.
- WebSocket `ws://thc-plasma.local:81/`, flaches JSON: Status 10-mal pro Sekunde, `get` und `set` für Prozesswerte.
- Werte über das Netz werden nur bei THC aus und geschlossenem Menü übernommen. Kalibrierwerte (Schritte/mm, V-Skalierung, Beschleunigung) gibt es nur am Drehknopf.
- Regelschleife und Schritt-Timer laufen auf Core 1, WLAN auf Core 0.

**Sicherheitsverhalten**

- Ein 10-kΩ-Pulldown stellt die Weiche auf FluidNC, sobald der ESP32 stromlos ist, bootet oder im Reset hängt.
- Task-Watchdog: Hängt die Regelschleife länger als 1 s, startet der ESP32 neu, und die Weiche fällt auf FluidNC zurück.
- Passt der zurückgelesene SELECT-Pegel nicht, schaltet die Firmware auf FluidNC und sperrt den THC, bis der Drehknopf 2 s gedrückt wird.
- Mehr als 4000 FluidNC-Schritte in 5 ms gelten als Zählerfehler und schalten ebenfalls auf FluidNC.
- Die Konfiguration des ADS1115 wird jede Sekunde zurückgelesen und bei Bedarf neu geschrieben. Bis dahin steht der THC in HOLD.
- Torch-Start über ein PhotoMOS-Relais, das nur bei aktivem HIGH schaltet, mit RC-Startfilter (etwa 15 ms) gegen Pegelspitzen beim Hochfahren des Corgi.

## Aufbau

```mermaid
flowchart LR
  PM["Powermax 45 SYNC<br/>CPC-Port"]
  CORGI["Corgi mit FluidNC"]
  ZDRV["Z-Schrittmotortreiber"]
  KERF["Kerf"]

  subgraph THC["THC-Platine Rev A"]
    DIV["X7: Vorteiler 2:1<br/>R24/R25, C9"]
    ADC["ADS1115<br/>isolierte Messinsel"]
    ISO["ISO1540<br/>I2C-Isolator"]
    ESP["ESP32 DevKit"]
    MUX["74ACT157<br/>Step/Dir-Weiche"]
    OPTO["Optokoppler<br/>U4, U5, U6"]
    SSR["Startfilter +<br/>PhotoMOS U7"]
    UI["OLED + Drehencoder<br/>(J5)"]
  end

  PM -- "CPC 5/6: Bogenspannung, 50:1 geteilt" --> DIV --> ADC --> ISO -- "I2C-Bus 1" --> ESP
  PM -- "CPC 12/14: Arc-OK" --> OPTO
  OPTO -- "Arc-OK" --> ESP
  OPTO -- "arc_ok_pin" --> CORGI
  CORGI -- "User-Out 0: M62/M63 P0" --> OPTO
  OPTO -- "THC-Enable" --> ESP
  CORGI -- "enable_pin: Torch Start" --> SSR -- "CPC 3/4, Not-Aus-Öffner in CPC 3" --> PM
  CORGI -- "Z-Step/Dir (Eingang A)" --> MUX
  CORGI -- "Z/X/Y-Step zum Mitzählen" --> ESP
  ESP -- "Z-Step/Dir (Eingang B)" --> MUX
  ESP -- "SELECT, Pulldown = FluidNC" --> MUX
  MUX -- "X4" --> ZDRV
  UI --- ESP
  ESP -. "WLAN, WebSocket Port 81" .-> KERF
```

Die Messinsel wird über einen isolierten DC/DC-Wandler (TMA 0505S) und einen LP2950 mit 3,3 V versorgt. Das Z-Enable läuft direkt vom Corgi zum Treiber. Alle Pins und Klemmen stehen im [Baudokument](THC_Baudokument.md) (Abschnitt 3) und in [pcb/README.md](pcb/README.md).

## Was liegt wo

| Pfad | Inhalt |
|---|---|
| [THC_Baudokument.md](THC_Baudokument.md) | Gesamtbeschreibung: Funktionsprinzip, Powermax-Schnittstelle, Elektronik Block für Block, Pinbelegung, FluidNC- und CAM-Ablauf, Inbetriebnahme, Sicherheit |
| [THC_Konzeptpruefung.md](THC_Konzeptpruefung.md) | Prüfung des Konzepts vor dem Platinenentwurf: gefundene Fehler, was umgesetzt ist, was offen bleibt |
| [Einkaufsliste.md](Einkaufsliste.md) | Was wo bestellt wird (Bauteile-Kit, DigiKey, Module, Platine, Hypertherm-Kabel), mit Checkliste |
| [Bestellung_DigiKey.csv](Bestellung_DigiKey.csv) | Upload-Datei für den BOM-Manager von DigiKey |
| [Bedienteil.md](Bedienteil.md) | Display und Drehencoder an J5, Belegung des Flachbandkabels |
| [fluidnc_plasma_snippet.yaml](fluidnc_plasma_snippet.yaml) | Ausschnitt für die FluidNC-Konfiguration und Beispiel-G-Code |
| [THC_Bestueckung.html](THC_Bestueckung.html) | Interaktiver Bestückungsplan, Schritt für Schritt, mit Wert und Einbaurichtung je Bauteil |
| [THC_Verdrahtungsplan.html](THC_Verdrahtungsplan.html) | Verdrahtung Klemme für Klemme in 7 Stationen, Leitungsliste, Gehäuse, Fehlersuche |
| [THC_Platine_verstehen.html](THC_Platine_verstehen.html) | Erklärung jedes Bauteils und Signalwegs für Einsteiger |
| [THC_Schaltung_live.html](THC_Schaltung_live.html) | Jeder Block als interaktive Schaltung mit berechneten Spannungen und Strömen |
| [firmware/](firmware/) | PlatformIO-Projekt (Arduino-Framework, espressif32 6.7.0), Beschreibung in [firmware/README.md](firmware/README.md) |
| [firmware/include/thc_config.h](firmware/include/thc_config.h) | Pinbelegung, Signalpolarität (`DIR_UP_LEVEL`), Zeiten und Grenzwerte |
| [firmware/test_host/](firmware/test_host/) | PC-Simulationstest und Vorschau der OLED-Bildschirme |
| [pcb/](pcb/) | KiCad-10-Projekt (Schaltplan, Platine, Zusatzregeln für Isolationsabstände), Schaltplan-PDF, Beschreibung in [pcb/README.md](pcb/README.md) |
| [pcb/fertigung/](pcb/fertigung/) | Gerber und Bohrdaten ([THC_gerber.zip](pcb/fertigung/THC_gerber.zip), einzeln in `gerber/`), Stückliste [THC_BOM.csv](pcb/fertigung/THC_BOM.csv), Bestückungsplan [THC_Bestueckung.pdf](pcb/fertigung/THC_Bestueckung.pdf), Ansichten |
| [pcb/gen/](pcb/gen/) | Python-Generatoren: `design.py` beschreibt die Schaltung, daraus erzeugen `gen_sch.py` und `gen_pcb.py` Schaltplan und Platine. `route.py` routet mit Freerouting (`THC.dsn`/`THC.ses` sind die Austauschdateien), `finish_pcb.py` legt die Kupferflächen an, `export_fab.sh` erzeugt die Fertigungsdaten, `gen_bestueckung.py` und `gen_explainer.py` die beiden HTML-Dokumente |
| [docs/](docs/) | Bilder für dieses README |

Die HTML-Dokumente öffnest du lokal im Browser (Doppelklick). GitHub zeigt von ihnen nur den Quelltext, also Repo klonen oder die Datei herunterladen. Sie brauchen keinen Server, nur die Schriften laden sie von Google Fonts nach.

## Nachbauen

### 1. Teile bestellen

- Die vollständige Stückliste der Platine ist [pcb/fertigung/THC_BOM.csv](pcb/fertigung/THC_BOM.csv).
- Wie sie aufgeteilt bestellt wird, steht in [Einkaufsliste.md](Einkaufsliste.md): Widerstände, Kondensatoren, LEDs und PC817 aus einem Bauteile-Kit, der Rest über [Bestellung_DigiKey.csv](Bestellung_DigiKey.csv) (bei DigiKey unter „Liste hochladen“).
- Die letzte Zeile der DigiKey-Liste (Adafruit 1085) **passt nicht** in J4. Streich sie und nimm ein ADS1115-Modul mit 10 Pins in einer Reihe (VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3, z. B. „HW-198“).
- Nicht auf der Stückliste: ESP32 DevKit mit 30 Pins im DOIT-Layout (Reihenabstand messen: 25,4 mm → J2, 22,86 mm → J3), OLED, Drehencoder (KY-040, 20 Impulse / 20 Rastungen), Hypertherm-CPC-Kabel mit offenen Enden, Not-Aus-Hilfskontakt (Öffner), geschirmtes Kabel LIYCY 2 × 0,5 mm², Metallgehäuse innen mindestens 155 × 105 × 50 mm, M3-Abstandsbolzen, davon einer aus Nylon.
- Kritische Teile: **ISO1540** (nicht ISO1541), **TMA 0505S** (nicht B0505S), **74ACT157** (nicht HC/HCT), PhotoMOS **TLP222A** oder AQY212EH.

### 2. Platine fertigen lassen

[pcb/fertigung/THC_gerber.zip](pcb/fertigung/THC_gerber.zip) beim Leiterplattenhersteller hochladen (z. B. JLCPCB, PCBWay, Aisler): 150 × 100 mm, 2 Lagen, FR4 1,6 mm, 35 µm Kupfer, HASL. Der Trennschlitz unter U10 liegt auf der Lage Edge.Cuts und muss mitgefräst werden.

### 3. Bestücken

- Interaktiv: [THC_Bestueckung.html](THC_Bestueckung.html), zum Ausdrucken: [THC_Bestueckung.pdf](pcb/fertigung/THC_Bestueckung.pdf).
- Reihenfolge und Hinweise: [pcb/README.md, Abschnitt „Bestückung“](pcb/README.md#bestückung--reihenfolge). Der ISO1540 (einziges SMD-Teil) kommt zuerst. Das ADS1115-Modul steckt mit VDD links, Befestigungsloch H5 auf der Messinsel nur mit Nylon.
- Vor dem ersten Einschalten die Messungen aus [pcb/README.md](pcb/README.md#prüfung-vor-dem-ersten-einschalten-ohne-esp32-ohne-module) machen. Wichtigste: GND ↔ GND_ISO muss offen sein (über 10 MΩ).

### 4. Firmware flashen

Mit [PlatformIO](https://platformio.org/) (VS Code-Erweiterung oder CLI):

```bash
cd firmware
pio run                 # kompilieren
pio run -t upload       # auf das ESP32 DevKit flashen
pio device monitor      # Statusausgabe, 115200 Baud
```

Vorher prüfen, ob das ESP32-Board eine Diode zwischen USB-5 V und VIN hat. Wenn nicht, beim Flashen die 24 V abklemmen.

### 5. WLAN einrichten (optional)

Nur nötig, wenn du Kerf nutzen willst. In der seriellen Konsole (115200 Baud, Zeilenende LF):

```text
wifi <Name> <Passwort>
wifi "Name mit Leerzeichen" <Passwort>
wifi aus        # Zugangsdaten löschen, WLAN aus
wifi            # Zustand anzeigen
```

Die Zugangsdaten landen im Flash (NVS) des ESP32, nicht im Quellcode. Der THC übernimmt sie nur im Zustand AUS und startet dann neu. Danach ist er unter `ws://thc-plasma.local:81/` erreichbar.

### 6. Verdrahten

- Schritt für Schritt: [THC_Verdrahtungsplan.html](THC_Verdrahtungsplan.html).
- Klemmenbelegung als Tabelle: [pcb/README.md](pcb/README.md#klemmenbelegung).
- Display und Encoder: [Bedienteil.md](Bedienteil.md).
- Die Messleitung (X7 ↔ CPC 5/6) geschirmt verlegen, den Schirm nur am Plasmagerät auf PE.

### 7. FluidNC konfigurieren

[fluidnc_plasma_snippet.yaml](fluidnc_plasma_snippet.yaml) in die Corgi-Konfiguration übernehmen. Es enthält `PlasmaSpindle:` (Torch-Start und Arc-OK) und `user_outputs.digital0_pin` für die THC-Freigabe.

- Die `gpio.XX` sind Platzhalter. Trag die Pins aus deiner Corgi-Konfiguration ein.
- Step-Pins aktiv HIGH lassen, also kein `:low` am `step_pin`. Sonst erzeugt jede Umschaltung der Weiche eine Flanke.
- `Steps/mm Z` im THC-Menü muss gleich dem Wert der Z-Achse in FluidNC sein.
- Der CAM-Postprozessor muss pro Schnitt `M62 P0` (THC an) und `M63 P0` (einfrieren/aus) setzen und nach `M5` immer nach oben freifahren. Ablauf und Regeln: [Baudokument, Abschnitt 6](THC_Baudokument.md#6-fluidnc-konfiguration-und-cam).

### 8. Inbetriebnahme und Einstellen

Der genaue Ablauf steht im [Baudokument, Abschnitt 7](THC_Baudokument.md#7-inbetriebnahme). Kurz:

1. Ohne Plasma: Versorgung, I2C-Geräte im Serial-Log, Z von FluidNC verfahrbar (auch mit stromlosem ESP32).
2. Kalibrieren: Labornetzteil an den Messeingang, Anzeige gegen `V-Skal` (100) und `V-Offset` abgleichen.
3. Richtung: Spannung über Soll muss Z nach unten fahren. Sonst `DIR_UP_LEVEL` in [thc_config.h](firmware/include/thc_config.h) umdrehen.
4. Reset-Test: ESP32 im Zustand AKTIV resetten, Z muss sofort wieder von FluidNC verfahrbar sein.
5. Not-Aus-Test: Not-Aus gedrückt, `M3` → kein Durchgang zwischen CPC 3 und CPC 4.
6. Trockenlauf ohne Brenner: Z-Position in FluidNC vor und nach dem Programm gleich, `amb=0` im Log.
7. Erster Schnitt vorsichtig: Gain 0,2, Totband 3 V, Max. hoch 5 mm. Dann Gain erhöhen, bis die Fuge gleichmäßig ist, ohne dass Z pumpt.

Die Sollspannung kommt aus dem Cut-Chart des Powermax (Material, Blechdicke, Strom, Verschleißteile).

## Tests am PC

Die Simulation kompiliert die echten Dateien `step_engine.cpp` und `thc_controller.cpp` gegen nachgebildete ESP32-Hardware und simuliert FluidNC, die Weiche, den Z-Motor und ein Blech mit wechselnder Höhe. Ein zweiter Test prüft das WebSocket-Protokoll (`remote.cpp`). Du brauchst nur `g++` (unter Windows z. B. MinGW):

```bash
sh firmware/test_host/run_tests.sh
```

Erwartete Ausgabe am Ende: `90 Prüfungen, 0 Fehler` und `Fernzugriff: 22 Prüfungen, 0 Fehler`.

Die OLED-Bildschirme lassen sich ebenfalls am PC rendern (braucht einmal `pio run`, damit die Adafruit-GFX-Bibliothek da ist):

```bash
sh firmware/test_host/ui_preview/run_ui_preview.sh
```

Nicht abgedeckt: echtes I2C-Verhalten, Bedienung des Menüs, das Zusammenspiel beider Kerne, ein FluidNC-Schritt genau im Umschaltmoment, Mindestpulsbreiten des Treibers. Das geht nur am Prüfstand.

## Stand

Stand Dezember 2026.

**Fertig**

- Schaltplan und Platine Rev A: ERC und DRC ohne Fehler, auch mit den Abstandsregeln für Messinsel und Startkreis (Prüfstatus in [pcb/README.md](pcb/README.md#prüfstatus-12112026)).
- Fertigungsdaten, Stückliste, Bestückungsplan.
- Firmware mit WLAN-Schnittstelle für Kerf. PC-Test: 90 + 22 Prüfungen ohne Fehler.
- Zwei unabhängige Review-Runden für Hardware und Firmware, Befunde eingearbeitet ([THC_Konzeptpruefung.md](THC_Konzeptpruefung.md)).

**Noch nicht gemacht**

- Der THC ist noch nicht aufgebaut und nicht an der Maschine getestet. Die Maschine selbst ist auch noch nicht fertig.
- Einige Teile sind noch nicht bestellt (siehe [Einkaufsliste.md](Einkaufsliste.md), „Noch offen“).

**Offene Punkte, die nur am Prüfstand oder an der Maschine zu klären sind**

- Echtes I2C-Verhalten, Zusammenspiel der beiden Kerne, ein FluidNC-Schritt genau im Umschaltmoment.
- Liefert der Corgi-Ausgang genug Strom für TRCH+ (kurz etwa 30 mA, dauerhaft etwa 8 mA)? Passt der Corgi-Eingang für AOK (Pull-up-Eingang, der Optokoppler zieht 3–7 mA)?
- FluidNC-Snippet: `PlasmaSpindle` ist in FluidNC als experimentell markiert, der Schlüssel `off_on_alarm` ist ungeprüft.
- Läuft der Schritt-Timer ohne Aussetzer, während das WLAN arbeitet? Hat das WLAN bei laufendem Plasma im Metallgehäuse Empfang?
- Regelrichtung (`DIR_UP_LEVEL`) und I2C-Adresse des Displays.

**Hinweise zu den Dokumenten**

- Abschnitt 5 des Baudokuments beschreibt die Firmware noch ohne WLAN. Aktuell ist [firmware/README.md](firmware/README.md).
- Das Baudokument nennt ein 0,96″-OLED (SSD1306). Gewählt ist inzwischen ein 2,42″-OLED mit SSD1309 ([Bedienteil.md](Bedienteil.md), [Einkaufsliste.md](Einkaufsliste.md)). Beide haben 128 × 64 Pixel und I2C, die Firmware nutzt den SSD1306-Treiber.

## Sicherheit

- **Hochspannung:** Die rohe Bogenspannung im Powermax liegt bei bis zu etwa 300 V DC (Leerlauf) und ist lebensgefährlich. Der THC wird nur an den geteilten Ausgang des CPC-Ports (Pin 5/6, interner Teiler 50:1) angeschlossen, nie direkt an Elektrode oder Werkstück. Am CPC-Anschluss nur bei gezogenem Netzstecker arbeiten. Hypertherm verlangt für die Maschinenschnittstelle qualifiziertes Personal.
- **Isolation:** Der Teiler im Powermax ist nicht isoliert. Die Trennung macht die Messinsel der Platine (TMA 0505S, ISO1540, mindestens 4 mm Kupferabstand, Frässchlitz). GND_ISO darf nie mit GND verbunden werden, H5 nur mit Nylonschraube.
- **Störungen:** Der Powermax 45 SYNC zündet per Blowback, nicht mit Hochfrequenz. Der Schneidstrom stört trotzdem stark: Elektronik ins Metallgehäuse, Messleitung geschirmt, Signalkabel getrennt von Motor- und Masseleitungen. Andere Plasmaquellen, vor allem solche mit HF-Zündung, sind hier nicht berücksichtigt.
- **Not-Aus in Hardware:** Ein eigener Öffner-Kontakt des Not-Aus gehört in die Startleitung CPC 3. Er schaltet den Brenner unabhängig von Platine, Corgi und PhotoMOS ab. Vor dem ersten Schnitt testen. `off_on_alarm: true` in FluidNC lassen.
- **Netz:** Die WebSocket-Schnittstelle hat keine Anmeldung. Jeder im selben Netz kann den Status lesen und bei THC aus Prozesswerte ändern. Nur im eigenen Netz betreiben.
- **Eigenes Risiko:** Das ist ein Bastelprojekt, an echter Hardware noch nicht getestet. Nachbau und Betrieb auf eigene Gefahr, ohne Gewähr.

## Lizenz

- Firmware sowie Test- und Generator-Skripte ([firmware/](firmware/), [pcb/gen/](pcb/gen/)): MIT, siehe [LICENSE-MIT](LICENSE-MIT).
- Hardware, also Schaltplan, Platine und Fertigungsdaten ([pcb/](pcb/) ohne `pcb/gen/`), dazu die Bau- und Verdrahtungsdokumente: CERN Open Hardware Licence Version 2 – Permissive (CERN-OHL-P-2.0), siehe [LICENSE-CERN-OHL-P](LICENSE-CERN-OHL-P).

Die Übersicht steht in [LICENSE](LICENSE).
