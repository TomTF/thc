"""
Erzeugt THC_Bestueckung.html — interaktiver Bestückungsplan (Platinenbild, Polung, Farbringe, Reihenfolge).
Alle Positionen, Pads und Netze kommen direkt aus THC.kicad_pcb.
Aufruf (aus pcb/):  "<KiCad>/bin/python.exe" gen/gen_bestueckung.py THC.kicad_pcb ../THC_Bestueckung.html
"""
import json
import math
import os
import re
import sys

import pcbnew

BOARD, OUT = sys.argv[1], sys.argv[2]
TEMPLATE = os.path.join(os.path.dirname(__file__), "bestueckung_template.html.in")
OX, OY = 20.0, 20.0          # Platinenursprung (Edge.Cuts-Ecke oben links)
W, H = 150.0, 100.0


def mm(v):
    return round(pcbnew.ToMM(v), 3)


b = pcbnew.LoadBoard(BOARD)

# ------------------------------------------------------------------ Bauteile einlesen
parts = {}
for fp in b.GetFootprints():
    pads = []
    for p in fp.Pads():
        pads.append(dict(n=p.GetNumber(), x=round(mm(p.GetPosition().x) - OX, 3), y=round(mm(p.GetPosition().y) - OY, 3),
                         w=mm(p.GetSize().x), h=mm(p.GetSize().y),
                         sq=p.GetShape() in (pcbnew.PAD_SHAPE_RECT, pcbnew.PAD_SHAPE_ROUNDRECT),
                         smd=p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD, net=p.GetNetname()))
    pads.sort(key=lambda d: int(d["n"]) if d["n"].isdigit() else 0)
    cy = fp.GetCourtyard(pcbnew.F_CrtYd)
    bb = cy.BBox() if cy.OutlineCount() else fp.GetBoundingBox(False)
    parts[fp.GetReference()] = dict(
        ref=fp.GetReference(), val=fp.GetValue(), fp=str(fp.GetFPID().GetLibItemName()),
        x=round(mm(fp.GetPosition().x) - OX, 3), y=round(mm(fp.GetPosition().y) - OY, 3),
        rot=fp.GetOrientation().AsDegrees(),
        bx=round(mm(bb.GetLeft()) - OX, 3), by=round(mm(bb.GetTop()) - OY, 3), bw=mm(bb.GetWidth()), bh=mm(bb.GetHeight()),
        pads=pads)

slots = []
for d in b.GetDrawings():
    if d.GetLayerName() == "Edge.Cuts" and d.GetShapeStr() == "Rect":
        a, e = d.GetStart(), d.GetEnd()
        r = [mm(a.x) - OX, mm(a.y) - OY, mm(e.x) - OX, mm(e.y) - OY]
        if r[2] - r[0] < W - 1:
            slots.append(r)


# ------------------------------------------------------------------ Hilfen für Richtungsangaben
def dirword(dx, dy):
    if abs(dx) >= abs(dy):
        return "rechts" if dx > 0 else "links"
    return "unten" if dy > 0 else "oben"


def corner(px, py, cx, cy):
    v = "oben" if py < cy else "unten"
    h = "links" if px < cx else "rechts"
    return f"{v} {h}"


def pad(p, n):
    return next(q for q in p["pads"] if q["n"] == str(n))


def nearest_edge(cx, cy):
    d = {"links": cx, "rechts": W - cx, "oben": cy, "unten": H - cy}
    return min(d, key=d.get)


def rvalue(s):
    s = s.split()[0]
    m = re.fullmatch(r"(\d+)([kKmM]?)(\d*)", s)
    num, unit, frac = m.groups()
    mult = {"": 1, "k": 1e3, "K": 1e3, "m": 1e6, "M": 1e6}[unit]
    return float(num + ("." + frac if frac else "")) * mult


COLORS = ["schwarz", "braun", "rot", "orange", "gelb", "grün", "blau", "violett", "grau", "weiß"]


def bands(v, n_sig):
    e = 0
    while round(v / 10 ** e) >= 10 ** n_sig:
        e += 1
    while round(v / 10 ** e) < 10 ** (n_sig - 1):
        e -= 1
    digits = str(int(round(v / 10 ** e))).zfill(n_sig)
    out = [COLORS[int(c)] for c in digits]
    out.append({-2: "silber", -1: "gold"}.get(e, COLORS[e] if e >= 0 else "?"))
    return out


def ohm_text(v):
    if v >= 1000:
        s = f"{v / 1000:g}".replace(".", ",")
        return s + " kΩ"
    return f"{v:g} Ω"


# ------------------------------------------------------------------ Typ + Orientierungstext je Bauteil
info = {}
for ref, p in parts.items():
    f = p["fp"]
    cx = p["bx"] + p["bw"] / 2
    cy = p["by"] + p["bh"] / 2
    t, hint, extra = "", "", {}
    if f.startswith("R_Axial"):
        t = "res"
        v = rvalue(p["val"])
        extra = dict(ohm=ohm_text(v), b5=bands(v, 3) + ["braun"], b4=bands(v, 2) + ["gold"])
        hint = "Keine Polung. Farbringe der Ordnung halber einheitlich von links bzw. oben lesbar einsetzen."
    elif f.startswith("C_Disc"):
        t = "cer"
        code = {"100n": "104", "10n C0G": "103"}.get(p["val"], "")
        hint = f"Keine Polung. Aufdruck auf dem Kondensator: „{code}“." if code else "Keine Polung."
    elif f.startswith("CP_Radial"):
        t = "elko"
        p1, p2 = pad(p, 1), pad(p, 2)
        extra = dict(d=float(re.search(r"D([\d.]+)mm", f).group(1)))
        hint = (f"Gepolt! Langes Bein (+) ins eckige Pad, also nach {dirword(p1['x'] - p2['x'], p1['y'] - p2['y'])}. "
                f"Der helle Streifen mit „−“ auf dem Becher zeigt nach {dirword(p2['x'] - p1['x'], p2['y'] - p1['y'])}.")
    elif f.startswith("D_DO-41"):
        t = "diode"
        p1, p2 = pad(p, 1), pad(p, 2)
        hint = f"Gepolt! Der silberne Ring (Kathode) zeigt nach {dirword(p1['x'] - p2['x'], p1['y'] - p2['y'])}, zum eckigen Pad."
    elif f.startswith("LED"):
        t = "led"
        p1, p2 = pad(p, 1), pad(p, 2)
        extra = dict(col="#e5484d" if "rot" in p["val"] else "#3dbb6b")
        hint = (f"Gepolt! Kurzes Bein und abgeflachte Gehäuseseite (Kathode) ins eckige Pad, also nach "
                f"{dirword(p1['x'] - p2['x'], p1['y'] - p2['y'])}. Das lange Bein (Anode) kommt ins runde Pad.")
    elif f.startswith("DIP"):
        t = "dip"
        p1 = pad(p, 1)
        extra = dict(n=len(p["pads"]))
        where = corner(p1["x"], p1["y"], cx, cy)
        if ref == "U2":
            hint = (f"Erst nur die Fassung einlöten: Kerbe der Fassung zur Pin-1-Seite ({where}). "
                    "Der Chip kommt ganz am Schluss hinein, Kerbe in dieselbe Richtung.")
        else:
            hint = f"Direkt einlöten (ohne Fassung). Punkt bzw. Kerbe = Pin 1, gehört {where} ins eckige Pad."
    elif f.startswith("TO-92"):
        t = "to92"
        hint = ("Die flache Seite mit Aufdruck zeigt nach unten (Richtung J4), die runde Seite nach oben. "
                "Dann liegt Pin 1 (OUT) links im eckigen Pad, Pin 3 (IN) rechts.")
    elif "TSR-1" in f:
        t = "dcdc"
        hint = ("Pin 1 (Vin, am Gehäuse markiert) ins eckige Pad rechts. Das Gehäuse steht dann über dem Rahmen "
                "auf dem Bestückungsdruck und ragt nach unten über die Pins hinaus.")
    elif "TMA" in f:
        t = "dcdc"
        hint = ("Pin 1 (+Vin, Punkt am Gehäuse) ins eckige Pad links. Das Gehäuse steht über dem Rahmen und ragt "
                "nach unten. Pin 5 fehlt beim TMA, die Lücke ist normal.")
    elif f.startswith("SOIC"):
        t = "soic"
        p1 = pad(p, 1)
        hint = (f"SMD auf der Oberseite, als Erstes löten. Punkt bzw. abgeschrägte Kante (Pin 1) nach "
                f"{corner(p1['x'], p1['y'], p['x'], p['y'])}. Der Chip sitzt über dem Frässchlitz, das ist so gewollt.")
    elif f.startswith("PinSocket"):
        t = "sock"
        if ref == "J4":
            hint = ("Buchsenleiste 1×10. Zum Ausrichten auf die Stifte des ADS1115-Moduls stecken, dann einlöten. "
                    "Keine Polung an der Leiste.")
        elif ref == "J3":
            hint = ("NUR wenn dein ESP32-Board 22,86 mm Reihenabstand hat. Sonst bleibt J3 leer und J2 wird bestückt. "
                    "Nie beide!")
        elif ref == "J2":
            hint = ("NUR wenn dein ESP32-Board 25,4 mm Reihenabstand hat (Normalfall beim DOIT-Board). Sonst J3. "
                    "Nie beide!")
        else:
            hint = "Buchsenleiste 1×15. Tipp: beide Leisten auf das ESP32-Board stecken und so gemeinsam einlöten, dann sitzen sie parallel."
    elif f.startswith("IDC"):
        t = "idc"
        hint = "Wannenstecker 2×5: die Aussparung im Kragen (Nut) zeigt nach links. Pin 1 ist oben links (Dreieck im Druck)."
    elif f.startswith("TerminalBlock"):
        t = "term"
        side = nearest_edge(cx, cy)
        extra = dict(side=side)
        hint = (f"Kabelöffnungen nach {side} zum Platinenrand, Schrauben nach oben. "
                + ("Aus 2-poligen Klemmen zusammenschieben (Schwalbenschwanz), dann als Block einlöten." if len(p["pads"]) > 2 else ""))
    elif f.startswith("Fuse"):
        t = "ptc"
        hint = "Keine Polung. Gelbe Scheibe, Beinchen mit Knick nicht ganz durchdrücken."
    elif f.startswith("MountingHole"):
        t = "hole"
        hint = ("Abstandsbolzen aus NYLON mit Nylonschraube! Das Loch liegt auf der isolierten Messseite."
                if ref == "H5" else "Abstandsbolzen M3, Metall oder Nylon.")
    info[ref] = dict(type=t, hint=hint, **extra)

# ------------------------------------------------------------------ Bestückungsschritte (flach → hoch)
def refs(pfx_list):
    out = []
    for r in pfx_list:
        if r.endswith("*"):
            out += sorted([k for k in parts if re.fullmatch(r[:-1] + r"\d+", k)], key=lambda s: int(re.sub(r"\D", "", s)))
        else:
            out.append(r)
    return out


STEPS = [
    dict(id="smd", title="ISO1540 (SMD)", refs=["U10"],
         tips=["Als Erstes, solange die Platine noch flach aufliegt.",
               "Ein Eck-Pad vorverzinnen, Chip mit der Pinzette auflegen und ausrichten, dieses eine Bein anheften.",
               "Lage prüfen (alle 8 Beine mittig auf den Pads), erst dann die übrigen Beine löten.",
               "Brücken mit Flussmittel und Entlötlitze entfernen. Zum Schluss mit der Lupe kontrollieren."]),
    dict(id="res", title="Widerstände", refs=refs(["R*"]),
         tips=["Beine im Rastermaß 10,16 mm abbiegen, Widerstand flach auf die Platine drücken.",
               "Vor dem Einsetzen jeden Wert mit dem Multimeter prüfen. Auf blauen Metallschicht-Widerständen sind Rot, Orange und Braun schwer zu unterscheiden.",
               "Am besten wertweise vorgehen (Tabelle unten), dann verwechselt man nichts.",
               "In der Platinenansicht verdecken die Bezeichnungen die Ringe: unter dem Bild „Bezeichnungen“ ausschalten.",
               "Beine auf der Unterseite leicht spreizen, löten, mit dem Seitenschneider kürzen."]),
    dict(id="diode", title="Diode", refs=["D1"],
         tips=["Verpolschutz-Diode 1N5819. Die Richtung des silbernen Rings ist entscheidend."]),
    dict(id="cer", title="Keramik-Kondensatoren", refs=["C3", "C5", "C9", "C10", "C13", "C14", "C15"],
         tips=["„104“ = 100 nF, „103“ = 10 nF (nur C9).", "Keine Polung, flach bzw. dicht an die Platine."]),
    dict(id="ic", title="IC-Fassung, Optokoppler, PhotoMOS", refs=["U2", "U4", "U5", "U6", "U7"],
         tips=["U2: nur die DIP-16-Fassung. Der 74ACT157 wird erst nach dem Spannungstest eingesteckt.",
               "U4–U6 (PC817) und U7 (AQY212EH) direkt einlöten. Zum Fixieren zwei diagonale Beine zuerst löten.",
               "Pin 1 ist am Bauteil mit einem Punkt oder einer Kerbe markiert, auf der Platine mit dem eckigen Pad."]),
    dict(id="led", title="LEDs", refs=["D3", "D11"],
         tips=["D3 grün (Versorgung), D11 rot (Brennerstart).",
               "Kurzes Bein = Kathode = eckiges Pad. Die LED kann direkt aufsitzen oder etwas Abstand haben, je nachdem, ob sie durchs Gehäuse sichtbar sein soll."]),
    dict(id="small", title="Spannungsregler und Sicherung", refs=["U9", "F1"],
         tips=["U9 (LP2950) sitzt auf der isolierten Messseite.", "F1 ist eine selbstrückstellende Sicherung ohne Polung."]),
    dict(id="hdr", title="Buchsenleisten und Wannenstecker", refs=["J1", "J2", "J3", "J4", "J5"],
         tips=["Vorher am ESP32-Board den Abstand der beiden Stiftreihen messen: 25,4 mm → J2 bestücken, 22,86 mm → J3. Niemals beide.",
               "Leisten auf das Modul stecken und gemeinsam einlöten, dann passen sie später ohne Spannung.",
               "J5: Nut nach links."]),
    dict(id="elko", title="Elektrolyt-Kondensatoren", refs=["C1", "C2", "C4", "C6", "C11", "C12"],
         tips=["Alle gepolt: + ins eckige Pad, der Minus-Streifen auf dem Becher zur anderen Seite.",
               "C1 liegt an 24 V: nur der 50-V-Typ (47 µF / 50 V).",
               "C6 (100 µF): Platine sagt 10 V, der 16-V-Typ aus dem Kit ist ebenso richtig.",
               "C11, C12 (10 µF): der 50-V-Typ aus dem Kit passt auch, solange er ins Raster geht."]),
    dict(id="dcdc", title="DC/DC-Wandler", refs=["U1", "U8"],
         tips=["U1 (TSR 1-2450): 24 V → 5 V. U8 (TMA 0505S): isolierte 5 V für die Messseite.",
               "Pin 1 jeweils ins eckige Pad. Senkrecht ausrichten, erst ein Bein löten, Sitz prüfen, dann die anderen."]),
    dict(id="term", title="Schraubklemmen", refs=["X1", "X2", "X3", "X4", "X5", "X7"],
         tips=["Die 4- und 6-poligen Klemmen aus 2-poligen zusammenschieben, bevor sie eingesetzt werden.",
               "Kabelöffnungen immer zum Platinenrand.",
               "Die Pads hängen teils an großen Kupferflächen: etwas länger und heißer löten, bis das Zinn sauber ins Loch läuft."]),
    dict(id="final", title="Prüfen, Module, Montage", refs=["H1", "H2", "H3", "H4", "H5", "ESP", "ADS"],
         tips=["Erst ohne ESP32, ADS1115 und 74ACT157: mit dem Multimeter auf Kurzschluss prüfen (24 V–GND, 5 V–GND).",
               "24 V anlegen: grüne LED D3 leuchtet, an X4 Pin 4 gegen Pin 3 liegen ≈ 5 V. Spannung wieder aus.",
               "Dann einstecken: 74ACT157 in die Fassung (Kerbe nach oben), ESP32 (USB-Buchse zum oberen Rand, Metallschirm oben), ADS1115-Modul (Bauteile oben).",
               "Abstandsbolzen: H1–H4 beliebig, H5 auf der Messseite unbedingt aus Nylon."]),
    dict(id="ui", title="Bedienteil verkabeln (Display + Drehknopf)", refs=["KAB", "OLED", "ENC"], focus=["J5"],
         tips=["Nur am THC-Ende eine Pfostenbuchse aufpressen. Am Bedienteil wird das Kabel aufgeteilt und direkt an die Module gelötet, ein Adapter ist nicht nötig.",
               "Am Bedienteil-Ende das Kabel auf ca. 10 cm in zwei Stränge auftrennen: Teppichmesser in die Rille zwischen Ader 4 (gelb) und Ader 5 (grün).",
               "Adern 3 mm abisolieren, verzinnen und an die Stiftleisten der Module löten, jede Lötstelle mit Schrumpfschlauch.",
               "Zugentlastung mit Kabelbinder oder gedruckter Klemme direkt vor den Modulen. Die dünnen Litzen brechen sonst an der Lötstelle.",
               "Achtung, die Aderfarben sagen nichts über Plus und Minus: Rot (Ader 2) ist GND, Plus sind Braun (Ader 1) und Weiß (Ader 9).",
               "Vor dem ersten Anstecken mit gestecktem ESP32 messen: J5 Pin 1 gegen Pin 2 = 3,3 V.",
               "Test: Das OLED zeigt „ESP32 THC“. Jede Rastung am Drehknopf ändert die Sollspannung um 0,5 V. Ein kurzer Druck öffnet das Menü (nur wenn der THC aus ist).",
               "Bleibt das Display dunkel: SDA und SCL vertauscht? Sonst 2× 4,7 kΩ direkt am OLED nachrüsten, von VDD nach SCL und von VDD nach SDA.",
               "Ist das Bild verschoben oder fehlerhaft, verträgt sich der SSD1309 nicht mit der SSD1306-Bibliothek. Dann wird die Firmware auf U8g2 umgestellt."]),
]

# Pseudo-Positionen für die Verkabelung des Bedienteils (werden nicht auf der Platine gezeichnet)
EXTRA = {
    "KAB": dict(ref="KAB", type="extra", val="Flachbandkabel 10-adrig + Pfostenbuchse",
                hint="Regenbogenkabel: Braune Ader (Ader 1) auf Pin 1 der Pfostenbuchse (Dreieck), gleichmäßig im Schraubstock zupressen. "
                     "Die Nase der Buchse passt nur in einer Richtung in die Nut von J5 (links). Länge möglichst höchstens 1 m."),
    "OLED": dict(ref="OLED", type="extra", val="OLED 2,42″ SSD1309, I2C",
                 hint="Nach Namen anlöten, nicht 1:1: Rot (Ader 2) → GND, Braun (Ader 1) → VDD, Gelb (Ader 4) → SCL, Orange (Ader 3) → SDA. "
                      "Am Modul liegen die Pins in der Reihenfolge GND, VDD, SCL, SDA."),
    "ENC": dict(ref="ENC", type="extra", val="Drehencoder KY-040",
                hint="Grün (Ader 5) → CLK, Blau (Ader 6) → DT, Violett (Ader 7) → SW, Grau (Ader 8) → GND, Weiß (Ader 9) → + (3,3 V, nicht 5 V). "
                     "Schwarz (Ader 10) abschneiden. Ändert sich der Sollwert beim Drehen falsch herum: CLK und DT tauschen."),
}

# Pseudo-Bauteile für die steckbaren Module
MODULES = {
    "ESP": dict(ref="ESP", val="ESP32 DevKit (30 Pins)", x0=59.8, y0=1.0, x1=88.6, y1=53.0,
                hint="Metallschirm nach oben, USB-Buchse zum oberen Platinenrand (Richtung 24-V-Klemme X1). "
                     "Die Pin-Reihe EN … VIN steckt dann rechts in J1."),
    "ADS": dict(ref="ADS", val="ADS1115-Modul (Adafruit 1085)", x0=111.0, y0=80.0, x1=138.9, y1=98.6,
                hint="Bauteile nach oben, das Modul liegt über dem Rahmen auf der Messseite. VDD ist links, A3 rechts."),
}

# Wertgruppen für die Widerstands-Tabelle
rgroups = {}
for r in STEPS[1]["refs"]:
    v = rvalue(parts[r]["val"])
    rgroups.setdefault(v, []).append(r)
rtable = [dict(ohm=ohm_text(v), refs=rs, b5=info[rs[0]]["b5"], b4=info[rs[0]]["b4"]) for v, rs in sorted(rgroups.items())]

placed = {r for s in STEPS for r in s["refs"]}
missing = [r for r in parts if r not in placed]
if missing:
    sys.exit("Nicht in den Schritten: " + ", ".join(missing))

data = dict(
    board=dict(w=W, h=H, slots=slots, iso=[[96.8, 99.5], [96.8, 62.0], [149.5, 62.0]]),
    parts={r: dict(parts[r], **info[r]) for r in parts},
    modules=MODULES, extra=EXTRA, steps=STEPS, rtable=rtable,
)
html = open(TEMPLATE, encoding="utf-8").read().replace("/*__DATA__*/null", json.dumps(data, ensure_ascii=False))
open(OUT, "w", encoding="utf-8").write(html)
print("geschrieben:", OUT, len(html), "Bytes,", len(parts), "Bauteile")
