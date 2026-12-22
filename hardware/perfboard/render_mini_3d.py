#!/usr/bin/env python3
"""Create a lightweight isometric assembly view for the mini perfboard."""
from pathlib import Path

OUT = Path(__file__).with_name("mini_3d.svg")

def p(col, row):
    return (600 + (col - 1) * 38 - (row - 1) * 38,
            140 + (col - 1) * 17 + (row - 1) * 17)

def pt(c, r):
    x, y = p(c, r)
    return f"{x:.1f},{y:.1f}"

def line(a, b, color="#777", width=4):
    return f'<line x1="{a[0]:.1f}" y1="{a[1]:.1f}" x2="{b[0]:.1f}" y2="{b[1]:.1f}" stroke="{color}" stroke-width="{width}" stroke-linecap="round"/>'

def polygon(points, fill, stroke="#7b684f", width=2):
    return f'<polygon points="{" ".join(f"{x:.1f},{y:.1f}" for x,y in points)}" fill="{fill}" stroke="{stroke}" stroke-width="{width}" stroke-linejoin="round"/>'

svg = [
    '<svg xmlns="http://www.w3.org/2000/svg" width="1600" height="980" viewBox="0 0 1600 980" font-family="Arial, sans-serif">',
    '<defs><filter id="shadow" x="-30%" y="-30%" width="170%" height="180%"><feDropShadow dx="4" dy="8" stdDeviation="7" flood-color="#25334a" flood-opacity=".22"/></filter></defs>',
    '<rect width="1600" height="980" fill="#f5f7fa"/>',
    '<text x="58" y="64" font-size="30" font-weight="700" fill="#14202e">Guitar input buffer · mini perfboard</text>',
    '<text x="60" y="96" font-size="16" fill="#5e6b7a">İzometrik 3B montaj görünümü · 2,54 mm delik aralığı · 12 × 13 delik · yaklaşık 30,5 × 33 mm</text>',
]

# Board bounds: half-pitch around the outer pad centers.
corners = [p(.5,.5), p(12.5,.5), p(12.5,13.5), p(.5,13.5)]
down = (0, 24)
bottom = [(x, y + down[1]) for x,y in corners]
svg += [polygon([corners[1], corners[2], bottom[2], bottom[1]], "#aa865a", "#8d704d", 2),
        polygon([corners[2], corners[3], bottom[3], bottom[2]], "#97764f", "#806441", 2),
        polygon(corners, "#d6b17b", "#9b7951", 3),
        '<polygon points="%s" fill="url(#boardTint)" opacity=".0"/>' % " ".join(f"{x},{y}" for x,y in corners)]

# Perforated copper pads, drawn on the board top.
for r in range(1,14):
    for c in range(1,13):
        x,y=p(c,r)
        svg.append(f'<circle cx="{x}" cy="{y}" r="7.4" fill="#b96d35"/><circle cx="{x}" cy="{y}" r="3.3" fill="#5e4633"/><circle cx="{x}" cy="{y}" r="1.5" fill="#dfc08e"/>')

# DIP-8 body: pin 1 is left/top, notch faces the top of the component view.
dip = [p(4.55,1.65),p(8.45,1.65),p(8.45,5.35),p(4.55,5.35)]
dip_top = [(x,y-34) for x,y in dip]
svg += [f'<g filter="url(#shadow)">{polygon([dip[1],dip[2],dip_top[2],dip_top[1]],"#171d25","#10151b",2)}{polygon([dip[2],dip[3],dip_top[3],dip_top[2]],"#222a34","#10151b",2)}{polygon(dip_top,"#303a46","#10151b",2)}</g>',
        f'<ellipse cx="{p(6.5,1.65)[0]}" cy="{p(6.5,1.65)[1]-34}" rx="13" ry="6" fill="#151b22"/>',
        f'<circle cx="{p(5,2)[0]}" cy="{p(5,2)[1]-34}" r="5" fill="#d6dce3"/>',
        f'<text x="{p(6.5,3.5)[0]}" y="{p(6.5,3.5)[1]-28}" text-anchor="middle" font-size="15" font-weight="700" fill="#fff">MCP6022 · U1</text>']

# Metal DIP legs and pin numbers, with the exact package numbering visible.
for pin,(c,r) in {1:(5,2),2:(5,3),3:(5,4),4:(5,5),8:(8,2),7:(8,3),6:(8,4),5:(8,5)}.items():
    x,y=p(c,r)
    svg.append(line((x,y-1),(x+( -9 if pin<=4 else 9),y-1),"#c5ccd4",3))
    svg.append(f'<circle cx="{x}" cy="{y}" r="4.5" fill="#d1d7de" stroke="#5d6570" stroke-width="1.5"/>')

# Standing axial resistors. Lead endpoints follow the hole plan; their bodies rise above the board.
resistors = [
    ("R1", "1 kΩ", (5,1), (4,1), 24, -58),
    ("R2", "100 kΩ", (4,5), (4,4), -86, -32),
    ("R3", "2.2 MΩ", (4,6), (6,6), -88, -20),
    ("R4", "100 kΩ", (8,7), (9,7), 24, -44),
    ("R5", "100 kΩ", (10,8), (8,8), 24, -34),
]
for name,value,h1,h2,dx,dy in resistors:
    x1,y1=p(*h1); x2,y2=p(*h2)
    cx,cy=(x1+x2)/2,(y1+y2)/2
    # Wire legs enter the two specified holes; body is a small upright axial cylinder.
    svg.append(line((x1,y1-1),(cx,cy-34),"#aaa",2.5))
    svg.append(line((x2,y2-1),(cx,cy-34),"#aaa",2.5))
    svg.append(f'<rect x="{cx-11:.1f}" y="{cy-78:.1f}" width="22" height="45" rx="10" fill="#e8d5a8" stroke="#947d50" stroke-width="2" filter="url(#shadow)"/>')
    for dy,col in [(-67,"#8c392e"),(-55,"#b34a36"),(-43,"#c7a72d")]:
        svg.append(f'<rect x="{cx-11:.1f}" y="{cy+dy:.1f}" width="22" height="4" fill="{col}"/>')

# Ceramic discs: upright C1/C3 and low profile C2.
def disc(name,value,h1,h2,flat=False):
    x1,y1=p(*h1); x2,y2=p(*h2); cx,cy=(x1+x2)/2,(y1+y2)/2
    svg.append(line((x1,y1-1),(cx,cy-22 if not flat else cy-5),"#aaa",2.5))
    svg.append(line((x2,y2-1),(cx,cy-22 if not flat else cy-5),"#aaa",2.5))
    if flat:
        svg.append(f'<ellipse cx="{cx}" cy="{cy-8}" rx="26" ry="13" fill="#e9a23b" stroke="#a96b1c" stroke-width="2" filter="url(#shadow)"/>')
        label_y=cy-4
    else:
        svg.append(f'<ellipse cx="{cx}" cy="{cy-40}" rx="17" ry="25" fill="#e9a23b" stroke="#a96b1c" stroke-width="2" filter="url(#shadow)"/>')
        label_y=cy-37
    svg.append(f'<text x="{cx}" y="{label_y+4}" text-anchor="middle" font-size="10" font-weight="700" fill="#31261a">{name}</text>')

disc("C1","100 nF",(9,2),(9,4))
disc("C2","22 nF",(3,10),(5,10),flat=True)
disc("C3","100 nF",(4,9),(4,7))

# Radial electrolytic C4, with positive lead marked at VBIAS.
x1,y1=p(8,9); x2,y2=p(9,9); cx,cy=(x1+x2)/2,(y1+y2)/2
svg += [line((x1,y1-1),(cx-9,cy-27),"#bbb",2.5), line((x2,y2-1),(cx+9,cy-27),"#bbb",2.5),
        f'<rect x="{cx-19}" y="{cy-72}" width="38" height="45" rx="14" fill="#456d9e" stroke="#263f5f" stroke-width="2" filter="url(#shadow)"/>',
        f'<ellipse cx="{cx}" cy="{cy-72}" rx="19" ry="8" fill="#7394bd" stroke="#263f5f" stroke-width="2"/>',
        f'<text x="{cx-8}" y="{cy-45}" font-size="18" font-weight="700" fill="#fff">+</text>',
        f'<text x="{cx}" y="{cy-46}" text-anchor="middle" font-size="11" font-weight="700" fill="#fff">C4</text>']

# Screw terminals at the lower edge: J2 = ESP32/guitar signals, J1 = power.
for ref, first, last, labels in [("J2",2,6,["D0","GTIP","Sleeve"]),("J1",9,11,["GND","3V3"])]:
    a=p(first,11.55); b=p(last,12.45)
    corners_t=[(a[0]-12,a[1]-7),(b[0]+12,b[1]-7),(b[0]+12,b[1]+31),(a[0]-12,a[1]+31)]
    svg += [polygon([(x,y-30) for x,y in corners_t],"#23875f","#14553b",2),
            polygon([corners_t[1],corners_t[2],(corners_t[2][0],corners_t[2][1]-30),(corners_t[1][0],corners_t[1][1]-30)],"#176846","#14553b",2),
            f'<text x="{(a[0]+b[0])/2:.1f}" y="{min(a[1],b[1])-37:.1f}" text-anchor="middle" font-size="15" font-weight="700" fill="#fff">{ref}</text>']
    holes = [(first + 2*i,12) for i in range(len(labels))]
    for (c,r),label in zip(holes,labels):
        x,y=p(c,r)
        svg += [f'<circle cx="{x}" cy="{y-30}" r="9" fill="#d2d7dc" stroke="#173b2e" stroke-width="3"/>',
                f'<path d="M {x-5} {y-30} h 10 M {x} {y-35} v 10" stroke="#53616b" stroke-width="2"/>',
                f'<text x="{x}" y="{y+31}" text-anchor="middle" font-size="11" font-weight="700" fill="#17202b">{label}</text>']

# Notes panel and net color key.
svg += [
    '<rect x="1130" y="150" width="410" height="560" rx="18" fill="#fff" stroke="#d6dde6" stroke-width="2"/>',
    '<text x="1160" y="195" font-size="22" font-weight="700" fill="#14202e">Montaj notları</text>',
    '<text x="1160" y="236" font-size="15" fill="#334155">1. DIP-8 çentiği yukarı, pin 1 nokta yanında.</text>',
    '<text x="1160" y="264" font-size="15" fill="#334155">2. C4 (+) ucu VBIAS düğümüne.</text>',
    '<text x="1160" y="292" font-size="15" fill="#334155">3. J2: D0 (DevKit: GPIO34) / GTIP / Sleeve.</text>',
    '<text x="1160" y="320" font-size="15" fill="#334155">4. J1: GND / 3V3.</text>',
    '<text x="1160" y="365" font-size="18" font-weight="700" fill="#14202e">Parça listesi</text>',
    '<text x="1160" y="394" font-size="15" fill="#334155">R1 1 kΩ · R2 100 kΩ · R3 2,2 MΩ</text>',
    '<text x="1160" y="420" font-size="15" fill="#334155">R4/R5 100 kΩ · C1/C3 100 nF</text>',
    '<text x="1160" y="446" font-size="15" fill="#334155">C2 22 nF · C4 10 µF elektrolitik</text>',
    '<text x="1160" y="492" font-size="18" font-weight="700" fill="#14202e">MCP6022 DIP-8 pinleri</text>',
    '<text x="1160" y="520" font-size="14" fill="#334155">1 OUT A · 2 −IN A · 3 +IN A · 4 VSS</text>',
    '<text x="1160" y="546" font-size="14" fill="#334155">5 +IN B · 6 −IN B · 7 OUT B · 8 VDD</text>',
    '<text x="1160" y="590" font-size="18" font-weight="700" fill="#14202e">Lehim tarafı</text>',
    '<text x="1160" y="618" font-size="14" fill="#334155">Alt görünüş aynalıdır; köprüleri delik</text>',
    '<text x="1160" y="642" font-size="14" fill="#334155">koordinatlarına göre lehimle.</text>',
    '<text x="1160" y="676" font-size="14" fill="#7b4b18">Kesin kablolama için ayrı 2B üst/alt planı kullan.</text>',
]

legend=[("GND","#222222"),("3V3","#d63a3a"),("VBIAS","#8a5cd6"),("D0","#1f9d55"),("Signal","#2f7fd6"),("GTIP","#e07b1a")]
for i,(label,color) in enumerate(legend):
    x=65+i*245
    svg += [f'<line x1="{x}" y1="870" x2="{x+38}" y2="870" stroke="{color}" stroke-width="7" stroke-linecap="round"/>',
            f'<text x="{x+50}" y="876" font-size="15" fill="#334155">{label}</text>']
svg += ['<text x="64" y="925" font-size="14" fill="#718096">Renkli hatlar alt yüzeydeki kablo köprülerini temsil eder; üstte yalnızca eleman bacakları görünür.</text>', '</svg>']

OUT.write_text("\n".join(svg), encoding="utf-8")
print(OUT)
