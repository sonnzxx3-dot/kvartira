/* Procedural audio: all sounds synthesized with WebAudio — no external files. */

export class Audio {
  constructor() {
    this.ctx = null;
    this.master = null;
    this.muted = false;
    this.started = false;
    this.ambientOn = false;
  }
  init() {
    if (this.ctx) return;
    const AC = window.AudioContext || window.webkitAudioContext;
    this.ctx = new AC();
    this.master = this.ctx.createGain();
    this.master.gain.value = 0.55;
    // gentle limiter
    const comp = this.ctx.createDynamicsCompressor();
    comp.threshold.value = -14; comp.knee.value = 20; comp.ratio.value = 4; comp.attack.value = 0.004; comp.release.value = 0.2;
    this.master.connect(comp).connect(this.ctx.destination);
    this.buildAmbient();
  }
  resume() { if (this.ctx && this.ctx.state === 'suspended') this.ctx.resume(); }
  setMuted(m) { this.muted = m; if (this.master) this.master.gain.value = m ? 0 : 0.55; }

  /* ------------------------------------------------------------- generators */
  noiseBuffer(sec = 2, type = 'white') {
    const ctx = this.ctx, len = Math.floor(ctx.sampleRate * sec);
    const buf = ctx.createBuffer(1, len, ctx.sampleRate);
    const d = buf.getChannelData(0);
    let b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (let i = 0; i < len; i++) {
      const w = Math.random() * 2 - 1;
      if (type === 'brown') { d[i] = (b6 = (b6 + 0.02 * w) / 1.02) * 3.5; }
      else if (type === 'pink') {
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759;
        b2 = 0.969 * b2 + w * 0.153852; b3 = 0.8665 * b3 + w * 0.3104856;
        b4 = 0.55 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.016898;
        d[i] = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362) * 0.11; b6 = w * 0.115926;
      } else d[i] = w;
    }
    return buf;
  }

  /* --------------------------------------------------------------- ambient */
  buildAmbient() {
    const ctx = this.ctx;
    // brown-noise room tone
    const tone = ctx.createBufferSource();
    tone.buffer = this.noiseBuffer(6, 'brown');
    tone.loop = true;
    const lp = ctx.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 320; lp.Q.value = 0.4;
    const g = ctx.createGain(); g.gain.value = 0.30;
    tone.connect(lp).connect(g).connect(this.master);
    tone.start();
    // very low hum of the building
    const hum = ctx.createOscillator(); hum.type = 'sine'; hum.frequency.value = 49.5;
    const hum2 = ctx.createOscillator(); hum2.type = 'sine'; hum2.frequency.value = 99.3;
    const hg = ctx.createGain(); hg.gain.value = 0.018;
    const hg2 = ctx.createGain(); hg2.gain.value = 0.007;
    hum.connect(hg).connect(this.master); hum2.connect(hg2).connect(this.master);
    hum.start(); hum2.start();
    // slow LFO on room tone
    const lfo = ctx.createOscillator(); lfo.frequency.value = 0.07;
    const lfoG = ctx.createGain(); lfoG.gain.value = 0.09;
    lfo.connect(lfoG).connect(g.gain); lfo.start();

    // distant pipes / knocks scheduled randomly
    this.ambTone = g;
    this.scheduleAmbient();
  }

  scheduleAmbient() {
    const tick = () => {
      if (!this.ctx || this.muted) return;
      const r = Math.random();
      if (r < 0.45) this.creak(0.25 + Math.random() * 0.5);
      else if (r < 0.7) this.pipeClang(0.18 + Math.random() * 0.3);
      else if (r < 0.85) this.drip(0.3);
      else this.whisper(0.12 + Math.random() * 0.2);
      this.ambTimer = setTimeout(tick, 7000 + Math.random() * 16000);
    };
    this.ambTimer = setTimeout(tick, 6000 + Math.random() * 8000);
  }

  /* -------------------------------------------------------------- one-shots */
  click() {
    if (!this.ctx) return;
    const t = this.ctx.currentTime;
    const o = this.ctx.createOscillator(); o.type = 'square'; o.frequency.value = 1400;
    const g = this.ctx.createGain(); g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.08, t + 0.004);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.06);
    o.connect(g).connect(this.master); o.start(t); o.stop(t + 0.07);
  }
  step(material = 'wood', vol = 0.10) {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const src = ctx.createBufferSource();
    src.buffer = this.noiseBuffer(0.12, material === 'concrete' ? 'white' : 'pink');
    const bp = ctx.createBiquadFilter();
    bp.type = 'bandpass';
    bp.frequency.value = material === 'concrete' ? 1900 : material === 'tile' ? 2600 : 900;
    bp.Q.value = material === 'concrete' ? 0.9 : 1.6;
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(vol, t + 0.006);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.11);
    src.connect(bp).connect(g).connect(this.master);
    src.start(t); src.stop(t + 0.13);
  }
  creak(vol = 0.4) {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const o = ctx.createOscillator(); o.type = 'sawtooth';
    const f0 = 120 + Math.random() * 160;
    o.frequency.setValueAtTime(f0, t);
    o.frequency.linearRampToValueAtTime(f0 * (0.6 + Math.random() * 0.8), t + 0.6);
    const bp = ctx.createBiquadFilter(); bp.type = 'bandpass'; bp.Q.value = 8; bp.frequency.value = 700;
    const g = ctx.createGain(); g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.05 * vol, t + 0.08);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.8);
    o.connect(bp).connect(g).connect(this.master); o.start(t); o.stop(t + 0.85);
  }
  creakLong() { this.creak(1.6); setTimeout(() => this.creak(0.9), 260); }
  pipeClang(vol = 0.3) {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    [190, 310, 470, 720].forEach((f, i) => {
      const o = ctx.createOscillator(); o.type = 'sine'; o.frequency.value = f * (0.95 + Math.random() * 0.1);
      const g = ctx.createGain();
      g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(0.035 * vol / (i + 1), t + 0.005);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.9 + i * 0.2);
      o.connect(g).connect(this.master); o.start(t); o.stop(t + 1.3);
    });
  }
  drip(vol = 0.3) {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const o = ctx.createOscillator(); o.type = 'sine';
    o.frequency.setValueAtTime(900, t);
    o.frequency.exponentialRampToValueAtTime(380, t + 0.09);
    const g = ctx.createGain(); g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.09 * vol, t + 0.004);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.16);
    o.connect(g).connect(this.master); o.start(t); o.stop(t + 0.2);
  }
  whisper(vol = 0.2) {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(1.6, 'pink');
    const bp = ctx.createBiquadFilter(); bp.type = 'bandpass'; bp.Q.value = 12; bp.frequency.value = 1100 + Math.random() * 900;
    const lfo = ctx.createOscillator(); lfo.frequency.value = 5 + Math.random() * 4;
    const lg = ctx.createGain(); lg.gain.value = 380;
    lfo.connect(lg).connect(bp.frequency);
    const g = ctx.createGain(); g.gain.setValueAtTime(0.0001, t);
    g.gain.linearRampToValueAtTime(0.02 * vol, t + 0.4);
    g.gain.linearRampToValueAtTime(0.0001, t + 1.5);
    src.connect(bp).connect(g).connect(this.master);
    src.start(t); src.stop(t + 1.7); lfo.start(t); lfo.stop(t + 1.7);
  }
  knock(n = 3, vol = 0.5) {
    if (!this.ctx) return;
    const ctx = this.ctx;
    for (let i = 0; i < n; i++) {
      const t = ctx.currentTime + i * 0.34;
      const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(0.2, 'brown');
      const lp = ctx.createBiquadFilter(); lp.type = 'lowpass'; lp.frequency.value = 260;
      const g = ctx.createGain();
      g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(0.55 * vol, t + 0.008);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.28);
      src.connect(lp).connect(g).connect(this.master); src.start(t); src.stop(t + 0.3);
      // wooden body resonance
      const o = ctx.createOscillator(); o.type = 'sine';
      o.frequency.setValueAtTime(140, t);
      o.frequency.exponentialRampToValueAtTime(80, t + 0.15);
      const og = ctx.createGain();
      og.gain.setValueAtTime(0.0001, t);
      og.gain.exponentialRampToValueAtTime(0.12 * vol, t + 0.01);
      og.gain.exponentialRampToValueAtTime(0.0001, t + 0.22);
      o.connect(og).connect(this.master); o.start(t); o.stop(t + 0.25);
    }
  }
  doorKnob() {
    if (!this.ctx) return;
    this.click();
    setTimeout(() => this.creak(0.5), 120);
  }
  doorOpen(steel = false) {
    if (!this.ctx) return;
    this.creakLong();
    setTimeout(() => this.pipeClang(0.12), 200);
    if (steel) setTimeout(() => this.knock(1, 0.25), 400);
  }
  lightSwitch() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(0.08, 'white');
    const hp = ctx.createBiquadFilter(); hp.type = 'highpass'; hp.frequency.value = 3200;
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.18, t + 0.003);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.05);
    src.connect(hp).connect(g).connect(this.master); src.start(t); src.stop(t + 0.06);
  }
  heartbeat(vol = 0.35, rate = 0.9) {
    if (!this.ctx) return;
    const ctx = this.ctx;
    const beat = (t) => {
      const o = ctx.createOscillator(); o.type = 'sine';
      o.frequency.setValueAtTime(58, t);
      o.frequency.exponentialRampToValueAtTime(34, t + 0.18);
      const g = ctx.createGain();
      g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(vol, t + 0.02);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.24);
      o.connect(g).connect(this.master); o.start(t); o.stop(t + 0.28);
    };
    beat(ctx.currentTime);
    beat(ctx.currentTime + rate * 0.34);
  }
  stinger() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    // cluster screech
    [180, 210, 240, 320, 480, 760].forEach((f, i) => {
      const o = ctx.createOscillator(); o.type = i > 3 ? 'sawtooth' : 'triangle';
      o.frequency.setValueAtTime(f * 1.02, t);
      o.frequency.exponentialRampToValueAtTime(f * 0.72, t + 1.4);
      const g = ctx.createGain();
      g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(0.055 / (i * 0.6 + 1), t + 0.05);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 1.7);
      const pan = ctx.createStereoPanner ? ctx.createStereoPanner() : null;
      if (pan) { pan.pan.value = (i % 2 ? 1 : -1) * 0.35; o.connect(g).connect(pan).connect(this.master); }
      else o.connect(g).connect(this.master);
      o.start(t); o.stop(t + 1.8);
    });
    // noise swell
    const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(2, 'pink');
    const lp = ctx.createBiquadFilter(); lp.type = 'lowpass';
    lp.frequency.setValueAtTime(200, t); lp.frequency.exponentialRampToValueAtTime(4000, t + 0.5);
    lp.frequency.exponentialRampToValueAtTime(300, t + 1.6);
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.16, t + 0.25);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 1.8);
    src.connect(lp).connect(g).connect(this.master); src.start(t); src.stop(t + 1.9);
  }
  childHum() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    // eerie child-like hum, minor third
    [392, 466, 588].forEach((f, i) => {
      const o = ctx.createOscillator(); o.type = i === 0 ? 'sine' : 'triangle';
      o.frequency.value = f;
      const vib = ctx.createOscillator(); vib.frequency.value = 4.5 + i;
      const vg = ctx.createGain(); vg.gain.value = 5;
      vib.connect(vg).connect(o.frequency);
      const g = ctx.createGain();
      g.gain.setValueAtTime(0.0001, t);
      g.gain.linearRampToValueAtTime(0.018 / (i + 1), t + 0.8);
      g.gain.linearRampToValueAtTime(0.0001, t + 4.4);
      const pan = ctx.createStereoPanner ? ctx.createStereoPanner() : null;
      if (pan) { pan.pan.value = i === 0 ? 0 : (i === 1 ? -0.5 : 0.5); o.connect(g).connect(pan).connect(this.master); }
      else o.connect(g).connect(this.master);
      o.start(t); o.stop(t + 4.5); vib.start(t); vib.stop(t + 4.5);
    });
  }
  mirrorShift() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const o = ctx.createOscillator(); o.type = 'sine';
    o.frequency.setValueAtTime(1200, t);
    o.frequency.exponentialRampToValueAtTime(150, t + 1.2);
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.05, t + 0.05);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 1.3);
    o.connect(g).connect(this.master); o.start(t); o.stop(t + 1.4);
  }
  peepholeOn() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(0.35, 'pink');
    const bp = ctx.createBiquadFilter(); bp.type = 'bandpass'; bp.frequency.value = 800; bp.Q.value = 0.7;
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.10, t + 0.02);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.3);
    src.connect(bp).connect(g).connect(this.master); src.start(t); src.stop(t + 0.4);
  }
  pickup() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const o = ctx.createOscillator(); o.type = 'sine';
    o.frequency.setValueAtTime(660, t);
    o.frequency.linearRampToValueAtTime(990, t + 0.1);
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.exponentialRampToValueAtTime(0.06, t + 0.01);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.25);
    o.connect(g).connect(this.master); o.start(t); o.stop(t + 0.3);
  }
  writeNote() {
    if (!this.ctx) return;
    const ctx = this.ctx;
    for (let i = 0; i < 5; i++) {
      const t = ctx.currentTime + i * 0.09;
      const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(0.05, 'white');
      const bp = ctx.createBiquadFilter(); bp.type = 'bandpass'; bp.frequency.value = 3000 + Math.random() * 2000; bp.Q.value = 2;
      const g = ctx.createGain(); g.gain.setValueAtTime(0.0001, t);
      g.gain.exponentialRampToValueAtTime(0.05, t + 0.005);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.05);
      src.connect(bp).connect(g).connect(this.master); src.start(t); src.stop(t + 0.06);
    }
  }
  whisperWord() { this.whisper(0.7); }
  breath() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(1.4, 'pink');
    const bp = ctx.createBiquadFilter(); bp.type = 'bandpass'; bp.frequency.value = 640; bp.Q.value = 1.2;
    const g = ctx.createGain();
    g.gain.setValueAtTime(0.0001, t);
    g.gain.linearRampToValueAtTime(0.05, t + 0.5);
    g.gain.linearRampToValueAtTime(0.0001, t + 1.3);
    src.connect(bp).connect(g).connect(this.master); src.start(t); src.stop(t + 1.4);
  }
  tvStatic() {
    if (!this.ctx) return;
    const ctx = this.ctx, t = ctx.currentTime;
    const src = ctx.createBufferSource(); src.buffer = this.noiseBuffer(1.0, 'white');
    const bp = ctx.createBiquadFilter(); bp.type = 'bandpass'; bp.frequency.value = 3200; bp.Q.value = 0.6;
    const g = ctx.createGain(); g.gain.setValueAtTime(0.0001, t);
    g.gain.linearRampToValueAtTime(0.02, t + 0.05);
    g.gain.linearRampToValueAtTime(0.0001, t + 0.9);
    src.connect(bp).connect(g).connect(this.master); src.start(t); src.stop(t + 1.0);
  }
  setTension(v) {
    if (!this.ctx) return;
    const target = 0.30 + v * 0.5;
    if (this.ambTone) this.ambTone.gain.setTargetAtTime(target, this.ctx.currentTime, 1.2);
  }
  dispose() {
    clearTimeout(this.ambTimer);
    if (this.ctx) this.ctx.close();
  }
}
