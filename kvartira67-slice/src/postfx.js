import * as THREE from 'three';

/* Custom post pipeline: bloom (dual-filter), chromatic aberration, vignette, grain,
   grade, scanline-free, 23:67 clock digits untouched. Includes separate render targets
   for peephole and mirror views processed by the same pipeline. */

const quadGeo = new THREE.PlaneGeometry(2, 2);

function makeTarget(w, h, opts = {}) {
  return new THREE.WebGLRenderTarget(w, h, {
    type: THREE.HalfFloatType,
    minFilter: THREE.LinearFilter,
    magFilter: THREE.LinearFilter,
    format: THREE.RGBAFormat,
    ...opts,
  });
}

const VERT = `varying vec2 vUv; void main(){ vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }`;

/* ---------------------------------------------------------------- bright */
const BRIGHT_FRAG = `
uniform sampler2D tDiffuse; uniform float threshold; varying vec2 vUv;
void main(){
  vec3 c = texture2D(tDiffuse, vUv).rgb;
  float l = max(c.r, max(c.g, c.b));
  float w = smoothstep(threshold, threshold + 0.35, l);
  gl_FragColor = vec4(c * w, 1.0);
}`;

/* ---------------------------------------------------------------- blur */
const BLUR_FRAG = `
uniform sampler2D tDiffuse; uniform vec2 dir; varying vec2 vUv;
void main(){
  vec3 sum = vec3(0.0);
  float wsum = 0.0;
  for(int i=-6;i<=6;i++){
    float fi = float(i);
    float w = exp(-fi*fi/18.0);
    sum += texture2D(tDiffuse, vUv + dir*fi).rgb * w;
    wsum += w;
  }
  gl_FragColor = vec4(sum/wsum, 1.0);
}`;

/* ---------------------------------------------------------------- final */
const FINAL_FRAG = `
uniform sampler2D tDiffuse;
uniform sampler2D tBloomA;
uniform sampler2D tBloomB;
uniform float uTime;
uniform float uBloom;
uniform float uVignette;
uniform float uGrain;
uniform float uCA;
uniform float uWarm;
uniform float uDark;
uniform float uPulse;
uniform vec4 uFade;
uniform float uDesat;
varying vec2 vUv;

float hash(vec2 p){ return fract(sin(dot(p, vec2(127.1,311.7))) * 43758.5453); }

void main(){
  vec2 uv = vUv;
  vec2 center = uv - 0.5;
  float r2 = dot(center, center);

  // chromatic aberration (radial)
  vec2 dir = normalize(center + 1e-6);
  float ca = uCA * (0.6 + r2 * 2.2);
  vec3 col;
  col.r = texture2D(tDiffuse, uv + dir * ca * 0.0016).r;
  col.g = texture2D(tDiffuse, uv).g;
  col.b = texture2D(tDiffuse, uv - dir * ca * 0.0016).b;

  // bloom
  vec3 bl = texture2D(tBloomA, uv).rgb * 0.65 + texture2D(tBloomB, uv).rgb * 0.55;
  bl *= mix(0.55, 1.15, uPulse);
  col += bl * uBloom;

  // warm/cool grade
  col = mix(col, col * vec3(1.06, 0.98, 0.88), uWarm);
  col = mix(col, col * vec3(0.82, 0.90, 1.05), uDark * 0.6);

  // luminance contrast + gentle S-curve
  float lum = dot(col, vec3(0.299, 0.587, 0.114));
  col = mix(vec3(lum), col, 1.0 - uDesat);
  col = (col - 0.5) * 1.06 + 0.5;
  col = clamp(col, 0.0, 4.0);
  col = col / (1.0 + max(0.0, dot(col, vec3(0.333))) * 0.06);

  // vignette
  float vig = 1.0 - smoothstep(0.10, 0.85, r2 * (1.0 + uVignette * 0.55));
  col *= mix(1.0, vig, clamp(uVignette, 0.0, 1.0) * 0.9 + 0.12);

  // film grain
  float g = hash(uv * 900.0 + uTime * 61.0) - 0.5;
  col += g * uGrain;

  // fade (alpha stored in uFade.a)
  col = mix(col, uFade.rgb, clamp(uFade.a, 0.0, 1.0));

  gl_FragColor = vec4(max(col, 0.0), 1.0);
}`;

export class PostFX {
  constructor(renderer) {
    this.renderer = renderer;
    this.w = 1; this.h = 1;
    this.scene = new THREE.Scene();
    this.cam = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1);
    this.quad = new THREE.Mesh(quadGeo, null);
    this.quad.frustumCulled = false;
    this.scene.add(this.quad);

    this.brightMat = new THREE.ShaderMaterial({ uniforms: { tDiffuse: { value: null }, threshold: { value: 0.62 } }, vertexShader: VERT, fragmentShader: BRIGHT_FRAG, depthTest: false, depthWrite: false });
    this.blurMat = new THREE.ShaderMaterial({ uniforms: { tDiffuse: { value: null }, dir: { value: new THREE.Vector2() } }, vertexShader: VERT, fragmentShader: BLUR_FRAG, depthTest: false, depthWrite: false });
    this.finalMat = new THREE.ShaderMaterial({
      uniforms: {
        tDiffuse: { value: null }, tBloomA: { value: null }, tBloomB: { value: null },
        uTime: { value: 0 }, uBloom: { value: 0.85 }, uVignette: { value: 0.9 }, uGrain: { value: 0.028 },
        uCA: { value: 0.55 }, uWarm: { value: 0.35 }, uDark: { value: 0.0 }, uPulse: { value: 0.0 },
        uFade: { value: new THREE.Vector4(0, 0, 0, 0) }, uDesat: { value: 0.0 },
      },
      vertexShader: VERT, fragmentShader: FINAL_FRAG, depthTest: false, depthWrite: false,
    });
    this.size(1, 1);
  }

  size(w, h) {
    this.w = Math.max(2, Math.floor(w));
    this.h = Math.max(2, Math.floor(h));
    const hw = Math.floor(this.w / 2), hh = Math.floor(this.h / 2);
    const qw = Math.floor(this.w / 4), qh = Math.floor(this.h / 4);
    this.rtScene = this.rtScene || makeTarget(this.w, this.h, { depthBuffer: true, stencilBuffer: false });
    this.rtScene.setSize(this.w, this.h);
    this.rtBright = this.rtBright || makeTarget(hw, hh);
    this.rtBright.setSize(hw, hh);
    this.rtA = this.rtA || makeTarget(hw, hh);
    this.rtA.setSize(hw, hh);
    this.rtB = this.rtB || makeTarget(qw, qh);
    this.rtB.setSize(qw, qh);
    this.rtC = this.rtC || makeTarget(qw, qh);
    this.rtC.setSize(qw, qh);
  }

  blit(mat, target) {
    this.quad.material = mat;
    this.renderer.setRenderTarget(target);
    this.renderer.render(this.scene, this.cam);
  }

  render(scene, camera, opts = {}) {
    const t = opts.time || 0;
    const r = this.renderer;
    const prevAutoClear = r.autoClear;
    r.autoClear = true;
    r.setRenderTarget(this.rtScene);
    r.clear();
    r.render(scene, camera);

    // bloom bright
    this.brightMat.uniforms.tDiffuse.value = this.rtScene.texture;
    this.brightMat.uniforms.threshold.value = opts.bloomThreshold ?? 0.72;
    this.blit(this.brightMat, this.rtBright);

    // blur H -> rtA
    this.blurMat.uniforms.tDiffuse.value = this.rtBright.texture;
    this.blurMat.uniforms.dir.value.set(1 / this.rtBright.width, 0);
    this.blit(this.blurMat, this.rtA);
    // blur V -> rtBright (reuse)
    this.blurMat.uniforms.tDiffuse.value = this.rtA.texture;
    this.blurMat.uniforms.dir.value.set(0, 1 / this.rtBright.height);
    this.blit(this.blurMat, this.rtBright);

    // wide blur into rtB/rtC
    this.blurMat.uniforms.tDiffuse.value = this.rtBright.texture;
    this.blurMat.uniforms.dir.value.set(1 / this.rtB.width, 0);
    this.blit(this.blurMat, this.rtB);
    this.blurMat.uniforms.tDiffuse.value = this.rtB.texture;
    this.blurMat.uniforms.dir.value.set(0, 1 / this.rtB.height);
    this.blit(this.blurMat, this.rtC);

    const u = this.finalMat.uniforms;
    u.tDiffuse.value = this.rtScene.texture;
    u.tBloomA.value = this.rtBright.texture;
    u.tBloomB.value = this.rtC.texture;
    u.uTime.value = t;
    u.uBloom.value = opts.bloom ?? 0.85;
    u.uVignette.value = opts.vignette ?? 0.9;
    u.uGrain.value = opts.grain ?? 0.030;
    u.uCA.value = opts.ca ?? 0.55;
    u.uWarm.value = opts.warm ?? 0.35;
    u.uDark.value = opts.dark ?? 0.0;
    u.uPulse.value = opts.pulse ?? 0.0;
    u.uDesat.value = opts.desat ?? 0.0;
    u.uFade.value.copy(opts.fade || new THREE.Vector4(0, 0, 0, 0));

    this.blit(this.finalMat, null);
    r.autoClear = prevAutoClear;
  }
}
