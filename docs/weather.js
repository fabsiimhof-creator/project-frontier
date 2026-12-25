// Wetter: haengt nur von der Spielzeit ab, muss also nicht gespeichert werden. Dazu Regen, Pollen, Gluehwuermchen und Funken.
import * as THREE from "three";
import { v3 } from "./world.js";
const hash = n => { const x = Math.sin(n * 127.1 + 31.7) * 43758.5453; return x - Math.floor(x); }, clamp = (v, a, b) => Math.min(b, Math.max(a, v)), BLOCK = 5;
function block(i) { if (i < 3) return [0, 0, .15]; const h = hash(i); return h < .20 ? [.55 + hash(i + .5) * .45, .25, 1] : h < .38 ? [0, .6 + hash(i + .5) * .4, .5] : [0, 0, hash(i + .3) * .6]; }
/** [Regen, Nebel, Bewoelkung], jeweils 0..1, mit weichem Uebergang. */
export function weatherAt(clock) { const i = Math.floor(clock / BLOCK), f = clock / BLOCK - i, k = clamp((f - .75) / .25, 0, 1), a = block(i), b = block(i + 1), e = k * k * (3 - 2 * k); return a.map((v, n) => v + (b[n] - v) * e); }

export class Weather {
  constructor(game) {
    this.g = game; this.now = [0, 0, 0]; const s = game.w.scene, N = 1500, p = new Float32Array(N * 6), id = new Float32Array(N * 2);
    for (let i = 0; i < N; i++) { const x = Math.random(), y = Math.random(), z = Math.random(); p.set([x, y, z, x, y, z], i * 6); id.set([0, 1], i * 2); }
    const g = new THREE.BufferGeometry(); g.setAttribute("position", new THREE.BufferAttribute(p, 3)); g.setAttribute("tip", new THREE.BufferAttribute(id, 1)); this.u = { uT: { value: 0 }, eye: { value: new THREE.Vector3() }, amt: { value: 0 }, lit: { value: 1 }, roof: { value: 0 } };
    this.rain = new THREE.LineSegments(g, new THREE.ShaderMaterial({ uniforms: this.u, transparent: true, depthWrite: false, fog: false, vertexShader: `attribute float tip;uniform float uT,amt,roof;uniform vec3 eye;varying float a;void main(){vec3 b=vec3(26.,16.,26.),o=position*b;o.y-=uT*(13.+position.x*4.);o.x+=uT*1.2;vec3 w=mod(o-eye,b)-b*.5+eye+vec3(0.,2.,0.);w.y+=tip*.42;w.x-=tip*.04;float d=length(w.xz-eye.xz);a=step(position.z,amt)*(1.-tip*.7)*smoothstep(13.,8.,d)*step(roof,d);gl_Position=projectionMatrix*viewMatrix*vec4(w,1.);}`, fragmentShader: "uniform float lit;varying float a;void main(){if(a<.01)discard;gl_FragColor=vec4(vec3(.62,.70,.78)*lit,a*.34);}" })); this.rain.frustumCulled = false; s.add(this.rain);
    const M = 260, q = new Float32Array(M * 3).map(() => Math.random()), d = new THREE.BufferGeometry(); d.setAttribute("position", new THREE.BufferAttribute(q, 3)); this.du = { uT: this.u.uT, eye: this.u.eye, day: { value: 1 }, dry: { value: 1 }, scale: { value: 700 } };
    // Tagsueber Pollen im Licht, nachts Gluehwuermchen
    this.dust = new THREE.Points(d, new THREE.ShaderMaterial({ uniforms: this.du, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, vertexShader: `uniform float uT,day,dry,scale;uniform vec3 eye;varying vec4 c;void main(){vec3 b=vec3(22.,5.,22.),o=position*b+vec3(sin(uT*.31+position.y*40.),sin(uT*.23+position.x*50.)*.6,cos(uT*.27+position.z*40.))*1.3;o.x+=uT*.12;vec3 w=mod(o-eye,b)-b*.5+eye;float d=length(w-eye),n=1.-day,blink=smoothstep(.55,1.,sin(uT*(1.1+position.x)+position.z*60.));c=mix(vec4(1.6,1.9,.35,step(position.y,.22)*blink*1.4),vec4(1.,.95,.75,.30),day);c.a*=dry*smoothstep(11.,7.,d)*smoothstep(.6,1.6,d);gl_Position=projectionMatrix*viewMatrix*vec4(w,1.);gl_PointSize=scale*mix(.055,.016,day)/max(gl_Position.w,.3);}`, fragmentShader: "varying vec4 c;void main(){float r=length(gl_PointCoord-.5)*2.;if(c.a<.01)discard;gl_FragColor=vec4(c.rgb,c.a*pow(max(1.-r,0.),1.6));}" })); this.dust.frustumCulled = false; s.add(this.dust);
    const F = 60, sp = new Float32Array(F * 3).map(() => Math.random()), e = new THREE.BufferGeometry(); e.setAttribute("position", new THREE.BufferAttribute(sp, 3)); this.fu = { uT: this.u.uT, at: { value: new THREE.Vector3(0, -99, 0) }, scale: this.du.scale };
    this.sparks = new THREE.Points(e, new THREE.ShaderMaterial({ uniforms: this.fu, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, vertexShader: "uniform float uT,scale;uniform vec3 at;varying float k;void main(){k=fract(uT*(.28+position.x*.3)+position.y);vec3 w=at+vec3((position.x-.5)*.4+sin(uT*3.+position.z*30.)*.16*k,k*2.3,(position.z-.5)*.4+cos(uT*2.6+position.x*30.)*.16*k);gl_Position=projectionMatrix*viewMatrix*vec4(w,1.);gl_PointSize=scale*.028*(1.-k*.6)/max(gl_Position.w,.3);}", fragmentShader: "varying float k;void main(){float r=length(gl_PointCoord-.5)*2.;gl_FragColor=vec4(vec3(5.,1.7,.3),max(1.-r,0.)*(1.-k));}" })); this.sparks.frustumCulled = false; s.add(this.sparks);
  }
  /** true, wenn ueber dem Spieler ein Dach ist. */
  roofed() { const g = this.g; return g.w.pieces.some(p => { const r = p.id === "Roof" || p.id === "Floor" ? 165 : p.id === "Cabin" ? 230 : 0; return r && Math.abs(p.at[0] - g.x) < r && Math.abs(p.at[1] - g.y) < r && p.at[2] + (p.id === "Cabin" ? 250 : 0) > g.z + 120; }); }
  update(dt, t) {
    const g = this.g, w = this.now = this.force ?? weatherAt(g.clock), day = g.w.day ?? 1; this.u.uT.value = t; this.u.eye.value.copy(g.cam.position); this.u.amt.value = w[0]; this.u.lit.value = .10 + .9 * day; this.rain.visible = w[0] > .02;
    this.roofT = (this.roofT ?? 0) - dt; if (this.roofT <= 0) { this.roofT = .4; this.inside = this.roofed(); } this.u.roof.value += ((this.inside ? 3.6 : 0) - this.u.roof.value) * Math.min(1, dt * 6);
    this.du.day.value = day; this.du.dry.value = clamp(1 - w[0] * 3, 0, 1); this.du.scale.value = g.renderer.domElement.height;
    const f = g.actors.filter(a => a.flames && a.build <= 0).sort((a, b) => Math.hypot(a.p.at[0] - g.x, a.p.at[1] - g.y) - Math.hypot(b.p.at[0] - g.x, b.p.at[1] - g.y))[0]; this.sparks.visible = !!f; if (f) v3(f.p.at[0], f.p.at[1], f.p.at[2] + 35, this.fu.at.value);
  }
}
