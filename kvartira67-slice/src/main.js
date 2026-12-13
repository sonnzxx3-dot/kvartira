import * as THREE from 'three';
import { Game } from './game.js';

const canvas = document.getElementById('c');
const game = new Game(canvas);
window.game = game;

/* boot overlay */
const boot = document.getElementById('boot');
const startBtn = document.getElementById('start-btn');

function begin() {
  boot.classList.add('gone');
  game.start();
}
startBtn.addEventListener('click', begin);
window.addEventListener('keydown', (e) => {
  if (!game.started && (e.code === 'Enter' || e.code === 'Space')) begin();
});

/* the title screen keeps its painted 23:67 — no live clock there */

/* pause state when tab hidden */
document.addEventListener('visibilitychange', () => {
  if (document.hidden) { game.paused = true; game.hud.showPause(true); }
  else { game.paused = false; }
});
