// The hardware: switches, their guard, the knob, the lamps, the fasteners. Millimetres, each part stands on z = 0 and
// looks along z at the person.
import * as THREE from '../map/vendor/three/three.module.min.js';
import { dome, bentDial, seenAt } from './glass.js';

const V2 = THREE.Vector2;

// a turned part: its outline from the bottom outside to the top middle. h a hard corner, s a point on a curve, arc a
// round from angle a0 to a1 (0 along the radius, 90 up)
class Outline {
  constructor() {
    this.pts = [];
  }

  h(r, z) {
    this.pts.push(new V2(r, z), new V2(r, z));
    return this;
  }

  s(r, z) {
    this.pts.push(new V2(r, z));
    return this;
  }

  arc(r, z, rad, a0, a1, n = 8) {
    for (let i = 0; i <= n; i++) {
      const a = (a0 + (a1 - a0) * i / n) * Math.PI / 180;
      this.pts.push(new V2(Math.max(0, r + Math.cos(a) * rad), z + Math.sin(a) * rad));
    }
    return this;
  }

  turn(n = 64) {
    return new THREE.LatheGeometry(this.pts, n).rotateX(Math.PI / 2);
  }
}

export const turned = () => new Outline();

export function mesh(geo, mat, casts = true) {
  const m = new THREE.Mesh(geo, mat);
  m.castShadow = casts;
  m.receiveShadow = true;
  return m;
}

function spun() {
  const c = document.createElement('canvas');
  c.width = 1024;
  c.height = 64;
  const g = c.getContext('2d');
  for (let x = 0; x < 1024; x++) {
    const a = x / 1024 * Math.PI * 2;
    const fan = (at, n) => Math.pow(Math.abs(Math.cos(a - at)), n);
    const v = Math.min(255, 255 * (0.30 + 0.66 * fan(FAN, 9) + 0.30 * fan(FAN + 1.15, 40) + 0.16 * fan(FAN - 0.75, 60)));
    g.fillStyle = `rgb(${v},${v},${v * 1.01})`;
    g.fillRect(x, 0, 1, 64);
  }
  for (let y = 0; y < 64; y++) {                       // the tool's fine rings
    g.fillStyle = `rgba(${y * 37 % 5 < 2 ? '0,0,0' : '255,255,255'},${0.03 + (y * 29 % 7) * 0.012})`;
    g.fillRect(0, y, 1024, 1);
  }
  const t = new THREE.CanvasTexture(c);
  t.colorSpace = THREE.SRGBColorSpace;
  t.wrapS = THREE.RepeatWrapping;
  return t;
}
const FAN = 2.36;                   // where the bright fan lies, round from the top

export function materials() {
  const m = {
    chrome: new THREE.MeshStandardMaterial({ color: '#e6e7e8', metalness: 1, roughness: 0.09 }),
    steel: new THREE.MeshStandardMaterial({ color: '#c9ccd0', metalness: 1, roughness: 0.22 }),
    zinc: new THREE.MeshStandardMaterial({ color: '#aeb2b7', metalness: 1, roughness: 0.34 }),
    turned: new THREE.MeshStandardMaterial({ map: spun(), color: '#ffffff', metalness: 1, roughness: 0.32 }),
    bright: new THREE.MeshStandardMaterial({ color: '#e2e4e6', metalness: 1, roughness: 0.06 }),
    dark: new THREE.MeshStandardMaterial({ color: '#0b0c0e', metalness: 0.2, roughness: 0.6 }),
    black: new THREE.MeshStandardMaterial({ color: '#15171a', metalness: 0.35, roughness: 0.42 }),
    knob: new THREE.MeshPhysicalMaterial({ color: '#24272a', metalness: 0, roughness: 0.5, clearcoat: 0.25, clearcoatRoughness: 0.45 }),
    key: new THREE.MeshPhysicalMaterial({ color: '#2b2e32', metalness: 0, roughness: 0.55, clearcoat: 0.2, clearcoatRoughness: 0.5 }),
    line: new THREE.MeshStandardMaterial({ color: '#f2eee2', roughness: 0.6, emissive: '#ffe9c2', emissiveIntensity: 0 }),
    ivory: new THREE.MeshPhysicalMaterial({ color: '#d8ceb2', metalness: 0, roughness: 0.4, clearcoat: 0.6, clearcoatRoughness: 0.2 }),
    red: new THREE.MeshPhysicalMaterial({ color: '#a80d0a', metalness: 0, roughness: 0.38, clearcoat: 0.7, clearcoatRoughness: 0.2, side: THREE.DoubleSide }),
  };
  return m;
}

function hexagon(af, hole) {
  const R = af / Math.sqrt(3);
  const s = new THREE.Shape();
  for (let i = 0; i < 6; i++) {
    const a = (i * 60 + 30) * Math.PI / 180;
    s[i ? 'lineTo' : 'moveTo'](Math.cos(a) * R, Math.sin(a) * R);
  }
  s.closePath();
  const h = new THREE.Path();
  h.absarc(0, 0, hole, 0, Math.PI * 2, true);
  s.holes.push(h);
  return s;
}

// a bat-handle switch: washer, nut, threaded neck, the lever on its ball
export const LED = {
  green: ['#1dff4a', '#d8ffd6'],
  red: ['#ff1d12', '#ffc9b8'],
  white: ['#8fa6c4', '#e6efff'],
};

// ends: the colours of the lamp in the lever's end when it is down and when it is up, or nothing for a plain one
export function toggle(mat, ends) {
  const g = new THREE.Group();
  g.add(mesh(turned().h(9.3, 0).h(9.3, 0.5).h(8.9, 0.9).h(5.9, 0.9).turn(), mat.zinc));
  const nut = new THREE.ExtrudeGeometry(hexagon(13.4, 5.6), { depth: 1.9, bevelEnabled: true, bevelThickness: 0.45, bevelSize: 0.45, bevelSegments: 2, curveSegments: 32 });
  nut.translate(0, 0, 1.35);
  const nutMesh = mesh(nut, mat.steel);
  nutMesh.rotation.z = 0.21;
  g.add(nutMesh);
  const neck = turned();
  for (let z = 0.9; z < 6.4; z += 0.72) {
    neck.h(5.95, z).h(5.45, z + 0.36);
  }
  neck.h(5.95, 6.5).h(5.6, 7).h(4.5, 7).h(4.0, 5.2).h(0, 5.2);
  g.add(mesh(neck.turn(48), mat.steel));
  const lever = new THREE.Group();
  lever.position.z = 4.7;
  lever.add(mesh(turned().arc(0, 0, 3.7, -20, 62, 10).turn(32), mat.steel));
  const bat = turned().s(1.75, 2.4).s(1.72, 4).s(1.86, 7).s(2.2, 11).s(2.6, 14.6).s(2.9, 17);
  if (ends) {
    bat.arc(0, 17.4, 2.95, 4, 38, 6).s(2.12, 19.55).s(1.98, 19.62).h(1.86, 19.4);
  } else {
    bat.arc(0, 17.4, 2.9, 4, 90, 12);
  }
  lever.add(mesh(bat.turn(40), mat.chrome));
  g.add(lever);
  g.userData.lever = lever;
  if (ends) {
    const lens = new THREE.MeshPhysicalMaterial({ color: '#101210', roughness: 0.12, clearcoat: 1, clearcoatRoughness: 0.05, emissive: '#fff', emissiveIntensity: 0 });
    lever.add(mesh(turned().s(1.9, 19.2).s(1.88, 19.7).s(1.66, 20.3).s(1.2, 20.75).s(0.6, 20.98).s(0, 21.05).turn(32), lens, false));
    const heart = glow('#fff', 2.6, 21.1);
    const halo = glow('#fff', 13, 21.2);
    lever.add(heart, halo);
    const spill = glow('#fff', 46, 0.95);
    g.add(spill);
    Object.assign(g.userData, { lens, heart, halo, spill, ends: ends.map((n) => LED[n].map((c) => new THREE.Color(c))) });
  }
  return g;
}

// the lamp in the lever's end: t the lever's place, 0 down to 1 up; it goes out on the way and comes on as it lands
export function ledAt(d, t, night, dim) {
  if (!d.lens) {
    return;
  }
  const [color, hot] = d.ends[t > 0.5 ? 1 : 0];
  const b = Math.min(1, Math.max(0, Math.abs(2 * t - 1) * 1.6 - 0.6)) * dim;
  d.lens.emissive.copy(color);
  d.lens.emissiveIntensity = b * (1.15 - 0.2 * night);
  d.heart.material.color.copy(hot);
  d.heart.material.opacity = b * 0.5;
  d.halo.material.color.copy(color);
  d.halo.material.opacity = b * (0.26 + 0.26 * night);
  d.spill.material.color.copy(color);
  d.spill.material.opacity = b * (0.03 + 0.17 * night);
  d.spill.position.y = (2 * Math.min(1, Math.max(0, t)) - 1) * 9;
}

// a pointer knob: a fluted foot and a bar across it to hold, a white line on the end that points
export function knob(mat, { r = 14.6, flutes = 30 } = {}) {
  const g = new THREE.Group();
  const top = new THREE.Group();
  g.add(top);
  top.add(mesh(turned().h(r + 2.6, 0.5).h(r + 2.6, 1.7).h(r + 1.8, 2.5).h(r - 1, 3).turn(96), mat.knob));
  const s = new THREE.Shape();
  const steps = flutes * 12;
  for (let i = 0; i < steps; i++) {
    const a = i / steps * Math.PI * 2;
    const rr = r - 0.6 - 0.6 * Math.pow(Math.abs(Math.cos(a * flutes / 2)), 4);
    s[i ? 'lineTo' : 'moveTo'](Math.cos(a) * rr, Math.sin(a) * rr);
  }
  s.closePath();
  const foot = new THREE.ExtrudeGeometry(s, { depth: 3.4, bevelEnabled: true, bevelThickness: 0.9, bevelSize: 0.8, bevelSegments: 4 });
  foot.translate(0, 0, 3.2);
  top.add(mesh(foot, mat.knob));
  const bar = new THREE.Shape();
  const w = 4.1;
  const l = r - 0.4;
  bar.moveTo(-w, -l + 3);
  bar.quadraticCurveTo(0, -l - 1.6, w, -l + 3);
  bar.lineTo(w * 0.86, l - 4);
  bar.lineTo(1.5, l);
  bar.lineTo(-1.5, l);
  bar.lineTo(-w * 0.86, l - 4);
  bar.closePath();
  const grip = new THREE.ExtrudeGeometry(bar, { depth: 8.6, bevelEnabled: true, bevelThickness: 1.3, bevelSize: 1.1, bevelOffset: -0.4, bevelSegments: 5, curveSegments: 20 });
  grip.translate(0, 0, 7);
  top.add(mesh(grip, mat.knob));
  const line = new THREE.BoxGeometry(1.35, l * 0.62, 0.3).translate(0, l * 0.62, 16.95);
  top.add(mesh(line, mat.line, false));
  const mark = new THREE.BoxGeometry(1.35, 2.3, 0.4).translate(0, r + 1, 2.9);
  top.add(mesh(mark, mat.line, false));
  g.userData.turn = top;
  return g;
}

const LAMP = {
  red: { off: '#3c0504', on: '#ff1a0c', hot: '#ffb3a0' },
  amber: { off: '#3a1d02', on: '#ff9a10', hot: '#fff0c4' },
  green: { off: '#04260a', on: '#24ff48', hot: '#e4ffdc' },
  blue: { off: '#04133c', on: '#2a7dff', hot: '#d6ecff' },
  white: { off: '#3a3d40', on: '#9fb0c8', hot: '#f4f8ff' },
  yellow: { off: '#3a2f02', on: '#ffce1a', hot: '#fff6c8' },
  cyan: { off: '#04262c', on: '#1fd8ee', hot: '#dcfbff' },
};
export const lampOf = (name) => LAMP[name];

let GLOW = null;
export function glowTexture() {
  if (!GLOW) {
    const c = document.createElement('canvas');
    c.width = c.height = 256;
    const g = c.getContext('2d');
    const d = g.createImageData(256, 256);
    for (let y = 0; y < 256; y++) {
      for (let x = 0; x < 256; x++) {
        const r = Math.min(1, Math.hypot(x - 127.5, y - 127.5) / 127.5);
        const v = Math.pow(1 - r, 2.4) * 255;
        const i = (y * 256 + x) * 4;
        d.data[i] = d.data[i + 1] = d.data[i + 2] = v;
        d.data[i + 3] = 255;
      }
    }
    g.putImageData(d, 0, 0);
    GLOW = new THREE.CanvasTexture(c);
  }
  return GLOW;
}

export function glow(color, size, z) {
  const m = new THREE.Mesh(new THREE.PlaneGeometry(size, size), new THREE.MeshBasicMaterial({
    map: glowTexture(), color, blending: THREE.CustomBlending, blendSrc: THREE.SrcAlphaFactor, blendDst: THREE.OneFactor, blendSrcAlpha: THREE.ZeroFactor, blendDstAlpha: THREE.OneFactor, transparent: true, depthWrite: false, opacity: 0, toneMapped: false }));
  m.position.z = z;
  m.renderOrder = 5;
  return m;
}

// a lamp under cut glass, in a knurled ring one can press
export function jewel(mat, name) {
  const g = new THREE.Group();
  const c = LAMP[name];
  g.add(mesh(turned().h(8.9, 0).h(8.9, 0.9).s(8.75, 1.25).s(8.4, 1.5).h(8.1, 1.55).h(6, 1.55).turn(96), mat.turned));
  const cap = new THREE.Group();
  g.add(cap);
  const teeth = 44;
  const s = new THREE.Shape();
  for (let i = 0; i < teeth * 4; i++) {
    const a = i / (teeth * 4) * Math.PI * 2;
    const rr = [7.05, 7.05, 6.7, 6.7][i % 4];
    s[i ? 'lineTo' : 'moveTo'](Math.cos(a) * rr, Math.sin(a) * rr);
  }
  s.closePath();
  const hole = new THREE.Path();
  hole.absarc(0, 0, 5.7, 0, Math.PI * 2, true);
  s.holes.push(hole);
  const ring = new THREE.ExtrudeGeometry(s, { depth: 4.2, bevelEnabled: true, bevelThickness: 0.4, bevelSize: 0.35, bevelSegments: 2, curveSegments: 40 });
  ring.translate(0, 0, 1.6);
  cap.add(mesh(ring, mat.steel));
  cap.add(mesh(turned().h(6.75, 6.15).s(6.72, 6.5).s(6.5, 6.78).h(6.3, 6.84).h(5.95, 6.84).turn(96), mat.turned));      // the turned face
  cap.add(mesh(turned().h(5.95, 6.84).s(5.8, 6.76).s(5.62, 6.4).s(5.5, 5.9).h(5.42, 5.2).h(5.3, 4.6).turn(96), mat.bright, false));  // the polished throat
  // the glass: facets, each shows the lamp inside at a brightness of its own
  const round = 14;
  const rows = 5;
  const R = 7.6;
  const open = Math.asin(5.45 / R);
  const lens = new THREE.SphereGeometry(R, round, rows, 0, Math.PI * 2, 0, open).toNonIndexed().rotateX(Math.PI / 2);
  lens.computeVertexNormals();
  lens.translate(0, 0, 5 - Math.cos(open) * R);
  const px = document.createElement('canvas');
  px.width = round;
  px.height = rows;
  const p = px.getContext('2d');
  const on = new THREE.Color(c.on);
  const hot = new THREE.Color(c.hot);
  for (let y = 0; y < rows; y++) {
    for (let x = 0; x < round; x++) {
      const dieIt = Math.sin(x * 12.9898 + y * 78.233 + name.length * 3.1) * 43758.5453;
      const die = dieIt - Math.floor(dieIt);
      const near = 1 - y / rows;                       // the middle rows look at the filament
      const k = 0.34 + 0.4 * near + 0.42 * die * (0.5 + near * 0.5);
      const col = on.clone().lerp(hot, Math.max(0, near * 0.95 + die * 0.35 - 0.52)).multiplyScalar(k);
      p.fillStyle = `#${col.getHexString()}`;
      p.fillRect(x, y, 1, 1);
    }
  }
  const map = new THREE.CanvasTexture(px);
  map.colorSpace = THREE.SRGBColorSpace;
  map.magFilter = map.minFilter = THREE.NearestFilter;
  map.generateMipmaps = false;
  const glass = new THREE.MeshPhysicalMaterial({ color: c.off, roughness: 0.06, metalness: 0, clearcoat: 1, clearcoatRoughness: 0.03, emissive: '#ffffff', emissiveMap: map, emissiveIntensity: 0, flatShading: true });
  const eye = mesh(lens, glass, false);
  cap.add(eye);
  const spill = glow(c.on, 68, 0.12);
  const halo = glow(c.on, 37, 9);
  g.add(spill, halo);
  g.userData = { cap, glass, spill, halo };
  return g;
}

export function plate(w, h, r) {
  const s = new THREE.Shape();
  s.absarc(w / 2 - r, h / 2 - r, r, 0, Math.PI / 2, false);
  s.absarc(-w / 2 + r, h / 2 - r, r, Math.PI / 2, Math.PI, false);
  s.absarc(-w / 2 + r, -h / 2 + r, r, Math.PI, Math.PI * 1.5, false);
  s.absarc(w / 2 - r, -h / 2 + r, r, Math.PI * 1.5, Math.PI * 2, false);
  s.closePath();
  return s;
}

// a black frame with a square hole
export function frame(w, h, r, deep) {
  const rim = plate(w - 0.8, h - 0.8, r);
  rim.holes.push(new THREE.Path(plate(w - 2.9, h - 2.9, 0.7).getPoints(8).reverse()));
  return new THREE.ExtrudeGeometry(rim, { depth: deep, bevelEnabled: true, bevelThickness: 0.4, bevelSize: 0.4, bevelSegments: 2 });
}

// a lit legend behind dark glass: nothing to read while it is out
export function caption(mat, lines, name, w, h) {
  const g = new THREE.Group();
  const c = LAMP[name];
  g.add(mesh(frame(w, h, 1.4, 2), mat.black));
  const cap = new THREE.Group();
  g.add(cap);
  const lw = w - 3.9;
  const lh = h - 3.9;
  const face = (lit) => {
    const cv = document.createElement('canvas');
    cv.width = 768;
    cv.height = Math.round(768 * lh / lw);
    const k = cv.getContext('2d');
    k.fillStyle = lit ? '#000' : '#0c0d0f';
    k.fillRect(0, 0, cv.width, cv.height);
    if (lit) {
      const r = k.createRadialGradient(cv.width / 2, cv.height / 2, 10, cv.width / 2, cv.height / 2, cv.width * 0.62);
      const on = new THREE.Color(c.on);
      r.addColorStop(0, `rgba(${on.r * 255 | 0},${on.g * 255 | 0},${on.b * 255 | 0},0.20)`);
      r.addColorStop(1, `rgba(${on.r * 255 | 0},${on.g * 255 | 0},${on.b * 255 | 0},0.05)`);
      k.fillStyle = r;
      k.fillRect(0, 0, cv.width, cv.height);
    }
    k.textAlign = 'center';
    k.textBaseline = 'middle';
    const size = cv.height * 0.4;
    k.font = `600 ${size}px Bahnschrift, "DIN Alternate", Roboto, "Segoe UI", sans-serif`;
    k.letterSpacing = `${size * 0.05}px`;
    lines.forEach((t, i) => {
      const y = cv.height * (0.5 + (i - (lines.length - 1) / 2) * 0.43) + size * 0.04;
      if (lit) {
        k.fillStyle = c.on;
        k.shadowColor = c.on;
        k.shadowBlur = size * 0.35;
        k.fillText(t, cv.width / 2, y);
        k.shadowBlur = 0;
        k.globalAlpha = 0.5;
        k.fillStyle = c.hot;
        k.fillText(t, cv.width / 2, y);
        k.globalAlpha = 1;
      } else {
        k.fillStyle = 'rgba(255,255,255,0.055)';
        k.fillText(t, cv.width / 2, y);
      }
    });
    if (lit) {
      const two = document.createElement('canvas');
      two.width = cv.width;
      two.height = cv.height;
      const t = two.getContext('2d');
      t.fillStyle = 'rgb(138,122,112)';
      t.fillRect(0, 0, two.width, two.height);
      for (const [x, a] of [[0.27, 1], [0.74, 0.9]]) {
        const r = t.createRadialGradient(cv.width * x, cv.height * 0.5, 0, cv.width * x, cv.height * 0.5, cv.width * 0.33);
        r.addColorStop(0, `rgba(255,255,255,${a})`);
        r.addColorStop(1, 'rgba(255,255,255,0)');
        t.fillStyle = r;
        t.fillRect(0, 0, two.width, two.height);
      }
      k.globalCompositeOperation = 'multiply';
      k.drawImage(two, 0, 0);
    }
    const tx = new THREE.CanvasTexture(cv);
    tx.colorSpace = THREE.SRGBColorSpace;
    tx.anisotropy = 8;
    return tx;
  };
  const lensShape = plate(lw - 0.8, lh - 0.8, 0.7);
  const lens = new THREE.ExtrudeGeometry(lensShape, { depth: 1.2, bevelEnabled: true, bevelThickness: 0.4, bevelSize: 0.4, bevelSegments: 2 });
  const at = lens.attributes.position;
  const uv = lens.attributes.uv;
  for (let i = 0; i < at.count; i++) {
    uv.setXY(i, at.getX(i) / lw + 0.5, at.getY(i) / lh + 0.5);
  }
  const glass = new THREE.MeshPhysicalMaterial({ map: face(false), roughness: 0.3, metalness: 0, clearcoat: 0.8, clearcoatRoughness: 0.12, emissive: '#ffffff', emissiveMap: face(true), emissiveIntensity: 0 });
  cap.add(mesh(lens, glass, false));
  cap.position.z = 0.7;
  const spill = glow(c.on, 58, 0.12);
  spill.scale.y = 0.8;
  const halo = glow(c.on, 34, 4);
  halo.scale.y = 0.7;
  g.add(spill, halo);
  g.userData = { cap, glass, spill, halo };
  return g;
}

// a push button: a square key in a black frame, a small window in it with three bars that light while it is the one chosen
export function button(mat, w, h) {
  const g = new THREE.Group();
  g.add(mesh(frame(w, h, 1.3, 1.5), mat.black));
  const cap = new THREE.Group();
  g.add(cap);
  const key = new THREE.ExtrudeGeometry(plate(w - 4.6, h - 4.6, 0.7), { depth: 2.2, bevelEnabled: true, bevelThickness: 0.7, bevelSize: 0.6, bevelSegments: 4, curveSegments: 10 });
  cap.add(mesh(key, mat.key));
  const c = LAMP.green;
  const [ww, wh] = [w - 7.4, 3.8];
  const bars = (lit) => {
    const cv = document.createElement('canvas');
    cv.width = 160;
    cv.height = Math.round(160 * wh / ww);
    const k = cv.getContext('2d');
    k.fillStyle = lit ? '#000' : '#050806';
    k.fillRect(0, 0, cv.width, cv.height);
    for (let i = 0; i < 3; i++) {
      const y = cv.height * (0.2 + 0.3 * i);
      k.fillStyle = lit ? c.on : '#0c2a12';
      k.fillRect(6, y - cv.height * 0.09, cv.width - 12, cv.height * 0.18);
      if (lit) {                                       // hotter in the middle, over the bulb
        const r = k.createLinearGradient(0, 0, cv.width, 0);
        r.addColorStop(0, 'rgba(228,255,220,0)');
        r.addColorStop(0.5, 'rgba(228,255,220,0.75)');
        r.addColorStop(1, 'rgba(228,255,220,0)');
        k.fillStyle = r;
        k.fillRect(6, y - cv.height * 0.09, cv.width - 12, cv.height * 0.18);
      }
    }
    const t = new THREE.CanvasTexture(cv);
    t.colorSpace = THREE.SRGBColorSpace;
    t.anisotropy = 8;
    return t;
  };
  const glass = new THREE.MeshPhysicalMaterial({ map: bars(false), roughness: 0.25, clearcoat: 0.8, clearcoatRoughness: 0.1, emissive: '#ffffff', emissiveMap: bars(true), emissiveIntensity: 0 });
  const window_ = mesh(new THREE.PlaneGeometry(ww, wh), glass, false);
  window_.position.z = 2.93;
  cap.add(window_);
  const spill = glow(c.on, 40, 0.12);
  spill.scale.y = 0.8;
  const halo = glow(c.on, 21, 4);
  halo.scale.y = 0.6;
  g.add(spill, halo);
  g.userData = { cap, glass, spill, halo, rest: 0.5 };
  return g;
}

// a slide for a finger: a ribbed block on two steel rails, a line across it that shows the step
export function slider(mat, travel) {
  const g = new THREE.Group();
  const long = travel + 21;
  const rim = plate(15.6, long + 3, 2.2);
  rim.holes.push(new THREE.Path(plate(12, long - 0.6, 1.2).getPoints(8).reverse()));
  g.add(mesh(new THREE.ExtrudeGeometry(rim, { depth: 1.6, bevelEnabled: true, bevelThickness: 0.5, bevelSize: 0.5, bevelSegments: 3 }), mat.black));
  const floor = mesh(new THREE.PlaneGeometry(12.6, long), new THREE.MeshStandardMaterial({ color: '#030304', roughness: 1 }), false);
  floor.position.z = 0.1;
  g.add(floor);
  for (const x of [-3.7, 3.7]) {
    const rail = mesh(new THREE.CylinderGeometry(0.95, 0.95, long - 0.8, 20), mat.steel);
    rail.position.set(x, 0, 1.2);
    g.add(rail);
  }
  // its side: a dish for the fingertip between ribs, the line in the middle of it
  const s = new THREE.Shape();
  s.moveTo(-7.4, 0);
  s.lineTo(-7, 5.6);
  const ribs = 11;
  for (let i = 0; i < ribs; i++) {
    const y = -6.4 + 12.8 * i / (ribs - 1);
    const z = 6.1 + 1.9 * Math.pow(Math.abs(y) / 6.4, 2);
    if (Math.abs(y) < 0.9) {
      s.lineTo(y - 0.9, z + 0.35);
      s.lineTo(y + 0.9, z + 0.35);
      continue;
    }
    s.lineTo(y - 0.42, z - 0.3);
    s.lineTo(y - 0.26, z + 0.42);
    s.lineTo(y + 0.26, z + 0.42);
    s.lineTo(y + 0.42, z - 0.3);
  }
  s.lineTo(7, 5.6);
  s.lineTo(7.4, 0);
  s.closePath();
  const wide = 17.6;
  const geo = new THREE.ExtrudeGeometry(s, { depth: wide, bevelEnabled: true, bevelThickness: 0.8, bevelSize: 0.35, bevelOffset: -0.2, bevelSegments: 3 });
  geo.applyMatrix4(new THREE.Matrix4().set(0, 0, 1, -wide / 2, 1, 0, 0, 0, 0, 1, 0, 2.2, 0, 0, 0, 1));
  const arm = new THREE.Group();
  arm.add(mesh(geo, mat.knob));
  const line = mesh(new THREE.BoxGeometry(wide - 0.6, 1.15, 0.3), mat.line, false);
  line.position.z = 8.8;
  arm.add(line);
  g.add(arm);
  g.userData.arm = arm;
  return g;
}

// a slotted fastener, turned as somebody left it
export function screw(mat, r, turn) {
  const g = new THREE.Group();
  g.add(mesh(turned().h(r, 0).h(r, 0.35).h(0, 0.35).turn(40), mat.dark, false));
  const half = new THREE.Shape();
  const slot = r * 0.17;
  const a = Math.asin(slot / r);
  half.absarc(0, 0, r - 0.35, a, Math.PI - a, false);
  half.closePath();
  const geo = new THREE.ExtrudeGeometry(half, { depth: 0.8, bevelEnabled: true, bevelThickness: 0.35, bevelSize: 0.3, bevelSegments: 3, curveSegments: 24 });
  for (const f of [0, Math.PI]) {
    const m = mesh(geo, mat.steel);
    m.rotation.z = f;
    m.position.z = 0.2;
    g.add(m);
  }
  g.rotation.z = turn;
  return g;
}

// the needle instrument: a black dial sunk in the plate under glass
export function gauge(mat, r, style) {
  const g = new THREE.Group();
  const deep = -8;
  g.add(mesh(turned().h(r + 5.6, 0).h(r + 5.6, 2.4).s(r + 5, 3.3).s(r + 4, 3.7).s(r + 2.6, 3.5).h(r + 0.4, 1.6).h(r - 0.4, deep).turn(128), mat.black));
  const dial = new THREE.MeshStandardMaterial({ roughness: 0.72, metalness: 0, emissive: '#ffffff', emissiveIntensity: 0 });
  const disc = mesh(bentDial(r), dial, false);
  disc.position.z = deep;
  g.add(disc);
  const needle = new THREE.Group();
  needle.position.z = deep + 2.6;
  const s = new THREE.Shape();
  const bent = (y) => Math.sign(y) * seenAt(Math.abs(y) / r) * r;
  s.moveTo(-1.3, bent(-11));
  s.lineTo(1.3, bent(-11));
  s.lineTo(1.12, 0);
  s.lineTo(1.18, bent(r * 0.52));
  s.lineTo(0.18, bent(r * 0.86));
  s.lineTo(-0.18, bent(r * 0.86));
  s.lineTo(-1.18, bent(r * 0.52));
  s.lineTo(-1.12, 0);
  s.closePath();
  const hand = new THREE.ExtrudeGeometry(s, { depth: 0.35, bevelEnabled: true, bevelThickness: 0.15, bevelSize: 0.12, bevelSegments: 1 });
  const body = new THREE.MeshStandardMaterial({ color: '#f4f1e8', roughness: 0.5, emissive: style.core, emissiveIntensity: 0 });
  needle.add(mesh(hand, body));
  const tail = mesh(new THREE.CircleGeometry(2.6, 32), mat.dark, false);
  tail.position.set(0, bent(-9.6), 0.6);
  needle.add(tail);
  g.add(needle);
  const hub = mesh(turned().h(4.6, 0).h(4.6, 2).s(4.3, 2.6).s(3.6, 3).h(0, 3).turn(48), mat.black);
  hub.position.z = deep + 2.2;
  g.add(hub);
  const glass = dome(r + 0.6, 2.2);
  g.add(glass);
  g.userData = { dial, needle, body, glass: glass.material.uniforms };
  return g;
}
