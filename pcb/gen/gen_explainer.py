"""
Erzeugt THC_Platine_verstehen.html — die bebilderte Einsteiger-Erklärung der Platine.
Platinenkarte aus den echten Bauteilpositionen (fp_boxes.json, aus THC.kicad_pcb exportiert).
Aufruf: python gen/gen_explainer.py <fp_boxes.json> <ausgabe.html>
"""
import html
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import design  # noqa: E402

E = html.escape
boxes = json.load(open(sys.argv[1], encoding="utf-8"))

# ------------------------------------------------------------------ Blöcke
BLOCKS = [
    ("versorgung", "Versorgung", "--b1",
     "Macht aus den 24 V der Maschine saubere 5 V für die ganze Platine.",
     "Das Netzteil im Kleinen. Ein Schaltregler (U1) arbeitet wie ein sehr schnell ein- und ausgeschalteter Wasserhahn mit "
     "Ausgleichsbehälter: Er gibt nur so viel Energie weiter, dass hinten genau 5 V herauskommen, und wird dabei kaum warm. "
     "Er verträgt 6,5 bis 36 V am Eingang. Davor sitzen eine selbstrückstellende Sicherung und eine Diode, die bei falsch "
     "gepolten Kabeln sperrt.",
     "Ohne 5 V ist die grüne LED aus und die Weiche schaltet gar nichts mehr durch — dann steht auch die Z-Achse. "
     "Deshalb hängt die Platine am Netzteil der Maschine: Ist die Maschine an, ist auch der THC versorgt."),
    ("gehirn", "Gehirn (ESP32)", "--b2",
     "Der Mikrocontroller: misst, rechnet und entscheidet 200-mal pro Sekunde, ob der Brenner höher oder tiefer muss.",
     "Das ESP32-Board ist ein fertiger kleiner Computer mit USB-Anschluss. Es steckt in zwei Buchsenleisten und lässt sich ohne Löten "
     "tauschen. Seine Ein- und Ausgänge vertragen nur 3,3 V — darum kommen alle Signale über Anpassungen (Pegelwandler, Optokoppler) zu ihm.",
     "Stürzt das Programm ab, startet ein Wächter (Task-Watchdog) den ESP32 nach 1 s neu. Während des Neustarts zieht ein "
     "Widerstand die Weiche automatisch auf FluidNC — die Maschine behält die Kontrolle über Z."),
    ("pegel", "Pegelwandler", "--b3",
     "Übersetzt die 5-V-Schrittsignale des Corgi in 3,3 V, damit der ESP32 mitzählen kann.",
     "Je zwei Widerstände bilden einen Spannungsteiler — wie zwei Wasserrutschen hintereinander: Am Übergang ist noch ⅔ der Höhe übrig. "
     "5 V × 20 kΩ / (10 kΩ + 20 kΩ) = 3,3 V. Die Originalleitung läuft unverändert weiter zur Weiche; der Teiler „hört nur mit“.",
     "Fehlt ein Teiler, sieht der ESP32 die Schritte nicht und verliert die Übersicht über die Z-Position — er würde dann gar nicht "
     "erst umschalten (Plausibilitätsprüfung)."),
    ("weiche", "Weiche (Multiplexer)", "--b4",
     "Entscheidet, wer den Z-Motor steuert: FluidNC (Normalfall) oder der THC (während des Schnitts).",
     "Der Chip 74ACT157 ist ein elektronischer Umschalter wie eine Bahnweiche mit zwei Gleisen: Eingang A kommt vom Corgi, Eingang B "
     "vom ESP32. Eine Steuerleitung (SELECT) stellt die Weiche. Ein 10-kΩ-Widerstand zieht sie wie eine Feder in die Grundstellung "
     "„FluidNC“, sobald der ESP32 nichts sagt. Über R14 liest der ESP32 zurück, ob die Weiche wirklich umgestellt hat. "
     "Zwei weitere Widerstände (R15, R30) halten die ESP32-Eingänge der Weiche auf einem festen Pegel, solange der ESP32 startet.",
     "Das ist die wichtigste Sicherheitsfunktion: ESP32 aus, abgestürzt oder gezogen → Weiche steht auf FluidNC, die Maschine fährt Z "
     "ganz normal. Ohne THC-Funktion, aber ohne Gefahr."),
    ("eingaenge", "Signal-Eingänge", "--b5",
     "Holen „THC freigeben“ (M62/M63) und „Bogen brennt“ (Arc-OK) sicher auf die Platine.",
     "Optokoppler (PC817) sind kleine Lichtschranken in einem Gehäuse: Strom bringt eine LED zum Leuchten, das Licht schaltet auf der "
     "anderen Seite einen Fototransistor. Zwischen beiden Seiten gibt es keinen Draht — Störungen und fremde Massen bleiben draußen. "
     "Der Arc-OK-Kontakt im Plasmagerät lässt Strom durch zwei LEDs in Reihe: eine meldet an den ESP32, eine an den Corgi.",
     "Fällt ein Signal weg, regelt der THC nicht (Freigabe fehlt) bzw. geht in den Rückzug (Bogen weg). FluidNC löst bei "
     "Bogenabriss selbst einen Alarm aus."),
    ("torch", "Brenner-Start", "--b6",
     "Schließt auf Befehl von FluidNC (M3) den Startkontakt des Plasmageräts — und nur dann.",
     "Hypertherm verlangt einen potenzialfreien Kontakt, also einen Schalter ohne eigene Spannung. Den liefert ein "
     "Halbleiterrelais (PhotoMOS, U7): innen eine LED, die zwei MOSFET-Transistoren durchschaltet — ein Schalter ohne Mechanik "
     "und ohne Kontaktabbrand. Davor sitzt ein kleiner Zeitfilter: Der Kondensator C6 muss sich erst über R20 aufladen, "
     "bevor Strom durch die rote LED und den PhotoMOS fließt. Kurze Spitzen beim Hochfahren des Corgi reichen dafür nicht. "
     "R21 entlädt den Kondensator wieder. Den Not-Aus schaltet man direkt in die Leitung zum Plasmagerät.",
     "Ohne aktives Signal vom Corgi bleibt der Kontakt offen: Corgi aus, Kabel ab oder Neustart → kein Zünden. "
     "Der Not-Aus in der Startleitung schaltet den Brenner unabhängig von der Platine ab."),
    ("mess", "Messseite (isoliert)", "--b7",
     "Misst die Lichtbogenspannung — elektrisch komplett getrennt vom Rest der Platine.",
     "Das Plasmagerät liefert die Bogenspannung geteilt durch 50 (z. B. 130 V → 2,6 V). Diese Leitung hängt aber am Lichtbogen-Stromkreis "
     "und darf nie mit der Masse der CNC verbunden werden. Darum hat die Messinsel unten rechts eine eigene Welt: eigene Masse (GND_ISO), "
     "eigene Versorgung über einen Mini-Trafo (U8, isolierter DC/DC-Wandler mit 3,6 mm Abstand zwischen Ein- und Ausgang) "
     "und einen Daten-Isolator (U10), der die Messwerte "
     "magnetisch/kapazitiv über eine Isolationsbarriere reicht. Das ADS1115-Modul ist der eigentliche „Spannungsmesser“: "
     "Er wandelt Spannung in Zahlen (16 Bit).",
     "Ohne Messwert geht der THC in HOLD (Höhe einfrieren). Die Isolation schützt die ganze Steuerung, falls auf der Plasmaseite "
     "etwas schiefgeht."),
    ("bedien", "Bedienteil-Anschluss", "--b8",
     "Verbindet Display und Drehknopf im Gehäusedeckel über ein Flachbandkabel.",
     "Ein 10-poliger Wannenstecker (verpolungssicher durch die Nut). Drei 10-kΩ-Widerstände sorgen dafür, dass die Drehknopf-Leitungen "
     "einen sauberen Ruhepegel haben, auch über ein längeres Kabel.",
     "Ohne Bedienteil läuft der THC mit den gespeicherten Einstellungen weiter; nur Anzeige und Einstellen fehlen."),
    ("klemmen", "Kabelklemmen", "--b9",
     "Hier enden die Kabel zu Corgi, Z-Treiber, Plasmagerät und Not-Aus.",
     "Schraubklemmen im Raster 5,08 mm. Links und unten alles Richtung Schaltschrank, rechts alles Richtung Plasmagerät — "
     "so wie die Kabel im Gehäuse ankommen.",
     "Die Belegung jeder Klemme steht im Bestückungsdruck und im Verdrahtungsatlas."),
]
GROUP_TO_BLOCK = {"Versorgung": "versorgung", "ESP32": "gehirn", "Pegelwandler": "pegel", "Multiplexer": "weiche",
                  "Enable": "eingaenge", "Arc-OK": "eingaenge", "Torch-Start": "torch", "Messseite": "mess",
                  "Bedienteil": "bedien", "Anschlüsse": "klemmen"}

ROLE = {
    "X1": "Klemme für 24 V vom Maschinennetzteil",
    "F1": "Rückstellende Sicherung: wird bei Kurzschluss hochohmig, nach dem Abkühlen leitet sie wieder",
    "D1": "Verpolschutz: Diode als Einbahnstraße — falsch gepolt fließt nichts",
    "C1": "Elko als Puffer vor dem Regler (fängt Spannungseinbrüche ab)",
    "U1": "Schaltregler TSR 1-2450: 24 V → 5 V (Bauform wie ein 7805, wird aber kaum warm, verträgt bis 36 V)",
    "C2": "Elko: glättet die 5 V", "C3": "Keramik-C: filtert schnelle Störungen auf den 5 V",
    "C4": "Großer Elko nah am ESP32: liefert Stromspitzen (der ESP32 zieht kurzzeitig viel)",
    "R1": "Vorwiderstand für die grüne LED (begrenzt den Strom auf ~3 mA)",
    "D3": "Grüne LED: „5 V vorhanden“",
    "J1": "Buchsenleiste für die linke ESP32-Stiftreihe",
    "J2": "Buchsenleiste rechte Reihe (Boards mit 25,4 mm Reihenabstand)",
    "J3": "Alternative rechte Reihe (Boards mit 22,86 mm) — nur J2 oder J3 bestücken",
    "R2": "Teiler oben, Z-STEP", "R3": "Teiler unten, Z-STEP", "R4": "Teiler oben, Z-DIR", "R5": "Teiler unten, Z-DIR",
    "R6": "Teiler oben, X-STEP (Ecken-Erkennung)", "R7": "Teiler unten, X-STEP",
    "R8": "Teiler oben, Y-STEP (Ecken-Erkennung)", "R9": "Teiler unten, Y-STEP",
    "U2": "Der Weichen-Chip 74ACT157 (4 Weichen in einem Gehäuse, 2 werden genutzt)",
    "C5": "Abblock-Kondensator: kleiner Energiespeicher direkt am Chip gegen Spannungseinbrüche beim Schalten",
    "R10": "33 Ω in der STEP-Leitung zum Treiber: dämpft Schwingungen auf dem Kabel",
    "R11": "33 Ω in der DIR-Leitung zum Treiber",
    "R12": "1 kΩ zwischen ESP32 und Weichen-Steuerung (Schutz)",
    "R13": "10 kΩ „Rückholfeder“: zieht die Weiche auf FluidNC, wenn der ESP32 schweigt",
    "R14": "1 kΩ Rückmeldeleitung: der ESP32 prüft, ob die Weiche wirklich umgestellt hat",
    "R15": "47 kΩ Pulldown: hält den THC-Schritteingang der Weiche ruhig, solange der ESP32 startet",
    "R30": "47 kΩ Pulldown: hält den THC-Richtungseingang der Weiche ruhig, solange der ESP32 startet",
    "R16": "Vorwiderstand für die Optokoppler-LED (5 V → ~8 mA)",
    "U4": "Optokoppler „THC freigeben“ (M62/M63)",
    "R17": "Pull-up: hält den ESP32-Eingang auf 3,3 V, solange der Optokoppler nicht schaltet",
    "R18": "180 Ω: begrenzt den Strom in der Arc-OK-Schleife auf ~14 mA — auch bei Kurzschluss im Kabel",
    "U5": "Optokoppler „Bogen brennt“ → ESP32", "U6": "Optokoppler „Bogen brennt“ → Corgi",
    "R19": "Pull-up für den Arc-OK-Eingang des ESP32",
    "R20": "150 Ω: lädt den Startfilter C6 und begrenzt den LED-Strom (~8 mA)",
    "C6": "100 µF Startfilter: erst nach ~15 ms Dauersignal fließt Strom — Störspitzen zünden nicht",
    "R21": "4,7 kΩ: entlädt C6, damit der Filter auch nach dem Abschalten wieder wirkt",
    "D11": "Rote LED: „Brenner-Start aktiv“ (liegt in Reihe mit der PhotoMOS-LED)",
    "U7": "PhotoMOS-Halbleiterrelais TLP222A: potenzialfreier Schalter für den Startkreis des Plasmageräts",
    "X7": "Klemme für die geteilte Bogenspannung (CPC 6/5, geschirmtes Kabel)",
    "R24": "100 kΩ 1 %: obere Hälfte des 2:1-Teilers", "R25": "100 kΩ 1 %: untere Hälfte des 2:1-Teilers",
    "C9": "10 nF: Tiefpass, glättet Störspitzen des Plasmas",
    "U8": "Isolierter DC/DC-Wandler TMA 0505S: Mini-Trafo, überträgt Energie über die Isolationsgrenze (1000 V)",
    "C10": "Abblock-C am Eingang des DC/DC", "C11": "Puffer-Elko hinter dem DC/DC",
    "U9": "Spannungsregler 3,3 V für die Messseite (hält die Spannung stabil)",
    "C12": "Elko am Reglerausgang (für die Stabilität des Reglers nötig)", "C13": "Abblock-C für das ADC-Modul",
    "U10": "I²C-Isolator ISO1540: reicht die Messdaten über die Barriere, ohne Drahtverbindung",
    "C14": "Abblock-C Isolator (Messseite)", "C15": "Abblock-C Isolator (ESP32-Seite)",
    "R26": "Pull-up I²C-Datenleitung (Messseite)", "R27": "Pull-up I²C-Taktleitung (Messseite)",
    "R28": "Pull-up I²C-Datenleitung (ESP32-Seite)", "R29": "Pull-up I²C-Taktleitung (ESP32-Seite)",
    "J4": "Buchse für das ADS1115-Modul (der eigentliche Spannungsmesser, 16 Bit)",
    "J5": "Wannenstecker für das Flachbandkabel zum Bedienteil",
    "R32": "Pull-up Drehknopf Spur A", "R33": "Pull-up Drehknopf Spur B", "R34": "Pull-up Drehknopf-Taster",
    "X2": "Klemme: Schrittsignale vom Corgi (Z, optional X/Y)",
    "X3": "Klemme: Steuersignale vom/zum Corgi (Freigabe, Brennerstart, Arc-OK)",
    "X4": "Klemme: Ausgang zum Z-Schrittmotortreiber",
    "X5": "Klemme: Plasmagerät (Startkontakt CPC 3/4 — Not-Aus-Öffner in CPC 3, Arc-OK CPC 12/14)",
}

parts_by_block = {b[0]: [] for b in BLOCKS}
part_block = {}
for p in design.PARTS:
    if p["ref"].startswith("H"):
        continue
    blk = GROUP_TO_BLOCK[p["grp"]]
    if p["ref"] == "X1":
        blk = "versorgung"
    if p["ref"] == "X7":
        blk = "mess"
    part_block[p["ref"]] = blk
    parts_by_block[blk].append(p["ref"])
missing = [r for r in part_block if r not in ROLE]
assert not missing, "Rolle fehlt: %s" % missing

# ------------------------------------------------------------------ Platinenkarte (SVG)
W, H = design.BOARD_W, design.BOARD_H
svg = ['<svg id="board" viewBox="-2 -2 %.0f %.0f" role="img" aria-label="Platine von oben, Bauteile farbig nach Funktionsblock">' % (W + 4, H + 4)]
svg.append('<rect x="0" y="0" width="%.0f" height="%.0f" rx="2" class="pcb"/>' % (W, H))
svg.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" class="isozone"/>' %
           (design.MOAT_X[1], design.MOAT_Y[1], W - design.MOAT_X[1], H - design.MOAT_Y[1]))
svg.append('<path d="M%.1f %.1f V%.1f M%.1f %.1f H%.1f" class="moat"/>' %
           (design.ISO_X, design.ISO_Y, H, design.ISO_X, design.ISO_Y, W))
for ref in ["H1", "H2", "H3", "H4", "H5"]:
    b = boxes[ref]
    svg.append('<circle cx="%.1f" cy="%.1f" r="1.6" class="hole"/>' % (b["x"] + b["w"] / 2, b["y"] + b["h"] / 2))
# große Bauteile zuerst, kleine obendrauf
order = sorted(part_block, key=lambda r: -(boxes[r]["w"] * boxes[r]["h"]))
for ref in order:
    b = boxes[ref]
    blk = part_block[ref]
    pad = 0.35
    svg.append('<g class="part" data-block="%s" data-ref="%s" tabindex="-1"><title>%s — %s</title>'
               '<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" rx="0.8" style="--c:var(%s)"/>'
               % (blk, ref, ref, E(ROLE[ref]), b["x"] + pad, b["y"] + pad, b["w"] - 2 * pad, b["h"] - 2 * pad,
                  dict((x[0], x[2]) for x in BLOCKS)[blk]))
    fs = 1.9 if min(b["w"], b["h"]) > 5 else 1.4
    svg.append('<text x="%.2f" y="%.2f" font-size="%.1f">%s</text></g>' % (b["x"] + b["w"] / 2, b["y"] + b["h"] / 2 + fs * 0.35, fs, ref))
svg.append('<text x="%.1f" y="%.1f" class="zonelabel">ISOLIERTE MESSINSEL</text>' % (design.MOAT_X[1] + 1.5, H - 1.5))
svg.append('<text x="1.5" y="-0.4" class="edge">← Schaltschrank</text>')
svg.append('<text x="%.1f" y="-0.4" class="edge" text-anchor="end">Plasmagerät →</text>' % W)
svg.append("</svg>")
board_svg = "\n".join(svg)

data = {b[0]: dict(title=b[1], color=b[2], short=b[3], text=b[4], fail=b[5],
                   parts=[[r, ROLE[r], boxes[r]["val"]] for r in parts_by_block[b[0]]]) for b in BLOCKS}
chips = "".join('<button type="button" class="chip" data-block="%s" style="--c:var(%s)"><span class="sw"></span>%s'
                '<span class="n">%d</span></button>' % (b[0], b[2], E(b[1]), len(parts_by_block[b[0]])) for b in BLOCKS)
total = len(part_block)

template = open(os.path.join(os.path.dirname(__file__), "explainer_template.html.in"), encoding="utf-8").read()
out = (template.replace("{{BOARD_SVG}}", board_svg).replace("{{CHIPS}}", chips)
       .replace("{{DATA}}", json.dumps(data, ensure_ascii=False)).replace("{{TOTAL}}", str(total)))
open(sys.argv[2], "w", encoding="utf-8").write(out)
print("geschrieben:", sys.argv[2], "Bauteile:", total)
