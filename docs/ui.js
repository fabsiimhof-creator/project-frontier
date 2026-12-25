// Oberflaeche: Anzeige, Fenster, Verschieben von Gegenstaenden, Touch-Tasten.
import { RECIPES, BUILDS } from "./rules.js";
import { itemOf, buildOf, nameOf, moveSlot, xpNeed, ERRORS } from "./logic.js";

import { JOBS } from "./village.js";
import { NEXT, LATER, DONE } from "./updates.js";
import * as account from "./account.js";

const $ = id => document.getElementById(id);
const el = (tag, cls = "", text = "") => { const e = document.createElement(tag); if (cls) e.className = cls; if (text) e.textContent = text; return e; };
const icon = id => { const i = el("img"); i.src = `icons/${id}.webp`; i.alt = ""; i.draggable = false; return i; };

export class UI {
  constructor() { this.mode = ""; this.dirty = true; // iPads geben sich als Mac aus und koennen die Maus nicht fangen: dort immer Touch-Bedienung, eine Tastatur geht zusaetzlich.
    this.ipad = /iPad/.test(navigator.userAgent) || (/Macintosh/.test(navigator.userAgent) && navigator.maxTouchPoints > 1);
    this.touch = this.ipad || (matchMedia("(pointer:coarse)").matches && !matchMedia("(any-pointer:fine)").matches); this.memo = {}; this.live = true; }
  bind(game, actions) {
    this.g = game; this.act = actions; $("news").onclick = () => this.open("updates"); this.slots(); addEventListener("pointermove", e => this.dragMove(e)); addEventListener("pointerup", e => this.dragEnd(e));
    if (this.touch) { document.body.classList.add("touch"); this.touchControls(); }
  }
  set(id, text) { if (this.memo[id] !== text) { this.memo[id] = text; $(id).textContent = text; } }

  toast(text, id) { const d = el("div"); if (id) d.append(icon(id)); d.append(el("span", "", text)); const t = $("toasts"); t.append(d); while (t.children.length > 6) t.firstChild.remove(); setTimeout(() => d.remove(), 3400); }
  big(text) { const b = $("big"); b.textContent = text; b.style.opacity = 1; clearTimeout(this.bigT); this.bigT = setTimeout(() => { b.style.opacity = 0; }, 3600); }
  unlocks(level) { for (const r of RECIPES) if (r.level === level) this.toast("Neues Rezept: " + nameOf(r.out), r.out); for (const b of BUILDS) if (b.level === level) this.toast("Neues Bauteil: " + b.name, b.id); }

  // ---- laufende Anzeige
  frame() {
    const g = this.g, news = $("news"); this.set("news", `In Entwicklung: Update ${NEXT.version}${g.running ? " (U)" : ""}`); news.hidden = !!this.mode || (g.running && this.touch); document.body.classList.toggle("playing", g.running); $("hud").hidden = !g.running; if (!g.running) return;
    this.set("lvl", "Level " + g.level); this.set("xp", `${g.xp} / ${xpNeed(g.level)} XP`); $("xpbar").style.width = g.xp / xpNeed(g.level) * 100 + "%";
    const o = g.goal(); this.set("goal", o ? o.text.replace(/ ?\((E|I|B|T|1-8|erst herstellen, dann B)\)/g, this.touch ? "" : "$&") + (o.need > 1 ? `  ${Math.min(g.count[o.key] || 0, o.need)}/${o.need}` : "") : "");
    this.drawPlan();
    const m = Math.floor(g.hour * 60); this.set("time", `Tag ${Math.floor(g.clock / 24) + 1}, `+`${String(Math.floor(m / 60)).padStart(2, "0")}:${String(Math.floor(m % 60 / 10) * 10).padStart(2, "0")}`); const n = g.w.pieces.length; const vc = n ? g.villageCenter() : null, vd = vc ? Math.hypot(vc[0] - g.x, vc[1] - g.y) / 100 : 0, w = g.village.list.length, wind = ["O", "SO", "S", "SW", "W", "NW", "N", "NO"];
    this.set("village", !n ? "" : vd > 45 ? `Dorf ${Math.round(vd / 5) * 5} m ${wind[((Math.round(Math.atan2(vc[1] - g.y, vc[0] - g.x) / Math.PI * 4) % 8) + 8) % 8]}` : w ? `Dorf: ${w} Bewohner` : `Dorf: ${n} ${n === 1 ? "Bauteil" : "Bauteile"}`);
    if (this.mode === "village") for (const [v, e] of this.live2 ?? []) if (e.textContent !== v.text) e.textContent = v.text;
    const play = !this.mode; this.set("prompt", play ? g.prompt ?? "" : ""); $("cross").hidden = !play; $("health").style.display = play && g.health >= 0 && g.health < .999 ? "block" : "none"; $("health").firstElementChild.style.width = g.health * 100 + "%";
    $("stamina").style.visibility = play && g.stamina < 99.5 ? "visible" : "hidden"; $("stamina").firstElementChild.style.width = g.stamina + "%"; $("hotbar").hidden = !play;
    if (play) this.drawHot(); this.drawPlacing(play);
    if (this.touch) { $("touch").hidden = !play; $("t-rot").hidden = !g.placing; $("t-cancel").hidden = !g.placing && !g.wreck; this.set("t-cancel", g.placing ? "Abbruch" : "Fertig"); this.set("t-hit", g.placing ? "Setzen" : g.wreck ? "Abbauen" : "Schlag"); }
  }
  slots() { this.hot = Array.from({ length: 8 }, (_, i) => { const s = el("div", "slot"); s.onpointerdown = () => { this.g.hot = i; this.g.swing = -1; }; $("hotbar").append(s); return s; }); }
  fillSlot(s, x, i, on) { const key = `${x?.id}|${x?.n}|${on}`; if (s.dataset.k === key) return; s.dataset.k = key; s.replaceChildren(); s.classList.toggle("on", !!on); if (i < 8) s.append(el("em", "", String(i + 1))); if (x) { s.append(icon(x.id)); if (x.n > 1) s.append(el("b", "", String(x.n))); } }
  drawHot() { this.hot.forEach((s, i) => this.fillSlot(s, this.g.inv[i], i, i === this.g.hot)); }
  drawPlan() {
    const g = this.g, box = $("plan"); box.hidden = !g.plan || !!this.mode; if (box.hidden) return; const now = performance.now(); if (now - (this.planT ?? -999) < 250 && this.planId === g.plan) return; this.planT = now; this.planId = g.plan;
    const { rows, make } = g.planRows(), d = buildOf[g.plan.id], done = rows.every(r => !r.miss), key = JSON.stringify([g.plan, rows, make]); if (done && !make.length && !g.planDone) { g.planDone = true; this.toast(`Alles da für: ${d.name}`, d.id); g.sound.play("Craft", .6); } if (!done) g.planDone = false;
    if (this.memo.plan === key) return; this.memo.plan = key; box.replaceChildren(); const h = el("header"); h.append(icon(d.id), el("span", "", (g.plan.n > 1 ? g.plan.n + "x " : "") + d.name)); box.append(h);
    for (const r of rows) { const l = el("div"); l.append(icon(r.id), el("span", r.miss ? "" : "ok", nameOf(r.id)), el("b", r.miss ? "no" : "ok", `${r.have}/${r.n}`)); if (r.hint) l.append(el("small", "", r.hint)); box.append(l); }
    if (done) box.append(el("p", "", make.length ? `Alles da: ${nameOf(make[0])} herstellen${this.touch ? "" : " (I)"}` : `Alles da: jetzt bauen${this.touch ? "" : " (B)"}`));
  }
  /** Leiste im Rueckbau-Modus. */
  drawWreck() {
    const g = this.g, p = g.focus?.piece, why = p ? g.stuck(p) : "", key = "w" + (p ? g.w.pieces.indexOf(p) + why + g.w.pieces.length : ""), box = $("placing"); if (this.memo.placing === key) return; this.memo.placing = key; box.replaceChildren();
    const h = el("header"); h.append(el("span", "", p ? buildOf[p.id].name : "Rückbau")); if (p) h.append(this.gain(g.refund(p))); box.append(h, el("span", why ? "bad" : "", why || (p ? "Rot markiertes Bauteil wird entfernt" : "Schau ein Bauteil an")));
    if (!this.touch) box.append(el("small", "", "Linksklick zurückbauen · Rechtsklick fertig · V Liste"));
  }
  gain(items) { const c = el("div", "cost"); for (const [id, n] of Object.entries(items)) { const s = el("span"); s.title = nameOf(id); s.append(icon(id), "+" + n); c.append(s); } return c; }
  drawPlacing(play) {
    if (play && this.g.wreck) { this.drawWreck(); return; }
    const g = this.g, d = play && g.placing ? buildOf[g.placing] : null, box = $("placing"), pay = d && g.affords(d.cost), text = d ? (g.spot?.error ? ERRORS[g.spot.error] : !pay ? "Dir fehlt Material" : g.spot?.snapped ? "Eingerastet" : "Freie Platzierung") : "", key = d ? d.id + text + Object.keys(d.cost).map(i => g.have(i)) : "";
    if (this.memo.placing === key) return; this.memo.placing = key; box.replaceChildren(); if (!d) return;
    const h = el("header"); h.append(el("span", "", d.name), this.cost(d.cost)); box.append(h, el("span", g.spot?.error || !pay ? "bad" : "ok", text)); if (!this.touch) box.append(el("small", "", "Linksklick bauen · R oder Mausrad drehen · Rechtsklick abbrechen · B Auswahl"));
  }
  cost(cost) { const c = el("div", "cost"); for (const [id, n] of Object.entries(cost)) { const have = this.g.have(id), s = el("span", have >= n ? "" : "no"); s.title = nameOf(id); s.append(icon(id), `${Math.min(have, 999)}/${n}`); c.append(s); } return c; }

  // ---- Fenster
  open(mode) { this.mode = mode; this.g.menu = true; this.g.hold = false; this.g.keys.clear(); if (mode !== "build") this.g.cancel(); this.act.release(); $("screen").hidden = false; this.sure = false; this.draw(); }
  close() { if (!this.mode) return; this.mode = ""; this.g.menu = false; this.g.storage = null; this.drop(); $("screen").hidden = true; if (this.g.running) this.act.grab(); }
  draw() { const s = $("screen"), y = s.scrollTop; s.replaceChildren(this["win_" + this.mode]()); s.scrollTop = y; }
  head(title) { const h = el("header"); h.append(el("h2", "", title)); const b = el("button", "", "Schließen"); b.onclick = () => this.close(); h.append(b); return h; }
  grid(inv, from, to, cols = 8) {
    const g = el("div", "grid"); g.style.gridTemplateColumns = `repeat(${cols},minmax(0,1fr))`;
    for (let i = from; i < to; i++) {
      const s = el("div", "slot"), mine = inv === this.g.inv; this.fillSlot(s, inv[i], mine ? i : 99, mine && i === this.g.hot); s.inv = inv; s.idx = i;
      s.onpointerdown = e => { e.preventDefault(); s.releasePointerCapture?.(e.pointerId); if (e.button === 2) { if (mine) { this.g.eat(i); this.draw(); } return; } this.press(s, e); };
      s.onpointerenter = () => this.info(inv[i]); g.append(s);
    }
    return g;
  }
  info(x) { const n = document.querySelector(".note"); if (n) n.textContent = x && !this.drag ? `${itemOf[x.id].name}: ${this.touch ? itemOf[x.id].info.replace("Rechtsklick: essen", "Doppelt tippen: essen") : itemOf[x.id].info}` : this.hint(); }
  hint() { return this.touch ? "Antippen und Ziel antippen verschiebt. Außerhalb ablegen wirft weg." : "Ziehen verschiebt, außerhalb ablegen wirft weg. Rechtsklick isst Beeren und Pilze."; }
  win_inventory(storage) {
    const g = this.g, w = el("div", "win"), two = el("div", "two"), a = el("div"), b = el("div"); w.append(this.head(storage ? "Lagerhaus" : "Inventar"), two); two.append(a, b);
    a.append(el("h3", "", "Beutel"), this.grid(g.inv, 8, 32), el("h3", "", "Schnellleiste"), this.grid(g.inv, 0, 8), el("p", "note", this.hint()));
    if (storage) { b.append(el("h3", "", "Lagerplätze"), this.grid(g.storage.store, 0, g.storage.store.length, 6)); return w; }
    const bench = g.bench(); b.append(el("h3", "", bench ? "Herstellen, Werkbank in der Nähe: mehr Planken" : "Herstellen")); if (g.stock().length > 1) b.append(el("p", "far", "Material aus deinem Lagerhaus zählt mit."));
    for (const r of RECIPES) {
      const lock = r.level > g.level, row = el("div", "rec" + (lock ? " lock" : "")), mid = el("div"), n = r.count + (bench ? r.bonus : 0); mid.append(el("b", "", nameOf(r.out) + (n > 1 ? " x" + n : "")), lock ? el("div", "", "Ab Level " + r.level) : this.cost(r.cost)); row.append(icon(r.out), mid);
      if (!lock) { const go = el("button", "", "Herstellen"); go.id = "make-" + r.out; go.disabled = !g.affords(r.cost); go.onclick = () => { g.make(r.id); this.draw(); $("make-" + r.out)?.focus(); }; row.append(go); } b.append(row);
    }
    return w;
  }
  win_storage() { return this.win_inventory(true); }
  win_build() {
    const g = this.g, w = el("div", "win"), t = el("div", "tiles"); w.append(this.head("Bauen"), this.tabs("build"));
    if (g.plan) { const p = el("div", "planbar"), add = (id, t, a, f) => { const b = el("button", "", t); b.id = id; b.setAttribute("aria-label", a); b.onclick = () => { f(); this.draw(); $(id)?.focus(); }; p.append(b); }; p.append(el("span", "", `Sammelliste: ${g.plan.n}x ${buildOf[g.plan.id].name}`)); add("plan-less", "−", "Eins weniger", () => g.setPlan(g.plan.id, Math.max(1, g.plan.n - 1))); add("plan-more", "+", "Eins mehr", () => g.setPlan(g.plan.id, g.plan.n + 1)); add("plan-off", "Entfernen", "Sammelliste entfernen", () => g.setPlan(null)); w.append(p); }
    w.append(t);
    for (const d of BUILDS) { const b = el("button"), lock = d.level > g.level; b.id = "build-" + d.id; b.disabled = lock; b.append(icon(d.id), el("b", "", d.name), el("small", "", lock ? "Ab Level " + d.level : d.info)); if (!lock) b.append(this.cost(d.cost)); const pin = () => { g.setPlan(d.id); g.sound.play("Click", .5); };
      b.onclick = () => { if (g.affords(d.cost)) { g.sound.play("Click", .5); g.select(d.id); } else { pin(); this.close(); this.toast("Links steht, was dir noch fehlt", d.id); } };
      const box = el("div", "tile"), on = g.plan?.id === d.id, m = el("button", "pin" + (on ? " on" : ""), on ? "Auf der Sammelliste" : "Auf die Sammelliste"); m.id = "pin-" + d.id; m.disabled = lock; m.setAttribute("aria-pressed", on); m.onclick = () => { if (on) g.setPlan(null); else pin(); this.draw(); $("pin-" + d.id)?.focus(); }; box.append(b, m); t.append(box); }
    return w;
  }
  tabs(on) { const t = el("nav", "tabs"); for (const [m, n] of [["build", "Bauen"], ["remove", "Zurückbauen"]]) { const b = el("button", m === on ? "on" : "", n); b.id = "tab-" + m; b.setAttribute("aria-pressed", m === on); b.onclick = () => { this.mode = m; this.draw(); }; t.append(b); } return t; }
  win_remove() {
    const g = this.g, w = el("div", "win"), acts = el("div", "acts"), list = el("div", "recs"); w.append(this.head("Zurückbauen"), this.tabs("remove"));
    const dist = p => Math.hypot(p.at[0] - g.x, p.at[1] - g.y), all = [...g.w.pieces].sort((a, b) => dist(a) - dist(b));
    if (!all.length) { w.append(el("p", "note", "Du hast noch nichts gebaut.")); return w; }
    const aim = el("button", "main", "Durch Anschauen auswählen"); aim.id = "wreck-start"; aim.onclick = () => g.startWreck(); acts.append(aim);
    if (g.latest) { const u = el("button", "", `Letztes zurücknehmen: ${buildOf[g.latest.id].name}`); u.id = "wreck-undo"; u.disabled = !!g.stuck(g.latest); u.onclick = () => { g.undo(); this.draw(); }; acts.append(u); }
    w.append(acts, el("p", "note", "Du bekommst die Hälfte des Materials zurück. Lagerplatz und Werkbank bekommst du ganz zurück, das zuletzt gesetzte Teil auch."), list);
    for (const p of all.slice(0, 60)) {
      const d = buildOf[p.id], why = g.stuck(p), row = el("div", "rec"), mid = el("div"), m = Math.round(dist(p) / 100), go = el("button", "", "Abbauen"); mid.append(el("b", "", d.name), el("div", "far", why || (m < 2 ? "direkt bei dir" : `${m} m entfernt`)), this.gain(g.refund(p)));
      go.disabled = !!why; go.setAttribute("aria-label", d.name + " abbauen"); go.onclick = () => { g.dismantle(p); this.draw(); }; row.append(icon(d.id), mid, go); list.append(row);
    }
    if (all.length > 60) w.append(el("p", "note", `Hier stehen die 60 nächsten von ${all.length} Bauteilen. Geh näher an andere heran, dann erscheinen sie.`));
    return w;
  }
  win_village() {
    const g = this.g, vl = g.village, w = el("div", "win"), list = el("div", "folk"); this.live2 = []; vl.findHomes(); w.append(this.head("Dorf"));
    const store = {}; for (const p of g.w.pieces) for (const x of p.store ?? []) if (x) store[x.id] = (store[x.id] || 0) + x.n;
    w.append(el("p", "note lead", vl.status()));
    if (Object.keys(store).length) { const s = el("div", "cost stock"); s.append(el("span", "", "Im Lager:")); for (const [id, n] of Object.entries(store)) { const e = el("span"); e.title = nameOf(id); e.append(icon(id), String(n)); s.append(e); } w.append(s); }
    else if (vl.list.length) w.append(el("p", "note", g.w.pieces.some(p => p.store) ? "Dein Lagerhaus ist noch leer." : "Ohne Lagerhaus legen die Bewohner alles neben das Feuer."));
    vl.list.forEach(v => { const row = el("div", "man"), a = el("div"), say = el("div", "far", v.text), jobs = el("div", "jobs"); a.append(el("b", "", v.name), say); this.live2.push([v, say]); jobs.setAttribute("role", "group"); jobs.setAttribute("aria-label", "Aufgabe für " + v.name);
      for (const [id, n] of JOBS) { const b = el("button", v.job === id ? "on" : "", n); b.id = `job-${v.i}-${id}`; b.setAttribute("aria-pressed", v.job === id); b.onclick = () => { vl.setJob(v, id); g.sound.play("Click", .5); this.draw(); $(b.id)?.focus(); }; jobs.append(b); } row.append(a, jobs); list.append(row); });
    w.append(list); return w;
  }
  win_map() {
    const g = this.g, w = el("div", "win mapwin"), h = this.head("Karte"), c = el("canvas"), z = el("div", "zoom"); c.width = c.height = 1000; const draw = () => g.map.draw(c);
    for (const [t, k, a] of [["−", .5, "Verkleinern"], ["+", 2, "Vergrößern"]]) { const b = el("button", "", t); b.setAttribute("aria-label", a); b.onclick = () => { g.map.zoom = Math.min(8, Math.max(1, g.map.zoom * k)); draw(); }; z.append(b); }
    c.setAttribute("role", "img"); c.setAttribute("aria-label", "Karte mit deinem Standort und deinem Dorf"); c.onwheel = e => { g.map.zoom = Math.min(8, Math.max(1, g.map.zoom * (e.deltaY < 0 ? 2 : .5))); draw(); }; draw(); w.append(h, c, z, el("p", "note", "Orange: du. Blau: Bewohner. Das Spiel macht Pause, solange die Karte offen ist.")); return w;
  }
  win_account() {
    const g = this.g, w = el("div", "win small acc"), done = () => { if (g.running) { this.mode = "pause"; this.draw(); } else this.close(); }, button = (t, f, main) => { const b = el("button", main ? "main" : "", t); b.type = "button"; b.onclick = f; w.append(b); return b; }, back = () => button("Zurück", done);
    w.append(el("h2", "", "Auf allen Geräten spielen"));
    if (this.choice) { // Auf dem Geraet und im Netz liegt je ein Spielstand
      const { acc, here, there } = this.choice, text = s => `Tag ${Math.floor((s.clock ?? s.hour) / 24) + 1}, Level ${s.level}, ${s.pieces.length} Bauteile`; w.append(el("p", "", "Es gibt zwei Spielstände. Mit welchem willst du weiterspielen? Der andere wird überschrieben."));
      button(`Online: ${text(there)}`, () => this.act.login(acc, there), true); button(`Dieses Gerät: ${text(here)}`, () => this.act.login(acc, here)); button("Abbrechen", () => { this.choice = null; this.draw(); }); return w;
    }
    if (g.cloud?.name) {
      w.append(el("p", "", `Angemeldet als ${g.cloud.name}. ${g.cloud.state === "error" ? "Die letzte Übertragung hat nicht geklappt, ich versuche es weiter." : "Dein Spielstand wird automatisch übertragen."}`)); const s = button("Jetzt übertragen", async () => { s.disabled = true; g.save(); await g.cloud.write(JSON.stringify(g.state()), true); this.toast(g.cloud.state === "ok" ? "Übertragen" : "Keine Verbindung"); this.draw(); }, true); s.disabled = !g.running;
      button("Abmelden", () => { account.remember(null); g.cloud = null; this.act.label(); this.draw(); }); back(); return w;
    }
    w.append(el("p", "", "Gib auf jedem Gerät denselben Namen und dasselbe Passwort ein.")); const form = el("form"); form.style.cssText = "display:grid;gap:12px"; const field = (id, t, type, auto) => { const l = el("label", "", t), i = el("input"); l.htmlFor = id; Object.assign(i, { id, type, autocomplete: auto, maxLength: 60, autocapitalize: "none", spellcheck: false }); form.append(l, i); return i; };
    const name = field("acc-name", "Name", "text", "username"), pass = field("acc-pass", "Passwort (mindestens 8 Zeichen)", "password", "current-password"), msg = el("p", "bad"), go = el("button", "main", "Anmelden"), neu = el("button", "", "Neu anlegen"); msg.setAttribute("role", "status"); neu.type = "button"; go.type = "submit"; form.append(msg, go, neu); w.append(form);
    const run = async create => {
      if (name.value.trim().length < 3) { msg.textContent = "Der Name braucht mindestens 3 Zeichen."; return; } if (pass.value.length < 8) { msg.textContent = "Das Passwort braucht mindestens 8 Zeichen."; return; }
      go.disabled = neu.disabled = true; msg.textContent = "Einen Moment"; try {
        const acc = await account.derive(name.value, pass.value), there = await account.pull(acc), here = this.act.localSave();
        if (create && there) msg.textContent = "Das gibt es schon. Tippe auf Anmelden."; else if (!create && !there) msg.textContent = "Name oder Passwort stimmt nicht. Bist du neu hier, tippe auf Neu anlegen.";
        else if (there && here && here.at !== there.at) { this.choice = { acc, here, there }; this.draw(); return; } else { await this.act.login(acc, there ?? here); return; }
      } catch { msg.textContent = "Keine Verbindung zum Online-Speicher. Versuch es gleich noch einmal."; } go.disabled = neu.disabled = false;
    };
    form.onsubmit = e => { e.preventDefault(); run(false); }; neu.onclick = () => run(true); w.append(el("p", "", "Merk dir das Passwort gut, es lässt sich nicht zurücksetzen. Nimm keins, das du woanders benutzt.")); back(); return w;
  }
  win_updates() {
    const w = el("div", "win small news"), part = (title, tag, items) => { const h = el("h3", "", title), u = el("ul"); if (tag) h.append(el("small", "", tag)); for (const t of items) u.append(el("li", "", t)); w.append(h, u); };
    w.append(el("h2", "", "Updates")); part("Update " + NEXT.version, "in Entwicklung", NEXT.items); part("Danach geplant", "", LATER); DONE.forEach((d, i) => part("Version " + d.version, i ? "" : "spielst du gerade", d.items));
    const b = el("button", "", "Schließen"); b.onclick = () => this.close(); w.append(b); return w;
  }
  win_pause() {
    const g = this.g, w = el("div", "win small"); w.append(el("h2", "", "Pause")); const add = (t, f) => { const b = el("button", "", t); b.onclick = f; w.append(b); };
    add("Weiter", () => this.close()); if (this.touch && this.act.fullscreen) add("Vollbild an/aus", () => { this.act.fullscreen(); this.close(); }); add("Speichern", () => g.save(true)); if (account.available()) add(g.cloud?.name ? `Angemeldet: ${g.cloud.name}` : "Auf iPad oder PC weiterspielen", () => { this.choice = null; this.mode = "account"; this.draw(); }); add("Einstellungen", () => { this.mode = "settings"; this.draw(); }); add("Updates", () => { this.mode = "updates"; this.draw(); }); add("Steuerung", () => { this.mode = "help"; this.draw(); }); add(this.sure ? "Wirklich? Der Spielstand wird gelöscht" : "Neues Spiel", () => { if (this.sure) this.act.restart(); else { this.sure = true; this.draw(); } });
    return w;
  }
  win_settings() {
    const g = this.g, snd = g.sound, w = el("div", "win small set"); w.append(el("h2", "", "Einstellungen"));
    const slide = (id, label, min, max, step, value, show, change, done) => {
      const l = el("label", "", label), n = el("b", "", show(value)), i = el("input"); Object.assign(i, { type: "range", id, min, max, step, value }); l.htmlFor = id;
      i.oninput = () => { n.textContent = show(+i.value); change(+i.value); }; i.onchange = () => done?.(); const h = el("div", "row"); h.append(l, n); w.append(h, i);
    };
    const pct = v => Math.round(v) + " %", test = n => () => snd.start().then(() => snd.play(n, .9)).catch(() => {});
    w.append(el("h3", "", "Ton"));
    slide("vol-all", "Gesamtlautstärke", 0, 100, 5, snd.vol.all, pct, v => snd.setVol("all", v), test("Chop"));
    slide("vol-fx", "Schritte, Werkzeuge, Bauen", 0, 100, 5, snd.vol.fx, pct, v => snd.setVol("fx", v), test("Hammer"));
    slide("vol-nature", "Wald, Fluss und Feuer", 0, 100, 5, snd.vol.nature, pct, v => snd.setVol("nature", v), () => snd.start().catch(() => {}));
    const m = el("button", "", snd.vol.mute ? "Ton ist aus, einschalten" : "Ton ausschalten"); m.id = "vol-mute"; m.onclick = () => { snd.setVol("mute", !snd.vol.mute); m.textContent = snd.vol.mute ? "Ton ist aus, einschalten" : "Ton ausschalten"; }; w.append(m);
    w.append(el("h3", "", "Grafik")); const q = el("div", "row pick"); ["Niedrig", "Mittel", "Hoch"].forEach((t, i) => { const k = el("button", g.w.level === i ? "on" : "", t); k.id = "gfx-" + i; k.setAttribute("aria-pressed", g.w.level === i); k.onclick = () => { snd.setVol("gfx", i); this.act.quality(i); this.draw(); $("gfx-" + i)?.focus(); }; q.append(k); }); w.append(q);
    w.append(el("h3", "", "Maus und Blick")); slide("look-speed", "Blick-Tempo", .02, .5, .02, g.sens, v => (v * 10).toFixed(1), v => { g.sens = v; snd.setVol("look", v); });
    const b = el("button", "", "Zurück"); b.onclick = () => { if (g.running) { this.mode = "pause"; this.draw(); } else this.close(); }; w.append(b); return w;
  }
  win_help() {
    const w = el("div", "win small"), d = el("dl"); w.append(el("h2", "", "Steuerung"));
    const k = this.touch ? [["Links", "Laufen, ganz raus: rennen"], ["Rechts wischen", "Umsehen"], ["Nehmen", "Sammeln, Türen, Lager, Feuer"], ["Schlag", "Werkzeug benutzen, halten zum Fällen"], ["Beutel", "Inventar und Herstellen"], ["Bauen", "Bauen und Zurückbauen"], ["Dorf", "Aufgaben verteilen"]]
      : [["W A S D", "Laufen"], ["Maus", "Umsehen"], ["Umschalt", "Rennen"], ["Leertaste", "Springen"], ["E", "Sammeln, Türen, Lager, Feuer"], ["Linke Maustaste", "Schlagen, Bauteil setzen"], ["1 bis 8, Mausrad", "Schnellleiste"], ["I", "Inventar und Herstellen"], ["B", "Bauen"], ["V", "Zurückbauen"], ["T", "Dorf und Aufgaben"], ["M", "Karte"], ["U", "Updates"], ["R, Mausrad", "Bauteil drehen"], ["X", "Angeschautes Bauteil zurückbauen"], ["ESC oder P", "Pause"]];
    for (const [a, b] of k) d.append(el("dt", "", a), el("dd", "", b)); const b = el("button", "", "Zurück"); b.onclick = () => { this.mode = "pause"; this.draw(); }; w.append(d, b); return w;
  }

  // ---- Verschieben: ziehen oder antippen und Ziel antippen
  press(s, e) {
    if (this.drag) { this.landed(s); return; } if (!s.inv[s.idx]) return;
    const now = performance.now(); if (this.touch && this.lastTap?.[0] === s.idx && now - this.lastTap[1] < 350) { this.g.eat(s.idx); this.draw(); return; } this.lastTap = [s.idx, now];
    this.drag = { inv: s.inv, idx: s.idx, x: e.clientX, y: e.clientY }; s.classList.add("drag"); const i = icon(s.inv[s.idx].id); i.id = "ghost"; document.body.append(i); this.dragMove(e);
  }
  landed(s) { moveSlot(this.drag.inv, this.drag.idx, s.inv, s.idx); this.g.sound.play("Click", .5); this.drop(); this.draw(); }
  drop() { this.drag = null; $("ghost")?.remove(); document.querySelectorAll(".drag").forEach(e => e.classList.remove("drag")); }
  dragMove(e) { const i = $("ghost"); if (i) { i.style.left = e.clientX + "px"; i.style.top = e.clientY + "px"; } }
  dragEnd(e) {
    const d = this.drag; if (!d || (Math.hypot(e.clientX - d.x, e.clientY - d.y) < 14 && !d.held)) { if (d) d.held = true; return; }
    const t = document.elementFromPoint(e.clientX, e.clientY), s = t?.closest(".slot"); if (s?.inv) { this.landed(s); return; } if (!t?.closest(".win")) this.g.throwSlot(d.inv, d.idx); this.drop(); if (this.mode) this.draw();
  }

  // ---- Touch
  touchControls() {
    for (const e of [$("touch"), $("view")]) e.addEventListener("touchstart", x => { if (!x.target.closest("#top")) x.preventDefault(); }, { passive: false }); // keine Lupe, kein Doppeltipp-Zoom
    addEventListener("gesturestart", e => e.preventDefault());
    const g = this.g, on = (id, down, up) => { const b = $(id); b.onpointerdown = e => { e.preventDefault(); down(); }; if (up) b.onpointerup = b.onpointercancel = b.onpointerleave = up; };
    on("t-jump", () => { g.jump = true; }); on("t-use", () => g.interact()); on("t-hit", () => { if (g.placing) g.put(); else if (g.wreck) g.dismantle(); else g.hold = true; }, () => { g.hold = false; }); on("t-rot", () => g.turn(1)); on("t-cancel", () => g.cancel());
    $("t-bag").onclick = () => this.open("inventory"); $("t-build").onclick = () => this.open("build"); $("t-village").onclick = () => this.open("village"); $("t-map").onclick = () => this.open("map"); $("t-menu").onclick = () => this.open("pause");
    // Beim Schlagen mit demselben Finger weiter umsehen
    const hb = $("t-hit"); let hx = 0, hy = 0; hb.addEventListener("pointerdown", e => { hx = e.clientX; hy = e.clientY; try { hb.setPointerCapture(e.pointerId); } catch { /* geht auch ohne */ } }); hb.addEventListener("pointermove", e => { if (g.hold) { g.look((e.clientX - hx) * 2, (e.clientY - hy) * 2); hx = e.clientX; hy = e.clientY; } });
    const st = $("stick"), knob = st.firstElementChild; let sid = null; const mv = e => { const r = st.getBoundingClientRect(); let x = (e.clientX - r.left - 62) / 46, y = (e.clientY - r.top - 62) / 46; const l = Math.hypot(x, y); if (l > 1) { x /= l; y /= l; } g.move = [x, -y]; knob.style.transform = `translate(${x * 37}px,${y * 37}px)`; };
    st.onpointerdown = e => { sid = e.pointerId; st.setPointerCapture(sid); mv(e); }; st.onpointermove = e => { if (e.pointerId === sid) mv(e); }; st.onpointerup = st.onpointercancel = () => { sid = null; g.move = [0, 0]; knob.style.transform = ""; };
    const v = $("view"); let look = null; v.addEventListener("pointerdown", e => { look = { id: e.pointerId, x: e.clientX, y: e.clientY }; }); v.addEventListener("pointermove", e => { if (look?.id !== e.pointerId || g.menu) return; g.look((e.clientX - look.x) * 2.2, (e.clientY - look.y) * 2.2); look.x = e.clientX; look.y = e.clientY; }); v.addEventListener("pointerup", () => { look = null; });
  }
}
