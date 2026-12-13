import * as THREE from 'three';
import * as TEX from './textures.js';

/* ------------------------------------------------------------------ helpers */
export const MAT = {};

export function initMaterials() {
  const std = (o) => new THREE.MeshStandardMaterial(o);

  MAT.wallpaperHall = std({ map: TEX.wallpaper({ base: '#b6a184', dark: '#8a7256', light: '#d3c2a4' }), roughness: 0.93, metalness: 0.0 });
  MAT.wallpaperHall.map.repeat.set(3, 1.6);
  MAT.wallpaperBed = std({ map: TEX.wallpaper({ base: '#b3a08e', dark: '#877468', light: '#cdbcaa', motif: 'damask' }), roughness: 0.93 });
  MAT.wallpaperBed.map.repeat.set(3, 1.5);
  MAT.wallpaperKitchen = std({ map: TEX.wallpaper({ base: '#a9ae95', dark: '#7b8168', light: '#c6cab2' }), roughness: 0.93 });
  MAT.wallpaperKitchen.map.repeat.set(2.5, 1.4);

  MAT.parquet = std({ map: TEX.parquet(), roughness: 0.38, metalness: 0.0 });
  MAT.parquet.map.repeat.set(4, 6);
  MAT.lino = std({ map: TEX.linoleum(), roughness: 0.75 });
  MAT.lino.map.repeat.set(3, 3);
  MAT.tileBath = std({ map: TEX.tile({ base: '#cfd3c8', grout: '#6a6a60', n: 8 }, 5), roughness: 0.35, metalness: 0.02 });
  MAT.tileBath.map.repeat.set(2, 2);
  MAT.tileKitchen = std({ map: TEX.tile({ base: '#d8d2be', grout: '#7a715c', n: 6, seed: 17 }), roughness: 0.5 });
  MAT.tileKitchen.map.repeat.set(2, 1);
  MAT.ceiling = std({ map: TEX.ceilingTex(), roughness: 0.95 });
  MAT.ceiling.map.repeat.set(3, 4);
  MAT.concrete = std({ map: TEX.concrete(), roughness: 0.95 });
  MAT.concrete.map.repeat.set(2, 2);
  MAT.concreteStair = std({ map: TEX.concrete({ base: [96, 96, 90], seed: 9 }), roughness: 0.95 });
  MAT.wood = std({ map: TEX.wood(), roughness: 0.65 });
  MAT.woodLight = std({ map: TEX.wood({ base: [126, 88, 54] }), roughness: 0.6 });
  MAT.woodDark = std({ map: TEX.wood({ base: [52, 34, 20] }), roughness: 0.7 });
  MAT.carpet = std({ map: TEX.carpet(), roughness: 0.95 });
  MAT.runnner = std({ map: TEX.rugRunner(), roughness: 0.95 });
  MAT.fabricRed = std({ map: TEX.fabric({ base: [96, 38, 26] }), roughness: 0.9 });
  MAT.fabricGreen = std({ map: TEX.fabric({ base: [54, 78, 58], seed: 13 }), roughness: 0.9 });
  MAT.fabricGrey = std({ map: TEX.fabric({ base: [82, 80, 74], seed: 15 }), roughness: 0.9 });
  MAT.paper = std({ map: TEX.paper(), roughness: 0.95 });
  MAT.door = std({ map: TEX.doorTex(), roughness: 0.7 });
  MAT.doorEntrance = std({ map: TEX.doorTex([62, 44, 28]), roughness: 0.62 });
  MAT.doorBath = std({ map: TEX.doorTex([176, 168, 142]), roughness: 0.7 });
  MAT.doorNeighbour1 = std({ map: TEX.doorTex([84, 54, 32], 27), roughness: 0.72 });
  MAT.doorNeighbour2 = std({ map: TEX.doorTex([62, 46, 30], 33), roughness: 0.75 });
  MAT.doorEntrance = std({ map: TEX.doorTex([58, 40, 26], 41), roughness: 0.6 });
  MAT.metal = std({ map: TEX.metalTex(), roughness: 0.45, metalness: 0.7 });
  MAT.steel = std({ color: 0x9a9a96, roughness: 0.35, metalness: 0.85 });
  MAT.brass = std({ color: 0xb08a45, roughness: 0.35, metalness: 0.9 });
  MAT.chrome = std({ color: 0xcccccc, roughness: 0.15, metalness: 1.0 });
  MAT.enamel = std({ color: 0xdedad0, roughness: 0.35, metalness: 0.05 });
  MAT.blackMatte = std({ color: 0x141414, roughness: 0.85 });
  MAT.plasticWhite = std({ color: 0xd8d4c8, roughness: 0.5 });
  MAT.plasticCream = std({ color: 0xc9bfa4, roughness: 0.45 });
  MAT.plasticBakelite = std({ color: 0x2a2018, roughness: 0.35 });
  MAT.mirror = new THREE.MeshStandardMaterial({ color: 0xdfe6e8, roughness: 0.04, metalness: 1.0, envMapIntensity: 1.2 });
  MAT.glass = new THREE.MeshPhysicalMaterial({ color: 0x223038, roughness: 0.05, metalness: 0, transmission: 0, transparent: true, opacity: 0.28, ior: 1.5 });
  MAT.windowGlass = std({ color: 0x22323c, roughness: 0.08, metalness: 0.2, transparent: true, opacity: 0.85, emissive: 0x0a141c, emissiveIntensity: 1.0 });
  MAT.lampShade = std({ map: TEX.shadeTex(), roughness: 0.82, emissive: 0xffcfa0, emissiveIntensity: 0.55, side: THREE.DoubleSide });
  MAT.lampShade2 = std({ map: TEX.shadeTex(), roughness: 0.85, emissive: 0xffcf9a, emissiveIntensity: 0.45, side: THREE.DoubleSide });
  MAT.bulb = std({ color: 0xffffff, emissive: 0xffe0b0, emissiveIntensity: 3.0 });
  MAT.tvScreen = std({ color: 0x0a0c0e, emissive: 0x335577, emissiveIntensity: 0.25, roughness: 0.2 });
  MAT.glow = new THREE.MeshBasicMaterial({ color: 0xffcf9a, transparent: true, opacity: 0.85 });
  MAT.poster = std({ map: TEX.poster(), roughness: 0.9 });
  MAT.drawing = std({ map: TEX.childDrawing(), roughness: 0.92 });
  MAT.growth = std({ map: TEX.growthMarks(), roughness: 0.92 });
  MAT.photo = std({ map: TEX.familyPhoto(), roughness: 0.7 });
  MAT.clockFace = std({ map: TEX.clockFace(), roughness: 0.6, emissive: 0x332200, emissiveIntensity: 0.1 });
  MAT.lampGlassCeil = std({ map: TEX.ceilingLampGlass(), emissive: 0xffe3bc, emissiveIntensity: 0.55, roughness: 0.9, side: THREE.DoubleSide });
  MAT.railWood = std({ color: 0x6a4326, roughness: 0.55 });
  MAT.greenPaint = std({ color: 0x4e5c46, roughness: 0.8 });
  MAT.greenPaintDark = std({ color: 0x33402f, roughness: 0.85 });
  MAT.redBoot = std({ color: 0x8a1a14, roughness: 0.45 });
  MAT.whiteCotton = std({ color: 0xd8d2c4, roughness: 1.0 });
  MAT.mailbox = std({ color: 0x5a6a5e, roughness: 0.55, metalness: 0.35 });
  MAT.mailboxDark = std({ color: 0x3a4238, roughness: 0.6, metalness: 0.3 });
  MAT.darkVoid = new THREE.MeshBasicMaterial({ color: 0x050607 });
  MAT.curtain = std({ color: 0xb9ae95, roughness: 0.96, side: THREE.DoubleSide, transparent: true, opacity: 0.92 });
  MAT.oldsnow = std({ color: 0xb8b8b0, roughness: 1.0 });

  // emissive-ish light switch
  MAT.switchPlate = std({ color: 0xd9d2c0, roughness: 0.5 });

  return MAT;
}

/* ------------------------------------------------------------------ builder */
export class Builder {
  constructor(scene) {
    this.scene = scene;
    this.root = new THREE.Group();
    scene.add(this.root);
    this.colliders = [];
    this.interactables = [];
    this.lights = [];
  }
  add(obj) { this.root.add(obj); return obj; }
  box(w, h, d, mat, x, y, z, ry = 0, cast = true, receive = true) {
    const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, d), mat);
    m.position.set(x, y, z); m.rotation.y = ry;
    m.castShadow = cast; m.receiveShadow = receive;
    this.root.add(m);
    return m;
  }
  plane(w, h, mat, x, y, z, rx = 0, ry = 0, rz = 0) {
    const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), mat);
    m.position.set(x, y, z); m.rotation.set(rx, ry, rz);
    m.receiveShadow = true;
    this.root.add(m);
    return m;
  }
  cyl(rt, rb, h, mat, x, y, z, seg = 16) {
    const m = new THREE.Mesh(new THREE.CylinderGeometry(rt, rb, h, seg), mat);
    m.position.set(x, y, z); m.castShadow = true; m.receiveShadow = true;
    this.root.add(m);
    return m;
  }
  sphere(r, mat, x, y, z, seg = 16) {
    const m = new THREE.Mesh(new THREE.SphereGeometry(r, seg, seg / 2), mat);
    m.position.set(x, y, z); m.castShadow = true; m.receiveShadow = true;
    this.root.add(m);
    return m;
  }
  collider(x, y, z, w, h, d, tag = '') {
    const c = { min: new THREE.Vector3(x - w / 2, y - h / 2, z - d / 2), max: new THREE.Vector3(x + w / 2, y + h / 2, z + d / 2), tag };
    this.colliders.push(c);
    return c;
  }
  interact(obj, opts) { obj.userData.interact = opts; this.interactables.push(obj); return obj; }
  light(light, x, y, z, opts = {}) {
    light.position.set(x, y, z);
    light.castShadow = opts.shadow ?? true;
    if (light.shadow && light.castShadow) {
      const s = opts.mapSize ?? 1024;
      light.shadow.mapSize.set(s, s);
      light.shadow.bias = opts.bias ?? -0.0008;
      light.shadow.normalBias = opts.normalBias ?? 0.02;
      if (opts.near) light.shadow.camera.near = opts.near;
      if (opts.far) light.shadow.camera.far = opts.far;
    }
    this.root.add(light);
    this.lights.push(light);
    return light;
  }
}
