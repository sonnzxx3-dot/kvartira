import * as THREE from 'three';

/* DOM HUD: crosshair/dot, interaction prompt, journal, subtitles, peephole mask,
   pause, ending, plus in-canvas vignette for peephole. */
export class HUD {
  constructor() {
    this.root = document.getElementById('hud');
    this.fade = new THREE.Vector4(0, 0, 0, 0);
    this._makeStyles();
    this._build();
  }

  _makeStyles() {
    if (document.getElementById('hud-style')) return;
    const s = document.createElement('style');
    s.id = 'hud-style';
    s.textContent = `
      #hud { position:fixed; inset:0; pointer-events:none; font-family:'Iowan Old Style','Palatino Linotype',Georgia,serif; color:#e8dfc8; user-select:none; }
      #prompt { position:absolute; left:50%; top:58%; transform:translate(-50%,0); font-size:15px; letter-spacing:.10em;
        text-transform:uppercase; color:#e6d9b6; opacity:0; transition:opacity .18s; text-shadow:0 1px 8px #000, 0 0 22px #000; }
      #prompt b { display:inline-block; border:1px solid rgba(230,217,182,.55); border-radius:3px; padding:1px 7px; margin-right:8px; font-weight:400; }
      #dot { position:absolute; left:50%; top:50%; width:3px; height:3px; margin:-1.5px 0 0 -1.5px; border-radius:50%;
        background:rgba(232,223,200,.55); box-shadow:0 0 6px #000; transition:width .15s,height .15s,background .15s; }
      #dot.on { width:7px; height:7px; margin:-3.5px 0 0 -3.5px; background:rgba(255,214,150,.95); }
      #subs { position:absolute; left:50%; bottom:7%; transform:translateX(-50%); width:min(760px,86vw); text-align:center;
        font-size:19px; line-height:1.55; color:#efe6cf; text-shadow:0 2px 12px #000,0 0 30px #000; opacity:0; transition:opacity .3s; }
      #subs em { color:#c9b98d; font-style:italic; }
      #title { position:absolute; left:50%; top:44%; transform:translate(-50%,-50%); text-align:center; opacity:0; transition:opacity 1.6s; }
      #title .a { font-size:13px; letter-spacing:.42em; text-transform:uppercase; color:#b8a578; }
      #title .b { font-size:56px; letter-spacing:.02em; margin-top:8px; color:#f0e6cd; text-shadow:0 0 40px #000; }
      #title .c { font-size:15px; letter-spacing:.10em; color:#a89a7c; margin-top:10px; font-style:italic; }
      #journal { position:absolute; right:26px; top:26px; width:330px; max-height:64vh; overflow:hidden;
        background:rgba(10,9,7,.86); border:1px solid rgba(180,158,110,.28); border-radius:3px; padding:16px 18px;
        opacity:0; transform:translateX(16px); transition:opacity .25s,transform .25s; pointer-events:none;
        box-shadow:0 18px 60px rgba(0,0,0,.7); }
      #journal.on { opacity:1; transform:none; }
      #journal h3 { margin:0 0 10px; font-size:11px; letter-spacing:.30em; text-transform:uppercase; color:#b39a63; font-weight:500; }
      #journal .item { font-size:13.5px; line-height:1.5; color:#cbc0a4; margin-bottom:9px; padding-left:14px; position:relative; }
      #journal .item:before { content:''; position:absolute; left:0; top:7px; width:5px; height:5px; border:1px solid #8d7a4e; transform:rotate(45deg); }
      #journal .item.new { color:#f2e5c2; }
      #journal .item.done { color:#6f6957; text-decoration:line-through; }
      #journal .hint { margin-top:12px; border-top:1px solid rgba(180,158,110,.18); padding-top:10px; font-size:12px; color:#8e8064; font-style:italic; }
      #peep { position:absolute; inset:0; opacity:0; transition:opacity .5s; pointer-events:none; }
      #peep svg { width:100%; height:100%; }
      #toast { position:absolute; left:50%; bottom:16%; transform:translateX(-50%); font-size:14px; letter-spacing:.12em;
        text-transform:uppercase; color:#d8c79c; opacity:0; transition:opacity .4s; text-shadow:0 0 18px #000; }
      #pause { position:fixed; inset:0; background:rgba(4,4,5,.88); display:none; place-items:center; pointer-events:auto; z-index:40; }
      #pause.on { display:grid; }
      #pause .box { text-align:center; max-width:520px; padding:40px; }
      #pause h2 { font-size:34px; font-weight:400; margin:0 0 6px; letter-spacing:.02em; }
      #pause p { color:#9a8f77; font-size:14px; line-height:1.7; }
      #pause .keys { display:grid; grid-template-columns:auto auto; gap:6px 18px; font-size:13px; color:#b8ab8c;
        margin:22px auto; justify-content:center; text-align:left; }
      #pause .keys b { color:#e6dcc2; font-weight:500; }
      #ending { position:fixed; inset:0; background:#030304; display:none; place-items:center; pointer-events:auto; z-index:50; }
      #ending.on { display:grid; }
      #ending .box { text-align:center; max-width:640px; padding:40px; animation:fadein 2.4s; }
      #ending .k { font-size:11px; letter-spacing:.42em; text-transform:uppercase; color:#8a7a56; }
      #ending h1 { font-size:46px; font-weight:400; margin:16px 0 22px; letter-spacing:.02em; }
      #ending p { color:#a99c80; font-size:16px; line-height:1.8; }
      #ending .restart { margin-top:34px; display:inline-block; pointer-events:auto; cursor:pointer; border:1px solid rgba(200,180,130,.4);
        padding:12px 30px; font-size:12px; letter-spacing:.28em; text-transform:uppercase; color:#d6c8a4; background:none; font-family:inherit; }
      #ending .restart:hover { background:rgba(200,180,130,.08); }
      @keyframes fadein { from{opacity:0} to{opacity:1} }
      #banner { position:absolute; left:50%; top:12%; transform:translate(-50%,0); text-align:center; opacity:0; transition:opacity .8s; }
      #banner .t { font-size:11px; letter-spacing:.38em; text-transform:uppercase; color:#a08c62; }
      #banner .s { font-size:23px; color:#efe3c4; margin-top:8px; text-shadow:0 0 26px #000; }
      #clock { position:absolute; left:28px; bottom:24px; font-family:'Iowan Old Style',Georgia,serif; font-size:13px;
        letter-spacing:.22em; color:rgba(200,186,150,.55); }
      #boot { position:absolute; left:50%; top:50%; transform:translate(-50%,-50%); text-align:center; }
      #flash { position:fixed; inset:0; background:#fff; opacity:0; pointer-events:none; z-index:60; }
    `;
    document.head.appendChild(s);
  }

  _build() {
    this.root.innerHTML = `
      <div id="dot"></div>
      <div id="prompt"></div>
      <div id="subs"></div>
      <div id="title"><div class="a">квартира 67</div><div class="b">до полуночи</div><div class="c">вертикальный срез · Unreal-план</div></div>
      <div id="journal"><h3>Записи</h3><div class="list"></div><div class="hint">J — скрыть</div></div>
      <div id="peep">
        <svg viewBox="0 0 1000 1000" preserveAspectRatio="xMidYMid slice">
          <defs>
            <mask id="peepmask">
              <rect width="1000" height="1000" fill="#fff"></rect>
              <circle cx="500" cy="500" r="430" fill="#000"></circle>
            </mask>
            <radialGradient id="peepgrad" cx="50%" cy="50%" r="50%">
              <stop offset="0%" stop-color="#000" stop-opacity="0"></stop>
              <stop offset="72%" stop-color="#000" stop-opacity="0"></stop>
              <stop offset="86%" stop-color="#000" stop-opacity="0.96"></stop>
              <stop offset="100%" stop-color="#000" stop-opacity="1"></stop>
            </radialGradient>
          </defs>
          <rect width="1000" height="1000" fill="#050607" mask="url(#peepmask)"></rect>
          <rect width="1000" height="1000" fill="url(#peepgrad)"></rect>
          <circle cx="500" cy="500" r="432" fill="none" stroke="#141610" stroke-width="8" opacity=".8"></circle>
        </svg>
      </div>
      <div id="toast"></div>
      <div id="banner"><div class="t"></div><div class="s"></div></div>
      <div id="clock">23:47</div>
      <div id="flash"></div>
    `;
    this.dot = document.getElementById('dot');
    this.prompt = document.getElementById('prompt');
    this.subs = document.getElementById('subs');
    this.title = document.getElementById('title');
    this.journal = document.getElementById('journal');
    this.journalList = this.journal.querySelector('.list');
    this.peep = document.getElementById('peep');
    this.toastEl = document.getElementById('toast');
    this.clockEl = document.getElementById('clock');
    this.flash = document.getElementById('flash');
    this.banner = document.getElementById('banner');
    this.bannerTimer = 0;

    this.journalOpen = false;
    window.addEventListener('keydown', (e) => {
      if (e.code === 'KeyJ' && document.pointerLockElement) { this.journalOpen = !this.journalOpen; this.journal.classList.toggle('on', this.journalOpen); }
    });
    this.subTimer = 0;
    this.toastTimer = 0;
    this.subPulse = null;
    this.clockTime = 23 * 60 + 47;
  }

  hideStart() { const h = document.getElementById('hud'); if (h) h.classList.remove('hidden'); }

  subtitle(text, dur = 4.6) {
    this.subs.innerHTML = text;
    this.subs.style.opacity = '1';
    this.subTimer = Math.min(dur, 5.0);
  }
  subtitlePulse(freq = 2.6, gain = 0.55) {
    // short emotional pulse in the post pipeline
  }
  showBanner(t, s = '', dur = 5.5) {
    this.banner.querySelector('.t').textContent = t;
    this.banner.querySelector('.s').textContent = s;
    this.banner.style.opacity = '1';
    this.bannerTimer = dur;
  }
  nudgeJournal(dur = 4200) {
    this.journal.classList.add('on');
    clearTimeout(this._jt);
    this._jt = setTimeout(() => { this.journal.classList.remove('on'); }, dur);
  }
  toast(text, dur = 2.6) {
    this.toastEl.textContent = text;
    this.toastEl.style.opacity = '1';
    this.toastTimer = dur;
  }
  flashScreen(dur = 0.35) {
    this.flash.style.transition = 'none';
    this.flash.style.opacity = '0.85';
    requestAnimationFrame(() => {
      this.flash.style.transition = `opacity ${dur}s`;
      this.flash.style.opacity = '0';
    });
  }
  setPrompt(text) {
    if (!text) { this.prompt.style.opacity = '0'; this.dot.classList.remove('on'); return; }
    this.prompt.innerHTML = `<b>E</b>${text}`;
    this.prompt.style.opacity = '1';
    this.dot.classList.add('on');
  }
  setPeephole(on) {
    this.peep.style.opacity = on ? '1' : '0';
    this.dot.style.opacity = on ? '0' : '1';
    this.prompt.style.opacity = '0';
    if (on) {
      // keep the view clean: no chapter cards or journal while leaning at the door
      this.title.style.opacity = '0';
      this.banner.style.opacity = '0';
      this.bannerTimer = 0;
      this.journal.classList.remove('on');
    }
  }
  setTitle(on) { this.title.style.opacity = on ? '1' : '0'; }
  showTitle(on, autoHide = 5.2) {
    this.title.style.opacity = on ? '1' : '0';
    clearTimeout(this._titleT);
    if (on && autoHide) this._titleT = setTimeout(() => { this.title.style.opacity = '0'; }, autoHide * 1000);
  }
  setClock(minutes, jitter = false) {
    if (!this.clockEl) return;
    // the clock in this flat refuses to pass midnight — it hangs on 23:67
    const capped = Math.min(minutes, 23 * 60 + 67);
    const h = Math.floor(capped / 60);
    const m = Math.floor(capped % 60);
    const mm = m >= 60 ? '67' : String(m).padStart(2, '0');
    this.clockEl.textContent = `${String(h).padStart(2, '0')}:${mm}`;
    this.clockTime = capped;
  }
  showPause(on) {
    let p = document.getElementById('pause');
    if (!p) {
      p = document.createElement('div'); p.id = 'pause';
      p.innerHTML = `<div class="box"><h2>Пауза</h2><p>Нажми, чтобы продолжить. Наушники обязательны — половина страха в звуке.</p>
        <div class="keys"><b>WASD</b><span>идти</span><b>Shift</b><span>быстрее</span><b>Мышь</b><span>смотреть</span>
        <b>E / ЛКМ</b><span>взаимодействие</span><b>J</b><span>записи</span><b>M</b><span>звук</span></div>
        <button class="restart" id="resume">Продолжить</button></div>`;
      document.body.appendChild(p);
      p.querySelector('#resume').addEventListener('click', () => { p.classList.remove('on'); if (window.game) { window.game.player.lock(); } });
      p.addEventListener('click', (e) => { if (e.target === p) { p.classList.remove('on'); if (window.game) window.game.player.lock(); } });
    }
    p.classList.toggle('on', on);
  }
  showEnding(kind) {
    const data = {
      loop: { k: 'концовка', h: 'Петля', p: 'Ты вышел. И вернулся. Дверь 67 снова заперта изнутри, а на кухне часы опять показывают 23:67. Вера так и не вернулась — потому что её никогда не теряли. Её оставили.' },
      dark: { k: 'концовка', h: 'Темнота', p: 'Свет погас во всей квартире. Дом выключил тебя, как лишнюю лампу. Утром соседи скажут: «В шестьдесят седьмой опять никого нет».' },
      child: { k: 'концовка', h: 'Ребёнок', p: 'Ты открыл дверь кладовки. Красные сапожки стоят на полу, а за ними — ровная цепочка мокрых следов, ведущих в спальню. Ты идёшь по ним.' },
    }[kind] || { k: 'концовка', h: 'Конец', p: '' };
    let e = document.getElementById('ending');
    if (!e) {
      e = document.createElement('div'); e.id = 'ending'; document.body.appendChild(e);
    }
    e.innerHTML = `<div class="box"><div class="k">${data.k}</div><h1>${data.h}</h1><p>${data.p}</p>
      <button class="restart" onclick="location.reload()">Пройти снова</button>
      <p style="font-size:12px;color:#5f5748;margin-top:28px">Вертикальный срез сделан по ТЗ «Квартира 67». Дальше — вертикальный срез на Unreal Engine 5.8.</p></div>`;
    e.classList.add('on');
    e.style.animation = 'fadein 2s';
    document.exitPointerLock && document.exitPointerLock();
  }

  update(dt, game) {
    if (this.subTimer > 0) { this.subTimer -= dt; if (this.subTimer <= 0) this.subs.style.opacity = '0'; }
    if (this.toastTimer > 0) { this.toastTimer -= dt; if (this.toastTimer <= 0) this.toastEl.style.opacity = '0'; }
    if (this.bannerTimer > 0) { this.bannerTimer -= dt; if (this.bannerTimer <= 0) this.banner.style.opacity = '0'; }
    // fade in/out of post
    this.fade.a = game.story.fadeAlpha || 0;
    if (game.story.fadeColor) this.fade.set(game.story.fadeColor[0], game.story.fadeColor[1], game.story.fadeColor[2], this.fade.a);
    // clock display
    const total = 23 * 60 + 47 + (game.story.gameMinutes || 0);
    this.setClock(total, game.story.clockJitter);
    // peephole
    this.setPeephole(game.peephole.active);
  }
}
