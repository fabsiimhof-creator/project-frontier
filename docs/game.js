// Spielablauf: Spieler, Haende, Sammeln, Faellen, Bauen, Speichern.
import * as THREE from "three";
import { GOALS, TREE_HEIGHT, TRUNK_RADIUS } from "./rules.js";
import { itemOf, recipeOf, buildOf, nameOf, addItem, canFit, canPayAll, payAll, haveAll, craft, countOf, moveSlot, xpNeed, rotZ, place, hitsCircle, carries, ERRORS, PLAY } from "./logic.js";
import { v3, rot, time } from "./world.js";
import { Village } from "./village.js";
import { WorldMap } from "./map.js";
import { Post } from "./post.js";
import { Weather } from "./weather.js";
import { Animals } from "./animals.js";

const PICK = [["Branch", 1], ["Stone", 2], ["Fiber", 2], ["Berry", 4], ["Mushroom", 2], ["Pinecone", 1]];
/** Spielstunden bis zum Nachwachsen, je Sammelobjekt. */
const REGROW = [40, 72, 24, 24, 24, 48], TREE_BACK = 120, TREE_BACK_CARED = 72, GROW = 48;
const EYE = 164, KEY = "frontier-save-1", SET_KEY = "frontier-settings-1", V = THREE.Vector3;
const clamp = (v, a, b) => Math.min(b, Math.max(a, v)), lerp = (a, b, t) => a + (b - a) * t, rnd = (a, b) => a + Math.random() * (b - a);
const maxTree = t => Math.round(TRUNK_RADIUS[t.v] * t.s * 4), maxRock = b => 120 * b.s;

export class Sound {
  constructor() {
    this.buf = {}; this.last = {}; this.vol = { all: 50, fx: 100, nature: 100, mute: false }; // Prozent
    try { Object.assign(this.vol, JSON.parse(localStorage.getItem(SET_KEY)) ?? {}); } catch { /* Voreinstellung */ }
  }
  setVol(key, value) { this.vol[key] = value; this.applyVol(); try { localStorage.setItem(SET_KEY, JSON.stringify(this.vol)); } catch { /* gilt nur bis zum Schliessen */ } }
  applyVol() {
    if (!this.ctx) return; const t = this.ctx.currentTime, v = this.vol;
    this.out.gain.setTargetAtTime(v.mute ? 0 : (v.all / 50) ** 1.6 * .8, t, .02); this.fx.gain.setTargetAtTime(v.fx / 100, t, .02); this.nature.gain.setTargetAtTime(v.nature / 100, t, .02);
  }
  async start() {
    if (this.ctx) { this.ctx.resume(); return; }
    this.ctx = new (window.AudioContext || window.webkitAudioContext)(); this.out = this.ctx.createGain(); this.fx = this.ctx.createGain(); this.nature = this.ctx.createGain();
    const limit = this.ctx.createDynamicsCompressor(); limit.threshold.value = -8; limit.ratio.value = 12; limit.attack.value = .003; // verhindert Verzerren bei voller Lautstaerke
    this.fx.connect(this.out); this.nature.connect(this.out); this.out.connect(limit).connect(this.ctx.destination); this.applyVol();
    const names = ["Chop1", "Chop2", "Chop3", "Rock1", "Rock2", "Swing", "TreeCreak", "TreeCrash", "Pickup", "Eat", "Craft", "LevelUp", "Error", "Click", "Hammer1", "Hammer2", "Hammer3", "Door", "Dismantle", "Step1", "Step2", "Step3", "Step4", "WoodStep1", "WoodStep2", "Splash1", "Splash2", "ForestDay", "ForestNight", "River", "Fire"];
    await Promise.all(names.map(async n => { try { this.buf[n] = await this.ctx.decodeAudioData(await (await fetch(`audio/${n}.mp3`)).arrayBuffer()); } catch { /* ohne diesen Ton weiter */ } }));
    this.loops = {}; for (const n of ["ForestDay", "ForestNight", "River", "Fire"]) if (this.buf[n]) { const s = this.ctx.createBufferSource(), g = this.ctx.createGain(); s.buffer = this.buf[n]; s.loop = true; g.gain.value = 0; s.connect(g).connect(this.nature); s.start(); this.loops[n] = g; }
  }
  /** Regen: gefiltertes Rauschen, braucht keine Datei. */
  rain(v) {
    if (!this.ctx || (!this.rainG && v < .01)) return;
    if (!this.rainG) { const c = this.ctx, b = c.createBuffer(1, c.sampleRate * 4, c.sampleRate), d = b.getChannelData(0); let p = 0; for (let i = 0; i < d.length; i++) { const w = Math.random() * 2 - 1; p = p * .86 + w * .14; d[i] = (p * 1.7 + w * .16) * (Math.random() < .0012 ? 2.4 : 1); } const s = c.createBufferSource(), f = this.rainF = c.createBiquadFilter(); f.type = "lowpass"; f.frequency.value = 6500; this.rainG = c.createGain(); this.rainG.gain.value = 0; s.buffer = b; s.loop = true; s.connect(f).connect(this.rainG).connect(this.nature); s.start(); }
    this.rainG.gain.setTargetAtTime(v, this.ctx.currentTime, .4); this.rainF.frequency.setTargetAtTime(this.under ? 1100 : 6500, this.ctx.currentTime, .2);
  }
  loop(n, v) { const g = this.loops?.[n]; if (g) g.gain.setTargetAtTime(v, this.ctx.currentTime, .3); }
  play(n, vol = 1, pan = 0) {
    this.last[n] = (this.last[n] || 0) + 1;
    if (!this.ctx) return;
    const list = this.buf[n] ? [n] : [1, 2, 3, 4].map(i => n + i).filter(k => this.buf[k]); if (!list.length) return;
    const s = this.ctx.createBufferSource(), g = this.ctx.createGain(); s.buffer = this.buf[list[Math.random() * list.length | 0]]; s.playbackRate.value = rnd(.94, 1.07); g.gain.value = vol;
    if (this.ctx.createStereoPanner) { const p = this.ctx.createStereoPanner(); p.pan.value = clamp(pan, -.8, .8); s.connect(g).connect(p).connect(this.fx); } else s.connect(g).connect(this.fx);
    s.start();
  }
}

export class Game {
  constructor(renderer, assets, terrain, world, ui) {
    Object.assign(this, { renderer, a: assets, t: terrain, w: world, ui });
    this.cam = new THREE.PerspectiveCamera(75, 1, .08, 700); this.cam.rotation.order = "YXZ";
    this.keys = new Set(); this.sound = new Sound(); this.sens = .12; this.move = [0, 0]; this.running = false; this.menu = true;
    this.effects = []; this.actors = []; this.drops = []; this.wild = terrain.trees.length; this.village = new Village(this); this.map = new WorldMap(this); this.post = new Post(renderer); this.weather = new Weather(this); this.animals = new Animals(this); this.#hands(); this.#ghost(); this.reset();
  }

  reset() {
    this.inv = Array(32).fill(null); this.level = 1; this.xp = 0; this.count = {}; this.hot = 0; this.stamina = 100; this.hour = 9; this.clock = 9;
    this.x = 0; this.y = 0; this.z = this.t.height(0, 0); this.vz = 0; this.vx = this.vy = 0; this.yaw = 30; this.pitch = -4; this.ground = true;
    this.placing = ""; this.plan = null; this.planDone = false; this.placeYaw = 0; this.swing = -1; this.reach = -1; this.shake = 0; this.walk = 0; this.stepD = 0; this.idle = 0; this.sway = [0, 0]; this.auto = 0; this.focus = null; this.storage = null;
  }

  // ================================================================ Haende (eigene Szene, liegt immer vor der Welt)
  #hands() {
    this.vm = new THREE.Scene(); this.vmCam = new THREE.PerspectiveCamera(58, 1, .02, 5);
    this.vmSun = new THREE.DirectionalLight(0xffffff, 2.6); this.vmHemi = new THREE.HemisphereLight(0xcfdcec, 0x5a5640, 1.1); this.vm.add(this.vmSun, this.vmHemi);
    const root = new THREE.Group(); root.rotation.y = Math.PI / 2; this.vm.add(root); // Unreal-Blickrichtung +X auf Kamera -Z
    this.right = new THREE.Group(); this.left = new THREE.Group(); root.add(this.right, this.left);
    const add = (p, id) => { const m = this.a.mesh(id); m.castShadow = m.receiveShadow = false; m.frustumCulled = false; p.add(m); return m; };
    this.handR = add(this.right, "HandR"); this.gripR = add(this.right, "GripR"); this.handL = add(this.left, "HandL");
    this.tools = Object.fromEntries(["StoneHatchet", "StoneAxe", "WoodHammer"].map(id => { const m = add(this.right, id); v3(9.6, -2.7, 0, m.position); return [id, m]; }));
    const t = this.torch = new THREE.Group(), stick = new THREE.Mesh(new THREE.CylinderGeometry(.017, .014, .44, 10), this.a.mat[7].clone()), wrap = new THREE.Mesh(new THREE.CylinderGeometry(.031, .024, .085, 12), this.a.mat[11].clone()); for (const m of [stick, wrap]) { m.material.vertexColors = false; m.material.color.set(m === wrap ? "#5a4a38" : "#a98d70"); } stick.position.y = .11; wrap.position.y = .34;
    this.torchF = add(t, "Flame"); this.torchF.position.y = .33; t.add(stick, wrap); v3(9.6, -2.7, 0, t.position); this.right.add(t); this.vmFire = new THREE.PointLight(0xff9a48, 0, 3, 1.4); this.vm.add(this.vmFire);
  }
  #poseHands(dt) {
    const held = this.held(), tool = !!held?.time && (held.tree > 0 || held.rock > 0), speed = Math.hypot(this.vx, this.vy), walk = this.ground ? clamp(speed / 330, 0, 1.6) : 0;
    for (const [id, m] of Object.entries(this.tools)) m.visible = tool && held.id === id;
    const lit = held?.id === "Torch"; this.torch.visible = lit; this.gripR.visible = tool || lit; this.handR.visible = !(tool || lit);
    const fl = .85 + .12 * Math.sin(time.value * 13) + .08 * Math.sin(time.value * 29 + 1); this.torchF.scale.set(.27, .30 * fl, .27); this.torchF.rotation.y = time.value * 2; this.vmFire.intensity = lit ? .55 * fl : 0; if (lit) { this.torchF.getWorldPosition(this.vmFire.position); this.vmFire.position.y += .1; }
    const T = this.w.torch, a0 = this.yaw * Math.PI / 180; T.intensity = lit ? 36 * fl * (1.15 - .75 * (this.w.day ?? 0)) : 0; v3(this.x + Math.cos(a0) * 55 - Math.sin(a0) * 35, this.y + Math.sin(a0) * 55 + Math.cos(a0) * 35, this.z + 185, T.position);
    this.idle += dt; this.walk += dt * speed / 330 * 8.2;
    const by = Math.sin(this.walk * .5) * .9 * walk, bz = -Math.abs(Math.cos(this.walk * .5)) * 1.3 * walk + Math.sin(this.idle * 1.6) * .25;
    this.shake += -this.shake * Math.min(1, dt * 11);
    let p = tool ? [33, 17, -19] : lit ? [44, 25, -30] : [34, 19, -24], r = tool ? [-4, -9, 8] : lit ? [-14, -6, 14] : [16, -14, 10];
    if (this.swing >= 0) {
      const K = tool ? [[0, 0, 0, 0, 0, 0, 0], [.3, -7, 9, 13, 48, 14, 22], [.48, 13, -9, 1, -52, -20, -30], [.58, 11, -8, 0, -47, -18, -27], [1, 0, 0, 0, 0, 0, 0]] : [[0, 0, 0, 0, 0, 0, 0], [.25, -9, 3, 2, 4, 6, 0], [.48, 20, -9, 8, -6, -12, -14], [1, 0, 0, 0, 0, 0, 0]];
      const t = clamp(this.swing / this.swingLen, 0, 1), i = Math.max(0, K.findIndex(k => t <= k[0]) - 1), a0 = (t - K[i][0]) / (K[i + 1][0] - K[i][0]), a = i === 1 ? a0 * a0 : a0 * a0 * (3 - 2 * a0);
      for (let k = 0; k < 3; k++) { p[k] += lerp(K[i][k + 1], K[i + 1][k + 1], a); r[k] += lerp(K[i][k + 4], K[i + 1][k + 4], a); }
    }
    const [sx, sy] = this.sway;
    v3(p[0] - this.shake * 2, p[1] + sx * .35 + by, p[2] + sy * .35 + bz, this.right.position); rot(r[0] + sy * .8 + this.shake * 5, r[1] + sx * .8, r[2] + sx * 1.2, this.right.quaternion);
    p = [34, -19, tool ? -30 : -25]; r = [16, 14, -10];
    if (this.reach >= 0) { this.reach += dt; const a = Math.sin(clamp(this.reach / .45, 0, 1) * Math.PI); p = [p[0] + 20 * a, p[1] + 12 * a, p[2] + 7 * a]; r = [r[0] - 22 * a, r[1] + 6 * a, r[2] + 34 * a]; if (this.reach > .45) this.reach = -1; }
    v3(p[0], p[1] + sx * .35 + by, p[2] + sy * .35 - Math.abs(Math.sin(this.walk * .5)) * 1.3 * walk, this.left.position); rot(...r, this.left.quaternion);
  }

  held() { return itemOf[this.inv[this.hot]?.id] ?? null; }
  eye() { return [this.x, this.y, this.z + EYE + Math.sin(this.walk) * 1.4 * Math.min(1, Math.hypot(this.vx, this.vy) / 330)]; }
  dir() { const p = this.pitch * Math.PI / 180, y = this.yaw * Math.PI / 180; return [Math.cos(p) * Math.cos(y), Math.cos(p) * Math.sin(y), Math.sin(p)]; }
  say(text, icon) { this.ui.toast(text, icon); }
  look(dx, dy) { const s = this.sens; this.yaw += dx * s; this.pitch = clamp(this.pitch - dy * s, -85, 85); this.sway[0] = clamp(this.sway[0] - dx * .05, -4, 4); this.sway[1] = clamp(this.sway[1] + dy * .05, -4, 4); }

  // ================================================================ Bewegung und Kollision
  #boxes(near, fn) {
    for (const p of this.w.pieces) {
      if (Math.abs(p.at[0] - this.x) > near || Math.abs(p.at[1] - this.y) > near) continue;
      for (const b of this.a.boxes[p.id]) fn(p, b, p.at, p.yaw);
      const d = buildOf[p.id];
      if (d.door && !p.open) { const o = rotZ(d.hinge, p.yaw); for (const b of this.a.boxes[p.id + ".Leaf"]) fn(p, b, [p.at[0] + o[0], p.at[1] + o[1], p.at[2] + o[2]], p.yaw); }
    }
  }
  #collide() {
    const R = 32; let support = this.t.height(this.x, this.y), wood = false;
    const circle = (x, y, r) => { const dx = this.x - x, dy = this.y - y, d = Math.hypot(dx, dy), m = r + R; if (d < m && d > .01) { this.x = x + dx / d * m; this.y = y + dy / d * m; } };
    for (const s of this.nearTrees ?? []) if (!s.gone) circle(s.x, s.y, TRUNK_RADIUS[s.v] * s.s);
    for (const b of this.t.boulders) if (!b.gone && Math.abs(b.x - this.x) < 250 && Math.abs(b.y - this.y) < 250 && this.z < b.z + 75 * b.s) circle(b.x, b.y, 88 * b.s);
    this.#boxes(800, (p, b, at, yaw) => {
      const l = rotZ([this.x - at[0], this.y - at[1], 0], -yaw), z = this.z - at[2];
      if (Math.abs(b[11]) > .01) { // Dachschraege: nur von oben begehbar
        const u = (l[1] - b[1]) / b[10];
        if (Math.abs(l[0] - b[0]) < b[3] && Math.abs(u) < b[4]) { const top = b[2] + u * b[11] + b[5] / Math.abs(b[10]) + 8; if (z > top - 45) { support = Math.max(support, at[2] + top); wood = true; } }
        return;
      }
      const turned = Math.abs(b[6]) < .5, hx = turned ? b[4] : b[3], hy = turned ? b[3] : b[4], dx = l[0] - b[0], dy = l[1] - b[1], top = b[2] + b[5], low = b[2] - b[5];
      if (Math.abs(dx) > hx + R || Math.abs(dy) > hy + R) return;
      if (z + 46 >= top) { if (Math.abs(dx) < hx + 14 && Math.abs(dy) < hy + 14 && at[2] + top > support) { support = at[2] + top; wood = true; } return; }
      if (z + 176 <= low) return;
      const cx = clamp(dx, -hx, hx), cy = clamp(dy, -hy, hy); let ox = dx - cx, oy = dy - cy, d = Math.hypot(ox, oy);
      if (d >= R) return;
      let push;
      if (d < .01) push = hx - Math.abs(dx) < hy - Math.abs(dy) ? [Math.sign(dx || 1) * (hx - Math.abs(dx) + R), 0] : [0, Math.sign(dy || 1) * (hy - Math.abs(dy) + R)];
      else push = [ox / d * (R - d), oy / d * (R - d)];
      const w = rotZ([...push, 0], yaw); this.x += w[0]; this.y += w[1];
    });
    return [support, wood];
  }
  #walk(dt) {
    const k = this.keys, on = c => k.has(c) ? 1 : 0; let f = on("KeyW") + on("ArrowUp") - on("KeyS") - on("ArrowDown") + this.move[1], r = on("KeyD") + on("ArrowRight") - on("KeyA") - on("ArrowLeft") + this.move[0];
    const len = Math.hypot(f, r); if (len > 1) { f /= len; r /= len; }
    const depth = clamp(-this.z / 110, 0, 1), sprint = (on("ShiftLeft") || on("ShiftRight") || (this.ui.touch && len > .95)) && f > .3 && this.stamina > 1 && depth < .3;
    this.stamina = clamp(this.stamina + dt * (sprint ? -11 : 9), 0, 100);
    const v = (sprint ? 580 : 330) * lerp(1, .42, depth), a = this.yaw * Math.PI / 180, wx = (Math.cos(a) * f - Math.sin(a) * r) * v, wy = (Math.sin(a) * f + Math.cos(a) * r) * v, acc = Math.min(1, dt * (this.ground ? 11 : 2.5));
    this.vx += (wx - this.vx) * acc; this.vy += (wy - this.vy) * acc;
    this.x = clamp(this.x + this.vx * dt, -PLAY, PLAY); this.y = clamp(this.y + this.vy * dt, -PLAY, PLAY);
    if (this.jump && this.ground) { this.vz = 440; this.ground = false; } this.jump = false;
    const [s, wood] = this.#collide();
    this.vz -= 980 * dt; const fall = this.z + this.vz * dt;
    if (fall <= s || (this.ground && this.z - s < 30 && this.vz <= 0)) { this.z = fall < s ? (this.z < s ? Math.min(s, this.z + Math.max(260 * dt, (s - this.z) * dt * 14)) : s) : Math.max(s, this.z - 420 * dt); this.vz = 0; this.ground = true; }
    else { this.z = fall; this.ground = false; }
    if (this.ground) this.stepD += Math.hypot(this.vx, this.vy) * dt;
    if (this.stepD > (sprint ? 185 : 140)) { this.stepD = 0; this.sound.play(this.z < 0 ? "Splash" : wood ? "WoodStep" : "Step", .4); }
  }

  // ================================================================ Zielen
  #ray(eye, dir, range) {
    let best = range, hit = null, last = 0;
    for (let d = 0; d <= range; d += 12) { if (eye[2] + dir[2] * d < this.t.height(eye[0] + dir[0] * d, eye[1] + dir[1] * d)) { best = (last + d) / 2; break; } last = d; }
    const test = (p, b, at, yaw) => {
      const o = rotZ([eye[0] - at[0], eye[1] - at[1], 0], -yaw), v = rotZ([dir[0], dir[1], 0], -yaw), O = [o[0] - b[0], o[1] - b[1], eye[2] - at[2] - b[2]], D = [v[0], v[1], dir[2]];
      const X = b.slice(6, 9), Y = b.slice(9, 12), Z = [X[1] * Y[2] - X[2] * Y[1], X[2] * Y[0] - X[0] * Y[2], X[0] * Y[1] - X[1] * Y[0]]; let t0 = 0, t1 = best;
      for (const [A, h] of [[X, b[3]], [Y, b[4]], [Z, b[5]]]) {
        const s = O[0] * A[0] + O[1] * A[1] + O[2] * A[2], e = D[0] * A[0] + D[1] * A[1] + D[2] * A[2];
        if (Math.abs(e) < 1e-7) { if (Math.abs(s) > h) return; continue; }
        const a = (-h - s) / e, c = (h - s) / e; t0 = Math.max(t0, Math.min(a, c)); t1 = Math.min(t1, Math.max(a, c));
      }
      if (t0 <= t1 && t0 < best) { best = t0; hit = p; }
    };
    this.#boxes(range + 500, test);
    return { at: eye.map((e, i) => e + dir[i] * best), piece: hit, dist: best };
  }
  chopTarget() {
    const [ex, ey, ez] = this.eye(), d = this.dir(), l = Math.hypot(d[0], d[1]) || 1, fx = d[0] / l, fy = d[1] / l; let best = 200, out = null;
    for (const t of this.nearTrees ?? []) {
      if (t.gone) continue;
      const dx = t.x - ex, dy = t.y - ey, r = TRUNK_RADIUS[t.v] * t.s, dist = Math.hypot(dx, dy);
      if (dist - r > best || dx * fx + dy * fy <= 0 || Math.abs(dx * fy - dy * fx) > r + 28) continue;
      best = dist - r; const n = [-dx / dist, -dy / dist, 0]; out = { tree: t, n, p: [t.x + n[0] * r, t.y + n[1] * r, clamp(ez - 45 + d[2] * 90, t.z + 35, t.z + 190)] };
    }
    for (const b of this.t.boulders) {
      if (b.gone || Math.abs(b.x - ex) > 500 || Math.abs(b.y - ey) > 500) continue;
      const to = [b.x - ex, b.y - ey, b.z + 30 * b.s - ez], R = 95 * b.s, along = to[0] * d[0] + to[1] * d[1] + to[2] * d[2], D = Math.hypot(...to);
      if (along <= 0 || D - R > best || Math.hypot(...to.map((v, i) => v - d[i] * along)) > R) continue;
      best = D - R; const n = to.map(v => -v / D); out = { rock: b, n, p: [ex + to[0] + n[0] * R * .8, ey + to[1] + n[1] * R * .8, ez + to[2] + n[2] * R * .8] };
    }
    return out;
  }
  #findFocus() {
    const e = this.eye(), d = this.dir(); let best = .8, out = null;
    if (this.village.list.length) for (const v of this.village.list) { if (v.hidden) continue; const x = v.x - e[0], y = v.y - e[1], D = Math.hypot(x, y), l = Math.hypot(d[0], d[1]) || 1; if (D < 260 && (x * d[0] + y * d[1]) / D / l > .955) return { person: v }; }
    const see = (x, y, z, f) => { const v = [x - e[0], y - e[1], z - e[2]], D = Math.hypot(...v); if (D > 270) return; const s = (v[0] * d[0] + v[1] * d[1] + v[2] * d[2]) / Math.max(D, 1) - D * .0002; if (s > best) { best = s; out = f; } };
    for (const s of this.t.pickups) if (!s.gone && Math.abs(s.x - e[0]) < 270 && Math.abs(s.y - e[1]) < 270) see(s.x, s.y, s.z + (s.v === 3 ? 35 : 8), { pickup: s });
    for (const o of this.drops) if (o.delay <= 0) see(o.at[0], o.at[1], o.at[2] + 14, { drop: o });
    if (out) return out;
    const h = this.#ray(e, d, 330); if (h.piece) return { piece: h.piece };
    for (const p of this.w.pieces) if (p.open) { const m = rotZ([buildOf[p.id].hinge[0] + 50, buildOf[p.id].hinge[1], 110], p.yaw); see(p.at[0] + m[0], p.at[1] + m[1], p.at[2] + m[2], { piece: p }); }
    return out;
  }
  #updateFocus() {
    this.prompt = ""; this.health = -1; this.focus = null; if (this.placing) return;
    if (this.wreck) { const h = this.#ray(this.eye(), this.dir(), 900); this.focus = h.piece ? { piece: h.piece } : null; return; }
    const f = this.focus = this.#findFocus(), held = this.held(), E = this.ui.touch ? "" : "[E]  ";
    if (f?.person) this.prompt = `${E}Mit ${f.person.name} sprechen`;
    else if (f?.pickup) this.prompt = `${E}${nameOf(PICK[f.pickup.v][0])} sammeln`;
    else if (f?.drop) this.prompt = `${E}${nameOf(f.drop.id)} x${f.drop.n} aufheben`;
    else if (f?.piece) {
      const d = buildOf[f.piece.id];
      this.prompt = d.storage ? E + "Lager öffnen" : d.door ? E + (f.piece.open ? "Schließen" : "Öffnen") : d.bench ? E + "Werkbank benutzen" : d.fire ? E + "Rasten und speichern" : d.bed ? E + (this.tired() ? "Schlafen bis zum Morgen" : "Bett, schlafen ab 18 Uhr") : "";
      if (held?.id === "WoodHammer" && !this.ui.touch) this.prompt += `${this.prompt ? "     " : ""}[X]  ${d.name} zurückbauen`;
    }
    if (held?.id === "Pinecone" && !this.prompt) this.prompt = this.ui.touch ? "Schlag: Fichte pflanzen" : "[Linke Maustaste]  Fichte pflanzen";
    if (!f || f.piece) {
      const c = this.chopTarget(), M = this.ui.touch ? "" : "[Linke Maustaste]  ";
      if (c?.tree) { this.health = (c.tree.hp ?? maxTree(c.tree)) / maxTree(c.tree); this.prompt ||= held?.tree > 5 ? M + "Baum fällen" : "Du brauchst ein Beil oder eine Axt"; }
      else if (c?.rock) { this.health = (c.rock.hp ?? maxRock(c.rock)) / maxRock(c.rock); this.prompt ||= held?.rock > 10 ? M + "Fels zerlegen" : "Mit dem Holzhammer zerlegst du Felsen"; }
    }
  }

  // ================================================================ Sammeln und Schlagen
  tally(key, n = 1) { this.count[key] = (this.count[key] || 0) + n; }
  goal() { return GOALS.find(g => (this.count[g.key] || 0) < g.need); }
  gainXp(n) {
    this.xp += n; let up = false;
    while (this.xp >= xpNeed(this.level)) { this.xp -= xpNeed(this.level); this.level++; up = true; this.ui.unlocks(this.level); }
    if (up) { this.sound.play("LevelUp", .8); this.ui.big(`Level ${this.level} erreicht`); }
  }
  interact() {
    const f = this.focus; if (!f) return; if (this.wreck) { this.dismantle(); return; }
    if (f.person) { this.village.hello(f.person); this.ui.open("village"); return; }
    if (f.pickup || f.drop) {
      const [id, n] = f.pickup ? PICK[f.pickup.v] : [f.drop.id, f.drop.n];
      if (!canFit(this.inv, id, n)) { this.say("Dein Inventar ist voll"); this.sound.play("Error", .6); return; }
      if (f.pickup) this.take(f.pickup); else this.#removeDrop(f.drop);
      this.focus = null; addItem(this.inv, id, n); this.reach = 0; this.sound.play("Pickup", .7); this.say(`+${n} ${nameOf(id)}`, id); this.tally("Gather." + id, n); this.gainXp(itemOf[id].xp * n); this.ui.dirty = true; return;
    }
    const p = f.piece, d = buildOf[p.id];
    if (d.storage) { this.storage = p; this.sound.play("Door", .7); this.ui.open("storage"); }
    else if (d.door) { this.reach = 0; p.open = !p.open; this.sound.play("Door", .8); }
    else if (d.bench) this.ui.open("inventory");
    else if (d.fire) { this.stamina = 100; this.save(true); }
    else if (d.bed) this.sleep();
  }
  take(s) { s.gone = true; s.back = this.clock + REGROW[s.v] * rnd(.85, 1.3); if (s.v === 3) this.w.bareBushes.push({ ...s, gone: false, of: s }); this.w.markDirty(); }
  #built(x, y, r) { return this.w.pieces.some(p => Math.abs(p.at[0] - x) < r && Math.abs(p.at[1] - y) < r); }
  /** Laeuft einmal pro Sekunde: Gesammeltes kommt wieder, junge Baeume werden groesser. */
  #regrow() {
    let dirty = false; const away = s => Math.abs(s.x - this.x) > 2600 || Math.abs(s.y - this.y) > 2600, drop = (l, s) => { const i = l.findIndex(o => o.of === s); if (i >= 0) l.splice(i, 1); };
    for (const s of this.t.pickups) if (s.gone && s.back < this.clock && away(s) && !this.#built(s.x, s.y, 260)) { s.gone = false; delete s.back; if (s.v === 3) drop(this.w.bareBushes, s); dirty = true; }
    for (const t of this.t.trees) {
      if (t.gone && t.back < this.clock) { if (this.#built(t.x, t.y, t.cared ? 500 : 4000) || Math.hypot(t.x - this.x, t.y - this.y) < 250) { t.back = this.clock + 12; continue; } t.gone = false; t.full ??= t.s; t.born = this.clock; delete t.back; delete t.cared; drop(this.w.stumps, t); dirty = true; }
      if (t.born !== undefined) { const k = clamp((this.clock - t.born) / GROW, 0, 1), s = t.full * (.09 + .91 * k); if (k >= 1 || s - t.s > .03 || t.s > s) { t.s = s; dirty = true; } if (k >= 1) delete t.born; }
    }
    if (dirty) { this.w.markDirty(); this.nearTick = 0; }
  }
  addTree(x, y, born, full, yaw) { const t = { x, y, z: this.t.height(x, y), yaw, s: full * .09, v: Math.abs(Math.round(x + y)) % 3, full, born, planted: true }; this.t.trees.push(t); this.w.treeSets[t.v].spawns.push(t); this.w.farSets[t.v].spawns.push(t); this.w.markDirty(); this.nearTick = 0; return t; }
  plant() {
    const e = this.eye(), d = this.dir(), h = this.#ray(e, d, 420), [x, y] = h.at, no = m => { this.say(m); this.sound.play("Error", .6); };
    if (h.dist >= 419 || h.piece) return no("Schau auf den Waldboden vor dir"); if (this.t.height(x, y) < 40) return no("Hier ist es zu nass"); if (this.#built(x, y, 330)) return no("Zu nah an einem Gebäude"); if (this.t.trees.some(t => !t.gone && Math.hypot(t.x - x, t.y - y) < 260) || Math.max(Math.abs(x), Math.abs(y)) > PLAY - 100) return no("Hier ist kein Platz für einen Baum");
    if (this.t.trees.length - this.wild >= 300) return no("Du hast schon 300 Bäume gepflanzt"); const s = this.inv[this.hot]; if (--s.n <= 0) this.inv[this.hot] = null; this.addTree(x, y, this.clock, rnd(.85, 1.15), rnd(0, 360)); this.reach = 0; this.sound.play("Step", .8); this.say("Fichte gepflanzt, in zwei Tagen ist sie groß", "Pinecone"); this.tally("Plant"); this.gainXp(4);
  }
  villageCenter() { const p = this.w.pieces; if (!p.length) return null; const f = p.find(q => buildOf[q.id].fire) ?? p[0]; return [f.at[0], f.at[1]]; }
  tired() { return this.hour >= 18 || this.hour < 5; }
  /** Bildschirm wird dunkel, die Uhr springt auf 6:30 Uhr am naechsten Morgen. */
  sleep() {
    if (this.sleeping) return; if (!this.tired()) { this.say("Du bist noch nicht müde. Schlafen kannst du ab 18 Uhr."); return; }
    this.sleeping = true; this.cancel(); this.hold = false; this.keys.clear(); this.move = [0, 0]; this.menu = true; this.ui.night(true);
    setTimeout(() => { const skip = (30.5 - this.hour) % 24; this.clock += skip; this.hour = 6.5; this.stamina = 100; this.tally("Sleep"); this.w.markDirty(); this.nearTick = 0; this.growT = 0; }, 1500);
    setTimeout(() => { this.ui.night(false); this.menu = false; this.sleeping = false; this.ui.big(`Guten Morgen, Tag ${Math.floor(this.clock / 24) + 1}`); this.save(true); }, 2900);
  }
  hit() {
    if (this.swing >= 0) return;
    if (this.inv[this.hot]?.id === "Pinecone") { this.hold = false; this.plant(); return; }
    const h = this.held(), tool = h && (h.tree > 0 || h.rock > 0); this.swingLen = (tool ? h.time : .55) * (this.stamina < 5 ? 1.6 : 1); if (tool) this.stamina = Math.max(0, this.stamina - 3.5);
    this.swing = 0; this.struck = false; this.sound.play("Swing", .5);
  }
  #impact() {
    const c = this.chopTarget(), h = this.held(); if (!c) return; this.shake = 1;
    const dmg = h ? (c.tree ? h.tree : h.rock) : 0; if (!dmg) { this.sound.play("Step", .6); return; }
    if (c.tree) {
      this.sound.play("Chop"); this.chips(c.p, c.n, 13, 240, .9, 0xb98a55); this.chips(c.p, c.n, 6, 180, 1, 0x4a3726);
      const t = c.tree; t.hp = (t.hp ?? maxTree(t)) - dmg;
      if (t.hp > 0) this.effects.push(this.#wobble(t)); else this.fell(t, this.dir());
    } else {
      this.sound.play("Rock"); this.chips(c.p, c.n, 12, 260, .8, 0x86857f); const b = c.rock; b.hp = (b.hp ?? maxRock(b)) - dmg;
      if (b.hp <= 0) {
        b.gone = true; delete b.hp; this.w.markDirty(); this.chips([b.x, b.y, b.z + 50], [0, 0, 1], 30, 380, 2.2, 0x7b7a75); const n = clamp(Math.round(b.s * 3), 2, 5);
        for (let i = 0; i < n; i++) { const a = 6.283 * i / n, x = b.x + 55 * Math.cos(a), y = b.y + 55 * Math.sin(a); this.drop("Stone", 4, [x, y, this.t.height(x, y)], a * 57.3); }
        this.say("Fels zerbrochen", "Stone"); this.gainXp(12);
      }
    }
  }
  #axisTo(d) { return new V(0, 1, 0).cross(new V(d[0], 0, d[1])).normalize(); }
  #wobble(t) {
    const d = this.dir(), axis = this.#axisTo(d), set = this.w.treeSets[t.v]; let s = 0;
    this.effects = this.effects.filter(e => e.tree !== t);
    const f = dt => { s += dt; set.tilt(t, axis, s > .7 ? 0 : .007 * Math.exp(-5 * s) * Math.sin(s * 34)); return s < .7 && !t.gone; }; f.tree = t; return f;
  }
  /** helper = true: ein Bewohner faellt, das Holz traegt er selbst und pflanzt nach. */
  fell(t, v, helper = false) {
    t.gone = true; delete t.hp; delete t.born; t.back = this.clock + (helper ? TREE_BACK_CARED : TREE_BACK) * rnd(.9, 1.3); if (helper) t.cared = true; this.addStump(t); this.w.markDirty();
    if (!helper) { this.tally("Fell"); this.say("Baum fällt!", "Wood"); this.gainXp(15); this.auto = Math.max(this.auto, 50); }
    const l = Math.hypot(v[0], v[1]) || 1, d = [v[0] / l, v[1] / l], H = TREE_HEIGHT[t.v] * t.s, m = this.a.mesh("Tree" + t.v), axis = this.#axisTo(d), base = rot(0, t.yaw, 0);
    v3(t.x, t.y, t.z + 25, m.position); m.scale.setScalar(t.s); m.quaternion.copy(base); m.frustumCulled = false; this.w.scene.add(m); const heard = clamp(1.1 - Math.hypot(t.x - this.x, t.y - this.y) / 6000, 0, 1); this.sound.play("TreeCreak", heard);
    const end = clamp(88 - Math.atan2(this.t.height(t.x + d[0] * H * .6, t.y + d[1] * H * .6) - t.z, H * .6) * 57.3, 50, 115) / 57.3, mine = [], n = clamp(Math.round(TRUNK_RADIUS[t.v] * t.s / 6), 2, 6);
    if (!helper) for (let i = 0; i < n; i++) { const o = rnd(-14, 14), x = t.x + d[0] * (150 + 125 * i) - d[1] * o, y = t.y + d[1] * (150 + 125 * i) + d[0] * o; mine.push(this.drop("Wood", 2, [x, y, this.t.height(x, y)], Math.atan2(d[1], d[0]) * 57.3 + rnd(-7, 7), 7)); }
    let a = .01, w = .05, rest = 0, down = false, crashed = false; const q = new THREE.Quaternion();
    this.effects.push(dt => {
      if (!down) {
        w += 1.5 * 980 / H * Math.sin(Math.max(a, .03)) * dt * 1.6; a += w * dt;
        if (a >= end) {
          a = end;
          if (w > .35) { if (!crashed) { crashed = true; const far = Math.hypot(t.x - this.x, t.y - this.y); this.sound.play("TreeCrash", clamp(1.2 - far / 5000, 0, 1)); if (far < 1500) this.shake = 1; for (const o of mine) o.delay = 0; for (let i = 1; i < 5; i++) { const x = t.x + d[0] * H * .2 * i, y = t.y + d[1] * H * .2 * i; this.chips([x, y, this.t.height(x, y) + 25], [0, 0, 1], 14, 330, 1.2, i % 2 ? 0x56422c : 0x44602a); } } w *= -.16; } else down = true;
        }
      } else { rest += dt; if (rest > 1.5) m.position.y -= .9 * dt; if (rest > 3.2) { this.w.scene.remove(m); return false; } }
      m.quaternion.copy(q.setFromAxisAngle(axis, a)).multiply(base); return true;
    });
  }
  addStump(t) { const k = t.s * TRUNK_RADIUS[t.v] / 25; this.w.stumps.push({ x: t.x, y: t.y, z: t.z, yaw: t.yaw, s: k, sz: clamp(k, .3, 1.2), v: 0, of: t }); }
  chips(p, n, count, speed, size, color) {
    const m = new THREE.InstancedMesh(this.a.geo.Chip, new THREE.MeshLambertMaterial({ color }), count); m.frustumCulled = false; this.w.scene.add(m);
    const c = Array.from({ length: count }, () => ({ p: v3(...p), v: v3((n[0] * .8 + rnd(-.8, .8)) * speed, (n[1] * .8 + rnd(-.8, .8)) * speed, (n[2] * .8 + rnd(-.3, 1.2)) * speed), r: new THREE.Euler(rnd(0, 6), rnd(0, 6), 0), w: rnd(-12, 12), s: size * rnd(.4, 1.3) })), M = new THREE.Matrix4(), q = new THREE.Quaternion(), s = new V(); let age = 0;
    const f = dt => { age += dt; const k = clamp((1.4 - age) / .4, 0, 1); c.forEach((o, i) => { o.v.y -= 9.8 * dt; o.p.addScaledVector(o.v, dt); const g = this.t.height(o.p.x * 100, o.p.z * 100) / 100 + .02; if (o.p.y < g) { o.p.y = g; o.v.set(0, 0, 0); o.w = 0; } o.r.x += o.w * dt; o.r.y += o.w * .7 * dt; m.setMatrixAt(i, M.compose(o.p, q.setFromEuler(o.r), s.setScalar(o.s * k))); }); m.instanceMatrix.needsUpdate = true; if (age < 1.4) return true; this.w.scene.remove(m); m.material.dispose(); m.dispose(); return false; };
    f(0); this.effects.push(f);
  }
  drop(id, n, at, yaw, delay = 0) {
    const mesh = this.a.mesh(id === "Wood" ? "Log" : id === "Plank" ? "Plank" : "Bundle"); v3(...at, mesh.position); rot(0, yaw, 0, mesh.quaternion); mesh.visible = delay <= 0; this.w.scene.add(mesh);
    const o = { id, n, at, yaw, delay, mesh }; this.drops.push(o); return o;
  }
  #removeDrop(o) { this.w.scene.remove(o.mesh); this.drops.splice(this.drops.indexOf(o), 1); }
  #front(d) { const a = this.yaw * Math.PI / 180, x = this.x + Math.cos(a) * d, y = this.y + Math.sin(a) * d; return [x, y, Math.max(this.t.height(x, y), this.z)]; }
  give(id, n) { const r = addItem(this.inv, id, n); if (r) { this.drop(id, r, this.#front(90), this.yaw); this.say("Inventar voll, Rest liegt am Boden"); } this.ui.dirty = true; }
  throwSlot(inv, i) { const s = inv[i]; if (!s) return; inv[i] = null; this.drop(s.id, s.n, this.#front(110), this.yaw); this.sound.play("Pickup", .6); }
  eat(i) {
    const s = this.inv[i], e = { Berry: 25, Mushroom: 15 }[s?.id]; if (!e) return; if (this.stamina >= 99) { this.say("Deine Ausdauer ist voll"); return; }
    this.stamina = Math.min(100, this.stamina + e); if (--s.n <= 0) this.inv[i] = null; this.sound.play("Eat", .7);
  }
  /** Beutel und alle Lagerhaeuser im Umkreis von 60 Metern. */
  stock() { return [this.inv, ...this.w.pieces.filter(p => p.store && Math.hypot(p.at[0] - this.x, p.at[1] - this.y) < 6000).map(p => p.store)]; }
  have(id) { return haveAll(this.stock(), id); }
  affords(cost) { return canPayAll(this.stock(), cost); }
  bench() { return this.w.pieces.some(p => buildOf[p.id].bench && Math.hypot(p.at[0] - this.x, p.at[1] - this.y) < 450); }
  make(id) {
    const r = recipeOf[id]; if (r.level > this.level) return; const n = craft(this.stock(), r, this.bench());
    if (!n) { this.say(this.affords(r.cost) ? "Kein Platz im Inventar" : "Dir fehlt Material"); this.sound.play("Error", .6); return; }
    this.sound.play("Craft", .8); this.say(`+${n} ${nameOf(r.out)} hergestellt`, r.out); this.tally("Craft." + r.out, n);
    if (itemOf[r.out].tree > 0) { // neues Werkzeug in die Schnellleiste und in die Hand
      let i = this.inv.findLastIndex(s => s?.id === r.out); if (i >= 8) { const h = this.inv.findIndex((s, k) => k < 8 && !(itemOf[s?.id]?.tree > 0)); if (h >= 0) { moveSlot(this.inv, i, this.inv, h); i = h; } } if (i < 8) this.hot = i;
    }
    this.gainXp(r.xp);
  }

  // ================================================================ Bauen
  #ghost() { this.ghost = new THREE.Group(); this.ghost.visible = false; this.w.scene.add(this.ghost); this.gMat = [0x2fe05a, 0xff3a24].map(color => new THREE.MeshBasicMaterial({ color, transparent: true, opacity: .4, depthWrite: false })); }
  select(id) { if (buildOf[id].level > this.level) return; this.wreck = false; this.placing = id; this.placeYaw = Math.round((this.yaw - 90) / 15) * 15; this.ghostId = ""; this.ui.close(); }
  cancel() { this.placing = ""; this.wreck = false; this.ghost.visible = false; }
  turn(n) { this.placeYaw = (this.placeYaw + n * (buildOf[this.placing].snap === "free" ? 15 : 90) + 720) % 360; }
  #updateGhost() {
    if (!this.placing || this.menu) { this.ghost.visible = false; return; }
    const d = buildOf[this.placing], eye = this.eye(), dir = this.dir(), h = this.#ray(eye, dir, d.h[0] > 160 ? 1000 : 750), aim = h.dist < (d.h[0] > 160 ? 999 : 749) ? h.at : eye.map((e, i) => e + dir[i] * 480);
    this.spot = place(d, { eye, dir, aim, yaw: this.placeYaw, feet: [this.x, this.y, this.z] }, this.w.pieces, this.t, (def, at, yaw) => this.#treeIn(def, at, yaw));
    const ok = !this.spot.error && this.affords(d.cost), key = this.placing + ok;
    if (this.ghostId !== key) { this.ghostId = key; this.ghost.clear(); const m = this.gMat[ok ? 0 : 1]; this.ghost.add(this.a.mesh(d.id, m)); if (d.door) { const l = this.a.mesh(d.id + ".Leaf", m); v3(...d.hinge, l.position); this.ghost.add(l); } }
    v3(...this.spot.at, this.ghost.position); rot(0, this.spot.yaw, 0, this.ghost.quaternion); this.ghost.visible = true;
  }
  #treeIn(d, at, yaw) {
    return this.t.trees.some(t => !t.gone && Math.abs(t.x - at[0]) < 600 && Math.abs(t.y - at[1]) < 600 && hitsCircle(d, at, yaw, t.x, t.y, t.z, TRUNK_RADIUS[t.v] * t.s + 10, 800))
      || this.t.boulders.some(b => !b.gone && Math.abs(b.x - at[0]) < 700 && Math.abs(b.y - at[1]) < 700 && hitsCircle(d, at, yaw, b.x, b.y, b.z, 85 * b.s, 90 * b.s));
  }
  put() {
    const d = buildOf[this.placing]; this.#updateGhost(); const bad = m => { this.say(m); this.sound.play("Error", .6); };
    if (this.spot.error) return bad(ERRORS[this.spot.error]); if (!payAll(this.stock(), d.cost)) return bad("Dir fehlt Material");
    const p = { id: d.id, at: [...this.spot.at], yaw: this.spot.yaw, open: false }; if (d.storage) p.store = Array(d.storage).fill(null);
    this.addPiece(p, (d.h[0] > 160 ? 2 : 1) * (this.held()?.id === "WoodHammer" ? .7 : 1.3)); this.latest = p; if (this.plan?.id === d.id) this.setPlan(d.id, this.plan.n - 1); this.tally("Build." + d.id); this.swingLen = .6; this.swing = 0; this.struck = true; this.gainXp(d.xp); this.auto = Math.max(this.auto, 80); this.ui.dirty = true;
    if (d.snap === "free" && !this.affords(d.cost)) this.cancel();
  }
  addPiece(p, build = 0) {
    const d = buildOf[p.id], g = new THREE.Group(), body = this.a.mesh(p.id); g.add(body); v3(...p.at, g.position); rot(0, p.yaw, 0, g.quaternion);
    const act = { p, g, d, angle: p.open ? 100 : 0, build, total: build, knock: 0 };
    if (d.door) { act.leaf = this.a.mesh(p.id + ".Leaf"); v3(...d.hinge, act.leaf.position); g.add(act.leaf); }
    if (d.fire) { act.flames = [0, 1, 2].map(() => { const f = this.a.mesh("Flame"); f.castShadow = f.receiveShadow = false; g.add(f); return f; }); }
    if (build) g.scale.y = .05; this.w.scene.add(g); this.w.pieces.push(p); this.actors.push(act); this.w.dirtyGrass(p.at); this.#pose(act, 0);
  }
  /** Was ein Bauteil beim Rueckbau bringt: Bausaetze ganz, Baumaterial zur Haelfte. */
  refund(p, full) { const c = Object.entries(buildOf[p.id].cost); return Object.fromEntries(c.map(([id, n]) => [id, full || (c.length === 1 && n === 1) ? n : Math.floor(n / 2)]).filter(([, n]) => n)); }
  /** Leerer Text = darf zurueckgebaut werden. */
  stuck(p) { return p.store?.some(Boolean) ? "Räume zuerst das Lager leer" : p.id === "Cabin" && this.w.pieces.some(o => o.id === "Bed" && Math.hypot(o.at[0] - p.at[0], o.at[1] - p.at[1]) < 230 && Math.abs(o.at[2] - p.at[2]) < 30) ? "Erst das Bett darin abbauen" : carries(this.w.pieces.indexOf(p), this.w.pieces) ? "Erst abbauen, was darauf steht" : ""; }
  dismantle(p = this.focus?.piece, full = false) {
    if (!p) return false; const why = this.stuck(p); if (why) { this.say(why); this.sound.play("Error", .6); return false; }
    const back = Object.entries(this.refund(p, full)), i = this.w.pieces.indexOf(p); this.w.pieces.splice(i, 1);
    const [a] = this.actors.splice(this.actors.findIndex(x => x.p === p), 1); this.w.scene.remove(a.g); this.w.dirtyGrass(p.at); this.focus = null; if (this.latest === p) this.latest = null;
    const m = rotZ(a.d.c, p.yaw); this.chips(p.at.map((v, k) => v + m[k]), [0, 0, 1], 26, 300, 1.6, 0x8c6540); this.sound.play("Dismantle");
    for (const [id, n] of back) { this.give(id, n); this.say(`+${n} ${nameOf(id)} zurück`, id); }
    this.auto = Math.max(this.auto, 50); return true;
  }
  /** Zuletzt gesetztes Bauteil zuruecknehmen: volles Material, dafuer auch die XP zurueck. */
  undo() { const p = this.latest; if (!p) return; const d = buildOf[p.id]; if (this.dismantle(p, true)) { this.xp = Math.max(0, this.xp - d.xp); this.tally("Build." + d.id, -1); } }
  // ---- Sammelliste: ein Bauteil merken und sehen, was noch fehlt
  setPlan(id, n = 1) { this.plan = id && n > 0 ? { id, n: Math.min(20, n) } : null; this.planDone = false; }
  /** Zeilen fuer die Sammelliste. Bausaetze werden in ihre Zutaten zerlegt. */
  planRows() {
    const need = {}, make = []; if (!this.plan) return { rows: [], make };
    for (const [id, k] of Object.entries(buildOf[this.plan.id].cost)) { const kit = /Kit$/.test(id) ? recipeOf["R." + (id === "CampKit" ? "Camp" : "Workbench")] : null, n = k * this.plan.n; if (!kit) { need[id] = (need[id] || 0) + n; continue; } const miss = n - this.have(id); if (miss > 0) { make.push(id); for (const [i, c] of Object.entries(kit.cost)) need[i] = (need[i] || 0) + c * miss; } }
    const per = this.bench() ? 6 : 4, HINT = { Wood: "Bäume fällen", Stone: "am Boden oder aus Felsen", Fiber: "hohe gelbe Gräser", Branch: "liegen am Waldboden" };
    const rows = Object.entries(need).map(([id, n]) => { const have = this.have(id), miss = Math.max(0, n - have); return { id, n, have: Math.min(have, n), miss, hint: !miss ? "" : id === "Plank" ? `${Math.ceil(miss / per)} Holz extra, dann herstellen${this.ui.touch ? "" : " (I)"}` : HINT[id] ?? "" }; });
    return { rows, make };
  }
  startWreck() { this.cancel(); this.wreck = true; this.ui.close(); }
  #mark() {
    const p = this.wreck && !this.menu ? this.focus?.piece : null; if (p === this.marked) return; this.marked = p; this.markG ??= new THREE.Group(); this.markG.clear(); this.w.scene.add(this.markG); if (!p) return;
    const d = buildOf[p.id], m = this.markMat ??= new THREE.MeshBasicMaterial({ color: 0xff3a24, transparent: true, opacity: .45, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -2, polygonOffsetUnits: -2 });
    this.markG.add(this.a.mesh(d.id, m)); if (d.door) { const l = this.a.mesh(d.id + ".Leaf", m); v3(...d.hinge, l.position); rot(0, p.open ? 100 : 0, 0, l.quaternion); this.markG.add(l); }
    v3(...p.at, this.markG.position); rot(0, p.yaw, 0, this.markG.quaternion);
  }
  #pose(a, dt) {
    if (a.build > 0) {
      a.build -= dt; a.knock -= dt; const t = clamp(1 - a.build / a.total, 0, 1), f = t * 4 % 1, k = clamp(f / .45, 0, 1); a.g.scale.y = clamp((Math.floor(t * 4) + k * k * (3 - 2 * k)) / 4, .05, 1);
      if (a.knock <= 0) { a.knock = a.total / 4; const o = rotZ([rnd(-1, 1) * a.d.h[0], rnd(-1, 1) * a.d.h[1], Math.max(0, a.d.c[2] + a.d.h[2] * (2 * t - 1))], a.p.yaw); this.chips(a.p.at.map((v, i) => v + o[i]), [0, 0, 1], 7, 170, .7, 0xb98a55); this.sound.play("Hammer", .8); }
      if (a.build <= 0) a.g.scale.y = 1;
    }
    if (a.leaf) { a.angle += ((a.p.open ? 100 : 0) - a.angle) * Math.min(1, dt * 5); rot(0, a.angle, 0, a.leaf.quaternion); }
    a.flames?.forEach((f, i) => { const s = time.value * (7 + 1.7 * i) + 2.1 * i; f.visible = a.build <= 0; v3(i ? 11 * Math.cos(2.5 * i) : 0, i ? 11 * Math.sin(2.5 * i) : 0, 5, f.position); rot(6 * Math.sin(s * .7), time.value * 60 + 120 * i, 6 * Math.cos(s * .9), f.quaternion); f.scale.set(.85, (i ? .68 : 1) * (.85 + .2 * Math.sin(s)), .85); });
  }
  #fires() {
    const list = this.actors.filter(a => a.flames && a.build <= 0).map(a => ({ a, d: Math.hypot(a.p.at[0] - this.x, a.p.at[1] - this.y) })).sort((p, q) => p.d - q.d);
    this.w.fires.forEach((l, i) => { const f = list[i]; l.intensity = f && f.d < 6000 ? 30 * (.75 + .18 * Math.sin(time.value * 11 + i) + .12 * Math.sin(time.value * 23.7)) : 0; if (f) v3(f.a.p.at[0], f.a.p.at[1], f.a.p.at[2] + 75, l.position); });
    return list[0]?.d ?? 1e9;
  }

  // ================================================================ Bild fuer Bild
  update(dt) {
    dt = Math.min(dt, .05); if (!this.menu || this.ui.live) time.value += dt;
    if (this.running && !["pause", "help", "settings", "map", "updates"].includes(this.ui.mode)) {
      const night = this.hour < 5 || this.hour > 21; const step = dt * 24 / 1440 * (night ? 1.6 : .95); this.hour = (this.hour + step) % 24; this.clock += step; this.growT = (this.growT ?? 0) - dt; if (this.growT <= 0) { this.growT = 1; this.#regrow(); } this.village.update(dt); this.animals.update(dt);
      this.nearTick = (this.nearTick ?? 0) - dt; if (this.nearTick <= 0 || !this.nearTrees) { this.nearTick = .3; this.nearTrees = this.t.trees.filter(t => !t.gone && Math.abs(t.x - this.x) < 900 && Math.abs(t.y - this.y) < 900); }
      if (!this.menu) { this.#walk(dt); if (this.hold && !this.placing && !this.wreck) this.hit(); } else { this.vx = this.vy = 0; }
      if (!this.menu) this.#updateFocus();
      if (this.swing >= 0) { this.swing += dt; if (!this.struck && this.swing > this.swingLen * .48) { this.struck = true; this.#impact(); } if (this.swing >= this.swingLen) this.swing = -1; }
      for (const o of this.drops) if (o.delay > 0 && (o.delay -= dt) <= 0) o.mesh.visible = true; else if (o.delay <= 0) o.mesh.visible = true;
      this.effects = this.effects.filter(f => f(dt)); this.auto += dt; if (this.auto > 60) this.save();
    }
    for (const a of this.actors) this.#pose(a, dt); this.sway = this.sway.map(v => v * (1 - Math.min(1, dt * 8)));
    const fire = this.#fires(), e = this.eye(); v3(...e, this.cam.position); this.cam.rotation.set(this.pitch * Math.PI / 180, -(this.yaw + 90) * Math.PI / 180, 0);
    if (this.running) { this.#updateGhost(); this.#mark(); } this.w.weather = this.weather.now; this.w.update(this.x, this.y, this.z, this.hour, false); this.weather.update(dt, time.value); this.w.sky.position.copy(this.cam.position); this.#poseHands(dt);
    const day = this.w.day, wet = this.weather.now[0]; this.sound.under = this.weather.inside; this.sound.rain(this.running ? wet * .42 : 0); this.sound.loop("ForestDay", .5 * day * (1 - .75 * wet)); this.sound.loop("ForestNight", .45 * (1 - day)); this.sound.loop("River", .5 * clamp(1 - Math.abs(this.x - this.t.riverX(this.y)) / 3600, 0, 1) ** 2); this.sound.loop("Fire", .6 * clamp(1 - fire / 1300, 0, 1));
  }
  render() {
    const r = this.renderer, q = this.cam.quaternion.clone().invert(), w = this.w, L = this.post.look;
    if (!w.post) { r.setRenderTarget(null); r.autoClear = false; r.clear(); r.render(w.scene, this.cam); }
    if (this.running) {
      this.vmSun.position.copy(this.w.sun.position).sub(this.w.sun.target.position).applyQuaternion(q).normalize(); this.vmSun.color.copy(this.w.sun.color); this.vmSun.intensity = this.w.sun.intensity * .75; this.vmHemi.intensity = this.w.hemi.intensity * 1.25; this.vmHemi.position.set(0, 1, 0).applyQuaternion(q);
      if (!w.post) { r.clearDepth(); r.render(this.vm, this.vmCam); }
    }
    if (!w.post) return;
    const [rain, mist, cover] = w.weather, clear = 1 - cover * cover; L.fogCol.value.copy(w.fogCol); L.sunCol.value.setRGB(1, .80 - .28 * w.dusk, .55 - .35 * w.dusk).multiplyScalar(Math.max(w.day * .8, w.dusk) * clear); L.dens.value = .0050 + .003 * rain; L.mist.value = mist; L.rain.value = Math.max(rain, cover > .8 ? cover - .8 : 0); L.night.value = 1 - w.day; L.shaft.value = w.night ? 0 : .34 * clear; this.post.sun.value.copy(w.sunDir);
    this.post.render(w.scene, this.cam, this.running ? this.vm : null, this.vmCam);
  }
  resize(w, h) { const a = w / h; this.cam.aspect = a; this.cam.fov = a < 1 ? 82 : 2 * Math.atan(Math.tan(Math.PI / 4) / Math.max(a, 1.5)) * 57.3 + 8; this.vmCam.aspect = a; this.vmCam.fov = a < 1 ? 78 : 58; this.cam.updateProjectionMatrix(); this.vmCam.updateProjectionMatrix(); this.post.resize(w * this.renderer.getPixelRatio(), h * this.renderer.getPixelRatio()); }

  // ================================================================ Spielstand
  state() {
    const gone = l => l.flatMap((s, i) => s.gone ? [i] : []), hurt = l => Object.fromEntries(l.flatMap((s, i) => s.hp ? [[i, Math.round(s.hp)]] : []));
    const wild = this.t.trees.slice(0, this.wild), own = this.t.trees.slice(this.wild), r1 = n => Math.round(n * 10) / 10, when = l => Object.fromEntries(l.flatMap((s, i) => s.gone && s.back ? [[i, s.cared ? -r1(s.back) : r1(s.back)]] : []));
    return { v: 1, at: Date.now(), clock: this.clock, vil: this.village.save(), plan: this.plan, pickBack: when(this.t.pickups), treeBack: when(wild), young: Object.fromEntries(wild.flatMap((t, i) => t.born !== undefined && !t.gone ? [[i, r1(t.born)]] : [])), own: own.filter(t => !t.gone).map(t => [Math.round(t.x), Math.round(t.y), r1(t.born ?? -999), Math.round(t.full * 100) / 100, Math.round(t.yaw)]), pos: [this.x, this.y, this.z, this.yaw, this.pitch].map(n => Math.round(n * 10) / 10), hour: this.hour, stamina: this.stamina, hot: this.hot, sens: this.sens, inv: this.inv, level: this.level, xp: this.xp, count: this.count,
      trees: gone(wild), rocks: gone(this.t.boulders), picks: gone(this.t.pickups), treeHp: hurt(wild), rockHp: hurt(this.t.boulders), pieces: this.w.pieces, drops: this.drops.map(({ id, n, at, yaw }) => ({ id, n, at, yaw })) };
  }
  save(tell) {
    this.auto = 0; if (!this.running || this.wiped) return; const s = JSON.stringify(this.state()); let ok = false;
    try { localStorage.setItem(KEY, s); ok = true; } catch { /* Speicher gesperrt */ }
    if (this.cloud) { ok = true; this.cloud.write(s); }
    if (tell || !ok) this.say(ok ? "Spiel gespeichert" : "Speichern ist in diesem Browser gesperrt");
  }
  static local() { try { return JSON.parse(localStorage.getItem(KEY)); } catch { return null; } }
  static wipe() { try { localStorage.removeItem(KEY); } catch { /* nichts gespeichert */ } }
  restore(s) {
    [this.x, this.y, this.z, this.yaw, this.pitch] = s.pos; Object.assign(this, { hour: s.hour, stamina: s.stamina, hot: s.hot, sens: s.sens ?? .12, level: s.level, xp: s.xp, count: s.count });
    this.inv = Array.from({ length: 32 }, (_, i) => itemOf[s.inv[i]?.id] ? s.inv[i] : null);
    const off = (l, ids) => ids.forEach(i => { if (l[i]) l[i].gone = true; }), hp = (l, m) => Object.entries(m).forEach(([i, h]) => { if (l[i]) l[i].hp = h; });
    off(this.t.trees, s.trees); off(this.t.boulders, s.rocks); off(this.t.pickups, s.picks); hp(this.t.trees, s.treeHp); hp(this.t.boulders, s.rockHp);
    // Spielstaende von frueher haben noch keine Zeiten: dann waechst alles nach und nach wieder.
    if (buildOf[s.plan?.id]) this.setPlan(s.plan.id, s.plan.n); this.clock = s.clock ?? s.hour; const back = (l, m, lo, hi) => l.forEach((o, i) => { if (!o.gone) return; const b = m?.[i]; o.back = b === undefined ? this.clock + rnd(lo, hi) : Math.abs(b); if (b < 0) o.cared = true; });
    back(this.t.pickups, s.pickBack, 6, 48); back(this.t.trees, s.treeBack, 24, 120);
    for (const [i, b] of Object.entries(s.young ?? {})) { const t = this.t.trees[i]; if (t && !t.gone) { t.full = t.s; t.born = b; t.s *= .09; } }
    for (const t of this.t.trees) if (t.gone) this.addStump(t); for (const p of this.t.pickups) if (p.gone && p.v === 3) this.w.bareBushes.push({ ...p, gone: false, of: p });
    for (const [x, y, b, f, yaw] of s.own ?? []) this.addTree(x, y, b, f, yaw); for (const v of s.vil ?? []) if (v.i >= 0 && v.i < 12) this.village.add(v); this.#regrow();
    for (const p of s.pieces) if (buildOf[p.id]) this.addPiece(p); for (const d of s.drops) if (itemOf[d.id]) this.drop(d.id, d.n, d.at, d.yaw); this.w.markDirty();
  }
  countOf(id) { return countOf(this.inv, id); }
}
