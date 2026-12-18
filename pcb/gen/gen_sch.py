"""Erzeugt pcb/THC.kicad_sch aus design.py (Label-basierter Schaltplan)."""
import copy
import math
import os
import re
import sys
import uuid

sys.path.insert(0, os.path.dirname(__file__))
from sexpr import parse, dump, find, find1, Sym  # noqa: E402
import design  # noqa: E402

KICAD = os.environ.get("KICAD_DIR") or next(
    (d for d in (os.path.expandvars("%LOCALAPPDATA%/Programs/KiCad/10.0"), "C:/Program Files/KiCad/10.0")
     if os.path.isdir(d)), "C:/Program Files/KiCad/10.0")  # KiCad-10-Installation; sonst KICAD_DIR setzen
SYMDIR = KICAD + "/share/kicad/symbols/"
OUT = os.path.join(os.path.dirname(__file__), "..", "THC.kicad_sch")
NS = uuid.UUID("6f1c1b8e-3c55-4a43-9b52-7f3f0b7a7a10")
ROOT_UUID = str(uuid.uuid5(NS, "root-sheet"))
PROJECT = "THC"
GRID = 2.54
STUB = 2.54


def U(*k):
    return str(uuid.uuid5(NS, "/".join(map(str, k))))


def snap(v):
    return round(v / 1.27) * 1.27


_libcache = {}


def lib(libname):
    if libname not in _libcache:
        t = parse(open(SYMDIR + libname + ".kicad_sym", encoding="utf-8").read())
        _libcache[libname] = {s[1]: s for s in find(t, "symbol")}
    return _libcache[libname]


def flatten(libname, name):
    """Symbol mit aufgelöstem extends, Name 'lib:name', Untersymbole umbenannt."""
    syms = lib(libname)
    s = syms[name]
    ext = find1(s, "extends")
    if not ext:
        out = copy.deepcopy(s)
        out[1] = libname + ":" + name
        return out
    base = flatten(libname, ext[1])
    base_name = base[1].split(":", 1)[1]
    out = [Sym("symbol"), libname + ":" + name]
    derived_props = {p[1]: p for p in find(s, "property")}
    for item in base[2:]:
        if isinstance(item, list) and item and item[0] == "property":
            out.append(copy.deepcopy(derived_props.pop(item[1], item)))
        elif isinstance(item, list) and item and item[0] == "symbol":
            sub = copy.deepcopy(item)
            sub[1] = re.sub("^" + re.escape(base_name) + "_", name + "_", sub[1])
            out.append(sub)
        else:
            out.append(copy.deepcopy(item))
    # weitere Eigenschaften des abgeleiteten Symbols anhängen
    idx = max(i for i, x in enumerate(out) if isinstance(x, list) and x and x[0] == "property")
    for p in derived_props.values():
        idx += 1
        out.insert(idx, copy.deepcopy(p))
    return out


def sym_units(flat):
    """{unit: [(num, name, x, y, angle, length, hidden)]} + Grafik-Bounding-Box je Unit."""
    name = flat[1].split(":", 1)[1]
    pins, gfx = {}, {}
    for sub in find(flat, "symbol"):
        m = re.match(re.escape(name) + r"_(\d+)_(\d+)$", sub[1])
        u = int(m.group(1))
        pts = []

        def walk(n):
            for x in n:
                if not isinstance(x, list) or not x:
                    continue
                if x[0] == "pin":
                    at = find1(x, "at")
                    ln = find1(x, "length")
                    hidden = Sym("hide") in x or any(isinstance(y, list) and y[:2] == [Sym("hide"), Sym("yes")] for y in x)
                    pins.setdefault(u, []).append((str(find1(x, "number")[1]), find1(x, "name")[1],
                                                   float(at[1]), float(at[2]), float(at[3]) if len(at) > 3 else 0.0,
                                                   float(ln[1]) if ln else 2.54, hidden))
                elif x[0] == "circle":
                    c, r = find1(x, "center"), find1(x, "radius")
                    cx, cy, rr = float(c[1]), float(c[2]), float(r[1])
                    pts.extend([(cx - rr, cy - rr), (cx + rr, cy + rr)])
                elif x[0] in ("xy", "start", "end", "center", "mid"):
                    pts.append((float(x[1]), float(x[2])))
                elif x[0] == "text":
                    continue
                else:
                    walk(x)
        walk(sub)
        gfx.setdefault(u, []).extend(pts)
    units = sorted(k for k in set(pins) | set(gfx) if k != 0)
    if not units:
        units = [1]
    res = {}
    for u in units:
        pl = pins.get(u, []) + pins.get(0, [])
        pts = gfx.get(u, []) + gfx.get(0, []) + [(p[2], p[3]) for p in pl]
        res[u] = (pl, pts)
    return res


def prop(name, val, x, y, hide=False, angle=0, size=1.27, justify=None):
    eff = [Sym("effects"), [Sym("font"), [Sym("size"), size, size]]]
    if justify:
        eff.append([Sym("justify")] + [Sym(j) for j in justify])
    p = [Sym("property"), name, val, [Sym("at"), x, y, angle]]
    if hide:
        p.append([Sym("hide"), Sym("yes")])
    p.append(eff)
    return p


def label(net, x, y, angle):
    just = {0: "left", 90: "left", 180: "right", 270: "right"}[angle]
    return [Sym("global_label"), net, [Sym("shape"), Sym("passive")], [Sym("at"), x, y, angle],
            [Sym("fields_autoplaced"), Sym("yes")],
            [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]], [Sym("justify"), Sym(just)]],
            [Sym("uuid"), U("label", net, x, y)],
            [Sym("property"), "Intersheetrefs", "${INTERSHEET_REFS}", [Sym("at"), x, y, 0],
             [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]], [Sym("justify"), Sym(just)],
              [Sym("hide"), Sym("yes")]]]]


def wire(x1, y1, x2, y2):
    return [Sym("wire"), [Sym("pts"), [Sym("xy"), x1, y1], [Sym("xy"), x2, y2]],
            [Sym("stroke"), [Sym("width"), 0], [Sym("type"), Sym("default")]], [Sym("uuid"), U("wire", x1, y1, x2, y2)]]


def text(s, x, y, size=1.27, bold=False):
    font = [Sym("font"), [Sym("size"), size, size]]
    if bold:
        font.append([Sym("bold"), Sym("yes")])
    return [Sym("text"), s, [Sym("exclude_from_sim"), Sym("no")], [Sym("at"), x, y, 0],
            [Sym("effects"), font, [Sym("justify"), Sym("left"), Sym("bottom")]], [Sym("uuid"), U("text", s, x, y)]]


def main():
    lib_symbols = {}
    body = []
    parts = list(design.PARTS)
    # PWR_FLAGs als Pseudo-Bauteile
    for i, net in enumerate(design.PWR_FLAGS):
        parts.append(dict(ref="#FLG%02d" % (i + 1), sym="power:PWR_FLAG", val="PWR_FLAG", fp="",
                          pins={1: net}, grp="Versorgung", note=None))

    groups = []
    for p in parts:
        if p["grp"] not in groups:
            groups.append(p["grp"])

    # --- Layout: Gruppen als Spalten-Blöcke auf A2
    PAGE_W, PAGE_H = 594.0, 420.0
    x0, y0 = 20.0, 36.0
    cx, cy = x0, y0
    row_h = 0.0
    MAXW = PAGE_W - 40

    placed = []   # (part, unit, X, Y)
    group_boxes = []
    for g in groups:
        members = [p for p in parts if p["grp"] == g]
        # Gruppe als eigener Block: Breite schätzen
        items = []
        for p in members:
            libname, name = p["sym"].split(":")
            key = p["sym"]
            if key not in lib_symbols:
                lib_symbols[key] = flatten(libname, name)
            units = sym_units(lib_symbols[key])
            pin_unit = {}
            for u, (pl, _) in units.items():
                for pn in pl:
                    pin_unit[pn[0]] = u
            used = sorted({pin_unit.get(str(k), 1) for k in p["pins"]} | ({1} if not p["pins"] else set()))
            # Power-Unit (z. B. 74HC14 Unit 7) immer mitnehmen, wenn vorhanden
            for u in units:
                if u not in used:
                    used.append(u)
            for u in sorted(used):
                pl, pts = units[u]
                xs = [q[0] for q in pts] or [0]
                ys = [-q[1] for q in pts] or [0]
                # Platz für Labels
                lab = max([len(p["pins"].get(int(q[0]) if q[0].isdigit() else q[0]) or "") for q in pl] + [0])
                pad = STUB + lab * 1.1 + 4
                w = (max(xs) - min(xs)) + 2 * pad
                h = (max(ys) - min(ys)) + 12
                items.append((p, u, w, h, min(xs) - pad, min(ys) - 6))
        # Block-Layout: Items in Zeilen innerhalb Blockbreite
        span = 2 if g == "Messseite" else 1
        block_w = max((MAXW - 3 * 10) / 4.0 * span + 10 * (span - 1), max(i[2] for i in items) + 4)
        bx, by, bh = 0.0, 8.0, 0.0
        local = []
        for it in items:
            if bx + it[2] > block_w and bx > 0:
                bx, by, bh = 0.0, by + bh, 0.0
            local.append((it, bx, by))
            bx += it[2]
            bh = max(bh, it[3])
        blk_h = by + bh
        if cx + block_w > x0 + MAXW:
            cx, cy, row_h = x0, cy + row_h + 8, 0.0
        group_boxes.append((g, cx, cy, block_w, blk_h))
        for (p, u, w, h, offx, offy), lx, ly in local:
            X = snap(cx + lx - offx)
            Y = snap(cy + ly - offy)
            placed.append((p, u, X, Y))
        cx += block_w + 10
        row_h = max(row_h, blk_h)

    # --- Symbole ausgeben
    for p, u, X, Y in placed:
        flat = lib_symbols[p["sym"]]
        pl, _ = sym_units(flat)[u]
        is_power = p["sym"].startswith("power:")
        props = {q[1]: q for q in find(flat, "property")}
        ref_txt = p["ref"]
        sym = [Sym("symbol"), [Sym("lib_id"), p["sym"]], [Sym("at"), X, Y, 0], [Sym("unit"), u],
               [Sym("exclude_from_sim"), Sym("no")], [Sym("in_bom"), Sym("no") if is_power or p["ref"].startswith("H") or p["ref"] == "J3" else Sym("yes")],
               [Sym("on_board"), Sym("no") if is_power else Sym("yes")], [Sym("dnp"), Sym("no")],
               [Sym("uuid"), U("sym", p["ref"], u)]]
        ys = [-q[1] for q in _[0:0]] if False else None
        pts = sym_units(flat)[u][1]
        top = min(-q[1] for q in pts) if pts else 0
        bot = max(-q[1] for q in pts) if pts else 0
        sym.append(prop("Reference", ref_txt, X, Y + top - 2.0, hide=is_power, justify=["left"]))
        sym.append(prop("Value", p["val"], X, Y + bot + 2.5, justify=["left"]))
        sym.append(prop("Footprint", p["fp"], X, Y, hide=True))
        sym.append(prop("Datasheet", props.get("Datasheet", [0, 0, ""])[2], X, Y, hide=True))
        sym.append(prop("Description", "", X, Y, hide=True))
        if p.get("note"):
            sym.append(prop("Hinweis", p["note"], X, Y + bot + 5.0, justify=["left"], size=1.0))
        for pn in pl:
            sym.append([Sym("pin"), pn[0], [Sym("uuid"), U("pin", p["ref"], pn[0])]])
        sym.append([Sym("instances"), [Sym("project"), PROJECT,
                    [Sym("path"), "/" + ROOT_UUID, [Sym("reference"), ref_txt], [Sym("unit"), u]]]])
        body.append(sym)

        # Pins verdrahten
        for num, pname, px, py, ang, ln, hidden in pl:
            key = int(num) if num.isdigit() else num
            ex, ey = X + px, Y - py
            ox, oy = -math.cos(math.radians(ang)), math.sin(math.radians(ang))
            ox, oy = round(ox), round(oy)
            if key not in p["pins"] and not p["pins"] == {}:
                raise SystemExit("Pin %s von %s nicht in design.py belegt" % (num, p["ref"]))
            net = p["pins"].get(key)
            if net is None:
                if p["pins"]:
                    body.append([Sym("no_connect"), [Sym("at"), ex, ey], [Sym("uuid"), U("nc", p["ref"], num)]])
                continue
            sx, sy = ex + ox * STUB, ey + oy * STUB
            body.append(wire(ex, ey, sx, sy))
            la = {(-1, 0): 180, (1, 0): 0, (0, -1): 90, (0, 1): 270}[(ox, oy)]
            body.append(label(net, sx, sy, la))

    # --- Gruppentitel
    for g, gx, gy, gw, gh in group_boxes:
        body.append(text(g, gx, gy + 4, size=2.5, bold=True))

    notes = [
        "THC-Platine Rev A — erzeugt aus pcb/gen/design.py (nicht von Hand ändern, sondern design.py anpassen und neu erzeugen)",
        "Isolierte Messseite: Netze ARC_P, ARC_MEAS, GND_ISO, 5V_ISO, 3V3_ISO, SDA_ISO, SCL_ISO — keine Verbindung zu GND!",
        "ESP32: 30-Pin-DevKit (DOIT-Layout). J2 ODER J3 bestücken, je nach Reihenabstand des Boards (25,4 / 22,86 mm).",
        "Mux-SELECT = GPIO4 UND Heartbeat-OK (Ladungspumpe D4/D5/C6/C7 + U3): ohne Heartbeat fällt der Mux auf FluidNC zurück.",
    ]
    for i, n in enumerate(notes):
        body.append(text(n, 20, 14 + i * 4, size=1.5))

    libsyms = [Sym("lib_symbols")] + list(lib_symbols.values())
    doc = [Sym("kicad_sch"), [Sym("version"), 20250114], [Sym("generator"), "eeschema"],
           [Sym("generator_version"), "9.0"], [Sym("uuid"), ROOT_UUID], [Sym("paper"), "A2"],
           [Sym("title_block"), [Sym("title"), "ESP32 Torch Height Controller"], [Sym("date"), "2026-11-11"],
            [Sym("rev"), "A"], [Sym("comment"), 1, "Hypertherm Powermax 45 SYNC + FluidNC (Corgi)"]],
           libsyms] + body + [[Sym("sheet_instances"), [Sym("path"), "/", [Sym("page"), "1"]]],
                              [Sym("embedded_fonts"), Sym("no")]]
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(dump(doc) + "\n")
    print("Schaltplan geschrieben:", os.path.abspath(OUT), "Symbole:", len(placed))


if __name__ == "__main__":
    # Verdrahteter Schaltplan (Funktionsblöcke mit Leitungen); main() ist das alte Label-Layout
    import layout_sch
    layout_sch.build()
