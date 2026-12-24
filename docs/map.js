// Karte: Gelaende von oben, Dorf, Bewohner und eigener Standort. Norden ist oben (-Y).
import { buildOf } from "./logic.js";
const HALF = 20000;
export class WorldMap {
  constructor(game) { this.g = game; this.zoom = 1; this.base = null; }
  #ground() {
    const N = 241, t = this.g.t, c = document.createElement("canvas"); c.width = c.height = N; const x = c.getContext("2d"), im = x.createImageData(N, N);
    for (let i = 0; i < N * N; i++) {
      const h = t.h[i], l = t.h[Math.max(0, i - N - 1)], shade = Math.min(1.25, Math.max(.7, 1 + (h - l) / 260)), dirt = t.color[i * 4] / 255, rock = t.color[i * 4 + 1] / 255, wet = h < 0 ? 1 : 0;
      let r = 92 + dirt * 34, g = 112 - dirt * 18, b = 62 + dirt * 6; r += (132 - r) * rock; g += (128 - g) * rock; b += (118 - b) * rock; r *= shade; g *= shade; b *= shade; if (h < 45 && !wet) { r = 168; g = 152; b = 116; } if (wet) { r = 62; g = 116; b = 132; }
      im.data.set([r, g, b, 255], i * 4);
    }
    x.putImageData(im, 0, 0); this.base = c;
  }
  draw(cv) {
    if (!this.base) this.#ground(); const g = this.g, S = cv.width, c = cv.getContext("2d"), k = S / (HALF * 2) * this.zoom, lim = HALF - HALF / this.zoom, cx = Math.min(lim, Math.max(-lim, g.x)), cy = Math.min(lim, Math.max(-lim, g.y)), X = x => S / 2 + (x - cx) * k, Y = y => S / 2 + (y - cy) * k, u = S / 640;
    c.imageSmoothingEnabled = true; c.fillStyle = "#3c4a33"; c.fillRect(0, 0, S, S); c.drawImage(this.base, X(-24100), Y(-24100), 48200 * k, 48200 * k);
    const dot = (x, y, r, col) => { c.fillStyle = col; c.beginPath(); c.arc(x, y, r, 0, 6.3); c.fill(); };
    for (const t of g.t.trees) if (!t.gone) dot(X(t.x), Y(t.y), Math.max(1.6 * u, 190 * t.s * k), t.v < 3 ? "rgba(24,52,28,.8)" : t.v < 5 ? "rgba(122,150,72,.8)" : "rgba(64,98,40,.8)");
    for (const p of g.w.pieces) { const d = buildOf[p.id], a = p.yaw * Math.PI / 180; c.save(); c.translate(X(p.at[0]), Y(p.at[1])); c.rotate(a); c.fillStyle = d.fire ? "#ff9a3c" : p.store ? "#d9b26a" : "#e9d3a6"; c.strokeStyle = "#2a1c10"; c.lineWidth = u; const w = Math.max(4 * u, d.h[0] * 2 * k), h = Math.max(2 * u, d.h[1] * 2 * k); c.fillRect(-w / 2, -h / 2, w, h); if (["free", "foundation"].includes(d.snap)) c.strokeRect(-w / 2, -h / 2, w, h); c.restore(); }
    c.font = `700 ${14 * u}px "Alegreya Sans",sans-serif`; c.textAlign = "center"; c.lineWidth = 3 * u; const label = (s, x, y) => { c.strokeStyle = "rgba(15,22,17,.85)"; c.strokeText(s, x, y); c.fillStyle = "#efeadb"; c.fillText(s, x, y); };
    for (const v of g.village.list) if (!v.hidden) { dot(X(v.x), Y(v.y), 5.5 * u, "#0f1612"); dot(X(v.x), Y(v.y), 4 * u, "#8fd0ff"); if (this.zoom > 1) label(v.name, X(v.x), Y(v.y) - 9 * u); }
    const v = g.villageCenter(); if (v && this.zoom < 4) label("Dorf", X(v[0]), Y(v[1]) - 16 * u);
    c.save(); c.translate(X(g.x), Y(g.y)); c.rotate(g.yaw * Math.PI / 180); c.beginPath(); c.moveTo(13 * u, 0); c.lineTo(-9 * u, 8.5 * u); c.lineTo(-4 * u, 0); c.lineTo(-9 * u, -8.5 * u); c.closePath(); c.fillStyle = "#e8a23c"; c.strokeStyle = "#0f1612"; c.lineWidth = 2.5 * u; c.stroke(); c.fill(); c.restore();
    label("N", S / 2, 20 * u); const m = [200, 100, 50, 20].find(n => n * 100 * k < S * .3), w = m * 100 * k; c.fillStyle = "#efeadb"; c.fillRect(16 * u, S - 20 * u, w, 4 * u); c.textAlign = "left"; label(m + " m", 16 * u, S - 27 * u);
  }
}
