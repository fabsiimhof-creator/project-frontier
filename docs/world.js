// Darstellung: Materialien, Modelle, Gelaende, Wald, Himmel, Licht. Spielkoordinaten (cm, Z oben) werden hier in Meter mit Y oben umgerechnet.
import * as THREE from "three";
import { decode, floats, buildOf, hitsCircle } from "./logic.js";
import { TREE_HEIGHT } from "./rules.js";

export const MATS = ["Bark", "Birch", "Needles", "Leaves", "Grass", "Fern", "Rock", "Wood", "Endgrain", "Shingle", "Skin", "Cloth", "Rope", "Plain", "Flame"];
const FOLIAGE = { Needles: [[1.75, 1.42, 1.5], .05], Leaves: [[1.55, 1.22, 1.35], .07], Grass: [[1.62, 1.2, 1.35], .09], Fern: [[1.45, 1.15, 1.2], .07] }; // Farbton, Wind
export const v3 = (x, y, z, out = new THREE.Vector3()) => out.set(x / 100, z / 100, y / 100);
/** Unreal-Drehung (Pitch, Yaw, Roll in Grad) als Quaternion im Meter-System. */
export function rot(p, y, r, out = new THREE.Quaternion()) {
  const k = Math.PI / 180, sp = Math.sin(p * k), cp = Math.cos(p * k), sy = Math.sin(y * k), cy = Math.cos(y * k), sr = Math.sin(r * k), cr = Math.cos(r * k);
  const a = [cp * cy, cp * sy, sp], b = [sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp], c = [-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp];
  return out.setFromRotationMatrix(M4.set(a[0], c[0], b[0], 0, a[2], c[2], b[2], 0, a[1], c[1], b[1], 0, 0, 0, 0, 1));
}
const M4 = new THREE.Matrix4(), ONE = new THREE.Vector3(1, 1, 1);
export const time = { value: 0 };

function windPatch(mat, amount) {
  mat.onBeforeCompile = s => {
    s.uniforms.uTime = time;
    s.vertexShader = "attribute float sway;uniform float uTime;\n" + s.vertexShader.replace("#include <begin_vertex>", `#include <begin_vertex>
      #ifdef USE_INSTANCING
        vec2 wp = instanceMatrix[3].xz + position.xz;
      #else
        vec2 wp = position.xz;
      #endif
      float g = sin(uTime * 1.7 + wp.x * .35 + wp.y * .27) + .45 * sin(uTime * 4.1 + wp.x * 1.3);
      transformed.xz += sway * ${amount.toFixed(3)} * vec2(g, g * .6);`);
    // Blattkarten von beiden Seiten gleich beleuchten
    s.fragmentShader = s.fragmentShader.replace("#include <normal_fragment_begin>", THREE.ShaderChunk.normal_fragment_begin.replace("gl_FrontFacing ? 1.0 : - 1.0", "1.0"));
  };
}

export class Assets {
  constructor() { this.geo = {}; this.boxes = {}; this.lists = {}; this.mat = []; }

  async load(onProgress) {
    const names = MATS.filter(n => n !== "Plain" && n !== "Flame"), noNormal = [...Object.keys(FOLIAGE), "Endgrain"];
    const files = [...names.map(n => n + "_D"), ...names.filter(n => !noNormal.includes(n)).map(n => n + "_N"), "GroundGrass_D", "GroundDirt_D", "GroundShore_D", "Water_N"];
    let done = 0; const total = files.length + 2, tick = () => onProgress(++done / total);
    const loader = new THREE.TextureLoader(), tex = {};
    const json = async f => { const r = await fetch(f); if (!r.ok) throw new Error(f + " " + r.status); const j = await r.json(); tick(); return j; };
    const [models, world] = await Promise.all([json("data/models.json"), json("data/world.json"), ...files.map(async f => {
      const t = await loader.loadAsync(`tex/${f}.webp`);
      t.flipY = false; t.wrapS = t.wrapT = THREE.RepeatWrapping; t.anisotropy = 8;
      if (f.endsWith("_D")) t.colorSpace = THREE.SRGBColorSpace;
      if (Object.keys(FOLIAGE).includes(f.slice(0, -2))) t.wrapS = t.wrapT = THREE.ClampToEdgeWrapping;
      tex[f] = t; tick();
    })]);
    this.tex = tex;
    const rough = { Skin: .6, Wood: .82, Birch: .8 };
    this.mat = MATS.map(n => {
      if (FOLIAGE[n]) {
        const [bright, wind] = FOLIAGE[n];
        const m = new THREE.MeshLambertMaterial({ map: tex[n + "_D"], vertexColors: true, side: THREE.DoubleSide, alphaTest: .4, color: new THREE.Color(...bright) });
        windPatch(m, wind); return m;
      }
      if (n === "Flame") return new THREE.MeshBasicMaterial({ color: new THREE.Color(5, 1.7, .25), transparent: true, opacity: .8, side: THREE.DoubleSide, depthWrite: false });
      return new THREE.MeshStandardMaterial({ map: tex[n + "_D"] ?? null, normalMap: tex[n + "_N"] ?? null, vertexColors: true, roughness: rough[n] ?? .92, metalness: 0 });
    });
    for (const m of models) this.#model(m);
    return world[0];
  }

  #model(m) {
    const g = new THREE.BufferGeometry(), p = new Int16Array(decode(m.p).buffer), n = new Int8Array(decode(m.n).buffer), c = decode(m.c), count = p.length / 3;
    const pos = new Float32Array(p.length), nor = new Float32Array(p.length), col = new Float32Array(p.length), sway = new Float32Array(count);
    const card = new Uint8Array(count), idx = new Uint16Array(decode(m.i).buffer);
    for (const [mat, start, len] of m.g) if (FOLIAGE[MATS[mat]]) for (let i = start; i < start + len; i++) card[idx[i]] = 1;
    for (let i = 0; i < p.length; i++) { pos[i] = p[i] * m.s / 100; nor[i] = n[i] / 127; }
    for (let i = 0; i < count; i++) { for (let k = 0; k < 3; k++) col[i * 3 + k] = c[i * 4 + k] / 170; sway[i] = card[i] ? c[i * 4 + 3] / 170 : 0; }
    const at = (n2, a, k) => g.setAttribute(n2, new THREE.BufferAttribute(a, k));
    at("position", pos, 3); at("normal", nor, 3); at("color", col, 3); at("sway", sway, 1); at("uv", floats(m.u), 2);
    g.setIndex(new THREE.BufferAttribute(idx, 1));
    m.g.forEach(([, start, len], i) => g.addGroup(start, len, i));
    g.computeBoundingSphere();
    this.geo[m.id] = g; this.boxes[m.id] = m.b; this.lists[m.id] = m.g.map(([mat]) => this.mat[mat]);
  }

  mesh(id, material) {
    const m = new THREE.Mesh(this.geo[id], material ?? this.lists[id]);
    m.castShadow = m.receiveShadow = !material;
    return m;
  }
}

/** Zeigt nur die Objekte in der Naehe des Spielers: haelt die Dreieckszahl klein. */
export class NearSet {
  constructor(scene, geo, mats, spawns, radius, { cap = 600, shadow = false, sink = 0 } = {}) {
    this.spawns = spawns; this.r2 = (radius * 100) ** 2; this.slot = new Map(); this.sink = sink;
    this.mesh = new THREE.InstancedMesh(geo, mats, cap);
    this.mesh.castShadow = shadow; this.mesh.receiveShadow = true; this.mesh.frustumCulled = false; this.mesh.count = 0; this.cap = cap;
    scene.add(this.mesh);
  }
  matrix(s, out = new THREE.Matrix4()) {
    const k = s.s, z = s.sz ?? k;
    return out.compose(v3(s.x, s.y, s.z - this.sink), rot(0, s.yaw, 0), new THREE.Vector3(k, z, k));
  }
  refresh(x, y) {
    let n = 0; this.slot.clear();
    for (const s of this.spawns) {
      if (s.gone || (s.x - x) ** 2 + (s.y - y) ** 2 > this.r2 || n >= this.cap) continue;
      this.mesh.setMatrixAt(n, this.matrix(s, M4)); this.slot.set(s, n++);
    }
    this.mesh.count = n; this.mesh.instanceMatrix.needsUpdate = true;
  }
  tilt(s, axis, angle) {
    const i = this.slot.get(s); if (i === undefined) return;
    const m = this.matrix(s), p = new THREE.Vector3().setFromMatrixPosition(m);
    m.setPosition(0, 0, 0).premultiply(new THREE.Matrix4().makeRotationAxis(axis, angle)).setPosition(p);
    this.mesh.setMatrixAt(i, m); this.mesh.instanceMatrix.needsUpdate = true;
  }
}

const TILE = 700, TR = 4, SIDE = TR * 2 + 1, PER = 105;

export class World {
  constructor(renderer, assets, terrain) {
    this.renderer = renderer; this.a = assets; this.t = terrain; this.scene = new THREE.Scene(); this.pieces = [];
    this.dead = new THREE.Vector2(1e9, 1e9); this.hour = -9;
    this.#light(); this.#sky(); this.#ground(); this.#water(); this.#forest(); this.#grass();
  }

  #light() {
    const s = this.scene;
    this.sun = new THREE.DirectionalLight(0xffffff, 3); this.sun.castShadow = true; this.sun.shadow.mapSize.set(2048, 2048);
    Object.assign(this.sun.shadow.camera, { left: -45, right: 45, top: 45, bottom: -45, near: 1, far: 220 }); this.sun.shadow.bias = -.0006; this.sun.shadow.normalBias = .05;
    this.hemi = new THREE.HemisphereLight(0xbcd2ea, 0x4b4a33, 1);
    this.fires = [0, 1].map(() => { const l = new THREE.PointLight(0xff8a35, 0, 17, 1.7); s.add(l); return l; });
    s.add(this.sun, this.sun.target, this.hemi); s.fog = new THREE.FogExp2(0xa9bccb, .0052);
  }

  #sky() {
    this.skyU = { sun: { value: new THREE.Vector3(0, 1, 0) }, day: { value: 1 }, dusk: { value: 0 }, uTime: time };
    const mat = new THREE.ShaderMaterial({ side: THREE.BackSide, depthWrite: false, depthTest: false, fog: false, uniforms: this.skyU,
      vertexShader: "varying vec3 d;void main(){d=normalize(position);gl_Position=projectionMatrix*vec4(mat3(modelViewMatrix)*position,1.);}",
      fragmentShader: `varying vec3 d;uniform vec3 sun;uniform float day,dusk,uTime;
        float h(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
        float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
        float fbm(vec2 p){float s=0.,a=.5;for(int i=0;i<5;i++){s+=a*n(p);p=p*2.1+7.;a*=.5;}return s;}
        void main(){vec3 v=normalize(d);float u=max(v.y,0.),m=max(dot(v,sun),0.);
          vec3 c=mix(vec3(.56,.70,.82),vec3(.09,.25,.55),pow(u,.55))*day;
          c+=mix(vec3(.030,.042,.075),vec3(.006,.010,.026),u)*(1.-day);
          c+=vec3(1.,.42,.13)*dusk*pow(1.-u,5.)*(.25+.75*m);
          c+=vec3(1.,.86,.62)*(pow(m,900.)*9.+pow(m,24.)*.22)*max(day,dusk);
          if(v.y>.02){vec2 p=v.xz/(v.y+.12)*1.25+uTime*.004;float k=smoothstep(.50,.78,fbm(p));vec3 cl=mix(vec3(.05,.06,.09),mix(vec3(1.,.99,.96),vec3(1.,.62,.40),dusk),max(day,dusk*.8));c=mix(c,cl,k*smoothstep(.02,.2,v.y)*.82);
            vec2 q=floor(v.xz/(v.y+.4)*190.);c+=vec3(.8,.85,1.)*step(.9968,h(q))*(1.-k)*(1.-day)*h(q+3.)*.8;}
          gl_FragColor=vec4(c,1.);
          #include <tonemapping_fragment>
          #include <colorspace_fragment>
        }` });
    this.sky = new THREE.Mesh(new THREE.SphereGeometry(10, 32, 20), mat); this.sky.renderOrder = -10; this.sky.frustumCulled = false; this.scene.add(this.sky);
    this.pmrem = new THREE.PMREMGenerator(this.renderer); this.skyScene = new THREE.Scene(); this.skyScene.add(new THREE.Mesh(this.sky.geometry, mat));
  }

  #ground() {
    const N = 241, t = this.t, pos = new Float32Array(N * N * 3), uv = new Float32Array(N * N * 2), sp = new Float32Array(N * N * 4), idx = [];
    for (let j = 0, i = 0; j < N; j++) for (let k = 0; k < N; k++, i++) {
      const x = k * 200 - 24000, y = j * 200 - 24000;
      pos.set([x / 100, t.h[i] / 100, y / 100], i * 3); uv.set([x / 300, y / 300], i * 2);
      for (let c = 0; c < 4; c++) sp[i * 4 + c] = t.color[i * 4 + c] / 255;
      if (k < N - 1 && j < N - 1) idx.push(i, i + N, i + 1, i + 1, i + N, i + N + 1);
    }
    const g = new THREE.BufferGeometry();
    g.setAttribute("position", new THREE.BufferAttribute(pos, 3)); g.setAttribute("uv", new THREE.BufferAttribute(uv, 2)); g.setAttribute("splat", new THREE.BufferAttribute(sp, 4)); g.setIndex(idx); g.computeVertexNormals();
    const x = this.a.tex, m = new THREE.MeshStandardMaterial({ map: x.GroundGrass_D, roughness: .97, color: new THREE.Color(1.5, 1.5, 1.5) });
    m.onBeforeCompile = s => {
      Object.assign(s.uniforms, { tDirt: { value: x.GroundDirt_D }, tRock: { value: x.Rock_D }, tShore: { value: x.GroundShore_D } });
      s.vertexShader = "attribute vec4 splat;varying vec4 vS;\n" + s.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\nvS=splat;");
      s.fragmentShader = "varying vec4 vS;uniform sampler2D tDirt,tRock,tShore;\n" + s.fragmentShader.replace("#include <map_fragment>", `
        vec3 gc=mix(texture2D(map,vMapUv).rgb,texture2D(map,vMapUv*.23).rgb,.4);
        vec3 dc=mix(texture2D(tDirt,vMapUv).rgb,texture2D(tDirt,vMapUv*.27).rgb,.35);
        float e=(dc.g-gc.g)*1.6;
        gc=mix(gc,dc,smoothstep(.15,.85,vS.r+e));gc=mix(gc,texture2D(tRock,vMapUv*.8).rgb,vS.g);gc=mix(gc,texture2D(tShore,vMapUv).rgb,vS.b);
        diffuseColor.rgb*=gc*vS.a;`);
    };
    const mesh = new THREE.Mesh(g, m); mesh.receiveShadow = true; this.scene.add(mesh);
  }

  #water() {
    const n = this.a.tex.Water_N.clone(); n.repeat.set(110, 110); n.needsUpdate = true; this.waterN = n;
    const m = new THREE.MeshStandardMaterial({ color: 0x18423f, roughness: .07, metalness: .1, transparent: true, opacity: .84, normalMap: n, normalScale: new THREE.Vector2(.32, .32), envMapIntensity: 1.25 });
    const w = new THREE.Mesh(new THREE.PlaneGeometry(480, 480), m); w.rotation.x = -Math.PI / 2; w.receiveShadow = true; this.scene.add(w);
  }

  #forest() {
    const { a, t, scene } = this, by = (list, v) => list.filter(s => s.v === v);
    this.sets = []; const add = (id, spawns, r, o) => { const s = new NearSet(scene, a.geo[id], a.lists[id], spawns, r, o); this.sets.push(s); return s; };
    this.treeSets = TREE_HEIGHT.map((_, v) => add("Tree" + v, by(t.trees, v), 46, { shadow: true, cap: 130, sink: 8 }));
    this.farSets = TREE_HEIGHT.map((_, v) => this.#impostor(v, by(t.trees, v)));
    for (let v = 0; v < 3; v++) add("Boulder" + v, by(t.boulders, v), 150, { shadow: true, cap: 80 });
    for (let v = 0; v < 6; v++) add("Pickup" + v, by(t.pickups, v), v === 3 ? 60 : 38, { shadow: v === 3, cap: 150 });
    ["Bush", "Fern", "Flower"].forEach((id, v) => add(id, by(t.shrubs, v), v ? 38 : 60, { shadow: v === 0, cap: 260 }));
    this.stumps = []; add("Stump", this.stumps, 70, { shadow: true, cap: 200 });
    this.bareBushes = []; add("Bush", this.bareBushes, 60, { shadow: true, cap: 100 });
  }

  /** Ferne Baeume: jede Sorte wird einmal fotografiert und als gekreuzte Flaechen gezeigt. */
  #impostor(v, spawns) {
    const H = TREE_HEIGHT[v] / 100 + .6, W = H * .56, R = this.renderer, rt = new THREE.WebGLRenderTarget(256, 456, { generateMipmaps: true, minFilter: THREE.LinearMipmapLinearFilter });
    const id = "Tree" + v, s = new THREE.Scene(), cam = new THREE.OrthographicCamera(-W / 2, W / 2, H - .3, -.3, .1, 60);
    const basic = this.a.lists[id].map(m => { const b = new THREE.MeshBasicMaterial({ map: m.map, vertexColors: true, side: THREE.DoubleSide, alphaTest: m.alphaTest ? .3 : 0, color: m.color }); return b; });
    s.add(new THREE.Mesh(this.a.geo[id], basic)); cam.position.z = 25;
    const tone = R.toneMapping, clear = R.getClearAlpha(); R.toneMapping = THREE.NoToneMapping; R.setClearColor(v < 3 ? 0x0c1a08 : 0x1d3009, 0); R.setRenderTarget(rt); R.clear(); R.render(s, cam); R.setRenderTarget(null); R.toneMapping = tone; R.setClearAlpha(clear);
    const pos = [], uv = [], nor = [], idx = [];
    for (const [cx, cz] of [[1, 0], [0, 1]]) { const b = pos.length / 3; for (const [u, w] of [[-1, 0], [1, 0], [1, 1], [-1, 1]]) { pos.push(cx * u * W / 2, w * H - .3, cz * u * W / 2); uv.push(u / 2 + .5, w); nor.push(cx * u * .4, .8, cz * u * .4); } idx.push(b, b + 1, b + 2, b, b + 2, b + 3); }
    const g = new THREE.BufferGeometry(); g.setAttribute("position", new THREE.Float32BufferAttribute(pos, 3)); g.setAttribute("uv", new THREE.Float32BufferAttribute(uv, 2)); g.setAttribute("normal", new THREE.Float32BufferAttribute(nor, 3)); g.setIndex(idx);
    const m = new THREE.MeshLambertMaterial({ map: rt.texture, alphaTest: .35, side: THREE.DoubleSide, color: new THREE.Color(.82, .82, .82) }); windPatch(m, 0); g.setAttribute("sway", new THREE.Float32BufferAttribute(new Float32Array(8), 1));
    const mesh = new THREE.InstancedMesh(g, m, spawns.length + 320); mesh.frustumCulled = false; mesh.count = 0; this.scene.add(mesh);
    return { mesh, spawns };
  }

  #grass() {
    this.grass = new THREE.InstancedMesh(this.a.geo.Grass, this.a.lists.Grass, SIDE * SIDE * PER); this.grass.frustumCulled = false; this.grass.receiveShadow = true;
    this.tiles = Array.from({ length: SIDE * SIDE }, () => ({ x: 1e9, y: 1e9 })); this.scene.add(this.grass);
  }
  #fillTile(slot, tx, ty) {
    this.tiles[slot].x = tx; this.tiles[slot].y = ty;
    let seed = (tx * 73856093 ^ ty * 19349663) >>> 0; const r = () => (seed = (Math.imul(seed, 196314165) + 907633515) >>> 0) / 4294967296;
    const near = this.pieces.filter(p => buildOf[p.id].snap !== "fence" && Math.abs(p.at[0] - (tx + .5) * TILE) < TILE + 300 && Math.abs(p.at[1] - (ty + .5) * TILE) < TILE + 300);
    const up = new THREE.Vector3(0, 1, 0), q = new THREE.Quaternion(), n = new THREE.Vector3();
    for (let i = 0; i < PER; i++) {
      const x = (tx + r()) * TILE, y = (ty + r()) * TILE, yaw = r() * 6.28, size = .7 + r() * .75, keep = r(), z = this.t.height(x, y);
      if (z < 45 || keep > this.t.grassAt(x, y) || near.some(p => hitsCircle(buildOf[p.id], p.at, p.yaw, x, y, z, 14, 40))) M4.makeScale(0, 0, 0);
      else { const [a, b, c] = this.t.normal(x, y); q.setFromUnitVectors(up, n.set(a, c, b)).multiply(Q2.setFromAxisAngle(up, yaw)); M4.compose(v3(x, y, z), q, ONE.clone().multiplyScalar(size)); }
      this.grass.setMatrixAt(slot * PER + i, M4);
    }
    this.grass.instanceMatrix.needsUpdate = true;
  }
  dirtyGrass(at) { for (const t of this.tiles) if (Math.abs((t.x + .5) * TILE - at[0]) < TILE + 100 && Math.abs((t.y + .5) * TILE - at[1]) < TILE + 100) t.x = 1e9; }

  refresh(x, y) {
    this.dead.set(x, y);
    for (const s of this.sets) s.refresh(x, y);
    for (const f of this.farSets) {
      let n = 0;
      for (const s of f.spawns) { const d = (s.x - x) ** 2 + (s.y - y) ** 2; if (s.gone || d < 4600 ** 2) continue; f.mesh.setMatrixAt(n++, M4.compose(v3(s.x, s.y, s.z), rot(0, s.yaw, 0), ONE.clone().multiplyScalar(s.s))); }
      f.mesh.count = n; f.mesh.instanceMatrix.needsUpdate = true;
    }
  }
  markDirty() { this.dead.set(1e9, 1e9); }

  update(x, y, z, hour, all) {
    if (Math.hypot(x - this.dead.x, y - this.dead.y) > 500) this.refresh(x, y);
    const cx = Math.floor(x / TILE), cy = Math.floor(y / TILE); let left = all ? 999 : 2;
    for (let dy = -TR; dy <= TR && left; dy++) for (let dx = -TR; dx <= TR && left; dx++) {
      const tx = cx + dx, ty = cy + dy, slot = ((ty % SIDE + SIDE) % SIDE) * SIDE + (tx % SIDE + SIDE) % SIDE, t = this.tiles[slot];
      if (t.x !== tx || t.y !== ty) { this.#fillTile(slot, tx, ty); left--; }
    }
    this.waterN.offset.set(time.value * .012, time.value * .03);
    this.#daylight(hour, x, y, z);
  }

  #daylight(hour, x, y, z) {
    const e = 52 * Math.sin((hour - 6) / 12 * Math.PI), az = (-80 + (hour - 6) / 12 * 160) * Math.PI / 180, k = Math.PI / 180;
    const step = (a, b, v) => { v = Math.min(1, Math.max(0, (v - a) / (b - a))); return v * v * (3 - 2 * v); };
    const day = step(-5, 12, e), dusk = step(-9, 1, e) * (1 - step(4, 20, e)), night = e < -3;
    const sunDir = new THREE.Vector3(-Math.cos(e * k) * Math.cos(az), Math.sin(e * k), -Math.cos(e * k) * Math.sin(az));
    const l = night ? new THREE.Vector3(.35, .8, .45).normalize() : sunDir.clone().setY(Math.max(sunDir.y, .09)).normalize(), c = v3(x, y, z);
    // Schattenkarte in ganzen Schritten mitbewegen, damit Kanten nicht flimmern
    c.set(Math.round(c.x / 2) * 2, Math.round(c.y / 2) * 2, Math.round(c.z / 2) * 2);
    this.sun.target.position.copy(c); this.sun.position.copy(c).addScaledVector(l, 110);
    this.sun.color.setRGB(1, night ? .82 : 1 - .42 * dusk - .05, night ? 1.25 : .88 - .55 * dusk); if (night) this.sun.color.r = .6;
    this.sun.intensity = night ? .42 * step(-3, -10, e) : 3.6 * step(-3, 9, e);
    this.hemi.intensity = .38 + .57 * day; this.hemi.color.setRGB(.55 + .2 * day, .65 + .18 * day, .95);
    this.skyU.sun.value.copy(sunDir); this.skyU.day.value = day; this.skyU.dusk.value = dusk;
    this.scene.fog.color.setRGB(.022 + .50 * day + .22 * dusk, .032 + .60 * day + .07 * dusk, .058 + .66 * day);
    this.scene.environmentIntensity = .30 + .35 * day; this.day = day;
    if (Math.abs(hour - this.hour) > .35) { this.hour = hour; const old = this.env; this.env = this.pmrem.fromScene(this.skyScene, 0, .1, 100); this.scene.environment = this.env.texture; old?.dispose(); }
  }
}
const Q2 = new THREE.Quaternion();
