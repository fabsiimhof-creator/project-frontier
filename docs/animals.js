// Rehe und Hasen: grasen, wandern umher und fluechten vor dem Spieler.
import * as THREE from "three";
import { TRUNK_RADIUS } from "./rules.js";
import { v3, rot, time } from "./world.js";
const rnd = (a, b) => a + Math.random() * (b - a), KIND = { deer: { n: 5, fear: 1500, calm: 3600, walk: 95, run: 780, r: 45 }, hare: { n: 8, fear: 750, calm: 2200, walk: 110, run: 640, r: 18 } };
const ball = new THREE.SphereGeometry(1, 18, 14);
function fur(c, tip) { const m = new THREE.MeshStandardMaterial({ color: c, roughness: 1 }); m.onBeforeCompile = s => { s.vertexShader = "varying vec3 vO;\n" + s.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\nvO=position;"); s.fragmentShader = "varying vec3 vO;\n" + s.fragmentShader.replace("#include <color_fragment>", `#include <color_fragment>\nfloat n=fract(sin(dot(floor(vO*vec3(30.,60.,30.)),vec3(12.9,78.2,37.7)))*43758.5);diffuseColor.rgb*=.86+.28*n;diffuseColor.rgb=mix(diffuseColor.rgb,vec3(${tip}),smoothstep(-.25,-.85,vO.y)*.8);`); }; return m; }
let coat;
function build(kind, i) {
  coat ??= { deer: fur("#8a5a36", ".52,.42,.31"), hare: fur("#7d6a52", ".62,.57,.48"), pale: new THREE.MeshStandardMaterial({ color: "#d9cdb8", roughness: 1 }), dark: new THREE.MeshStandardMaterial({ color: "#1c140e", roughness: .35 }), horn: new THREE.MeshStandardMaterial({ color: "#8d7a5d", roughness: .8 }) };
  const root = new THREE.Group(), body = new THREE.Group(), neck = new THREE.Group(), m = coat[kind], add = (p, mat, x, y, z, sx, sy, sz, rz = 0) => { const o = new THREE.Mesh(ball, mat); o.position.set(x, y, z); o.scale.set(sx, sy, sz); o.rotation.z = rz; o.castShadow = o.receiveShadow = true; p.add(o); return o; }, legs = [];
  const tube = (p, mat, a, b, r1, r2) => { const A = new THREE.Vector3(...a), B = new THREE.Vector3(...b), o = new THREE.Mesh(new THREE.CylinderGeometry(r2, r1, A.distanceTo(B), 8), mat); o.position.copy(A).add(B).multiplyScalar(.5); o.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), B.clone().sub(A).normalize()); o.castShadow = true; p.add(o); };
  root.add(body);
  if (kind === "deer") {
    add(body, m, .24, .87, 0, .29, .21, .165); add(body, m, 0, .85, 0, .38, .185, .155); add(body, m, -.27, .89, 0, .26, .205, .165); add(body, coat.pale, -.50, .90, 0, .05, .10, .085); add(body, m, -.52, .97, 0, .05, .035, .03);
    neck.position.set(.40, .98, 0); body.add(neck); tube(neck, m, [-.06, -.08, 0], [.20, .38, 0], .115, .062); add(neck, m, .24, .43, 0, .105, .075, .066, -.25); add(neck, m, .35, .395, 0, .095, .045, .043, -.3); add(neck, coat.dark, .435, .37, 0, .022, .022, .025);
    for (const s of [-1, 1]) { add(neck, coat.dark, .275, .455, s * .058, .017, .017, .010); add(neck, m, .17, .525, s * .085, .034, .078, .022).rotation.x = s * .75; if (i % 5 === 0) { tube(neck, coat.horn, [.2, .49, s * .03], [.14, .70, s * .12], .014, .010); tube(neck, coat.horn, [.14, .70, s * .12], [.22, .88, s * .16], .010, .004); tube(neck, coat.horn, [.16, .63, s * .09], [.29, .73, s * .11], .009, .003); } }
    for (const [x, z] of [[.28, -.09], [.28, .09], [-.32, -.09], [-.32, .09]]) { const a = new THREE.Group(), b = new THREE.Group(); a.position.set(x, .82, z); b.position.y = -.38; tube(a, m, [0, .02, 0], [0, -.38, 0], .062, .030); tube(b, m, [0, 0, 0], [0, -.40, 0], .029, .019); add(b, coat.dark, .012, -.41, 0, .035, .03, .022); a.add(b); body.add(a); legs.push([a, b]); }
  } else {
    add(body, m, -.07, .15, 0, .15, .12, .095); add(body, m, .07, .14, 0, .12, .09, .075); add(body, coat.pale, -.22, .17, 0, .04, .04, .04); neck.position.set(.17, .20, 0); body.add(neck); add(neck, m, .03, .04, 0, .072, .058, .05); add(neck, coat.dark, .10, .035, 0, .010, .010, .012);
    for (const s of [-1, 1]) { add(neck, coat.dark, .055, .062, s * .043, .012, .012, .007); add(neck, m, -.02, .15, s * .025, .018, .085, .022, .25); add(body, m, -.10, .07, s * .075, .085, .055, .034); add(body, m, .12, .045, s * .045, .028, .05, .022); }
  }
  return { root, body, neck, legs };
}
export class Animals {
  constructor(game) { this.g = game; this.list = []; for (const [kind, k] of Object.entries(KIND)) for (let i = 0; i < k.n; i++) { const f = build(kind, i); f.root.visible = false; game.w.scene.add(f.root); this.list.push({ kind, k, f, off: true, wait: i * .7, yaw: rnd(0, 360), step: 0, graze: 0, speed: 0, mood: "graze", t: rnd(1, 5) }); } }
  spawn(a) {
    const g = this.g, w = rnd(0, 6.28), d = rnd(a.kind === "deer" ? 4000 : 2400, a.kind === "deer" ? 7500 : 5000), x = g.x + Math.cos(w) * d, y = g.y + Math.sin(w) * d; if (Math.max(Math.abs(x), Math.abs(y)) > 19500 || g.t.height(x, y) < 60 || g.w.pieces.some(p => Math.hypot(p.at[0] - x, p.at[1] - y) < 1800)) return;
    a.x = x; a.y = y; a.off = false; a.mood = "graze"; a.t = rnd(2, 8); a.tr = 0;
  }
  update(dt) {
    const g = this.g;
    for (const a of this.list) {
      if (a.off) { a.f.root.visible = false; a.wait -= dt; if (a.wait <= 0) { a.wait = 1; this.spawn(a); } continue; }
      const dx = a.x - g.x, dy = a.y - g.y, d = Math.hypot(dx, dy), k = a.k; if (d > 11000) { a.off = true; a.wait = rnd(2, 12); continue; }
      const loud = Math.hypot(g.vx, g.vy) > 400 ? 1.5 : Math.hypot(g.vx, g.vy) < 40 ? .7 : 1;
      if (d < k.fear * loud && a.mood !== "flee" && !g.menu) { a.mood = "flee"; a.zig = 0; } a.t -= dt; let want = 0, head = a.yaw;
      if (a.mood === "flee") { a.zig -= dt; if (a.zig <= 0) { a.zig = rnd(.5, 1.4); a.turn = rnd(-38, 38); } head = Math.atan2(dy, dx) * 57.3 + a.turn; want = k.run; if (d > k.calm) { a.mood = "graze"; a.t = rnd(3, 8); } }
      else if (a.mood === "walk") { head = a.to; want = k.walk; if (a.t <= 0) { a.mood = "graze"; a.t = rnd(4, 12); } } else if (a.t <= 0) { a.mood = "walk"; a.t = rnd(3, 8); a.to = a.yaw + rnd(-110, 110); }
      const nx = a.x + Math.cos(head / 57.3) * 260, ny = a.y + Math.sin(head / 57.3) * 260; if (want && (g.t.height(nx, ny) < 25 || Math.max(Math.abs(nx), Math.abs(ny)) > 19900)) { head += 95; a.to = head; }
      a.speed += (want - a.speed) * Math.min(1, dt * 4); a.yaw += (((head - a.yaw) % 360 + 540) % 360 - 180) * Math.min(1, dt * (a.mood === "flee" ? 6 : 2)); const r = a.yaw / 57.3; a.x += Math.cos(r) * a.speed * dt; a.y += Math.sin(r) * a.speed * dt;
      a.tr -= dt; if (a.tr <= 0) { a.tr = .5; a.trees = g.t.trees.filter(t => !t.gone && Math.abs(t.x - a.x) < 520 && Math.abs(t.y - a.y) < 520); }
      for (const t of a.trees) { const R = TRUNK_RADIUS[t.v] * t.s + k.r, ox = a.x - t.x, oy = a.y - t.y, l = Math.hypot(ox, oy); if (l < R && l > .1) { a.x = t.x + ox / l * R; a.y = t.y + oy / l * R; } }
      for (const p of g.w.pieces) { const ox = a.x - p.at[0], oy = a.y - p.at[1], l = Math.hypot(ox, oy); if (l < 260 && l > .1) { a.x = p.at[0] + ox / l * 260; a.y = p.at[1] + oy / l * 260; } }
      this.pose(a, dt, d);
    }
  }
  pose(a, dt, d) {
    const f = a.f, run = a.speed > 300, deer = a.kind === "deer"; f.root.visible = d < 9000; if (!f.root.visible) return; a.step += dt * (deer ? (run ? 11 : a.speed / 95 * 5) : run ? 13 : a.speed / 110 * 8); const s = a.step, g = this.g, go = Math.min(1, a.speed / 80), hop = deer ? (run ? Math.max(0, Math.sin(s)) * .26 : 0) : Math.max(0, Math.sin(s)) * (run ? .22 : .09) * go;
    v3(a.x, a.y, g.t.height(a.x, a.y), f.root.position); f.root.position.y += hop; const r = a.yaw / 57.3, slope = Math.atan2(g.t.height(a.x + Math.cos(r) * 40, a.y + Math.sin(r) * 40) - g.t.height(a.x - Math.cos(r) * 40, a.y - Math.sin(r) * 40), 80) * 57.3; rot(slope, a.yaw, 0, f.root.quaternion);
    a.graze += ((a.mood === "graze" ? 1 : 0) - a.graze) * Math.min(1, dt * 2); const look = Math.sin(time.value * .5 + a.k.n + a.wait) > .55 ? 0 : 1; a.dip = (a.dip ?? 0) + (a.graze * look - (a.dip ?? 0)) * Math.min(1, dt * 2.2);
    f.neck.rotation.z = deer ? -a.dip * 1.95 + (run ? -.25 : 0) : -a.dip * .55; f.neck.rotation.y = (1 - a.dip) * Math.sin(time.value * .7 + a.wait) * .35 * (run ? 0 : 1); f.body.rotation.z = run ? Math.cos(s) * .13 : 0;
    f.legs.forEach(([p, q], i) => { const ph = run ? (i < 2 ? 0 : 2.4) : (i === 0 || i === 3 ? 0 : Math.PI), w = Math.sin(s + ph) * (run ? .85 : .38) * go; p.rotation.z = w; q.rotation.z = -Math.max(0, Math.cos(s + ph)) * (run ? 1.2 : .55) * go; });
  }
}
