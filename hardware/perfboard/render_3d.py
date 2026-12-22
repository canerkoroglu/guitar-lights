#!/usr/bin/env python3
"""Write <layout>_3d.html: an interactive Three.js view of a perfboard layout.
Geometry comes straight from make_perfboard.LAYOUTS, so the 3D model always
matches the checked hole plan.
Run:  python3 render_3d.py            (all layouts in PAGES)
      python3 render_3d.py strip      (one layout)
"""
import json
import sys
from pathlib import Path

from make_perfboard import LAYOUTS, COLOR, body_errors, check

# Page text per layout. Views are camera positions [x, y, z] (board in the x-z plane).
PAGES = {
    "compact": dict(
        title="Compact Buffer 3D", tab="9×9 kompakt",
        h1="Gitar buffer · kompakt pertinaks",
        stats=[("9 × 9", "delik"), ("22,9 mm", "kare kart")],
        hole_head="Delik (sütun,satır)", wire_head="Tel (sütun,satır)",
        views={"iso": [-20, 58, 34], "top": [0, 64, .01], "bottom": [0, -64, -.01]},
        steps=[
            "Önce alttaki köprüleri çek (tablodaki koordinatlar, sütun 1 = parça tarafından bakınca sol).",
            "U1: çentik yukarı, pin 1 = (4,1). Soket kullanırsan kart aynı kalır.",
            "Dik dirençler: gövde tablodaki ilk delikte, öbür bacak üstten kıvrılır. R3 ve R5 bir GND telinin üstünden atlar.",
            "C2, TIP telinin, R3 ve R5 GND telinin üstünden geçer: üstte gövde, altta tel; birbirine değmez.",
            "C4 elko: + bacak (6,6) VBIAS, − bacak (5,6) GND.",
            "En son J2 ve J1 klemensleri; kartın iki yanından ~1,3 mm taşarlar.",
        ],
    ),
    "strip": dict(
        title="Strip Buffer 3D", tab="20×80 şerit",
        h1="Gitar buffer · 20×80 şerit pertinaks",
        stats=[("6 × 28", "delik"), ("20 × 80 mm", "şerit kart")],
        hole_head="Delik (kart üstündeki ad)", wire_head="Tel (kart üstündeki ad)",
        # aim at the used rows (28..10), not the empty end of the strip
        target=[0, 2, -11],
        views={"iso": [-66, 70, 26], "top": [0, 108, .01], "bottom": [0, -108, -.01]},
        coords=True,
        steps=[
            "Kartı fotoğraftaki gibi tut: a sütunu sağda (sıra numaralarının yanında), 28. sıra üstte. "
            "Buradaki delik adları (ör. e25) kartın üstünde yazanlarla aynı.",
            "Önce alttaki köprüleri çek. En uzunları: c28–c12 GND, f20–f12 D0 çıkışı, a28–a20 3,3 V.",
            "U1: çentik 28. sıraya bakar, pin 1 = e25. Soket kullanırsan kart aynı kalır.",
            "Dik dirençler: gövde tablodaki ilk delikte, öbür bacak üstten kıvrılır. "
            "R2 (d20) ve R3 (c17) birer GND telinin üstünden atlar.",
            "C4 elko: + bacak b19 VBIAS, − bacak c19 GND.",
            "En son klemensler: J1 28. sıranın ucunda, kablo girişi karttan dışarı; "
            "J2 12. sırada, girişi 1. sıraya doğru.",
            "Devre 28–12. sıraları kullanır. 1–10. sıralar boş: istersen 9 ile 10 arasından kesip kısaltabilirsin.",
        ],
    ),
}

def page_data(name):
    L = LAYOUTS[name]
    errors = check(L) + body_errors(L)
    if errors:
        raise SystemExit("%s has errors:\n  " % name + "\n  ".join(errors))
    pg = PAGES[name]
    data = {
        "cols": L["cols"], "rows": L["rows"],
        "parts": [{"ref": ref, "value": v, "kind": k,
                   "pins": [{"pin": p, "hole": h, "net": n} for p, h, n in pins]}
                  for ref, (v, k, pins) in L["parts"].items()],
        "pads": [{"name": n, "hole": h, "net": net, "label": d} for n, (h, net, d) in L["pads"].items()],
        "terminals": [{"ref": t[0], "pads": t[1], "up": t[2:] == ("up",)} for t in L["terminals"]],
        "wires": [{"net": n, "a": a, "b": b} for n, a, b in L["wires"]],
        "colors": COLOR,
        "views": pg["views"],
    }
    if "board_mm" in L:
        data["board"] = L["board_mm"]
    if "col_labels" in L:
        data["colLabels"], data["rowLabels"] = L["col_labels"], L["row_labels"]
    if "target" in pg:
        data["target"] = pg["target"]
    if pg.get("coords"):
        data["coords"] = True
    return L, pg, data

HTML = r"""<!doctype html>
<html lang="tr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>%TITLE%</title>
<style>
:root {
  --bg: #eef1f5; --panel: #ffffff; --ink: #18212d; --muted: #5d6b7b; --line: #d8dee6;
  --accent: #2563eb; --btn: #f3f5f8; --btn-on: #18212d; --btn-on-ink: #fff;
}
@media (prefers-color-scheme: dark) {
  :root:not([data-theme="light"]) {
    --bg: #11161d; --panel: #1a2029; --ink: #e6ebf1; --muted: #93a1b1; --line: #2c3542;
    --accent: #6ea0ff; --btn: #242c37; --btn-on: #e6ebf1; --btn-on-ink: #11161d;
  }
}
* { box-sizing: border-box; }
html, body { margin: 0; height: 100%; background: var(--bg); color: var(--ink);
  font: 14px/1.45 -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
#app { display: grid; grid-template-columns: 1fr 340px; height: 100%; }
#view { position: relative; overflow: hidden; }
#view canvas { display: block; }
#bar { position: absolute; left: 12px; top: 12px; display: flex; flex-wrap: wrap; gap: 6px; z-index: 2; }
#bar button { border: 1px solid var(--line); background: var(--btn); color: var(--ink);
  padding: 6px 10px; border-radius: 8px; font: inherit; font-size: 13px; cursor: pointer; }
#bar button.on { background: var(--btn-on); color: var(--btn-on-ink); border-color: var(--btn-on); }
#hint { position: absolute; left: 12px; bottom: 10px; color: var(--muted); font-size: 12px; z-index: 2; }
aside { background: var(--panel); border-left: 1px solid var(--line); padding: 18px 18px 28px; overflow-y: auto; }
h1 { font-size: 18px; margin: 0 0 2px; }
.switch { display: flex; gap: 4px; padding: 3px; margin: 0 0 14px; border: 1px solid var(--line); border-radius: 9px; background: var(--btn); }
.switch a { flex: 1; text-align: center; padding: 6px 8px; border-radius: 6px; color: var(--ink); text-decoration: none; font-size: 13px; }
.switch a:hover { background: color-mix(in srgb, var(--accent) 14%, transparent); }
.switch a.on { background: var(--btn-on); color: var(--btn-on-ink); font-weight: 600; }
h2 { font-size: 13px; text-transform: uppercase; letter-spacing: .04em; color: var(--muted); margin: 20px 0 8px; }
.sub { color: var(--muted); margin: 0 0 6px; }
.stats { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; margin-top: 12px; }
.stat { border: 1px solid var(--line); border-radius: 10px; padding: 8px; }
.stat b { display: block; font-size: 16px; }
.stat span { color: var(--muted); font-size: 12px; }
table { width: 100%; border-collapse: collapse; font-size: 13px; }
td, th { text-align: left; padding: 4px 4px; border-bottom: 1px solid var(--line); vertical-align: top; }
th { color: var(--muted); font-weight: 600; }
td.mono, .mono { font-family: ui-monospace, Menlo, Consolas, monospace; font-size: 12px; }
tr[data-ref] { cursor: pointer; }
tr[data-ref]:hover, tr.sel { background: color-mix(in srgb, var(--accent) 14%, transparent); }
.sw { display: inline-block; width: 10px; height: 10px; border-radius: 2px; margin-right: 6px; vertical-align: -1px; }
ol { padding-left: 18px; margin: 0; } li { margin: 3px 0; }
.lbl { font: 600 11px/1 ui-monospace, Menlo, monospace; color: #fff; background: rgba(20,28,38,.82);
  padding: 3px 5px; border-radius: 4px; white-space: nowrap; pointer-events: none; }
.lbl.term { background: rgba(23,95,63,.9); }
.lbl.coord { background: none; color: #3b2a14; font-weight: 700; padding: 0; text-shadow: 0 0 2px #f4d9a6; }
.lbl.hi { background: var(--accent); }
@media (max-width: 760px) {
  #app { grid-template-columns: 1fr; grid-template-rows: 62vh auto; height: auto; }
  aside { border-left: 0; border-top: 1px solid var(--line); padding: 16px; }
}
</style>
</head>
<body>
<div id="app">
  <div id="view">
    <div id="bar">
      <button data-view="iso" class="on">3B</button>
      <button data-view="top">Üst</button>
      <button data-view="bottom">Alt (lehim)</button>
      <button id="tLabels" class="on">Etiketler</button>
      <button id="tCoords">Koordinat</button>
      <button id="tNets" class="on">Net renkleri</button>
      <button id="tSpin">Döndür</button>
    </div>
    <div id="hint">Sürükle: döndür · Tekerlek: yakınlaş · Sağ tık: kaydır · Parçaya/tabloya tıkla: vurgula, delikleri Alt (lehim) görünümünde işaretlenir</div>
  </div>
  <aside>
    <nav class="switch">%SWITCH%</nav>
    <h1>%H1%</h1>
    <p class="sub">Delik başına pad, 2,54 mm aralık. Teller lehim tarafında, satır/sütun boyunca.</p>
    <div class="stats">
%STATS%
      <div class="stat"><b>%NWIRES%</b><span>köprü teli</span></div>
    </div>
    <h2>Parçalar</h2>
    <table id="parts"><tr><th>Ref</th><th>Değer</th><th>%HOLEHEAD%</th></tr></table>
    <h2>Lehim tarafı köprüleri</h2>
    <table id="wires"><tr><th>Net</th><th>%WIREHEAD%</th></tr></table>
    <h2>Montaj sırası</h2>
    <ol>
%STEPS%
    </ol>
  </aside>
</div>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/build/three.min.js"></script>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/controls/OrbitControls.js"></script>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/renderers/CSS2DRenderer.js"></script>
<script>
const D = %DATA%;
const PITCH = 2.54, T = 1.6;
const NET_TR = {GND:"GND", "3V3":"VCC 3,3 V", VBIAS:"VBIAS", OUT:"Çıkış → D0", OUTA:"OUT A", INP:"+IN A", NIN:"Giriş düğümü", TIP:"Gitar ucu", NB:"B tamponu"};
const hx = c => (c - (D.cols + 1) / 2) * PITCH;
const hz = r => (r - (D.rows + 1) / 2) * PITCH;
const V = (c, r, y) => new THREE.Vector3(hx(c), y, hz(r));
const CN = c => D.colLabels ? D.colLabels[c - 1] : String(c), RN = r => D.rowLabels ? D.rowLabels[r - 1] : String(r);
const HN = h => D.colLabels ? CN(h[0]) + RN(h[1]) : h.join(',');   // hole as printed on the board
const W = D.board ? D.board[0] : D.cols * PITCH, H = D.board ? D.board[1] : D.rows * PITCH;

const view = document.getElementById('view');
const renderer = new THREE.WebGLRenderer({antialias: true});
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;
view.appendChild(renderer.domElement);
const labelR = new THREE.CSS2DRenderer();
labelR.domElement.style.position = 'absolute';
labelR.domElement.style.top = '0';
labelR.domElement.style.pointerEvents = 'none';
view.appendChild(labelR.domElement);

const scene = new THREE.Scene();
const dark = matchMedia('(prefers-color-scheme: dark)').matches;
scene.background = new THREE.Color(dark ? 0x11161d : 0xeef1f5);
const camera = new THREE.PerspectiveCamera(35, 1, 0.5, 1000);
const controls = new THREE.OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
const TGT = new THREE.Vector3(...(D.target || [0, 2, 0]));   // views are offsets from here
controls.target.copy(TGT);

scene.add(new THREE.HemisphereLight(0xffffff, 0x556070, 0.75));
const sun = new THREE.DirectionalLight(0xffffff, 0.8);
sun.position.set(-30, 60, 40);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
const SH = Math.max(25, Math.max(W, H) / 2 + 12);
Object.assign(sun.shadow.camera, {left: -SH, right: SH, top: SH, bottom: -SH, far: 300});
scene.add(sun);
const fill = new THREE.DirectionalLight(0xffffff, 0.7);
fill.position.set(30, -40, -30);
scene.add(fill);

const mat = (color, o = {}) => new THREE.MeshStandardMaterial(Object.assign({color, roughness: .55, metalness: 0}, o));
const M = {
  board: D.board ? mat(0x1d7a45, {roughness: .6}) : mat(0xc99a5b, {roughness: .8}), hole: mat(0x2b1d10, {roughness: 1}),
  tin: mat(0xd7dce2, {metalness: .5, roughness: .3}),
  copper: mat(0xd08544, {metalness: .3, roughness: .35}), solder: mat(0xdfe3e8, {metalness: .35, roughness: .3}),
  lead: mat(0xd3d8de, {metalness: .4, roughness: .3}), chip: mat(0x23272d, {roughness: .7}),
  res: mat(0xe5d0a3, {roughness: .6}), disc: mat(0xd9862e, {roughness: .5}),
  elko: mat(0x2d4f86, {roughness: .4}), elkoStripe: mat(0xc9d3e2, {roughness: .4}),
  elkoTop: mat(0xb9c0c8, {metalness: .7, roughness: .3}), term: mat(0x2f8f5f, {roughness: .55}),
  termDark: mat(0x123826, {roughness: .9}), screw: mat(0xc7ccd2, {metalness: .4, roughness: .3}),
};
const wireMats = {};
for (const [net, c] of Object.entries(D.colors)) wireMats[net] = mat(new THREE.Color(c), {roughness: .45});

const root = new THREE.Group();
scene.add(root);
const partGroups = {}, labels = [], coordLabels = [], wireMeshes = [];

function shadowed(m) { m.castShadow = true; m.receiveShadow = true; return m; }
function rod(a, b, r, material, parent = root) {
  const len = a.distanceTo(b);
  const m = new THREE.Mesh(new THREE.CylinderGeometry(r, r, len, 12), material);
  m.position.copy(a).add(b).multiplyScalar(.5);
  m.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), b.clone().sub(a).normalize());
  parent.add(shadowed(m));
  return m;
}
function tube(points, r, material, parent) {
  const curve = new THREE.CatmullRomCurve3(points, false, 'centripetal');
  const m = new THREE.Mesh(new THREE.TubeGeometry(curve, 48, r, 10, false), material);
  parent.add(shadowed(m));
}
function label(text, pos, cls, parent = root) {
  const el = document.createElement('div');
  el.className = 'lbl ' + (cls || '');
  el.textContent = text;
  const o = new THREE.CSS2DObject(el);
  o.position.copy(pos);
  parent.add(o);
  return o;
}
function textTexture(lines, w, h, fg, bg) {
  const c = document.createElement('canvas');
  c.width = w; c.height = h;
  const g = c.getContext('2d');
  g.fillStyle = bg; g.fillRect(0, 0, w, h);
  g.fillStyle = fg; g.textAlign = 'center'; g.textBaseline = 'middle';
  lines.forEach((t, i) => {
    const px = Math.min(h / (lines.length + 1.2), w / (t.length * .68));
    g.font = (i ? '500 ' : '700 ') + Math.round(px) + 'px Menlo, monospace';
    g.fillText(t, w / 2, h * (i + 1) / (lines.length + 1));
  });
  const tex = new THREE.CanvasTexture(c);
  tex.anisotropy = 8;
  return tex;
}

// ---- board
const board = shadowed(new THREE.Mesh(new THREE.BoxGeometry(W, T, H), M.board));
board.position.y = -T / 2;
root.add(board);
const holeGeo = new THREE.CircleGeometry(.5, 16), ringGeo = new THREE.RingGeometry(.5, 1.0, 20);
for (let c = 1; c <= D.cols; c++) for (let r = 1; r <= D.rows; r++) {
  const top = new THREE.Mesh(holeGeo, M.hole);
  top.rotation.x = -Math.PI / 2; top.position.set(hx(c), .01, hz(r));
  root.add(top);
  const ring = new THREE.Mesh(ringGeo, D.board ? M.tin : M.copper);
  ring.rotation.x = Math.PI / 2; ring.position.set(hx(c), -T - .01, hz(r));
  root.add(ring);
  if (D.board) {   // plated-through board: pads on the component side too
    const tr = new THREE.Mesh(ringGeo, M.tin);
    tr.rotation.x = -Math.PI / 2; tr.position.set(hx(c), .005, hz(r));
    root.add(tr);
  }
  const bot = new THREE.Mesh(holeGeo, M.hole);
  bot.rotation.x = Math.PI / 2; bot.position.set(hx(c), -T - .02, hz(r));
  root.add(bot);
}
if (D.board) {   // 20 x 80 strip: 2 mm mounting holes and 4 oval pads at each end
  const mh = new THREE.CircleGeometry(1.0, 20), ov = new THREE.CircleGeometry(1, 20);
  [-1, 1].forEach(sz => {
    [-1, 1].forEach(sx => [.01, -T - .01].forEach(y => {
      const m = new THREE.Mesh(mh, M.hole);
      m.rotation.x = y > 0 ? -Math.PI / 2 : Math.PI / 2; m.position.set(sx * (W / 2 - 2), y, sz * (H / 2 - 2)); root.add(m);
    }));
    for (let i = 0; i < 4; i++) [.01, -T - .01].forEach(y => {
      const m = new THREE.Mesh(ov, M.tin);
      m.rotation.x = y > 0 ? -Math.PI / 2 : Math.PI / 2; m.scale.set(.9, 1.3, 1);
      m.position.set((i - 1.5) * PITCH, y, sz * (H / 2 - 2.1)); root.add(m);
    });
  });
}
for (let c = 1; c <= D.cols; c++) {
  coordLabels.push(label(CN(c), V(c, .5, .05).add(new THREE.Vector3(0, 0, -1.3)), 'coord'));
}
for (let r = 1; r <= D.rows; r++) {
  coordLabels.push(label(RN(r), V(.5, r, .05).add(new THREE.Vector3(-1.3, 0, 0)), 'coord'));
}

// ---- solder joints (bottom) for every used hole
const used = new Map();
const mark = (h, net) => used.set(h[0] + ',' + h[1], net);
D.parts.forEach(p => p.pins.forEach(q => mark(q.hole, q.net)));
D.pads.forEach(p => mark(p.hole, p.net));
const holesOf = (a, b) => {
  const out = [];
  if (a[0] === b[0]) for (let r = Math.min(a[1], b[1]); r <= Math.max(a[1], b[1]); r++) out.push([a[0], r]);
  else for (let c = Math.min(a[0], b[0]); c <= Math.max(a[0], b[0]); c++) out.push([c, a[1]]);
  return out;
};
D.wires.forEach(w => holesOf(w.a, w.b).forEach(h => mark(h, w.net)));
const jointGeo = new THREE.SphereGeometry(.85, 16, 10);
for (const k of used.keys()) {
  const [c, r] = k.split(',').map(Number);
  const j = new THREE.Mesh(jointGeo, M.solder);
  j.scale.y = .45; j.position.set(hx(c), -T - .15, hz(r));
  root.add(j);
}
// ---- bridge wires (bottom)
D.wires.forEach(w => {
  const m = rod(V(w.a[0], w.a[1], -T - .45), V(w.b[0], w.b[1], -T - .45), .32, wireMats[w.net]);
  m.userData.net = w.net;
  wireMeshes.push(m);
  const ends = [w.a, w.b];
  ends.forEach(e => {
    const s = new THREE.Mesh(new THREE.SphereGeometry(.32, 10, 8), wireMats[w.net]);
    s.position.copy(V(e[0], e[1], -T - .45)); root.add(s); wireMeshes.push(s); s.userData.net = w.net;
  });
});

// ---- parts
const BANDS = {"1k": [0x6b3a1e, 0x111111, 0xc0392b], "100k": [0x6b3a1e, 0x111111, 0xe8c21a], "2.2M": [0xc0392b, 0xc0392b, 0x2e9b4f]};
function stub(g, c, r, top) { rod(V(c, r, -T - .7), V(c, r, top), .25, M.lead, g); }

function buildDip(p, g) {
  const pin = {}; p.pins.forEach(q => pin[q.pin] = q.hole);
  const x0 = hx(pin[1][0]), x1 = hx(pin[8][0]), z0 = hz(pin[1][1]), z1 = hz(pin[4][1]);
  const cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, bw = 6.35, bl = 9.8, y0 = .8, bh = 3.3;
  const body = shadowed(new THREE.Mesh(new THREE.BoxGeometry(bw, bh, bl), M.chip));
  body.position.set(cx, y0 + bh / 2, cz); g.add(body);
  const top = new THREE.Mesh(new THREE.PlaneGeometry(bw * .92, bl * .92),
    new THREE.MeshStandardMaterial({map: textTexture(['MCP6002', 'U1'], 256, 400, '#e8e8e8', '#23272d'), roughness: .8}));
  top.rotation.x = -Math.PI / 2; top.position.set(cx, y0 + bh + .01, cz); g.add(top);
  const notch = new THREE.Mesh(new THREE.CylinderGeometry(.9, .9, .3, 20, 1, false, 0, Math.PI), mat(0x111317));
  notch.position.set(cx, y0 + bh - .1, cz - bl / 2 + .01); g.add(notch);
  const dot = new THREE.Mesh(new THREE.CircleGeometry(.45, 16), mat(0x9aa3ad));
  dot.rotation.x = -Math.PI / 2; dot.position.set(x0 + 1.0, y0 + bh + .02, z0 - .2); g.add(dot);
  p.pins.forEach(q => {
    const x = hx(q.hole[0]), z = hz(q.hole[1]), side = q.pin <= 4 ? -1 : 1;
    const leg = new THREE.Mesh(new THREE.BoxGeometry(.5, .25, 1.4), M.lead);
    leg.position.set((cx + side * bw / 2 + x) / 2, y0 + 1.2, z); leg.scale.x = Math.abs(x - (cx + side * bw / 2)) / .5 + .2;
    g.add(leg);
    const drop = new THREE.Mesh(new THREE.BoxGeometry(.5, y0 + 1.2 + T + .6, .9), M.lead);
    drop.position.set(x, (y0 + 1.2 - T - .6) / 2, z); g.add(drop);
  });
  label('U1 MCP6002', new THREE.Vector3(cx, y0 + bh + 2.2, cz), '', g);
}
function buildRes(p, g) {
  const [b, o] = p.pins.map(q => q.hole);
  const bx = hx(b[0]), bz = hz(b[1]), y0 = 1.2, len = 6.3, rad = 1.15, ytop = y0 + len;
  const prof = [[0, 0], [.55, .02], [1.0, .25], [rad, .9], [rad * .9, 1.6], [rad * .9, len - 1.6], [rad, len - .9],
                [1.0, len - .25], [.55, len - .02], [0, len]].map(([r, y]) => new THREE.Vector2(r, y));
  const body = shadowed(new THREE.Mesh(new THREE.LatheGeometry(prof, 24), M.res));
  body.position.set(bx, y0, bz); g.add(body);
  (BANDS[p.value] || []).concat([0xc9a227]).forEach((col, i) => {
    const band = new THREE.Mesh(new THREE.CylinderGeometry(rad * 1.03, rad * 1.03, .5, 20), mat(col));
    band.position.set(bx, ytop - 1.4 - i * 1.0 - (i === 3 ? .6 : 0), bz); g.add(band);
  });
  stub(g, b[0], b[1], y0 + .2);
  const ox = hx(o[0]), oz = hz(o[1]), arc = ytop + 1.4;
  tube([new THREE.Vector3(bx, ytop - .2, bz), new THREE.Vector3(bx, arc, bz),
        new THREE.Vector3((bx + ox) / 2, arc + .5, (bz + oz) / 2), new THREE.Vector3(ox, arc, oz),
        new THREE.Vector3(ox, ytop - 2, oz), new THREE.Vector3(ox, 0, oz)], .25, M.lead, g);
  stub(g, o[0], o[1], .2);
  label(p.ref + ' ' + p.value.replace('k', ' kΩ').replace('M', ' MΩ'), new THREE.Vector3(bx, arc + 1.6, bz), '', g);
}
function buildDisc(p, g) {
  const [a, b] = p.pins.map(q => q.hole);
  const A = V(a[0], a[1], 0), B = V(b[0], b[1], 0), mid = A.clone().add(B).multiplyScalar(.5);
  const R = 2.5, th = 2.4, cy = 2.2 + R;
  const code = {"100nF": "104", "22nF": "223"}[p.value] || p.value;
  const face = new THREE.MeshStandardMaterial({map: textTexture([code], 128, 128, '#3a2410', '#d9862e'), roughness: .5});
  const disc = shadowed(new THREE.Mesh(new THREE.CylinderGeometry(R, R, th, 32), [M.disc, face, face]));
  const dir = B.clone().sub(A).normalize();
  const normal = new THREE.Vector3(-dir.z, 0, dir.x);          // disc axis: across the lead line
  disc.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), normal);
  disc.position.set(mid.x, cy, mid.z); g.add(disc);
  // keep printed text upright: rotate disc about its own axis
  disc.rotateY(Math.atan2(dir.x, dir.z) > 0 ? -Math.PI / 2 : Math.PI / 2);
  [a, b].forEach(h => {
    const x = hx(h[0]), z = hz(h[1]);
    const inX = mid.x + (x - mid.x) * .45, inZ = mid.z + (z - mid.z) * .45;
    tube([new THREE.Vector3(inX, cy - R * .6, inZ), new THREE.Vector3(x, 2.0, z), new THREE.Vector3(x, 0, z)], .25, M.lead, g);
    stub(g, h[0], h[1], .2);
  });
  label(p.ref + ' ' + p.value.replace('nF', ' nF'), new THREE.Vector3(mid.x, cy + R + 1.2, mid.z), '', g);
}
function buildElko(p, g) {
  const [plus, minus] = p.pins.map(q => q.hole);
  const P1 = V(plus[0], plus[1], 0), P2 = V(minus[0], minus[1], 0), mid = P1.clone().add(P2).multiplyScalar(.5);
  const R = 2.5, h = 11, y0 = .6;
  const body = shadowed(new THREE.Mesh(new THREE.CylinderGeometry(R, R, h, 40), M.elko));
  body.position.set(mid.x, y0 + h / 2, mid.z); g.add(body);
  const ang = Math.atan2(P2.x - mid.x, P2.z - mid.z);   // stripe faces the − lead
  const stripe = new THREE.Mesh(new THREE.CylinderGeometry(R * 1.01, R * 1.01, h * .96, 40, 1, true, ang - .45, .9), M.elkoStripe);
  stripe.position.copy(body.position); g.add(stripe);
  const cap = new THREE.Mesh(new THREE.CylinderGeometry(R * .97, R * .97, .2, 40), M.elkoTop);
  cap.position.set(mid.x, y0 + h + .05, mid.z); g.add(cap);
  [plus, minus].forEach(hh => stub(g, hh[0], hh[1], y0 + .3));
  label('C4 10 µF (+ ' + HN(plus) + ')', new THREE.Vector3(mid.x, y0 + h + 1.5, mid.z), '', g);
}
function buildTerminal(t, g) {
  const holes = t.pads.map(n => D.pads.find(p => p.name === n));
  const xs = holes.map(p => hx(p.hole[0])), z = hz(holes[0].hole[1]);
  const x0 = Math.min(...xs) - PITCH, x1 = Math.max(...xs) + PITCH, depth = 2.9 * PITCH, h = 10;
  const s = t.up ? -1 : 1, back = z - s * depth * .19;   // s: side the wires enter from
  const body = shadowed(new THREE.Mesh(new THREE.BoxGeometry(x1 - x0 - .15, h * .62, depth), M.term));
  body.position.set((x0 + x1) / 2, h * .31, z); g.add(body);
  const upper = shadowed(new THREE.Mesh(new THREE.BoxGeometry(x1 - x0 - .15, h * .38, depth * .62), M.term));
  upper.position.set((x0 + x1) / 2, h * .62 + h * .19, back); g.add(upper);
  holes.forEach(p => {
    const x = hx(p.hole[0]);
    const well = new THREE.Mesh(new THREE.CylinderGeometry(1.75, 1.75, .6, 24), M.termDark);
    well.position.set(x, h + .05, back); g.add(well);
    const screw = new THREE.Mesh(new THREE.CylinderGeometry(1.45, 1.45, .5, 24), M.screw);
    screw.position.set(x, h + .2, back); g.add(screw);
    const slot = new THREE.Mesh(new THREE.BoxGeometry(2.6, .3, .45), M.termDark);
    slot.position.set(x, h + .45, back); slot.rotation.y = .6; g.add(slot);
    const mouth = new THREE.Mesh(new THREE.BoxGeometry(3.2, 3.0, .3), M.termDark);
    mouth.position.set(x, 3.2, z + s * (depth / 2 + .02)); g.add(mouth);
    stub(g, p.hole[0], p.hole[1], .5);
    label(p.label, new THREE.Vector3(x, 1.4, z + s * (depth / 2 + 2.4)), 'term', g);
  });
  label(t.ref, new THREE.Vector3((x0 + x1) / 2, h + 2.4, back), 'term', g);
}

const partHoles = {};   // ref -> [{hole, text}] for the solder-side markers
D.parts.forEach(p => {
  const g = new THREE.Group(); g.userData.ref = p.ref; root.add(g); partGroups[p.ref] = g;
  ({dip: buildDip, res_up: buildRes, disc: buildDisc, elko: buildElko})[p.kind](p, g);
  partHoles[p.ref] = p.pins.map(q => ({hole: q.hole, text: (p.kind === 'dip' ? q.pin + ' · ' : p.kind === 'elko' ? (q.pin === 1 ? '+ ' : '− ') : '') + HN(q.hole)}));
});
D.terminals.forEach(t => {
  const g = new THREE.Group(); g.userData.ref = t.ref; root.add(g); partGroups[t.ref] = g;
  buildTerminal(t, g);
  partHoles[t.ref] = t.pads.map(n => { const p = D.pads.find(x => x.name === n); return {hole: p.hole, text: p.label + ' · ' + HN(p.hole)}; });
});
// invisible discs under each lead so a part can also be picked from the solder side
const hitGeo = new THREE.CylinderGeometry(1.1, 1.1, .6, 12), hitMat = new THREE.MeshBasicMaterial();
Object.entries(partHoles).forEach(([ref, hs]) => hs.forEach(h => {
  const m = new THREE.Mesh(hitGeo, hitMat); m.visible = false;
  m.position.copy(V(h.hole[0], h.hole[1], -T - .4)); partGroups[ref].add(m);
}));
root.traverse(o => { if (o.isCSS2DObject && !coordLabels.includes(o)) labels.push(o); });
coordLabels.forEach(o => o.visible = false);

// ---- side panel tables
const pt = document.getElementById('parts');
D.parts.slice().sort((a, b) => a.ref.localeCompare(b.ref)).forEach(p => {
  const holes = p.kind === 'dip' ? 'pin1 = ' + HN(p.pins[0].hole) + ' (çentik yukarı)'
    : p.pins.map(q => HN(q.hole) + (p.kind === 'elko' ? (q.pin === 1 ? ' (+)' : ' (−)') : '')).join(' → ');
  pt.insertAdjacentHTML('beforeend', `<tr data-ref="${p.ref}"><td><b>${p.ref}</b></td><td>${p.value}</td><td class="mono">${holes}</td></tr>`);
});
D.terminals.forEach(t => {
  const hs = t.pads.map(n => { const p = D.pads.find(x => x.name === n); return p.label + ' ' + HN(p.hole); }).join(' · ');
  pt.insertAdjacentHTML('beforeend', `<tr data-ref="${t.ref}"><td><b>${t.ref}</b></td><td>5,08 mm</td><td class="mono">${hs}</td></tr>`);
});
const wt = document.getElementById('wires');
const byNet = {};
D.wires.forEach(w => (byNet[w.net] = byNet[w.net] || []).push(w));
Object.entries(byNet).forEach(([net, ws]) => {
  wt.insertAdjacentHTML('beforeend', `<tr data-net="${net}"><td><span class="sw" style="background:${D.colors[net]}"></span>${NET_TR[net] || net}</td><td class="mono">${ws.map(w => HN(w.a) + '–' + HN(w.b)).join('<br>')}</td></tr>`);
});

// ---- highlight
let selected = null;
const emissive = new THREE.Color(0x2563eb);
const marks = new THREE.Group(), markLabels = [];
root.add(marks);
const markGeo = new THREE.RingGeometry(1.05, 1.5, 28), markMat = new THREE.MeshBasicMaterial({color: 0x2f7bff, side: THREE.DoubleSide});
function select(ref) {
  if (selected) partGroups[selected].traverse(o => { if (o.isMesh && o.userData.em) { o.material = o.userData.em; delete o.userData.em; } });
  document.querySelectorAll('tr.sel').forEach(r => r.classList.remove('sel'));
  marks.clear(); markLabels.forEach(l => l.element.remove()); markLabels.length = 0;
  selected = selected === ref ? null : ref;
  if (!selected) return;
  // mark the part's holes on the solder side, named as on the board
  partHoles[selected].forEach(h => {
    const m = new THREE.Mesh(markGeo, markMat);
    m.rotation.x = Math.PI / 2; m.position.copy(V(h.hole[0], h.hole[1], -T - .03)); marks.add(m);
    const l = label(h.text, V(h.hole[0], h.hole[1], -T - 1.2).add(new THREE.Vector3(0, 0, -1.6)), 'hi', marks);
    markLabels.push(l);
  });
  applyLabels();
  partGroups[selected].traverse(o => {
    if (o.isMesh && !Array.isArray(o.material)) { o.userData.em = o.material; o.material = o.material.clone(); o.material.emissive = emissive; o.material.emissiveIntensity = .45; }
  });
  const row = document.querySelector(`tr[data-ref="${selected}"]`); if (row) row.classList.add('sel');
}
document.querySelectorAll('tr[data-ref]').forEach(tr => tr.onclick = () => select(tr.dataset.ref));
const ray = new THREE.Raycaster(), mouse = new THREE.Vector2();
let downAt = null;
renderer.domElement.addEventListener('pointerdown', e => downAt = [e.clientX, e.clientY]);
renderer.domElement.addEventListener('pointerup', e => {
  if (!downAt || Math.hypot(e.clientX - downAt[0], e.clientY - downAt[1]) > 4) return;
  const rect = renderer.domElement.getBoundingClientRect();
  mouse.set((e.clientX - rect.left) / rect.width * 2 - 1, -(e.clientY - rect.top) / rect.height * 2 + 1);
  ray.setFromCamera(mouse, camera);
  const hit = ray.intersectObjects(Object.values(partGroups), true)[0];
  if (!hit) return;
  let o = hit.object; while (o && !o.userData.ref) o = o.parent;
  if (o) select(o.userData.ref);
});

// ---- toolbar
// bottom: camera just behind the -z side so the terminals stay at the bottom of the
// screen and columns come out mirrored, exactly like <layout>_bottom.svg
const views = D.views;
const fit = () => Math.max(1, .9 / camera.aspect);   // back off on narrow / portrait viewports
let flyFrom = null, flyTo = null, flyT = 1, current = 'iso', showLabels = true, showCoords = false;
function applyLabels() {
  const under = current === 'bottom';
  // part labels sit above the board and would float over the solder side, so hide them there
  labels.forEach(l => l.visible = showLabels && (!under || l.element.classList.contains('term')));
  coordLabels.forEach(l => { l.visible = showCoords; l.position.y = under ? -T - .9 : .05; });
  markLabels.forEach(l => l.visible = under);   // hole names of the selected part: solder side only
}
function go(name) {
  current = name;
  flyFrom = camera.position.clone(); flyTo = new THREE.Vector3(...views[name]).multiplyScalar(fit()).add(TGT).sub(new THREE.Vector3(0, 2, 0)); flyT = 0;
  document.querySelectorAll('[data-view]').forEach(b => b.classList.toggle('on', b.dataset.view === name));
  applyLabels();
}
document.querySelectorAll('[data-view]').forEach(b => b.onclick = () => go(b.dataset.view));
const toggle = (id, fn) => { const b = document.getElementById(id); b.onclick = () => { b.classList.toggle('on'); fn(b.classList.contains('on')); }; };
toggle('tLabels', on => { showLabels = on; applyLabels(); });
toggle('tCoords', on => { showCoords = on; applyLabels(); });
if (D.coords) document.getElementById('tCoords').click();   // board labels on by default
toggle('tNets', on => wireMeshes.forEach(m => m.material = on ? wireMats[m.userData.net] : M.solder));
toggle('tSpin', on => controls.autoRotate = on);
controls.autoRotateSpeed = 1.2;

function resize() {
  const w = view.clientWidth, h = view.clientHeight;
  renderer.setSize(w, h); labelR.setSize(w, h);
  camera.aspect = w / h; camera.updateProjectionMatrix();
}
addEventListener('resize', resize);
resize();
camera.position.set(...views.iso).multiplyScalar(fit()).add(TGT).sub(new THREE.Vector3(0, 2, 0));
(function loop() {
  requestAnimationFrame(loop);
  if (flyT < 1) {
    flyT = Math.min(1, flyT + .04);
    const k = 1 - Math.pow(1 - flyT, 3);
    camera.position.lerpVectors(flyFrom, flyTo, k);
  }
  controls.update();
  renderer.render(scene, camera);
  labelR.render(scene, camera);
})();
</script>
</body>
</html>
"""

def render(name):
    L, pg, data = page_data(name)
    html = (HTML.replace("%DATA%", json.dumps(data, ensure_ascii=False))
            .replace("%NWIRES%", str(len(L["wires"])))
            .replace("%SWITCH%", "".join('<a href="%s_3d.html"%s>%s</a>' % (n, ' class="on"' if n == name else "", PAGES[n]["tab"])
                                         for n in PAGES))
            .replace("%TITLE%", pg["title"]).replace("%H1%", pg["h1"])
            .replace("%HOLEHEAD%", pg["hole_head"]).replace("%WIREHEAD%", pg["wire_head"])
            .replace("%STATS%", "\n".join('      <div class="stat"><b>%s</b><span>%s</span></div>' % st
                                         for st in pg["stats"]))
            .replace("%STEPS%", "\n".join("      <li>%s</li>" % t for t in pg["steps"])))
    out = Path(__file__).with_name("%s_3d.html" % name)
    out.write_text(html, encoding="utf-8")
    print(out)

if __name__ == "__main__":
    for name in sys.argv[1:] or PAGES:
        render(name)
