import * as THREE from 'three';

let _seed = 1337;
function rnd() { _seed = (_seed * 16807) % 2147483647; return (_seed - 1) / 2147483646; }
export function setSeed(s) { _seed = s; }

function cnv(w, h) { const c = document.createElement('canvas'); c.width = w; c.height = h; return c; }

function tex(c, repeat = [1, 1]) {
  const t = new THREE.CanvasTexture(c);
  t.wrapS = t.wrapT = THREE.RepeatWrapping;
  t.repeat.set(repeat[0], repeat[1]);
  t.colorSpace = THREE.SRGBColorSpace;
  t.anisotropy = 8;
  return t;
}

function grain(ctx, w, h, n, alpha, sizeMin = 1, sizeMax = 2) {
  for (let i = 0; i < n; i++) {
    const g = 120 + Math.floor(rnd() * 110);
    ctx.fillStyle = `rgba(${g},${g},${g},${alpha * (0.4 + rnd())})`;
    const s = sizeMin + rnd() * (sizeMax - sizeMin);
    ctx.fillRect(rnd() * w, rnd() * h, s, s);
  }
}

function stains(ctx, w, h, n, color, maxR = 140, alpha = 0.06) {
  for (let i = 0; i < n; i++) {
    const x = rnd() * w, y = rnd() * h, r = 20 + rnd() * maxR;
    const g = ctx.createRadialGradient(x, y, 0, x, y, r);
    g.addColorStop(0, color.replace('A', (alpha * (0.5 + rnd())).toFixed(3)));
    g.addColorStop(1, color.replace('A', '0'));
    ctx.fillStyle = g;
    ctx.beginPath(); ctx.arc(x, y, r, 0, 7); ctx.fill();
  }
}

function scribble(ctx, x, y, len, ang, color, wid) {
  ctx.strokeStyle = color; ctx.lineWidth = wid; ctx.beginPath();
  ctx.moveTo(x, y);
  let px = x, py = y;
  for (let i = 0; i < len; i++) { px += Math.cos(ang) * 6 + (rnd() - 0.5) * 3; py += Math.sin(ang) * 6 + (rnd() - 0.5) * 3; ctx.lineTo(px, py); }
  ctx.stroke();
}

/* ---------------------------------------------------------------- wallpaper */
export function wallpaper({ base = '#8f7a5c', dark = '#6a573c', light = '#b0a184', motif = 'damask' } = {}) {
  const S = 1024, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = base; ctx.fillRect(0, 0, S, S);
  // vertical stripes
  const sw = 128;
  for (let x = 0; x < S; x += sw) {
    ctx.fillStyle = `rgba(255,240,210,${0.05 + rnd() * 0.04})`;
    ctx.fillRect(x, 0, sw * 0.42, S);
    ctx.fillStyle = 'rgba(60,35,10,0.06)';
    ctx.fillRect(x + sw * 0.5, 0, 3, S);
  }
  // damask motifs
  ctx.save();
  for (let y = 0; y < S; y += 256) {
    for (let x = 0; x < S; x += 256) {
      const cx = x + 64, cy = y + 128;
      ctx.strokeStyle = dark; ctx.fillStyle = dark;
      ctx.globalAlpha = 0.34;
      ctx.beginPath(); ctx.moveTo(cx, cy - 46);
      ctx.bezierCurveTo(cx + 34, cy - 20, cx + 34, cy + 20, cx, cy + 46);
      ctx.bezierCurveTo(cx - 34, cy + 20, cx - 34, cy - 20, cx, cy - 46);
      ctx.fill();
      ctx.globalAlpha = 0.22; ctx.strokeStyle = light; ctx.lineWidth = 2;
      ctx.beginPath(); ctx.arc(cx, cy, 26, 0, 7); ctx.stroke();
      ctx.beginPath(); ctx.arc(cx, cy, 12, 0, 7); ctx.stroke();
      ctx.globalAlpha = 0.14;
      for (let k = 0; k < 4; k++) {
        const a = k * Math.PI / 2 + 0.4;
        ctx.beginPath();
        ctx.ellipse(cx + Math.cos(a) * 40, cy + Math.sin(a) * 40, 12, 5, a, 0, 7);
        ctx.fill();
      }
    }
  }
  ctx.restore();
  // seams
  for (let x = 0; x < S; x += 128) { ctx.fillStyle = 'rgba(40,25,10,0.10)'; ctx.fillRect(x, 0, 2, S); }
  stains(ctx, S, S, 18, 'rgba(70,52,30,A)', 160, 0.045);
  stains(ctx, S, S, 10, 'rgba(30,22,12,A)', 90, 0.055);
  grain(ctx, S, S, 22000, 0.05, 1, 2);
  // damp bottom band
  const g = ctx.createLinearGradient(0, S * 0.78, 0, S);
  g.addColorStop(0, 'rgba(40,28,14,0)'); g.addColorStop(1, 'rgba(40,28,14,0.13)');
  ctx.fillStyle = g; ctx.fillRect(0, S * 0.78, S, S * 0.22);
  return tex(c, [1, 1]);
}

/* ----------------------------------------------------------------- parquet */
export function parquet() {
  const S = 1024, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#3a2414'; ctx.fillRect(0, 0, S, S);
  const pw = 108, ph = 26;
  for (let y = -ph; y < S + ph; y += ph) {
    for (let x = -pw * 2; x < S + pw * 2; x += pw) {
      const off = ((y / ph) % 2) * pw * 0.5;
      const px = x + off, py = y;
      const tone = 0.72 + rnd() * 0.5;
      const r = Math.floor(96 * tone), g = Math.floor(58 * tone), b = Math.floor(30 * tone);
      ctx.save();
      ctx.translate(px + pw / 2, py + ph / 2);
      ctx.fillStyle = `rgb(${r},${g},${b})`;
      ctx.fillRect(-pw / 2, -ph / 2, pw - 1, ph - 1);
      // grain
      ctx.strokeStyle = `rgba(40,22,10,0.20)`; ctx.lineWidth = 1;
      for (let k = 0; k < 5; k++) {
        ctx.beginPath();
        const yy = -ph / 2 + rnd() * ph;
        ctx.moveTo(-pw / 2, yy);
        ctx.bezierCurveTo(-pw / 6, yy + (rnd() - .5) * 5, pw / 6, yy + (rnd() - .5) * 5, pw / 2, yy + (rnd() - .5) * 3);
        ctx.stroke();
      }
      ctx.restore();
    }
  }
  stains(ctx, S, S, 22, 'rgba(20,10,4,A)', 130, 0.10);
  grain(ctx, S, S, 16000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

/* -------------------------------------------------------------------- tile */
export function tile({ base = '#d9d8cf', grout = '#7a7568', n = 8, dirt = 0.10, seed = 7 } = {}) {
  setSeed(seed);
  const S = 1024, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = grout; ctx.fillRect(0, 0, S, S);
  const t = S / n;
  for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) {
    const v = 0.9 + rnd() * 0.14;
    ctx.fillStyle = `rgba(${Math.floor(217 * v)},${Math.floor(216 * v)},${Math.floor(207 * v)},1)`;
    ctx.fillRect(x * t + 3, y * t + 3, t - 6, t - 6);
    // glaze variation
    const g = ctx.createLinearGradient(x * t, y * t, x * t + t, y * t + t);
    g.addColorStop(0, 'rgba(255,255,255,0.10)'); g.addColorStop(1, 'rgba(0,0,0,0.06)');
    ctx.fillStyle = g; ctx.fillRect(x * t + 3, y * t + 3, t - 6, t - 6);
    if (rnd() < 0.12) { // crack
      ctx.strokeStyle = 'rgba(70,64,52,0.45)'; ctx.lineWidth = 1.2;
      ctx.beginPath(); ctx.moveTo(x * t + 8, y * t + 8);
      let px = x * t + 8, py = y * t + 8;
      for (let k = 0; k < 7; k++) { px += rnd() * 14; py += rnd() * 14; ctx.lineTo(px, py); }
      ctx.stroke();
    }
  }
  stains(ctx, S, S, 40, 'rgba(60,80,60,A)', 120, dirt);
  stains(ctx, S, S, 20, 'rgba(30,30,25,A)', 200, dirt * 1.4);
  grain(ctx, S, S, 9000, 0.045, 1, 2);
  return tex(c, [1, 1]);
}

/* -------------------------------------------------------------------- wood */
export function wood({ base = [70, 44, 24], dark = 'rgba(30,16,6,0.25)' } = {}) {
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = `rgb(${base[0]},${base[1]},${base[2]})`; ctx.fillRect(0, 0, S, S);
  for (let i = 0; i < 220; i++) {
    ctx.strokeStyle = dark; ctx.lineWidth = 0.5 + rnd() * 2.4;
    const y = rnd() * S;
    ctx.beginPath(); ctx.moveTo(0, y);
    for (let x = 0; x <= S; x += 32) ctx.lineTo(x, y + Math.sin(x * 0.02 + i) * 4 + (rnd() - .5) * 3);
    ctx.stroke();
  }
  stains(ctx, S, S, 12, 'rgba(255,220,170,A)', 90, 0.05);
  grain(ctx, S, S, 5000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

/* ---------------------------------------------------------------- concrete */
export function concrete({ base = [118, 116, 108], seed = 3 } = {}) {
  setSeed(seed);
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = `rgb(${base[0]},${base[1]},${base[2]})`; ctx.fillRect(0, 0, S, S);
  stains(ctx, S, S, 40, 'rgba(60,58,52,A)', 130, 0.10);
  stains(ctx, S, S, 20, 'rgba(200,196,180,A)', 90, 0.06);
  grain(ctx, S, S, 26000, 0.07, 1, 3);
  for (let i = 0; i < 8; i++) scribble(ctx, rnd() * S, rnd() * S, 20, rnd() * 6.28, 'rgba(40,38,34,0.25)', 1);
  return tex(c, [1, 1]);
}

/* ------------------------------------------------------------------ carpet */
export function carpet() {
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#5c1d18'; ctx.fillRect(0, 0, S, S);
  // border
  ctx.strokeStyle = '#b08a4a'; ctx.lineWidth = 10; ctx.strokeRect(26, 26, S - 52, S - 52);
  ctx.strokeStyle = '#2e0f0c'; ctx.lineWidth = 4; ctx.strokeRect(40, 40, S - 80, S - 80);
  // medallion
  ctx.save(); ctx.translate(S / 2, S / 2);
  for (let k = 0; k < 8; k++) {
    ctx.rotate(Math.PI / 4);
    ctx.fillStyle = k % 2 ? '#7b2a22' : '#93483a';
    ctx.beginPath(); ctx.ellipse(0, 120, 34, 90, 0, 0, 7); ctx.fill();
  }
  ctx.fillStyle = '#b08a4a'; ctx.beginPath(); ctx.arc(0, 0, 46, 0, 7); ctx.fill();
  ctx.fillStyle = '#5c1d18'; ctx.beginPath(); ctx.arc(0, 0, 30, 0, 7); ctx.fill();
  ctx.restore();
  grain(ctx, S, S, 30000, 0.10, 1, 2);
  stains(ctx, S, S, 12, 'rgba(20,6,4,A)', 100, 0.12);
  return tex(c, [1, 1]);
}

/* --------------------------------------------------------------- linoleum */
export function linoleum() {
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#8a6d43'; ctx.fillRect(0, 0, S, S);
  for (let i = 0; i < 2600; i++) {
    const g = 90 + rnd() * 90;
    ctx.fillStyle = `rgba(${g},${g * 0.88},${g * 0.6},0.35)`;
    ctx.fillRect(rnd() * S, rnd() * S, 1 + rnd() * 2, 1 + rnd() * 2);
  }
  // worn path
  stains(ctx, S, S, 22, 'rgba(30,22,10,A)', 150, 0.08);
  grain(ctx, S, S, 9000, 0.04, 1, 2);
  return tex(c, [1, 1]);
}

/* ---------------------------------------------------------------- ceiling */
export function ceilingTex() {
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#c9c2b0'; ctx.fillRect(0, 0, S, S);
  stains(ctx, S, S, 10, 'rgba(150,120,70,A)', 120, 0.10); // water stains
  stains(ctx, S, S, 6, 'rgba(90,70,40,A)', 60, 0.14);
  for (let i = 0; i < 6; i++) scribble(ctx, rnd() * S, rnd() * S, 26, rnd() * 6.28, 'rgba(90,84,70,0.30)', 1);
  grain(ctx, S, S, 14000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

/* ----------------------------------------------------------------- fabric */
export function fabric({ base = [92, 42, 30], seed = 11 } = {}) {
  setSeed(seed);
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = `rgb(${base[0]},${base[1]},${base[2]})`; ctx.fillRect(0, 0, S, S);
  ctx.globalAlpha = 0.10;
  for (let y = 0; y < S; y += 3) { ctx.fillStyle = y % 6 ? '#fff' : '#000'; ctx.fillRect(0, y, S, 1); }
  for (let x = 0; x < S; x += 3) { ctx.fillStyle = x % 6 ? '#fff' : '#000'; ctx.fillRect(x, 0, 1, S); }
  ctx.globalAlpha = 1;
  stains(ctx, S, S, 14, 'rgba(20,8,4,A)', 100, 0.10);
  return tex(c, [1, 1]);
}

/* ------------------------------------------------------------------ paper */
export function paper() {
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#e8e0cb'; ctx.fillRect(0, 0, S, S);
  stains(ctx, S, S, 16, 'rgba(150,120,70,A)', 70, 0.10);
  grain(ctx, S, S, 6000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

/* ----------------------------------------------------------- poster MISSING */
export function poster() {
  const W = 512, H = 720, c = cnv(W, H), ctx = c.getContext('2d');
  ctx.fillStyle = '#ddd6c4'; ctx.fillRect(0, 0, W, H);
  ctx.fillStyle = '#1a1a18';
  ctx.textAlign = 'center';
  ctx.font = 'bold 54px Georgia, serif';
  ctx.fillText('ПРОПАЛА', W / 2, 86);
  ctx.font = 'bold 40px Georgia, serif';
  ctx.fillText('ДЕВОЧКА', W / 2, 134);
  // photo box
  ctx.fillStyle = '#b9b2a2'; ctx.fillRect(96, 168, W - 192, 300);
  ctx.strokeStyle = '#3a3a36'; ctx.lineWidth = 3; ctx.strokeRect(96, 168, W - 192, 300);
  // blurred face
  const g = ctx.createRadialGradient(W / 2, 300, 10, W / 2, 300, 140);
  g.addColorStop(0, 'rgba(80,76,70,0.85)'); g.addColorStop(1, 'rgba(150,144,132,0)');
  ctx.fillStyle = g; ctx.beginPath(); ctx.ellipse(W / 2, 300, 100, 130, 0, 0, 7); ctx.fill();
  ctx.fillStyle = 'rgba(40,38,34,0.55)';
  ctx.beginPath(); ctx.arc(W / 2 - 34, 286, 9, 0, 7); ctx.fill();
  ctx.beginPath(); ctx.arc(W / 2 + 34, 286, 9, 0, 7); ctx.fill();
  ctx.fillRect(W / 2 - 22, 344, 44, 5);
  ctx.fillStyle = '#1a1a18'; ctx.textAlign = 'left';
  ctx.font = '22px Georgia, serif';
  ctx.fillText('Вера, 8 лет', 96, 508);
  ctx.font = '19px Georgia, serif';
  const lines = ['Ушла из квартиры 67', '12 декабря, около 23:00.', 'Была в красных сапожках.', '', 'Просьба сообщить, если', 'видели её во дворе.'];
  lines.forEach((l, i) => ctx.fillText(l, 96, 546 + i * 27));
  ctx.strokeStyle = '#1a1a18'; ctx.lineWidth = 2;
  ctx.beginPath(); ctx.moveTo(96, 610); ctx.lineTo(W - 96, 610); ctx.stroke();
  ctx.font = 'bold 30px monospace'; ctx.fillText('23-67', 96, 664);
  ctx.font = '18px Georgia, serif'; ctx.fillText('дежурная часть', 300, 662);
  // tape
  ctx.fillStyle = 'rgba(220,210,180,0.55)';
  ctx.fillRect(-20, 10, 120, 34); ctx.fillRect(W - 100, 10, 120, 34);
  grain(ctx, W, H, 6000, 0.05, 1, 2);
  stains(ctx, W, H, 10, 'rgba(120,100,60,A)', 60, 0.10);
  return tex(c, [1, 1]);
}

/* --------------------------------------------------------- child drawing */
export function childDrawing() {
  const W = 512, H = 400, c = cnv(W, H), ctx = c.getContext('2d');
  ctx.fillStyle = '#efe9d8'; ctx.fillRect(0, 0, W, H);
  // sun
  ctx.strokeStyle = '#c9912a'; ctx.lineWidth = 5;
  ctx.beginPath(); ctx.arc(430, 70, 32, 0, 7); ctx.stroke();
  for (let i = 0; i < 8; i++) { const a = i * Math.PI / 4; ctx.beginPath(); ctx.moveTo(430 + Math.cos(a) * 42, 70 + Math.sin(a) * 42); ctx.lineTo(430 + Math.cos(a) * 62, 70 + Math.sin(a) * 62); ctx.stroke(); }
  // house
  ctx.strokeStyle = '#8a4a2a'; ctx.lineWidth = 6;
  ctx.strokeRect(120, 190, 190, 140);
  ctx.beginPath(); ctx.moveTo(105, 190); ctx.lineTo(215, 110); ctx.lineTo(325, 190); ctx.stroke();
  ctx.strokeStyle = '#3a5a8a'; ctx.lineWidth = 5;
  ctx.strokeRect(150, 230, 50, 50); ctx.strokeRect(230, 230, 50, 50);
  ctx.strokeRect(185, 280, 46, 50);
  // three figures
  const fig = (x, y, col, h) => {
    ctx.strokeStyle = col; ctx.lineWidth = 6;
    ctx.beginPath(); ctx.arc(x, y - h, 16, 0, 7); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(x, y - h + 16); ctx.lineTo(x, y - 10); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(x - 24, y - h + 40); ctx.lineTo(x, y - h + 34); ctx.lineTo(x + 24, y - h + 40); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(x, y - 10); ctx.lineTo(x - 18, y + 30); ctx.stroke();
    ctx.beginPath(); ctx.moveTo(x, y - 10); ctx.lineTo(x + 18, y + 30); ctx.stroke();
  };
  fig(90, 360, '#3a3a8a', 70);
  fig(140, 366, '#8a3a6a', 54);
  fig(56, 370, '#8a5a2a', 44);
  // red boots scrawl
  ctx.fillStyle = '#a8231d';
  ctx.beginPath(); ctx.ellipse(410, 330, 22, 30, 0.2, 0, 7); ctx.fill();
  ctx.beginPath(); ctx.ellipse(450, 336, 22, 30, -0.2, 0, 7); ctx.fill();
  grain(ctx, W, H, 5000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

/* ------------------------------------------------------------ growth marks */
export function growthMarks() {
  const W = 256, H = 512, c = cnv(W, H), ctx = c.getContext('2d');
  ctx.fillStyle = '#b9a684'; ctx.fillRect(0, 0, W, H);
  grain(ctx, W, H, 8000, 0.06, 1, 2);
  ctx.strokeStyle = '#2a241c'; ctx.fillStyle = '#2a241c';
  const marks = [[0.30, '4'], [0.38, '5'], [0.47, '6'], [0.56, '7'], [0.65, '8'], [0.72, '']];
  marks.forEach(([y, label]) => {
    ctx.lineWidth = 4; ctx.beginPath(); ctx.moveTo(60, y * H); ctx.lineTo(160, y * H); ctx.stroke();
    ctx.font = '26px Georgia, serif'; ctx.fillText(label, 172, y * H + 9);
  });
  ctx.font = 'italic 20px Georgia, serif'; ctx.save(); ctx.translate(40, 150); ctx.rotate(-Math.PI / 2); ctx.fillText('Вера', 0, 0); ctx.restore();
  return tex(c, [1, 1]);
}

/* ----------------------------------------------------------------- family */
export function familyPhoto() {
  const W = 384, H = 288, c = cnv(W, H), ctx = c.getContext('2d');
  const g = ctx.createLinearGradient(0, 0, 0, H);
  g.addColorStop(0, '#b9a37a'); g.addColorStop(1, '#6b5a3c');
  ctx.fillStyle = g; ctx.fillRect(0, 0, W, H);
  const blur = (x, y, w, h, a) => {
    const gr = ctx.createRadialGradient(x, y, 1, x, y, w);
    gr.addColorStop(0, `rgba(40,32,22,${a})`); gr.addColorStop(1, 'rgba(40,32,22,0)');
    ctx.fillStyle = gr; ctx.beginPath(); ctx.ellipse(x, y, w, h, 0, 0, 7); ctx.fill();
  };
  blur(120, 110, 36, 46, 0.75); blur(210, 118, 34, 44, 0.7); blur(70, 150, 22, 28, 0.55);
  ctx.fillStyle = 'rgba(40,32,22,0.55)';
  ctx.fillRect(96, 150, 60, 100); ctx.fillRect(190, 158, 56, 92); ctx.fillRect(56, 176, 40, 74);
  ctx.fillStyle = 'rgba(255,240,200,0.15)'; ctx.fillRect(0, 0, W, H);
  grain(ctx, W, H, 9000, 0.09, 1, 2);
  stains(ctx, W, H, 8, 'rgba(255,240,190,A)', 50, 0.12);
  return tex(c, [1, 1]);
}

/* ------------------------------------------------------------------ clock */
export function clockFace() {
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  const R = S / 2;
  ctx.fillStyle = '#e6ddc6'; ctx.beginPath(); ctx.arc(R, R, R * 0.94, 0, 7); ctx.fill();
  ctx.strokeStyle = '#3a3226'; ctx.lineWidth = 8; ctx.stroke();
  ctx.fillStyle = '#3a3226';
  for (let i = 0; i < 60; i++) {
    const a = i * Math.PI / 30 - Math.PI / 2;
    const len = i % 5 === 0 ? 22 : 10;
    ctx.save(); ctx.translate(R, R); ctx.rotate(a);
    ctx.fillRect(R * 0.72, -2, len, i % 5 === 0 ? 5 : 3);
    ctx.restore();
  }
  ctx.textAlign = 'center'; ctx.textBaseline = 'middle';
  ctx.font = 'bold 40px Georgia, serif';
  for (let h = 1; h <= 12; h++) {
    const a = h * Math.PI / 6 - Math.PI / 2;
    ctx.fillText(String(h), R + Math.cos(a) * R * 0.58, R + Math.sin(a) * R * 0.58);
  }
  stains(ctx, S, S, 8, 'rgba(140,110,60,A)', 70, 0.10);
  grain(ctx, S, S, 5000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

/* -------------------------------------------------------------- lamp shade */
export function shadeTex() {
  const S = 256, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#e8c9a0'; ctx.fillRect(0, 0, S, S);
  ctx.globalAlpha = 0.20;
  for (let x = 0; x < S; x += 8) { ctx.fillStyle = '#fff2d0'; ctx.fillRect(x, 0, 4, S); }
  ctx.globalAlpha = 1;
  stains(ctx, S, S, 10, 'rgba(150,110,60,A)', 60, 0.12);
  return tex(c, [1, 1]);
}

/* ------------------------------------------------------------------- misc */
export function doorTex(color = [96, 62, 34], seed = 21) {
  setSeed(seed);
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = `rgb(${color[0]},${color[1]},${color[2]})`; ctx.fillRect(0, 0, S, S);
  // panels
  ctx.strokeStyle = 'rgba(0,0,0,0.35)'; ctx.lineWidth = 5;
  ctx.strokeRect(60, 50, S - 120, 170); ctx.strokeRect(60, 270, S - 120, 180);
  ctx.strokeStyle = 'rgba(255,220,170,0.10)'; ctx.lineWidth = 3;
  ctx.strokeRect(68, 58, S - 136, 154); ctx.strokeRect(68, 278, S - 136, 164);
  // scratches / kicks
  for (let i = 0; i < 26; i++) scribble(ctx, 40 + rnd() * (S - 80), 340 + rnd() * 150, 8, rnd() * 6.28, 'rgba(30,18,8,0.30)', 1 + rnd() * 2);
  stains(ctx, S, S, 16, 'rgba(20,10,4,A)', 90, 0.10);
  grain(ctx, S, S, 12000, 0.05, 1, 2);
  return tex(c, [1, 1]);
}

export function metalTex() {
  setSeed(31);
  const S = 512, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#6a6a64'; ctx.fillRect(0, 0, S, S);
  stains(ctx, S, S, 40, 'rgba(90,50,20,A)', 60, 0.18); // rust
  stains(ctx, S, S, 20, 'rgba(20,20,18,A)', 80, 0.12);
  grain(ctx, S, S, 20000, 0.06, 1, 2);
  return tex(c, [1, 1]);
}

export function rugRunner() {
  setSeed(51);
  const S = 256, c = cnv(S, S), ctx = c.getContext('2d');
  ctx.fillStyle = '#4a2a1c'; ctx.fillRect(0, 0, S, S);
  ctx.strokeStyle = '#9a7a3a'; ctx.lineWidth = 6; ctx.strokeRect(14, 14, S - 28, S - 28);
  for (let y = 26; y < S - 26; y += 40) {
    ctx.fillStyle = y % 80 ? '#6a3a24' : '#8a5a2a';
    ctx.fillRect(26, y, S - 52, 20);
  }
  grain(ctx, S, S, 14000, 0.10, 1, 2);
  return tex(c, [1, 1]);
}

export function ceilingLampGlass() {
  const S = 128, c = cnv(S, S), ctx = c.getContext('2d');
  const g = ctx.createRadialGradient(S / 2, S / 2, 4, S / 2, S / 2, S / 2);
  g.addColorStop(0, '#fff4d8'); g.addColorStop(0.6, '#ffd9a0'); g.addColorStop(1, '#c99a5a');
  ctx.fillStyle = g; ctx.fillRect(0, 0, S, S);
  return tex(c, [1, 1]);
}
