#!/usr/bin/env python3
"""
Guitar input buffer, through-hole version for hand soldering: 35.6 x 19.4 mm.

Same circuit, reference designators and netlist as ../buffer-smd and the
perfboard. Uses the parts already on hand: MCP6022-I/P (DIP-8), 1/4 W axial
resistors (7.62 mm hole pitch), ceramic disc capacitors (5.08 mm), 10 uF
radial electrolytic (2.5 mm, D5 mm).

Reuses the Gerber writer, DRC and connectivity check from ../buffer-smd.
Run:  python3 make_pcb_tht.py
"""
import os, sys, csv, math

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "buffer-smd"))
import make_pcb as m   # noqa: E402  (its module-level SMD design is replaced below)

m.NAME = "guitar_buffer_tht"
m.OUT = os.path.join(HERE, "out")
m.GERB = os.path.join(m.OUT, "gerbers")
m.BOARD_W, m.BOARD_H = 35.6, 19.4
m.THERMAL = True
SIG_W, PWR_W = 0.30, 0.50
PAD_D, PAD_DRILL = 1.6, 0.8      # component leads
WIRE_D, WIRE_DRILL = 1.8, 1.0    # wire pads

for lst in (m.pads, m.parts, m.vias, m.tracks, m.silk_top, m.silk_top_dots, m.silk_bot):
    lst.clear()

def hole(ref, pin, net, x, y, d=PAD_D, drill=PAD_DRILL, label=None):
    p = dict(ref=ref, pin=pin, net=net, shape="circle", x=x, y=y, d=d,
             drill=drill, layers=("top", "bottom"))
    if label:
        p["label"] = label
    m.pads.append(p)

def part(ref, value, kind, p1, p2, net1, net2):
    hole(ref, 1, net1, *p1)
    hole(ref, 2, net2, *p2)
    m.parts.append(dict(ref=ref, value=value, fp=kind,
                        x=(p1[0] + p2[0]) / 2, y=(p1[1] + p2[1]) / 2, rot=0))

# U1 MCP6022-I/P, DIP-8, centre (18, 10), notch up, pin 1 top-left
UX, UY = 18.0, 10.0
u1_nets = {1: "OUTA", 2: "OUTA", 3: "INP", 4: "GND",
           5: "VBIAS", 6: "NB", 7: "NB", 8: "3V3"}
def u1(pin):
    if pin <= 4:
        return UX - 3.81, UY + 3.81 - (pin - 1) * 2.54
    return UX + 3.81, UY - 3.81 + (pin - 5) * 2.54
for p in range(1, 9):
    hole("U1", p, u1_nets[p], *u1(p))
m.parts.append(dict(ref="U1", value="MCP6022-I/P", fp="DIP-8", x=UX, y=UY, rot=0))

part("C3", "100nF", "disc 5.08", (2.0, 13.81), (2.0, 8.73), "TIP", "NIN")
part("R2", "100k", "axial 7.62", (4.54, 8.73), (12.16, 8.73), "NIN", "INP")
part("R3", "2.2M", "axial 7.62", (2.0, 4.0), (9.62, 4.0), "NIN", "VBIAS")
part("R1", "1k", "axial 7.62", (14.19, 17.0), (21.81, 17.0), "OUTA", "OUT")
part("C2", "22nF", "disc 5.08", (29.43, 17.0), (29.43, 11.92), "OUT", "GND")
part("C1", "100nF", "disc 5.08", (24.35, 13.81), (24.35, 8.73), "3V3", "GND")
part("R5", "100k", "axial 7.62", (26.89, 13.81), (26.89, 6.19), "3V3", "VBIAS")
part("R4", "100k", "axial 7.62", (24.35, 4.0), (31.97, 4.0), "VBIAS", "GND")
part("C4", "10uF", "radial 2.5 D5", (18.0, 4.0), (18.0, 1.5), "VBIAS", "GND")

hole("J1", 1, "TIP", 2.0, 16.6, WIRE_D, WIRE_DRILL, "TIP")
hole("J2", 1, "GND", 5.08, 16.6, WIRE_D, WIRE_DRILL, "GND")
hole("J3", 1, "OUT", 34.0, 17.0, WIRE_D, WIRE_DRILL, "OUT")
hole("J4", 1, "3V3", 34.0, 13.81, WIRE_D, WIRE_DRILL, "3V3")
hole("J5", 1, "GND", 34.0, 10.6, WIRE_D, WIRE_DRILL, "GND")

# ------------------------------------------------------------ top tracks
def tr(net, w, *pts):
    m.tracks.append((net, w, list(pts)))

tr("TIP", SIG_W, (2.0, 16.6), (2.0, 13.81))
tr("NIN", SIG_W, (4.54, 8.73), (2.0, 8.73), (2.0, 4.0))
tr("INP", SIG_W, (12.16, 8.73), u1(3))
tr("OUTA", SIG_W, u1(2), u1(1), (14.19, 17.0))
tr("OUT", SIG_W, (21.81, 17.0), (34.0, 17.0))
tr("NB", SIG_W, u1(6), u1(7))
tr("3V3", PWR_W, u1(8), (34.0, 13.81))
tr("VBIAS", SIG_W, (9.62, 4.0), (24.35, 4.0))
tr("VBIAS", SIG_W, (21.81, 4.0), u1(5), (26.89, 6.19))
# GND: every GND lead is a plated hole into the bottom plane (thermal relief)

# ------------------------------------------------------------ silkscreen
m.GLYPHS.update({
    "C": [[(4,5),(3,6),(1,6),(0,5),(0,1),(1,0),(3,0),(4,1)]],
    "M": [[(0,0),(0,6),(2,3),(4,6),(4,0)]],
    "K": [[(0,0),(0,6)],[(4,6),(0,2)],[(1,3),(4,0)]],
    "0": [[(1,0),(0,1),(0,5),(1,6),(3,6),(4,5),(4,1),(3,0),(1,0)],[(0,1),(4,5)]],
    "2": [[(0,5),(1,6),(3,6),(4,5),(4,4),(0,0),(4,0)]],
    "6": [[(4,5),(3,6),(1,6),(0,5),(0,1),(1,0),(3,0),(4,1),(4,2),(3,3),(0,3)]],
    "+": [[(0,3),(4,3)],[(2,1),(2,5)]],
})

def text(s, cx, cy, h=1.0, vertical=False, mirror=False):
    """Stroke text centred on (cx, cy); vertical reads bottom-to-top."""
    out = []
    for stroke in m.text(s, 0.0, 0.0, h, mirror):
        if vertical:
            out.append([(cx - y, cy + x) for x, y in stroke])
        else:
            out.append([(cx + x, cy + y) for x, y in stroke])
    return out

def rect(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)]

def circle(cx, cy, r, n=48):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n))
            for i in range(n + 1)]

S = m.silk_top
# U1 outline with notch
notch = [(UX + 0.8 * math.cos(math.pi - math.pi * i / 16), 15.0 - 0.8 * math.sin(math.pi * i / 16))
         for i in range(17)]
S.append([(UX + 2.6, 15.0)] + notch[::-1] + [(UX - 2.6, 15.0), (UX - 2.6, 5.0),
                                              (UX + 2.6, 5.0), (UX + 2.6, 15.0)])
m.silk_top_dots.append((UX - 1.8, 13.81))
S += text("MCP6022", UX, UY, 0.8, vertical=True)

def axial(p1, p2, value):
    (x1, y1), (x2, y2) = p1, p2
    if y1 == y2:
        S.append(rect(min(x1, x2) + 1.3, y1 - 1.0, max(x1, x2) - 1.3, y1 + 1.0))
        S.extend(text(value, (x1 + x2) / 2, y1, 1.0))
    else:
        S.append(rect(x1 - 1.0, min(y1, y2) + 1.3, x1 + 1.0, max(y1, y2) - 1.3))
        S.extend(text(value, x1, (y1 + y2) / 2, 1.0, vertical=True))

def disc(p1, p2, value):
    (x, y1), (_, y2) = p1, p2
    S.append(rect(x - 1.25, min(y1, y2) - 1.2, x + 1.25, max(y1, y2) + 1.2))
    S.extend(text(value, x, (y1 + y2) / 2, 0.8, vertical=True))

axial((4.54, 8.73), (12.16, 8.73), "100K")
axial((2.0, 4.0), (9.62, 4.0), "2M2")
axial((14.19, 17.0), (21.81, 17.0), "1K")
axial((24.35, 4.0), (31.97, 4.0), "100K")
axial((26.89, 13.81), (26.89, 6.19), "100K")
disc((2.0, 13.81), (2.0, 8.73), "100N")
disc((24.35, 13.81), (24.35, 8.73), "100N")
disc((29.43, 17.0), (29.43, 11.92), "22N")
S.append(circle(18.0, 2.75, 2.4))
S += text("+", 19.5, 4.0, 0.8)
S += text("10U", 22.2, 1.6, 1.0)

for lbl, x, y in (("TIP", 2.0, 18.5), ("GND", 5.08, 18.5), ("OUT", 34.0, 18.6),
                  ("3V3", 34.0, 15.4), ("GND", 34.0, 9.0)):
    S += text(lbl, x, y, 0.9)
    m.silk_bot.extend(text(lbl, x, y, 0.9, mirror=True))
m.silk_bot.extend(text("GTR BUF V1", 17.8, 18.75, 0.8, mirror=True))

# ------------------------------------------------------------ outputs
def build_parts_list():
    with open(os.path.join(m.OUT, "parts_list.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Ref", "Value", "Package", "Note"])
        notes = {"C4": "polarized: + toward the + mark (VBIAS)",
                 "U1": "notch toward the board top, pin 1 at the dot"}
        for p in sorted(m.parts, key=lambda p: p["ref"]):
            w.writerow([p["ref"], p["value"], p["fp"], notes.get(p["ref"], "")])

if __name__ == "__main__":
    os.makedirs(m.OUT, exist_ok=True)
    errors, worst = m.drc()
    m.build_gerbers()
    m.build_svg()
    os.replace(os.path.join(m.OUT, "preview_top.svg"), os.path.join(m.OUT, "preview_top.svg"))
    build_parts_list()
    print("board %.1f x %.1f mm, %d parts, %d holes, %d tracks"
          % (m.BOARD_W, m.BOARD_H, len(m.parts), len(m.pads), len(m.tracks)))
    print("min clearance top %.3f mm, bottom %.3f mm (rule %.2f)"
          % (worst["top"], worst["bottom"], m.CLEAR_MIN))
    if errors:
        print("DRC ERRORS:")
        for e in errors:
            print("  " + e)
        raise SystemExit(1)
    print("DRC OK, connectivity OK, netlist matches schematic")
