"""
Generates assembly.html — interactive assembly guide (board view, polarity, colour bands, order).
All positions, pads and nets come straight from THC.kicad_pcb.
Usage (from pcb/):  "<KiCad>/bin/python.exe" gen/gen_assembly.py THC.kicad_pcb ../assembly.html
"""
import json
import math
import os
import re
import sys

import pcbnew

BOARD, OUT = sys.argv[1], sys.argv[2]
TEMPLATE = os.path.join(os.path.dirname(__file__), "assembly_template.html.in")
OX, OY = 20.0, 20.0          # board origin (Edge.Cuts corner, top left)
W, H = 150.0, 100.0


def mm(v):
    return round(pcbnew.ToMM(v), 3)


b = pcbnew.LoadBoard(BOARD)

# ------------------------------------------------------------------ read the parts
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


# ------------------------------------------------------------------ helpers for direction words
def dirword(dx, dy):
    if abs(dx) >= abs(dy):
        return "to the right" if dx > 0 else "to the left"
    return "towards the bottom" if dy > 0 else "towards the top"


def corner(px, py, cx, cy):
    v = "top" if py < cy else "bottom"
    h = "left" if px < cx else "right"
    return f"{v} {h}"


def pad(p, n):
    return next(q for q in p["pads"] if q["n"] == str(n))


def nearest_edge(cx, cy):
    d = {"left": cx, "right": W - cx, "top": cy, "bottom": H - cy}
    return min(d, key=d.get)


def rvalue(s):
    s = s.split()[0]
    m = re.fullmatch(r"(\d+)([kKmM]?)(\d*)", s)
    num, unit, frac = m.groups()
    mult = {"": 1, "k": 1e3, "K": 1e3, "m": 1e6, "M": 1e6}[unit]
    return float(num + ("." + frac if frac else "")) * mult


COLORS = ["black", "brown", "red", "orange", "yellow", "green", "blue", "violet", "grey", "white"]


def bands(v, n_sig):
    e = 0
    while round(v / 10 ** e) >= 10 ** n_sig:
        e += 1
    while round(v / 10 ** e) < 10 ** (n_sig - 1):
        e -= 1
    digits = str(int(round(v / 10 ** e))).zfill(n_sig)
    out = [COLORS[int(c)] for c in digits]
    out.append({-2: "silver", -1: "gold"}.get(e, COLORS[e] if e >= 0 else "?"))
    return out


def ohm_text(v):
    if v >= 1000:
        s = f"{v / 1000:g}"
        return s + " kΩ"
    return f"{v:g} Ω"


# ------------------------------------------------------------------ type + orientation text per part
info = {}
for ref, p in parts.items():
    f = p["fp"]
    cx = p["bx"] + p["bw"] / 2
    cy = p["by"] + p["bh"] / 2
    t, hint, extra = "", "", {}
    if f.startswith("R_Axial"):
        t = "res"
        v = rvalue(p["val"])
        extra = dict(ohm=ohm_text(v), b5=bands(v, 3) + ["brown"], b4=bands(v, 2) + ["gold"])
        hint = "No polarity. For tidiness, fit all of them so the bands read from the left or from the top."
    elif f.startswith("C_Disc"):
        t = "cer"
        code = {"100n": "104", "10n C0G": "103"}.get(p["val"], "")
        hint = f"No polarity. Marking on the capacitor: “{code}”." if code else "No polarity."
    elif f.startswith("CP_Radial"):
        t = "elko"
        p1, p2 = pad(p, 1), pad(p, 2)
        extra = dict(d=float(re.search(r"D([\d.]+)mm", f).group(1)))
        hint = (f"Polarised! Long leg (+) into the square pad, i.e. {dirword(p1['x'] - p2['x'], p1['y'] - p2['y'])}. "
                f"The light stripe with “−” on the can points {dirword(p2['x'] - p1['x'], p2['y'] - p1['y'])}.")
    elif f.startswith("D_DO-41"):
        t = "diode"
        p1, p2 = pad(p, 1), pad(p, 2)
        hint = f"Polarised! The silver ring (cathode) points {dirword(p1['x'] - p2['x'], p1['y'] - p2['y'])}, towards the square pad."
    elif f.startswith("LED"):
        t = "led"
        p1, p2 = pad(p, 1), pad(p, 2)
        extra = dict(col="#e5484d" if "rot" in p["val"] else "#3dbb6b")
        hint = (f"Polarised! Short leg and flat side of the body (cathode) into the square pad, i.e. "
                f"{dirword(p1['x'] - p2['x'], p1['y'] - p2['y'])}. The long leg (anode) goes into the round pad.")
    elif f.startswith("DIP"):
        t = "dip"
        p1 = pad(p, 1)
        extra = dict(n=len(p["pads"]))
        where = corner(p1["x"], p1["y"], cx, cy)
        if ref == "U2":
            hint = (f"Solder in only the socket for now: notch of the socket towards the pin 1 side ({where}). "
                    "The chip goes in at the very end, notch in the same direction.")
        else:
            hint = f"Solder in directly (no socket). Dot or notch = pin 1, goes into the square pad at the {where}."
    elif f.startswith("TO-92"):
        t = "to92"
        hint = ("The flat side with the marking faces down (towards J4), the round side faces up. "
                "Pin 1 (OUT) then sits on the left in the square pad, pin 3 (IN) on the right.")
    elif "TSR-1" in f:
        t = "dcdc"
        hint = ("Pin 1 (Vin, marked on the case) into the square pad on the right. The case then stands over the outline "
                "in the silkscreen and sticks out downwards past the pins.")
    elif "TMA" in f:
        t = "dcdc"
        hint = ("Pin 1 (+Vin, dot on the case) into the square pad on the left. The case stands over the outline and sticks out "
                "downwards. The TMA has no pin 5, the gap is normal.")
    elif f.startswith("SOIC"):
        t = "soic"
        p1 = pad(p, 1)
        hint = (f"SMD on the top side, solder it first. Dot or bevelled edge (pin 1) towards the "
                f"{corner(p1['x'], p1['y'], p['x'], p['y'])}. The chip sits over the milled slot, that is intended.")
    elif f.startswith("PinSocket"):
        t = "sock"
        if ref == "J4":
            hint = ("Socket strip 1×10. Plug it onto the pins of the ADS1115 module to align it, then solder. "
                    "The strip has no polarity.")
        elif ref == "J3":
            hint = ("ONLY if your ESP32 board has 22.86 mm row spacing. Otherwise J3 stays empty and J2 is fitted. "
                    "Never both!")
        elif ref == "J2":
            hint = ("ONLY if your ESP32 board has 25.4 mm row spacing (the usual case with the DOIT board). Otherwise J3. "
                    "Never both!")
        else:
            hint = "Socket strip 1×15. Tip: plug both strips onto the ESP32 board and solder them in together, then they sit parallel."
    elif f.startswith("IDC"):
        t = "idc"
        hint = "Boxed header 2×5: the cut-out in the shroud (key slot) faces left. Pin 1 is top left (triangle in the silkscreen)."
    elif f.startswith("TerminalBlock"):
        t = "term"
        side = nearest_edge(cx, cy)
        extra = dict(side=side)
        hint = (f"Wire openings face the {side} board edge, screws up. "
                + ("Slide it together from 2-pole blocks (dovetail), then solder it in as one block." if len(p["pads"]) > 2 else ""))
    elif f.startswith("Fuse"):
        t = "ptc"
        hint = "No polarity. Yellow disc, do not push the kinked legs all the way through."
    elif f.startswith("MountingHole"):
        t = "hole"
        hint = ("NYLON standoff with a nylon screw! This hole is on the isolated measurement side."
                if ref == "H5" else "M3 standoff, metal or nylon.")
    info[ref] = dict(type=t, hint=hint, **extra)

# ------------------------------------------------------------------ assembly steps (low → tall)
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
         tips=["First, while the board still lies flat.",
               "Tin one corner pad, place the chip with tweezers, align it and tack this one leg.",
               "Check the position (all 8 legs centred on the pads), only then solder the other legs.",
               "Remove bridges with flux and desoldering braid. Finally inspect with a magnifier."]),
    dict(id="res", title="Resistors", refs=refs(["R*"]),
         tips=["Bend the legs to 10.16 mm pitch, press the resistor flat onto the board.",
               "Check every value with the multimeter before fitting. On blue metal film resistors red, orange and brown are hard to tell apart.",
               "Best go value by value (table below), then nothing gets mixed up.",
               "In the board view the labels cover the bands: switch off “Labels” below the picture.",
               "Splay the legs slightly on the bottom side, solder, trim with side cutters."]),
    dict(id="diode", title="Diode", refs=["D1"],
         tips=["Reverse polarity protection diode 1N5819. The direction of the silver ring is what matters."]),
    dict(id="cer", title="Ceramic capacitors", refs=["C3", "C5", "C9", "C10", "C13", "C14", "C15"],
         tips=["“104” = 100 nF, “103” = 10 nF (C9 only).", "No polarity, flat or close to the board."]),
    dict(id="ic", title="IC socket, optocouplers, PhotoMOS", refs=["U2", "U4", "U5", "U6", "U7"],
         tips=["U2: only the DIP-16 socket. The 74ACT157 is plugged in after the voltage test.",
               "Solder U4–U6 (PC817) and U7 (AQY212EH) in directly. To hold them in place, solder two diagonal legs first.",
               "Pin 1 is marked on the part with a dot or a notch, on the board with the square pad."]),
    dict(id="led", title="LEDs", refs=["D3", "D11"],
         tips=["D3 green (power), D11 red (torch start).",
               "Short leg = cathode = square pad. The LED can sit directly on the board or a bit higher, depending on whether it should be visible through the enclosure."]),
    dict(id="small", title="Voltage regulator and fuse", refs=["U9", "F1"],
         tips=["U9 (LP2950) sits on the isolated measurement side.", "F1 is a resettable fuse with no polarity."]),
    dict(id="hdr", title="Socket strips and boxed header", refs=["J1", "J2", "J3", "J4", "J5"],
         tips=["First measure the distance between the two pin rows on the ESP32 board: 25.4 mm → fit J2, 22.86 mm → J3. Never both.",
               "Plug the strips onto the module and solder them in together, then they fit later without strain.",
               "J5: key slot to the left."]),
    dict(id="elko", title="Electrolytic capacitors", refs=["C1", "C2", "C4", "C6", "C11", "C12"],
         tips=["All polarised: + into the square pad, the minus stripe on the can to the other side.",
               "C1 sees 24 V: only the 50 V type (47 µF / 50 V).",
               "C6 (100 µF): the board says 10 V, the 16 V type from the kit is just as correct.",
               "C11, C12 (10 µF): the 50 V type from the kit fits too, as long as it matches the hole spacing."]),
    dict(id="dcdc", title="DC/DC converters", refs=["U1", "U8"],
         tips=["U1 (TSR 1-2450): 24 V → 5 V. U8 (TMA 0505S): isolated 5 V for the measurement side.",
               "Pin 1 into the square pad in each case. Align vertically, solder one leg first, check the fit, then the others."]),
    dict(id="term", title="Screw terminals", refs=["X1", "X2", "X3", "X4", "X5", "X7"],
         tips=["Slide the 4- and 6-pole terminals together from 2-pole ones before fitting them.",
               "Wire openings always towards the board edge.",
               "Some pads connect to large copper areas: solder a little longer and hotter until the solder flows cleanly into the hole."]),
    dict(id="final", title="Testing, modules, mounting", refs=["H1", "H2", "H3", "H4", "H5", "ESP", "ADS"],
         tips=["First without ESP32, ADS1115 and 74ACT157: check for shorts with the multimeter (24 V–GND, 5 V–GND).",
               "Apply 24 V: green LED D3 lights up, X4 pin 4 to pin 3 reads ≈ 5 V. Switch the power off again.",
               "Then plug in: 74ACT157 into the socket (notch up), ESP32 (USB socket towards the top edge, metal shield up), ADS1115 module (components up).",
               "Standoffs: H1–H4 any material, H5 on the measurement side must be nylon."]),
    dict(id="ui", title="Wiring the control panel (display + rotary knob)", refs=["KAB", "OLED", "ENC"], focus=["J5"],
         tips=["Crimp an IDC socket only on the THC end. At the control panel the cable is split and soldered directly to the modules, no adapter needed.",
               "At the control panel end, split the cable into two strands for about 10 cm: put a utility knife into the groove between wire 4 (yellow) and wire 5 (green).",
               "Strip the wires 3 mm, tin them and solder them to the pin headers of the modules, heat shrink on every joint.",
               "Strain relief with a cable tie or a printed clamp right in front of the modules. Otherwise the thin strands break at the solder joint.",
               "Careful, the wire colours say nothing about plus and minus: red (wire 2) is GND, plus is brown (wire 1) and white (wire 9).",
               "Before plugging it in for the first time, measure with the ESP32 fitted: J5 pin 1 to pin 2 = 3.3 V.",
               "Test: the OLED briefly shows the start screen (“THC”, “Plasma height control”), then the main screen. Every detent of the knob changes the target voltage by 0.5 V. A short press opens the menu (only while the THC is off).",
               "If the display stays dark: SDA and SCL swapped? Otherwise add 2× 4.7 kΩ directly at the OLED, from VDD to SCL and from VDD to SDA.",
               "If the picture is shifted or garbled, the SSD1309 does not get along with the SSD1306 library. Then the firmware is switched to U8g2."]),
]

# Pseudo positions for wiring the control panel (not drawn on the board)
EXTRA = {
    "KAB": dict(ref="KAB", type="extra", val="10-wire ribbon cable + IDC socket",
                hint="Rainbow cable: brown wire (wire 1) on pin 1 of the IDC socket (triangle), press it evenly in the vice. "
                     "The key of the socket only fits one way into the slot of J5 (left). Keep the length to 1 m at most if you can."),
    "OLED": dict(ref="OLED", type="extra", val="OLED 2.42″ SSD1309, I2C",
                 hint="Solder by name, not 1:1: red (wire 2) → GND, brown (wire 1) → VDD, yellow (wire 4) → SCL, orange (wire 3) → SDA. "
                      "On the module the pins are in the order GND, VDD, SCL, SDA."),
    "ENC": dict(ref="ENC", type="extra", val="Rotary encoder KY-040",
                hint="Green (wire 5) → CLK, blue (wire 6) → DT, violet (wire 7) → SW, grey (wire 8) → GND, white (wire 9) → + (3.3 V, not 5 V). "
                     "Cut off black (wire 10). If the target value changes the wrong way when turning: swap CLK and DT."),
}

# Pseudo parts for the plug-in modules
MODULES = {
    "ESP": dict(ref="ESP", val="ESP32 DevKit (30 pins)", x0=59.8, y0=1.0, x1=88.6, y1=53.0,
                hint="Metal shield up, USB socket towards the top board edge (towards the 24 V terminal X1). "
                     "The pin row EN … VIN then plugs into J1 on the right."),
    "ADS": dict(ref="ADS", val="ADS1115 module (Adafruit 1085)", x0=111.0, y0=80.0, x1=138.9, y1=98.6,
                hint="Components up, the module lies over the outline on the measurement side. VDD is on the left, A3 on the right."),
}

# Value groups for the resistor table
rgroups = {}
for r in STEPS[1]["refs"]:
    v = rvalue(parts[r]["val"])
    rgroups.setdefault(v, []).append(r)
rtable = [dict(ohm=ohm_text(v), refs=rs, b5=info[rs[0]]["b5"], b4=info[rs[0]]["b4"]) for v, rs in sorted(rgroups.items())]

placed = {r for s in STEPS for r in s["refs"]}
missing = [r for r in parts if r not in placed]
if missing:
    sys.exit("Not in any step: " + ", ".join(missing))

data = dict(
    board=dict(w=W, h=H, slots=slots, iso=[[96.8, 99.5], [96.8, 62.0], [149.5, 62.0]]),
    parts={r: dict(parts[r], **info[r]) for r in parts},
    modules=MODULES, extra=EXTRA, steps=STEPS, rtable=rtable,
)
html = open(TEMPLATE, encoding="utf-8").read().replace("/*__DATA__*/null", json.dumps(data, ensure_ascii=False))
open(OUT, "w", encoding="utf-8").write(html)
print("written:", OUT, len(html), "bytes,", len(parts), "parts")
