import * as THREE from 'three';
import { DelayedMirror } from './mirror.js';
import { WORLD } from './world.js';

/* The vertical slice script: wake → explore → hall figure → peephole → knock →
   ritual (lights off, bedroom door shut, gaze into mirror). Includes interactables,
   subtitles, task journal and endings. */
export class Story {
  constructor(game) {
    this.g = game;
    this.timers = [];
    this.seq = null;
    this.scene = game.scene;
    this.phase = 0;
    this.fear = 0;
    this.pulse = 0;
    this.cutscene = null;
    this.tasks = [];
    this.fadeAlpha = 0;
    this.fadeColor = [0, 0, 0];
    this.gameMinutes = 0;
    this.clockJitter = false;
    this.flags = {};
    this.lookTimer = 0;
    this.idle = 0;
    this.mirrors = {};
    this.initMirror();
    this.binds = [];
    this.lastPhaseMs = 0;
    this.ritual = { lightsOff: false, bedDoorClosed: false, gaze: 0 };
    this.flags.bedRoomOpen = true;
  }

  /* ---------------------------------------------------------- timer queue */
  // Deterministic, pause-friendly replacement for setTimeout
  away(sec, fn) {
    const now = this.g.time;
    this.timers.push({ start: now, at: now + sec, fn });
  }
  runTimers() {
    for (let i = this.timers.length - 1; i >= 0; i--) {
      const tm = this.timers[i];
      if (this.g.time >= tm.at) { this.timers.splice(i, 1); try { tm.fn(); } catch (e) { console.error(e); } }
    }
  }

  /* --------------------------------------------------------------- mirrors */
  initMirror() {
    const g = this.g;
    // hall mirror (visual, small)
    const hallGeo = new THREE.PlaneGeometry(0.6, 1.22);
    const hm = new DelayedMirror(hallGeo, { width: 400, height: 800, lag: 1.1 });
    hm.position.set(1.70, 1.7, 13.155);
    hm.rotation.y = Math.PI;
    g.scene.add(hm);
    this.mirrors.hall = hm;

    // bedroom mirror (the ritual one, on east wall)
    const bedGeo = new THREE.PlaneGeometry(0.66, 1.05);
    const bm = new DelayedMirror(bedGeo, { width: 480, height: 760, lag: 1.1 });
    bm.position.set(6.11, 1.55, 11.5);
    bm.rotation.y = -Math.PI / 2;
    g.scene.add(bm);
    this.mirrors.bed = bm;

    // bath mirror
    const bathGeo = new THREE.PlaneGeometry(0.46, 0.58);
    const bam = new DelayedMirror(bathGeo, { width: 320, height: 400, lag: 1.1 });
    bam.position.set(-0.9, 1.5, 6.145);
    bam.rotation.y = 0;
    g.scene.add(bam);
    this.mirrors.bath = bam;

    for (const k in this.mirrors) { this.mirrors[k].setLagMix(1.0); }
  }

  /* ------------------------------------------------------------------ init */
  init() {
    const w = this.g.world;
    // ------------------------------ interactables in the world
    this.bind(w.props.entranceDoor, { kind: 'peephole', label: 'Посмотреть в глазок' });
    this.bind(w.props.clockKitchen.group, { kind: 'clock_kitchen', label: 'Часы' });
    // (the light strip under the door is not interactive)
    this.bindClock();
    this.bindDoors();
    this.bindProps();

    // dynamic colliders for the two doors (closed = solid)
    this.doorColliders = {
      storage: { x: 0, z: 10.8, w: 0.18, d: 0.82, y: 1.02, h: 2.05, disabled: false },
      bedroom: { x: 2, z: 11.0, w: 0.18, d: 0.82, y: 1.02, h: 2.05, disabled: true },
    };
    for (const k in this.doorColliders) {
      const d = this.doorColliders[k];
      this.g.world.builder.colliders.push({
        min: new THREE.Vector3(d.x - d.w / 2, 0, d.z - d.d / 2),
        max: new THREE.Vector3(d.x + d.w / 2, d.h, d.z + d.d / 2),
        tag: 'door', ref: d,
        get disabled() { return d.disabled; },
      });
    }
    this.g.player.interactPressed = false;
    this.hud = this.g.hud;
    this.audio = this.g.audio;

    // tasks
    this.tasks = [
      { id: 'wake', text: 'Встать с кровати', done: false },
      { id: 'hall', text: 'Выйти в коридор', done: false },
      { id: 'clock', text: 'Посмотреть на часы на кухне', done: false },
      { id: 'peep', text: 'Проверить, кто стучал', done: false },
      { id: 'mirror', text: 'Найти зеркало в спальне', done: false },
      { id: 'ritual', text: 'Погасить свет, закрыть дверь и смотреть в зеркало', done: false },
    ];
    this.renderTasks();
  }

  bind(obj, opts) {
    if (!obj) return;
    obj.userData.interact = opts;
    this.g.world.builder.interactables.push(obj);
    if (!obj.userData.kind) obj.userData.kind = opts.kind;
  }

  bindClock() {
    // kitchen clock hands set to 23:67 (hour 11 past, minutes 07)
    const c = this.g.world.props.clockKitchen;
    if (!c) return;
    // hour hand near 12, minute hand at 6.7 min position
    c.hands.h.rotation.z = 0.0;              // hour hand just past 12
    c.hands.m.rotation.z = Math.PI + 0.42;   // minute hand pointing at the "67" mark
  }

  bindDoors() {
    const w = this.g.world;
    // find door groups by tags
    this.g.scene.traverse((o) => {
      if (o.userData && o.userData.tag === 'door_storage') this.storageDoor = o;
      if (o.userData && o.userData.tag === 'door_bedroom') this.bedroomDoor = o;
    });
    // interact via hidden proxies (children already have interact set in world.js for some)
    if (this.storageDoor) this.bind(this.storageDoor.children[0], { kind: 'door_storage', label: 'Открыть кладовку' });
    if (this.bedroomDoor) this.bind(this.bedroomDoor.children[0], { kind: 'door_bedroom', label: 'Дверь в спальню' });
    // door proxies in the builder so the raycast has a stable, bigger target
    const proxy = (x, y, z, kind, label, w = 1.0, h = 2.0, ry = 0) => {
      const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, 0.18), new THREE.MeshBasicMaterial({ visible: false }));
      m.position.set(x, y, z); m.rotation.y = ry;
      this.g.scene.add(m);
      this.bind(m, { kind, label });
      return m;
    };
    proxy(0.9, 1.05, 13.42, 'peephole', 'Посмотреть в глазок', 0.95, 2.0);
    proxy(-0.02, 1.05, 10.8, 'door_storage', 'Кладовка', 0.9, 2.0, Math.PI / 2);
    proxy(2.0, 1.05, 11.0, 'door_bedroom', 'Спальня', 0.9, 2.0, Math.PI / 2);
  }

  bindProps() {
    const w = this.g.world;
    for (const it of this.g.world.builder.interactables) {
      if (!it.userData.interact) continue;
      it.userData.interact._orig = true;
    }
  }

  renderTasks() {
    const list = this.hud.journalList;
    list.innerHTML = this.tasks.map(t => `<div class="item ${t.done ? 'done' : ''}">${t.text}</div>`).join('');
  }
  addTask(id, text, done = false) {
    if (this.tasks.find(t => t.id === id)) return;
    this.tasks.push({ id, text, done });
    this.renderTasks();
    this.hud.nudgeJournal();
  }
  completeTask(id) {
    const t = this.tasks.find(t => t.id === id);
    if (t && !t.done) { t.done = true; this.renderTasks(); this.audio.pickup(); }
  }

  /* ---------------------------------------------------------------- update */
  update(dt, t) {
    this.runTimers();
    this.updateInteraction(dt);
    this.updateTriggers(dt, t);
    this.updateRitual(dt);
    this.updatePulse(dt, t);
    this.updateCreatures(dt, t);
    this.updateFade(dt);
    // phase escalation by clock
    const minutes = this.g.story.gameMinutes;
    const targetPhase = Math.min(4, Math.floor(minutes / 6));
    if (targetPhase > this.phase) this.setPhase(targetPhase);
    // fear decay
    this.fear = Math.max(0, this.fear - dt * 0.12);
  }

  setPhase(p) {
    this.phase = p;
    const w = this.g.world;
    const L = w.lights;
    // lights dim progressively
    const mult = [1.0, 0.88, 0.72, 0.55, 0.42][p];
    L.hallLamp.intensity = 9 * mult;
    L.hallLamp2.intensity = 0.55 * 6 * mult;
    L.livingLamp.intensity = 7 * mult;
    L.kitchen.intensity = 5.5 * mult;
    L.bedLamp.intensity = 4.2 * (p < 3 ? 1 : 0.35);
    L.bedroomCeil.intensity = 3.2 * mult * 0.7;
    L.stair.intensity = 5.0 * (p < 2 ? 1 : 0.6);
    if (this.g.scene.fog) this.g.scene.fog.density = 0.020 + p * 0.006;
    // mirror corruption
    for (const k in this.mirrors) this.mirrors[k].setLagMix(1.0);
    if (p >= 2) this.mirrors.hall.setGhostMix(0.0);
    if (p === 2) this.audio.whisper(0.8);
    if (p === 3) { this.audio.stinger(); this.g.player.shake(0.01); }
    if (p === 4) { this.audio.childHum(); }
  }

  updateInteraction(dt) {
    const g = this.g;
    const cam = g.camera;
    if (g.peephole.active) {
      this.hud.setPrompt('');
      if (g.player.consumeInteract()) g.exitPeephole();
      return;
    }
    if (this.cutscene) { this.hud.setPrompt(''); return; }
    // raycast
    const ray = new THREE.Raycaster();
    ray.setFromCamera(new THREE.Vector2(0, 0), cam);
    ray.far = 2.9;
    const hits = ray.intersectObjects(g.world.builder.interactables, true);
    let target = null;
    for (const h of hits) {
      let o = h.object;
      while (o && !o.userData.interact) o = o.parent;
      if (o && o.userData.interact) { target = o; break; }
    }
    if (!target) {
      // fallback: nearest interactable in front within 1.9 m (small objects are hard to hit)
      const dir = cam.getWorldDirection(new THREE.Vector3());
      let best = 2.4;
      for (const it of g.world.builder.interactables) {
        if (!it.userData.interact) continue;
        const wp = new THREE.Vector3(); it.getWorldPosition(wp);
        const to = wp.clone().sub(cam.position);
        const d = to.length();
        if (d > best) continue;
        to.normalize();
        if (to.dot(dir) < 0.62) continue;
        target = it; best = d;
      }
    }
    // specific overrides
    this.currentTarget = target;
    if (target) {
      const it = target.userData.interact;
      const label = this.labelFor(it.kind);
      this.hud.setPrompt(label);
      if (g.player.consumeInteract()) this.interact(it.kind, target);
    } else {
      this.hud.setPrompt('');
      g.player.consumeInteract();
    }
  }

  labelFor(kind) {
    const L = {
      peephole: this.flags.knocked ? 'Посмотреть в глазок' : 'Посмотреть в глазок',
      clock_kitchen: 'Посмотреть на часы',
      door_storage: this.flags.storageOpen ? 'Закрыть кладовку' : 'Открыть кладовку',
      door_bedroom: this.flags.bedRoomOpen ? 'Закрыть дверь в спальню' : 'Открыть дверь в спальню',
      door_living: 'Открыть дверь в комнату',
      mirror_hall: 'Посмотреть в зеркало',
      mirror_bed: 'Смотреть в зеркало',
      mirror_bath: 'Посмотреть в зеркало',
      boots: 'Красные сапожки',
      poster: 'Прочитать объявление',
      drawing: 'Рассмотреть рисунок',
      growth: 'Засечки роста',
      curtain: 'Отодвинуть занавеску',
      clock: 'Посмотреть на часы',
    };
    return L[kind] || 'Осмотреть';
  }

  /* ------------------------------------------------------------ interactions */
  interact(kind, obj) {
    const g = this.g, a = this.audio;
    a.click();
    switch (kind) {
      case 'peephole':
        if (this.flags.entranceBlocked) { this.hud.toast('Дверь не поддаётся'); return; }
        g.enterPeephole();
        this.flags.peepSeen = true;
        if (!this.flags.knocked) { this.hud.subtitle('Лестничная клетка. Лампа мигает.'); this.completeTask('peep'); }
        break;
      case 'clock_kitchen':
        a.clockTick && a.clockTick();
        this.hud.subtitle('Часы показывают <em>23:67</em>. Они идут. Но не вперёд.');
        this.completeTask('clock');
        if (!this.flags.sawClock) {
          this.flags.sawClock = true;
          this.gameMinutes += 3;
          this.hud.toast('Часы сбились');
          this.away(4.0, () => this.doKnock());
        }
        break;
      case 'door_storage':
        this.toggleStorage();
        break;
      case 'door_bedroom':
        this.toggleBedroom();
        break;
      case 'door_living':
        a.doorOpen();
        break;
      case 'mirror_hall':
        this.hud.subtitle('Ты видишь себя. И ещё кого-то за спиной.');
        a.mirrorShift();
        this.mirrors.hall.setGhostMix(0.9);
        // reveal creature behind player in hall mirror
        g.creature.show(new THREE.Vector3(1.0, 0, 12.6), 0, 'stare');
        this.away(2.4, () => { g.creature.hide(); this.mirrors.hall.setGhostMix(0.0); });
        this.fear += 0.3;
        break;
      case 'mirror_bed':
        this.hud.subtitle('Ты смотришь в зеркало. Зеркало смотрит в ответ.');
        this.completeTask('mirror');
        break;
      case 'lights':
        this.doLightsOff();
        break;
      case 'note':
        this.hud.subtitle('«Погаси свет. Закрой дверь. Смотри». Почерк детский.');
        this.addTask('lights_off', 'Погасить свет в коридоре');
        this.addTask('close_door', 'Закрыть дверь в спальню');
        this.completeTask('ritual_start');
        this.audio.writeNote();
        break;
      case 'mirror_bath':
        this.hud.subtitle('Вода в ванной ещё тёплая. Кто-то уходил.');
        this.mirrors.bath.setGhostMix(0.7);
        this.mirrors.bath.setWobble(0.5);
        this.away(2.5, () => { this.mirrors.bath.setGhostMix(0); this.mirrors.bath.setWobble(0); });
        this.fear += 0.2;
        break;
      case 'boots':
        this.hud.subtitle('Красные сапожки Веры. Ровно посреди комнаты, носки в коридор.');
        this.fear += 0.15;
        break;
      case 'poster':
        this.hud.subtitle('«Пропала девочка. Вера, 8 лет. Ушла из квартиры 67».');
        break;
      case 'drawing':
        this.hud.subtitle('На рисунке <em>трое</em>: мама, папа и Вера. Четвёртая фигура — за домом.');
        this.fear += 0.2;
        break;
      case 'growth':
        this.hud.subtitle('Засечки роста. Последняя — на 128. Дальше стена пустая.');
        break;
      case 'curtain':
        this.hud.subtitle('В ванне пусто. Только вода и мокрые волосы на бортике.');
        this.fear += 0.25;
        a.drip(0.8);
        break;
      case 'clock':
        this.hud.subtitle('Без пяти двенадцать. Или уже никогда.');
        break;
    }
  }

  toggleStorage() {
    const a = this.audio;
    if (!this.storageDoor) return;
    this.flags.storageOpen = !this.flags.storageOpen;
    if (this.doorColliders) this.doorColliders.storage.disabled = this.flags.storageOpen;
    const target = this.flags.storageOpen ? -1.4 : -0.06;
    this.animateRotation(this.storageDoor, target, 0.8);
    a.doorOpen();
    this.toggleLight(this.g.world.lights.storage, this.flags.storageOpen, 1.8);
    if (this.flags.storageOpen) {
      this.hud.subtitle('Кладовка. Пахнет сыростью и старыми вещами.');
      this.addTask('storage', 'Осмотреть кладовку');
    }
  }

  toggleBedroom() {
    if (!this.bedroomDoor) return;
    // if ritual in progress, closing the door counts
    this.flags.bedRoomOpen = !this.flags.bedRoomOpen;
    if (this.doorColliders) this.doorColliders.bedroom.disabled = this.flags.bedRoomOpen;
    const target = this.flags.bedRoomOpen ? -1.45 : 0.0;
    this.animateRotation(this.bedroomDoor, target, 0.9);
    this.audio.doorOpen();
    if (!this.flags.bedRoomOpen) {
      this.ritual.bedDoorClosed = true;
      this.hud.toast('Дверь закрыта');
    } else {
      this.ritual.bedDoorClosed = false;
    }
  }

  animateRotation(obj, target, dur) {
    const from = obj.rotation.y;
    const t0 = performance.now();
    const tick = () => {
      const k = Math.min(1, (performance.now() - t0) / (dur * 1000));
      obj.rotation.y = from + (target - from) * (k * k * (3 - 2 * k));
      if (k < 1) requestAnimationFrame(tick);
    };
    tick();
  }

  toggleLight(light, on, target) {
    const from = light.intensity;
    const to = on ? target : 0;
    const t0 = performance.now();
    const tick = () => {
      const k = Math.min(1, (performance.now() - t0) / 300);
      light.intensity = from + (to - from) * k;
      if (k < 1) requestAnimationFrame(tick);
    };
    tick();
    this.audio.lightSwitch();
  }

  /* --------------------------------------------------------------- triggers */
  updateTriggers(dt, t) {
    const g = this.g, p = g.player;
    if (!this.flags.playerMoved && p.keys && (p.keys.KeyW || p.keys.KeyA || p.keys.KeyS || p.keys.KeyD)) this.flags.playerMoved = true;
    const pos = p.pos;

    // wake / stand
    if (!this.flags.woke && t > 0.6) {
      this.flags.woke = true;
      this.completeTask('wake');
      this.addTask('kitchen', 'Пройти на кухню — там горит свет');
    }
    // hall entered
    if (!this.flags.hallIn && pos.z > 6.5 && pos.z < 12.5 && pos.x < 2.2) {
      this.flags.hallIn = true;
      this.completeTask('hall');
      this.startHallFigure();
    }
    // kitchen entered
    if (!this.flags.kitchenIn && pos.x > 2.4 && pos.z > 4.8 && pos.z < 9.2) {
      this.flags.kitchenIn = true;
      this.hud.subtitle('Кухня. Кто-то оставил на столе две чашки.');
    }
    // in bedroom
    if (!this.flags.bedIn && pos.z > 10.2 && pos.x > 2.2) {
      this.flags.bedIn = true;
      this.startBedroomBeat();
    }

    // ritual check (in this slice the trigger is the gaze itself, after lights off)
    if (!this.flags.ritualDone && this.ritual.lightsOff) {
      if (this.isLookingAtBedMirror()) {
        this.ritual.gaze += dt;
        if (this.ritual.gaze > 1.15) this.doRitual();
      } else {
        this.ritual.gaze = Math.max(0, this.ritual.gaze - dt * 0.5);
      }
    }
  }

  isLookingAtBedMirror() {
    const g = this.g;
    const to = g.world.markers.bedroomMirror.clone().sub(g.camera.position);
    const dist = to.length();
    if (dist > 3.4) return false;
    to.normalize();
    const dir = g.camera.getWorldDirection(new THREE.Vector3());
    return dir.dot(to) > 0.93;
  }

  startHallFigure() {
    const g = this.g;
    this.away(9.0, () => {
      if (this.flags.hallFigureSeen) return;
      this.flags.hallFigureSeen = true;
      g.creature.atHallEnd();
      this.audio.stinger();
      this.fear += 0.6;
      g.player.shake(0.02);
      this.away(1.5, () => {
        g.creature.hide();
        this.audio.breath();
        this.hud.subtitle('В конце коридора кто-то стоял. Ростом под два метра.');
        this.addTask('find', 'Проверить коридор и входную дверь');
      });
    });
  }

  startBedroomBeat() {
    const g = this.g;
    this.hud.subtitle('Спальня Веры. Здесь всё осталось как было.');
    this.away(14.0, () => {
      if (g.creature.active) return;
      g.creature.atHallEnd();
      this.audio.creak(1.2);
      this.away(1.3, () => g.creature.hide());
    });
  }

  doKnock() {
    const g = this.g, a = this.audio;
    this.flags.knocked = true;
    a.knock(3, 0.9);
    this.hud.subtitle('Стук. Три раза. Со стороны входной двери.');
    this.addTask('peep2', 'Посмотреть в глазок');
    this.fear += 0.5;
    this.gameMinutes += 3;
    this.setPhase(Math.max(1, this.phase));
    // the knock repeats, then the handle moves, then silence
    this.away(2.6, () => { a.knock(2, 0.8); this.hud.subtitle('Ещё раз. Дважды.'); });
    this.away(13.0, () => {
      a.creak(0.35);
      this.hud.subtitle('Кто-то тронул ручку двери снаружи.');
      this.fear += 0.2;
    });
    this.away(19.0, () => {
      a.knock(1, 1.0);
      this.hud.subtitle('Последний удар. Дверь вздрагивает.');
      g.player.shake(0.012);
      this.fear += 0.3;
    });
    this.away(24.0, () => {
      this.setPhase(2);
      a.whisperWord();
    });
  }

  onPeepholeClosed() {
    const g = this.g;
    if (!this.flags.knocked) {
      this.hud.subtitle('Лестница и соседняя дверь. Тихо.');
      return;
    }
    if (this.flags.peepAfterKnock) return;
    this.flags.peepAfterKnock = true;
    this.gameMinutes += 6;
    this.completeTask('peep2');
    // The figure is «not there» at first — it arrives while you are still looking.
    this.away(4.2, () => {
      if (!g.peephole.active) {
        this.hud.subtitle('Ты отходишь от двери. Только что на площадке никого не было.');
        this.startRitualPrompt();
        return;
      }
      this.hud.subtitle('На площадке появился <em>человек</em>. Он смотрит прямо в глазок.');
      this.audio.stinger();
      this.fear += 0.9;
      g.player.shake(0.03);
    });
    this.away(11.0, () => {
      this.startRitualPrompt();
    });
  }

  startRitualPrompt() {
    if (this.flags.ritualPrompted) return;
    this.flags.ritualPrompted = true;
    this.hud.subtitle('Ты закрываешь глазок. Нужно сделать то, что написано в записке.');
    this.away(4.0, () => {
      this.hud.subtitle('Записка на зеркале: «Погаси свет. Закрой дверь. Смотри».');
      this.addTask('ritual_start', 'Найти выключатель');
      this.flags.ritualHint = true;
      // add a notes pickable to the hall console
      this.spawnNote();
    });
  }

  spawnNote() {
    if (this.flags.noteSpawned) return;
    this.flags.noteSpawned = true;
    const g = this.g;
    const note = new THREE.Mesh(new THREE.PlaneGeometry(0.22, 0.3), new THREE.MeshStandardMaterial({
      map: this.makeNoteTexture(), roughness: 0.9, side: THREE.DoubleSide,
    }));
    note.position.set(1.72, 0.95, 13.0); note.rotation.x = -Math.PI / 2; note.rotation.z = 0.2;
    g.scene.add(note);
    this.bind(note, { kind: 'note', label: 'Прочитать записку' });
  }

  makeNoteTexture() {
    const c = document.createElement('canvas'); c.width = 340; c.height = 460;
    const x = c.getContext('2d');
    x.fillStyle = '#e2d8bf'; x.fillRect(0, 0, 340, 460);
    x.fillStyle = 'rgba(80,60,30,0.15)';
    for (let i = 0; i < 20; i++) x.fillRect(Math.random() * 340, Math.random() * 460, 40, 2);
    x.fillStyle = '#2a2418'; x.font = 'italic 30px Georgia, serif';
    const lines = ['Погаси свет.', 'Закрой дверь.', 'Смотри.'];
    lines.forEach((l, i) => x.fillText(l, 36, 160 + i * 74));
    x.strokeStyle = '#2a2418'; x.lineWidth = 3;
    x.beginPath(); x.moveTo(36, 380); x.lineTo(250, 372); x.stroke();
    x.font = 'bold 22px Georgia, serif'; x.fillText('В.', 36, 420);
    const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace;
    return t;
  }

  /* -------------------------------------------------------------- peephole */
  peepholeTick(dt) { }

  /* called from game when peephole is on, per frame */
  onPeepholeFrame(dt) {
    // nothing here now — behaviour lives in game.render + story.updateCreatures
  }

  /* ----------------------------------------------------------------- ritual */
  updateRitual(dt) {
    if (this.flags.ritualDone) return;
    // switch interaction: check player near switch and press E on it
    if (this.flags.ritualHint && !this.flags.switchBound) {
      this.flags.switchBound = true;
      this.bindSwitch();
    }
  }

  bindSwitch() {}

  chooseEnding() {
    // loop — the default for the slice; depends on what the player did
    if (this.flags.sawClock && this.flags.peepAfterKnock) return 'loop';
    return 'dark';
  }

  doLightsOff() {
    if (this.ritual.lightsOff) {
      // lights back on (escape route)
      this.ritual.lightsOff = false;
      this.hud.toast('Свет снова включён');
      this.audio.lightSwitch();
      this.restoreLights();
      return;
    }
    this.ritual.lightsOff = true;
    this.audio.lightSwitch();
    this.audio.creakLong();
    this.hud.journal.classList.remove('on');
    this.hud.subtitle('Ты гасишь свет. Дом становится <em>другим</em>.');
    this.hud.toast('Свет погас');
    this.fadeTo(0, 0, 0, 0.0);
    this.dimAllLights(0.0);
    this.gameMinutes += 3;
    this.completeTask('ritual');
    if (this.flags.bedRoomOpen) this.hud.subtitle('Дверь в спальню ещё открыта.');
  }

  dimAllLights(k) {
    const L = this.g.world.lights;
    const ref = [L.hallLamp, L.hallLamp2, L.livingLamp, L.kitchen, L.bedLamp, L.bedroomCeil, L.bath, ...(L.fills || [])];
    for (const l of ref) {
      l.userData.base = l.userData.base ?? l.intensity;
      l.intensity = l.userData.base * k;
    }
    // eyes adjust: a cold moon through the bedroom window keeps the mirror readable
    if (!this.moonFill) {
      this.moonFill = new THREE.PointLight(0x93b2cf, 0, 6.5, 1.5);
      this.moonFill.position.set(4.55, 1.95, 11.55);
      this.g.scene.add(this.moonFill);
    }
    this.moonFill.intensity = 2.6;
    if (this.g.world.lights.moon) this.g.world.lights.moon.intensity = 1.5;
    if (this.g.scene.fog) this.g.scene.fog.density = 0.024;
  }
  restoreLights() {
    const L = this.g.world.lights;
    const ref = [L.hallLamp, L.hallLamp2, L.livingLamp, L.kitchen, L.bedLamp, L.bedroomCeil, L.bath, ...(L.fills || [])];
    for (const l of ref) l.intensity = l.userData.base ?? l.intensity;
    if (this.g.scene.fog) this.g.scene.fog.density = 0.026;
    if (this.moonFill) this.moonFill.intensity = 0;
    if (this.g.world.lights.moon) this.g.world.lights.moon.intensity = 0.7;
    this.setPhase(this.phase);
  }

  doRitual() {
    const g = this.g, a = this.audio;
    this.flags.ritualDone = true;
    this.hud.journal.classList.remove('on');
    this.hud.showTitle(false);
    this.hud.banner.style.opacity = '0';
    this.hud.setPrompt('');
    this.cutscene = 'ritual';
    g.player.freeze(true);
    a.stinger(); a.childHum();
    this.fadeTo(0, 0, 0, 0.0);
    // mirror shows «you» — but the figure is wrong
    this.setMirrorGhost(true);
    this.mirrors.bed.setGhostMix(1.0);
    this.mirrors.bed.setDark(0.0);
    this.mirrors.bed.setWobble(1.0);
    this.mirrors.bed.setTint(0xcc2222, 0.5);
    this.hud.subtitle('<em>В зеркале стоит не ты.</em>');
    g.player.waiting = 1;
    let step = 0;
    const seq = () => {
      step++;
      if (step === 1) {
        this.flashTo(0.85);
        a.heartbeat(0.9, 0.55);
        this.pulse = 1.0;
        this.fadeTo(0.12, 0.0, 0.0, 0.0);
        this.away(1.2, seq);
      } else if (step === 2) {
        this.pulse = 0.4;
        this.fadeTo(0.0, 0.0, 0.0, 0.0);
        this.audio.breath();
        this.away(1.6, seq);
      } else {
        this.fadeTo(0.0, 0.0, 0.0, 1.0);
        const end = this.chooseEnding();
        this.endKind = end;
        this.away(2.6, () => g.hud.showEnding(end));
      }
    };
    this.cutsceneSeq = seq;
    this.away(2.4, seq);
  }

  setMirrorGhost(on) {
    const m = this.mirrors.bed;
    const c = this.g.creature;
    if (!on) {
      if (c.group.parent === m.ghostScene) { m.ghostScene.remove(c.group); this.g.scene.add(c.group); }
      c.setGhostMaterial(false); c.hide();
      return;
    }
    // the ghost stands exactly where the player stands, and looks back at them.
    // (Rendering it at the true mirrored position would put it inside the virtual
    // mirror camera, so it would never show up in the glass.)
    const px = this.g.camera.position.x;
    const pz = this.g.camera.position.z;
    const mirrorPos = new THREE.Vector3(px + 0.58, 0, pz + 0.30);
    m.ghostScene.add(c.group);
    c.group.position.copy(mirrorPos);
    c.group.rotation.y = -Math.PI / 2; // facing the mirror
    c.group.scale.set(0.92, 0.80, 0.92);
    c.group.visible = true;
    c.active = true;
    c.setGhostMaterial(true);
  }

  updateFade(dt) {
    if (this.fadeTarget !== undefined) {
      const k = Math.min(1, dt * 1.6);
      this.fadeAlpha += (this.fadeTarget - this.fadeAlpha) * k;
    }
  }
  fadeTo(r, g2, b, a) { this.fadeColor = [r, g2, b]; this.fadeTarget = a; }
  flashTo(t) { this.g.hud.flashScreen(0.6); }

  /* ------------------------------------------------------------- door gap */
  updateDoorGap(dt) {
    const gap = this.g.world.props.doorGap;
    if (!gap) return;
    const t = this.g.time;
    let target = 0;
    if (this.phase >= 1) target = 0.25;
    if (this.phase >= 2) target = 0.55;
    if (this.phase >= 3) target = 0.95;
    if (this.flags.knocked) target = 1.0;
    // breathing of the light strip
    const pulse = 0.5 + 0.5 * Math.sin(t * 1.7);
    const op = target * (0.45 + 0.55 * pulse);
    gap.mat.opacity += (op * 0.9 - gap.mat.opacity) * Math.min(1, dt * 2);
    gap.light.intensity = gap.mat.opacity * 1.6;
    // feet under the door when knock
    const feetVisible = this.flags.knocked && !this.flags.peepAfterKnock;
    gap.mesh.visible = true;
    this.g.world.props.feet.visible = feetVisible;
    if (feetVisible) {
      this.g.world.props.feet.position.z = 13.62 + Math.sin(t * 0.6) * 0.01;
    }
  }

  /* --------------------------------------------------------------- others */
  updatePulse(dt, t) {
    this.pulse = Math.max(0, this.pulse - dt * 0.5);
    // fov pulse when fear high
    const fov = 68 + this.fear * 2.0 * Math.sin(t * 6.0) * 0.3;
    if (Math.abs(this.g.camera.fov - fov) > 0.01 && !this.g.peephole.active) {
      this.g.camera.fov = fov; this.g.camera.updateProjectionMatrix();
    }
  }

  updateCreatures(dt, t) {
    if (this.g.peephole.active && this.flags.knocked) {
      if (!this.flags.peepArrived && t > (this.flags.peepAt || 0) + 4.2) {
        this.flags.peepArrived = true;
        this.g.creature.atStairwell();
      }
      if (this.flags.peepArrived && this.g.creature.active) {
        const c = this.g.creature;
        // very slow lean toward the door
        c.group.rotation.y += (Math.PI * 0.92 - c.group.rotation.y) * Math.min(1, dt * 0.35);
        const elapsed = this.g.time - (this.flags.peepAt || 0);
        if (elapsed > 7.2) {
          // too close — everything goes dark for a beat
          if (!this.flags.peepClose) {
            this.flags.peepClose = true;
            this.audio.stinger();
            this.g.hud.flashScreen(0.9);
            this.fear = 1.0;
            this.g.player.shake(0.05);
            this.hud.subtitle('');
            this.away(2.4, () => {
              if (this.g.peephole.active) this.g.hud.subtitle('Его глаза были в сантиметре от стекла.');
            }, 900);
          }
        }
      }
    }
    if (!this.g.peephole.active && this.flags.peepArrived) {
      this.flags.peepArrived = false;
      this.g.creature.hide();
    }
  }

  setPeepEntry() { this.flags.peepAt = this.g.time; }

  onPeepholeOpened() { this.audio.peepholeOn(); }
  start() {
    const g = this.g;
    this.away(3.4, () => this.hud.nudgeJournal());
    // intro cutscene: lying in bed -> stand up
    this.hud.showTitle(true);
    this.fadeAlpha = 1; this.fadeTarget = 0;
    this.audio.heartbeat(0.25, 1.1);
    g.player.enabled = true;
    this.away(4.2, () => { this.hud.showTitle(false); g.hud.toast('WASD — идти · E — смотреть'); });
    this.away(5.2, () => this.hud.subtitle('Ты не помнишь, как здесь оказался.'));
    this.away(9.8, () => this.hud.subtitle('Телефон показывает <em>23:47</em>. Батарея — 3%.'));
    this.away(12.0, () => { this.flags.introDone = true; this.addTask('findexit', 'Найти выход'); });
    // wake beat: lying on the bed, looking at the ceiling
    g.player.pitch = 0.62;
    g.player.freeze(true);
    this.fadeTo(0, 0, 0, 0.0);
    this.away(2.4, () => {
      this.hud.subtitle('Ты лежишь на чужой кровати. В комнате пахнет пылью и чужими духами.');
      g.player.pitch = 0.45;
    });
    this.away(5.2, () => {
      const p = g.player;
      p.pos.set(5.0, 0, 12.35);
      p.yaw = -2.2; p.pitch = 0;
      p.freeze(false);
      this.hud.toast('Встать с кровати');
    });
  }
}
