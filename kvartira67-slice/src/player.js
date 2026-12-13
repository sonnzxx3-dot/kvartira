import * as THREE from 'three';

/* First-person controller: pointer lock, WASD, head bob, breathing, collision, doors via interact. */
export class Player {
  constructor(camera, dom, colliders) {
    this.camera = camera;
    this.dom = dom;
    this.colliders = colliders;
    this.pos = new THREE.Vector3();
    this.vel = new THREE.Vector3();
    this.yaw = 0; this.pitch = 0;
    this.height = 1.62;
    this.radius = 0.34;
    this.speed = 2.15;
    this.runSpeed = 3.5;
    this.bob = 0; this.bobAmt = 0;
    this.breathing = 1;
    this.locked = false;
    this.enabled = false;
    this.frozen = false;
    this.keys = {};
    this.waiting = 0;
    this.onStep = null;
    this.stepTimer = 0;
    this.backstep = 0;
    this.headShake = 0;
    this.dragging = false;
    this.lastX = 0; this.lastY = 0;

    this._onKey = (e) => {
      this.keys[e.code] = e.type === 'keydown';
      if (e.code === 'KeyE' && e.type === 'keydown') this.interactPressed = true;
      if (e.code === 'Space' && e.type === 'keydown') this.interactPressed = true;
    };
    window.addEventListener('keydown', this._onKey);
    window.addEventListener('keyup', this._onKey);

    document.addEventListener('pointerlockchange', () => {
      this.locked = document.pointerLockElement === this.dom;
      if (!this.locked && this.onUnlock) this.onUnlock();
    });
    document.addEventListener('mousemove', (e) => {
      if (!this.locked && !this.dragging) return;
      const dx = this.locked ? e.movementX : (e.clientX - this.lastX);
      const dy = this.locked ? e.movementY : (e.clientY - this.lastY);
      this.lastX = e.clientX; this.lastY = e.clientY;
      if (this.frozen) return;
      this.yaw -= dx * 0.0020;
      this.pitch -= dy * 0.0017;
      this.pitch = Math.max(-1.35, Math.min(1.35, this.pitch));
    });
    this.dom.addEventListener('mousedown', (e) => {
      if (!this.locked) { this.dragging = true; this.lastX = e.clientX; this.lastY = e.clientY; }
      else this.interactPressed = true;
    });
    window.addEventListener('mouseup', () => { this.dragging = false; });
  }

  spawn(pos, yaw) {
    this.pos.set(pos[0], 0, pos[2]);
    this.yaw = yaw; this.pitch = 0;
    this.vel.set(0, 0, 0);
  }

  wishDir() {
    const f = (this.keys.KeyW ? 1 : 0) - (this.keys.KeyS ? 1 : 0);
    const s = (this.keys.KeyD ? 1 : 0) - (this.keys.KeyA ? 1 : 0);
    const v = new THREE.Vector2(s, -f);
    if (v.lengthSq() > 0) v.normalize();
    return v;
  }

  update(dt, t) {
    if (!this.enabled) return;
    const running = this.keys.ShiftLeft || this.keys.ShiftRight;
    const speed = (running ? this.runSpeed : this.speed) * (this.frozen ? 0 : 1);
    const w = this.wishDir();
    const sin = Math.sin(this.yaw), cos = Math.cos(this.yaw);
    // forward = (-sin, -cos), right = (cos, -sin); w.x = strafe, w.y = -forward
    const wx = w.x * cos + w.y * sin;
    const wz = -w.x * sin + w.y * cos;

    const target = new THREE.Vector3(wx * speed, 0, wz * speed);
    const accel = 12;
    this.vel.x += (target.x - this.vel.x) * Math.min(1, accel * dt);
    this.vel.z += (target.z - this.vel.z) * Math.min(1, accel * dt);

    const next = this.pos.clone().addScaledVector(this.vel, dt);
    const r = this.radius;
    // resolve axis-separately against colliders (AABB)
    const blocked = (x, z) => {
      const y0 = 0.05, y1 = 1.75;
      for (const c of this.colliders) {
        if (c.disabled) continue;
        if (x + r > c.min.x && x - r < c.max.x && z + r > c.min.z && z - r < c.max.z && y0 < c.max.y && y1 > c.min.y) return true;
      }
      return false;
    };
    if (!blocked(next.x, this.pos.z)) this.pos.x = next.x; else this.vel.x = 0;
    if (!blocked(this.pos.x, next.z)) this.pos.z = next.z; else this.vel.z = 0;

    // head bob & steps
    const sp = Math.hypot(this.vel.x, this.vel.z);
    if (sp > 0.2) {
      this.bob += dt * (running ? 13.5 : 9.0);
      this.stepTimer -= dt;
      if (this.stepTimer <= 0) {
        this.stepTimer = running ? 0.34 : 0.46;
        if (this.onStep) this.onStep(this.pos, running);
      }
    } else { this.bob += dt * 1.4; }
    this.bobAmt += ((sp > 0.2 ? 1 : 0) - this.bobAmt) * Math.min(1, dt * 5);

    // breathing
    const breathe = Math.sin(t * 1.35) * 0.005 + Math.sin(t * 0.52) * 0.003;
    const bobY = Math.abs(Math.sin(this.bob)) * 0.035 * this.bobAmt;
    const bobX = Math.sin(this.bob * 0.5) * 0.022 * this.bobAmt;
    const shakeX = (Math.random() - 0.5) * this.headShake;
    const shakeY = (Math.random() - 0.5) * this.headShake;

    this.camera.position.set(
      this.pos.x + bobX + shakeX,
      this.height + bobY + breathe + this.waiting * -0.12 + shakeY,
      this.pos.z + Math.sin(this.bob) * 0.01 * this.bobAmt
    );
    this.camera.rotation.order = 'YXZ';
    this.camera.rotation.y = this.yaw;
    this.camera.rotation.x = this.pitch + (this.waiting * 0.5);
    this.camera.rotation.z = Math.sin(this.bob * 0.5) * 0.004 * this.bobAmt + Math.sin(t * 0.4) * 0.0015;

    this.headShake *= Math.pow(0.03, dt);
    this.waiting = Math.max(0, this.waiting - dt * 0.8);
  }

  lookAt(target, dt, k = 3.2) {
    const dx = target.x - this.camera.position.x;
    const dz = target.z - this.camera.position.z;
    const wantYaw = Math.atan2(-dx, -dz);
    let dy = wantYaw - this.yaw;
    while (dy > Math.PI) dy -= Math.PI * 2;
    while (dy < -Math.PI) dy += Math.PI * 2;
    this.yaw += dy * Math.min(1, dt * k);
    const dist = Math.hypot(dx, dz);
    const wantPitch = Math.atan2(target.y - this.camera.position.y, dist);
    this.pitch += (wantPitch - this.pitch) * Math.min(1, dt * k);
  }

  shake(a) { this.headShake = Math.max(this.headShake, a); }
  freeze(v) { this.frozen = v; this.vel.set(0, 0, 0); }
  lock() { if (this.locked) return; this.dom.requestPointerLock && this.dom.requestPointerLock(); }
  consumeInteract() { const v = this.interactPressed; this.interactPressed = false; return v; }
}
