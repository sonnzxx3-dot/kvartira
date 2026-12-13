import * as THREE from 'three';

/* The «Тощий» — tall, thin silhouette. Appears in peephole, at the end of the hall,
   behind the door light, and in the mirror. Built from primitives so no external assets. */
export class Creature {
  constructor(game) {
    this.game = game;
    this.scene = game.scene;
    this.group = new THREE.Group();
    this.group.visible = false;
    this.build();
    this.scene.add(this.group);
    this.active = false;
    this.mode = 'none';
    this.timer = 0;
    this.startPos = new THREE.Vector3();
    this.targetPos = new THREE.Vector3();
  }

  build() {
    const dark = new THREE.MeshStandardMaterial({ color: 0x2a2622, roughness: 0.95, metalness: 0.0 });
    const darker = new THREE.MeshBasicMaterial({ color: 0x000000 });
    // body: long coat
    const torso = new THREE.Mesh(new THREE.CylinderGeometry(0.17, 0.3, 1.55, 10), dark);
    torso.position.y = 1.15; this.group.add(torso);
    // shoulders
    const shoulder = new THREE.Mesh(new THREE.SphereGeometry(0.24, 10, 8), dark);
    shoulder.scale.set(1.3, 0.55, 0.7); shoulder.position.y = 1.86; this.group.add(shoulder);
    // neck
    const neck = new THREE.Mesh(new THREE.CylinderGeometry(0.055, 0.07, 0.28, 8), dark);
    neck.position.y = 2.0; this.group.add(neck);
    // head: elongated, tilted
    const head = new THREE.Mesh(new THREE.SphereGeometry(0.16, 14, 12), dark);
    head.scale.set(0.78, 1.25, 0.82); head.position.y = 2.2; this.group.add(head);
    this.head = head;
    // jaw
    const jaw = new THREE.Mesh(new THREE.BoxGeometry(0.16, 0.18, 0.14), dark);
    jaw.position.set(0, 2.12, 0.06); this.group.add(jaw);
    // pale face patch (very dim) — reads as a face only at the peephole
    const faceMat = new THREE.MeshStandardMaterial({ color: 0xb9b0a0, roughness: 1 });
    const face = new THREE.Mesh(new THREE.SphereGeometry(0.1, 10, 8), faceMat);
    face.scale.set(0.72, 1.15, 0.35); face.position.set(0, 2.19, 0.115); this.group.add(face);
    // deep eye sockets
    const eyeMat = new THREE.MeshBasicMaterial({ color: 0x000000 });
    for (const dx of [-0.042, 0.042]) {
      const e = new THREE.Mesh(new THREE.SphereGeometry(0.021, 8, 6), eyeMat);
      e.position.set(dx, 2.235, 0.128); e.scale.set(1, 1.25, 0.5); this.group.add(e);
    }
    // arms: far too long
    for (const s of [-1, 1]) {
      const arm = new THREE.Mesh(new THREE.CylinderGeometry(0.045, 0.035, 1.35, 8), dark);
      arm.position.set(s * 0.26, 1.2, 0); arm.rotation.z = s * 0.06; this.group.add(arm);
      const hand = new THREE.Mesh(new THREE.SphereGeometry(0.055, 8, 6), dark);
      hand.scale.set(0.8, 1.6, 0.6); hand.position.set(s * 0.3, 0.48, 0.02); this.group.add(hand);
      // fingers
      for (let i = 0; i < 4; i++) {
        const f = new THREE.Mesh(new THREE.CylinderGeometry(0.009, 0.006, 0.2, 5), dark);
        f.position.set(s * 0.3 + (i - 1.5) * 0.022, 0.34, 0.02);
        this.group.add(f);
      }
    }
    // legs
    for (const s of [-1, 1]) {
      const leg = new THREE.Mesh(new THREE.CylinderGeometry(0.06, 0.045, 0.85, 8), dark);
      leg.position.set(s * 0.11, 0.42, 0); this.group.add(leg);
      const foot = new THREE.Mesh(new THREE.BoxGeometry(0.1, 0.05, 0.24), dark);
      foot.position.set(s * 0.11, 0.025, 0.06); this.group.add(foot);
    }
    // very faint rim light attached to creature to separate silhouette from black
    const rim = new THREE.PointLight(0xbfd0e0, 0.25, 2.6, 2);
    rim.position.set(0, 2.1, -0.5);
    this.group.add(rim);
    this.group.scale.set(1, 1, 1);
    this.group.traverse(o => { if (o.isMesh) { o.castShadow = true; o.receiveShadow = true; } });
  }

  setGhostMaterial(on) {
    this.group.traverse((o) => {
      if (!o.isMesh) return;
      if (on) {
        if (!o.userData._mat) o.userData._mat = o.material;
        o.material = new THREE.MeshBasicMaterial({ color: 0xffffff });
      } else if (o.userData._mat) {
        o.material = o.userData._mat; delete o.userData._mat;
      }
    });
  }

  show(pos, faceYaw = 0, mode = 'idle') {
    this.group.position.copy(pos);
    this.group.rotation.y = faceYaw;
    this.group.visible = true;
    this.active = true;
    this.mode = mode;
    this.timer = 0;
  }
  hide() {
    this.group.visible = false;
    this.active = false;
    this.mode = 'none';
  }

  /* place at the end of hall, dim */
  atHallEnd() {
    this.group.scale.set(0.92, 1.12, 0.92);
    this.show(new THREE.Vector3(1.0, 0, 5.4), Math.PI, 'stare');
  }
  atStairwell() {
    this.group.scale.set(1.05, 1.2, 1.05);
    // close to the door, centred in the peephole — you see it head-on
    this.show(new THREE.Vector3(1.02, -0.18, 15.35), Math.PI, 'stare');
  }
  inMirror() {
    this.group.scale.set(1, 1, 1);
    this.show(new THREE.Vector3(6.3, 0, 12.4), -Math.PI / 2, 'stare');
  }

  update(dt, t) {
    if (!this.active) return;
    this.timer += dt;
    // subtle sway / breathing
    const sway = Math.sin(t * 0.9) * 0.012;
    this.group.rotation.z = sway;
    this.head.rotation.z = Math.sin(t * 0.63) * 0.08;
    this.head.rotation.x = Math.sin(t * 0.41) * 0.05;
    this.group.position.y = Math.sin(t * 1.1) * 0.006;
    // head tilt when player looks away
    if (this.mode === 'stare') {
      const p = this.game.player;
      const to = this.game.camera.getWorldDirection(new THREE.Vector3());
      const d = new THREE.Vector3().subVectors(this.group.position, p.pos).normalize();
      const facing = to.dot(d) > 0.75;
      this.head.rotation.z += facing ? -0.1 : 0.35;
    }
  }
}
