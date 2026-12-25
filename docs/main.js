// Start: laden, Eingaben verbinden, Bildschleife.
import * as THREE from "three";
import { Assets, World, time } from "./world.js";
import { Terrain } from "./logic.js";
import { Game } from "./game.js";
import { UI } from "./ui.js";
import * as account from "./account.js";

const $ = id => document.getElementById(id), canvas = $("view"), ui = new UI();
const status = t => { $("status").textContent = t; };

/** Zweitkopie des Spielstands im Konto, falls die Seite auf claude.ai laeuft. Sonst bleibt es beim Browser-Speicher. */
async function cloudSave() {
  try {
    const db = await window.claude?.use?.("db"), user = db && await window.claude.use("user"), id = user && await user.id(); if (!id) return null;
    const doc = db.doc(`data/users/${id}/frontier`); let busy = false, next = null;
    const write = async s => { if (busy) { next = s; return; } busy = true; try { await doc.set({ save: s }); } catch { /* Browser-Kopie bleibt */ } busy = false; if (next) { const n = next; next = null; write(n); } };
    const snap = await doc.get(); return { write, saved: snap.exists && snap.data().save ? JSON.parse(snap.data().save) : null };
  } catch { return null; }
}

async function boot() {
  const renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: "high-performance" });
  renderer.shadowMap.enabled = true; renderer.shadowMap.type = THREE.PCFShadowMap; renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.toneMappingExposure = 1.05; renderer.info.autoReset = true;
  const assets = new Assets(), data = await assets.load(p => { $("load").firstElementChild.style.width = p * 100 + "%"; });
  status("Wald wird gepflanzt"); await new Promise(r => setTimeout(r, 30));
  const terrain = new Terrain(data), world = new World(renderer, assets, terrain), game = new Game(renderer, assets, terrain, world, ui);
  let quality = ui.ipad ? 1.4 : ui.touch ? 1.25 : 1.6, slow = 0, frames = 0;
  const resize = () => { renderer.setPixelRatio(Math.min(devicePixelRatio, quality)); renderer.setSize(innerWidth, innerHeight, false); game.resize(innerWidth, innerHeight); }; addEventListener("resize", resize); resize();
  const gl = renderer.getContext(), hdr = !!(gl.getExtension("EXT_color_buffer_float") || gl.getExtension("EXT_color_buffer_half_float"));
  const setLevel = n => { world.setLevel(hdr ? n : 0); 
    /* aeltere Geraete koennen die Bildeffekte nicht */ if (game.running) world.update(game.x, game.y, game.z, game.hour, true); }; setLevel(game.sound.vol.gfx ?? (ui.ipad ? 1 : ui.touch ? 0 : 2));

  // ---- Maus: gefangen, wenn der Browser es erlaubt, sonst mit gedrueckter rechter Taste umsehen
  let free = false; const locked = () => document.pointerLockElement === canvas;
  const grab = () => { if (ui.touch || free || locked()) return; try { const p = canvas.requestPointerLock(); p?.catch?.(() => { if (!locked() && !game.triedLock) { game.triedLock = true; } }); } catch { free = true; } };
  const release = () => { if (locked()) document.exitPointerLock(); };
  document.addEventListener("pointerlockerror", () => { game.lockFails = (game.lockFails || 0) + 1; if (game.lockFails > 1 && !free) { free = true; ui.toast("Maus lässt sich hier nicht fangen: mit gedrückter rechter Taste umsehen"); } });
  document.addEventListener("pointerlockchange", () => { if (locked()) { game.lockFails = 0; } else if (game.running && !ui.mode && !free) ui.open("pause"); });
  let restarting = false; game.sens = game.sound.vol.look ?? game.sens;
  const el = document.documentElement, fsOn = el.requestFullscreen ?? el.webkitRequestFullscreen, fsOff = document.exitFullscreen ?? document.webkitExitFullscreen, canFs = fsOn && (document.fullscreenEnabled ?? document.webkitFullscreenEnabled);
  const fullscreen = canFs ? () => { try { const r = (document.fullscreenElement ?? document.webkitFullscreenElement) ? fsOff.call(document) : fsOn.call(el); r?.catch?.(() => {}); } catch { /* hier nicht erlaubt */ } } : null;
  // iPad und iPhone halten den Ton an, wenn die App gewechselt wird
  addEventListener("pointerdown", () => { const c = game.sound.ctx; if (c && c.state !== "running") c.resume().catch(() => {}); }, true);
  const label = () => { $("account").textContent = game.cloud?.name ? `Angemeldet: ${game.cloud.name}` : "Auf iPad oder PC weiterspielen"; };
  const localSave = () => { if (game.running) game.save(); return Game.local(); };
  /** Anmelden und mit dem gewaehlten Spielstand weitermachen. */
  const login = async (acc, chosen) => {
    account.remember(acc); game.cloud = new account.Cloud(acc); if (chosen) { await game.cloud.write(JSON.stringify(chosen), true); restarting = game.wiped = true; try { localStorage.setItem("frontier-save-1", JSON.stringify(chosen)); } catch { /* kommt aus dem Netz */ } location.reload(); return; }
    ui.choice = null; label(); ui.draw(); ui.toast("Angemeldet als " + acc.name);
  };
  ui.bind(game, { grab, release, fullscreen, label, localSave, login, quality: n => { quality = ui.ipad ? 1.4 : ui.touch ? 1.25 : 1.6; slow = frames = 0; setLevel(n); resize(); }, restart: async () => { restarting = game.wiped = true; Game.wipe(); if (game.cloud?.name) { account.remember(null); game.cloud = null; } else if (game.cloud) await game.cloud.write(""); location.reload(); } });

  canvas.addEventListener("pointerdown", e => {
    if (!game.running || ui.mode || ui.touch) return; e.preventDefault();
    if (!locked() && !free) { grab(); return; }
    if (e.button === 0) { if (game.placing) game.put(); else if (game.wreck) game.dismantle(); else game.hold = true; }
    if (e.button === 2) { if (game.placing || (game.wreck && !free)) game.cancel(); else game.peek = true; }
  });
  addEventListener("pointerup", e => { if (e.button === 0 && !ui.touch) game.hold = false; if (e.button === 2) game.peek = false; });
  addEventListener("mousemove", e => { if (game.running && !ui.mode && (locked() || (free && game.peek))) game.look(e.movementX, e.movementY); });
  addEventListener("contextmenu", e => e.preventDefault());
  addEventListener("wheel", e => { if (!game.running || ui.mode) return; const d = Math.sign(e.deltaY); if (game.placing) game.turn(d); else { game.hot = (game.hot + d + 8) % 8; game.swing = -1; } }, { passive: true });
  addEventListener("keydown", e => {
    if (!game.running || e.repeat) return; const c = e.code; if (e.target.tagName === "INPUT" && e.target.type !== "range") return;
    if (["Space", "Tab", "ArrowUp", "ArrowDown"].includes(c) && !ui.mode) e.preventDefault();
    if (ui.mode) { const m = ui.mode; if (c === "Escape" || c === "KeyP" || (c === "KeyI" && (m === "inventory" || m === "storage")) || (c === "KeyE" && m === "storage") || (c === "KeyB" && m === "build") || (c === "KeyV" && m === "remove") || (c === "KeyM" && m === "map") || (c === "KeyT" && m === "village") || (c === "KeyU" && m === "updates")) { if (m === "help" || m === "settings" || m === "account") { ui.mode = "pause"; ui.draw(); } else ui.close(); } return; }
    game.keys.add(c);
    if (c === "Escape" || c === "KeyP") { if (game.placing || game.wreck) game.cancel(); else ui.open("pause"); }
    else if (c === "KeyI") ui.open("inventory"); else if (c === "KeyB") ui.open("build"); else if (c === "KeyV") ui.open("remove"); else if (c === "KeyM") ui.open("map"); else if (c === "KeyT") ui.open("village"); else if (c === "KeyU") ui.open("updates"); else if (c === "KeyE") game.interact(); else if (c === "KeyX") game.dismantle(); else if (c === "KeyR" && game.placing) game.turn(buildOfSnapFree(game) ? 6 : 1); else if (c === "Space") game.jump = true;
    else if (/^Digit[1-8]$/.test(c)) { game.hot = +c[5] - 1; game.swing = -1; }
  });
  const buildOfSnapFree = g => ["Camp", "Workbench", "Cabin", "Storehouse"].includes(g.placing);
  addEventListener("keyup", e => game.keys.delete(e.code)); addEventListener("blur", () => { game.keys.clear(); game.hold = false; });
  addEventListener("pagehide", () => { if (!restarting) game.save(); }); document.addEventListener("visibilitychange", () => { if (document.hidden && !restarting) { game.save(); game.cloud?.flush?.(); } });

  // ---- Titelbild: ruhige Fahrt ueber die Lichtung
  let last = performance.now(), t0 = last; game.hour = 17.1;
  const frame = now => {
    const dt = (now - last) / 1000; last = now;
    if (!game.running) { const a = (now - t0) / 1000; game.x = -900; game.y = -700; game.z = terrain.height(-900, -700) + 40; game.yaw = 58 + Math.sin(a * .06) * 14; game.pitch = 1; }
    game.update(dt); game.render(); ui.frame();
    // Zu langsam? Aufloesung stufenweise senken.
    if (game.running && !document.hidden) { frames++; if (dt > 1 / 32) slow++; if (frames >= 150) { if (slow > 90) { // erst feinere Aufloesung opfern, dann die Grafikstufe, wenn der Spieler sie nicht selbst gewaehlt hat
        if (Math.min(quality, devicePixelRatio) > (world.level ? 1.01 : .7)) { quality = Math.min(quality, devicePixelRatio) - .25; resize(); }
        else if (world.level && game.sound.vol.gfx === undefined) { setLevel(world.level - 1); ui.toast("Grafik angepasst, damit es flüssig läuft"); } else if (quality > .7) { quality -= .15; resize(); } } frames = slow = 0; } }
    requestAnimationFrame(frame);
  };
  world.update(-900, -700, 0, game.hour, true); requestAnimationFrame(frame);

  let save = Game.local(); $("load").hidden = true; $("play").hidden = false; $("play").textContent = save ? "Weiterspielen" : "Spielen"; status(ui.touch ? "Links laufen, rechts wischen zum Umsehen" : "W A S D laufen, Maus umsehen, E sammeln");
  $("hint").textContent = ui.touch ? ui.ipad ? "Tipp: über Teilen „Zum Home-Bildschirm“ läuft es im Vollbild wie eine App." : "Am besten im Querformat." : "ESC öffnet das Menü mit der ganzen Steuerung.";
  const acc = account.remembered(); $("account").hidden = !account.available(); $("account").onclick = () => { ui.choice = null; ui.open("account"); };
  if (acc) { game.cloud = new account.Cloud(acc); $("play").disabled = true; Promise.race([account.pull(acc), new Promise((_, no) => setTimeout(no, 6000))]).then(s => { if (s && s.at > (save?.at ?? 0)) { save = s; $("play").textContent = "Weiterspielen"; } }, () => ui.toast("Offline: du spielst mit dem Stand von diesem Gerät")).finally(() => { $("play").disabled = false; }); }
  label();
  const cloud = acc ? null : cloudSave().then(c => { if (game.cloud) return; game.cloud = c; if (c?.saved && !game.running && c.saved.at > (save?.at ?? 0)) { save = c.saved; $("play").textContent = "Weiterspielen"; } });
  $("settings").hidden = false; $("settings").onclick = () => ui.open("settings");
  $("play").onclick = () => {
    game.sound.start().catch(() => {}); game.reset(); if (save) { try { game.restore(save); } catch (e) { console.error(e); } } game.sens = game.sound.vol.look ?? game.sens;
    $("title").hidden = true; game.running = true; game.menu = false; world.update(game.x, game.y, game.z, game.hour, true); grab(); ui.big(save ? "Willkommen zurück" : "Willkommen in deinem Wald");
  };
  globalThis.frontier = { game, ui, world, terrain, time, cloud };
}

boot().catch(e => { console.error(e); $("load").hidden = true; status(/webgl/i.test(e.message) ? "Dein Browser zeigt keine 3D-Grafik an. Schalte die Hardwarebeschleunigung ein oder nimm Chrome oder Edge." : "Der Wald konnte nicht geladen werden. Lade die Seite neu."); });
