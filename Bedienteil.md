# Bedienteil: Display + Drehencoder an J5

Stand 19.11.2026. Display: Hailege 2,42″ SSD1309 I2C (siehe `Einkaufsliste.md`).

```
 THC-Platine                 Flachbandkabel 10-pol., ≤ 1 m          Bedienteil (gedrucktes Gehäuse)
┌──────────────┐   Pfostenbuchse ════════════════ Pfostenbuchse   ┌───────────────────────────────┐
│ J5 Wannen-   │◄──┘                                          └──►│ Variante B: Adapter (optional)│
│ stecker 2×5  │                                                  │  Wannenstecker 2×5            │
└──────────────┘                                                  │  Stiftleiste 1×4 ──Dupont──► OLED
                                                                  │  Stiftleiste 1×5 ──Dupont──► KY-040
                                                                  │  2× 4,7 kΩ (I2C-Pull-ups)     │
                                                                  │  3× 10 nF (optional)          │
                                                                  └───────────────────────────────┘
```

## 1. Drehencoder

### Was er können muss

| Anforderung | Warum |
|---|---|
| **Inkrementalgeber (Quadratur) mit Taster**, 5 Anschlüsse | A/B für Drehen, Taster für Menü/Quittieren |
| **Ein voller Impulszyklus pro Rastung** (z. B. 20 Impulse / 20 Rastungen) | Die Firmware zählt 4 Flanken = 1 Rastung (`ui.cpp`, `encDelta()`). Geber mit „15 Impulse / 30 Rastungen“ würden nur jede zweite Rastung zählen. |
| Betrieb an **3,3 V** | Die ESP32-Eingänge vertragen keine 5 V. |
| Panel-Montage | Gewindebuchse M7 × 0,75 mit Mutter, durch ein 7-mm-Loch in der Frontplatte |

### Empfehlung: KY-040-Modul

Das KY-040 ist ein EC11-Encoder (20 Impulse / 20 Rastungen) auf einer kleinen Platine mit Stiftleiste und
Pull-ups für A/B. Es erfüllt alle Punkte und lässt sich durch die Frontplatte schrauben.

- Beispiel: [5 Stück KY-040 mit Knopf, 5,96 €](https://www.amazon.de/dp/B0H6PN39NY) (20 Impulse/Umdrehung laut Angebot).
  Jedes andere KY-040 passt genauso. Ein Fünferpack lohnt sich als Ersatz.
- Achse 6 mm mit Abflachung (D-Form). Den Knopf könnt ihr auch selbst drucken, dann gern groß (≥ 25 mm) und geriffelt,
  damit er mit Handschuhen bedienbar ist.

**Anschlüsse am KY-040:**

| KY-040 | Funktion | an J5 | ESP32 |
|---|---|---|---|
| GND | Masse | Pin 8 | GND |
| + | Versorgung | Pin 9 | **3,3 V** (nicht 5 V!) |
| SW | Taster, schließt nach GND | Pin 7 | GPIO25 |
| DT | Spur B | Pin 6 | GPIO33 |
| CLK | Spur A | Pin 5 | GPIO32 |

- Der Taster auf dem KY-040 hat **keinen eigenen Pull-up**. Das macht R34 auf der THC-Platine, ebenso R32/R33 für A/B.
- Wenn der Sollwert beim Drehen im Uhrzeigersinn **kleiner** wird: am Adapter DT und CLK tauschen.

## 2. Verteiler / Adapter im Bedienteil

Ein Adapter ist **nicht nötig**. Das Kabel kann direkt aufgeteilt werden (Variante A). Der Adapter (Variante B)
ist nur bequemer, wenn ihr OLED und Encoder steckbar haben wollt.

### Belegung J5 = Adern im Flachbandkabel

Beim Flachbandkabel ist **Ader n = Pin n**. Beim vorhandenen Regenbogenkabel ist **Ader 1 braun**, danach rot, orange,
gelb, grün, blau, violett, grau, weiß, schwarz (Farbcode wie bei Widerständen). Braune Ader an Pin 1 (Dreieck auf der
Buchse). Bei grauem Kabel ist Ader 1 die rot markierte.

**Achtung:** Die Farben sagen nichts über Plus und Minus. **Rot (Ader 2) ist GND**, Plus sind Braun (1) und Weiß (9).

| Pin / Ader | Farbe | Signal | geht an |
|---|---|---|---|
| 1 | braun | +3V3 | OLED VDD + Pull-ups |
| 2 | rot | GND | OLED GND |
| 3 | orange | SDA0 (GPIO21) | OLED SDA |
| 4 | gelb | SCL0 (GPIO22) | OLED SCL |
| 5 | grün | ENC_A (GPIO32) | KY-040 CLK |
| 6 | blau | ENC_B (GPIO33) | KY-040 DT |
| 7 | violett | ENC_SW (GPIO25) | KY-040 SW |
| 8 | grau | GND | KY-040 GND |
| 9 | weiß | +3V3 | KY-040 + |
| 10 | schwarz | GND | in Variante A abschneiden; in Variante B mit Pin 2/8 verbinden |

### Variante A: Kabel direkt aufteilen (empfohlen, keine Zusatzteile)

Nur am THC-Ende eine Pfostenbuchse aufpressen. Am Bedienteil-Ende:

1. Das Flachbandkabel auf ca. 10 cm in zwei Stränge auftrennen (Teppichmesser in die Rille zwischen Ader 4 gelb und Ader 5 grün):
   **Adern 1–4 (braun–gelb) → OLED**, **Adern 5–9 (grün–weiß) → KY-040**. Ader 10 (schwarz) abschneiden.
2. Adernenden 3 mm abisolieren, verzinnen und direkt an die Stiftleisten der Module löten
   (Zuordnung nach der Tabelle oben). Je Lötstelle ein Stück Schrumpfschlauch.
3. **Zugentlastung:** Kabel vor den Modulen mit Kabelbinder oder einer gedruckten Klemme am Gehäuse festsetzen.
   Die dünnen Litzen (AWG 28) brechen sonst an der Lötstelle.

**I2C-Pull-ups:** Erst ohne zusätzliche Widerstände testen. Die meisten OLED-Module haben eigene. Zeigt das
Display Fehler oder bleibt es dunkel:
- 2× 4,7 kΩ direkt an die Stiftleiste des OLED löten: von VDD nach SCL (Nachbarpin) und von VDD nach SDA
  (übernächster Pin), oder
- in der Firmware den I2C-Takt auf 100 kHz senken (siehe „Kabel“ unten).

Die 10-nF-Kondensatoren am Encoder lasst ihr in dieser Variante weg. Die Firmware wertet Prellen selbst richtig aus.

### Variante B: Adapter auf Lochraster (steckbar)

Lochrasterstück ca. 30 × 40 mm:

| Teil | Woher |
|---|---|
| Wannenstecker 2×5 (3M 302-S101) | zweites Exemplar aus der DigiKey-Bestellung |
| Stiftleiste 1×4 → OLED, Stiftleiste 1×5 → Encoder | aus einer 1×40-Stiftleiste abbrechen |
| 2× 4,7 kΩ: SDA → +3V3 und SCL → +3V3 | Kit |
| optional 3× 10 nF: CLK, DT, SW jeweils nach GND, direkt an der Stiftleiste | Kit |
| 9 Dupont-Kabel Buchse–Buchse, 10–20 cm | zum OLED und zum KY-040 |

Auf der Lötseite mit kurzen Drahtbrücken nach der Tabelle oben verdrahten. Pins 2, 8 und 10 (GND) untereinander
verbinden, ebenso Pins 1 und 9 (+3V3).

**Warum die Pull-ups:** Auf der THC-Platine gibt es für SDA0/SCL0 keine. Das OLED-Modul hat meist eigene, aber
oft zu schwach für 1 m Kabel bei 400 kHz. Mit 4,7 kΩ zusätzlich (parallel zu denen auf dem Modul) bleiben die
Flanken steil genug. Der ESP32 kann den Strom (≤ 2 mA) problemlos ziehen.

**Warum die 10 nF:** Zusammen mit den 10-kΩ-Pull-ups auf der THC-Platine glätten sie Störspitzen auf dem langen
Kabel (Zeitkonstante 0,1 ms; beim Drehen kommen die Flanken frühestens alle paar Millisekunden). Die Firmware
verkraftet Prellen schon selbst, die Kondensatoren sind eine Reserve für die Plasma-Umgebung.

### Kabel

- **Länge möglichst ≤ 1 m.** Bei Bedarf 1,5 m (ganze DigiKey-Rolle) testen. Falls das Display dann Fehler zeigt,
  in der Firmware den I2C-Takt von 400 kHz auf 100 kHz senken (`ui.cpp`, `Wire.begin(...)`). Das macht die
  Anzeige etwas träger, die Regelung ist davon nicht betroffen (läuft in einer eigenen Task, Messung auf
  einem eigenen I2C-Bus).
- Flachbandkabel nicht parallel zum Brennerschlauch oder zu den Motorleitungen führen.
- Das OLED nicht an Pins 1/2 vorbei mit 5 V versorgen: Die I2C-Pegel gehen direkt auf den ESP32.

## Erster Test

1. Ohne Display und Encoder: THC einschalten, mit dem Multimeter an der Pfostenbuchse prüfen: Pin 1/9 = 3,3 V
   gegen Pin 2, Pin 5/6/7 = 3,3 V (Pull-ups).
2. Adapter, OLED und Encoder anstecken. Das OLED muss „ESP32 THC“ zeigen.
3. Bleibt es dunkel: Verdrahtung SDA/SCL prüfen (vertauscht?), dann I2C-Adresse per Scan (erwartet 0x3C).
4. Encoder drehen: Sollspannung ändert sich je Rastung um 0,5 V. Ändert sie sich nur bei jeder zweiten
   Rastung, passt der Encoder-Typ nicht (siehe Anforderungen oben).
5. Taster kurz drücken (THC aus) → Menü öffnet sich.
