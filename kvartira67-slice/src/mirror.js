import * as THREE from 'three';

/* Delayed mirror: renders the scene from a mirrored camera once per frame into rtCur.
   Every `lag` seconds the current image is copied into rtLag; the mirror surface
   samples rtLag — so the reflection visibly runs ~1.1 s behind, exactly the beat
   from the ТЗ. A second mode can offset the reflection for the «не то отражение» moment. */

const VERT = `
uniform mat4 textureMatrix;
varying vec4 vUv;
void main(){
  vUv = textureMatrix * vec4(position, 1.0);
  gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
}`;

const FRAG = `
uniform sampler2D tCur;
uniform sampler2D tLag;
uniform sampler2D tGhost;
uniform float uLagMix;
uniform float uGhostMix;
uniform float uWobble;
uniform float uTime;
uniform float uDark;
uniform vec2 uOffset;
uniform vec3 uTint;
varying vec4 vUv;

void main(){
  vec3 base = texture2DProj(tCur, vUv).rgb;
  vec3 lag  = texture2DProj(tLag, vUv).rgb;
  vec2 uv = vUv.xy / vUv.w;
  float w = uWobble * (0.0012 + 0.0008 * sin(uTime * 1.7 + uv.y * 12.0));
  vec2 uvw = uv + vec2(w * sin(uv.y * 240.0), 0.0);
  vec3 curW = texture2D(tCur, uvw).rgb;
  vec3 col = mix(curW, lag, clamp(uLagMix, 0.0, 1.0));
  // wrong reflection: a pale figure standing where nobody is
  vec3 gh = texture2D(tGhost, uv).rgb;
  float gmask = clamp(max(gh.r, max(gh.g, gh.b)), 0.0, 1.0);
  float breathe = 0.86 + 0.14 * sin(uTime * 1.6);
  vec3 figure = vec3(0.52, 0.48, 0.45) * breathe;
  figure += vec3(0.05, 0.0, 0.0) * smoothstep(0.35, 1.0, gmask);
  // if the 3D ghost pass produced nothing, fall back to a silhouette painted in glass UV space
  float sil = 0.0;
  {
    vec2 g = vec2(uv.x, 1.0 - uv.y);              // figure space, y up
    float head = 1.0 - smoothstep(0.055, 0.075, length((g - vec2(0.5, 0.80)) * vec2(1.0, 1.25)));
    float neck = step(0.5 - 0.035, g.x) * step(g.x, 0.5 + 0.035) * step(0.66, g.y) * step(g.y, 0.74);
    float shoulders = 1.0 - smoothstep(0.15, 0.20, abs(g.x - 0.5));
    shoulders *= step(0.36, g.y) * step(g.y, 0.68);
    float torso = 1.0 - smoothstep(0.075, 0.11, abs(g.x - 0.5));
    torso *= step(0.06, g.y) * step(g.y, 0.62);
    sil = clamp(max(max(head, neck), max(shoulders, torso)), 0.0, 1.0);
  }
  float useSil = sil * uGhostMix * (1.0 - smoothstep(0.02, 0.10, gmask));
  vec3 pale = vec3(0.60, 0.57, 0.53) * (0.9 + 0.1 * sin(uTime * 1.6));
  col = mix(col, col * 0.15 + pale * 0.35, useSil * 0.9);
  col = mix(col, figure, gmask * uGhostMix);
  // grime at edges
  float e = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
  float grime = smoothstep(0.0, 0.10, e);
  col *= mix(0.55, 1.0, grime);
  col *= uTint;
  col *= (1.0 - uDark);
  gl_FragColor = vec4(col, 1.0);
}`;

function rt(w, h) {
  return new THREE.WebGLRenderTarget(w, h, { type: THREE.HalfFloatType, minFilter: THREE.LinearFilter, magFilter: THREE.LinearFilter });
}

export class DelayedMirror extends THREE.Mesh {
  constructor(geometry, { width = 512, height = 512, lag = 1.1, tint = 0xdfe6e6 } = {}) {
    super(geometry, new THREE.ShaderMaterial({
      uniforms: {
        tCur: { value: null }, tLag: { value: null }, tGhost: { value: null },
        textureMatrix: { value: new THREE.Matrix4() },
        uLagMix: { value: 0 }, uGhostMix: { value: 0 }, uWobble: { value: 0.0 },
        uTime: { value: 0 }, uDark: { value: 0.0 }, uOffset: { value: new THREE.Vector2() },
        uTint: { value: new THREE.Color(tint) },
      },
      vertexShader: VERT, fragmentShader: FRAG, side: THREE.FrontSide,
    }));
    this.rtCur = rt(width, height);
    this.rtLag = rt(width, height);
    this.rtGhost = rt(width, height);
    this.material.uniforms.tCur.value = this.rtCur.texture;
    this.material.uniforms.tLag.value = this.rtLag.texture;
    this.material.uniforms.tGhost.value = this.rtGhost.texture;
    this.lag = lag;
    this.lagTimer = 0;
    this._copyScene = new THREE.Scene();
    this._copyCam = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1);
    this._copyMat = new THREE.ShaderMaterial({
      uniforms: { tSrc: { value: null } },
      vertexShader: 'varying vec2 vUv; void main(){ vUv = uv; gl_Position = vec4(position.xy, 0.0, 1.0); }',
      fragmentShader: 'uniform sampler2D tSrc; varying vec2 vUv; void main(){ gl_FragColor = texture2D(tSrc, vUv); }',
      depthTest: false, depthWrite: false,
    });
    this._copyQuad = new THREE.Mesh(new THREE.PlaneGeometry(2, 2), this._copyMat);
    this._copyQuad.frustumCulled = false;
    this._copyScene.add(this._copyQuad);
    this.ghostScene = new THREE.Scene();
    this.virtualCamera = new THREE.PerspectiveCamera();
    this._plane = new THREE.Plane();
    this._clip = new THREE.Vector4();
    this._normal = new THREE.Vector3(0, 0, 1);
    this._worldPos = new THREE.Vector3();
    this._camPos = new THREE.Vector3();
    this._view = new THREE.Vector3();
    this._target = new THREE.Vector3();
    this._q = new THREE.Vector4();
    this._texMatrix = this.material.uniforms.textureMatrix.value;
    this.enabled = true;
    this.ghostCamera = null;
  }

  setGhostCamera(cam) { this.ghostCamera = cam; }

  copy(renderer, src, dst) {
    this._copyMat.uniforms.tSrc.value = src.texture;
    const prev = renderer.getRenderTarget();
    renderer.setRenderTarget(dst);
    renderer.clear();
    renderer.render(this._copyScene, this._copyCam);
    renderer.setRenderTarget(prev);
  }

  onBeforeRender = (renderer, scene, camera) => {
    if (!this.enabled) return;
    this.updateMatrixWorld();
    const dist = this.getWorldPosition(new THREE.Vector3()).distanceTo(camera.getWorldPosition(new THREE.Vector3()));
    if (dist > 7.5) return;
    const normal = this._normal.set(0, 0, 1).applyQuaternion(this.getWorldQuaternion(new THREE.Quaternion())).normalize();
    this.getWorldPosition(this._worldPos);
    camera.getWorldPosition(this._camPos);
    this._view.subVectors(this._worldPos, this._camPos);
    if (this._view.dot(normal) > 0) return; // facing away
    this._view.reflect(normal).negate().add(this._worldPos);
    const rot = new THREE.Matrix4().extractRotation(camera.matrixWorld);
    this._target.set(0, 0, -1).applyMatrix4(rot).add(this._camPos);
    this._target.subVectors(this._worldPos, this._target).reflect(normal).negate().add(this._worldPos);

    const vc = this.virtualCamera;
    vc.position.copy(this._view);
    vc.up.set(0, 1, 0).applyMatrix4(rot).reflect(normal);
    vc.lookAt(this._target);
    vc.far = camera.far;
    vc.updateMatrixWorld();
    vc.projectionMatrix.copy(camera.projectionMatrix);
    vc.projectionMatrix.elements[8] *= -1;
    vc.projectionMatrix.elements[12] *= -1;
    // a second camera for the «wrong reflection» pass: same view, but *without* the
    // oblique clip plane — the ghost lives behind the glass by definition
    if (!this._ghostCam) this._ghostCam = new THREE.PerspectiveCamera();
    const vg = this._ghostCam;
    vg.position.copy(vc.position); vg.quaternion.copy(vc.quaternion); vg.up.copy(vc.up);
    vg.far = camera.far; vg.updateMatrixWorld();
    vg.projectionMatrix.copy(vc.projectionMatrix);

    this._texMatrix.set(0.5, 0, 0, 0.5, 0, 0.5, 0, 0.5, 0, 0, 0.5, 0.5, 0, 0, 0, 1);
    this._texMatrix.multiply(vc.projectionMatrix).multiply(vc.matrixWorldInverse).multiply(this.matrixWorld);
    this.material.uniforms.uTime.value = performance.now() / 1000;
    this.material.uniforms.textureMatrix.value.copy(this._texMatrix);

    // oblique near plane
    this._plane.setFromNormalAndCoplanarPoint(normal, this._worldPos).applyMatrix4(vc.matrixWorldInverse);
    this._clip.set(this._plane.normal.x, this._plane.normal.y, this._plane.normal.z, this._plane.constant);
    const pm = vc.projectionMatrix;
    this._q.x = (Math.sign(this._clip.x) + pm.elements[8]) / pm.elements[0];
    this._q.y = (Math.sign(this._clip.y) + pm.elements[9]) / pm.elements[5];
    this._q.z = -1.0;
    this._q.w = (1.0 + pm.elements[10]) / pm.elements[14];
    this._clip.multiplyScalar(2.0 / this._clip.dot(this._q));
    pm.elements[2] = this._clip.x;
    pm.elements[6] = this._clip.y;
    pm.elements[10] = this._clip.z + 1.0 - 0.003;
    pm.elements[14] = this._clip.w;

    const prevRT = renderer.getRenderTarget();
    const prevAutoClear = renderer.autoClear;
    const prevShadow = renderer.shadowMap.autoUpdate;
    renderer.shadowMap.autoUpdate = false;
    renderer.autoClear = true;
    this.visible = false;
    renderer.setRenderTarget(this.rtCur);
    renderer.clear();
    renderer.render(scene, vc);
    // ghost pass: only the creature, from the same virtual camera
    if (this.ghostScene.children.length && this.material.uniforms.uGhostMix.value > 0.001) {
      renderer.setRenderTarget(this.rtGhost);
      renderer.setClearColor(0x000000, 1);
      renderer.clear();
      renderer.render(this.ghostScene, vg);
      renderer.setRenderTarget(this.rtCur);
    }
    // copy to lag once per `lag` seconds — this is the delay
    const now = performance.now() / 1000;
    if (this.lastCopy === undefined) { this.lastCopy = now; this.copy(renderer, this.rtCur, this.rtLag); }
    if (now - this.lastCopy >= this.lag) {
      this.lastCopy = now;
      this.visible = false;
      this.copy(renderer, this.rtCur, this.rtLag);
    }
    this.visible = true;
    renderer.setRenderTarget(prevRT);
    renderer.autoClear = prevAutoClear;
    renderer.shadowMap.autoUpdate = prevShadow;
  };

  setLagMix(v) { this.material.uniforms.uLagMix.value = v; }
  setGhostMix(v) { this.material.uniforms.uGhostMix.value = v; }
  setDark(v) { this.material.uniforms.uDark.value = v; }
  setWobble(v) { this.material.uniforms.uWobble.value = v; }
  setTint(hex, k = 1) { const c = new THREE.Color(hex); this.material.uniforms.uTint.value.copy(new THREE.Color(1, 1, 1).lerp(c, k)); }
  setSize(w, h) { this.rtCur.setSize(w, h); this.rtLag.setSize(w, h); this.rtGhost.setSize(w, h); }
}
