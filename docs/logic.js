// Spielregeln ohne Grafik: Inventar, Level, Gelaende, Einrasten. Einheiten: cm, Grad, Z zeigt nach oben.
import { ITEMS, RECIPES, BUILDS } from "./rules.js";

export const itemOf = Object.fromEntries(ITEMS.map(i => [i.id, i]));
export const recipeOf = Object.fromEntries(RECIPES.map(r => [r.id, r]));
export const buildOf = Object.fromEntries(BUILDS.map(b => [b.id, b]));
export const nameOf = id => buildOf[id]?.name ?? itemOf[recipeOf[id]?.out ?? id]?.name ?? id;

// ---------------------------------------------------------------- Inventar: Array aus null oder { id, n }
export const countOf = (inv, id) => inv.reduce((s, x) => s + (x && x.id === id ? x.n : 0), 0);
export function addItem(inv, id, n) {
  const max = itemOf[id].max;
  for (const pass of [0, 1]) for (let i = 0; i < inv.length && n > 0; i++) {
    if (pass === 0 ? inv[i]?.id !== id : inv[i]) continue;
    inv[i] ??= { id, n: 0 };
    const k = Math.min(n, max - inv[i].n);
    inv[i].n += k; n -= k;
  }
  return n;
}
const copy = inv => inv.map(x => x && { ...x });
export const canFit = (inv, id, n) => addItem(copy(inv), id, n) === 0;
export function removeItem(inv, id, n) {
  if (countOf(inv, id) < n) return false;
  for (let i = inv.length - 1; i >= 0 && n > 0; i--) {
    if (inv[i]?.id !== id) continue;
    const k = Math.min(n, inv[i].n);
    inv[i].n -= k; n -= k;
    if (inv[i].n <= 0) inv[i] = null;
  }
  return true;
}
export function moveSlot(from, a, to, b) {
  if ((from === to && a === b) || !from[a]) return;
  if (to[b] && to[b].id === from[a].id) {
    const k = Math.min(from[a].n, itemOf[from[a].id].max - to[b].n);
    to[b].n += k; from[a].n -= k;
    if (from[a].n <= 0) from[a] = null;
    return;
  }
  [from[a], to[b]] = [to[b], from[a]];
}
export const canPay = (inv, cost) => Object.entries(cost).every(([id, n]) => countOf(inv, id) >= n);
export function pay(inv, cost) {
  if (!canPay(inv, cost)) return false;
  for (const [id, n] of Object.entries(cost)) removeItem(inv, id, n);
  return true;
}
// Mehrere Vorraete zusammen (Beutel zuerst, dann Lagerhaeuser)
export const haveAll = (invs, id) => invs.reduce((s, v) => s + countOf(v, id), 0);
export const canPayAll = (invs, cost) => Object.entries(cost).every(([id, n]) => haveAll(invs, id) >= n);
export function payAll(invs, cost) {
  if (!canPayAll(invs, cost)) return false;
  for (const [id, need] of Object.entries(cost)) { let n = need; for (const v of invs) { const k = Math.min(n, countOf(v, id)); if (k) { removeItem(v, id, k); n -= k; } } }
  return true;
}
/** Liefert die hergestellte Menge oder 0. Das Inventar aendert sich nur bei Erfolg. */
export function craft(invs, r, bench) {
  const all = invs.map(copy), c = all[0], n = r.count + (bench ? r.bonus : 0);
  if (!payAll(all, r.cost) || addItem(c, r.out, n) > 0) return 0;
  all.forEach((v, k) => v.forEach((x, i) => { invs[k][i] = x; }));
  return n;
}
export const xpNeed = level => 50 + 50 * level;
export const isOpen = (level, d) => d.level <= level;

// ---------------------------------------------------------------- Gelaende
const CELL = 200, GRID = 240, HALF = 24000;
export const PLAY = 20000;
const bytes = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
export const floats = s => new Float32Array(bytes(s).buffer);
export const decode = bytes;

export class Terrain {
  constructor(w) {
    this.h = floats(w.height); this.color = bytes(w.color); this.grass = bytes(w.grass); this.river = floats(w.river);
    const list = s => { const f = floats(s), out = []; for (let i = 0; i < f.length; i += 6) out.push({ x: f[i], y: f[i + 1], z: f[i + 2], yaw: f[i + 3], s: f[i + 4], v: f[i + 5] }); return out; };
    this.trees = list(w.trees); this.boulders = list(w.boulders); this.pickups = list(w.pickups); this.shrubs = list(w.shrubs);
  }
  height(x, y) {
    const gx = Math.min(GRID - .001, Math.max(0, (x + HALF) / CELL)), gy = Math.min(GRID - .001, Math.max(0, (y + HALF) / CELL));
    const i = Math.floor(gx), j = Math.floor(gy), fx = gx - i, fy = gy - j, h = this.h, k = j * (GRID + 1) + i;
    const a = h[k], b = h[k + 1], c = h[k + GRID + 1], d = h[k + GRID + 2];
    return fx + fy <= 1 ? a + (b - a) * fx + (c - a) * fy : d + (c - d) * (1 - fx) + (b - d) * (1 - fy);
  }
  normal(x, y) {
    const e = 100, nx = this.height(x - e, y) - this.height(x + e, y), ny = this.height(x, y - e) - this.height(x, y + e), l = Math.hypot(nx, ny, 200);
    return [nx / l, ny / l, 200 / l];
  }
  grassAt(x, y) {
    const i = Math.round((x + HALF) / CELL), j = Math.round((y + HALF) / CELL);
    return i < 0 || j < 0 || i > GRID || j > GRID ? 0 : this.grass[j * (GRID + 1) + i] / 255;
  }
  riverX(y) { return this.river[Math.min(GRID, Math.max(0, Math.round((y + HALF) / CELL)))]; }
}

// ---------------------------------------------------------------- Bauregeln (wie FrontierBuilding.cpp)
export const rotZ = (v, deg) => { const r = deg * Math.PI / 180, c = Math.cos(r), s = Math.sin(r); return [v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2]]; };
const plus = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
const shrink = h => h - Math.min(14, h * .5);

function boxOf(d, at, yaw, tight) {
  const c = plus(at, rotZ(d.c, yaw)), f = tight ? shrink : h => h, r = yaw * Math.PI / 180;
  return { x: c[0], y: c[1], ax: [Math.cos(r), Math.sin(r)], ay: [-Math.sin(r), Math.cos(r)], hx: f(d.h[0]), hy: f(d.h[1]), lo: c[2] - f(d.h[2]), hi: c[2] + f(d.h[2]) };
}
const dot2 = (a, b) => a[0] * b[0] + a[1] * b[1];
function boxesHit(a, b) {
  if (a.hi <= b.lo || b.hi <= a.lo) return false;
  const d = [b.x - a.x, b.y - a.y];
  return [a.ax, a.ay, b.ax, b.ay].every(l =>
    Math.abs(dot2(d, l)) < a.hx * Math.abs(dot2(a.ax, l)) + a.hy * Math.abs(dot2(a.ay, l)) + b.hx * Math.abs(dot2(b.ax, l)) + b.hy * Math.abs(dot2(b.ay, l)));
}
export const overlaps = (da, a, ya, db, b, yb) => boxesHit(boxOf(da, a, ya, true), boxOf(db, b, yb, true));
export function hitsCircle(d, at, yaw, x, y, z, radius, height) {
  const b = boxOf(d, at, yaw, true);
  if (z > b.hi || z + height < b.lo) return false;
  const p = [x - b.x, y - b.y], dx = Math.max(0, Math.abs(dot2(p, b.ax)) - b.hx), dy = Math.max(0, Math.abs(dot2(p, b.ay)) - b.hy);
  return dx * dx + dy * dy < radius * radius;
}
export function carries(index, pieces) {
  const p = pieces[index], b = boxOf(buildOf[p.id], p.at, p.yaw, false), top = b.hi;
  b.hx += 5; b.hy += 5; b.lo = top - 40; b.hi = top + 40;
  return pieces.some((o, i) => i !== index && Math.abs(o.at[2] - top) < 12 && boxesHit(b, boxOf(buildOf[o.id], o.at, o.yaw, true)));
}

function candidates(neu, host, p, userYaw) {
  const turn = Math.round((userYaw - p.yaw) / 90) * 90, out = [];
  const add = (local, yaw, anchor) => out.push({ at: plus(p.at, rotZ(local, p.yaw)), yaw: p.yaw + yaw, anchor: plus(p.at, rotZ(anchor, p.yaw)) });
  const sides = [[300, 0, 0], [-300, 0, 0], [0, 300, 0], [0, -300, 0]], slab = host === "foundation" || host === "floor";
  const row = () => sides.forEach(s => add(s, 0, s.map(v => v * .75)));
  const half = ((turn % 360) + 360) % 360 >= 180 ? 180 : 0;
  if (neu === "foundation" && host === "foundation") row();
  if (neu === "floor") {
    if (host === "floor") row();
    if (host === "wall") for (const s of [1, -1]) add([0, 150 * s, 300], 0, [0, 60 * s, 270]);
  }
  if (neu === "wall") {
    if (slab) for (const s of [1, -1]) { add([0, 150 * s, 0], half, [0, 140 * s, 60]); add([150 * s, 0, 0], 90 + half, [140 * s, 0, 60]); }
    if (host === "wall") add([0, 0, 300], 0, [0, 0, 340]);
  }
  if (neu === "roof") {
    if (host === "wall") for (const s of [1, -1]) add([0, 150 * s, 300], turn, [0, 60 * s, 290]);
    if (host === "roof") { add([300, 0, 0], 0, [210, 0, 75]); add([-300, 0, 0], 0, [-210, 0, 75]); add([0, 300, 0], 180, [0, 210, 120]); add([0, 300, 150], 0, [0, 190, 220]); }
  }
  if (neu === "gable") {
    if (host === "wall") add([0, 0, 300], half, [0, 0, 330]);
    if (host === "roof") for (const s of [1, -1]) add([150 * s, 0, 0], 90, [150 * s, 30, 40]);
  }
  if (neu === "stairs" && slab) add([0, 0, 0], turn, [0, 0, 20]);
  if (neu === "fence" && host === "fence") {
    for (const s of [1, -1]) { add([300 * s, 0, 0], 0, [260 * s, 0, 40]); for (const t of [1, -1]) add([150 * s, 150 * t, 0], 90, [150 * s, 130 * t, 40]); }
  }
  return out;
}

export const ERRORS = {
  support: "Braucht ein Fundament, eine Wand oder einen Boden", overlap: "Hier steht schon etwas", tree: "Ein Baum oder Fels ist im Weg",
  slope: "Der Boden ist zu uneben", water: "Zu nah am Wasser", border: "Zu nah am Kartenrand", player: "Du stehst im Weg"
};

/** q: { eye, dir, aim, yaw, feet }. Ergebnis: { at, yaw, snapped, error }. */
export function place(d, q, pieces, terrain, hitsTree) {
  const out = { at: [...q.aim], yaw: q.yaw, snapped: false, error: "" };
  const d2 = (a, b) => (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2;
  // Betten passen auch in das fertige Holzhaus
  const inCabin = (p, at) => { if (!d.bed || p.id !== "Cabin" || Math.abs(at[2] - p.at[2]) > 25) return false; const l = rotZ([at[0] - p.at[0], at[1] - p.at[1], 0], -p.yaw); return Math.abs(l[0]) < 185 && Math.abs(l[1]) < 135; };
  const taken = (at, yaw) => pieces.some(p => d2(p.at, at) < 1300 ** 2 && !inCabin(p, at) && overlaps(d, at, yaw, buildOf[p.id], p.at, p.yaw));
  let best = 260;
  if (d.snap !== "free") for (const p of pieces) {
    if (d2(p.at, q.aim) > 900 ** 2) continue;
    for (const c of candidates(d.snap, buildOf[p.id].snap, p, q.yaw)) {
      if (d.snap === "fence") { c.at[2] = terrain.height(c.at[0], c.at[1]); c.anchor[2] = c.at[2] + 40; }
      const to = c.anchor.map((v, i) => v - q.eye[i]), along = Math.max(0, to[0] * q.dir[0] + to[1] * q.dir[1] + to[2] * q.dir[2]);
      const score = .55 * Math.sqrt(d2(c.anchor, q.aim)) + .45 * Math.hypot(...to.map((v, i) => v - q.dir[i] * along));
      if (score >= best || taken(c.at, c.yaw)) continue;
      best = score; out.at = c.at; out.yaw = (c.yaw + 720) % 360; out.snapped = true;
    }
  }
  const ground = ["foundation", "fence", "free"].includes(d.snap), footing = d.snap === "foundation" || d.h[0] > 160;
  let lo = 1e9, hi = -1e9, slab = false;
  for (const x of [-1, 0, 1]) for (const y of [-1, 0, 1]) {
    const w = plus(out.at, rotZ([d.c[0] + d.h[0] * x, d.c[1] + d.h[1] * y, 0], out.yaw)), h = terrain.height(w[0], w[1]);
    lo = Math.min(lo, h); hi = Math.max(hi, h);
  }
  if (!out.snapped) {
    if (!ground) { out.error = "support"; return out; }
    const g = terrain.height(q.aim[0], q.aim[1]);
    if (footing) out.at[2] = hi + 12;
    else if (d.snap === "free" && q.aim[2] > g + 12) slab = true;
    else out.at[2] = g;
  }
  if (Math.max(Math.abs(out.at[0]), Math.abs(out.at[1])) > PLAY - 300) out.error = "border";
  else if (taken(out.at, out.yaw)) out.error = "overlap";
  else if (hitsTree(d, out.at, out.yaw)) out.error = "tree";
  else if (hitsCircle(d, out.at, out.yaw, q.feet[0], q.feet[1], q.feet[2], 30, 170)) out.error = "player";
  else if (ground && !slab && lo < 25) out.error = "water";
  else if (footing && (hi > out.at[2] + 3 || lo < out.at[2] - 118)) out.error = "slope";
  else if (ground && !footing && !slab && hi - lo > (d.snap === "fence" ? 130 : 45)) out.error = "slope";
  return out;
}
