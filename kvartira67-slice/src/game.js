import * as THREE from 'three';
import { buildWorld, WORLD } from './world.js';
import { initMaterials, MAT } from './materials.js';
import { Player } from './player.js';
import { Audio } from './audio.js';
import { PostFX } from './postfx.js';
import { Story } from './story.js';
import { HUD } from './hud.js';
import { Creature } from './creature.js';

export class Game {
  constructor(canvas) {
    this.canvas = canvas;
    this.clock = new THREE.Timer();
    this.time = 0;
    this.renderer = new THREE.WebGLRenderer({ canvas, antialias: false, powerPreference: 'high-performance' });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 1.5));
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFShadowMap;
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    this.renderer.toneMappingExposure = 1.42;
    this.renderer.outputColorSpace = THREE.SRGBColorSpace;

    this.scene = new THREE.Scene();
    this.scene.background = new THREE.Color(0x06080a);
    this.scene.fog = new THREE.FogExp2(0x0a0d10, 0.022);

    this.camera = new THREE.PerspectiveCamera(68, 1, 0.05, 60);
    this.camera.rotation.order = 'YXZ';

    initMaterials();
    this.world = buildWorld(this.scene);
    this.player = new Player(this.camera, canvas, this.world.builder.colliders);
    this.player.spawn(WORLD.spawn.pos, WORLD.spawn.yaw);
    this.audio = new Audio();
    this.post = new PostFX(this.renderer);
    this.hud = new HUD();
    this.story = new Story(this);
    this.creature = new Creature(this);
    this.story.init();

    this.peephole = { active: false, t: 0 };
    this.lampFlicker = 0;
    this._savedCam = null;
    this.mirrorCam = null;
    this.mirrorRT = null;
    this.mirrorState = { look: 0, seen: false };

    this.player.onStep = (pos, running) => {
      const mat = pos.z > 13.5 ? 'concrete' : (pos.x < 0 ? 'tile' : (pos.z > 4.6 && pos.x > 2 ? 'tile' : 'wood'));
      this.audio.step(mat, running ? 0.11 : 0.085);
    };
    this.player.onUnlock = () => { if (!this.story.cutscene) this.hud.showPause(true); };

    this.resize();
    window.addEventListener('resize', () => this.resize());

    this.paused = false;
    this.started = false;
    this.renderer.setAnimationLoop(() => this.frame());
  }

  resize() {
    const w = window.innerWidth, h = window.innerHeight;
    this.renderer.setSize(w, h, false);
    this.camera.aspect = w / h;
    this.camera.updateProjectionMatrix();
    const dpr = Math.min(window.devicePixelRatio, 1.5);
    this.post.size(w * dpr, h * dpr);
    this.w = w; this.h = h;
  }

  start() {
    this.audio.init();
    this.audio.resume();
    this.started = true;
    this.hud.hideStart();
    this.player.enabled = true;
    this.player.lock();
    this.story.start();
    this.hud.showBanner('глава первая', 'До полуночи', 7.5);
  }

  /* ---------------------------------------------------------- peephole view */
  enterPeephole() {
    this.peephole.active = true;
    this.peephole.t = 0;
    this.peephole.saved = {
      pos: this.camera.position.clone(),
      quat: this.camera.quaternion.clone(),
      fov: this.camera.fov,
    };
    this.player.freeze(true);
    this.story.setPeepEntry();
    this.audio.peepholeOn();
  }
  exitPeephole() {
    this.peephole.active = false;
    this.player.freeze(false);
    const s = this.peephole.saved;
    if (s) {
      this.camera.position.copy(s.pos);
      this.camera.quaternion.copy(s.quat);
      this.camera.fov = s.fov; this.camera.updateProjectionMatrix();
    }
    this.audio.peepholeOn();
    this.story.onPeepholeClosed();
  }

  frame() {
    this.clock.update(); const dt = Math.min(this.clock.getDelta(), 0.05);
    this.time += dt;
    if (!this.paused) {
      this.update(dt);
      this.render();
    }
  }

  update(dt) {
    const t = this.time;
    if (this.started) {
      if (!this.peephole.active && !this.story.cutscene) this.player.update(dt, t);
      else this.player.update(dt, t);
    }
    this.story.update(dt, t);
    if (this.story.flags.ritualDone && this.story.endKind && !this._endingShown) {
      if (!this._ritualEnd) this._ritualEnd = performance.now();
      if (performance.now() - this._ritualEnd > 4200) { this._endingShown = true; this.hud.showEnding(this.story.endKind); }
    }
    this.creature.update(dt, t);
    // dust drift
    const dust = this.world.props.dust;
    if (dust) { dust.rotation.y += dt * 0.008; dust.material.opacity = 0.32 + Math.sin(t * 0.6) * 0.1; }
    // door gap
    this.story.updateDoorGap(dt);
    // mirror reflect state
    if (!this.peephole.active) this.updateMirror(dt);
    // HUD
    this.hud.update(dt, this);
    // post uniforms by phase
    const p = this.story.phase;
    const dark = this.story.ritual.lightsOff ? 0.55 : 0;
    this.postColor = {
      warm: 0.22 - p * 0.06,
      dark: p * 0.10 + dark,
      desat: 0.10 + Math.max(0, p - 2) * 0.06,
      bloom: 0.55 + p * 0.04 + (this.story.ritual.lightsOff ? 0.30 : 0),
      vignette: 0.95 + p * 0.05 + (this.story.ritual.lightsOff ? 0.3 : 0),
      ca: 0.55 + p * 0.16,
      grain: 0.030 + p * 0.005,
    };
    this.audio.setTension(Math.min(1, p / 3 + (this.story.fear || 0)));
  }

  updateMirror(dt) {
    const st = this.mirrorState;
    const cam = this.camera;
    // check if looking at bedroom mirror
    const mpos = this.world.markers.bedroomMirror;
    const dir = new THREE.Vector3(0, 0, -1).applyQuaternion(cam.quaternion);
    const to = mpos.clone().sub(cam.position);
    const dist = to.length();
    to.normalize();
    const dot = dir.dot(to);
    const looking = dot > 0.965 && dist < 4.2;
    st.look = looking ? st.look + dt : Math.max(0, st.look - dt * 2.2);
    if (st.look > 1.1 && !st.seen && this.story.flags.hallIn) {
      st.seen = true;
      this.story.onMirrorLooked();
    }
  }

  render() {
    const opts = {
      time: this.time,
      bloom: this.postColor.bloom,
      vignette: this.postColor.vignette,
      grain: this.postColor.grain,
      ca: this.postColor.ca,
      warm: this.postColor.warm,
      dark: this.postColor.dark,
      desat: this.postColor.desat,
      pulse: this.story.pulse || 0,
      fade: this.hud.fade,
    };
    const cam = this.camera;
    if (this.peephole.active) {
      this._savedCam = this._savedCam || { pos: new THREE.Vector3(), quat: new THREE.Quaternion(), fov: 68 };
      const s = this._savedCam;
      if (!this.peephole.pos) {
        s.pos.copy(cam.position); s.quat.copy(cam.quaternion); s.fov = cam.fov;
        this.peephole.pos = new THREE.Vector3(0.9, 1.50, 13.60);
        this.peephole.baseYaw = Math.PI;
      }
      const t = this.time;
      cam.fov = 92; cam.updateProjectionMatrix();
      cam.position.copy(this.peephole.pos);
      const lookYaw = this.peephole.baseYaw;
      cam.rotation.set(Math.sin(t * 0.4) * 0.015 + 0.05, lookYaw, 0);
      // subtle hand-held drift while leaning at the door
      cam.position.x += Math.sin(t * 0.7) * 0.006;
      cam.position.y += Math.sin(t * 1.1) * 0.004;
      this.post.render(this.scene, cam, { ...opts, vignette: 1.5, ca: 1.8, bloom: 1.25, bloomThreshold: 0.38, grain: 0.055 });
      cam.fov = s.fov; cam.updateProjectionMatrix();
      cam.position.copy(s.pos); cam.quaternion.copy(s.quat);
      return;
    }
    this.applyPhaseLights();
    this.post.render(this.scene, this.camera, opts);
  }

  applyPhaseLights() {
    const L = this.world.lights;
    const st = this.story;
    if (st.ritual.lightsOff) return;
    // subtle organic flicker, stronger in later phases
    const t = this.time;
    const amp = [0.012, 0.02, 0.035, 0.06, 0.09][st.phase] || 0;
    const fl = 1 + (Math.sin(t * 13.7) * 0.5 + Math.sin(t * 31.1) * 0.3 + Math.sin(t * 7.3) * 0.2) * amp;
    const hb = L.hallLamp.userData.flickBase ?? (L.hallLamp.userData.flickBase = L.hallLamp.intensity);
    L.hallLamp.intensity = hb * fl;
    if (st.phase >= 3) {
      const k = (Math.sin(t * 2.1) > 0.93) ? 0.25 : 1.0;
      L.kitchen.intensity = (L.kitchen.userData.baseI ?? (L.kitchen.userData.baseI = L.kitchen.intensity)) * k;
    }
  }
}
