"""
Erzeugt pcb/THC.kicad_pcb (ohne Leiterbahnen) + Projekt-/Regeldateien aus design.py.
Ausführen mit KiCads Python:  "<KiCad>/bin/python.exe" gen/gen_pcb.py
Danach: route.py (Freerouting) und finish_pcb.py (Kupferflächen, DRC, Fertigungsdaten).
"""
import json
import os
import sys
import uuid

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import design  # noqa: E402

PCB_DIR = os.path.dirname(HERE)
PCB = os.path.join(PCB_DIR, "THC.kicad_pcb")
PRO = os.path.join(PCB_DIR, "THC.kicad_pro")
DRU = os.path.join(PCB_DIR, "THC.kicad_dru")
KICAD = os.environ.get("KICAD_DIR") or next(
    (d for d in (os.path.expandvars("%LOCALAPPDATA%/Programs/KiCad/10.0"), "C:/Program Files/KiCad/10.0")
     if os.path.isdir(d)), "C:/Program Files/KiCad/10.0")  # KiCad-10-Installation; sonst KICAD_DIR setzen
FPDIR = KICAD + "/share/kicad/footprints/"
NS = uuid.UUID("6f1c1b8e-3c55-4a43-9b52-7f3f0b7a7a10")
OX, OY = 20.0, 20.0          # Platinenursprung im KiCad-Blatt


def U(*k):
    return str(uuid.uuid5(NS, "/".join(map(str, k))))


def V(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(OX + x), pcbnew.FromMM(OY + y))


def netclass_of(net):
    if net in design.ISO_NETS:
        return "ISO"
    if net in design.POWER_NETS:
        return "Power"
    if net in design.PLASMA_NETS:
        return "Plasma"
    return None


def write_project():
    pro = {
        "board": {
            "design_settings": {
                "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.2, "copper_text_size_h": 1.5,
                             "copper_text_size_v": 1.5, "copper_text_thickness": 0.3, "silk_line_width": 0.15,
                             "silk_text_size_h": 1.0, "silk_text_size_v": 1.0, "silk_text_thickness": 0.15},
                "rules": {"min_clearance": 0.2, "min_track_width": 0.2, "min_resolved_spokes": 1, "min_via_diameter": 0.8,
                          "min_through_hole_diameter": 0.3, "min_copper_edge_clearance": 0.5,
                          "min_hole_to_hole": 0.25, "min_hole_clearance": 0.25, "min_via_annular_width": 0.15,
                          "min_silk_clearance": 0.0, "min_text_height": 0.8, "min_text_thickness": 0.12,
                          "allow_blind_buried_vias": False, "allow_microvias": False},
                "rule_severities": {"silk_overlap": "ignore", "silk_over_copper": "ignore",
                                    "silk_edge_clearance": "ignore", "text_height": "warning",
                                    "lib_footprint_issues": "ignore", "lib_footprint_mismatch": "ignore"},
                "track_widths": [0.0, 0.4, 0.6, 0.8, 1.2],
                "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 1.0, "drill": 0.5}],
                "meta": {"version": 2},
            },
        },
        "net_settings": {
            "classes": [
                {"name": "Default", "clearance": 0.3, "track_width": 0.4, "via_diameter": 1.0, "via_drill": 0.5,
                 "priority": 2147483647, "bus_width": 12, "wire_width": 6, "line_style": 0,
                 "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                 "microvia_diameter": 0.3, "microvia_drill": 0.1,
                 "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)"},
                {"name": "Power", "clearance": 0.3, "track_width": 0.8, "via_diameter": 1.2, "via_drill": 0.6,
                 "priority": 1, "bus_width": 12, "wire_width": 6, "line_style": 0,
                 "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                 "microvia_diameter": 0.3, "microvia_drill": 0.1,
                 "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)"},
                {"name": "Plasma", "clearance": 1.5, "track_width": 0.5, "via_diameter": 1.0, "via_drill": 0.5,
                 "priority": 2, "bus_width": 12, "wire_width": 6, "line_style": 0,
                 "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                 "microvia_diameter": 0.3, "microvia_drill": 0.1,
                 "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)"},
                {"name": "ISO", "clearance": 0.4, "track_width": 0.5, "via_diameter": 1.0, "via_drill": 0.5,
                 "priority": 0, "bus_width": 12, "wire_width": 6, "line_style": 0,
                 "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                 "microvia_diameter": 0.3, "microvia_drill": 0.1,
                 "pcb_color": "rgba(0, 0, 0, 0.000)", "schematic_color": "rgba(0, 0, 0, 0.000)"},
            ],
            "meta": {"version": 4},
            "net_colors": None,
            "netclass_assignments": None,
            "netclass_patterns": [{"netclass": "ISO", "pattern": design.sch_net(n)} for n in sorted(design.ISO_NETS)] +
                                 [{"netclass": "Power", "pattern": design.sch_net(n)} for n in sorted(design.POWER_NETS)] +
                                 [{"netclass": "Plasma", "pattern": design.sch_net(n)} for n in sorted(design.PLASMA_NETS)],
        },
        "meta": {"filename": "THC.kicad_pro", "version": 3},
        "sheets": [[str(uuid.uuid5(NS, "root-sheet")), "Root"]],
    }
    with open(PRO, "w", encoding="utf-8") as f:
        json.dump(pro, f, indent=2)

    with open(DRU, "w", encoding="utf-8") as f:
        f.write('(version 1)\n\n'
                '# Galvanische Trennung: Messseite (Netzklasse ISO) zu allem anderen\n'
                '(rule "Isolation ISO-Insel"\n'
                '\t(constraint clearance (min 2.5mm))\n'
                '\t(condition "A.NetClass == \'ISO\' && B.NetClass != \'ISO\' && B.Type != \'Hole\' '
                '&& !A.memberOfFootprint(\'U10\') '
                '&& !B.memberOfFootprint(\'U10\') '
                '&& !B.memberOfFootprint(\'J4\')"))\n\n'
                '# Start-Stromkreis CPC 3/4: 1,5 mm zu allem anderen (Netzklasse "Plasma"),\n'
                '# untereinander normaler Abstand (beide Adern desselben Kontakts, Pinraster 2,54 mm)\n'
                '(rule "Plasma intern"\n'
                '\t(constraint clearance (min 0.3mm))\n'
                '\t(condition "A.NetClass == \'Plasma\' && B.NetClass == \'Plasma\'"))\n')


def add_shape(board, layer, shape, pts=None, start=None, end=None, width=0.1):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(shape)
    s.SetLayer(layer)
    s.SetWidth(pcbnew.FromMM(width))
    if start is not None:
        s.SetStart(V(*start))
        s.SetEnd(V(*end))
    board.Add(s)
    return s


def add_text(board, txt, x, y, size=1.0, layer=pcbnew.F_SilkS, angle=0, bold=False, justify=None):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(txt)
    t.SetPosition(V(x, y))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(size), pcbnew.FromMM(size)))
    t.SetTextThickness(pcbnew.FromMM(max(0.15, size * 0.15)))
    t.SetBold(bold)
    if angle:
        t.SetTextAngleDegrees(angle)
    if justify == "left":
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    elif justify == "right":
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    board.Add(t)
    return t


def add_keepout(board, x1, y1, x2, y2, name):
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    z.SetLayerSet(pcbnew.LSET.AllCuMask())
    z.SetZoneName(name)
    o = z.Outline()
    o.NewOutline()
    for (x, y) in [(x1, y1), (x2, y1), (x2, y2), (x1, y2)]:
        p = V(x, y)
        o.Append(p.x, p.y)
    board.Add(z)


def add_rule_area(board, x1, y1, x2, y2, name):
    """Benannter Regelbereich ohne Sperren (wird nur von der DRC-Regel abgefragt)."""
    z = pcbnew.ZONE(board)
    z.SetIsRuleArea(True)
    z.SetDoNotAllowTracks(False)
    z.SetDoNotAllowVias(False)
    z.SetDoNotAllowZoneFills(False)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    z.SetLayerSet(pcbnew.LSET.AllCuMask())
    z.SetZoneName(name)
    o = z.Outline()
    o.NewOutline()
    for (x, y) in [(x1, y1), (x2, y1), (x2, y2), (x1, y2)]:
        p = V(x, y)
        o.Append(p.x, p.y)
    board.Add(z)


# Lage der Referenz im Bestückungsdruck, wo die Automatik nicht passt
REF_POS = {"R16": "below", "C11": "right", "C12": "right", "U10": (94.0, 76.6), "U8": (100.0, 97.3)}
HIDE_REF = {"X2", "X3", "X4", "X5", "X7"}      # stehen in der Klemmen-Überschrift


def place_ref(fp, ref):
    """Referenz waagrecht und gut lesbar neben das Bauteil setzen (nicht unter Nachbarteile)."""
    t = fp.Reference()
    if ref.startswith("H") or ref in HIDE_REF:
        t.SetVisible(False)
        return
    t.SetTextAngleDegrees(0)
    pads = [(pcbnew.ToMM(pd.GetPosition().x) - OX, pcbnew.ToMM(pd.GetPosition().y) - OY)
            for pd in fp.Pads() if pd.GetNumber()]
    want = REF_POS.get(ref)
    if isinstance(want, tuple):
        t.SetPosition(V(*want))
        return
    name = fp.GetFPID().GetLibItemName().wx_str()
    two_pad = len(pads) == 2 and name.startswith(("R_Axial", "C_Disc", "D_DO", "CP_Radial"))
    if not two_pad:
        return
    (x1, y1), (x2, y2) = pads
    if name.startswith("CP_Radial"):
        if want == "right":
            t.SetPosition(V(min(x1, x2) + 5.0, y1))
        return
    if abs(y1 - y2) < 0.01:                     # waagrecht: über (bzw. unter) die Bauteilmitte
        dy = 2.3 if want == "below" else -2.3
        t.SetPosition(V((x1 + x2) / 2, y1 + dy))
    else:                                       # senkrecht: über den oberen Anschluss
        t.SetPosition(V(x1, min(y1, y2) - 2.1))


_SYMINFO = {}


def symbol_info(sym):
    """Pinnamen {nummer: name} und Datenblatt-Link aus der Symbolbibliothek (wie im Schaltplan)."""
    if sym not in _SYMINFO:
        import gen_sch
        from sexpr import find
        libname, name = sym.split(":")
        flat = gen_sch.flatten(libname, name)
        pins = {}
        for _u, (pl, _pts) in gen_sch.sym_units(flat).items():
            for pn in pl:
                pins[pn[0]] = pn[1]
        ds = [q[2] for q in find(flat, "property") if q[1] == "Datasheet"]
        _SYMINFO[sym] = (pins, ds[0] if ds and ds[0] != "~" else "")
    return _SYMINFO[sym]


SHORT = {"+24V_IN": "+24V", "ZSTEP_IN": "Z-STEP", "ZDIR_IN": "Z-DIR", "XSTEP_IN": "X-STEP", "YSTEP_IN": "Y-STEP",
         "ZSTEP_OUT": "PUL", "ZDIR_OUT": "DIR", "EN_P": "EN+", "EN_N": "EN-", "TORCH_P": "TRCH+",
         "TORCH_N": "TRCH-", "ARCOK_C": "AOK-C", "ARCOK_E": "AOK-E", "TORCH_A": "CPC3", "TORCH_B": "CPC4",
         "ARC_A": "CPC12", "ARC_B": "CPC14", "ARC_P": "CPC6+", "GND_ISO": "CPC5-"}


def main():
    write_project()
    board = pcbnew.BOARD()
    ds = board.GetDesignSettings()
    ds.SetCopperLayerCount(2)

    nets = {}
    for n in design.all_nets():
        ni = pcbnew.NETINFO_ITEM(board, design.sch_net(n))
        board.Add(ni)
        nets[n] = ni

    # --- Umriss + Trennschlitz unter U10
    W, H = design.BOARD_W, design.BOARD_H
    add_shape(board, pcbnew.Edge_Cuts, pcbnew.SHAPE_T_RECT, start=(0, 0), end=(W, H), width=0.1)
    ux, uy = design.PLACE["U10"][0], design.PLACE["U10"][1]
    add_shape(board, pcbnew.Edge_Cuts, pcbnew.SHAPE_T_RECT, start=(ux - 0.6, uy - 3.2), end=(ux + 0.6, uy + 3.2))  # 1,2 mm: über JLCPCB-Minimum 1,0 mm

    # --- Bauteile
    for p in design.PARTS:
        lib, name = p["fp"].split(":")
        fp = pcbnew.FootprintLoad(FPDIR + lib + ".pretty", name)
        if fp is None:
            raise SystemExit("Footprint fehlt: " + p["fp"])
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        fp.SetReference(p["ref"])
        fp.SetValue(p["val"])
        x, y, rot = p["pos"]
        fp.SetPosition(V(x, y))
        fp.SetOrientationDegrees(rot)
        fp.SetPath(pcbnew.KIID_PATH("/" + U("sym", p["ref"], 1)))
        fp.SetSheetname("/")
        fp.SetSheetfile("THC.kicad_sch")
        sym_pins, datasheet = symbol_info(p["sym"])
        for pad in fp.Pads():
            num = pad.GetNumber()
            if not num:
                continue
            net = p["pins"].get(int(num)) if num.isdigit() else p["pins"].get(num)
            if net:
                pad.SetNet(nets[net])
            elif p["pins"]:
                # wie KiCad: unbeschaltete Pins bekommen ein eigenes "unconnected-(...)"-Netz
                pn = sym_pins.get(num, "")
                uname = "unconnected-(%s-%sPad%s)" % (p["ref"], (pn + "-") if pn and pn != "~" else "", num)
                if uname not in nets:
                    ni = pcbnew.NETINFO_ITEM(board, uname)
                    board.Add(ni)
                    nets[uname] = ni
                pad.SetNet(nets[uname])
        if datasheet:
            fp.SetField("Datasheet", datasheet)
        # Referenz klein und lesbar
        fp.Reference().SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.0), pcbnew.FromMM(1.0)))
        fp.Reference().SetTextThickness(pcbnew.FromMM(0.15))
        fp.Value().SetVisible(False)
        place_ref(fp, p["ref"])
        if p.get("note"):
            fp.SetField("Hinweis", p["note"])
            fp.GetField("Hinweis").SetVisible(False)
        if p["ref"] == "J3":
            # Alternativreihe: Bestückungsdruck/Courtyard entfernen (überlappt J2 absichtlich)
            for item in list(fp.GraphicalItems()):
                if item.GetLayer() in (pcbnew.F_CrtYd, pcbnew.B_CrtYd, pcbnew.F_SilkS):
                    fp.Remove(item)
            fp.SetAllowMissingCourtyard(True)
            fp.SetExcludedFromBOM(True)
        board.Add(fp)

        # Klemmenbeschriftung je Pin
        if p["ref"].startswith("X"):
            for pad in fp.Pads():
                n = p["pins"].get(int(pad.GetNumber()))
                if not n:
                    continue
                pos = pad.GetPosition()
                px, py = pcbnew.ToMM(pos.x) - OX, pcbnew.ToMM(pos.y) - OY
                lab = SHORT.get(n, n.lstrip("+") if n not in ("+5V", "+24V") else n)
                if rot == 270:      # links, Pads senkrecht
                    add_text(board, lab, px + 6.8, py, size=0.9, justify="left")
                elif rot == 90:     # rechts
                    add_text(board, lab, px - 6.8, py, size=0.9, justify="right")
                elif rot == 0:      # unten
                    add_text(board, lab, px, py - 6.4, size=0.8)
                else:               # oben: Text neben die Klemme (darunter sitzt U1)
                    cx = x - 2.54 * (len(fp.Pads()) - 1)          # Mitte der Klemme (Pads laufen nach links)
                    if px > cx:
                        add_text(board, lab, px + 3.8, py, size=0.9, justify="left")
                    else:
                        add_text(board, lab, px - 3.8, py, size=0.9, justify="right")

    # --- Graben (Keepout für Leiterbahnen) um die isolierte Insel
    ix, iy = design.ISO_X, design.ISO_Y
    mx1, mx2 = design.MOAT_X
    my1, my2 = design.MOAT_Y
    wy1, wy2 = design.MOAT_U8_WINDOW
    vy1, vy2 = design.MOAT_U10_WINDOW
    add_keepout(board, mx1, my1, mx2, vy1, "Trenngraben senkrecht 1")
    add_keepout(board, ix - 0.5, vy1, ix + 0.1, vy2, "Trenngraben U10 (schmal)")
    add_keepout(board, mx1, vy2, mx2, wy1, "Trenngraben senkrecht 2")
    # links bis 95,6 mm: hält Leiterbahnen > 2,5 mm vom GND_ISO-Pin 4 fern, Pin 2 (GND, Rand 95,2 mm) bleibt erreichbar
    add_keepout(board, 95.6, wy1, ix + 0.1, wy2, "Trenngraben U8 (schmal)")
    add_keepout(board, mx1, wy2, mx2, H, "Trenngraben senkrecht 3")
    add_keepout(board, mx1, my1, W, my2, "Trenngraben waagrecht")
    # Rand: 1 mm frei von Leiterbahnen (Fertigungstoleranz beim Fräsen)
    for (a, b, c, d, n) in [(0, 0, W, 1.0, "oben"), (0, H - 1.0, W, H, "unten"),
                            (0, 0, 1.0, H, "links"), (W - 1.0, 0, W, H, "rechts")]:
        add_keepout(board, a, b, c, d, "Rand " + n)

    # --- Bestückungsdruck: Inselgrenze, Modul-Umrisse, Titel
    for (a, b) in [((ix - 0.2, iy), (ix - 0.2, H - 0.5)), ((ix - 0.2, iy), (W - 0.5, iy))]:
        add_shape(board, pcbnew.F_SilkS, pcbnew.SHAPE_T_SEGMENT, start=a, end=b, width=0.3)
    add_text(board, "ISOLIERT", 105.0, 83.0, size=1.2, bold=True)
    add_text(board, "keine Verbindung", 105.0, 85.0, size=0.8)
    add_text(board, "zu GND!", 105.0, 86.6, size=0.8)
    h5 = design.PLACE["H5"]
    add_text(board, "nur Nylon", h5[0], h5[1] - 4.6, size=0.8)
    # ADS1115-Modul: Stiftleiste an der Unterkante, Modul ragt nach oben (Bauteilseite oben, VDD links)
    j4x, j4y = design.PLACE["J4"][0], design.PLACE["J4"][1]
    add_shape(board, pcbnew.F_SilkS, pcbnew.SHAPE_T_RECT, start=(j4x - 2.0, j4y - 17.0), end=(j4x + 25.9, j4y + 1.6), width=0.12)
    add_text(board, "ADS1115-Modul (VDD links)", j4x + 12.0, j4y - 15.4, size=0.9)
    # ESP32-DevKit
    j1x, j1y = design.PLACE["J1"][0], design.PLACE["J1"][1]
    add_shape(board, pcbnew.F_SilkS, pcbnew.SHAPE_T_RECT, start=(j1x - 27.2, 1.0), end=(j1x + 1.6, j1y + 9.0), width=0.12)
    add_text(board, "ESP32 DevKit 30-Pin - USB oben", j1x - 12.8, j1y + 7.4, size=0.9)
    add_text(board, "EN/VP", j1x - 2.4, j1y - 1.2, size=0.8, justify="right")
    add_text(board, "J2=25,4mm / J3=22,86mm", j1x - 12.8, 3.0, size=0.8)
    # Titel
    add_text(board, "ESP32-THC  Rev A", 73.0, 57.5, size=2.0, bold=True)
    add_text(board, "Powermax 45 SYNC / FluidNC Corgi", 73.0, 60.5, size=1.0)
    # Überschriften der Klemmen
    for ref, txt in (("X2", "X2 Corgi STEP"), ("X4", "X4 Z-Treiber"), ("X3", "X3 Corgi Steuerung")):
        add_text(board, txt, 11.8, design.PLACE[ref][1] - 3.6, size=1.0, bold=True, justify="left")
    x5 = design.PLACE["X5"]
    add_text(board, "X5 Plasma CPC", 149.0, x5[1] - 20.8, size=1.0, bold=True, justify="right")
    x7 = design.PLACE["X7"]
    add_text(board, "X7 Bogensp.", 149.0, x7[1] - 10.2, size=1.0, bold=True, justify="right")

    board.SetFileName(PCB)
    pcbnew.SaveBoard(PCB, board)
    print("Platine geschrieben:", PCB, "Bauteile:", len(design.PARTS), "Netze:", len(nets))


if __name__ == "__main__":
    main()
