// Dorfbewohner: ziehen in fertige Haeuser ein, holen Material und bringen es ins Lagerhaus.
import * as THREE from "three";
import { TRUNK_RADIUS } from "./rules.js";
import { buildOf, itemOf, addItem, canFit, rotZ, hitsCircle } from "./logic.js";
import { v3, rot, time } from "./world.js";

export const JOBS = [["", "Frei"], ["wood", "Holz"], ["stone", "Steine"], ["fiber", "Fasern"], ["berry", "Beeren"], ["branch", "Äste"]];
const PICKUP = { branch: [0, "Branch", 1], stone: [1, "Stone", 2], fiber: [2, "Fiber", 2], berry: [3, "Berry", 4] };
const NAMES = ["Anna", "Jonas", "Mila", "Emil", "Frieda", "Karl", "Lotte", "Oskar", "Ida", "Theo", "Greta", "Paul"];
const TALK = ["Schön ist es hier geworden.", "Der Wald riecht heute gut.", "Hast du etwas für mich zu tun?", "Am Feuer sitzt es sich am besten.", "Bald sind wir ein richtiges Dorf.", "Ich hab vorhin den Fluss gehört."];
const FIRE_RANGE = 3000, REACH = 12000, MAX = NAMES.length;
const rnd = (a, b) => a + Math.random() * (b - a), clamp = (v, a, b) => Math.min(b, Math.max(a, v)), dist = (a, b) => Math.hypot(a.x - b.x, a.y - b.y);

/** Figur aus einfachen Koerpern, Masse in Metern, Blickrichtung +X. */
function figure(assets, i) {
  const tex = n => new THREE.MeshStandardMaterial({ map: assets.tex[n + "_D"], normalMap: assets.tex[n + "_N"], roughness: .9 });
  const dye = (n, c) => { const m = tex(n); m.color.set(c); return m; };
  const skin = dye("Skin", ["#ffffff", "#ecc9b0", "#ffe9dc", "#8f6248"][i % 4]), shirt = dye("Cloth", ["#c9a27c", "#8fb0c8", "#c48a7a", "#a9b87e", "#d8c9a0"][i % 5]), legs = dye("Cloth", ["#6b5a48", "#55606b", "#6f6a52"][i % 3]), boot = dye("Cloth", "#3a2c22"), hair = new THREE.MeshStandardMaterial({ color: ["#3a2415", "#5d3a1e", "#c79a55", "#1d1713", "#7a3318"][i % 5], roughness: .95 }), dark = new THREE.MeshStandardMaterial({ color: "#15110e", roughness: .4 });
  const root = new THREE.Group(), add = (p, geo, mat, x, y, z, sx = 1, sy = 1, sz = 1) => { const m = new THREE.Mesh(geo, mat); m.position.set(x, y, z); m.scale.set(sx, sy, sz); m.castShadow = m.receiveShadow = true; p.add(m); return m; };
  const cap = (r, l) => new THREE.CapsuleGeometry(r, l, 4, 10), ball = new THREE.SphereGeometry(1, 16, 12), woman = i % 2 === 0;
  const body = new THREE.Group(); root.add(body);
  add(body, cap(.155, .30), shirt, 0, 1.18, 0, .8, 1, 1.12);
  add(body, new THREE.CylinderGeometry(.15, woman ? .27 : .20, woman ? .52 : .26, 14, 1, true), shirt, 0, woman ? .80 : .90, 0, .85, 1, 1.1).material.side = THREE.DoubleSide;
  add(body, new THREE.TorusGeometry(.158, .02, 6, 18), boot, 0, 1.01, 0, .86, 1.12, 1).rotation.x = Math.PI / 2;
  const head = new THREE.Group(); head.position.set(.01, 1.53, 0); body.add(head);
  add(head, cap(.05, .06), skin, -.01, -.06, 0); add(head, ball, skin, .01, .10, 0, .105, .13, .098); add(head, ball, skin, .115, .085, 0, .02, .028, .016);
  add(head, ball, hair, -.018, .135, 0, .112, .118, .108); if (woman) add(head, ball, hair, -.11, .10, 0, .06, .07, .06); else if (i % 4 === 1) add(head, ball, hair, .05, .01, 0, .07, .07, .075);
  for (const s of [-1, 1]) { add(head, ball, dark, .103, .118, s * .036, .010, .013, .010); add(head, ball, skin, 0, .10, s * .10, .02, .03, .012); }
  const limb = (x, y, z, r, l, m1, m2, foot) => { const a = new THREE.Group(), b = new THREE.Group(); a.position.set(x, y, z); b.position.y = -l; a.add(b); add(a, cap(r, l - r), m1, 0, -l / 2, 0); add(b, cap(r * .85, l - r), m2, 0, -l / 2, 0); if (foot) add(b, ball, boot, .045, -l - .02, 0, .12, .05, .055); else add(b, ball, skin, .01, -l - .035, 0, .042, .058, .032); body.add(a); return [a, b]; };
  const legL = limb(0, .88, -.085, .075, .40, legs, legs, true), legR = limb(0, .88, .085, .075, .40, legs, legs, true), armL = limb(0, 1.35, -.188, .05, .27, shirt, shirt), armR = limb(0, 1.35, .188, .05, .27, shirt, shirt);
  const tool = assets.mesh("StoneHatchet"); tool.position.set(.03, -.31, 0); tool.rotation.z = -Math.PI / 2; armR[1].add(tool);
  const loads = Object.fromEntries([["Wood", "Log"], ["", "Bundle"]].map(([k, id]) => { const m = assets.mesh(id); m.position.set(k ? 0 : .30, k ? 1.40 : 1.0, k ? .16 : 0); if (!k) m.scale.setScalar(.85); body.add(m); return [k, m]; }));
  return { root, body, head, legL, legR, armL, armR, tool, loads };
}

export class Village {
  constructor(game) { this.g = game; this.list = []; this.wait = 12; this.homesT = 0; this.homes = []; }

  // ---------------------------------------------------------------- Haeuser
  findHomes() {
    const ps = this.g.w.pieces, fires = ps.filter(p => buildOf[p.id].fire), homes = [], at = p => ({ x: p.at[0], y: p.at[1] });
    const front = (p, d) => { const o = rotZ([0, -d, 0], p.yaw); return { x: p.at[0] + o[0], y: p.at[1] + o[1] }; };
    for (const p of ps) if (p.id === "Cabin") homes.push({ key: p, door: front(p, 370), mid: at(p) });
    // Selbst gebaut: zusammenhaengende Fundamente mit Tuer, mindestens drei Waenden und Dach
    const left = new Set(ps.filter(p => p.id === "Foundation"));
    while (left.size) {
      const start = left.values().next().value, group = [start]; left.delete(start);
      for (const f of group) for (const o of left) if (dist(at(f), at(o)) < 320) { group.push(o); left.delete(o); }
      const near = p => group.some(f => dist(at(f), at(p)) < 215 && p.at[2] > f.at[2] - 10 && p.at[2] < f.at[2] + 700), door = ps.find(p => p.id === "DoorWall" && near(p));
      if (!door || !ps.some(p => p.id === "Roof" && near(p)) || ps.filter(p => ["Wall", "WindowWall", "DoorWall"].includes(p.id) && near(p)).length < 3) continue;
      const a = front(door, 110), b = front(door, -110), c = at(group.reduce((m, f) => dist(at(f), at(door)) < dist(at(m), at(door)) ? f : m));
      homes.push({ key: start, door: dist(a, c) > dist(b, c) ? a : b, mid: c });
    }
    for (const h of homes) { h.fire = fires.map(at).sort((a, b) => dist(a, h.mid) - dist(b, h.mid))[0]; h.warm = !!h.fire && dist(h.fire, h.mid) < FIRE_RANGE; }
    this.homes = homes;
  }
  home(i) { return this.homes.filter(h => h.warm)[i] ?? null; }
  status() {
    const warm = this.homes.filter(h => h.warm).length;
    if (!this.homes.length) return "Baue ein kleines Holzhaus oder ein eigenes Haus aus Fundament, Tür, drei Wänden und Dach.";
    if (!warm) return "Dein Haus steht. Stelle noch einen Lagerplatz in höchstens 30 Metern Entfernung auf.";
    if (this.list.length < Math.min(warm, MAX)) return "Bald zieht jemand ein.";
    return this.list.length >= MAX ? "Dein Dorf ist voll." : "Alle Häuser sind bewohnt. Baue ein weiteres, dann kommt der nächste Bewohner.";
  }

  add(d) {
    const free = NAMES.map((_, i) => i).filter(i => !this.list.some(v => v.i === i)), i = d.i ?? free[0], f = figure(this.g.a, i);
    const v = { i, name: NAMES[i], job: d.job ?? "", x: d.x, y: d.y, yaw: 0, bag: d.bag ?? null, state: "think", t: 0, walk: Math.random() * 6, f, text: "" }; v.z = this.g.t.height(v.x, v.y); this.g.w.scene.add(f.root); this.list.push(v); this.pose(v, 0); return v;
  }
  clear() { for (const v of this.list) this.g.w.scene.remove(v.f.root); this.list = []; }
  save() { return this.list.map(v => ({ i: v.i, job: v.job, x: Math.round(v.x), y: Math.round(v.y), bag: v.bag })); }
  setJob(v, job) { v.job = job; v.state = "think"; v.goal = null; v.t = 0; if (job) this.g.tally("Job"); }
  hello(v) { this.g.say(`${v.name}: ${v.job ? TALK[Math.random() * TALK.length | 0].replace("Hast du etwas für mich zu tun?", "Ich komme gut voran.") : TALK[2]}`); }

  // ---------------------------------------------------------------- Ablauf
  update(dt) {
    const g = this.g; this.homesT -= dt; if (this.homesT <= 0) { this.homesT = 1.5; this.findHomes(); }
    const warm = this.homes.filter(h => h.warm).length;
    if (this.list.length < Math.min(warm, MAX) && g.hour > 6 && g.hour < 20) {
      this.wait -= dt;
      if (this.wait <= 0) { this.wait = 40; const h = this.home(this.list.length), a = Math.random() * 6.28, v = this.add({ x: h.fire.x + Math.cos(a) * 2600, y: h.fire.y + Math.sin(a) * 2600 }); g.tally("Settler"); g.ui.big(`${v.name} zieht in dein Dorf`); g.sound.play("LevelUp", .6); g.gainXp(40); g.save(); }
    }
    this.list.forEach((v, i) => { this.think(v, i, dt); this.pose(v, dt); });
  }
  go(v, to, near, then, text) { v.goal = to; v.near = near; v.then = then; v.state = "go"; v.text = text; v.stuck = 0; v.best = 1e9; }
  think(v, i, dt) {
    const g = this.g, h = this.home(i), night = g.hour >= 21.5 || g.hour < 6, evening = g.hour >= 19 && !night;
    v.t -= dt;
    if (v.state === "sleep") { if (!night || !h) { v.state = "think"; v.hidden = false; v.t = rnd(0, 3); } return; }
    if (v.state === "go") { this.step(v, dt); return; }
    if (v.state === "work") {
      v.beat = (v.beat ?? 0) + dt; if (v.task === "wood" && v.beat > .9) { v.beat = 0; const d = Math.hypot(v.x - g.x, v.y - g.y); if (d < 3000) g.sound.play("Chop", .5 * (1 - d / 3000), 0); const t = v.target; if (d < 2500) g.chips([(v.x + t.x) / 2, (v.y + t.y) / 2, v.z + 95], [Math.sign(v.x - t.x) * .5, 0, .3], 6, 190, .8, 0xb98a55); }
      if (v.t <= 0) this.finish(v); return;
    }
    if (v.t > 0) return;
    if (!h) { this.wander(v, { x: v.x, y: v.y }, 500, "sucht ein Zuhause"); return; }
    if (v.bag && (v.bag.n >= v.bag.full || night || evening)) { this.deliver(v, h); return; }
    if (night) { this.go(v, h.door, 60, () => { v.state = "sleep"; v.hidden = true; v.text = "schläft"; }, "geht nach Hause"); return; }
    if (evening) { const a = i * 2.4; this.go(v, { x: h.fire.x + Math.cos(a) * 170, y: h.fire.y + Math.sin(a) * 170 }, 25, () => { v.state = "rest"; v.t = rnd(6, 14); v.face = h.fire; v.text = "sitzt am Feuer"; }, "geht ans Feuer"); return; }
    if (!v.job) { this.wander(v, h.fire, 700, "hat gerade nichts zu tun"); return; }
    this.seek(v, h);
  }
  wander(v, c, r, text) { const a = Math.random() * 6.28, d = rnd(.3, 1) * r; this.go(v, { x: c.x + Math.cos(a) * d, y: c.y + Math.sin(a) * d }, 40, () => { v.state = "think"; v.t = rnd(2, 7); }, text); }
  seek(v, h) {
    const g = this.g, taken = s => this.list.some(o => o !== v && o.target === s && o.state !== "think"), wood = v.job === "wood", list = wood ? g.t.trees : g.t.pickups; let best = REACH, target = null;
    for (const s of list) { if (s.gone || (wood ? s.born !== undefined || Math.max(Math.abs(s.x), Math.abs(s.y)) > 19800 : s.v !== PICKUP[v.job][0])) continue; const d = dist(s, h.mid) * .5 + dist(s, v) * .5; if (d < best && !taken(s)) { best = d; target = s; } }
    if (!target) { if (v.bag) { this.deliver(v, h); return; } this.wander(v, h.fire, 700, "findet in der Nähe nichts mehr"); return; }
    v.target = target; this.go(v, target, wood ? TRUNK_RADIUS[target.v] * target.s + 62 : 55, () => { if (target.gone) { v.state = "think"; return; } v.state = "work"; v.task = v.job; v.face = target; v.t = wood ? 10 : 2.6; v.text = wood ? "fällt einen Baum" : "sammelt " + itemOf[PICKUP[v.job][1]].name; }, wood ? "sucht einen Baum" : "sucht " + itemOf[PICKUP[v.job][1]].name);
  }
  finish(v) {
    const g = this.g, t = v.target; v.state = "think"; v.t = v.task === "wood" ? 4 : .4; if (t.gone) return;
    if (v.task === "wood") { const n = clamp(Math.round(TRUNK_RADIUS[t.v] * t.s / 6), 2, 6) * 2; if (v.bag && v.bag.id !== "Wood") v.bag = null; v.bag = { id: "Wood", n, full: 1 }; g.fell(t, [t.x - v.x, t.y - v.y], true); return; }
    const [, id, n] = PICKUP[v.task]; g.take(t); if (v.bag?.id !== id) v.bag = { id, n: 0, full: n * 3 }; v.bag.n += n;
  }
  deliver(v, h) {
    const g = this.g, store = g.w.pieces.filter(p => p.store && Math.hypot(p.at[0] - h.mid.x, p.at[1] - h.mid.y) < 7000 && canFit(p.store, v.bag.id, v.bag.n)).sort((a, b) => Math.hypot(a.at[0] - v.x, a.at[1] - v.y) - Math.hypot(b.at[0] - v.x, b.at[1] - v.y))[0];
    if (store) { const o = rotZ([0, -235, 0], store.yaw); this.go(v, { x: store.at[0] + o[0], y: store.at[1] + o[1] }, 60, () => { v.state = "think"; v.t = 1.2; if (!g.w.pieces.includes(store)) return; const r = addItem(store.store, v.bag.id, v.bag.n); v.bag = r ? { ...v.bag, n: r } : null; if (g.ui.mode === "storage" && g.storage === store && !g.ui.drag) g.ui.draw(); }, "bringt " + itemOf[v.bag.id].name + " ins Lagerhaus"); return; }
    // Ohne Lagerhaus: ein Haufen je Material am Feuer
    const k = Object.keys(itemOf).indexOf(v.bag.id), a = k * .9 + .4, spot = { x: h.fire.x + Math.cos(a) * 260, y: h.fire.y + Math.sin(a) * 260 }, pile = () => g.drops.find(d => d.id === v.bag.id && Math.hypot(d.at[0] - spot.x, d.at[1] - spot.y) < 60);
    if ((pile()?.n ?? 0) + v.bag.n > itemOf[v.bag.id].max) { this.wander(v, h.fire, 500, "wartet, weil kein Platz mehr ist"); return; }
    this.go(v, spot, 70, () => { v.state = "think"; v.t = 1.2; const p = pile(); if (p) p.n += v.bag.n; else g.drop(v.bag.id, v.bag.n, [spot.x, spot.y, g.t.height(spot.x, spot.y)], a * 57); v.bag = null; }, "bringt " + itemOf[v.bag.id].name + " ans Feuer");
  }
  /** Geradeaus gehen, an Baeumen und Haeusern entlangrutschen, zur Not seitlich ausweichen. */
  step(v, dt) {
    const g = this.g, to = v.goal, dx = to.x - v.x, dy = to.y - v.y, d = Math.hypot(dx, dy); if (d < v.near) { v.moving = false; v.then(); return; }
    let a = Math.atan2(dy, dx); if (v.side > 0) { v.side -= dt; a += v.turn; }
    const speed = 185 * (v.z < -20 ? .5 : 1) * (v.bag ? .85 : 1), px = v.x, py = v.y; v.x += Math.cos(a) * speed * dt; v.y += Math.sin(a) * speed * dt;
    if (!v.ghost) {
      if (!(v.treeT > time.value)) { v.treeT = time.value + .8; v.trees = g.t.trees.filter(t => !t.gone && Math.abs(t.x - v.x) < 420 && Math.abs(t.y - v.y) < 420); }
      for (const t of v.trees) { if (t.gone || t === v.target && d < 150) continue; const r = TRUNK_RADIUS[t.v] * t.s + 26, ox = v.x - t.x, oy = v.y - t.y, l = Math.hypot(ox, oy); if (l < r && l > .1) { v.x = t.x + ox / l * r; v.y = t.y + oy / l * r; } }
      for (const p of g.w.pieces) { const def = buildOf[p.id]; if (Math.abs(p.at[0] - v.x) > 420 || Math.abs(p.at[1] - v.y) > 420 || p.id === "Gate" && p.open || !hitsCircle(def, p.at, p.yaw, v.x, v.y, v.z + 30, 26, 120)) continue; const m = rotZ(def.c, p.yaw), l = rotZ([v.x - p.at[0] - m[0], v.y - p.at[1] - m[1], 0], -p.yaw), gx = def.h[0] + 27 - Math.abs(l[0]), gy = def.h[1] + 27 - Math.abs(l[1]), o = gx < gy ? [Math.sign(l[0] || 1) * gx, 0, 0] : [0, Math.sign(l[1] || 1) * gy, 0], w = rotZ(o, p.yaw); v.x += w[0]; v.y += w[1]; }
    }
    if (d < v.best - 25) { v.best = d; v.stuck = 0; if (v.ghost && --v.ghost <= 0) v.ghost = 0; } else v.stuck += dt;
    if (v.stuck > 1.2 && !(v.side > 0)) { v.side = rnd(1, 2.6); v.turn = (v.turn > 0 ? -1 : 1) * rnd(1, 1.7); }
    if (v.stuck > 14) { v.ghost = 14; v.stuck = 0; v.best = d; v.side = 0; } // eingeklemmt: kurz ohne Hindernisse weitergehen
    v.z = g.t.height(v.x, v.y); v.moving = true; const want = Math.atan2(v.y - py, v.x - px) * 57.3; v.yaw += (((want - v.yaw) % 360 + 540) % 360 - 180) * Math.min(1, dt * 8);
    v.walk += Math.hypot(v.x - px, v.y - py) / 100 * 4.3;
  }
  pose(v, dt) {
    const f = v.f, far = Math.hypot(v.x - this.g.x, v.y - this.g.y) > 11000; f.root.visible = !v.hidden && !far; if (!f.root.visible) return;
    if (v.state !== "go" && v.face) { const w = Math.atan2(v.face.y - v.y, v.face.x - v.x) * 57.3; v.yaw += (((w - v.yaw) % 360 + 540) % 360 - 180) * Math.min(1, dt * 6); }
    if (v.state === "go") v.face = null; const go = v.state === "go", s = go ? Math.sin(v.walk) : 0, sit = v.state === "rest", work = v.state === "work", chop = work && v.task === "wood", idle = Math.sin(time.value * 1.5 + v.i);
    v3(v.x, v.y, v.z, f.root.position); if (sit) f.root.position.y -= .52; else if (go) f.root.position.y += Math.abs(Math.cos(v.walk)) * .03; rot(0, v.yaw, 0, f.root.quaternion);
    const L = (l, a, b) => { l[0].rotation.z = a; l[1].rotation.z = b; };
    if (sit) { L(f.legL, 1.45, -1.35); L(f.legR, 1.35, -1.25); } else if (work && !chop) { L(f.legL, 1.2, -1.9); L(f.legR, .5, -1.7); f.root.position.y -= .30; } else { L(f.legL, s * .55, -Math.max(0, -Math.cos(v.walk)) * .7 * go); L(f.legR, -s * .55, -Math.max(0, Math.cos(v.walk)) * .7 * go); }
    f.body.rotation.z = work && !chop ? -.45 : chop ? -.12 : go ? -.05 : 0; f.head.rotation.y = go || work ? 0 : idle * .25; f.head.rotation.z = sit ? -.15 : 0;
    const log = v.bag?.id === "Wood", carry = v.bag && !log && !work; f.loads.Wood.visible = !!log && !work; f.loads[""].visible = !!carry && !sit; f.tool.visible = chop;
    if (chop) { const k = (v.beat ?? 0) / .9, a = k < .55 ? 1.0 + k * 2.4 : 2.32 - (k - .55) * 4.2; L(f.armR, a, .5); L(f.armL, a * .9, .5); }
    else if (work) { L(f.armR, 1.1 + Math.sin(time.value * 6) * .3, .3); L(f.armL, 1.0 + Math.cos(time.value * 6) * .3, .3); }
    else if (carry && !sit) { L(f.armR, .55, 1.0); L(f.armL, .55, 1.0); } else if (sit) { L(f.armR, .7, .5); L(f.armL, .6, .6); } else { L(f.armR, log ? 1.2 : s * .5 + idle * .03, log ? 1.6 : .15); L(f.armL, -s * .5 - idle * .03, .15); }
    f.armL[0].rotation.x = .09; f.armR[0].rotation.x = -.09;
  }
}
