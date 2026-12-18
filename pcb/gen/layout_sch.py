"""
Schaltplan-Layout der THC-Platine: Funktionsblöcke mit echten Leitungen.
Wird von gen_sch.py aufgerufen. Bauteile/Netze kommen aus design.py,
hier steht nur, WO etwas liegt und WIE es verdrahtet ist.

Regeln: Signalfluss links -> rechts, Versorgung über Versorgungssymbole,
globale Labels (Pfeilrahmen) nur für Signale zwischen den Blöcken,
lokale Labels benennen Leitungen innerhalb eines Blocks.
"""
import json
import os
import uuid

import design
import gen_sch
from schlib import Sheet, G, tw
from sexpr import Sym, dump

OUT = os.path.join(os.path.dirname(__file__), "..", "THC.kicad_sch")
ROOT_UUID = str(uuid.uuid5(gen_sch.NS, "root-sheet"))
PROJECT = "THC"

L, R, UP, DN = (-1, 0), (1, 0), (0, -1), (0, 1)

# Pinbelegung ESP32-DevKit V1 (30 Pin, DOIT), Stiftleisten von oben (EN bzw. GPIO23) gezählt
GPIO_L = {1: "EN", 2: "GPIO36 (VP)", 3: "GPIO39 (VN)", 4: "GPIO34", 5: "GPIO35", 6: "GPIO32", 7: "GPIO33",
          8: "GPIO25", 9: "GPIO26", 10: "GPIO27", 11: "GPIO14", 12: "GPIO12", 13: "GPIO13", 14: "GND", 15: "VIN"}
GPIO_R = {1: "GPIO23", 2: "GPIO22", 3: "TX0", 4: "RX0", 5: "GPIO21", 6: "GPIO19", 7: "GPIO18", 8: "GPIO5",
          9: "GPIO17", 10: "GPIO16", 11: "GPIO4", 12: "GPIO2", 13: "GPIO15", 14: "GND", 15: "3V3"}


# ---------------------------------------------------------------------------------------------- A Versorgung
def versorgung(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "Versorgung 24 V → 5 V")
    a = lambda x, y: (ox + x, oy + y)  # noqa: E731
    y = oy + 25.4
    S.place_pin("X1", 1, a(17.78, 25.4), mirror="y")
    S.fieldpos["X1"] = "left"
    S.power("X1", 2, L=G, turn="down")
    S.place_pin("F1", 1, a(30.48, 25.4), rot=90)
    S.link(("X1", 1), ("F1", 1))
    S.label(S.pin("X1", 1), "+24V_IN", R)
    S.place_pin("D1", 2, a(50.8, 25.4), rot=180)
    S.link(("F1", 2), ("D1", 2))
    S.label(S.pin("F1", 2), "+24V_F", R)
    # +24-V-Schiene: Verpolschutz -> Puffer-Elko -> Schaltregler
    S.place_pin("U1", 1, a(91.44, 25.4))
    S.fieldpos["U1"] = "above"
    S.link(("D1", 1), ("U1", 1))
    S.wire(a(63.5, 25.4), a(63.5, 22.86))
    S.power_at(a(63.5, 22.86), "+24V", UP)
    S.place_pin("C1", 1, a(71.12, 30.48))
    S.link(a(71.12, 25.4), ("C1", 1))
    S.power("C1", 2)
    S.wire(a(81.28, 25.4), a(81.28, 22.86))
    S.flag(a(81.28, 22.86), "up")
    S.power("U1", 2)
    # +5-V-Schiene
    u3 = S.pin("U1", 3)
    for ref, dx in (("C2", 7.62), ("C3", 21.59), ("C4", 34.29)):
        S.place_pin(ref, 1, (u3[0] + dx, y + 5.08))
        S.link((u3[0] + dx, y), (ref, 1))
        S.power(ref, 2)
    xp = u3[0] + 40.64
    S.wire((xp, y), (xp, y - G))
    S.power_at((xp, y - G), "+5V", UP)
    # Betriebs-LED: R1 waagrecht, LED senkrecht nach GND
    S.place_pin("R1", 1, (u3[0] + 45.72, y), rot=90)
    S.link(("U1", 3), ("R1", 1))
    xd = S.pin("R1", 2)[0] + 10.16
    S.place_pin("D3", 2, (xd, y), rot=90)
    S.fieldpos["D3"] = "left"
    S.link(("R1", 2), ("D3", 2))
    S.label(S.pin("R1", 2), "LED_PWR", R)
    S.power("D3", 1)
    # Befestigungslöcher + ERC-Markierungen
    for i in range(5):
        S.place("H%d" % (i + 1), ox + 12.7 + i * 12.7, oy + h - 15.24)
    S.text("Befestigungslöcher (H5 nur mit Nylon-Schraube: liegt auf der Messinsel)", ox + 2.54, oy + h - 3.81)
    fx, fy = ox + 120.65, oy + h - 22.86
    S.flag((fx, fy), "up")
    S.wire((fx, fy), (fx, fy + 5.08))
    S.power_at((fx, fy + 5.08), "GND", DN)
    S.power_at((fx + 15.24, fy), "+3V3", UP)
    S.wire((fx + 15.24, fy), (fx + 15.24, fy + 5.08))
    S.flag((fx + 15.24, fy + 5.08), "down")
    S.text("PWR_FLAG: nur für die Regelprüfung (ERC)", fx - 10.16, oy + h - 3.81)


# ---------------------------------------------------------------------------------------------- C Pegelwandler
def pegelwandler(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "Schrittsignale vom Corgi + Pegelwandler")
    r1 = oy + 22.86
    S.place_pin("X2", 1, (ox + 15.24, r1), mirror="y")
    S.fieldpos["X2"] = "above"
    rows = [r1 + i * 15.24 for i in range(4)]
    vx = {2: ox + 25.4, 3: ox + 22.86, 4: ox + 20.32}
    sig = ["ZSTEP", "ZDIR", "XSTEP", "YSTEP"]
    bx = ox + 35.56
    for i in range(4):
        k = i + 1
        rt, rb = "R%d" % (2 + 2 * i), "R%d" % (3 + 2 * i)
        S.place_pin(rt, 1, (ox + 45.72, rows[i]), rot=90)
        S.place_pin(rb, 1, (ox + 58.42, rows[i]))
        pk = S.pin("X2", k)
        if k == 1:
            S.link(("X2", 1), (rt, 1))
        else:
            S.link(("X2", k), (rt, 1), (vx[k], pk[1]), (vx[k], rows[i]))
        if sig[i] == "ZSTEP":       # Abzweig zum Multiplexer (unverändert 5 V)
            S.wire((bx, rows[i]), (bx, rows[i] - 5.08))
            S.glabel_at((bx, rows[i] - 5.08), "ZSTEP_IN", UP)
        elif sig[i] == "ZDIR":
            S.wire((bx, rows[i]), (bx, rows[i] + 2.54))
            S.glabel_at((bx, rows[i] + 2.54), "ZDIR_IN", DN)
        else:
            S.label(S.pin(rt, 1), sig[i] + "_IN", L)
        p2 = S.use(rt, 2)
        S.use(rb, 1)
        e = S.wire(p2, (ox + 71.12, rows[i]))
        S.glabel_at(e, sig[i] + "_3V", R)
        S.power(rb, 2)
    p5, p6 = S.use("X2", 5), S.use("X2", 6)
    S.wire(p5, p6, (p6[0], p6[1] + G))
    S.power_at((p6[0], p6[1] + G), "GND", DN)
    S.text("Spannungsteiler 10k/20k: 5 V × 20/30 = 3,33 V für den ESP32.", ox + 2.54, oy + h - 8.89)
    S.text("ZSTEP_IN/ZDIR_IN gehen unverändert (5 V) zum Multiplexer.", ox + 2.54, oy + h - 3.81)


# ---------------------------------------------------------------------------------------------- B ESP32
def esp32(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "ESP32-DevKit (30-Pin, steckbar)")
    y1 = oy + 20.32
    S.place_pin("J1", 1, (ox + 33.02, y1))
    S.place_pin("J2", 1, (ox + 76.2, y1), mirror="y")
    S.place_pin("J3", 1, (ox + 119.38, y1), mirror="y")
    byref = {p["ref"]: p for p in design.PARTS}
    for ref in ("J1", "J2", "J3"):
        S.fieldpos[ref] = "below"
        for k, net in byref[ref]["pins"].items():
            if net is None:
                continue
            if net in ("GND", "+5V", "+3V3"):
                S.power(ref, k, L=G)
            else:
                S.glabel(ref, k)
        # ESP32-Pinnamen auf der freien Seite der Buchsenleiste
        x0, _, x1, _ = S.bbox(ref)
        names = GPIO_L if ref == "J1" else GPIO_R
        for k, nm in names.items():
            py = S.pin(ref, k)[1] + 0.5
            if ref == "J1":
                S.text(nm, x1 + 1.27, py, size=1.0)
            else:
                S.text(nm, x0 - 1.27 - tw(nm, 1.0), py, size=1.0)
    S.text("Nur J2 ODER J3 bestücken – je nach Reihenabstand des Boards (25,4 / 22,86 mm).", ox + 2.54, oy + h - 3.81)


# ---------------------------------------------------------------------------------------------- D Multiplexer
def multiplexer(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "Weiche: Multiplexer für Z-STEP/DIR")
    X, Y = ox + 50.8, oy + 38.1
    S.place("U2", X, Y)
    for k in (2, 3, 5, 6):
        S.glabel("U2", k)
    S.power("U2", 16)
    S.power("U2", 8)
    # unbenutzte Eingänge 11,10,14,13 -> GND
    ends = [S.stub("U2", k) for k in (11, 10, 14, 13)]
    S.wire(ends[0], ends[-1])
    S.wire(ends[-1], (ends[-1][0] - G, ends[-1][1]))
    S.power_at((ends[-1][0] - G, ends[-1][1]), "GND", L)
    S.power("U2", 15, L=0, turn="down")
    # SELECT-Netz: Pin S -> senkrecht nach unten; R14 (Rücklesen) und R12/R13 (Steuerung/Pulldown)
    ps = S.use("U2", 1)
    S.label(ps, "SEL", L)
    vx = ps[0] - 5.08
    m = (vx, ps[1] + 7.62)
    n = (vx, ps[1] + 17.78)
    S.wire(ps, (vx, ps[1]), m, n)
    S.place_pin("R14", 1, m, rot=270)
    S.use("R14", 1)
    S.glabel("R14", 2)
    S.place_pin("R12", 2, n, rot=90)
    S.use("R12", 2)
    S.glabel("R12", 1)
    S.place_pin("R13", 1, n)
    S.use("R13", 1)
    S.power("R13", 2)
    # Ausgänge -> 33 Ohm -> X4
    p4, p7 = S.pin("U2", 4), S.pin("U2", 7)
    S.place_pin("R10", 1, (p4[0] + 12.7, p4[1]), rot=90)
    S.place_pin("R11", 1, (p7[0] + 12.7, p7[1]), rot=90)
    S.fieldpos["R10"], S.fieldpos["R11"] = "above", "below"
    S.link(("U2", 4), ("R10", 1))
    S.link(("U2", 7), ("R11", 1))
    S.label(p4, "ZSTEP_Y", R)
    S.label(p7, "ZDIR_Y", R)
    r11 = S.pin("R11", 2)
    S.place_pin("X4", 2, (r11[0] + 15.24, r11[1]))
    S.fieldpos["X4"] = "right"
    S.link(("R11", 2), ("X4", 2))
    S.label(S.pin("X4", 2), "ZDIR_OUT", L)
    r10, x1 = S.pin("R10", 2), S.pin("X4", 1)
    jx = r10[0] + 2.54
    S.link(("R10", 2), ("X4", 1), (jx, r10[1]), (jx, x1[1]))
    S.label(x1, "ZSTEP_OUT", L)
    S.power("X4", 3, L=G)
    S.power("X4", 4, L=G)
    # Abblock-C und Pulldowns der ESP32-Ausgänge
    for ref, x in (("C5", X + 27.94), ("R15", X + 40.64), ("R30", X + 53.34)):
        S.place(ref, x, Y + 30.48)
    S.power("C5", 1)
    S.power("C5", 2)
    for ref in ("R15", "R30"):
        S.glabel(ref, 1)
        S.power(ref, 2)
    S.text("R13 hält die Weiche auf FluidNC, solange der ESP32 nicht umschaltet.", ox + 2.54, oy + h - 3.81)


# ---------------------------------------------------------------------------------------------- E Steuersignale
def steuersignale(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "Steuersignale: Freigabe, Brenner-Start, Arc-OK")
    a = lambda x, y: (ox + x, oy + y)  # noqa: E731
    ye, y3 = 25.4, 66.04
    S.place_pin("X3", 1, a(22.86, y3), mirror="y")
    S.fieldpos["X3"] = "above"
    # --- Freigabe (M62/M63) über Optokoppler U4
    S.place_pin("R16", 1, a(48.26, ye), rot=90)
    S.place_pin("U4", 1, a(68.58, ye))
    S.fieldpos["U4"] = "above"
    S.link(("X3", 1), ("R16", 1), a(35.56, y3), a(35.56, ye))
    S.label(S.pin("R16", 1), "EN_P", L)
    S.link(("X3", 2), ("U4", 2), a(38.1, y3 + 2.54), a(38.1, ye + 5.08))
    S.label(S.pin("U4", 2), "EN_N", L)
    S.link(("R16", 2), ("U4", 1))
    S.label(S.pin("R16", 2), "EN_LED", R)
    p4 = S.use("U4", 4)
    S.place_pin("R17", 2, (p4[0] + 10.16, p4[1]))
    S.use("R17", 2)
    e = S.wire(p4, (p4[0] + 17.78, p4[1]))
    S.glabel_at(e, "EN_IN", R)
    S.power("R17", 1)
    S.power("U4", 3, L=G, turn="down")
    # --- Brenner-Start: RC-Glied, LED, PhotoMOS U7
    yt = y3 + 5.08
    S.place_pin("R20", 1, a(48.26, yt), rot=90)
    S.link(("X3", 3), ("R20", 1))
    S.label(S.pin("R20", 1), "TORCH_P", L)
    S.place_pin("C6", 1, a(68.58, yt + 5.08))
    S.fieldpos["C6"] = "left"
    S.place_pin("R21", 1, a(78.74, yt + 5.08))
    S.place_pin("D11", 2, a(88.9, yt), rot=180)
    S.fieldpos["D11"] = "above"
    S.place_pin("U7", 1, a(109.22, yt))
    S.fieldpos["U7"] = "below"
    S.link(("R20", 2), ("D11", 2))
    S.link(a(68.58, yt), ("C6", 1))
    S.link(a(78.74, yt), ("R21", 1))
    S.label(S.pin("R20", 2), "TORCH_RC", R)
    S.link(("D11", 1), ("U7", 1))
    S.label(S.pin("D11", 1), "TORCH_LED", R)
    yn = oy + yt + 17.78
    u72 = S.pin("U7", 2)
    S.link(("X3", 4), ("U7", 2), a(30.48, y3 + 7.62), (ox + 30.48, yn), (u72[0] - 5.08, yn), (u72[0] - 5.08, u72[1]))
    S.label((ox + 30.48, yn), "TORCH_N", R)
    S.link(("C6", 2), (ox + 68.58, yn))
    S.link(("R21", 2), (ox + 78.74, yn))
    # Ausgang PhotoMOS -> X5 (eine Kreuzung ist hier unvermeidbar)
    S.place_pin("X5", 1, a(157.48, 45.72))
    S.fieldpos["X5"] = "above"
    u3, u4 = S.pin("U7", 3), S.pin("U7", 4)
    x51, x52 = S.pin("X5", 1), S.pin("X5", 2)
    S.link(("U7", 3), ("X5", 1), (ox + 134.62, u3[1]), (ox + 134.62, x51[1]))
    S.link(("U7", 4), ("X5", 2), (ox + 132.08, u4[1]), (ox + 132.08, x52[1]))
    S.label(x51, "TORCH_A", L)
    S.label(x52, "TORCH_B", L)
    # --- Arc-OK: Plasma-Kontakt (X5.3/4) -> U5 -> ESP32; U5 -> U6 -> Corgi (X3.5/6)
    x53, x54 = S.pin("X5", 3), S.pin("X5", 4)
    yr = oy + yt + 20.32
    S.place_pin("R18", 2, (ox + 142.24, yr), rot=90)
    S.link(("X5", 3), ("R18", 2), (ox + 142.24, x53[1]))
    S.label(x53, "ARC_A", L)
    S.power("R18", 1, L=G, turn="up")
    yu5 = yr + 12.7
    S.place_pin("U5", 1, (ox + 121.92, yu5), mirror="y")
    S.fieldpos["U5"] = "above"
    S.link(("X5", 4), ("U5", 1), (ox + 144.78, x54[1]), (ox + 144.78, yu5))
    S.label(x54, "ARC_B", L)
    yu6 = yu5 + 17.78
    S.place_pin("U6", 1, (ox + 121.92, yu6), mirror="y")
    S.fieldpos["U6"] = "below"
    u52 = S.pin("U5", 2)
    S.link(("U5", 2), ("U6", 1), (u52[0] + 10.16, u52[1]), (u52[0] + 10.16, yu6))
    S.label(u52, "ARC_MID", R)
    S.power("U6", 2, L=G, turn="down")
    p = S.use("U5", 4)
    S.place_pin("R19", 2, (p[0] - 10.16, p[1]))
    S.use("R19", 2)
    e = S.wire(p, (p[0] - 17.78, p[1]))
    S.glabel_at(e, "ARC_IN", L)
    S.power("R19", 1)
    S.power("U5", 3, L=G, turn="down")
    S.link(("X3", 5), ("U6", 4), a(27.94, y3 + 10.16), (ox + 27.94, yu6))
    S.label(S.pin("U6", 4), "ARCOK_C", L)
    u63 = S.pin("U6", 3)
    S.link(("X3", 6), ("U6", 3), a(25.4, y3 + 12.7), (ox + 25.4, u63[1]))
    S.label(u63, "ARCOK_E", L)
    S.text("Not-Aus: eigener Öffner in der Leitung CPC 3 → X5.1 (extern verdrahtet).", ox + 2.54, oy + h - 3.81)


# ---------------------------------------------------------------------------------------------- F Messseite
def messseite(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "Messseite – galvanisch getrennt (GND_ISO)")
    a = lambda x, y: (ox + x, oy + y)  # noqa: E731
    # Messkette: Bogenspannung (50:1 vom Plasma) -> Teiler 100k/100k -> Filter -> ADS1115 A0
    y = 27.94
    S.place_pin("X7", 1, a(15.24, y), mirror="y")
    S.fieldpos["X7"] = "above"
    S.power("X7", 2, L=G, turn="down")
    S.place_pin("R24", 1, a(30.48, y), rot=90)
    S.link(("X7", 1), ("R24", 1))
    S.label(S.pin("X7", 1), "ARC_P", R)
    S.place_pin("R25", 1, a(48.26, y + 5.08))
    S.place_pin("C9", 1, a(63.5, y + 5.08))
    e = S.wire(S.use("R24", 2), a(48.26, y), a(63.5, y), a(81.28, y))
    S.link(a(48.26, y), ("R25", 1))
    S.link(a(63.5, y), ("C9", 1))
    S.label(e, "ARC_MEAS", L)
    S.power("R25", 2)
    S.power("C9", 2)
    # isolierte Versorgung: TMA0505S (5 V -> 5V_ISO) -> LP2950 (3V3_ISO)
    y2 = 71.12
    S.place_pin("U8", 1, a(25.4, y2))
    S.fieldpos["U8"] = "above"
    S.power("U8", 1, L=G, turn="up")
    S.power("U8", 2, L=G, turn="down")
    S.power("U8", 4, L=G, turn="down")
    u6 = S.pin("U8", 6)
    S.place_pin("U9", 3, (u6[0] + 25.4, u6[1]))
    S.fieldpos["U9"] = "above"
    S.place_pin("C11", 1, (u6[0] + 12.7, u6[1] + 5.08))
    S.link(("U8", 6), ("U9", 3), (u6[0] + 5.08, u6[1]), (u6[0] + 12.7, u6[1]))
    S.link((u6[0] + 12.7, u6[1]), ("C11", 1))
    S.wire((u6[0] + 5.08, u6[1]), (u6[0] + 5.08, u6[1] - G))
    S.power_at((u6[0] + 5.08, u6[1] - G), "5V_ISO", UP)
    S.power("C11", 2)
    S.power("U9", 2)
    u1 = S.pin("U9", 1)
    S.place_pin("C12", 1, (u1[0] + 7.62, u1[1] + 5.08))
    e = S.wire(S.use("U9", 1), (u1[0] + 7.62, u1[1]), (u1[0] + 15.24, u1[1]))
    S.link((u1[0] + 7.62, u1[1]), ("C12", 1))
    S.wire(e, (e[0], e[1] - G))
    S.power_at((e[0], e[1] - G), "3V3_ISO", UP)
    S.power("C12", 2)
    # Isolator ISO1540 + ADS1115-Modul
    X, Y = ox + 147.32, oy + 33.02
    S.place("U10", X, Y, rot=180)
    S.glabel("U10", 6)
    S.glabel("U10", 7)
    for k in (5, 8, 4, 1):
        S.power("U10", k, L=G)
    s3 = S.pin("U10", 3)
    S.place_pin("J4", 3, (s3[0] + 38.1, s3[1]))
    S.fieldpos["J4"] = "right"
    mx = s3[0] + 17.78
    S.link(("U10", 3), ("J4", 3), (mx, s3[1]))
    s2 = S.pin("U10", 2)
    S.link(("U10", 2), ("J4", 4), (mx, s2[1]))
    S.label((mx, s3[1]), "SCL_ISO", R)
    S.label((mx, s2[1]), "SDA_ISO", R)
    for k in (1, 2, 5):
        S.power("J4", k, L=G)
    e = S.stub("J4", 7, L=12.7)
    S.label(e, "ARC_MEAS", R)
    ends = [S.stub("J4", k) for k in (8, 9, 10)]
    S.wire(ends[0], ends[-1], (ends[-1][0], ends[-1][1] + G))
    S.power_at((ends[-1][0], ends[-1][1] + G), "GND_ISO", DN)
    S.text("ADS1115-Modul (16 Bit): A0 misst ARC_MEAS gegen A1 = GND_ISO", X - 20.32, oy + 71.12)
    # Pull-ups und Abblock-Kondensatoren
    yp = oy + 111.76
    S.text("I2C-Pull-ups (Messseite | ESP32-Seite)", ox + 12.7, yp - 12.7)
    for i, ref in enumerate(("R26", "R27", "R28", "R29")):
        S.place(ref, ox + 17.78 + i * 15.24, yp)
        S.power(ref, 1)
        e = S.stub(ref, 2)
        if ref in ("R26", "R27"):
            S.label(e, S.net(ref, 2), R)
        else:
            S.glabel_at(e, S.net(ref, 2), R)
    S.text("Abblock-Kondensatoren (direkt an den IC-Pins)", ox + 91.44, yp - 12.7)
    for i, ref in enumerate(("C13", "C14", "C15", "C10")):
        S.place(ref, ox + 96.52 + i * 12.7, yp)
        S.power(ref, 1)
        S.power(ref, 2)
    S.text("Niemals GND_ISO mit GND verbinden – sonst ist die Trennung zum Plasma aufgehoben.",
           ox + 2.54, oy + h - 3.81)


# ---------------------------------------------------------------------------------------------- G Bedienteil
def bedienteil(S, ox, oy, w, h):
    S.frame(ox, oy, ox + w, oy + h, "Bedienteil (OLED + Drehknopf, per Kabel)")
    X, Y = ox + 60.96, oy + 33.02
    S.place("J5", X, Y)
    S.fieldpos["J5"] = "above"
    for k in (1, 9):
        S.power("J5", k, L=G)
    for k in (3, 5, 7, 4, 6):
        S.glabel("J5", k)
    S.power("J5", 2, L=G)
    ends = [S.stub("J5", k) for k in (8, 10)]
    S.wire(ends[0], ends[1], (ends[1][0], ends[1][1] + G))
    S.power_at((ends[1][0], ends[1][1] + G), "GND", DN)
    # Encoder-Pull-ups an einer gemeinsamen +3V3-Leitung
    bx, y0 = ox + 30.48, oy + 73.66
    S.wire((bx, y0 - 5.08), (bx, y0), (bx, y0 + 10.16), (bx, y0 + 20.32))
    S.power_at((bx, y0 - 5.08), "+3V3", UP)
    for i, ref in enumerate(("R32", "R33", "R34")):
        S.place_pin(ref, 1, (bx, y0 + i * 10.16), rot=90)
        S.use(ref, 1)
        S.glabel(ref, 2)
    S.text("Encoder-Pull-ups 10k; die I2C-Pull-ups sitzen auf dem OLED-Modul.", ox + 2.54, oy + h - 3.81)


def build():
    S = Sheet(design.PARTS)
    r1, h1 = 30.48, 101.6
    r2, h2 = 137.16, 147.32
    versorgung(S, 12.7, r1, 185.42, h1)
    pegelwandler(S, 200.66, r1, 116.84, h1)
    esp32(S, 320.04, r1, 142.24, h1)
    multiplexer(S, 464.82, r1, 116.84, h1)
    steuersignale(S, 12.7, r2, 175.26, h2)
    messseite(S, 190.5, r2, 236.22, h2)
    bedienteil(S, 429.26, r2, 152.4, h2)

    S.frame(12.7, 289.56, 426.72, 327.66, "Hinweise")
    notes = [
        "Erzeugt aus pcb/gen/design.py (Bauteile + Netze) und pcb/gen/layout_sch.py (Zeichnung) – nicht von Hand ändern, sondern dort anpassen und neu erzeugen.",
        "Labels mit Pfeilrahmen (globale Labels) verbinden die Blöcke untereinander: gleichnamige Labels sind dieselbe Leitung.",
        "Isolierte Messseite: ARC_P, ARC_MEAS, GND_ISO, 5V_ISO, 3V3_ISO, SDA_ISO, SCL_ISO haben keine Verbindung zu GND (Trennung über U8 und U10).",
        "Fail-Safe: R13 zieht SELECT auf LOW (FluidNC fährt Z), solange der ESP32 nicht aktiv umschaltet; der Task-Watchdog startet ihn bei Hängern neu.",
    ]
    for i, n in enumerate(notes):
        S.text(n, 15.24, 302.26 + i * 6.35, size=1.5)

    missing, unnamed = S.check()
    if missing or unnamed:
        raise SystemExit("Unvollständig verdrahtet: %s / ohne Netznamen: %s" % (missing, unnamed))

    # Netznamen für die Platine (gen_pcb.py), damit Schaltplan und Layout exakt gleich heißen
    with open(os.path.join(os.path.dirname(__file__), "netnames.json"), "w", encoding="utf-8") as f:
        json.dump(S.netnames(), f, indent=1, sort_keys=True)

    body = S.emit_symbols(ROOT_UUID, PROJECT)
    libsyms = [Sym("lib_symbols")] + list(S.libsyms.values())
    doc = [Sym("kicad_sch"), [Sym("version"), 20250114], [Sym("generator"), "eeschema"],
           [Sym("generator_version"), "9.0"], [Sym("uuid"), ROOT_UUID], [Sym("paper"), "A2"],
           [Sym("title_block"), [Sym("title"), "ESP32 Torch Height Controller"], [Sym("date"), "2026-11-12"],
            [Sym("rev"), "A"], [Sym("comment"), 1, "Hypertherm Powermax 45 SYNC + FluidNC (Corgi)"]],
           libsyms] + body + [[Sym("sheet_instances"), [Sym("path"), "/", [Sym("page"), "1"]]],
                              [Sym("embedded_fonts"), Sym("no")]]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(dump(doc) + "\n")
    print("Schaltplan geschrieben:", os.path.abspath(OUT), "Bauteile:", len(S.inst), "Leitungen:", len(S.wires))
