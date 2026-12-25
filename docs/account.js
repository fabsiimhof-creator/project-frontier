// Spielstand mit Name und Passwort auf mehreren Geraeten. Das Passwort verlaesst das Geraet nie:
// daraus entstehen ein Ablageort und ein Schluessel, gespeichert wird nur verschluesselter Text.
import { FIREBASE_PROJECT } from "./config.js";
const KEY = "frontier-account-1", enc = new TextEncoder(), hex = b => [...b].map(v => v.toString(16).padStart(2, "0")).join(""), unhex = s => Uint8Array.from(s.match(/../g), h => parseInt(h, 16));
const b64 = b => { let s = ""; for (let i = 0; i < b.length; i += 8192) s += String.fromCharCode(...b.subarray(i, i + 8192)); return btoa(s); }, unb64 = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
const url = id => `https://firestore.googleapis.com/v1/projects/${FIREBASE_PROJECT}/databases/(default)/documents/saves/${id}`;
// Auf claude.ai uebernimmt das Claude-Konto die Uebertragung, dort sind fremde Server gesperrt.
export const available = () => !!FIREBASE_PROJECT && !!globalThis.crypto?.subtle && !window.claude;

export async function derive(name, pass) {
  const base = await crypto.subtle.importKey("raw", enc.encode(pass), "PBKDF2", false, ["deriveBits"]);
  const bits = new Uint8Array(await crypto.subtle.deriveBits({ name: "PBKDF2", hash: "SHA-256", iterations: 400000, salt: enc.encode("project-frontier|" + name.trim().toLowerCase()) }, base, 512));
  return { name: name.trim(), id: hex(bits.subarray(0, 32)), key: hex(bits.subarray(32)) };
}
const aes = (a, use) => crypto.subtle.importKey("raw", unhex(a.key), "AES-GCM", false, [use]);
export async function push(a, text) {
  const iv = crypto.getRandomValues(new Uint8Array(12)), body = new Uint8Array(await crypto.subtle.encrypt({ name: "AES-GCM", iv }, await aes(a, "encrypt"), enc.encode(text)));
  const r = await fetch(url(a.id), { method: "PATCH", headers: { "content-type": "application/json" }, body: JSON.stringify({ fields: { d: { stringValue: b64(iv) + "." + b64(body) } } }) }); if (!r.ok) throw new Error("save " + r.status);
}
/** Spielstand als Objekt oder null, wenn es zu Name und Passwort keinen gibt. */
export async function pull(a) {
  const r = await fetch(url(a.id), { cache: "no-store" }); if (r.status === 404) return null; if (!r.ok) throw new Error("load " + r.status);
  const [iv, body] = (await r.json()).fields.d.stringValue.split("."); return JSON.parse(new TextDecoder().decode(await crypto.subtle.decrypt({ name: "AES-GCM", iv: unb64(iv) }, await aes(a, "decrypt"), unb64(body))));
}
export const remembered = () => { try { return available() ? JSON.parse(localStorage.getItem(KEY)) : null; } catch { return null; } };
export const remember = a => { try { if (a) localStorage.setItem(KEY, JSON.stringify(a)); else localStorage.removeItem(KEY); } catch { /* nur bis zum Schliessen angemeldet */ } };

/** Schreibt hoechstens alle 20 Sekunden, immer den neuesten Stand. */
export class Cloud {
  constructor(a) { this.a = a; this.name = a.name; this.next = null; this.last = 0; this.state = "ok"; }
  write(text, now = false) { this.next = text; if (now) return this.flush(); clearTimeout(this.t); this.t = setTimeout(() => this.flush(), Math.max(0, 20000 - (Date.now() - this.last))); }
  async flush() {
    clearTimeout(this.t); if (!this.next || this.busy) return this.busy; const text = this.next; this.next = null; this.last = Date.now();
    this.busy = push(this.a, text).then(() => { this.state = "ok"; }, () => { this.state = "error"; this.next ??= text; }); await this.busy; this.busy = null; if (this.next) this.write(this.next);
  }
}
