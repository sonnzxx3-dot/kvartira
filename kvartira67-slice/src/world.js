import * as THREE from 'three';
import { Builder, MAT } from './materials.js';
import * as TEX from './textures.js';

export const WORLD = {
  rooms: {
    living: { min: [0, 0], max: [5, 4.5], h: 2.8 },
    hall: { min: [0, 4.5], max: [2, 13.5], h: 2.8 },
    kitchen: { min: [2, 4.5], max: [6, 9.5], h: 2.8 },
    bedroom: { min: [2, 9.5], max: [6.2, 13.5], h: 2.8 },
    bath: { min: [-2.6, 6], max: [0, 9.6], h: 2.8 },
    storage: { min: [-2.6, 9.6], max: [0, 12.6], h: 2.8 },
    stair: { min: [-1.5, 13.5], max: [3.5, 18], h: 2.8 },
  },
  spawn: { pos: [4.15, 1.65, 11.1], yaw: -Math.PI / 2 },
};

const H = 2.8;

export function buildWorld(scene, opts = {}) {
  const B = new Builder(scene);
  const I = { lights: {}, props: {}, doors: {}, interact: B.interactables, markers: {} };

  /* ------------------------------------------------------------ floors */
  const floor = (x1, z1, x2, z2, mat, y = 0) => {
    const w = x2 - x1, d = z2 - z1;
    const m = new THREE.Mesh(new THREE.PlaneGeometry(w, d), mat);
    m.rotation.x = -Math.PI / 2;
    m.position.set(x1 + w / 2, y, z1 + d / 2);
    m.receiveShadow = true;
    B.add(m);
    return m;
  };
  const ceil = (x1, z1, x2, z2) => {
    const w = x2 - x1, d = z2 - z1;
    const m = new THREE.Mesh(new THREE.PlaneGeometry(w, d), MAT.ceiling);
    m.rotation.x = Math.PI / 2;
    m.position.set(x1 + w / 2, H, z1 + d / 2);
    m.receiveShadow = true;
    B.add(m);
  };

  floor(0, 0, 5, 4.5, MAT.parquet);
  floor(0, 4.5, 2, 13.5, MAT.parquet);
  floor(2, 4.5, 6, 9.5, MAT.lino);
  floor(2, 9.5, 6.2, 13.5, MAT.parquet);
  floor(-2.6, 6, 0, 9.6, MAT.tileBath);
  floor(-2.6, 9.6, 0, 12.6, MAT.concrete);
  floor(-1.5, 13.5, 3.5, 18, MAT.concreteStair, -0.18);
  ceil(0, 0, 5, 4.5); ceil(0, 4.5, 2, 13.5); ceil(2, 4.5, 6, 9.5);
  ceil(2, 9.5, 6.2, 13.5); ceil(-2.6, 6, 0, 9.6); ceil(-2.6, 9.6, 0, 12.6);

  /* --------------------------------------------------------------- walls */
  // helper: wall from x1,z1 to x2,z2 (axis aligned), thickness t
  const wall = (x1, z1, x2, z2, mat, t = 0.16, h = H, y = h / 2, collide = true) => {
    const horizontal = Math.abs(x2 - x1) > Math.abs(z2 - z1);
    const w = horizontal ? Math.abs(x2 - x1) : t;
    const d = horizontal ? t : Math.abs(z2 - z1);
    const cx = (x1 + x2) / 2, cz = (z1 + z2) / 2;
    const m = B.box(w, h, d, mat, cx, y, cz, 0, false, true);
    if (collide) B.collider(cx, y, cz, w, h, d, 'wall');
    return m;
  };

  const W = MAT.wallpaperHall, WB = MAT.wallpaperBed, WK = MAT.wallpaperKitchen;

  // ---- living room
  wall(0, 0, 5, 0, W);                       // south
  wall(0, 0, 0, 4.5, W);                     // west (window cut below)
  wall(0, 4.5, 0.55, 4.5, W);                // north-west part
  wall(1.45, 4.5, 2, 4.5, W);                // north, hall side of doorway
  wall(2, 4.5, 5, 4.5, WK);                  // north, kitchen side
  wall(5, 0, 5, 4.5, W);                     // east

  // window opening in living west wall (z 1.3..3.1): build wall in 3 pieces is above; carve by adding reveal frame
  const livWindow = windowUnit(B, 0.02, 1.55, 3.05, { w: 0.05, sill: 0.9, top: 2.35, dir: 'x', face: 1, curtains: true, mat: W });

  // ---- hall
  wall(0, 4.5, 0, 6, W);                      // west exterior part
  wall(0, 6, 0, 7.3, W);                      // west, bath side
  wall(0, 8.1, 0, 9.6, W);
  wall(0, 9.6, 0, 10.4, W);                   // storage side
  wall(0, 11.2, 0, 13.5, W);
  wall(2, 4.5, 2, 5.2, W);                    // east, kitchen doorway
  wall(2, 6.0, 2, 10.6, W);                   // east wall up to the bedroom door
  wall(2, 11.4, 2, 13.5, W);                  // east wall after the bedroom door
  wall(0, 13.5, 0.45, 13.5, W);               // north wall + entrance door
  wall(1.35, 13.5, 3.5, 13.5, MAT.concrete);

  // ---- kitchen
  wall(2, 4.5, 2, 5.2, WK);
  wall(2, 6.0, 2, 9.5, WK);
  wall(6, 4.5, 6, 6.4, WK);
  wall(6, 8.6, 6, 9.5, WK);
  wall(2, 9.5, 6, 9.5, MAT.wallpaperBed);
  wall(2, 4.5, 5, 4.5, WK);
  wall(5, 4.5, 6, 4.5, WK);
  const kitWindow = windowUnit(B, 5.98, 6.5, 8.5, { w: 0.05, sill: 0.95, top: 2.3, dir: 'x', face: -1, mat: WK, lace: true });

  // ---- bedroom
  wall(2, 9.5, 2, 10.6, WB);
  wall(2, 11.4, 2, 13.5, WB);
  wall(2, 13.5, 3.4, 13.5, WB);
  wall(5.4, 13.5, 6.2, 13.5, WB);
  wall(6.2, 9.5, 6.2, 13.5, WB);
  wall(2, 9.5, 6.2, 9.5, WB);
  const bedWindow = windowUnit(B, 4.4, 13.5, 2.0, { dir: 'z', face: -1, mat: WB, sill: 0.9, top: 2.35 });

  // ---- bath
  wall(-2.6, 6, 0, 6, MAT.tileBath);
  wall(-2.6, 6, -2.6, 9.6, MAT.tileBath);
  wall(-2.6, 9.6, 0, 9.6, MAT.tileBath);
  wall(-2.6, 6.0, 0, 6.0, MAT.tileBath);

  // ---- storage
  wall(-2.6, 9.6, -2.6, 12.6, MAT.concrete);
  wall(-2.6, 12.6, 0, 12.6, MAT.concrete);
  wall(-2.6, 9.6, 0, 9.6, MAT.concrete);

  // ---- stairwell (visual only, seen through peephole / open door)
  const SH = 5.2; // stairwell is two storeys tall
  wall(-1.5, 13.5, 0.45, 13.5, MAT.concrete, 0.16, SH, SH / 2);
  wall(3.5, 13.5, 3.5, 18, MAT.concrete, 0.16, SH, SH / 2);
  wall(-1.5, 13.5, -1.5, 18, MAT.concrete, 0.16, SH, SH / 2);
  wall(-1.5, 18, 3.5, 18, MAT.concrete, 0.16, SH, SH / 2);
  // ceiling of the stairwell
  B.box(5.0, 0.1, 4.5, MAT.concrete, 1.0, SH, 15.75, 0, false, true);
  // hint of the flight going up: steps + handrail on the far wall
  for (let i = 0; i < 7; i++) {
    B.box(1.4, 0.18, 0.3, MAT.concreteStair, 2.75, 1.0 + i * 0.18, 17.4 - i * 0.32, 0, false, true);
  }
  B.box(0.06, 0.06, 2.4, MAT.railWood, 2.06, 1.9, 16.4);
  // descending stair opening: build steps
  for (let i = 0; i < 6; i++) {
    const y = -0.18 * (i + 1);
    B.box(1.35, 0.18, 0.3, MAT.concreteStair, 0.05, y + 0.09, 18 + 0.3 * i, 0, false, true);
  }
  // stairwell landing walls detail (painted lower band)
  B.box(4.9, 1.25, 0.02, MAT.greenPaintDark, 1.0, 0.44, 17.905, 0, false, true);
  B.box(0.02, 1.25, 4.3, MAT.greenPaintDark, -1.405, 0.44, 15.75, 0, false, true);
  B.box(0.02, 1.25, 4.3, MAT.greenPaintDark, 3.405, 0.44, 15.75, 0, false, true);

  /* ---------------------------------------------------------------- doors */
  // living room door — open into living room
  const livDoor = doorLeaf(B, 0.55, 4.5, 0.92, 2.05, 'x', MAT.door, -2.1, 0.62);
  livDoor.userData.tag = 'door_living';
  // bathroom door — ajar
  const bathDoor = doorLeaf(B, 0, 7.3, 0.8, 2.05, 'z', MAT.doorBath, -2.35, 0.28);
  // storage door — closed
  const storDoor = doorLeaf(B, 0, 10.4, 0.8, 2.05, 'z', MAT.door, -0.06, 0.02);
  storDoor.userData.tag = 'door_storage';
  // kitchen door — no leaf (proem)
  // bedroom door — closed
  const bedDoor = doorLeaf(B, 2, 10.6, 0.8, 2.05, 'z', MAT.door, -1.45, 0.02);
  bedDoor.userData.tag = 'door_bedroom';
  // entrance door (steel, brown) at z=13.5
  const entDoor = doorLeaf(B, 0.45, 13.5, 0.9, 2.05, 'x', MAT.doorEntrance, 0, 0.0, true);
  entDoor.userData.tag = 'door_entrance';
  I.props.entranceDoor = entDoor;
  // the entrance is locked: solid collider (never disabled)
  B.collider(0.9, 1.02, 13.5, 0.95, 2.05, 0.16, 'wall');

  // door frames (simple)
  frame(B, 0.55, 4.5, 0.92, 2.05, 'x');
  frame(B, 0, 7.3, 0.8, 2.05, 'z');
  frame(B, 0, 10.4, 0.8, 2.05, 'z');
  frame(B, 2, 10.6, 0.8, 2.05, 'z');

  /* --------------------------------------------------------- living room */
  // rug
  B.plane(3.4, 2.6, MAT.carpet, 2.5, 0.012, 2.3, -Math.PI / 2);
  // sofa against south wall
  sofa(B, 2.4, 0.05, 0.62, 0);
  // armchair east
  armchair(B, 4.05, 0.05, 2.5, -Math.PI / 2);
  // coffee table
  coffeeTable(B, 2.35, 0.0, 2.55);
  // sideboard north-east
  sideboard(B, 4.05, 0.05, 0.55, 0);
  // TV on stand
  tvSet(B, 1.35, 0.05, 0.55, 0);
  // floor lamp (torch) near armchair
  I.lights.livingLamp = floorLamp(B, 4.55, 0.0, 3.65);
  // wall clock
  wallClock(B, 0.14, 2.15, 2.1, Math.PI / 2);
  // framed photo on wall
  B.box(0.42, 0.32, 0.03, MAT.photo, 0.14, 1.62, 3.4, Math.PI / 2);
  B.box(0.48, 0.38, 0.02, MAT.woodDark, 0.13, 1.62, 3.4, Math.PI / 2);
  // books on shelf
  booksRow(B, 3.0, 0.92, 0.42, 0);
  // plant
  deadPlant(B, 4.7, 0.0, 0.6);
  // curtains handled in windowUnit

  /* ---------------------------------------------------------------- hall */
  B.plane(0.85, 5.4, MAT.runnner, 1.0, 0.012, 8.6, -Math.PI / 2);
  // coat rack
  coatRack(B, 0.25, 0.0, 12.6);
  // mirror in hall (reflector created later)
  B.box(0.7, 1.34, 0.03, MAT.woodDark, 1.72, 1.7, 13.19, Math.PI);
  const hmProxy = new THREE.Mesh(new THREE.BoxGeometry(0.66, 1.3, 0.06), new THREE.MeshBasicMaterial({ visible: false }));
  hmProxy.position.set(1.72, 1.7, 13.16); B.add(hmProxy);
  B.interact(hmProxy, { kind: 'mirror_hall', label: 'Посмотреть в зеркало' });
  I.props.hallMirror = hmProxy;
  // console table with phone
  consoleTable(B, 1.7, 0.0, 11.9);
  wallPhone(B, 1.94, 1.45, 11.9);
  // entrance rug
  B.plane(0.9, 0.6, MAT.runnner, 0.9, 0.014, 13.1, -Math.PI / 2);
  // ceiling lamp
  I.lights.hallLamp = ceilingLamp(B, 1.0, 6.1);
  // second small lamp near entrance (dim)
  I.lights.hallLamp2 = ceilingLamp(B, 1.0, 12.4, 0.55, false);
  // light switch
  switchPlate(B, 2 - 0.01, 1.3, 11.6, -Math.PI / 2);
  // photos
  B.box(0.3, 0.24, 0.02, MAT.photo, 0.11, 1.62, 8.9, Math.PI / 2);
  B.box(0.34, 0.28, 0.02, MAT.woodDark, 0.10, 1.62, 8.9, Math.PI / 2);

  /* -------------------------------------------------------------- kitchen */
  kitchen(B, I);
  /* -------------------------------------------------------------- bedroom */
  bedroom(B, I);
  /* --------------------------------------------------------------- bath */
  bath(B, I);
  /* ------------------------------------------------------------ storage */
  storage(B, I);

  /* ------------------------------------------------------------ stairwell */
  stairwell(B, I);

  /* -------------------------------------------------------- door gap light */
  // warm strip under entrance door + feet
  const gapMat = new THREE.MeshBasicMaterial({ color: 0xffb877, transparent: true, opacity: 0.0, blending: THREE.AdditiveBlending, depthWrite: false });
  const gap = new THREE.Mesh(new THREE.PlaneGeometry(0.88, 0.055), gapMat);
  gap.rotation.x = -Math.PI / 2; gap.position.set(0.9, 0.02, 13.44);
  B.add(gap);
  const gapGlow = new THREE.PointLight(0xffb070, 0, 2.2, 2);
  gapGlow.position.set(0.9, 0.12, 13.3);
  B.add(gapGlow);
  I.props.doorGap = { mesh: gap, mat: gapMat, light: gapGlow };

  // feet under the door (two dark ellipsoids, hidden)
  const feetMat = new THREE.MeshStandardMaterial({ color: 0x08090a, roughness: 0.9 });
  const feet = new THREE.Group();
  for (const dx of [-0.12, 0.12]) {
    const f = new THREE.Mesh(new THREE.SphereGeometry(0.085, 12, 8), feetMat);
    f.scale.set(1, 0.65, 1.9); f.position.set(0.9 + dx, -0.16, 13.70);
    feet.add(f);
  }
  feet.visible = false;
  B.add(feet);
  I.props.feet = feet;

  /* --------------------------------------------------------------- lights */
  // ambient very low, hemisphere
  scene.add(new THREE.HemisphereLight(0x7b8a9c, 0x3a2e20, 0.85));
  // moonlight through living window
  const moon = new THREE.DirectionalLight(0x9db4d0, 0.7);
  moon.position.set(-6, 4.2, 1.6);
  moon.target.position.set(2.5, 1, 2.0);
  moon.castShadow = true;
  moon.shadow.mapSize.set(1024, 1024);
  moon.shadow.camera.left = -8; moon.shadow.camera.right = 8;
  moon.shadow.camera.top = 8; moon.shadow.camera.bottom = -8;
  moon.shadow.camera.near = 0.5; moon.shadow.camera.far = 30;
  moon.shadow.bias = -0.001; moon.shadow.normalBias = 0.03;
  scene.add(moon); scene.add(moon.target);
  I.lights.moon = moon;

  // soft bounce fill (stands in for Lumen GI in this slice)
  const fillHall = new THREE.PointLight(0xd3c3a6, 2.4, 13.0, 1.8);
  B.add(fillHall); fillHall.position.set(1.0, 1.9, 7.2);
  const fillBed = new THREE.PointLight(0xcfbd9f, 2.0, 10.0, 1.8);
  B.add(fillBed); fillBed.position.set(4.2, 1.9, 11.6);
  const fillKitchen = new THREE.PointLight(0xc9b79b, 1.8, 9.0, 1.8);
  B.add(fillKitchen); fillKitchen.position.set(4.0, 1.9, 7.3);
  const fillLiving = new THREE.PointLight(0xd8c4a2, 1.6, 10.0, 1.8);
  B.add(fillLiving); fillLiving.position.set(2.4, 1.9, 2.6);
  I.lights.fills = [fillHall, fillBed, fillKitchen, fillLiving];

  /* ------------------------------------------------------------ dust motes */
  const dust = makeDust(scene, 260);
  I.props.dust = dust;

  /* ------------------------------------------------------------- markers */
  I.markers.bedroomMirror = new THREE.Vector3(6.11, 1.55, 11.5);
  I.markers.peephole = new THREE.Vector3(0.9, 1.55, 13.32);
  I.markers.bed = new THREE.Vector3(3.05, 0.6, 11.05);

  I.builder = B;
  return I;
}

/* ------------------------------------------------------------------ pieces */
function windowUnit(B, x, z1, z2, { w = 0.05, sill = 0.9, top = 2.35, dir = 'x', face = 1, curtains = false, lace = false, mat } = {}) {
  // place everything on the interior face of the wall so nothing is buried inside it
  if (dir === 'x') {
    const zc = (z1 + z2) / 2;
    const len = Math.abs(z2 - z1);
    const fx = x + face * 0.10;
    const out = new THREE.Mesh(new THREE.PlaneGeometry(len + 1.4, 2.4), new THREE.MeshBasicMaterial({ color: 0x070b10 }));
    out.position.set(x + face * 0.085, 1.5, zc);
    out.rotation.y = face > 0 ? -Math.PI / 2 : Math.PI / 2;
    B.add(out);
    // frame (four bars)
    B.box(0.08, 0.09, len, MAT.plasticWhite, fx, top, zc, 0, false, true);
    B.box(0.08, 0.10, len, MAT.plasticWhite, fx, sill, zc, 0, false, true);
    B.box(0.08, top - sill, 0.08, MAT.plasticWhite, fx, (top + sill) / 2, z1 + 0.04, 0, false, true);
    B.box(0.08, top - sill, 0.08, MAT.plasticWhite, fx, (top + sill) / 2, z2 - 0.04, 0, false, true);
    B.box(0.08, top - sill, 0.06, MAT.plasticWhite, fx, (top + sill) / 2, zc, 0, false, true);
    // glass
    B.box(0.015, top - sill - 0.1, len - 0.12, MAT.windowGlass, fx + face * 0.005, (top + sill) / 2, zc, 0, false, false);
    // sill board
    B.box(0.28, 0.05, len + 0.22, MAT.woodLight, x + face * 0.14, sill - 0.03, zc, 0, false, true);
    // radiator
    B.box(0.12, 0.5, len * 0.78, MAT.steel, x + face * 0.2, 0.42, zc);
    if (curtains) {
      const c1 = B.box(0.05, 1.95, 0.5, MAT.curtain, x + face * 0.24, 1.5, z1 + 0.3, 0, true, true);
      const c2 = B.box(0.05, 1.95, 0.5, MAT.curtain, x + face * 0.24, 1.5, z2 - 0.3, 0, true, true);
      B.box(0.03, 0.03, len + 0.3, MAT.metal, x + face * 0.24, 2.52, zc);
    }
    if (lace) {
      const laceMat = new THREE.MeshStandardMaterial({ color: 0x9c9585, roughness: 1, transparent: true, opacity: 0.40, side: THREE.DoubleSide, depthWrite: false });
      const n = Math.max(3, Math.round(len / 0.34));
      for (let i = 0; i < n; i++) B.box(0.015, top - sill - 0.2, len / n - 0.03, laceMat, x + face * 0.07, (top + sill) / 2, z1 + 0.16 + i * (len / n), 0, false, false);
      // night sky glow behind the lace
      const sky = new THREE.Mesh(new THREE.PlaneGeometry(len - 0.1, top - sill - 0.1), new THREE.MeshBasicMaterial({ color: 0x101a24 }));
      sky.position.set(x + face * 0.02, (top + sill) / 2, zc);
      sky.rotation.y = face > 0 ? Math.PI / 2 : -Math.PI / 2;
      B.add(sky);
    }
  } else {
    // window in a wall perpendicular to x (bedroom north wall). z1 = wall z, z2 = width
    const wz = z1, len = z2, xc = x;
    const fz = wz + face * 0.10;
    const out = new THREE.Mesh(new THREE.PlaneGeometry(len + 1.4, 2.4), new THREE.MeshBasicMaterial({ color: 0x070b10 }));
    out.position.set(xc, 1.5, wz + face * 0.085);
    out.rotation.y = face > 0 ? Math.PI : 0;
    B.add(out);
    B.box(len, 0.09, 0.08, MAT.plasticWhite, xc, top, fz, 0, false, true);
    B.box(len, 0.10, 0.08, MAT.plasticWhite, xc, sill, fz, 0, false, true);
    B.box(0.08, top - sill, 0.08, MAT.plasticWhite, xc - len / 2 + 0.04, (top + sill) / 2, fz, 0, false, true);
    B.box(0.08, top - sill, 0.08, MAT.plasticWhite, xc + len / 2 - 0.04, (top + sill) / 2, fz, 0, false, true);
    B.box(0.06, top - sill, 0.08, MAT.plasticWhite, xc, (top + sill) / 2, fz, 0, false, true);
    B.box(len - 0.12, top - sill - 0.1, 0.015, MAT.windowGlass, xc, (top + sill) / 2, fz + face * 0.005, 0, false, false);
    B.box(len + 0.22, 0.05, 0.28, MAT.woodLight, xc, sill - 0.03, wz + face * 0.14, 0, false, true);
    B.box(len * 0.78, 0.5, 0.12, MAT.steel, xc, 0.42, wz + face * 0.2);
    const laceMat = new THREE.MeshStandardMaterial({ color: 0x9c9585, roughness: 1, transparent: true, opacity: 0.42, side: THREE.DoubleSide, depthWrite: false });
    const n = Math.max(4, Math.round(len / 0.34));
    for (let i = 0; i < n; i++) B.box(len / n - 0.03, top - sill - 0.2, 0.015, laceMat, xc - len / 2 + 0.16 + i * (len / n), (top + sill) / 2, wz + face * 0.07, 0, false, false);
    const sky = new THREE.Mesh(new THREE.PlaneGeometry(len - 0.1, top - sill - 0.1), new THREE.MeshBasicMaterial({ color: 0x101a24 }));
    sky.position.set(xc, (top + sill) / 2, wz + face * 0.02);
    sky.rotation.y = face > 0 ? Math.PI : 0;
    B.add(sky);
  }
  return { x, z1, z2 };
}

function doorLeaf(B, x, z, w, h, axis, mat, openAngle = 0, t = 0.06, steel = false) {
  const g = new THREE.Group();
  const leaf = new THREE.Mesh(new THREE.BoxGeometry(axis === 'x' ? w : t, h, axis === 'x' ? t : w), mat);
  leaf.position.y = h / 2;
  leaf.castShadow = true; leaf.receiveShadow = true;
  g.add(leaf);
  // handle
  const handleMat = steel ? MAT.steel : MAT.brass;
  const h1 = new THREE.Mesh(new THREE.SphereGeometry(0.035, 10, 8), handleMat);
  const hz = axis === 'x' ? w * 0.38 : 0.05;
  h1.position.set(axis === 'x' ? w * 0.38 : 0.06, 1.05, axis === 'x' ? 0.05 : w * 0.38);
  g.add(h1);
  if (axis === 'x') g.position.set(x + w / 2, 0, z);
  else g.position.set(x, 0, z + w / 2);
  g.rotation.y = openAngle;
  // rotation about edge
  if (axis === 'x') {
    const hgroup = new THREE.Group(); hgroup.position.set(x, 0, z);
    leaf.position.x = w / 2; h1.position.x = w * 0.38;
    hgroup.add(leaf); hgroup.add(h1); hgroup.rotation.y = openAngle;
    B.add(hgroup);
    return hgroup;
  } else {
    const hgroup = new THREE.Group(); hgroup.position.set(x, 0, z);
    leaf.position.z = w / 2; h1.position.z = w * 0.38;
    hgroup.add(leaf); hgroup.add(h1); hgroup.rotation.y = openAngle;
    B.add(hgroup);
    return hgroup;
  }
}

function frame(B, x, z, w, h, axis) {
  const t = 0.09, col = MAT.plasticCream;
  if (axis === 'x') {
    B.box(w + 0.2, t, 0.2, col, x + w / 2, h, z, 0, false, true);
    B.box(t, h, 0.2, col, x - 0.04, h / 2, z, 0, false, true);
    B.box(t, h, 0.2, col, x + w + 0.04, h / 2, z, 0, false, true);
  } else {
    B.box(0.2, t, w + 0.2, col, x, h, z + w / 2, 0, false, true);
    B.box(0.2, h, t, col, x, h / 2, z - 0.04, 0, false, true);
    B.box(0.2, h, t, col, x, h / 2, z + w + 0.04, 0, false, true);
  }
}

function sofa(B, x, y, z, ry) {
  const g = new THREE.Group();
  const base = B.box(1.95, 0.34, 0.82, MAT.fabricGrey, 0, 0.42, 0, 0, true, true);
  const back = B.box(1.95, 0.72, 0.2, MAT.fabricGrey, 0, 0.86, -0.31, 0, true, true);
  const a1 = B.box(0.18, 0.55, 0.82, MAT.fabricGrey, -0.97, 0.62, 0, 0, true, true);
  const a2 = B.box(0.18, 0.55, 0.82, MAT.fabricGrey, 0.97, 0.62, 0, 0, true, true);
  const c1 = B.box(0.62, 0.14, 0.5, MAT.fabricRed, -0.5, 0.63, 0.1, 0.04, true, true);
  const c2 = B.box(0.62, 0.14, 0.5, MAT.fabricRed, 0.5, 0.63, 0.1, -0.03, true, true);
  const legt = MAT.woodDark;
  for (const dx of [-0.9, 0.9]) for (const dz of [-0.3, 0.3]) {
    const l = new THREE.Mesh(new THREE.CylinderGeometry(0.03, 0.025, 0.25, 6), legt);
    l.position.set(dx, 0.13, dz); l.castShadow = false; g.add(l);
  }
  g.add(base, back, a1, a2, c1, c2);
  g.position.set(x, y, z); g.rotation.y = ry;
  B.add(g);
  B.collider(x, 0.4, z, 2.1, 0.8, 0.95);
  // blanket
  const bl = new THREE.Mesh(new THREE.BoxGeometry(0.7, 0.05, 0.8), MAT.fabricGreen);
  bl.position.set(0.75, 0.62, 0.02); g.add(bl);
  return g;
}

function armchair(B, x, y, z, ry) {
  const g = new THREE.Group();
  const seat = B.box(0.72, 0.3, 0.7, MAT.fabricGreen, 0, 0.42, 0);
  const back = B.box(0.72, 0.75, 0.16, MAT.fabricGreen, 0, 0.78, -0.3);
  const a1 = B.box(0.14, 0.36, 0.7, MAT.fabricGreen, -0.4, 0.6, 0);
  const a2 = B.box(0.14, 0.36, 0.7, MAT.fabricGreen, 0.4, 0.6, 0);
  g.add(seat, back, a1, a2);
  for (const dx of [-0.28, 0.28]) for (const dz of [-0.26, 0.26]) {
    const l = new THREE.Mesh(new THREE.CylinderGeometry(0.028, 0.022, 0.24, 6), MAT.woodDark);
    l.position.set(dx, 0.12, dz); l.castShadow = false; g.add(l);
  }
  g.position.set(x, y, z); g.rotation.y = ry;
  B.add(g);
  B.collider(x, 0.5, z, 0.9, 1.0, 0.9);
  return g;
}

function coffeeTable(B, x, y, z) {
  B.box(1.0, 0.06, 0.6, MAT.woodDark, x, 0.46, z, 0.02);
  for (const dx of [-0.42, 0.42]) for (const dz of [-0.24, 0.24]) B.box(0.05, 0.44, 0.05, MAT.woodDark, x + dx, 0.22, z + dz);
  // newspaper + cup
  B.box(0.3, 0.01, 0.22, MAT.paper, x - 0.16, 0.5, z + 0.05, 0.3, false, true);
  const cup = B.cyl(0.035, 0.03, 0.08, MAT.enamel, x + 0.25, 0.53, z - 0.12);
  cup.castShadow = false;
  // saucer
  B.cyl(0.06, 0.06, 0.01, MAT.enamel, x + 0.25, 0.49, z - 0.12);
  B.collider(x, 0.4, z, 1.05, 0.8, 0.65);
}

function sideboard(B, x, y, z, ry) {
  const g = new THREE.Group();
  const body = B.box(1.3, 0.8, 0.44, MAT.woodLight, 0, 0.5, 0);
  const top = B.box(1.36, 0.05, 0.48, MAT.woodDark, 0, 0.92, 0);
  g.add(body, top);
  // glass doors
  for (const dx of [-0.32, 0.32]) { const gl = B.box(0.55, 0.5, 0.02, MAT.glass, dx, 0.62, 0.23); g.add(gl); }
  // crystal behind
  for (let i = 0; i < 5; i++) {
    const gl = new THREE.Mesh(new THREE.CylinderGeometry(0.03, 0.04, 0.14, 8), MAT.glass);
    gl.position.set(-0.6 + i * 0.12, 0.64, 0.1); g.add(gl);
  }
  // legs
  for (const dx of [-0.58, 0.58]) for (const dz of [-0.16, 0.16]) {
    const l = new THREE.Mesh(new THREE.CylinderGeometry(0.025, 0.02, 0.12, 6), MAT.woodDark);
    l.position.set(dx, 0.06, dz); g.add(l);
  }
  g.position.set(x, y, z); g.rotation.y = ry;
  B.add(g);
  B.collider(x, 0.5, z, 1.4, 1.0, 0.5);
  // vase + clock on top
  B.cyl(0.06, 0.04, 0.22, MAT.glass, x - 0.4, 1.06, z);
  return g;
}

function tvSet(B, x, y, z, ry) {
  const g = new THREE.Group();
  // stand
  const stand = B.box(0.9, 0.5, 0.42, MAT.woodDark, 0, 0.25, 0);
  g.add(stand);
  // CRT body
  const body = B.box(0.72, 0.56, 0.44, MAT.plasticBakelite, 0, 0.78, 0);
  const screen = B.box(0.56, 0.42, 0.02, MAT.tvScreen, 0, 0.8, 0.23);
  const knobs = B.cyl(0.02, 0.02, 0.03, MAT.steel, 0.28, 0.92, 0.24);
  g.add(body, screen);
  knobs.rotation.x = Math.PI / 2; g.add(knobs);
  // rabbit ears
  const earMat = MAT.steel;
  for (const s of [-1, 1]) {
    const ear = new THREE.Mesh(new THREE.CylinderGeometry(0.008, 0.008, 0.7, 6), earMat);
    ear.position.set(0, 1.3, 0.05); ear.rotation.z = s * 0.5; ear.rotation.x = s * 0.1;
    g.add(ear);
  }
  g.position.set(x, y, z); g.rotation.y = ry;
  B.add(g);
  B.collider(x, 0.4, z, 0.95, 0.9, 0.5);
  // weak screen light
  const sl = new THREE.PointLight(0x5588bb, 0.5, 3.6, 2);
  sl.position.set(x, 1.0, z + 0.4);
  B.add(sl);
  tvSet.light = sl;
  return g;
}

function floorLamp(B, x, y, z) {
  const g = new THREE.Group();
  const base = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.18, 0.04, 16), MAT.woodDark);
  base.position.y = 0.02; g.add(base);
  const pole = new THREE.Mesh(new THREE.CylinderGeometry(0.018, 0.018, 1.32, 8), MAT.brass);
  pole.position.y = 0.68; g.add(pole);
  const shade = new THREE.Mesh(new THREE.CylinderGeometry(0.2, 0.28, 0.3, 16, 1, true), MAT.lampShade);
  shade.position.y = 1.42; shade.castShadow = false; g.add(shade);
  const bulb = new THREE.Mesh(new THREE.SphereGeometry(0.05, 10, 8), MAT.bulb);
  bulb.position.y = 1.34; g.add(bulb);
  g.position.set(x, y, z);
  B.add(g);
  const light = new THREE.PointLight(0xffcf9f, 6.4, 8.0, 1.7);
  light.position.set(x, 1.38, z);
  B.light(light, x, 1.38, z, { shadow: true, mapSize: 512, near: 0.1, far: 8 });
  B.collider(x, 0.7, z, 0.5, 1.4, 0.5);
  return light;
}

function wallClock(B, x, y, z, ry) {
  const g = new THREE.Group();
  const rim = new THREE.Mesh(new THREE.CylinderGeometry(0.2, 0.2, 0.05, 24), MAT.woodDark);
  rim.rotation.x = Math.PI / 2; g.add(rim);
  const face = new THREE.Mesh(new THREE.CircleGeometry(0.17, 24), MAT.clockFace);
  face.position.z = 0.028; g.add(face);
  // hands
  const hh = B.box(0.012, 0.1, 0.008, MAT.blackMatte, 0, 0.045, 0.035);
  const mh = B.box(0.009, 0.13, 0.008, MAT.blackMatte, 0, 0.06, 0.035);
  g.add(hh, mh);
  hh.rotation.z = -1.2; mh.rotation.z = 0.4;
  g.add(hh); g.add(mh);
  g.position.set(x, y, z); g.rotation.y = ry;
  B.add(g);
  B.interact(rim, { kind: 'clock', label: 'Посмотреть на часы' });
  wallClock.hands = { h: hh, m: mh };
  return g;
}

function booksRow(B, x, y, z, ry) {
  for (let i = 0; i < 7; i++) {
    const h = 0.16 + (i % 3) * 0.03;
    const b = B.box(0.03, h, 0.14, i % 2 ? MAT.fabricRed : MAT.fabricGreen, x + i * 0.035, y + h / 2, z);
  }
}

function deadPlant(B, x, y, z) {
  const pot = B.cyl(0.11, 0.08, 0.16, MAT.wood, x, 0.08, z);
  const stem = B.cyl(0.008, 0.008, 0.55, MAT.wood, x, 0.4, z);
  for (let i = 0; i < 4; i++) {
    const l = B.box(0.03, 0.22, 0.09, MAT.fabricGreen, x + (i % 2 ? 0.06 : -0.06), 0.5 + i * 0.05, z + (i % 2 ? 0.03 : -0.03));
    l.rotation.z = (i % 2 ? 1 : -1) * 0.6;
  }
}

function coatRack(B, x, y, z) {
  const g = new THREE.Group();
  const pole = new THREE.Mesh(new THREE.CylinderGeometry(0.025, 0.03, 1.75, 8), MAT.woodDark);
  pole.position.y = 0.875; g.add(pole);
  for (let i = 0; i < 4; i++) {
    const a = i * Math.PI / 2;
    const hook = new THREE.Mesh(new THREE.CylinderGeometry(0.012, 0.012, 0.18, 6), MAT.brass);
    hook.position.set(Math.cos(a) * 0.08, 1.7, Math.sin(a) * 0.08);
    hook.rotation.z = Math.cos(a) * 0.9; hook.rotation.x = Math.sin(a) * 0.9;
    g.add(hook);
  }
  // coats
  const c1 = B.box(0.34, 0.9, 0.2, MAT.fabricGrey, 0.16, 1.2, 0.02, 0.2);
  const c2 = B.box(0.3, 0.75, 0.18, MAT.fabricGreen, -0.14, 1.25, 0.05, -0.3);
  g.add(c1, c2);
  g.position.set(x, y, z); g.rotation.y = 0.5;
  B.add(g);
  B.collider(x, 0.9, z, 0.5, 1.8, 0.5);
}

function mirrorFrame(B, x, y, z, ry, w, h) {
  const g = new THREE.Group();
  const frame = B.box(w + 0.1, h + 0.1, 0.04, MAT.woodDark, 0, 0, 0);
  g.add(frame);
  g.position.set(x, y, z); g.rotation.y = ry;
  B.add(g);
  return g;
}

function consoleTable(B, x, y, z) {
  B.box(0.42, 0.04, 0.9, MAT.woodDark, x, 0.78, z);
  for (const dz of [-0.38, 0.38]) for (const dx of [-0.16, 0.16]) B.box(0.03, 0.76, 0.03, MAT.woodDark, x + dx, 0.38, z + dz);
  B.collider(x, 0.4, z, 0.5, 0.85, 1.0);
}

function wallPhone(B, x, y, z) {
  const body = B.box(0.12, 0.24, 0.2, MAT.plasticCream, x, y, z);
  const handset = B.box(0.07, 0.06, 0.24, MAT.plasticCream, x - 0.07, y, z);
  B.add(handset);
  // cord
  const cord = new THREE.Mesh(new THREE.TorusGeometry(0.05, 0.006, 6, 12, Math.PI * 1.5), MAT.blackMatte);
  cord.position.set(x - 0.08, y - 0.14, z); cord.rotation.y = Math.PI / 2;
  B.add(cord);
}

function switchPlate(B, x, y, z, ry) {
  const p = B.box(0.09, 0.12, 0.02, MAT.switchPlate, x, y, z, ry);
  const k = B.box(0.03, 0.05, 0.02, MAT.plasticCream, x, y, z + (ry ? 0 : 0.02), ry);
  return p;
}

function ceilingLamp(B, x, z, intensityScale = 1, shadow = true) {
  const y = H;
  const cord = new THREE.Mesh(new THREE.CylinderGeometry(0.006, 0.006, 0.32, 6), MAT.blackMatte);
  cord.position.set(x, y - 0.16, z); B.add(cord);
  const shade = new THREE.Mesh(new THREE.CylinderGeometry(0.16, 0.3, 0.22, 20, 1, true), MAT.lampShade2);
  shade.position.set(x, y - 0.42, z); shade.castShadow = false; B.add(shade);
  const glass = new THREE.Mesh(new THREE.SphereGeometry(0.065, 14, 10), MAT.lampGlassCeil);
  glass.position.set(x, y - 0.45, z); B.add(glass);
  const plafond = new THREE.Mesh(new THREE.CylinderGeometry(0.12, 0.14, 0.05, 16), MAT.switchPlate);
  plafond.position.set(x, y - 0.025, z); B.add(plafond);

  const light = new THREE.PointLight(0xffd8b0, 8.0 * intensityScale, 9.5, 1.55);
  B.light(light, x, y - 0.48, z, { shadow, mapSize: 512, near: 0.1, far: 9 });
  return light;
}

function makeDust(scene, count) {
  const geo = new THREE.BufferGeometry();
  const pos = new Float32Array(count * 3);
  const seed = new Float32Array(count);
  for (let i = 0; i < count; i++) {
    pos[i * 3] = -2 + Math.random() * 8;
    pos[i * 3 + 1] = 0.1 + Math.random() * 2.6;
    pos[i * 3 + 2] = Math.random() * 14;
    seed[i] = Math.random() * 6.28;
  }
  geo.setAttribute('position', new THREE.BufferAttribute(pos, 3));
  geo.setAttribute('seed', new THREE.BufferAttribute(seed, 1));
  const mat = new THREE.PointsMaterial({ color: 0xd8c7a8, size: 0.012, transparent: true, opacity: 0.5, depthWrite: false, blending: THREE.AdditiveBlending });
  const pts = new THREE.Points(geo, mat);
  scene.add(pts);
  return pts;
}

/* ------------------------------------------------------------------ rooms */
function kitchen(B, I) {
  // cabinets along east wall (x=6 area is window; use south wall z=4.5 and north z=9.5)
  // lower cabinets along south wall
  const cab = (x, z, w, d, ry = 0) => {
    const body = B.box(w, 0.85, d, MAT.greenPaint, x, 0.44, z, ry, true, true);
    const top = B.box(w + 0.03, 0.05, d + 0.03, MAT.woodLight, x, 0.89, z, ry, false, true);
    for (let i = 0; i < Math.floor(w / 0.45); i++) {
      const hx = x - w / 2 + 0.22 + i * 0.45;
      const hnd = B.box(0.03, 0.02, 0.02, MAT.brass, hx, 0.8, z + d / 2 + 0.01, ry);
    }
    B.collider(x, 0.45, z, w, 0.95, d);
  };
  // lower cabinets along the south wall, starting right of the doorway
  cab(4.25, 4.85, 3.1, 0.55);
  // sink between the cabinets
  B.box(0.5, 0.03, 0.36, MAT.chrome, 3.5, 0.92, 4.9, 0, false, true);
  B.cyl(0.012, 0.012, 0.22, MAT.chrome, 3.5, 1.03, 4.78);
  const tapTop = B.cyl(0.012, 0.012, 0.16, MAT.chrome, 3.5, 1.13, 4.86);
  tapTop.rotation.x = Math.PI / 2.6;
  // gas stove at the end of the run
  B.box(0.55, 0.85, 0.5, MAT.enamel, 5.15, 0.44, 4.92);
  B.box(0.58, 0.04, 0.53, MAT.chrome, 5.15, 0.88, 4.92, 0, false, true);
  for (const dx of [-0.13, 0.13]) for (const dz of [-0.12, 0.12]) {
    B.cyl(0.055, 0.055, 0.015, MAT.blackMatte, 5.15 + dx, 0.9, 4.92 + dz);
    B.cyl(0.02, 0.04, 0.02, MAT.steel, 5.15 + dx, 0.92, 4.92 + dz);
  }
  B.collider(5.15, 0.45, 4.92, 0.6, 0.95, 0.55);
  // fridge in the NE corner
  B.box(0.62, 1.45, 0.6, MAT.enamel, 5.62, 0.73, 9.15);
  B.box(0.64, 0.03, 0.62, MAT.steel, 5.62, 1.46, 9.15, 0, false, true);
  B.box(0.03, 0.3, 0.02, MAT.steel, 5.34, 1.15, 9.44);
  B.collider(5.62, 0.73, 9.15, 0.66, 1.5, 0.64);
  // table
  const TX = 4.35, TZ = 7.3;
  B.box(1.15, 0.05, 0.8, MAT.woodLight, TX, 0.76, TZ);
  for (const dx of [-0.5, 0.5]) for (const dz of [-0.32, 0.32]) B.box(0.05, 0.73, 0.05, MAT.woodDark, TX + dx, 0.37, TZ + dz);
  B.collider(TX, 0.4, TZ, 1.25, 0.8, 0.9);
  // oilcloth
  const oil = new THREE.MeshStandardMaterial({ color: 0xb8a878, roughness: 0.6 });
  B.box(1.2, 0.008, 0.85, oil, TX, 0.79, TZ, 0, false, true);
  // chairs
  const chair = (x, z, ry) => {
    const g = new THREE.Group();
    g.add(B.box(0.4, 0.04, 0.4, MAT.woodLight, 0, 0.45, 0));
    g.add(B.box(0.4, 0.5, 0.04, MAT.woodLight, 0, 0.7, -0.18));
    for (const dx of [-0.17, 0.17]) for (const dz of [-0.17, 0.17]) g.add(B.box(0.04, 0.45, 0.04, MAT.woodDark, dx, 0.22, dz));
    g.position.set(x, 0, z); g.rotation.y = ry; B.add(g);
    B.collider(x, 0.25, z, 0.45, 0.5, 0.45);
  };
  chair(TX, TZ - 0.7, 0); chair(TX, TZ + 0.7, Math.PI);
  // teapot & cups
  const teapot = B.sphere(0.08, MAT.enamel, TX + 0.25, 0.87, TZ - 0.05);
  teapot.scale.set(1, 0.8, 1);
  const spout = B.cyl(0.015, 0.02, 0.1, MAT.enamel, TX + 0.34, 0.9, TZ - 0.05);
  spout.rotation.z = -0.8;
  for (const [dx, dz] of [[-0.3, -0.15], [-0.15, 0.2]]) B.cyl(0.035, 0.028, 0.07, MAT.enamel, TX + dx, 0.82, TZ + dz);
  // wall clock 23:67
  const cg = new THREE.Group();
  const rim = new THREE.Mesh(new THREE.CylinderGeometry(0.17, 0.17, 0.05, 24), MAT.plasticBakelite);
  rim.rotation.x = Math.PI / 2; cg.add(rim);
  const face = new THREE.Mesh(new THREE.CircleGeometry(0.145, 24), MAT.clockFace);
  face.position.z = 0.03; cg.add(face);
  const hh = new THREE.Mesh(new THREE.BoxGeometry(0.012, 0.085, 0.006), MAT.blackMatte);
  hh.geometry.translate(0, 0.04, 0);
  const mh = new THREE.Mesh(new THREE.BoxGeometry(0.009, 0.115, 0.006), MAT.blackMatte);
  mh.geometry.translate(0, 0.05, 0);
  hh.position.z = 0.036; mh.position.z = 0.038;
  cg.add(hh, mh);
  cg.position.set(6 - 0.03, 1.85, 7.9); cg.rotation.y = -Math.PI / 2;
  B.add(cg);
  B.interact(rim, { kind: 'clock_kitchen', label: 'Посмотреть на часы' });
  I.props.clockKitchen = { hands: { h: hh, m: mh }, group: cg };
  // lamp over table
  const cord = new THREE.Mesh(new THREE.CylinderGeometry(0.005, 0.005, 0.5, 6), MAT.blackMatte);
  cord.position.set(TX, H - 0.25, TZ); B.add(cord);
  const shade = new THREE.Mesh(new THREE.CylinderGeometry(0.09, 0.22, 0.17, 18, 1, true), MAT.lampShade2);
  shade.position.set(TX, H - 0.62, TZ); B.add(shade);
  const kl = new THREE.PointLight(0xffd0a4, 3.6, 7.2, 1.5);
  B.light(kl, TX, H - 0.66, TZ, { shadow: false });
  I.lights.kitchen = kl;
  // jars on shelf
  for (let i = 0; i < 4; i++) B.cyl(0.05, 0.05, 0.14, MAT.glass, 2.5 + i * 0.14, 0.98, 4.85);
  // radio
  B.box(0.26, 0.16, 0.14, MAT.plasticBakelite, 5.6, 0.93, 9.15 - 0.0);
  // wallpaper band + tiles above counter
  B.plane(3.4, 0.55, MAT.tileKitchen, 4.0, 1.25, 4.5 + 0.09);
}

function bedroom(B, I) {
  const bx = 3.05, bz = 12.55;      // bed centre, sleeping along x
  // bed frame + mattress (2.0 x 1.5)
  B.box(2.0, 0.32, 1.5, MAT.woodDark, bx, 0.3, bz);
  B.box(1.9, 0.16, 1.45, MAT.whiteCotton, bx, 0.5, bz);
  B.box(1.25, 0.06, 1.42, MAT.fabricRed, bx - 0.18, 0.58, bz);
  B.box(0.56, 0.1, 1.45, MAT.whiteCotton, bx + 0.68, 0.6, bz);
  B.box(0.3, 0.12, 0.5, MAT.whiteCotton, bx + 0.78, 0.62, bz - 0.3, 0.03);
  // headboard on the north wall
  B.box(2.05, 0.72, 0.08, MAT.woodDark, bx, 0.66, 13.44);
  B.collider(bx, 0.45, bz, 2.05, 0.9, 1.5);
  // nightstand + lamp (south end)
  const nx = 2.35, nz = 12.95;
  B.box(0.4, 0.52, 0.4, MAT.woodLight, nx, 0.26, nz);
  B.collider(nx, 0.3, nz, 0.46, 0.6, 0.46);
  B.cyl(0.07, 0.09, 0.04, MAT.brass, nx, 0.55, nz);
  B.cyl(0.012, 0.012, 0.18, MAT.brass, nx, 0.65, nz);
  const nlShade = new THREE.Mesh(new THREE.CylinderGeometry(0.1, 0.14, 0.15, 16, 1, true), MAT.lampShade);
  nlShade.position.set(nx, 0.78, nz); B.add(nlShade);
  const nl = new THREE.PointLight(0xffc9a0, 5.0, 5.0, 1.9);
  B.light(nl, nx, 0.8, nz, { shadow: false });
  I.lights.bedLamp = nl;

  // wardrobe on the south wall
  B.box(1.15, 2.05, 0.55, MAT.woodDark, 5.25, 1.03, 9.8);
  B.collider(5.25, 1.03, 9.8, 1.2, 2.05, 0.6);
  B.box(1.0, 1.65, 0.02, MAT.woodLight, 5.25, 1.1, 10.08);
  // desk under the window
  B.box(1.0, 0.05, 0.5, MAT.woodLight, 4.45, 0.74, 13.2);
  for (const dx of [-0.45, 0.45]) for (const dz of [-0.2, 0.2]) B.box(0.04, 0.72, 0.04, MAT.woodDark, 4.45 + dx, 0.37, 13.2 + dz);
  B.collider(4.45, 0.4, 13.2, 1.1, 0.8, 0.6);
  B.box(0.3, 0.01, 0.22, MAT.paper, 4.25, 0.77, 13.2, 0.2, false, true);
  B.box(0.26, 0.01, 0.2, MAT.paper, 4.65, 0.775, 13.24, -0.15, false, true);
  // red boots on the floor by the bed
  const boot = (x, z) => {
    B.cyl(0.055, 0.05, 0.24, MAT.redBoot, x, 0.12, z);
    B.box(0.1, 0.08, 0.2, MAT.redBoot, x, 0.04, z + 0.06);
  };
  boot(3.6, 11.92); boot(3.82, 11.98);
  B.interact(B.box(0.3, 0.3, 0.4, new THREE.MeshBasicMaterial({ visible: false }), 3.7, 0.15, 11.95), { kind: 'boots', label: 'Красные сапожки' });

  // missing girl poster on the wall right of the door
  const poster = B.plane(0.4, 0.56, MAT.poster, 2.11, 1.55, 12.3, 0, Math.PI / 2);
  B.interact(poster, { kind: 'poster', label: 'Прочитать объявление' });
  const drawing = B.plane(0.42, 0.33, MAT.drawing, 2.11, 1.25, 12.95, 0, Math.PI / 2);
  B.interact(drawing, { kind: 'drawing', label: 'Детский рисунок' });

  // dresser + the ritual mirror on the east wall (clear floor in front: x 4.1..6.1)
  const mx = 6.12, mz = 11.5;
  B.box(1.0, 0.05, 0.42, MAT.woodLight, mx - 0.24, 0.78, mz);
  B.box(0.9, 0.7, 0.36, MAT.woodDark, mx - 0.24, 0.42, mz);
  B.collider(mx - 0.24, 0.4, mz, 1.05, 0.85, 0.45);
  const mf = B.box(0.78, 1.2, 0.05, MAT.woodDark, mx, 1.5, mz, 0);
  I.props.bedMirrorFrame = mf;
  B.interact(mf, { kind: 'mirror_bed', label: 'Посмотреть в зеркало' });

  // night light + backpack + toys
  B.box(0.1, 0.08, 0.04, MAT.plasticCream, 2.11, 0.45, 12.7, Math.PI / 2);
  B.box(0.34, 0.42, 0.18, MAT.fabricRed, 2.6, 0.22, 10.4, 0.3);
  for (let i = 0; i < 3; i++) B.box(0.07, 0.07, 0.07, i % 2 ? MAT.fabricRed : MAT.plasticCream, 2.5 + i * 0.1, 0.04, 13.0 + i * 0.06);
  // ceiling lamp
  I.lights.bedroomCeil = ceilingLamp(B, 4.1, 11.8, 0.7, false);
}

function bath(B, I) {
  // tub along north wall
  const tx = -1.9, tz = 8.6;
  B.box(1.5, 0.55, 0.8, MAT.enamel, tx, 0.28, tz);
  B.box(1.35, 0.4, 0.65, MAT.darkVoid, tx, 0.38, tz);
  B.collider(tx, 0.3, tz, 1.55, 0.6, 0.85);
  // taps
  B.cyl(0.012, 0.012, 0.16, MAT.chrome, tx - 0.2, 0.62, tz - 0.3);
  const sp = B.cyl(0.01, 0.01, 0.12, MAT.chrome, tx - 0.2, 0.68, tz - 0.36);
  sp.rotation.x = 0.9;
  // curtain rail + curtain
  B.box(1.1, 0.02, 0.02, MAT.chrome, tx, 2.0, tz + 0.42);
  const curt = new THREE.MeshStandardMaterial({ color: 0x9aa8a0, roughness: 1, transparent: true, opacity: 0.6, side: THREE.DoubleSide });
  const cc = B.box(0.9, 1.35, 0.02, curt, tx - 0.05, 1.3, tz + 0.42, 0.02, false, true);
  B.interact(cc, { kind: 'curtain', label: 'Отодвинуть занавеску' });
  I.props.bathCurtain = cc;
  // sink + mirror
  B.box(0.46, 0.1, 0.36, MAT.enamel, -0.9, 0.8, 6.35);
  B.cyl(0.06, 0.05, 0.25, MAT.enamel, -0.9, 0.62, 6.35);
  B.collider(-0.9, 0.5, 6.35, 0.5, 0.9, 0.4);
  B.cyl(0.012, 0.012, 0.14, MAT.chrome, -0.9, 0.9, 6.2);
  // flat frame only (the actual reflecting surface is the DelayedMirror plane from story.js)
  B.box(0.56, 0.7, 0.02, MAT.metal, -0.9, 1.5, 6.10);
  const mproxy = new THREE.Mesh(new THREE.BoxGeometry(0.56, 0.7, 0.06), new THREE.MeshBasicMaterial({ visible: false }));
  mproxy.position.set(-0.9, 1.5, 6.14); B.add(mproxy);
  B.interact(mproxy, { kind: 'mirror_bath', label: 'Посмотреть в зеркало' });
  I.props.bathMirror = mproxy;
  // light above mirror
  const bra = B.box(0.34, 0.06, 0.1, MAT.plasticCream, -0.9, 1.88, 6.14);
  const bl = new THREE.PointLight(0xcfdae4, 1.6, 2.8, 2);
  B.light(bl, -0.9, 1.84, 6.2, { shadow: false });
  I.lights.bath = bl;
  // washing machine
  B.box(0.45, 0.6, 0.45, MAT.enamel, -2.25, 0.3, 6.9);
  B.collider(-2.25, 0.3, 6.9, 0.5, 0.6, 0.5);
  // bucket & mop
  B.cyl(0.13, 0.1, 0.24, MAT.steel, -2.35, 0.12, 7.9);
  const mop = B.cyl(0.012, 0.012, 1.1, MAT.woodLight, -2.4, 0.55, 7.7);
  // toothpaste shelf
  B.box(0.3, 0.02, 0.14, MAT.glass, -1.4, 1.05, 6.12);
  B.cyl(0.02, 0.02, 0.1, MAT.plasticWhite, -1.45, 1.12, 6.12);
  // tile band
  B.plane(2.6, 1.1, MAT.tileBath, -1.3, 1.6, 6.02);
  // floor drain
  B.cyl(0.06, 0.06, 0.01, MAT.steel, -1.6, 0.006, 7.6);
}

function storage(B, I) {
  // shelves
  const sh = (x, z, w, d, ry) => {
    B.box(w, 0.04, d, MAT.woodDark, x, 0.5, z, ry);
    B.box(w, 0.04, d, MAT.woodDark, x, 1.0, z, ry);
    B.box(w, 0.04, d, MAT.woodDark, x, 1.5, z, ry);
    for (const dx of [-w / 2 + 0.05, w / 2 - 0.05]) for (const dz of [-d / 2 + 0.05, d / 2 - 0.05])
      B.box(0.05, 1.55, 0.05, MAT.woodDark, x + dx, 0.77, z + dz, ry);
    B.collider(x, 0.8, z, w + 0.1, 1.6, d + 0.1);
  };
  sh(-1.9, 10.2, 1.2, 0.4, 0);
  sh(-1.9, 12.0, 1.2, 0.4, 0);
  // jars on shelves
  for (let i = 0; i < 6; i++) B.cyl(0.06, 0.06, 0.16, MAT.glass, -2.4 + (i % 3) * 0.2, 0.6, 10.1 + Math.floor(i / 3) * 0.12);
  for (let i = 0; i < 5; i++) B.box(0.22, 0.16, 0.14, MAT.paper, -2.35 + (i % 3) * 0.24, 0.6, 11.95 + Math.floor(i / 3) * 0.14);
  // suitcases
  B.box(0.7, 0.26, 0.48, MAT.woodDark, -0.8, 0.13, 12.2, 0.1);
  B.box(0.66, 0.24, 0.44, MAT.fabricGrey, -0.75, 0.4, 12.1, -0.06);
  // baby stroller
  const st = new THREE.Group();
  st.add(B.box(0.42, 0.3, 0.6, MAT.fabricGreen, 0, 0.55, 0));
  for (const [dx, dz] of [[-0.2, -0.28], [0.2, -0.28], [-0.2, 0.26], [0.2, 0.26]]) {
    const w = new THREE.Mesh(new THREE.TorusGeometry(0.11, 0.02, 6, 14), MAT.blackMatte);
    w.position.set(dx, 0.12, dz); w.rotation.y = Math.PI / 2; w.castShadow = false; st.add(w);
  }
  st.add(B.box(0.04, 0.5, 0.04, MAT.blackMatte, 0.24, 0.85, -0.32, 0, true));
  st.position.set(-0.7, 0, 9.9); st.rotation.y = -0.3; B.add(st);
  B.collider(-0.7, 0.5, 9.9, 0.6, 0.9, 0.8);
  // skis
  for (let i = 0; i < 2; i++) B.box(0.05, 1.7, 0.02, MAT.fabricRed, -2.5, 0.85, 11.4 + i * 0.08, 0.05);
  // growth marks on jamb
  const gm = B.plane(0.3, 0.62, MAT.growth, -0.84, 1.1, 12.59, 0, 0);
  B.interact(gm, { kind: 'growth', label: 'Засечки роста' });
  // dark bulb + wire
  const bulb = new THREE.Mesh(new THREE.SphereGeometry(0.035, 10, 8), MAT.bulb);
  bulb.position.set(-0.6, 2.1, 11.0); B.add(bulb);
  const wire = B.cyl(0.004, 0.004, 0.55, MAT.blackMatte, -0.6, 2.42, 11.0);
  const sl = new THREE.PointLight(0xffc48a, 0, 3.6, 2);
  B.light(sl, -0.6, 2.05, 11.0, { shadow: false });
  I.lights.storage = sl;
  I.props.storageBulb = bulb;
  // boxes
  for (let i = 0; i < 3; i++) B.box(0.4, 0.3, 0.34, MAT.paper, -2.2, 0.15 + i * 0.31, 12.35, 0.12 * i);
}

function stairwell(B, I) {
  // landing window with cold night glow
  B.plane(1.2, 1.4, new THREE.MeshBasicMaterial({ color: 0x18242e }), 3.47, 1.6, 15.6, 0, -Math.PI / 2);
  B.box(0.06, 1.5, 1.3, MAT.plasticWhite, 3.47, 1.6, 15.6, 0, false, true);
  B.box(0.05, 0.05, 1.3, MAT.plasticWhite, 3.44, 1.6, 15.6);
  // lamp
  const cord = new THREE.Mesh(new THREE.CylinderGeometry(0.005, 0.005, 0.4, 6), MAT.blackMatte);
  cord.position.set(1.0, 2.6, 15.4); B.add(cord);
  const shade = new THREE.Mesh(new THREE.ConeGeometry(0.2, 0.16, 16, 1, true), MAT.lampShade2);
  shade.position.set(1.0, 2.4, 15.4); B.add(shade);
  const sl = new THREE.PointLight(0xffd9b0, 17.0, 11.0, 1.5);
  B.light(sl, 1.0, 2.15, 15.4, { shadow: true, mapSize: 512, near: 0.1, far: 8 });
  // visible bulb glow so the lamp itself is legible
  const bulbGlow = new THREE.Mesh(new THREE.SphereGeometry(0.07, 12, 10), new THREE.MeshBasicMaterial({ color: 0xffe0b4 }));
  bulbGlow.position.set(1.0, 2.31, 15.4); B.add(bulbGlow);
  I.lights.stair = sl;
  // mailboxes on wall x=-1.48
  for (let r = 0; r < 3; r++) for (let c = 0; c < 5; c++) {
    B.box(0.03, 0.22, 0.24, (r + c) % 2 ? MAT.mailbox : MAT.mailboxDark, -1.45, 0.97 - r * 0.26, 14.4 + c * 0.28);
    B.box(0.01, 0.02, 0.16, MAT.blackMatte, -1.43, 1.02 - r * 0.26, 14.4 + c * 0.28);
    B.box(0.005, 0.04, 0.05, MAT.paper, -1.432, 0.95 - r * 0.26, 14.4 + c * 0.28);
  }
  // neighbour doors
  for (const z of [14.6, 16.4]) {
    B.box(0.06, 2.05, 0.85, z === 14.6 ? MAT.doorNeighbour1 : MAT.doorNeighbour2, -1.47, 0.84, z);
    B.box(0.03, 0.03, 0.03, MAT.brass, -1.42, 0.9, z + 0.3);
    B.box(0.14, 0.08, 0.02, MAT.brass, -1.435, 1.45, z, 0, false, true);
  }
  // railing along the stair opening
  B.box(1.5, 0.06, 0.06, MAT.railWood, 0.1, 0.84, 17.94);
  for (let i = 0; i < 8; i++) {
    B.box(0.025, 1.0, 0.025, MAT.metal, -0.6 + i * 0.2, 0.32, 17.94);
  }
  const winFill = new THREE.PointLight(0xb8d0e4, 6.0, 8.0, 1.6);
  B.add(winFill); winFill.position.set(2.7, 1.7, 15.6);
  // cold moon through the landing window
  const winPane = new THREE.Mesh(new THREE.PlaneGeometry(1.15, 1.3), new THREE.MeshBasicMaterial({ color: 0x2b3d4c }));
  winPane.position.set(3.42, 1.6, 15.6); winPane.rotation.y = -Math.PI / 2; B.add(winPane);
  const midFill = new THREE.PointLight(0xe0cfb0, 3.4, 6.5, 1.8);
  B.add(midFill); midFill.position.set(0.4, 1.7, 14.2);
  // lamp glow reflected off the wall behind the figure (rim), so the silhouette reads at the peephole
  const rimLight = new THREE.PointLight(0xffe0b8, 4.0, 5.0, 1.5);
  B.add(rimLight); rimLight.position.set(1.0, 1.75, 16.15);
  // pram on landing
  const pram = new THREE.Group();
  pram.add(B.box(0.5, 0.42, 0.75, MAT.fabricGrey, 0, 0.55, 0));
  pram.add(B.box(0.5, 0.3, 0.55, MAT.fabricGrey, 0, 0.8, -0.1));
  for (const [dx, dz] of [[-0.24, -0.3], [0.24, -0.3], [-0.24, 0.28], [0.24, 0.28]]) {
    const w = new THREE.Mesh(new THREE.TorusGeometry(0.13, 0.025, 6, 14), MAT.blackMatte);
    w.position.set(dx, 0.14, dz); w.rotation.y = Math.PI / 2; w.castShadow = false; pram.add(w);
  }
  pram.position.set(2.6, 0, 16.6); pram.rotation.y = 0.4; B.add(pram);
  // scattering of paper on floor
  for (let i = 0; i < 4; i++) B.box(0.18, 0.004, 0.24, MAT.paper, 0.6 + Math.random() * 2.2, 0.008, 14.2 + Math.random() * 3.2, Math.random() * 3);
}
