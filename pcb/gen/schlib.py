"""
Toolbox for drawing a KiCad schematic with real wires.

Coordinates in mm, y pointing down (as in the KiCad schematic). Symbols are embedded
from the KiCad libraries. Every pin must be "used" exactly once:
wire, power symbol, label or (for net None) no-connect.
"""
import math
import uuid

from sexpr import Sym, find
import gen_sch  # flatten(), sym_units()

NS = gen_sch.NS
G = 2.54


def U(*k):
    return str(uuid.uuid5(NS, "/".join(map(str, k))))


def snap(v):
    return round(round(v / 1.27) * 1.27, 3)


def P2(x, y):
    return (snap(x), snap(y))


# ---- power symbols: net -> (library symbol, base direction of the graphic)
POWER = {
    "GND": ("power:GND", "down"), "GND_ISO": ("power:GND", "down"),
    "+5V": ("power:+5V", "up"), "5V_ISO": ("power:+5V", "up"),
    "+3V3": ("power:+3V3", "up"), "3V3_ISO": ("power:+3V3", "up"),
    "+24V": ("power:+24V", "up"),
}
_DIR_ROT_DOWN = {(0, 1): 0, (1, 0): 90, (0, -1): 180, (-1, 0): 270}   # graphic points in direction (dx,dy)
_DIR_ROT_UP = {(0, -1): 0, (-1, 0): 90, (0, 1): 180, (1, 0): 270}


def tw(txt, size=1.27):
    """Estimated text width in mm (KiCad default font)."""
    return len(txt) * 0.9 * size


def tf(px, py, rot, mirror):
    """Library coordinate (y up) -> relative schematic coordinate (y down)."""
    x, y = px, -py
    if mirror == "y":
        x = -x
    elif mirror == "x":
        y = -y
    a = math.radians(rot)
    c, s = round(math.cos(a)), round(math.sin(a))
    return (x * c + y * s, -x * s + y * c)


class Sheet:
    def __init__(self, parts):
        self.parts = {p["ref"]: p for p in parts}
        self.libsyms = {}
        self.inst = {}          # ref -> dict(sym, x, y, rot, mirror)
        self.wires = []         # [(p1, p2)]
        self.items = []         # finished S-expressions (labels, symbols, texts ...)
        self.used = set()       # (ref, pin number)
        self.named = set()      # nets with a name source
        self.gnamed = set()     # ... of which globally named (power symbol / global label)
        self.extra_syms = []    # power symbols, flags
        self.pwr_n = 0
        self.texts = []
        self.fieldpos = {}      # ref -> 'above' | 'below' | 'left' | 'right' (otherwise automatic)

    # ------------------------------------------------------------ symbols
    def _lib(self, sym):
        if sym not in self.libsyms:
            lib, name = sym.split(":")
            self.libsyms[sym] = gen_sch.flatten(lib, name)
        return self.libsyms[sym]

    def _pins(self, sym, unit=1):
        units = gen_sch.sym_units(self._lib(sym))
        return {pn[0]: pn for pn in units[unit][0]}, units[unit][1]

    def place(self, ref, x, y, rot=0, mirror=None):
        p = self.parts[ref]
        self.inst[ref] = dict(sym=p["sym"], x=snap(x), y=snap(y), rot=rot, mirror=mirror)
        return self

    def place_pin(self, ref, pin, pt, rot=0, mirror=None):
        """Place the part so that pin `pin` lies exactly on `pt`."""
        pins, _ = self._pins(self.parts[ref]["sym"])
        pn = pins[str(pin)]
        dx, dy = tf(pn[2], pn[3], rot, mirror)
        return self.place(ref, pt[0] - dx, pt[1] - dy, rot, mirror)

    def pin(self, ref, pin):
        i = self.inst[ref]
        pins, _ = self._pins(i["sym"])
        pn = pins[str(pin)]
        dx, dy = tf(pn[2], pn[3], i["rot"], i["mirror"])
        return P2(i["x"] + dx, i["y"] + dy)

    def out(self, ref, pin):
        """Direction from the pin end away from the part (unit vector)."""
        i = self.inst[ref]
        pins, _ = self._pins(i["sym"])
        pn = pins[str(pin)]
        a = math.radians(pn[4])
        bx, by = tf(math.cos(a), math.sin(a), i["rot"], i["mirror"])
        return (-int(round(bx)), -int(round(by)))

    def net(self, ref, pin):
        pins = self.parts[ref]["pins"]
        return pins.get(int(pin)) if str(pin).isdigit() else pins.get(pin)

    def bbox(self, ref):
        i = self.inst[ref]
        _, pts = self._pins(i["sym"])
        tp = [tf(px, py, i["rot"], i["mirror"]) for px, py in pts] or [(0, 0)]
        xs = [i["x"] + p[0] for p in tp]
        ys = [i["y"] + p[1] for p in tp]
        return min(xs), min(ys), max(xs), max(ys)

    # ------------------------------------------------------------ wires
    def wire(self, *pts):
        pts = [P2(*p) for p in pts]
        for a, b in zip(pts, pts[1:]):
            if a != b:
                assert a[0] == b[0] or a[1] == b[1], "horizontal/vertical only: %s %s" % (a, b)
                self.wires.append((a, b))
        return pts[-1]

    def use(self, ref, pin):
        k = (ref, str(pin))
        assert k not in self.used, "Pin used twice: %s.%s" % k
        self.used.add(k)
        return self.pin(ref, pin)

    def stub(self, ref, pin, L=G):
        p = self.use(ref, pin)
        dx, dy = self.out(ref, pin)
        e = P2(p[0] + dx * L, p[1] + dy * L)
        if L:
            self.wire(p, e)
        return e

    def link(self, a, b, *via):
        """Pin-to-pin wire. a/b = (ref, pin) or point; via = intermediate points."""
        pa = self.use(*a) if isinstance(a[0], str) else P2(*a)
        pb = self.use(*b) if isinstance(b[0], str) else P2(*b)
        self.wire(pa, *via, pb)

    def hv(self, a, b):
        """a -> first horizontal, then vertical -> b (a/b as points or pins)."""
        pa = self.use(*a) if isinstance(a[0], str) else P2(*a)
        pb = self.use(*b) if isinstance(b[0], str) else P2(*b)
        self.wire(pa, (pb[0], pa[1]), pb)

    def vh(self, a, b):
        pa = self.use(*a) if isinstance(a[0], str) else P2(*a)
        pb = self.use(*b) if isinstance(b[0], str) else P2(*b)
        self.wire(pa, (pa[0], pb[1]), pb)

    # ------------------------------------------------------------ net names
    def power_at(self, pt, net, direction):
        lib_id, base = POWER[net]
        rot = (_DIR_ROT_DOWN if base == "down" else _DIR_ROT_UP)[direction]
        self.pwr_n += 1
        ref = "#PWR%03d" % self.pwr_n
        self.extra_syms.append(dict(ref=ref, sym=lib_id, val=net, x=pt[0], y=pt[1], rot=rot))
        self.named.add(net)
        self.gnamed.add(net)

    def power(self, ref, pin, net=None, L=0.0, turn=None, turn_len=G):
        """Power symbol at the pin. turn='up'/'down': bend after the stub."""
        net = net or self.net(ref, pin)
        e = self.stub(ref, pin, L)
        d = self.out(ref, pin)
        if turn:
            d = (0, -1) if turn == "up" else (0, 1)
            e = self.wire(e, (e[0], e[1] + d[1] * turn_len))
        self.power_at(e, net, d)

    def flag(self, pt, direction="up"):
        self.pwr_n += 1
        rot = _DIR_ROT_UP[{"up": (0, -1), "down": (0, 1)}.get(direction, direction)]
        self.extra_syms.append(dict(ref="#FLG%03d" % self.pwr_n, sym="power:PWR_FLAG", val="PWR_FLAG",
                                    x=pt[0], y=pt[1], rot=rot))

    def glabel(self, ref, pin, L=G, net=None, shape="passive"):
        net = net or self.net(ref, pin)
        e = self.stub(ref, pin, L)
        self.glabel_at(e, net, self.out(ref, pin), shape)

    def glabel_at(self, pt, net, direction, shape="passive"):
        ang = {(1, 0): 0, (0, -1): 90, (-1, 0): 180, (0, 1): 270}[direction]
        just = "left" if ang in (0, 90) else "right"
        self.items.append([Sym("global_label"), net, [Sym("shape"), Sym(shape)], [Sym("at"), pt[0], pt[1], ang],
                           [Sym("fields_autoplaced"), Sym("yes")],
                           [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]], [Sym("justify"), Sym(just)]],
                           [Sym("uuid"), U("gl", net, pt)],
                           [Sym("property"), "Intersheetrefs", "${INTERSHEET_REFS}", [Sym("at"), pt[0], pt[1], 0],
                            [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]], [Sym("hide"), Sym("yes")]]]])
        self.named.add(net)
        self.gnamed.add(net)

    def label(self, pt, net, direction=(1, 0)):
        """Local net label (name on the wire). pt must lie on a wire/pin end."""
        pt = P2(*pt)
        ang = {(1, 0): 0, (0, -1): 90, (-1, 0): 180, (0, 1): 270}[direction]
        just = ["left", "bottom"] if ang in (0, 90) else ["right", "bottom"]
        self.items.append([Sym("label"), net, [Sym("at"), pt[0], pt[1], ang],
                           [Sym("effects"), [Sym("font"), [Sym("size"), 1.27, 1.27]],
                            [Sym("justify")] + [Sym(j) for j in just]],
                           [Sym("uuid"), U("lb", net, pt)]])
        self.named.add(net)

    def text(self, s, x, y, size=1.27, bold=False, color=None):
        font = [Sym("font"), [Sym("size"), size, size]]
        if bold:
            font.append([Sym("bold"), Sym("yes")])
        if color:
            font.append([Sym("color")] + list(color))
        self.items.append([Sym("text"), s, [Sym("exclude_from_sim"), Sym("no")], [Sym("at"), snap(x), snap(y), 0],
                           [Sym("effects"), font, [Sym("justify"), Sym("left"), Sym("bottom")]],
                           [Sym("uuid"), U("tx", s, x, y)]])

    def frame(self, x1, y1, x2, y2, title):
        self.items.append([Sym("rectangle"), [Sym("start"), x1, y1], [Sym("end"), x2, y2],
                           [Sym("stroke"), [Sym("width"), 0.254], [Sym("type"), Sym("dash")],
                            [Sym("color"), 132, 132, 132, 1]],
                           [Sym("fill"), [Sym("type"), Sym("none")]], [Sym("uuid"), U("fr", title)]])
        self.text(title, x1 + 2.54, y1 + 5.08, size=2.3, bold=True)

    # ------------------------------------------------------------ output
    def _junctions(self):
        pts = {}
        for a, b in self.wires:
            for p in (a, b):
                pts[p] = pts.get(p, 0) + 1
        pin_pts = {self.pin(r, n) for r, n in self.used}
        for r in self.inst:
            for pn in self._pins(self.inst[r]["sym"])[0]:
                pin_pts.add(self.pin(r, pn))
        js = set()

        def inside(p, a, b):
            if a[0] == b[0] == p[0]:
                return min(a[1], b[1]) < p[1] < max(a[1], b[1])
            if a[1] == b[1] == p[1]:
                return min(a[0], b[0]) < p[0] < max(a[0], b[0])
            return False
        cand = set(pts) | pin_pts
        for p in cand:
            n_end = pts.get(p, 0) + (1 if p in pin_pts else 0)
            n_mid = sum(1 for a, b in self.wires if inside(p, a, b))
            if n_mid and (p in pts or p in pin_pts):
                js.add(p)
            elif n_end >= 3:
                js.add(p)
        return js

    def netnames(self):
        """Nets that only carry a local label are called '/NAME' in KiCad."""
        return {n: "/" + n for n in sorted(self.named - self.gnamed)}

    def check(self):
        missing = []
        for ref, p in self.parts.items():
            if ref not in self.inst:
                missing.append(ref)
                continue
            for k, net in p["pins"].items():
                if net and (ref, str(k)) not in self.used:
                    missing.append("%s.%s(%s)" % (ref, k, net))
        nets = {n for p in self.parts.values() for n in p["pins"].values() if n}
        unnamed = sorted(nets - self.named)
        return missing, unnamed

    def emit_symbols(self, root_uuid, project):
        out = []
        for ref, i in sorted(self.inst.items()):
            p = self.parts[ref]
            flat = self._lib(p["sym"])
            props = {q[1]: q for q in find(flat, "property")}
            x0, y0, x1, y1 = self.bbox(ref)
            cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
            vertical = (y1 - y0) > (x1 - x0) * 1.2
            pos = self.fieldpos.get(ref) or (("left" if i["mirror"] == "y" else "right") if vertical else "split")
            # field angle is relative to the symbol: for symbols rotated 90/270° store 90 -> readable horizontally
            fa = 90 if i["rot"] in (90, 270) else 0
            rv, vv = ref, p["val"]
            if pos == "right":
                rp = (x1 + 1.27 + tw(rv) / 2, cy - 1.0)
                vp = (x1 + 1.27 + tw(vv) / 2, cy + 1.6)
            elif pos == "left":
                rp = (x0 - 1.27 - tw(rv) / 2, cy - 1.0)
                vp = (x0 - 1.27 - tw(vv) / 2, cy + 1.6)
            elif pos == "above":
                rp, vp = (cx, y0 - 3.9), (cx, y0 - 1.6)
            elif pos == "below":
                rp, vp = (cx, y1 + 2.0), (cx, y1 + 4.3)
            else:
                rp, vp = (cx, y0 - 1.6), (cx, y1 + 2.3)
            is_hole = p["ref"].startswith("H")
            s = [Sym("symbol"), [Sym("lib_id"), p["sym"]], [Sym("at"), i["x"], i["y"], i["rot"]]]
            if i["mirror"]:
                s.append([Sym("mirror"), Sym(i["mirror"])])
            s += [[Sym("unit"), 1], [Sym("exclude_from_sim"), Sym("no")],
                  [Sym("in_bom"), Sym("no") if is_hole or ref == "J3" else Sym("yes")],
                  [Sym("on_board"), Sym("yes")], [Sym("dnp"), Sym("no")], [Sym("uuid"), U("sym", ref, 1)]]
            s.append(gen_sch.prop("Reference", ref, round(rp[0], 2), round(rp[1], 2), angle=fa))
            s.append(gen_sch.prop("Value", p["val"], round(vp[0], 2), round(vp[1], 2), angle=fa))
            s.append(gen_sch.prop("Footprint", p["fp"], i["x"], i["y"], hide=True))
            s.append(gen_sch.prop("Datasheet", props.get("Datasheet", [0, 0, ""])[2], i["x"], i["y"], hide=True))
            s.append(gen_sch.prop("Description", "", i["x"], i["y"], hide=True))
            if p.get("note"):
                s.append(gen_sch.prop("Hinweis", p["note"], i["x"], i["y"], hide=True))
            for pn in self._pins(p["sym"])[0]:
                s.append([Sym("pin"), pn, [Sym("uuid"), U("pin", ref, pn)]])
            s.append([Sym("instances"), [Sym("project"), project,
                      [Sym("path"), "/" + root_uuid, [Sym("reference"), ref], [Sym("unit"), 1]]]])
            out.append(s)
            # no-connect for pins left open on purpose
            for k, net in p["pins"].items():
                if net is None:
                    q = self.pin(ref, k)
                    out.append([Sym("no_connect"), [Sym("at"), q[0], q[1]], [Sym("uuid"), U("nc", ref, k)]])
        for e in self.extra_syms:
            flat = self._lib(e["sym"])
            is_flag = e["sym"].endswith("PWR_FLAG")
            # value next to the tip of the symbol
            d = {0: (0, 1), 90: (1, 0), 180: (0, -1), 270: (-1, 0)}[e["rot"]] if e["sym"] == "power:GND" else \
                {0: (0, -1), 90: (-1, 0), 180: (0, 1), 270: (1, 0)}[e["rot"]]
            off = 3.6 if d[0] == 0 else 3.4 + tw(e["val"]) / 2
            vx, vy = e["x"] + d[0] * off, e["y"] + d[1] * off
            fa = 90 if e["rot"] in (90, 270) else 0
            s = [Sym("symbol"), [Sym("lib_id"), e["sym"]], [Sym("at"), e["x"], e["y"], e["rot"]], [Sym("unit"), 1],
                 [Sym("exclude_from_sim"), Sym("no")], [Sym("in_bom"), Sym("no")], [Sym("on_board"), Sym("yes")],
                 [Sym("dnp"), Sym("no")], [Sym("uuid"), U("pwr", e["ref"], e["x"], e["y"])],
                 gen_sch.prop("Reference", e["ref"], e["x"], e["y"], hide=True),
                 gen_sch.prop("Value", e["val"], round(vx, 2), round(vy, 2), hide=is_flag and False, angle=fa),
                 gen_sch.prop("Footprint", "", e["x"], e["y"], hide=True),
                 gen_sch.prop("Datasheet", "", e["x"], e["y"], hide=True),
                 gen_sch.prop("Description", "", e["x"], e["y"], hide=True)]
            for pn in self._pins(e["sym"])[0]:
                s.append([Sym("pin"), pn, [Sym("uuid"), U("pin", e["ref"], pn)]])
            s.append([Sym("instances"), [Sym("project"), project,
                      [Sym("path"), "/" + root_uuid, [Sym("reference"), e["ref"]], [Sym("unit"), 1]]]])
            out.append(s)
            _ = is_flag
        for a, b in self.wires:
            out.append([Sym("wire"), [Sym("pts"), [Sym("xy"), a[0], a[1]], [Sym("xy"), b[0], b[1]]],
                        [Sym("stroke"), [Sym("width"), 0], [Sym("type"), Sym("default")]],
                        [Sym("uuid"), U("w", a, b)]])
        for j in sorted(self._junctions()):
            out.append([Sym("junction"), [Sym("at"), j[0], j[1]], [Sym("diameter"), 0],
                        [Sym("color"), 0, 0, 0, 0], [Sym("uuid"), U("j", j)]])
        return out + self.items
