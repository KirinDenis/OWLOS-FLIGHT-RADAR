// The red cover over a switch that must not be thrown by accident: a painted shell with round shoulders, open under and
// in front, on a spring hinge in a steel bracket. Its origin is the hinge pin, the switch is under it.
import * as THREE from '../map/vendor/three/three.module.min.js';

const V2 = THREE.Vector2;
const V3 = THREE.Vector3;
// its back seen from the left: y up the panel from the pin, z to the person
const BACK = [[3, -0.6], [3.3, 2.4], [2.2, 8], [-0.4, 14.4], [-4.4, 20.2], [-9.6, 23.8], [-16.5, 25], [-23, 24.3], [-27.6, 20.8], [-29.9, 14.6], [-30.8, 8.4], [-32.6, 4], [-35.6, 2.8]];
const HALF = 9.7;                   // half its width
const ROUND = 2.7;                  // the shoulders' radius
const WALL = 1.1;                   // the sheet
const FLOOR = 1.4;                  // how near to the plate the sides come
const ALONG = 64;
const TURN = 8;

function spine() {
  const c = new THREE.CatmullRomCurve3(BACK.map(([y, z]) => new V3(y, z, 0)), false, 'centripetal').getSpacedPoints(ALONG);
  return c.map((p, i) => {
    const a = c[Math.max(0, i - 1)];
    const b = c[Math.min(ALONG, i + 1)];
    const l = Math.hypot(b.x - a.x, b.y - a.y);
    return { y: p.x, z: p.y, ny: (b.y - a.y) / l, nz: -(b.x - a.x) / l };
  });
}

// one skin, `inset` in from the outer one: rows along the back, each across from the left wall's top to the right one's
function skin(line, inset) {
  const half = HALF - inset;
  const rad = ROUND - inset;
  const across = [];
  for (let i = 0; i <= TURN; i++) {
    const a = (1 - i / TURN) * Math.PI / 2;
    across.push([-(half - rad) - rad * Math.sin(a), rad * (1 - Math.cos(a)), -Math.sin(a), Math.cos(a)]);
  }
  for (let i = 0; i <= TURN; i++) {
    const a = i / TURN * Math.PI / 2;
    across.push([half - rad + rad * Math.sin(a), rad * (1 - Math.cos(a)), Math.sin(a), Math.cos(a)]);
  }
  const pos = [];
  const nor = [];
  const uv = [];
  const idx = [];
  const n = across.length;
  const flip = inset > 0 ? -1 : 1;
  line.forEach((p, i) => {
    for (const [x, down, nx, up] of across) {
      const d = down + inset;
      pos.push(x, p.y - p.ny * d, p.z - p.nz * d);
      nor.push(nx * flip, p.ny * up * flip, p.nz * up * flip);
      uv.push(x / (2 * HALF) + 0.5, 1 - i / ALONG);
    }
  });
  for (let i = 0; i < ALONG; i++) {
    for (let k = 0; k < n - 1; k++) {
      const a = i * n + k;
      idx.push(...(inset > 0 ? [a, a + 1, a + n, a + 1, a + n + 1, a + n] : [a, a + n, a + 1, a + 1, a + n, a + n + 1]));
    }
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  g.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
  g.setAttribute('uv', new THREE.Float32BufferAttribute(uv, 2));
  g.setIndex(idx);
  return g;
}

// a side wall: under the shoulder's end, down to the floor
function wall(line, x) {
  const d = ROUND;
  const s = new THREE.Shape();
  const top = line.map((p) => new V2(p.y - p.ny * d, p.z - p.nz * d)).filter((p) => p.y > FLOOR);
  s.moveTo(top[0].x, FLOOR);
  for (const p of top) {
    s.lineTo(p.x, p.y);
  }
  s.lineTo(top[top.length - 1].x, FLOOR);
  s.closePath();
  const g = new THREE.ShapeGeometry(s, 1);
  const at = g.attributes.position;
  const nor = g.attributes.normal;
  const uv = g.attributes.uv;
  for (let i = 0; i < at.count; i++) {
    const [y, z] = [at.getX(i), at.getY(i)];
    at.setXYZ(i, x, y, z);
    nor.setXYZ(i, 1, 0, 0);                            // both sides are drawn, the far one turns it round
    uv.setXY(i, x < 0 ? 0.02 : 0.98, Math.min(1, Math.max(0, 1 + y / 38)));
  }
  return g;
}

// the paint: its colour, rubbed to the metal along the shoulders and where a thumb lifts it, and the word on it
function paint() {
  const w = 512;
  const h = 1536;
  const c = document.createElement('canvas');
  c.width = w;
  c.height = h;
  const g = c.getContext('2d');
  const b = document.createElement('canvas');
  b.width = w;
  b.height = h;
  const k = b.getContext('2d');
  g.fillStyle = '#9c120c';
  g.fillRect(0, 0, w, h);
  k.fillStyle = 'rgb(150,150,150)';
  k.fillRect(0, 0, w, h);
  let s = 7;
  const rnd = () => {
    s = (s * 16807) % 2147483647;
    return s / 2147483647;
  };
  for (let i = 0; i < 9000; i++) {                     // the skin of sprayed paint
    const v = 150 + (rnd() - 0.5) * 34;
    k.fillStyle = `rgba(${v},${v},${v},0.5)`;
    k.beginPath();
    k.arc(rnd() * w, rnd() * h, 2 + rnd() * 4, 0, 7);
    k.fill();
  }
  for (let i = 0; i < 60; i++) {                       // broad, faint unevenness of the colour
    const r = 60 + rnd() * 150;
    const [x, y] = [rnd() * w, rnd() * h];
    const p = g.createRadialGradient(x, y, 0, x, y, r);
    p.addColorStop(0, rnd() < 0.5 ? 'rgba(60,4,2,0.16)' : 'rgba(190,34,20,0.12)');
    p.addColorStop(1, 'rgba(0,0,0,0)');
    g.fillStyle = p;
    g.fillRect(x - r, y - r, 2 * r, 2 * r);
  }
  // three ribs for the thumb, over the edge it is lifted by
  const ribs = [0.70, 0.735, 0.77];
  for (const v of ribs) {
    const y = v * h;
    const r = k.createLinearGradient(0, y - 15, 0, y + 15);
    r.addColorStop(0, 'rgba(255,255,255,0)');
    r.addColorStop(0.5, 'rgba(255,255,255,1)');
    r.addColorStop(1, 'rgba(255,255,255,0)');
    k.fillStyle = r;
    k.fillRect(w * 0.2, y - 15, w * 0.6, 30);
    g.fillStyle = 'rgba(40,2,0,0.45)';
    g.fillRect(w * 0.2, y + 12, w * 0.6, 7);
  }
  // LIFT, and which way
  g.textAlign = k.textAlign = 'center';
  g.textBaseline = k.textBaseline = 'middle';
  g.font = k.font = '600 92px Bahnschrift, "DIN Alternate", Roboto, "Segoe UI", sans-serif';
  k.fillStyle = 'rgb(60,60,60)';
  k.fillText('LIFT', w / 2, h * 0.615);
  g.fillStyle = '#ece6da';
  g.fillText('LIFT', w / 2, h * 0.615);
  for (const [t, color] of [[g, '#ece6da'], [k, 'rgb(60,60,60)']]) {
    t.strokeStyle = color;
    t.lineWidth = 13;
    t.lineJoin = 'miter';
    t.beginPath();
    t.moveTo(w / 2 - 38, h * 0.548);
    t.lineTo(w / 2, h * 0.525);
    t.lineTo(w / 2 + 38, h * 0.548);
    t.stroke();
  }
  // worn: hair lines along the shoulders and the edge, here and there down to the primer and the metal
  g.lineCap = 'round';
  for (let i = 0; i < 520; i++) {
    const low = rnd() < 0.42;
    const side = rnd() < 0.5 ? 0.085 + rnd() * 0.05 : 0.915 - rnd() * 0.05;
    const x = low ? w * (0.16 + rnd() * 0.68) : w * side;
    const y = low ? h * (0.80 + Math.pow(rnd(), 2) * 0.19) : h * (0.28 + rnd() * 0.68);
    const a = low ? (rnd() - 0.5) * 0.7 : Math.PI / 2 + (rnd() - 0.5) * 0.3;
    const l = 4 + rnd() * (low ? 26 : 40);
    const deep = rnd() < 0.2;
    g.strokeStyle = deep ? `rgba(196,186,172,${0.25 + rnd() * 0.4})` : `rgba(214,84,62,${0.12 + rnd() * 0.25})`;
    g.lineWidth = 1 + rnd() * (deep ? 2.2 : 3);
    g.beginPath();
    g.moveTo(x, y);
    g.lineTo(x + Math.cos(a) * l, y + Math.sin(a) * l);
    g.stroke();
  }
  const map = new THREE.CanvasTexture(c);
  map.colorSpace = THREE.SRGBColorSpace;
  const bump = new THREE.CanvasTexture(b);
  map.anisotropy = bump.anisotropy = 8;
  return { map, bump };
}

const part = (geo, mat, x = 0, y = 0, z = 0) => {
  const m = new THREE.Mesh(geo, mat);
  m.position.set(x, y, z);
  m.castShadow = m.receiveShadow = true;
  return m;
};

export function guard(mat, foot) {
  const g = new THREE.Group();
  const line = spine();
  const { map, bump } = paint();
  const red = new THREE.MeshPhysicalMaterial({ map, bumpMap: bump, bumpScale: 1.6, metalness: 0, roughness: 0.5, specularIntensity: 0.55, clearcoat: 0.22, clearcoatRoughness: 0.32 });
  const inside = new THREE.MeshStandardMaterial({ color: '#5c0d09', metalness: 0, roughness: 0.62 });
  const edge = new THREE.MeshStandardMaterial({ color: '#c9553f', metalness: 0.1, roughness: 0.5, side: THREE.DoubleSide });
  const lid = new THREE.Group();
  g.add(lid);
  lid.add(part(skin(line, 0), red), part(skin(line, WALL), inside));
  for (const s of [-1, 1]) {
    const outer = wall(line, s * HALF);
    const inner = wall(line, s * (HALF - WALL));
    const sheet = red.clone();
    sheet.bumpMap = null;
    sheet.side = inside.side = THREE.DoubleSide;
    lid.add(part(outer, sheet), part(inner, inside));
    // the sheet's thickness, seen when the cover stands open
    const low = [line[0].y - ROUND * line[0].ny, line[ALONG].y];
    lid.add(part(new THREE.BoxGeometry(WALL, Math.abs(low[1] - low[0]) - 3, 0.3), edge, s * (HALF - WALL / 2), (low[0] + low[1]) / 2 + 1, FLOOR));
  }
  const lip = line[ALONG];
  const roll = part(new THREE.CapsuleGeometry(0.75, 2 * HALF - 3.2, 6, 16).rotateZ(Math.PI / 2), red, 0, lip.y + 0.1, lip.z - 0.45);
  lid.add(roll);
  // the pin, its spring, the bracket's ears
  g.add(part(new THREE.CylinderGeometry(1.05, 1.05, 2 * HALF + 9.4, 20).rotateZ(Math.PI / 2), mat.steel));
  const coil = new THREE.TorusGeometry(1.75, 0.42, 8, 24).rotateY(Math.PI / 2);
  for (const s of [-1, 1]) {
    for (let i = 0; i < 3; i++) {
      g.add(part(coil, mat.steel, s * (HALF + 0.75 + i * 0.86), 0, 0));
    }
    const ear = new THREE.Shape();
    ear.absarc(0, 0, 2.9, 0, Math.PI, false);
    ear.lineTo(-3.6, -foot);
    ear.lineTo(3.6, -foot);
    ear.closePath();
    const geo = new THREE.ExtrudeGeometry(ear, { depth: 0.8, bevelEnabled: true, bevelThickness: 0.25, bevelSize: 0.25, bevelSegments: 2, curveSegments: 20 });
    geo.applyMatrix4(new THREE.Matrix4().set(0, 0, 1, s * (HALF + 3.7) - 0.4, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1));
    g.add(part(geo, mat.zinc));
    const head = new THREE.SphereGeometry(1.5, 20, 10, 0, Math.PI * 2, 0, Math.PI / 2).scale(1, 0.7, 1).rotateZ(-s * Math.PI / 2);
    g.add(part(head, mat.steel, s * (HALF + 4.3), 0, 0));
  }
  g.userData.lid = lid;
  return g;
}

// the bracket's base, under the switch's nut
export function guardBase(mat, y0, y1) {
  const w = HALF + 4.4;
  const r = 2;
  const s = new THREE.Shape();
  s.absarc(w - r, y1 - r, r, 0, Math.PI / 2, false);
  s.absarc(-w + r, y1 - r, r, Math.PI / 2, Math.PI, false);
  s.absarc(-w + r, y0 + r, r, Math.PI, Math.PI * 1.5, false);
  s.absarc(w - r, y0 + r, r, Math.PI * 1.5, Math.PI * 2, false);
  s.closePath();
  return part(new THREE.ExtrudeGeometry(s, { depth: 0.5, bevelEnabled: true, bevelThickness: 0.25, bevelSize: 0.25, bevelSegments: 2 }), mat.black);
}
