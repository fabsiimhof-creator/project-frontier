// Bildnachbearbeitung: Umgebungsschatten, Dunst mit Sonnenlicht, Lichtstrahlen, Leuchten und Farbstimmung.
import * as THREE from "three";
const VS = "varying vec2 uvv;void main(){uvv=uv;gl_Position=vec4(position.xy,0.,1.);}";
const POS = "uniform sampler2D tDepth;uniform mat4 uInv;vec3 wpos(vec2 u,float d){vec4 p=uInv*vec4(vec3(u,d)*2.-1.,1.);return p.xyz/p.w;}";
export class Post {
  constructor(renderer) {
    this.r = renderer; this.cam = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1); this.quad = new THREE.Mesh(new THREE.PlaneGeometry(2, 2)); this.quad.frustumCulled = false; this.scene = new THREE.Scene(); this.scene.add(this.quad);
    const h = { type: THREE.HalfFloatType, depthBuffer: false }; this.main = new THREE.WebGLRenderTarget(4, 4, { type: THREE.HalfFloatType, samples: 4 }); this.main.depthTexture = new THREE.DepthTexture(4, 4, THREE.UnsignedIntType);
    this.hands = new THREE.WebGLRenderTarget(4, 4, { type: THREE.HalfFloatType, samples: 4 }); this.ao = new THREE.WebGLRenderTarget(4, 4, { depthBuffer: false }); this.b1 = new THREE.WebGLRenderTarget(4, 4, h); this.b2 = new THREE.WebGLRenderTarget(4, 4, h); this.ray = new THREE.WebGLRenderTarget(4, 4, h);
    const mat = (fragmentShader, uniforms) => new THREE.ShaderMaterial({ vertexShader: VS, fragmentShader, uniforms, depthTest: false, depthWrite: false }), u = v => ({ value: v }), D = u(this.main.depthTexture), inv = u(new THREE.Matrix4()), px = u(new THREE.Vector2());
    this.sun = u(new THREE.Vector3()); this.sunUV = u(new THREE.Vector2()); this.eye = u(new THREE.Vector3()); this.inv = inv; this.px = px;
    this.mAO = mat(`varying vec2 uvv;uniform vec2 px;uniform vec3 eye;${POS}
      void main(){float d=texture2D(tDepth,uvv).x;if(d>.9999){gl_FragColor=vec4(1.);return;}
        vec3 p=wpos(uvv,d),r=wpos(uvv+vec2(px.x,0.),texture2D(tDepth,uvv+vec2(px.x,0.)).x),l=wpos(uvv-vec2(px.x,0.),texture2D(tDepth,uvv-vec2(px.x,0.)).x),t=wpos(uvv+vec2(0.,px.y),texture2D(tDepth,uvv+vec2(0.,px.y)).x),b=wpos(uvv-vec2(0.,px.y),texture2D(tDepth,uvv-vec2(0.,px.y)).x);
        vec3 dx=length(r-p)<length(p-l)?r-p:p-l,dy=length(t-p)<length(p-b)?t-p:p-b,n=normalize(cross(dx,dy));float z=length(p-eye),rad=clamp(.55/z,.004,.09),o=0.,a=fract(52.98*fract(dot(gl_FragCoord.xy,vec2(.0671,.00584))))*6.28;
        for(int i=0;i<9;i++){float k=(float(i)+.6)/9.;vec2 s=uvv+vec2(cos(a),sin(a)*1.6)*rad*k;a+=2.4;vec3 v=wpos(s,texture2D(tDepth,s).x)-p;float m=length(v);o+=max(0.,dot(n,v/max(m,.001))-.12)*smoothstep(1.3,.2,m);}
        gl_FragColor=vec4(vec3(clamp(1.-o*.24*smoothstep(90.,30.,z),0.,1.)),1.);}`, { tDepth: D, uInv: inv, px, eye: this.eye });
    this.mBright = mat(`varying vec2 uvv;uniform sampler2D tCol;void main(){vec3 c=min(texture2D(tCol,uvv).rgb,vec3(12.));float l=max(c.r,max(c.g,c.b));gl_FragColor=vec4(c*smoothstep(.9,2.2,l),1.);}`, { tCol: u(this.main.texture) });
    this.dir = u(new THREE.Vector2()); this.mBlur = mat(`varying vec2 uvv;uniform sampler2D tCol;uniform vec2 dir;void main(){vec3 c=texture2D(tCol,uvv).rgb*.2;for(int i=1;i<6;i++){float w=.4*exp(-float(i*i)*.11)*.42;c+=(texture2D(tCol,uvv+dir*float(i)*1.4).rgb+texture2D(tCol,uvv-dir*float(i)*1.4).rgb)*w;}gl_FragColor=vec4(c,1.);}`, { tCol: u(null), dir: this.dir });
    this.mRay = mat(`varying vec2 uvv;uniform sampler2D tDepth;uniform vec2 sunUV;uniform float ratio;void main(){vec2 d=(sunUV-uvv)/26.;vec2 p=uvv+d*fract(sin(dot(gl_FragCoord.xy,vec2(12.98,78.2)))*43758.5);float s=0.,w=1.;for(int i=0;i<26;i++){vec2 q=(p-sunUV)*vec2(ratio,1.);float sky=step(.9999,texture2D(tDepth,clamp(p,.001,.999)).x);s+=sky*w*exp(-dot(q,q)*9.);w*=.955;p+=d;}gl_FragColor=vec4(vec3(s/14.),1.);}`, { tDepth: D, sunUV: this.sunUV, ratio: u(1) });
    this.look = { fogCol: u(new THREE.Color()), sunCol: u(new THREE.Color()), dens: u(.005), mist: u(0), shaft: u(0), night: u(0), rain: u(0) };
    this.mOut = mat(`varying vec2 uvv;uniform sampler2D tCol,tHands,tAO,tBloom,tRay;uniform vec2 px;uniform vec3 eye,sun,fogCol,sunCol;uniform float dens,mist,shaft,night,rain,uTime;${POS}
      vec3 aces(vec3 x){return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}
      void main(){vec3 c=texture2D(tCol,uvv).rgb;float d=texture2D(tDepth,uvv).x;
        vec2 q=px*1.5;float ao=(texture2D(tAO,uvv+q).r+texture2D(tAO,uvv-q).r+texture2D(tAO,uvv+vec2(q.x,-q.y)).r+texture2D(tAO,uvv+vec2(-q.x,q.y)).r+texture2D(tAO,uvv).r)*.2;
        vec3 p=wpos(uvv,d),v=p-eye;float z=length(v);v/=z;bool sky=d>.9999;float lum=dot(c,vec3(.3,.6,.1));
        if(!sky)c*=mix(mix(vec3(.10,.12,.16),vec3(1.),ao),vec3(1.),smoothstep(1.2,3.5,lum));
        float s=pow(max(dot(v,sun),0.),7.);vec3 fc=fogCol*(1.-.25*rain)+sunCol*s*.42*(1.-rain*.8);
        float low=exp(-max(p.y,0.)*.10),f=sky?0.:1.-exp(-pow(z*dens,1.25)*(.75+.5*low));float mf=sky?mist*smoothstep(.55,-.05,v.y)*.96:1.-exp(-z*mist*.032*(.35+low));
        c=mix(c,fc,clamp(max(f,mf),0.,1.));
        c+=sunCol*texture2D(tRay,uvv).r*shaft;
        vec4 h=texture2D(tHands,uvv);c=c*(1.-h.a)+h.rgb;c+=texture2D(tBloom,uvv).rgb*(.09+.08*night);
        c=aces(c*1.02);float g=dot(c,vec3(.3,.59,.11));c=mix(vec3(g),c,1.10-.22*rain);c=mix(c*vec3(.94,.99,1.05),c*vec3(1.05,1.01,.94),smoothstep(.12,.75,g));c=mix(c,c*c*(3.-2.*c),.22);
        vec2 e=uvv-.5;c*=1.-dot(e,e)*.42;
        c=mix(c*12.92,1.055*pow(max(c,vec3(0.)),vec3(1./2.4))-.055,step(.0031308,c));c+=(fract(sin(dot(gl_FragCoord.xy+uTime,vec2(12.98,78.2)))*43758.5)-.5)/200.;gl_FragColor=vec4(c,1.);}`,
      { tCol: u(this.main.texture), tHands: u(this.hands.texture), tAO: u(this.ao.texture), tBloom: u(this.b1.texture), tRay: u(this.ray.texture), tDepth: D, uInv: inv, px, eye: this.eye, sun: this.sun, uTime: u(0), ...this.look });
  }
  resize(w, h) { const s = (t, k) => t.setSize(Math.max(2, Math.round(w * k)), Math.max(2, Math.round(h * k))); s(this.main, 1); s(this.hands, 1); s(this.ao, .5); s(this.b1, .25); s(this.b2, .25); s(this.ray, .25); this.px.value.set(1 / w, 1 / h); this.mRay.uniforms.ratio.value = w / h; }
  pass(m, to) { this.quad.material = m; this.r.setRenderTarget(to); this.r.render(this.scene, this.cam); }
  render(scene, cam, vm, vmCam) {
    const r = this.r; r.autoClear = false; r.setClearColor(0, 0); r.setRenderTarget(this.main); r.clear(); r.render(scene, cam);
    r.setRenderTarget(this.hands); r.clear(); if (vm) r.render(vm, vmCam);
    this.inv.value.multiplyMatrices(cam.matrixWorld, cam.projectionMatrixInverse); this.eye.value.copy(cam.position);
    const p = this.sun.value.clone().multiplyScalar(300).add(cam.position).project(cam), front = this.sun.value.dot(new THREE.Vector3(0, 0, -1).applyQuaternion(cam.quaternion)); this.sunUV.value.set(p.x / 2 + .5, p.y / 2 + .5); const keep = this.look.shaft.value; this.look.shaft.value *= Math.max(0, Math.min(1, (front - .1) * 2.5));
    this.pass(this.mAO, this.ao); this.pass(this.mBright, this.b1); const b = this.mBlur.uniforms.tCol, w = this.b1.width, h = this.b1.height;
    for (const k of [1, 2.4]) { b.value = this.b1.texture; this.dir.value.set(k / w, 0); this.pass(this.mBlur, this.b2); b.value = this.b2.texture; this.dir.value.set(0, k / h); this.pass(this.mBlur, this.b1); }
    if (this.look.shaft.value > .01) this.pass(this.mRay, this.ray); this.mOut.uniforms.uTime.value = performance.now() % 1000; this.pass(this.mOut, null); this.look.shaft.value = keep;
  }
}
