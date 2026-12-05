#!/usr/bin/env python3
"""
Perfboard (pad-per-hole pertinax) templates for the guitar input buffer.

Holes are (column, row): column 1 = left, row 1 = top, seen from the
component side, 2.54 mm pitch. Wires run on the solder side along one row or
column; every hole a wire passes is soldered to it. A part may straddle a
wire (its leads on either side, its body above it).

Layouts:
  compact   9 x 9 holes (22.9 mm square), standing resistors, J2/J1 terminals
  strip     20 x 80 mm strip board (6 x 28 holes, labels a-f / 1-28 as
            printed on it); uses 17 of the 28 rows, J1 and J2 at opposite ends
  mini     12 x 13 holes (~30 x 33 mm), standing resistors, J2/J1 screw
            terminals (5.08 mm) on the bottom edge like the user's drawing
  standard  19 x 12 holes (~48 x 30 mm), resistors lying flat, wire pads

For each layout the script checks: no hole used by two nets or two leads,
every net in one piece, netlist identical to the schematic. Then it writes
<layout>_top.svg (component side) and <layout>_bottom.svg (solder side,
mirrored).  Run:  python3 make_perfboard.py
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))

LAYOUTS = {
    # Smallest: 9 x 9 holes (22.9 x 22.9 mm). Same terminal order as the
    # user's drawing (J2 GPIO34/GTIP/Sleeve, J1 GND/VCC on the bottom edge);
    # the 5.08 mm terminals overhang the board edge by ~1.3 mm on each side.
    # For two-lead parts the first listed hole carries the body (standing
    # resistor body, '+' of the elko).
    "compact": dict(
        cols=9, rows=9, bodies=True,
        parts={
            "U1": ("MCP6002", "dip", [(1, (4, 1), "OUTA"), (2, (4, 2), "OUTA"), (3, (4, 3), "INP"),
                                      (4, (4, 4), "GND"), (5, (7, 4), "VBIAS"), (6, (7, 3), "NB"),
                                      (7, (7, 2), "NB"), (8, (7, 1), "3V3")]),
            "R1": ("1k", "res_up", [(2, (2, 1), "OUT"), (1, (3, 1), "OUTA")]),
            "R2": ("100k", "res_up", [(2, (3, 3), "INP"), (1, (3, 4), "NIN")]),
            "R3": ("2.2M", "res_up", [(1, (3, 5), "NIN"), (2, (5, 5), "VBIAS")]),
            "R4": ("100k", "res_up", [(2, (8, 6), "GND"), (1, (7, 6), "VBIAS")]),
            "R5": ("100k", "res_up", [(1, (9, 5), "3V3"), (2, (7, 5), "VBIAS")]),
            "C1": ("100nF", "disc", [(1, (8, 1), "3V3"), (2, (8, 3), "GND")]),
            "C2": ("22nF", "disc", [(1, (1, 7), "OUT"), (2, (3, 7), "GND")]),
            "C3": ("100nF", "disc", [(1, (2, 6), "TIP"), (2, (2, 4), "NIN")]),
            "C4": ("10µF", "elko", [(1, (6, 6), "VBIAS"), (2, (5, 6), "GND")]),
        },
        pads={
            "OUT": ((1, 9), "OUT", "GPIO34"),
            "TIP": ((3, 9), "TIP", "GTIP"),
            "SLV": ((5, 9), "GND", "Sleeve"),
            "GND": ((7, 9), "GND", "GND"),
            "3V3": ((9, 9), "3V3", "VCC"),
        },
        terminals=[("J2", ["OUT", "TIP", "SLV"]), ("J1", ["GND", "3V3"])],
        wires=[
            ("OUTA",  (3, 1), (4, 1)),
            ("OUTA",  (4, 1), (4, 2)),
            ("OUT",   (2, 1), (1, 1)),
            ("OUT",   (1, 1), (1, 9)),
            ("INP",   (3, 3), (4, 3)),
            ("NIN",   (2, 4), (3, 4)),
            ("NIN",   (3, 4), (3, 5)),
            ("TIP",   (3, 9), (3, 8)),
            ("TIP",   (3, 8), (2, 8)),
            ("TIP",   (2, 8), (2, 6)),
            ("NB",    (7, 2), (7, 3)),
            ("3V3",   (7, 1), (9, 1)),
            ("3V3",   (9, 1), (9, 9)),
            ("VBIAS", (5, 5), (7, 5)),
            ("VBIAS", (7, 4), (7, 6)),
            ("VBIAS", (6, 6), (7, 6)),
            ("GND",   (4, 4), (4, 8)),
            ("GND",   (3, 7), (4, 7)),
            ("GND",   (4, 6), (5, 6)),
            ("GND",   (4, 8), (5, 8)),
            ("GND",   (5, 8), (5, 9)),
            ("GND",   (5, 9), (7, 9)),
            ("GND",   (7, 9), (8, 9)),
            ("GND",   (8, 9), (8, 3)),
        ],
    ),
    # 20 x 80 mm strip board: 6 x 28 holes, columns f..a and rows 28..1 as
    # printed on the board (photo orientation: 'a' next to the row numbers,
    # row 28 at the top). Uses rows 28..12; J1 (GND/VCC) faces out of the
    # row-28 end, J2 (GPIO34/GTIP/Sleeve) faces toward row 1. The 3-way J2
    # spans the full 15.2 mm, the board is 20 mm wide, so nothing overhangs.
    "strip": dict(
        cols=6, rows=28, bodies=True,
        board_mm=(20.0, 80.0),
        col_labels=list("fedcba"), row_labels=[str(29 - r) for r in range(1, 29)],
        parts={
            "U1": ("MCP6002", "dip", [(1, (2, 4), "OUTA"), (2, (2, 5), "OUTA"), (3, (2, 6), "INP"),
                                      (4, (2, 7), "GND"), (5, (5, 7), "VBIAS"), (6, (5, 6), "NB"),
                                      (7, (5, 5), "NB"), (8, (5, 4), "3V3")]),
            "R1": ("1k", "res_up", [(1, (1, 8), "OUTA"), (2, (1, 9), "OUT")]),
            "R2": ("100k", "res_up", [(2, (3, 8), "INP"), (1, (3, 10), "NIN")]),
            "R3": ("2.2M", "res_up", [(2, (5, 12), "VBIAS"), (1, (3, 12), "NIN")]),
            "R4": ("100k", "res_up", [(1, (5, 8), "VBIAS"), (2, (4, 8), "GND")]),
            "R5": ("100k", "res_up", [(1, (6, 9), "3V3"), (2, (5, 9), "VBIAS")]),
            "C1": ("100nF", "disc", [(1, (6, 3), "3V3"), (2, (4, 3), "GND")]),
            "C2": ("22nF", "disc", [(1, (2, 12), "OUT"), (2, (2, 10), "GND")]),
            "C3": ("100nF", "disc", [(1, (3, 15), "TIP"), (2, (3, 13), "NIN")]),
            "C4": ("10µF", "elko", [(1, (5, 10), "VBIAS"), (2, (4, 10), "GND")]),
        },
        pads={
            "GND": ((4, 1), "GND", "GND"),
            "3V3": ((6, 1), "3V3", "VCC"),
            "OUT": ((1, 17), "OUT", "GPIO34"),
            "TIP": ((3, 17), "TIP", "GTIP"),
            "SLV": ((5, 17), "GND", "Sleeve"),
        },
        # optional third item: "up" = wire entry toward row 0 (default: toward the last row)
        terminals=[("J1", ["GND", "3V3"], "up"), ("J2", ["OUT", "TIP", "SLV"])],
        wires=[
            ("GND",   (4, 1),  (4, 17)),
            ("GND",   (4, 17), (5, 17)),
            ("GND",   (2, 7),  (2, 10)),
            ("GND",   (2, 9),  (4, 9)),
            ("3V3",   (6, 1),  (6, 9)),
            ("3V3",   (5, 4),  (6, 4)),
            ("OUTA",  (2, 4),  (2, 5)),
            ("OUTA",  (2, 5),  (1, 5)),
            ("OUTA",  (1, 5),  (1, 8)),
            ("OUT",   (1, 9),  (1, 17)),
            ("OUT",   (1, 12), (2, 12)),
            ("INP",   (2, 6),  (3, 6)),
            ("INP",   (3, 6),  (3, 8)),
            ("NIN",   (3, 10), (3, 13)),
            ("TIP",   (3, 15), (3, 17)),
            ("NB",    (5, 5),  (5, 6)),
            ("VBIAS", (5, 7),  (5, 12)),
        ],
    ),
    # Recommended: guitar on a 2-way terminal (left), ESP32 on a 3-way
    # terminal (right). Input and output sit on opposite sides of the board.
    "optimum": dict(
        cols=12, rows=13,
        parts={
            "U1": ("MCP6022", "dip", [(1, (3, 2), "OUTA"), (2, (3, 3), "OUTA"), (3, (3, 4), "INP"),
                                      (4, (3, 5), "GND"), (5, (6, 5), "VBIAS"), (6, (6, 4), "NB"),
                                      (7, (6, 3), "NB"), (8, (6, 2), "3V3")]),
            "R1": ("1k", "res_up", [(1, (3, 1), "OUTA"), (2, (4, 1), "OUT")]),
            "R2": ("100k", "res_up", [(1, (2, 5), "NIN"), (2, (2, 4), "INP")]),
            "R3": ("2.2M", "res_up", [(1, (2, 6), "NIN"), (2, (4, 6), "VBIAS")]),
            "R4": ("100k", "res_up", [(1, (6, 7), "VBIAS"), (2, (7, 7), "GND")]),
            "R5": ("100k", "res_up", [(1, (8, 8), "3V3"), (2, (6, 8), "VBIAS")]),
            "C1": ("100nF", "disc", [(1, (7, 2), "3V3"), (2, (7, 4), "GND")]),
            "C2": ("22nF", "disc", [(1, (10, 10), "OUT"), (2, (8, 10), "GND")]),
            "C3": ("100nF", "disc", [(1, (2, 9), "TIP"), (2, (2, 7), "NIN")]),
            "C4": ("10µF", "elko", [(1, (6, 9), "VBIAS"), (2, (7, 9), "GND")]),
        },
        pads={
            "TIP": ((2, 12), "TIP", "GTIP"),
            "SLV": ((4, 12), "GND", "Sleeve"),
            "GND": ((7, 12), "GND", "GND"),
            "3V3": ((9, 12), "3V3", "3V3"),
            "OUT": ((11, 12), "OUT", "GPIO34"),
        },
        terminals=[("J1", ["TIP", "SLV"]), ("J2", ["GND", "3V3", "OUT"])],
        wires=[
            ("OUT",   (4, 1),  (11, 1)),
            ("OUT",   (11, 1), (11, 12)),
            ("OUT",   (10, 10), (11, 10)),
            ("OUTA",  (3, 1),  (3, 3)),
            ("INP",   (2, 4),  (3, 4)),
            ("NIN",   (2, 5),  (2, 7)),
            ("TIP",   (2, 9),  (2, 12)),
            ("NB",    (6, 3),  (6, 4)),
            ("3V3",   (6, 2),  (9, 2)),
            ("3V3",   (9, 2),  (9, 12)),
            ("3V3",   (8, 8),  (9, 8)),
            ("VBIAS", (4, 6),  (6, 6)),
            ("VBIAS", (6, 5),  (6, 9)),
            ("GND",   (3, 5),  (3, 10)),
            ("GND",   (3, 10), (8, 10)),
            ("GND",   (4, 10), (4, 12)),
            ("GND",   (7, 4),  (7, 12)),
        ],
    ),
    "mini": dict(
        cols=12, rows=13,
        parts={
            # ref: (value, kind, [(pin, hole, net), ...])
            "U1": ("MCP6022", "dip", [(1, (5, 2), "OUTA"), (2, (5, 3), "OUTA"), (3, (5, 4), "INP"),
                                      (4, (5, 5), "GND"), (5, (8, 5), "VBIAS"), (6, (8, 4), "NB"),
                                      (7, (8, 3), "NB"), (8, (8, 2), "3V3")]),
            "R1": ("1k", "res_up", [(1, (5, 1), "OUTA"), (2, (4, 1), "OUT")]),
            "R2": ("100k", "res_up", [(1, (4, 5), "NIN"), (2, (4, 4), "INP")]),
            "R3": ("2.2M", "res_up", [(1, (4, 6), "NIN"), (2, (6, 6), "VBIAS")]),
            "R4": ("100k", "res_up", [(1, (8, 7), "VBIAS"), (2, (9, 7), "GND")]),
            "R5": ("100k", "res_up", [(1, (10, 8), "3V3"), (2, (8, 8), "VBIAS")]),
            "C1": ("100nF", "disc", [(1, (9, 2), "3V3"), (2, (9, 4), "GND")]),
            "C2": ("22nF", "disc", [(1, (3, 10), "OUT"), (2, (5, 10), "GND")]),
            "C3": ("100nF", "disc", [(1, (4, 9), "TIP"), (2, (4, 7), "NIN")]),
            "C4": ("10µF", "elko", [(1, (8, 9), "VBIAS"), (2, (9, 9), "GND")]),
        },
        pads={  # name: (hole, net, description)
            "OUT": ((2, 12), "OUT", "GPIO34"),
            "TIP": ((4, 12), "TIP", "GTIP"),
            "SLV": ((6, 12), "GND", "Sleeve"),
            "GND": ((9, 12), "GND", "GND"),
            "3V3": ((11, 12), "3V3", "VCC"),
        },
        terminals=[("J2", ["OUT", "TIP", "SLV"]), ("J1", ["GND", "3V3"])],
        wires=[
            ("OUT",   (4, 1),  (2, 1)),
            ("OUT",   (2, 1),  (2, 12)),
            ("OUT",   (2, 10), (3, 10)),
            ("OUTA",  (5, 1),  (5, 3)),
            ("INP",   (4, 4),  (5, 4)),
            ("NIN",   (4, 5),  (4, 7)),
            ("TIP",   (4, 9),  (4, 12)),
            ("NB",    (8, 3),  (8, 4)),
            ("3V3",   (8, 2),  (11, 2)),
            ("3V3",   (11, 2), (11, 12)),
            ("3V3",   (10, 8), (11, 8)),
            ("VBIAS", (6, 6),  (8, 6)),
            ("VBIAS", (8, 5),  (8, 9)),
            ("GND",   (5, 5),  (5, 10)),
            ("GND",   (5, 10), (9, 10)),
            ("GND",   (6, 10), (6, 12)),
            ("GND",   (9, 4),  (9, 12)),
        ],
    ),
    "standard": dict(
        cols=19, rows=12,
        parts={
            "U1": ("MCP6022", "dip", [(1, (8, 5), "OUTA"), (2, (8, 6), "OUTA"), (3, (8, 7), "INP"),
                                      (4, (8, 8), "GND"), (5, (11, 8), "VBIAS"), (6, (11, 7), "NB"),
                                      (7, (11, 6), "NB"), (8, (11, 5), "3V3")]),
            "R1": ("1k", "res", [(1, (8, 3), "OUTA"), (2, (12, 3), "OUT")]),
            "R2": ("100k", "res", [(1, (3, 7), "NIN"), (2, (7, 7), "INP")]),
            "R3": ("2.2M", "res", [(1, (1, 10), "NIN"), (2, (5, 10), "VBIAS")]),
            "R4": ("100k", "res", [(1, (14, 11), "VBIAS"), (2, (18, 11), "GND")]),
            "R5": ("100k", "res", [(1, (14, 5), "3V3"), (2, (14, 9), "VBIAS")]),
            "C1": ("100nF", "disc", [(1, (13, 5), "3V3"), (2, (13, 7), "GND")]),
            "C2": ("22nF", "disc", [(1, (16, 3), "OUT"), (2, (16, 1), "GND")]),
            "C3": ("100nF", "disc", [(1, (1, 4), "TIP"), (2, (1, 6), "NIN")]),
            "C4": ("10µF", "elko", [(1, (12, 10), "VBIAS"), (2, (12, 11), "GND")]),
        },
        pads={
            "TIP": ((1, 2), "TIP", "TIP"),
            "SLV": ((1, 12), "GND", "SLV"),
            "OUT": ((18, 3), "OUT", "OUT"),
            "3V3": ((18, 5), "3V3", "3V3"),
            "GND": ((19, 4), "GND", "GND"),
        },
        terminals=[],
        wires=[
            ("TIP", (1, 2), (1, 4)), ("NIN", (1, 6), (1, 10)), ("NIN", (1, 7), (3, 7)),
            ("INP", (7, 7), (8, 7)), ("OUTA", (8, 3), (8, 6)), ("NB", (11, 6), (11, 7)),
            ("OUT", (12, 3), (18, 3)), ("3V3", (11, 5), (18, 5)),
            ("VBIAS", (5, 10), (14, 10)), ("VBIAS", (11, 8), (11, 10)), ("VBIAS", (14, 9), (14, 11)),
            ("GND", (1, 12), (19, 12)), ("GND", (19, 1), (19, 12)), ("GND", (16, 1), (19, 1)),
            ("GND", (13, 7), (19, 7)), ("GND", (8, 8), (4, 8)), ("GND", (4, 8), (4, 12)),
            ("GND", (12, 11), (12, 12)), ("GND", (18, 11), (18, 12)),
        ],
    ),
}

EXPECTED = {
    "TIP": {"C3.1", "TIP"}, "NIN": {"C3.2", "R2.1", "R3.1"}, "INP": {"R2.2", "U1.3"},
    "OUTA": {"U1.1", "U1.2", "R1.1"}, "OUT": {"R1.2", "C2.1", "OUT"},
    "NB": {"U1.6", "U1.7"}, "VBIAS": {"R3.2", "U1.5", "R5.2", "R4.1", "C4.1"},
    "3V3": {"U1.8", "R5.1", "C1.1", "3V3"},
    "GND": {"U1.4", "C2.2", "C1.2", "R4.2", "C4.2", "SLV", "GND"},
}

COLOR = {"GND": "#222222", "3V3": "#d63a3a", "VBIAS": "#8a5cd6", "OUT": "#1f9d55",
         "OUTA": "#2f7fd6", "INP": "#2f7fd6", "NIN": "#2f7fd6", "TIP": "#e07b1a", "NB": "#8a5cd6"}
NET_TR = {"GND": "GND", "3V3": "3.3V", "VBIAS": "VBIAS 1.65V", "OUT": "GPIO34 çıkışı",
          "OUTA": "Ses sinyali", "TIP": "Gitar girişi"}

def hole_name(L, h):
    """Hole as printed on the board (e.g. 'c28') when the layout has labels, else 'col,row'."""
    if "col_labels" in L:
        return L["col_labels"][h[0] - 1] + L["row_labels"][h[1] - 1]
    return "%d,%d" % h

def holes_of(a, b):
    (c1, r1), (c2, r2) = a, b
    assert c1 == c2 or r1 == r2, (a, b)
    if c1 == c2:
        return [(c1, r) for r in range(min(r1, r2), max(r1, r2) + 1)]
    return [(c, r1) for c in range(min(c1, c2), max(c1, c2) + 1)]

def check(L):
    hole_net, leads, errors = {}, {}, []
    def claim(h, net, what):
        if not (1 <= h[0] <= L["cols"] and 1 <= h[1] <= L["rows"]):
            errors.append("%s outside board at %s" % (what, h))
        if h in hole_net and hole_net[h] != net:
            errors.append("hole %s: %s vs %s (%s)" % (h, hole_net[h], net, what))
        hole_net[h] = net
    for ref, (_, _, pins) in L["parts"].items():
        for pin, h, net in pins:
            name = "%s.%d" % (ref, pin)
            if h in leads:
                errors.append("two leads in hole %s: %s, %s" % (h, leads[h], name))
            leads[h] = name
            claim(h, net, name)
    for name, (h, net, _) in L["pads"].items():
        if h in leads:
            errors.append("pad %s shares hole with %s" % (name, leads[h]))
        leads[h] = name
        claim(h, net, name)
    for net, a, b in L["wires"]:
        for h in holes_of(a, b):
            claim(h, net, "wire %s" % net)
    parent = {}
    def find(x):
        parent.setdefault(x, x)
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    for net, a, b in L["wires"]:
        hs = holes_of(a, b)
        for h in hs[1:]:
            parent[find(h)] = find(hs[0])
    for net in set(hole_net.values()):
        roots = {find(h) for h, n in hole_net.items() if n == net and h in leads}
        if len(roots) != 1:
            errors.append("net %s is split into %d pieces" % (net, len(roots)))
    actual = {}
    for h, name in leads.items():
        actual.setdefault(hole_net[h], set()).add(name)
    if actual != EXPECTED:
        errors.append("netlist mismatch: %s" % {k: (actual.get(k), EXPECTED.get(k))
                      for k in set(actual) | set(EXPECTED) if actual.get(k) != EXPECTED.get(k)})
    return errors

def footprints(L):
    """Top-side body outlines in hole units (1 = 2.54 mm), as membership tests.
    Sizes: 1/4 W resistor 2.3 mm dia, ceramic disc 5 x 2.5 mm, elko 5 mm dia,
    DIP-8 body 9.8 x 6.35 mm plus legs, 5.08 mm screw terminal 7.4 mm deep."""
    shapes = []
    def rect(name, x0, x1, y0, y1):
        shapes.append((name, (x0, x1, y0, y1), lambda x, y: x0 < x < x1 and y0 < y < y1))
    def circle(name, cx, cy, r):
        shapes.append((name, (cx - r, cx + r, cy - r, cy + r),
                       lambda x, y: (x - cx) ** 2 + (y - cy) ** 2 < r * r))
    for ref, (_, kind, pins) in L["parts"].items():
        hs = [h for _, h, _ in pins]
        if kind == "dip":
            p = {pin: h for pin, h, _ in pins}
            rect(ref, p[1][0] - 0.2, p[8][0] + 0.2, p[1][1] - 0.43, p[4][1] + 0.43)
        elif kind == "res_up":
            circle(ref, hs[0][0], hs[0][1], 0.46)
        elif kind == "elko":
            circle(ref, (hs[0][0] + hs[1][0]) / 2, (hs[0][1] + hs[1][1]) / 2, 0.99)
        elif kind == "disc":
            (c1, r1), (c2, r2) = hs
            cx, cy = (c1 + c2) / 2, (r1 + r2) / 2
            if r1 == r2:
                rect(ref, cx - 0.99, cx + 0.99, cy - 0.5, cy + 0.5)
            else:
                rect(ref, cx - 0.5, cx + 0.5, cy - 0.99, cy + 0.99)
    for ref, names, *_ in L["terminals"]:
        hs = [L["pads"][n][0] for n in names]
        rect(ref, hs[0][0] - 1, hs[-1][0] + 1, hs[0][1] - 1.45, hs[0][1] + 1.45)
    return shapes

def body_errors(L):
    errors, shapes, step = [], footprints(L), 0.02
    # a lead or pad may not sit in a hole covered by another part's body
    owner = {h: ref for ref, (_, _, pins) in L["parts"].items() for _, h, _ in pins}
    for ref, names, *_ in L["terminals"]:
        owner.update({L["pads"][n][0]: ref for n in names})
    for name in L["pads"]:
        owner.setdefault(L["pads"][name][0], name)
    for h, ref in owner.items():
        for na, _, fa in shapes:
            if na != ref and fa(*h):
                errors.append("%s lead in hole %s is under the body of %s" % (ref, hole_name(L, h), na))
    for i, (na, ba, fa) in enumerate(shapes):
        if not na.startswith("J"):
            x0, x1, y0, y1 = ba
            if x0 < 0.5 or y0 < 0.5 or x1 > L["cols"] + 0.5 or y1 > L["rows"] + 0.5:
                errors.append("%s body sticks out of the board" % na)
        for nb, bb, fb in shapes[i + 1:]:
            x0, x1 = max(ba[0], bb[0]), min(ba[1], bb[1])
            y0, y1 = max(ba[2], bb[2]), min(ba[3], bb[3])
            hit = False
            y = y0
            while y < y1 and not hit:
                x = x0
                while x < x1 and not hit:
                    hit = fa(x, y) and fb(x, y)
                    x += step
                y += step
            if hit:
                errors.append("bodies overlap: %s and %s" % (na, nb))
    return errors

P, M = 40, 46   # px per pitch, margin

def svg(L, bottom):
    cols, rows = L["cols"], L["rows"]
    table_w = 0 if bottom else 230
    W, H = (cols + 1) * P + 2 * M + table_w, (rows + 1) * P + 2 * M + 80
    def X(c):
        return M + (cols + 1 - c if bottom else c) * P
    def Y(r):
        return M + r * P
    board = L.get("board_mm")
    pad_fill, axis_fill = "#d88a3c", "#555"
    if board:   # draw the real board outline (mm to scale), shifted down so it clears the title
        k = P / 2.54
        bw, bh = board[0] * k, board[1] * k
        bcx, bcy = M + (cols + 1) / 2 * P, M + (rows + 1) / 2 * P
        dy = 40 - (bcy - bh / 2)
        W = max(W, bcx + bw / 2 + 24 + table_w, 2 * M + 400)
        H = int(bcy + bh / 2 + dy + 110)
        pad_fill, axis_fill = "#cfd4da", "#e6f2ea"
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" '
         'font-family="Menlo,Consolas,monospace">' % (W, H, W, H),
         '<rect width="100%" height="100%" fill="#ffffff"/>']
    if not board:
        o.append('<rect x="%d" y="%d" width="%d" height="%d" rx="6" fill="#c9a26b"/>'
                 % (M + P // 2, M + P // 2, cols * P, rows * P))
    title = "LEHİM TARAFI (alttan, ayna görüntüsü)" if bottom else "PARÇA TARAFI (üstten)"
    o.append('<text x="%d" y="24" font-size="17" font-weight="bold" fill="#222">%s</text>' % (M, title))
    if board:
        o.append('<g transform="translate(0,%.1f)">' % dy)
        o.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" rx="5" fill="#1d7a45"/>'
                 % (bcx - bw / 2, bcy - bh / 2, bw, bh))
        for sy in (-1, 1):   # 2 mm mounting holes 2 mm from the corners, 4 oval pads per end
            for sx in (-1, 1):
                o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#ffffff" stroke="#145c33"/>'
                         % (bcx + sx * (bw / 2 - 2 * k), bcy + sy * (bh / 2 - 2 * k), k))
            for i in range(4):
                o.append('<ellipse cx="%.1f" cy="%.1f" rx="%.1f" ry="%.1f" fill="#cfd4da"/>'
                         % (bcx + (i - 1.5) * P, bcy + sy * (bh / 2 - 2.1 * k), 0.9 * k, 1.3 * k))
        o.append('<text x="%.1f" y="%.1f" font-size="12" fill="#222" text-anchor="middle">'
                 'kart %g × %g mm</text>' % (bcx, bcy + bh / 2 + 18, board[0], board[1]))
    col_name = L.get("col_labels") or [str(c) for c in range(1, cols + 1)]
    row_name = L.get("row_labels") or [str(r) for r in range(1, rows + 1)]
    for c in range(1, cols + 1):
        for y in (M + P // 2 - 6, M + (rows + 1) * P - P // 2 + 18):
            o.append('<text x="%d" y="%d" font-size="11" fill="%s" text-anchor="middle">%s</text>'
                     % (X(c), y, axis_fill, col_name[c - 1]))
    for r in range(1, rows + 1):
        for x in (M + P // 2 - 14, M + (cols + 1) * P - P // 2 + 14):
            o.append('<text x="%d" y="%d" font-size="11" fill="%s" text-anchor="middle" '
                     'dominant-baseline="central">%s</text>' % (x, Y(r), axis_fill, row_name[r - 1]))
    for c in range(1, cols + 1):
        for r in range(1, rows + 1):
            o.append('<circle cx="%d" cy="%d" r="8" fill="%s"/><circle cx="%d" cy="%d" r="3" fill="#fff"/>'
                     % (X(c), Y(r), pad_fill, X(c), Y(r)))
    # terminal block bodies (top view), drawn under everything else
    if not bottom:
        for ref, names, *facing in L["terminals"]:
            up = facing == ["up"]
            hs = [L["pads"][n][0] for n in names]
            x0, x1 = X(hs[0][0]) - P + 3, X(hs[-1][0]) + P - 3
            o.append('<rect x="%d" y="%d" width="%d" height="%d" rx="5" fill="#2f8a5f" stroke="#1b5e3d" '
                     'stroke-width="2" opacity="0.9"/>'
                     % (x0, Y(hs[0][1]) - (1.15 if up else 0.75) * P, x1 - x0, 1.9 * P))
            o.append('<text x="%d" y="%d" font-size="13" font-weight="bold" fill="#fff" '
                     'text-anchor="middle">%s</text>'
                     % ((x0 + x1) / 2, Y(hs[0][1]) + (-0.7 if up else 0.95) * P, ref))
    # wires
    for net, a, b in L["wires"]:
        o.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="%d" '
                 'stroke-linecap="round" opacity="%s" %s/>'
                 % (X(a[0]), Y(a[1]), X(b[0]), Y(b[1]), COLOR[net], 7 if bottom else 5,
                    "1" if bottom else "0.5", "" if bottom else 'stroke-dasharray="8 6"'))
        if bottom:
            for h in holes_of(a, b):
                o.append('<circle cx="%d" cy="%d" r="5.5" fill="#bfbfbf" stroke="#666"/>' % (X(h[0]), Y(h[1])))
    # parts
    for ref, (value, kind, pins) in L["parts"].items():
        if bottom:
            for _, h, _ in pins:
                o.append('<circle cx="%d" cy="%d" r="4" fill="#000"/>' % (X(h[0]), Y(h[1])))
            continue
        hs = [h for _, h, _ in pins]
        if kind == "dip":
            p = {pin: h for pin, h, _ in pins}
            x0, x1 = X(p[1][0]) + 9, X(p[8][0]) - 9
            y0, y1 = Y(p[1][1]) - 18, Y(p[4][1]) + 18
            o.append('<rect x="%d" y="%d" width="%d" height="%d" rx="3" fill="#2b2b2b"/>' % (x0, y0, x1 - x0, y1 - y0))
            o.append('<path d="M%d %d a9 9 0 0 0 18 0" fill="#c9a26b"/>' % ((x0 + x1) / 2 - 9, y0))
            o.append('<circle cx="%d" cy="%d" r="4" fill="#fff"/>' % (x0 + 9, Y(p[1][1])))
            o.append('<text x="%d" y="%d" font-size="14" font-weight="bold" fill="#fff" text-anchor="middle" '
                     'dominant-baseline="central">U1</text>' % ((x0 + x1) / 2, (y0 + y1) / 2))
            for pin, h, _ in pins:
                o.append('<circle cx="%d" cy="%d" r="7" fill="#d0d0d0" stroke="#555"/>' % (X(h[0]), Y(h[1])))
                o.append('<text x="%d" y="%d" font-size="10" font-weight="bold" fill="#000" text-anchor="middle" '
                         'dominant-baseline="central">%d</text>' % (X(h[0]), Y(h[1]), pin))
            continue
        (c1, r1), (c2, r2) = hs
        x1, y1, x2, y2 = X(c1), Y(r1), X(c2), Y(r2)
        cx, cy = (x1 + x2) / 2, (y1 + y2) / 2
        horiz = r1 == r2
        if kind == "res":
            o.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#888" stroke-width="2"/>' % (x1, y1, x2, y2))
            Ln = abs(x2 - x1 if horiz else y2 - y1) - 30
            w, h = (Ln, 18) if horiz else (18, Ln)
            o.append('<rect x="%d" y="%d" width="%d" height="%d" rx="7" fill="#e8d3a6" stroke="#8a6d3b"/>'
                     % (cx - w / 2, cy - h / 2, w, h))
            tx, ty = cx, cy
        elif kind == "res_up":   # standing: body over pin 1, pin 2 lead bent over
            o.append('<path d="M%d %d Q%d %d %d %d" fill="none" stroke="#888" stroke-width="2.5"/>'
                     % (x1, y1, cx + (y2 - y1) * 0.25, cy - (x2 - x1) * 0.25 - 6, x2, y2))
            o.append('<circle cx="%d" cy="%d" r="13" fill="#e8d3a6" stroke="#8a6d3b" stroke-width="1.5"/>' % (x1, y1))
            o.append('<circle cx="%d" cy="%d" r="4" fill="#555"/>' % (x2, y2))
            tx, ty = x1, y1
        elif kind == "disc":
            o.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#888" stroke-width="2"/>' % (x1, y1, x2, y2))
            o.append('<ellipse cx="%d" cy="%d" rx="%d" ry="%d" fill="#e9a23b" stroke="#9b6316"/>'
                     % (cx, cy, 34 if horiz else 13, 13 if horiz else 34))
            for h in hs:
                o.append('<circle cx="%d" cy="%d" r="4" fill="#555"/>' % (X(h[0]), Y(h[1])))
            tx, ty = cx, cy
        else:  # elko
            o.append('<circle cx="%d" cy="%d" r="%d" fill="#3b5d8f" stroke="#1d2f4a" opacity="0.92"/>' % (cx, cy, P * 0.95))
            o.append('<text x="%d" y="%d" font-size="16" font-weight="bold" fill="#fff" text-anchor="middle" '
                     'dominant-baseline="central">+</text>' % (x1 + (x1 - x2) * 0.45, y1 - 14))
            for h in hs:
                o.append('<circle cx="%d" cy="%d" r="4" fill="#ddd"/>' % (X(h[0]), Y(h[1])))
            tx, ty = cx, cy + 12
        o.append('<text x="%d" y="%d" font-size="11" font-weight="bold" fill="#000" text-anchor="middle" '
                 'dominant-baseline="central" stroke="#fff" stroke-width="3" paint-order="stroke">%s</text>'
                 % (tx, ty, ref))
    for name, (h, net, desc) in L["pads"].items():
        o.append('<circle cx="%d" cy="%d" r="10" fill="%s" stroke="%s" stroke-width="3"/>'
                 % (X(h[0]), Y(h[1]), "#cfd6dc" if L["terminals"] and not bottom else "none", COLOR[net]))
        o.append('<text x="%d" y="%d" font-size="11" font-weight="bold" fill="%s" text-anchor="middle" '
                 'stroke="#fff" stroke-width="3" paint-order="stroke">%s</text>'
                 % (X(h[0]), Y(h[1]) - 15, COLOR[net], desc))
    # value table
    if not bottom:
        tx0, ty0 = M + (cols + 1) * P + 24, M + P // 2 + 6
        if board:
            tx0 = max(tx0, bcx + bw / 2 + 20)
        o.append('<text x="%d" y="%d" font-size="13" font-weight="bold" fill="#222">Parça  Değer   Delikler</text>' % (tx0, ty0))
        for i, (ref, (value, kind, pins)) in enumerate(sorted(L["parts"].items())):
            holes = (" ".join(hole_name(L, h) for _, h, _ in pins) if kind != "dip"
                     else "pin1 = " + hole_name(L, pins[0][1]))
            o.append('<text x="%d" y="%d" font-size="12" fill="#222">%-5s  %-6s  %s</text>'
                     % (tx0, ty0 + 22 * (i + 1), ref, value, holes))
    # legend
    ly, x = M + (rows + 1) * P + 30, M
    if board:
        ly = bcy + bh / 2 + 44
    for net in ("GND", "3V3", "VBIAS", "OUT", "OUTA", "TIP"):
        wtxt = 28 + len(NET_TR[net]) * 7.5 + 18
        if x + wtxt > W - 10:
            x, ly = M, ly + 22
        o.append('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="%s" stroke-width="5"/>' % (x, ly, x + 22, ly, COLOR[net]))
        o.append('<text x="%d" y="%d" font-size="12" fill="#222" dominant-baseline="central">%s</text>'
                 % (x + 28, ly, NET_TR[net]))
        x += wtxt
    note = ("Kesikli çizgiler alttaki tellerdir." if not bottom else
            "Gri: telin lehimlendiği delik. Siyah: parça bacağı.")
    o.append('<text x="%d" y="%d" font-size="12" fill="#444">%s</text>' % (M, ly + 24, note))
    if board:
        o.append("</g>")
    o.append("</svg>")
    return "\n".join(o)

if __name__ == "__main__":
    failed = False
    for name, L in LAYOUTS.items():
        errors = check(L) + (body_errors(L) if L.get("bodies") else [])
        if errors:
            failed = True
            print("%s: ERRORS\n  %s" % (name, "\n  ".join(errors)))
            continue
        for bottom, suffix in ((False, "top"), (True, "bottom")):
            with open(os.path.join(HERE, "%s_%s.svg" % (name, suffix)), "w") as f:
                f.write(svg(L, bottom))
        print("%s: OK (%d x %d holes, no hole conflicts, nets connected, netlist matches)"
              % (name, L["cols"], L["rows"]))
    raise SystemExit(1 if failed else 0)
