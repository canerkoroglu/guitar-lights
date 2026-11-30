#!/usr/bin/env python3
"""
Guitar input buffer, SMD version: 22 x 12 mm, 2 layers.

Generates Gerber (RS-274X) + Excellon drill files, JLCPCB BOM/CPL and a
preview SVG, then runs a design-rule and connectivity check on the same
geometry. Run:  python3 make_pcb.py

Circuit (same as readme.md "Phase 1 Analog Circuit"):
  TIP -- C3 100n -- NIN -- R2 100k -- U1.3 (+IN A)
                    NIN -- R3 2.2M -- VBIAS
  U1.1 (OUT A) = U1.2 ; U1.1 -- R1 1k -- OUT ; C2 22n OUT-GND
  3V3 -- R5 100k -- VBIAS -- R4 100k -- GND ; C4 10u VBIAS-GND
  U1.5 = VBIAS ; U1.6 = U1.7 (op-amp B parked) ; U1.8 = 3V3, C1 100n to GND
  U1.4 = GND ; SLV = GND
Top layer: parts and all signal tracks. Bottom layer: solid GND plane.
"""
import math, os, csv, zipfile, itertools

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
GERB = os.path.join(OUT, "gerbers")
NAME = "guitar_buffer"

BOARD_W, BOARD_H = 22.0, 12.0
CLEAR_MIN = 0.20          # copper-copper clearance rule (JLC min 0.127)
EDGE_MIN = 0.30           # copper-to-board-edge rule
PLANE_CLEAR = 0.40        # GND plane clearance around non-GND holes
THERMAL = False           # thermal-relief spokes on GND holes (for hand soldering)
THERMAL_GAP, THERMAL_SPOKE = 0.30, 0.40
MASK_EXP = 0.05           # solder mask expansion
SIG_W, PWR_W = 0.25, 0.40
VIA_D, VIA_DRILL = 0.60, 0.30
THT_D, THT_DRILL = 1.60, 0.90

# ---------------------------------------------------------------- parts
pads = []     # dict(ref, pin, net, shape, x, y, w, h | d, drill, layers)
parts = []    # dict(ref, value, fp, x, y, rot)

def smd(ref, pin, net, x, y, w, h):
    pads.append(dict(ref=ref, pin=pin, net=net, shape="rect",
                     x=x, y=y, w=w, h=h, layers=("top",)))

def r0805(ref, value, x, y, vertical, net_a, net_b):
    """Pad a = left (horizontal) or top (vertical); pad b = right / bottom."""
    if vertical:
        smd(ref, 1, net_a, x, y + 0.95, 1.3, 1.0)
        smd(ref, 2, net_b, x, y - 0.95, 1.3, 1.0)
    else:
        smd(ref, 1, net_a, x - 0.95, y, 1.0, 1.3)
        smd(ref, 2, net_b, x + 0.95, y, 1.0, 1.3)
    parts.append(dict(ref=ref, value=value, fp="0805", x=x, y=y,
                      rot=90 if vertical else 0))

def tht(ref, net, x, y, label):
    pads.append(dict(ref=ref, pin=1, net=net, shape="circle", x=x, y=y,
                     d=THT_D, drill=THT_DRILL, layers=("top", "bottom"),
                     label=label))

# U1 MCP6022 SOIC-8, centre (12, 7), pin 1 top-left
U1X, U1Y = 12.0, 7.0
u1_nets = {1: "OUTA", 2: "OUTA", 3: "INP", 4: "GND",
           5: "VBIAS", 6: "NB", 7: "NB", 8: "3V3"}
def u1(pin):
    if pin <= 4:
        return U1X - 2.475, U1Y + 1.905 - (pin - 1) * 1.27
    return U1X + 2.475, U1Y - 1.905 + (pin - 5) * 1.27
for p in range(1, 9):
    x, y = u1(p)
    smd("U1", p, u1_nets[p], x, y, 1.95, 0.6)
parts.append(dict(ref="U1", value="MCP6022-I/SN", fp="SOIC-8", x=U1X, y=U1Y, rot=0))

r0805("C3", "100nF", 3.8, 6.365, False, "TIP", "NIN")
r0805("R2", "100k", 6.9, 6.365, False, "NIN", "INP")
r0805("R3", "2.2M", 5.35, 4.0, True, "NIN", "VBIAS")
r0805("R1", "1k", 12.0, 10.6, False, "OUTA", "OUT")
r0805("C2", "22nF", 18.0, 9.65, True, "OUT", "GND")
r0805("R5", "100k", 16.45, 5.75, True, "3V3", "VBIAS")
r0805("C1", "100nF", 18.0, 6.05, True, "3V3", "GND")
r0805("R4", "100k", 12.0, 2.1, True, "VBIAS", "GND")
r0805("C4", "10uF", 10.0, 2.1, True, "VBIAS", "GND")

tht("J1", "TIP", 1.3, 6.365, "TIP")
tht("J2", "GND", 1.3, 3.0, "GND")
tht("J3", "OUT", 20.7, 10.6, "OUT")
tht("J4", "3V3", 20.7, 7.0, "3V3")
tht("J5", "GND", 20.7, 3.6, "GND")

vias = [  # all GND, stitched to the bottom plane
    (7.9, 5.095),    # U1 pin 4
    (8.7, 1.15),     # C4
    (13.3, 1.15),    # R4
    (19.2, 5.1),     # C1
    (19.25, 8.7),    # C2
]

# ---------------------------------------------------------------- tracks (top)
tracks = []  # (net, w, [(x,y), ...])
def tr(net, w, *pts):
    tracks.append((net, w, list(pts)))

x1, y1 = u1(1); x2, y2 = u1(2); x3, y3 = u1(3); x4, y4 = u1(4)
x5, y5 = u1(5); x6, y6 = u1(6); x7, y7 = u1(7); x8, y8 = u1(8)
tr("TIP", SIG_W, (1.3, 6.365), (2.85, 6.365))
tr("NIN", SIG_W, (4.75, 6.365), (5.95, 6.365))
tr("NIN", SIG_W, (5.35, 6.365), (5.35, 4.95))
tr("INP", SIG_W, (7.85, 6.365), (x3, y3))
tr("OUTA", SIG_W, (x2, y2), (x1, y1), (x1, 10.6), (11.05, 10.6))
tr("OUT", SIG_W, (12.95, 10.6), (20.7, 10.6))
tr("NB", SIG_W, (x6, y6), (x7, y7))
tr("VBIAS", SIG_W, (x5, y5), (x5, 3.05), (5.35, 3.05))
tr("VBIAS", SIG_W, (x5, y5), (16.45, y5))
tr("3V3", PWR_W, (x8, y8), (16.45, y8), (16.45, 6.7))
tr("3V3", PWR_W, (16.45, 7.0), (20.7, 7.0))
tr("GND", PWR_W, (x4, y4), (7.9, 5.095))
tr("GND", PWR_W, (10.0, 1.15), (8.7, 1.15))
tr("GND", PWR_W, (12.0, 1.15), (13.3, 1.15))
tr("GND", PWR_W, (18.0, 5.1), (19.2, 5.1))
tr("GND", PWR_W, (18.0, 8.7), (19.25, 8.7))

# ---------------------------------------------------------------- silkscreen
GLYPHS = {
    "T": [[(0,6),(4,6)],[(2,6),(2,0)]],
    "I": [[(1,6),(3,6)],[(2,6),(2,0)],[(1,0),(3,0)]],
    "P": [[(0,0),(0,6),(3,6),(4,5),(4,4),(3,3),(0,3)]],
    "G": [[(4,5),(3,6),(1,6),(0,5),(0,1),(1,0),(3,0),(4,1),(4,3),(2,3)]],
    "N": [[(0,0),(0,6),(4,0),(4,6)]],
    "D": [[(0,0),(0,6),(3,6),(4,5),(4,1),(3,0),(0,0)]],
    "O": [[(1,0),(0,1),(0,5),(1,6),(3,6),(4,5),(4,1),(3,0),(1,0)]],
    "U": [[(0,6),(0,1),(1,0),(3,0),(4,1),(4,6)]],
    "3": [[(0,5),(1,6),(3,6),(4,5),(4,4),(3,3),(4,2),(4,1),(3,0),(1,0),(0,1)],[(1,3),(3,3)]],
    "V": [[(0,6),(2,0),(4,6)]],
    "R": [[(0,0),(0,6),(3,6),(4,5),(4,4),(3,3),(0,3)],[(2,3),(4,0)]],
    "B": [[(0,0),(0,6),(3,6),(4,5),(4,4),(3,3),(0,3)],[(3,3),(4,2),(4,1),(3,0),(0,0)]],
    "F": [[(4,6),(0,6),(0,0)],[(0,3),(3,3)]],
    "1": [[(1,5),(2,6),(2,0)],[(1,0),(3,0)]],
    " ": [],
}
SILK_W = 0.15

def text(s, cx, cy, h=1.0, mirror=False):
    """Stroke text centred on (cx, cy). mirror=True for the bottom side."""
    k = h / 6.0
    adv = 6 * k
    length = (len(s) - 1) * adv + 4 * k
    out = []
    for i, ch in enumerate(s):
        for stroke in GLYPHS[ch]:
            pts = []
            for gx, gy in stroke:
                dx = i * adv + gx * k - length / 2
                if mirror:
                    dx = -dx
                pts.append((cx + dx, cy + gy * k - h / 2))
            out.append(pts)
    return out

silk_top = [
    [(10.6, 9.6), (13.4, 9.6)],     # U1 body top edge
    [(10.6, 4.4), (13.4, 4.4)],     # U1 body bottom edge
]
silk_top_dots = [(8.25, 9.75)]      # U1 pin 1 marker

silk_bot = []
silk_bot += text("TIP", 3.9, 7.9, mirror=True)
silk_bot += text("GND", 3.9, 1.6, mirror=True)
silk_bot += text("OUT", 18.0, 11.35, mirror=True)
silk_bot += text("3V3", 18.0, 7.95, mirror=True)
silk_bot += text("GND", 17.6, 2.6, mirror=True)
silk_bot += text("GTR BUF V1", 10.6, 8.6, mirror=True)

# ---------------------------------------------------------------- gerber writer
def fmt(v):
    return "%d" % round(v * 1e6)

class Gerber:
    def __init__(self, name, func):
        self.name, self.lines, self.aps = name, [], {}
        self.head = ["%TF.FileFunction," + func + "*%", "%FSLAX46Y46*%", "%MOMM*%",
                     "%LPD*%", "G01*"]
    def ap(self, kind, a, b=None):
        key = (kind, round(a, 4), None if b is None else round(b, 4))
        if key not in self.aps:
            n = 10 + len(self.aps)
            self.aps[key] = n
            if kind == "C":
                self.head.append("%%ADD%dC,%.4f*%%" % (n, a))
            else:
                self.head.append("%%ADD%dR,%.4fX%.4f*%%" % (n, a, b))
        self.lines.append("D%d*" % self.aps[key])
    def flash(self, x, y):
        self.lines.append("X%sY%sD03*" % (fmt(x), fmt(y)))
    def path(self, pts):
        self.lines.append("X%sY%sD02*" % (fmt(pts[0][0]), fmt(pts[0][1])))
        for x, y in pts[1:]:
            self.lines.append("X%sY%sD01*" % (fmt(x), fmt(y)))
    def region(self, pts):
        self.lines.append("G36*")
        self.path(pts + [pts[0]])
        self.lines.append("G37*")
    def polarity(self, dark):
        self.lines.append("%LPD*%" if dark else "%LPC*%")
    def write(self):
        with open(os.path.join(GERB, self.name), "w") as f:
            f.write("\n".join(self.head + self.lines + ["M02*"]) + "\n")

def flash_pad(g, p, grow=0.0):
    if p["shape"] == "rect":
        g.ap("R", p["w"] + 2 * grow, p["h"] + 2 * grow)
    else:
        g.ap("C", p["d"] + 2 * grow)
    g.flash(p["x"], p["y"])

def on(layer):
    return [p for p in pads if layer in p["layers"]]

def plane_outline():
    m = EDGE_MIN
    return [(m, m), (BOARD_W - m, m), (BOARD_W - m, BOARD_H - m), (m, BOARD_H - m)]

def build_gerbers():
    os.makedirs(GERB, exist_ok=True)
    # Top copper
    g = Gerber(NAME + ".GTL", "Copper,L1,Top")
    for p in on("top"):
        flash_pad(g, p)
    for x, y in vias:
        g.ap("C", VIA_D); g.flash(x, y)
    for net, w, pts in tracks:
        g.ap("C", w); g.path(pts)
    g.write()
    # Bottom copper: GND plane with clearances around non-GND holes
    g = Gerber(NAME + ".GBL", "Copper,L2,Bot")
    g.region(plane_outline())
    g.polarity(False)
    for p in on("bottom"):
        if p["net"] != "GND":
            g.ap("C", p["d"] + 2 * PLANE_CLEAR); g.flash(p["x"], p["y"])
        elif THERMAL:
            g.ap("C", p["d"] + 2 * THERMAL_GAP); g.flash(p["x"], p["y"])
    g.polarity(True)
    if THERMAL:
        reach = p_reach = None
        for p in on("bottom"):
            if p["net"] == "GND":
                reach = p["d"] / 2 + THERMAL_GAP + 0.25
                g.ap("C", THERMAL_SPOKE)
                lo = EDGE_MIN + THERMAL_SPOKE / 2   # keep spoke copper off the edge
                cx = lambda v: min(max(v, lo), BOARD_W - lo)
                cy = lambda v: min(max(v, lo), BOARD_H - lo)
                g.path([(cx(p["x"] - reach), p["y"]), (cx(p["x"] + reach), p["y"])])
                g.path([(p["x"], cy(p["y"] - reach)), (p["x"], cy(p["y"] + reach))])
    for p in on("bottom"):
        flash_pad(g, p)
    for x, y in vias:
        g.ap("C", VIA_D); g.flash(x, y)
    g.write()
    # Solder mask (vias tented)
    for name, layer, func in ((NAME + ".GTS", "top", "Soldermask,Top"),
                              (NAME + ".GBS", "bottom", "Soldermask,Bot")):
        g = Gerber(name, func)
        for p in on(layer):
            flash_pad(g, p, MASK_EXP)
        g.write()
    # Paste (SMD only)
    g = Gerber(NAME + ".GTP", "Paste,Top")
    for p in on("top"):
        if p["shape"] == "rect":
            flash_pad(g, p)
    g.write()
    g = Gerber(NAME + ".GBP", "Paste,Bot")
    g.write()
    # Silkscreen
    g = Gerber(NAME + ".GTO", "Legend,Top")
    g.ap("C", SILK_W)
    for s in silk_top:
        g.path(s)
    g.ap("C", 0.35)
    for x, y in silk_top_dots:
        g.flash(x, y)
    g.write()
    g = Gerber(NAME + ".GBO", "Legend,Bot")
    g.ap("C", SILK_W)
    for s in silk_bot:
        g.path(s)
    g.write()
    # Outline
    g = Gerber(NAME + ".GKO", "Profile,NP")
    g.ap("C", 0.10)
    g.path([(0, 0), (BOARD_W, 0), (BOARD_W, BOARD_H), (0, BOARD_H), (0, 0)])
    g.write()
    # Drill (all plated)
    holes = [(VIA_DRILL, x, y) for x, y in vias]
    holes += [(p["drill"], p["x"], p["y"]) for p in pads if "drill" in p]
    sizes = sorted({d for d, _, _ in holes})
    with open(os.path.join(GERB, NAME + ".DRL"), "w") as f:
        f.write("M48\n; plated through holes\nMETRIC,TZ\nFMAT,2\n")
        for i, d in enumerate(sizes, 1):
            f.write("T%dC%.3f\n" % (i, d))
        f.write("%\nG90\nG05\n")
        for i, d in enumerate(sizes, 1):
            f.write("T%d\n" % i)
            for dd, x, y in holes:
                if dd == d:
                    f.write("X%.3fY%.3f\n" % (x, y))
        f.write("T0\nM30\n")
    with zipfile.ZipFile(os.path.join(OUT, NAME + "_gerbers.zip"), "w",
                         zipfile.ZIP_DEFLATED) as z:
        for fn in sorted(os.listdir(GERB)):
            z.write(os.path.join(GERB, fn), fn)

# ---------------------------------------------------------------- BOM / CPL
BOM_INFO = {
    "1k":           ("1kΩ 1% 0805",            "R_0805"),
    "100k":         ("100kΩ 1% 0805",          "R_0805"),
    "2.2M":         ("2.2MΩ 1% 0805",          "R_0805"),
    "100nF":        ("100nF 50V X7R 0805",     "C_0805"),
    "22nF":         ("22nF 50V X7R 0805",      "C_0805"),
    "10uF":         ("10uF 16V X5R 0805",      "C_0805"),
    "MCP6022-I/SN": ("MCP6022-I/SN",           "SOIC-8_3.9x4.9mm_P1.27mm"),
}

def build_bom_cpl():
    groups = {}
    for p in parts:
        groups.setdefault(p["value"], []).append(p["ref"])
    with open(os.path.join(OUT, "bom_jlcpcb.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #"])
        for value, refs in groups.items():
            comment, fp = BOM_INFO[value]
            w.writerow([comment, ",".join(sorted(refs)), fp, ""])
    with open(os.path.join(OUT, "cpl_jlcpcb.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for p in parts:
            w.writerow([p["ref"], "%.3fmm" % p["x"], "%.3fmm" % p["y"], "Top", p["rot"]])

# ---------------------------------------------------------------- DRC
def seg_dist(a, b, c, d):
    """Distance between segments ab and cd."""
    def pt_seg(p, a, b):
        ax, ay = a; bx, by = b; px, py = p
        dx, dy = bx - ax, by - ay
        L = dx * dx + dy * dy
        t = 0 if L == 0 else max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / L))
        return math.hypot(px - ax - t * dx, py - ay - t * dy)
    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    d1, d2 = cross(c, d, a), cross(c, d, b)
    d3, d4 = cross(a, b, c), cross(a, b, d)
    if ((d1 > 0) != (d2 > 0)) and ((d3 > 0) != (d4 > 0)) and d1 * d2 < 0 and d3 * d4 < 0:
        return 0.0
    return min(pt_seg(a, c, d), pt_seg(b, c, d), pt_seg(c, a, b), pt_seg(d, a, b))

class Shape:
    """Capsule (segment + radius) or axis-aligned rectangle."""
    def __init__(self, net, kind, desc, **k):
        self.net, self.kind, self.desc = net, kind, desc
        self.__dict__.update(k)
    def rect_edges(self):
        x0, y0, x1, y1 = self.x0, self.y0, self.x1, self.y1
        return [((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)),
                ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))]
    def inside(self, p):
        return self.x0 <= p[0] <= self.x1 and self.y0 <= p[1] <= self.y1

def dist(s, t):
    if s.kind == "rect" and t.kind == "rect":
        dx = max(t.x0 - s.x1, s.x0 - t.x1, 0)
        dy = max(t.y0 - s.y1, s.y0 - t.y1, 0)
        return math.hypot(dx, dy)
    if s.kind == "rect":
        s, t = t, s
    if t.kind == "rect":
        if t.inside(s.a) or t.inside(s.b):
            return 0.0
        return max(0.0, min(seg_dist(s.a, s.b, e0, e1) for e0, e1 in t.rect_edges()) - s.r)
    return max(0.0, seg_dist(s.a, s.b, t.a, t.b) - s.r - t.r)

def shapes_on(layer):
    out = []
    for p in on(layer):
        name = "%s.%s" % (p["ref"], p["pin"])
        if p["shape"] == "rect":
            out.append(Shape(p["net"], "rect", name, x0=p["x"] - p["w"] / 2, x1=p["x"] + p["w"] / 2,
                             y0=p["y"] - p["h"] / 2, y1=p["y"] + p["h"] / 2, hole="drill" in p))
        else:
            out.append(Shape(p["net"], "cap", name, a=(p["x"], p["y"]), b=(p["x"], p["y"]), r=p["d"] / 2,
                             hole="drill" in p))
    for i, (x, y) in enumerate(vias):
        out.append(Shape("GND", "cap", "via%d" % i, a=(x, y), b=(x, y), r=VIA_D / 2, hole=True))
    if layer == "top":
        for i, (net, w, pts) in enumerate(tracks):
            for j in range(len(pts) - 1):
                out.append(Shape(net, "cap", "track%d.%d(%s)" % (i, j, net),
                                 a=pts[j], b=pts[j + 1], r=w / 2, hole=False))
    return out

def drc():
    errors, worst = [], {}
    for layer in ("top", "bottom"):
        sh = shapes_on(layer)
        m = float("inf")
        for s, t in itertools.combinations(sh, 2):
            if s.net == t.net:
                continue
            d = dist(s, t)
            m = min(m, d)
            if d < CLEAR_MIN:
                errors.append("%s: %s <-> %s clearance %.3f mm" % (layer, s.desc, t.desc, d))
        worst[layer] = m
        # edge clearance
        for s in sh:
            if s.kind == "rect":
                e = min(s.x0, s.y0, BOARD_W - s.x1, BOARD_H - s.y1)
            else:
                e = min(min(s.a[0], s.b[0]) - s.r, min(s.a[1], s.b[1]) - s.r,
                        BOARD_W - max(s.a[0], s.b[0]) - s.r, BOARD_H - max(s.a[1], s.b[1]) - s.r)
            if e < EDGE_MIN - 1e-9:
                errors.append("%s: %s edge clearance %.3f mm" % (layer, s.desc, e))
    # silkscreen must not touch exposed pads (both sides)
    for layer, strokes in (("top", silk_top), ("bottom", silk_bot)):
        pad_sh = [s for s in shapes_on(layer) if not s.desc.startswith(("track", "via"))]
        for st in strokes:
            for j in range(len(st) - 1):
                seg = Shape("", "cap", "silk", a=st[j], b=st[j + 1], r=SILK_W / 2)
                for ps in pad_sh:
                    if dist(seg, ps) < MASK_EXP + 0.05:
                        errors.append("%s silk overlaps pad %s" % (layer, ps.desc))
    # connectivity: union-find over touching same-net shapes; vias/THT link layers;
    # the bottom plane joins every bottom GND feature.
    nodes = []
    for layer in ("top", "bottom"):
        for s in shapes_on(layer):
            s.layer = layer
            nodes.append(s)
    parent = list(range(len(nodes)))
    def find(i):
        while parent[i] != i:
            parent[i] = parent[parent[i]]
            i = parent[i]
        return i
    def union(i, j):
        parent[find(i)] = find(j)
    for i, j in itertools.combinations(range(len(nodes)), 2):
        s, t = nodes[i], nodes[j]
        same_hole = s.desc == t.desc and s.layer != t.layer and s.hole
        if same_hole:
            union(i, j)
        elif s.layer == t.layer and dist(s, t) == 0.0:
            if s.net != t.net:
                errors.append("SHORT %s: %s (%s) <-> %s (%s)" % (s.layer, s.desc, s.net, t.desc, t.net))
            union(i, j)
    bot_gnd = [i for i, s in enumerate(nodes) if s.layer == "bottom" and s.net == "GND"]
    for i in bot_gnd[1:]:
        union(i, bot_gnd[0])
    nets = {}
    for i, s in enumerate(nodes):
        nets.setdefault(s.net, set()).add(find(i))
    for net, roots in sorted(nets.items()):
        if len(roots) != 1:
            groups = {}
            for i, s in enumerate(nodes):
                if s.net == net:
                    groups.setdefault(find(i), []).append(s.desc)
            errors.append("OPEN net %s: %d pieces %s" % (net, len(roots), list(groups.values())))
    # expected netlist
    expected = {
        "TIP": {"J1.1", "C3.1"}, "NIN": {"C3.2", "R2.1", "R3.1"},
        "INP": {"R2.2", "U1.3"}, "OUTA": {"U1.1", "U1.2", "R1.1"},
        "OUT": {"R1.2", "C2.1", "J3.1"}, "NB": {"U1.6", "U1.7"},
        "VBIAS": {"R3.2", "U1.5", "R5.2", "R4.1", "C4.1"},
        "3V3": {"U1.8", "R5.1", "C1.1", "J4.1"},
        "GND": {"U1.4", "C2.2", "C1.2", "R4.2", "C4.2", "J2.1", "J5.1"},
    }
    actual = {}
    for p in pads:
        actual.setdefault(p["net"], set()).add("%s.%s" % (p["ref"], p["pin"]))
    if actual != expected:
        errors.append("netlist mismatch: %s" % {k: (actual.get(k), expected.get(k))
                      for k in set(actual) | set(expected) if actual.get(k) != expected.get(k)})
    return errors, worst

# ---------------------------------------------------------------- preview
def build_svg():
    S = 40  # px per mm
    W, H = BOARD_W * S, BOARD_H * S
    def X(x): return x * S + 20
    def Y(y): return (BOARD_H - y) * S + 20
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d">'
         % (W + 40, H + 40, W + 40, H + 40),
         '<rect width="100%" height="100%" fill="#1d1f21"/>',
         '<rect x="%f" y="%f" width="%f" height="%f" fill="#13512f" stroke="#ccc" stroke-width="2"/>'
         % (X(0), Y(BOARD_H), W, H)]
    m = EDGE_MIN
    o.append('<rect x="%f" y="%f" width="%f" height="%f" fill="#2f6fb0" opacity="0.35"/>'
             % (X(m), Y(BOARD_H - m), (BOARD_W - 2 * m) * S, (BOARD_H - 2 * m) * S))
    for p in on("bottom"):
        if p["net"] != "GND":
            o.append('<circle cx="%f" cy="%f" r="%f" fill="#13512f"/>'
                     % (X(p["x"]), Y(p["y"]), (p["d"] / 2 + PLANE_CLEAR) * S))
    for net, w, pts in tracks:
        o.append('<polyline points="%s" fill="none" stroke="#d9a54a" stroke-width="%f" '
                 'stroke-linecap="round" stroke-linejoin="round"/>'
                 % (" ".join("%f,%f" % (X(x), Y(y)) for x, y in pts), w * S))
    for p in pads:
        if p["shape"] == "rect":
            o.append('<rect x="%f" y="%f" width="%f" height="%f" fill="#e8c068"/>'
                     % (X(p["x"] - p["w"] / 2), Y(p["y"] + p["h"] / 2), p["w"] * S, p["h"] * S))
        else:
            o.append('<circle cx="%f" cy="%f" r="%f" fill="#e8c068"/>' % (X(p["x"]), Y(p["y"]), p["d"] / 2 * S))
            o.append('<circle cx="%f" cy="%f" r="%f" fill="#111"/>' % (X(p["x"]), Y(p["y"]), p["drill"] / 2 * S))
    for x, y in vias:
        o.append('<circle cx="%f" cy="%f" r="%f" fill="#e8c068"/>' % (X(x), Y(y), VIA_D / 2 * S))
        o.append('<circle cx="%f" cy="%f" r="%f" fill="#111"/>' % (X(x), Y(y), VIA_DRILL / 2 * S))
    for s in silk_top:
        o.append('<polyline points="%s" fill="none" stroke="#fff" stroke-width="%f"/>'
                 % (" ".join("%f,%f" % (X(x), Y(y)) for x, y in s), SILK_W * S))
    for x, y in silk_top_dots:
        o.append('<circle cx="%f" cy="%f" r="%f" fill="#fff"/>' % (X(x), Y(y), 0.175 * S))
    for p in parts:
        o.append('<text x="%f" y="%f" fill="#9fd3ff" font-family="Menlo,monospace" font-size="13" '
                 'text-anchor="middle" dominant-baseline="central">%s</text>' % (X(p["x"]), Y(p["y"]), p["ref"]))
    for p in pads:
        if "label" in p:
            o.append('<text x="%f" y="%f" fill="#fff" font-family="Menlo,monospace" font-size="13" '
                     'text-anchor="middle">%s</text>' % (X(p["x"]), Y(p["y"] + 1.05), p["label"]))
    o.append("</svg>")
    with open(os.path.join(OUT, "preview_top.svg"), "w") as f:
        f.write("\n".join(o))

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    errors, worst = drc()
    build_gerbers()
    build_bom_cpl()
    build_svg()
    print("board %.1f x %.1f mm, %d parts, %d pads, %d vias, %d tracks"
          % (BOARD_W, BOARD_H, len(parts), len(pads), len(vias), len(tracks)))
    print("min clearance top %.3f mm, bottom %.3f mm (rule %.2f)"
          % (worst["top"], worst["bottom"], CLEAR_MIN))
    if errors:
        print("DRC ERRORS:")
        for e in errors:
            print("  " + e)
        raise SystemExit(1)
    print("DRC OK, connectivity OK, netlist matches schematic")
