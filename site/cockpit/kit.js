// The cockpit's hardware as it is put on a plate. A kind of part is made once: what does not move in it becomes one piece
// for each material, what moves is a piece of its own, and every other one of that kind shares them. What each has for
// itself is only what differs: its lamp, its dial, its place.
import * as THREE from '../map/vendor/three/three.module.min.js';
import { materials, turned, mesh, plate as slab, frame, glow, toggle, knob, slider, screw, jewel, button, LED, lampOf } from './parts.js';
import { guard, guardBase } from './guard.js';
import { dome, bentDial, seenAt } from './glass.js';

export const mat = materials();
mat.paper = new THREE.MeshStandardMaterial({ color: '#eef0ee', roughness: 0.55 });
mat.orange = new THREE.MeshStandardMaterial({ color: '#ff9a1f', roughness: 0.45, emissive: '#ff8a10', emissiveIntensity: 0 });
mat.hand = new THREE.MeshStandardMaterial({ color: '#f4f1e8', roughness: 0.5, emissive: '#ffffff', emissiveIntensity: 0 });
mat.thin = new THREE.MeshStandardMaterial({ color: '#9fd8ff', roughness: 0.5, emissive: '#7fc8ff', emissiveIntensity: 0 });
mat.pit = new THREE.MeshStandardMaterial({ color: '#030405', roughness: 1 });
mat.maroon = new THREE.MeshPhysicalMaterial({ color: '#8c0f0b', metalness: 0, roughness: 0.4, clearcoat: 0.5, clearcoatRoughness: 0.25 });

export const RAD = Math.PI / 180;
const V2 = THREE.Vector2;
export const box = (w, h, d) => new THREE.BoxGeometry(w, h, d);
export const slabOf = (w, h, r, deep, edge = 0.4) => new THREE.ExtrudeGeometry(slab(w - 2 * edge, h - 2 * edge, r), { depth: deep, bevelEnabled: true, bevelThickness: edge, bevelSize: edge, bevelSegments: 3, curveSegments: 8 });

/* --- one of a kind: made once, stamped many times --- */

const made = new Map();

function merged(list) {
  const n = list.reduce((s, [g]) => s + g.attributes.position.count, 0);
  const pos = new Float32Array(n * 3);
  const nor = new Float32Array(n * 3);
  const uv = new Float32Array(n * 2);
  const idx = [];
  const v = new THREE.Vector3();
  const nm = new THREE.Matrix3();
  let at = 0;
  for (const [g, m] of list) {
    const p = g.attributes.position;
    const q = g.attributes.normal;
    nm.getNormalMatrix(m);
    for (let i = 0; i < p.count; i++) {
      v.fromBufferAttribute(p, i).applyMatrix4(m).toArray(pos, (at + i) * 3);
      v.fromBufferAttribute(q, i).applyMatrix3(nm).normalize().toArray(nor, (at + i) * 3);
    }
    uv.set(g.attributes.uv.array, at * 2);
    if (g.index) {
      for (let i = 0; i < g.index.count; i++) {
        idx.push(g.index.getX(i) + at);
      }
    } else {
      for (let i = 0; i < p.count; i++) {
        idx.push(i + at);
      }
    }
    at += p.count;
  }
  const out = new THREE.BufferGeometry();
  out.setAttribute('position', new THREE.BufferAttribute(pos, 3));
  out.setAttribute('normal', new THREE.BufferAttribute(nor, 3));
  out.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
  out.setIndex(n > 65535 ? new THREE.BufferAttribute(new Uint32Array(idx), 1) : new THREE.BufferAttribute(new Uint16Array(idx), 1));
  out.computeBoundingSphere();
  return out;
}

// a group as parts.js makes them: userData names what is its own - a group that moves, a material, a mesh that glows
function recipe(root) {
  root.updateMatrixWorld(true);
  const refs = Object.entries(root.userData);
  const moving = refs.filter(([, v]) => v?.isGroup);
  const own = new Map(refs.filter(([, v]) => v?.isMaterial).map(([k, v]) => [v, k]));
  const alone = refs.filter(([, v]) => v?.isMesh);
  const holder = (o) => { let p = o.parent; while (p !== root && !moving.some(([, g]) => g === p)) { p = p.parent; } return p; };
  const holders = [['', root], ...moving];
  const pieces = holders.map(([name, g]) => {
    const inv = g.matrixWorld.clone().invert();
    const by = new Map();
    g.traverse((m) => {
      if (!m.isMesh || alone.some(([, o]) => o === m) || holder(m) !== g) {
        return;
      }
      const key = `${m.material.uuid} ${m.castShadow}`;
      if (!by.has(key)) {
        by.set(key, { material: m.material, own: own.get(m.material), casts: m.castShadow, order: m.renderOrder, list: [] });
      }
      by.get(key).list.push([m.geometry, inv.clone().multiply(m.matrixWorld)]);
    });
    return { name, at: g, within: g === root ? null : holders.find(([, h]) => h === holder(g))[0], list: [...by.values()].map((b) => ({ ...b, geometry: merged(b.list) })) };
  });
  return { pieces, own, alone: alone.map(([name, m]) => [name, m, holders.find(([, h]) => h === holder(m))[0]]), rest: refs.filter(([, v]) => !v?.isGroup && !v?.isMaterial && !v?.isMesh) };
}

export function stamp(key, make) {
  if (!made.has(key)) {
    made.set(key, recipe(make()));
  }
  const r = made.get(key);
  const mine = new Map([...r.own].map(([m]) => [m, m.clone()]));
  const groups = {};
  const root = new THREE.Group();
  for (const p of r.pieces) {
    const g = p.name ? new THREE.Group() : root;
    if (p.name) {
      g.position.copy(p.at.position);
      g.rotation.copy(p.at.rotation);
    }
    groups[p.name] = g;
    for (const b of p.list) {
      const m = mesh(b.geometry, mine.get(b.material) ?? b.material, b.casts);
      m.renderOrder = b.order;
      g.add(m);
    }
  }
  for (const p of r.pieces) {
    if (p.name) {
      groups[p.within].add(groups[p.name]);
      root.userData[p.name] = groups[p.name];
    }
  }
  for (const [m, name] of r.own) {
    root.userData[name] = mine.get(m);
  }
  for (const [name, m, within] of r.alone) {
    const c = new THREE.Mesh(m.geometry, m.material.clone());
    c.position.copy(m.position);
    c.scale.copy(m.scale);
    c.renderOrder = m.renderOrder;
    groups[within].add(c);
    root.userData[name] = c;
  }
  for (const [name, v] of r.rest) {
    root.userData[name] = v;
  }
  return root;
}
export const kinds = () => [...made.entries()].map(([k, r]) => [k, r.pieces.reduce((s, p) => s + p.list.reduce((t, b) => t + b.geometry.index.count / 3, 0), 0)]);

const group = (...list) => { const g = new THREE.Group(); g.add(...list); return g; };
const at = (m, x, y, z = 0) => { m.position.set(x, y, z); return m; };

/* --- switches --- */

export function toggleOf() {
  const g = stamp('toggle', () => toggle(mat, ['white', 'white']));
  g.userData.colors = { green: null, red: null, white: null };
  return g;
}
const COLOR = Object.fromEntries(Object.entries(LED).map(([k, v]) => [k, v.map((c) => new THREE.Color(c))]));

// the lamp in a lever's end: which colour, how bright (0 to 1), and how far the lever is thrown, for the light it drops
export function lever(d, name, b, night, thrown) {
  const [color, hot] = COLOR[name];
  d.lens.emissive.copy(color);
  d.lens.emissiveIntensity = b * (1.15 - 0.2 * night);
  d.heart.material.color.copy(hot);
  d.heart.material.opacity = b * 0.5;
  d.halo.material.color.copy(color);
  d.halo.material.opacity = b * (0.26 + 0.26 * night);
  d.spill.material.color.copy(color);
  d.spill.material.opacity = b * (0.03 + 0.17 * night);
  d.spill.position.y = thrown * 9;
}

const FACE = 'Bahnschrift, "DIN Alternate", Roboto, "Segoe UI", sans-serif';
const pictures = new Map();

// letters behind glass, on enamel, on drums: four looks into their picture for every pixel of the screen, and a little
// more contrast than its neighbours have. The card's own way mixes in a copy half as big, and small letters swim
const FINE = `
vec3 looked(sampler2D t, vec2 uv) {
  vec2 x = dFdx(uv);
  vec2 y = dFdy(uv);
  vec3 c = 0.25 * (texture2D(t, uv + 0.125 * x + 0.375 * y, -1.0).rgb + texture2D(t, uv + 0.375 * x - 0.125 * y, -1.0).rgb
    + texture2D(t, uv - 0.125 * x - 0.375 * y, -1.0).rgb + texture2D(t, uv - 0.375 * x + 0.125 * y, -1.0).rgb);
  return clamp(c + 0.35 * (c - texture2D(t, uv, 1.0).rgb), 0.0, 1.0);
}`;
function finely(s) {
  s.fragmentShader = s.fragmentShader.replace('#include <emissivemap_pars_fragment>', `#include <emissivemap_pars_fragment>${FINE}`)
    .replace('#include <map_fragment>', '#ifdef USE_MAP\n  diffuseColor *= vec4(looked(map, vMapUv), texture2D(map, vMapUv).a);\n#endif')
    .replace('#include <emissivemap_fragment>', '#ifdef USE_EMISSIVEMAP\n  totalEmissiveRadiance *= looked(emissiveMap, vEmissiveMapUv);\n#endif');
}
export function crisp(m) {
  m.onBeforeCompile = finely;
  return m;
}
// a small painted picture, kept: many wear the same
export function picture(key, w, h, paint) {
  if (!pictures.has(key)) {
    const c = document.createElement('canvas');
    c.width = w;
    c.height = h;
    paint(c.getContext('2d'), w, h);
    const t = new THREE.CanvasTexture(c);
    t.colorSpace = THREE.SRGBColorSpace;
    t.anisotropy = 4;
    pictures.set(key, t);
  }
  return pictures.get(key);
}

// words in the middle of a picture, as big as they fit
export function words(g, w, h, lines, size, squeeze = 0.86) {
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  g.font = `600 ${size}px ${FACE}`;
  const most = Math.max(...lines.map((t) => g.measureText(t).width));
  if (most > w * squeeze) {
    size *= w * squeeze / most;
    g.font = `600 ${size}px ${FACE}`;
  }
  lines.forEach((t, i) => g.fillText(t, w / 2, h / 2 + (i - (lines.length - 1) / 2) * size * 1.08 + size * 0.05));
}

const rgba = (hex, a) => { const c = new THREE.Color(hex).getRGB({}, THREE.SRGBColorSpace); return `rgba(${c.r * 255 | 0},${c.g * 255 | 0},${c.b * 255 | 0},${a})`; };

// a seesaw with a word on each half; the half that is in glows
const TILT = 8 * RAD;
export function rockerOf(top, bottom, colorTop, colorBottom) {
  const g = stamp('rocker', () => {
    const r = group(mesh(frame(19, 31, 1.3, 2.4), mat.black), at(mesh(new THREE.PlaneGeometry(16.4, 28.4), mat.pit, false), 0, 0, 0.1));
    const saw = new THREE.Group();
    saw.position.z = 2.2;
    const s = new THREE.Shape();
    const L = 13.6;
    s.moveTo(-L, -3);
    s.lineTo(-L, L * Math.tan(TILT) + 0.6);
    s.lineTo(0, 0.6);
    s.lineTo(L, L * Math.tan(TILT) + 0.6);
    s.lineTo(L, -3);
    s.closePath();
    const geo = new THREE.ExtrudeGeometry(s, { depth: 14.2, bevelEnabled: true, bevelThickness: 0.5, bevelSize: 0.35, bevelSegments: 2 });
    geo.applyMatrix4(new THREE.Matrix4().set(0, 0, 1, -7.1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1));
    saw.add(mesh(geo, mat.key));
    r.add(saw);
    r.userData = { saw };
    return r;
  });
  const d = g.userData;
  d.halves = [[top, colorTop, 1], [bottom, colorBottom, -1]].map(([word, color, side]) => {
    const c = lampOf(color);
    const face = (lit) => picture(`rocker ${word} ${color} ${lit}`, 140, 124, (k, w, h) => {
      k.fillStyle = lit ? '#000' : '#0c0f13';
      k.fillRect(0, 0, w, h);
      if (lit) {
        const p = k.createRadialGradient(w / 2, h / 2, 4, w / 2, h / 2, w * 0.68);
        p.addColorStop(0, c.hot);
        p.addColorStop(0.45, c.on);
        p.addColorStop(1, rgba(c.on, 0.55));
        k.fillStyle = p;
        k.beginPath();
        k.roundRect(4, 4, w - 8, h - 8, 10);
        k.fill();
      } else {
        k.strokeStyle = 'rgba(255,255,255,0.10)';
        k.lineWidth = 3;
        k.beginPath();
        k.roundRect(6, 6, w - 12, h - 12, 9);
        k.stroke();
      }
      k.fillStyle = lit ? '#050708' : '#93a5b8';
      words(k, w, h, [word], 44);
    });
    const m = crisp(new THREE.MeshPhysicalMaterial({ map: face(false), roughness: 0.35, clearcoat: 0.6, clearcoatRoughness: 0.2, emissive: '#ffffff', emissiveMap: face(true), emissiveIntensity: 0 }));
    const p = mesh(new THREE.PlaneGeometry(13.6, 12.1), m, false);
    p.rotation.x = side * TILT;
    p.position.set(0, side * 6.7, 1.1 + 6.7 * Math.tan(TILT));
    d.saw.add(p);
    const halo = glow(c.on, 30, 6);
    halo.position.y = side * 7;
    g.add(halo);
    return { glass: m, halo };
  });
  return g;
}
export const ROCK = TILT;

// a circuit breaker: in, its cap stands flush in the collar; out, its white sleeve shows
export function breakerOf() {
  const g = stamp('breaker', () => {
    const teeth = new THREE.Shape();
    for (let i = 0; i < 120; i++) {
      const a = i / 120 * Math.PI * 2;
      const rr = [7.1, 7.1, 6.75, 6.75][i % 4];
      teeth[i ? 'lineTo' : 'moveTo'](Math.cos(a) * rr, Math.sin(a) * rr);
    }
    teeth.closePath();
    const hole = new THREE.Path();
    hole.absarc(0, 0, 5.5, 0, Math.PI * 2, true);
    teeth.holes.push(hole);
    const nut = new THREE.ExtrudeGeometry(teeth, { depth: 2, bevelEnabled: true, bevelThickness: 0.4, bevelSize: 0.3, bevelSegments: 2 });
    const r = group(at(mesh(nut, mat.zinc), 0, 0, 0.4), at(mesh(new THREE.CircleGeometry(5.6, 40), mat.pit, false), 0, 0, 0.3));
    const cap = new THREE.Group();
    cap.add(mesh(turned().h(4.35, 0).h(4.35, 3.1).s(4.2, 3.6).s(3.8, 3.9).h(3.2, 3.9).h(2.9, 3.4).h(0, 3.4).turn(48), mat.key));
    const sleeve = new THREE.MeshStandardMaterial({ color: '#f2f3f0', roughness: 0.5 });
    cap.add(mesh(turned().h(5.3, -8).h(5.3, -0.9).s(5.2, -0.3).h(4.3, 0).turn(48), sleeve));
    r.add(cap);
    r.userData = { cap, sleeve };
    return r;
  });
  return g;
}

/* --- knobs --- */

export const KNOB = 17.2;           // the pointer knob's radius with its skirt
export const knobOf = () => stamp('knob', () => knob(mat));

function fluted(r, flutes, deep, z, m) {
  const s = new THREE.Shape();
  for (let i = 0; i < flutes * 8; i++) {
    const a = i / (flutes * 8) * Math.PI * 2;
    const rr = r - 0.8 - 0.55 * Math.pow(Math.abs(Math.cos(a * flutes / 2)), 4);
    s[i ? 'lineTo' : 'moveTo'](Math.cos(a) * rr, Math.sin(a) * rr);
  }
  s.closePath();
  return at(mesh(new THREE.ExtrudeGeometry(s, { depth: deep, bevelEnabled: true, bevelThickness: 0.8, bevelSize: 0.8, bevelSegments: 3 }), m), 0, 0, z);
}

// a knob on a knob: the wide one low, the other standing on it
export const dualOf = () => stamp('dual', () => {
  const outer = group(mesh(turned().h(17, 0.4).h(17, 1.4).h(16.4, 2).h(14, 2.2).turn(80), mat.knob), fluted(16.4, 34, 3.4, 2, mat.knob), at(mesh(box(1.3, 3.6, 0.3), mat.line, false), 0, 14, 6.25));
  const inner = group(mesh(turned().h(9.9, 6.2).h(9.9, 7).h(8, 7.4).turn(64), mat.knob), fluted(9.8, 22, 9, 7, mat.knob),
    mesh(turned().h(7.4, 16.7).s(7.2, 17.3).s(6.6, 17.6).h(0, 17.6).turn(48), mat.turned), at(mesh(box(1.2, 5.6, 0.35), mat.line, false), 0, 5.4, 17.75));
  const r = group(outer, inner);
  r.userData = { outer, inner };
  return r;
});

export const smallKnobOf = () => stamp('small knob', () => {
  const turn = group(mesh(turned().h(9, 0.4).h(9, 1.2).h(8.4, 1.8).h(7, 2).turn(56), mat.knob), fluted(8.4, 20, 8, 1.8, mat.knob),
    mesh(turned().h(6.4, 11.3).s(6.2, 11.8).s(5.7, 12).h(0, 12).turn(40), mat.turned), at(mesh(box(1.1, 4.4, 0.35), mat.line, false), 0, 4.6, 12.1));
  const r = group(turn);
  r.userData = { turn };
  return r;
});

// a wide knurled knob with a hollow for the finger
export const dialKnobOf = () => stamp('dial knob', () => {
  const turn = group(mesh(turned().h(15, 0.4).h(15, 1.4).h(14.4, 2.1).h(12, 2.3).turn(80), mat.knob), fluted(14.7, 46, 8, 2.2, mat.knob),
    mesh(turned().h(12.4, 11).s(12.2, 11.8).s(11.4, 12.2).h(10.6, 12.1).s(6, 11).h(0, 10.6).turn(64), mat.turned), at(mesh(box(1.3, 3.2, 0.5), mat.line, false), 0, 9, 11.7));
  const r = group(turn);
  r.userData = { turn };
  return r;
});

// a ribbed wheel seen by its edge, in a slot
export const thumbOf = () => stamp('thumb', () => {
  const r = group(mesh(frame(9.4, 19, 1, 1.4), mat.black), at(mesh(new THREE.PlaneGeometry(7, 17), mat.pit, false), 0, 0, 0.05));
  const wheel = new THREE.Group();
  wheel.position.z = -5.6;
  const s = new THREE.Shape();
  const ribs = 30;
  for (let i = 0; i < ribs * 4; i++) {
    const a = i / (ribs * 4) * Math.PI * 2;
    const rr = [10, 10, 9.25, 9.25][i % 4];
    s[i ? 'lineTo' : 'moveTo'](Math.cos(a) * rr, Math.sin(a) * rr);
  }
  s.closePath();
  const geo = new THREE.ExtrudeGeometry(s, { depth: 5, bevelEnabled: true, bevelThickness: 0.4, bevelSize: 0.3, bevelSegments: 2 }).translate(0, 0, -2.5).rotateY(Math.PI / 2);
  wheel.add(mesh(geo, mat.knob));
  r.add(wheel);
  r.userData = { wheel };
  return r;
});

export const sliderOf = (travel) => stamp(`slider ${travel}`, () => slider(mat, travel));
export const pushOf = () => stamp('push', () => {
  const cap = group(mesh(turned().h(6.2, -2).h(6.2, 4).s(6, 4.6).s(5.5, 5).s(3, 4.7).h(0, 4.5).turn(56), mat.maroon));
  const r = group(mesh(turned().h(9, 0).h(9, 1).s(8.8, 1.5).h(8.4, 1.7).h(6.9, 1.7).h(6.7, 0.2).turn(72), mat.turned), at(mesh(new THREE.CircleGeometry(6.8, 40), mat.pit, false), 0, 0, 0.15), cap);
  r.userData = { cap };
  return r;
});

export const guardOf = () => stamp('guard', () => {
  const g = guard(mat, 3.4);
  const lid = g.userData.lid;
  g.position.set(0, 15.5, 4.6);
  const r = group(at(guardBase(mat, -17.5, 18.6), 0, 0, 0.1), g);
  r.userData = { lid, pin: g };
  return r;
});

/* --- lamps --- */

export const jewelOf = (name) => stamp(`jewel ${name}`, () => jewel(mat, name));
const bars = (color) => picture(`bars ${color}`, 160, 74, (k, w, h) => {
  const c = lampOf(color);
  k.fillStyle = '#000';
  k.fillRect(0, 0, w, h);
  for (let i = 0; i < 3; i++) {                        // hotter in the middle, over the bulb
    const y = h * (0.2 + 0.3 * i);
    const r = k.createLinearGradient(0, 0, w, 0);
    r.addColorStop(0, c.on);
    r.addColorStop(0.5, c.hot);
    r.addColorStop(1, c.on);
    k.fillStyle = r;
    k.fillRect(6, y - h * 0.09, w - 12, h * 0.18);
  }
});
export const keyOf = () => {
  const g = stamp('key', () => button(mat, 15.6, 11.6));
  g.userData.color = (color) => {
    g.userData.glass.emissiveMap = bars(color);
    g.userData.spill.material.color.set(lampOf(color).on);
    g.userData.halo.material.color.set(lampOf(color).on);
  };
  return g;
};

// the key that shuts the settings: a cross in its window
export const shutOf = () => {
  const g = keyOf();
  const cross = (lit) => picture(`shut ${lit}`, 160, 74, (k, w, h) => {
    k.fillStyle = lit ? '#000' : '#050708';
    k.fillRect(0, 0, w, h);
    k.strokeStyle = lit ? '#ffb53a' : '#c8d4e0';
    k.lineWidth = 11;
    k.lineCap = 'round';
    k.beginPath();
    k.moveTo(w / 2 - 22, h / 2 - 22);
    k.lineTo(w / 2 + 22, h / 2 + 22);
    k.moveTo(w / 2 + 22, h / 2 - 22);
    k.lineTo(w / 2 - 22, h / 2 + 22);
    k.stroke();
  });
  g.userData.glass.map = cross(false);
  g.userData.glass.emissiveMap = cross(true);
  return g;
};

// a legend behind dark glass. full: the whole glass lights and the letters stay dark, as a master light's
export function legendOf(w, h, lines, name, full) {
  const c = lampOf(name);
  const [lw, lh] = [w - 3.9, h - 3.9];
  const g = stamp(`legend ${w} ${h}`, () => {
    const lens = new THREE.ExtrudeGeometry(slab(lw - 0.8, lh - 0.8, 0.7), { depth: 1.2, bevelEnabled: true, bevelThickness: 0.4, bevelSize: 0.4, bevelSegments: 2 });
    const p = lens.attributes.position;
    for (let i = 0; i < p.count; i++) {
      lens.attributes.uv.setXY(i, p.getX(i) / lw + 0.5, p.getY(i) / lh + 0.5);
    }
    const glass = new THREE.MeshPhysicalMaterial({ roughness: 0.3, clearcoat: 0.8, clearcoatRoughness: 0.12, emissive: '#ffffff', emissiveIntensity: 0 });
    const cap = group(mesh(lens, glass, false));
    cap.position.z = 0.7;
    const r = group(mesh(frame(w, h, 1.4, 2), mat.black), cap);
    r.userData = { cap, glass };
    return r;
  });
  const d = g.userData;
  const face = (lit) => picture(`legend ${lines} ${name} ${w} ${lit}`, Math.round(lw * 9), Math.round(lh * 9), (k, W, H) => {
    k.fillStyle = lit ? '#000' : '#0c0d10';
    k.fillRect(0, 0, W, H);
    const size = lines.length > 1 ? H * 0.42 : H * 0.62;
    if (full) {
      if (lit) {
        const p = k.createRadialGradient(W / 2, H / 2, 6, W / 2, H / 2, W * 0.62);
        p.addColorStop(0, c.hot);
        p.addColorStop(0.35, c.on);
        p.addColorStop(1, rgba(c.on, 0.6));
        k.fillStyle = p;
        k.fillRect(0, 0, W, H);
      } else {
        k.fillStyle = rgba(c.on, 0.13);
        k.fillRect(0, 0, W, H);
      }
      k.fillStyle = lit ? '#080502' : rgba(c.on, 0.62);
      words(k, W, H, lines, size);
      return;
    }
    if (lit) {
      const p = k.createRadialGradient(W / 2, H / 2, 6, W / 2, H / 2, W * 0.6);
      p.addColorStop(0, rgba(c.on, 0.26));
      p.addColorStop(1, rgba(c.on, 0.06));
      k.fillStyle = p;
      k.fillRect(0, 0, W, H);
      k.shadowColor = c.on;
      k.shadowBlur = size * 0.3;
      k.fillStyle = c.on;
      words(k, W, H, lines, size);
      k.shadowBlur = 0;
      k.globalAlpha = 0.45;
      k.fillStyle = c.hot;
      words(k, W, H, lines, size);
      k.globalAlpha = 1;
    } else {
      k.fillStyle = rgba(c.on, 0.24);                  // out, it can still be read: a visitor has to know what is there
      words(k, W, H, lines, size);
    }
  });
  crisp(d.glass).map = face(false);
  d.glass.emissiveMap = face(true);
  d.rest = 0.7;
  d.spill = glow(c.on, 58, 0.12);
  d.spill.scale.set(1, h / w + 0.35, 1);
  d.halo = glow(c.on, 34, 4);
  d.halo.scale.set(w / 26, 0.6, 1);
  g.add(d.spill, d.halo);
  return g;
}

// a small coloured lamp beside a knob
export function beadOf(color) {
  const g = stamp('bead', () => {
    const glass = new THREE.MeshPhysicalMaterial({ color: '#101418', roughness: 0.15, clearcoat: 1, clearcoatRoughness: 0.05, emissive: '#ffffff', emissiveIntensity: 0 });
    const r = group(mesh(turned().h(3, 0).h(3, 0.8).s(2.8, 1.1).h(2.4, 1.1).turn(32), mat.steel), mesh(turned().s(2.4, 0.9).s(2.2, 1.7).s(1.6, 2.3).s(0.8, 2.6).s(0, 2.7).turn(24), glass, false));
    r.userData = { glass };
    return r;
  });
  const c = new THREE.Color(color);
  g.userData.glass.color.copy(c).multiplyScalar(0.16);
  g.userData.glass.emissive.copy(c);
  g.userData.halo = glow(color, 15, 3);
  g.userData.spill = glow(color, 22, 0.12);
  g.add(g.userData.halo, g.userData.spill);
  return g;
}

/* --- instruments --- */

// the case: a black bezel r wide, its glass, its wall down to the dial. What is in it is put into g
export function caseOf(r) {
  const b = r > 30 ? 4.4 : r > 24 ? 3.6 : 3.1;         // the bezel
  const R = r - b;
  const deep = -(3.4 + R * 0.12);
  const g = stamp(`case ${r}`, () => group(mesh(turned().h(r, 0).h(r, b * 0.4).s(r - b * 0.12, b * 0.6).s(r - b * 0.35, b * 0.68).s(r - b * 0.6, b * 0.6).h(R + 0.35, b * 0.3).h(R - 0.35, deep).turn(112), mat.black)));
  const glass = dome(R + 0.5, b * 0.42);
  g.add(glass);
  Object.assign(g.userData, { R, deep, glass: glass.material.uniforms });
  return g;
}

const bent = new Map();
export function dialOf(R, deep, tex) {
  if (!bent.has(R)) {
    bent.set(R, bentDial(R));
  }
  const m = crisp(new THREE.MeshStandardMaterial({ map: tex, emissiveMap: tex, roughness: 0.72, emissive: '#ffffff', emissiveIntensity: 0 }));
  const d = mesh(bent.get(R), m, false);
  d.position.z = deep;
  return d;
}

// hands, as long as the glass shows them: where a place of the dial is seen through it
const seen = (y) => Math.sign(y) * seenAt(Math.min(0.98, Math.abs(y)));
const HANDS = {
  needle: { pts: [[-0.045, -0.36], [0.045, -0.36], [0.04, 0], [0.042, 0.5], [0.007, 0.84], [-0.007, 0.84], [-0.042, 0.5], [-0.04, 0]], tail: [0.095, -0.3], m: 'hand' },
  short: { pts: [[-0.05, -0.2], [0.05, -0.2], [0.045, 0.08], [0.085, 0.36], [0, 0.56], [-0.085, 0.36], [-0.045, 0.08]], m: 'hand' },
  long: { pts: [[-0.03, -0.3], [0.03, -0.3], [0.026, 0.6], [0.005, 0.87], [-0.005, 0.87], [-0.026, 0.6]], tail: [0.07, -0.26], m: 'hand' },
  thin: { pts: [[-0.018, -0.26], [0.018, -0.26], [0.016, 0.7], [0.0, 0.8], [-0.016, 0.7]], m: 'thin' },
  tick: { pts: [[-0.012, -0.24], [0.012, -0.24], [0.008, 0.88], [-0.008, 0.88]], tail: [0.05, -0.2], m: 'orange' },
};
export const handOf = (kind, R) => stamp(`hand ${kind} ${R}`, () => {
  const h = HANDS[kind];
  const s = new THREE.Shape(h.pts.map(([x, y]) => new V2(x * R, seen(y) * R)));
  const r = group(mesh(new THREE.ExtrudeGeometry(s, { depth: 0.3, bevelEnabled: true, bevelThickness: 0.14, bevelSize: 0.1, bevelSegments: 1 }), mat[h.m]));
  if (h.tail) {
    r.add(at(mesh(new THREE.CircleGeometry(h.tail[0] * R, 28), mat.dark, false), 0, seen(h.tail[1]) * R, 0.5));
  }
  return r;
});
export const hubOf = (R) => stamp(`hub ${R}`, () => group(mesh(turned().h(R * 0.15, 0).h(R * 0.15, 1.6).s(R * 0.14, 2.1).s(R * 0.11, 2.4).h(0, 2.4).turn(36), mat.black)));
// a mark at a dial's edge that a hand or the weather sets
export const bugOf = (R) => stamp(`bug ${R}`, () => {
  const s = new THREE.Shape([[-0.1, 0.985], [0.1, 0.985], [0.1, 0.9], [0.04, 0.9], [0, 0.82], [-0.04, 0.9], [-0.1, 0.9]].map(([x, y]) => new V2(x * R, y * R)));
  return group(mesh(new THREE.ExtrudeGeometry(s, { depth: 0.8, bevelEnabled: true, bevelThickness: 0.15, bevelSize: 0.1, bevelSegments: 1 }), mat.orange));
});
export const lineOf = (key, pts, m, deep = 0.5) => stamp(key, () => group(mesh(new THREE.ExtrudeGeometry(new THREE.Shape(pts.map(([x, y]) => new V2(x, y))), { depth: deep, bevelEnabled: false }), mat[m])));

// a slotted fastener
export const screwOf = () => stamp('screw', () => screw(mat, 2.5, 0));

/* --- figures on drums --- */

const SIGNS = '01234567890 ABCDEFGHIJKLMNOPQRSTUVWXYZ.-/:9';   // 0 again after 9, so that they roll over; 9 last, under the first 0
let atlas = null;
function drumMaterial() {
  if (!atlas) {
    const [w, h] = [44, 60];
    const c = document.createElement('canvas');
    c.width = w;
    c.height = h * SIGNS.length;
    const g = c.getContext('2d');
    g.fillStyle = '#121417';
    g.fillRect(0, 0, w, c.height);
    g.textAlign = 'center';
    g.textBaseline = 'middle';
    g.font = `600 50px ${FACE}`;
    g.fillStyle = '#f2efe6';
    [...SIGNS].forEach((s, i) => g.fillText(s, w / 2, c.height - (i + 0.5) * h + 3, w - 5));
    const t = new THREE.CanvasTexture(c);
    t.colorSpace = THREE.SRGBColorSpace;
    t.wrapT = THREE.RepeatWrapping;
    t.anisotropy = 4;
    atlas = crisp(new THREE.MeshStandardMaterial({ map: t, emissiveMap: t, roughness: 0.6, emissive: '#ffffff', emissiveIntensity: 0 }));
    mat.drums = atlas;
  }
  return atlas;
}
drumMaterial();
export const signAt = (s) => Math.max(0, SIGNS.indexOf(s));

// n drums beside each other in a window w by h, all round the same axis; each shows a sign, or part of the next
const ROWS = 12;
export class Drums {
  constructor(n, w, h, z = 0) {
    this.n = n;
    this.h = h;
    const cell = w / n;
    const R = h * 0.92;
    const A = Math.asin((h / 2) / R);
    const pos = [];
    const nor = [];
    const idx = [];
    this.off = [];
    for (let d = 0; d < n; d++) {
      for (let i = 0; i <= ROWS; i++) {
        const a = -A + 2 * A * i / ROWS;
        for (const x of [cell * (d + 0.03) - w / 2, cell * (d + 0.97) - w / 2]) {
          pos.push(x, R * Math.sin(a), R * (Math.cos(a) - 1) + z);
          nor.push(0, Math.sin(a), Math.cos(a));
        }
        if (d === 0) {
          this.off.push(a * R / (h * 0.94));
        }
        if (i < ROWS) {
          const k = (d * (ROWS + 1) + i) * 2;
          idx.push(k, k + 1, k + 2, k + 1, k + 3, k + 2);
        }
      }
    }
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    g.setAttribute('normal', new THREE.Float32BufferAttribute(nor, 3));
    g.setAttribute('uv', new THREE.Float32BufferAttribute(new Float32Array(pos.length / 3 * 2), 2));
    g.setIndex(idx);
    this.mesh = mesh(g, atlas, false);
    for (let d = 0; d < n; d++) {
      this.turn(d, signAt(' '));
    }
  }

  // drum d to sign v, a figure's fraction too
  turn(d, v) {
    const uv = this.mesh.geometry.attributes.uv;
    for (let i = 0; i <= ROWS; i++) {
      const t = (v + 0.5 + this.off[i]) / SIGNS.length;
      const k = (d * (ROWS + 1) + i) * 2;
      uv.setXY(k, 0.02, t);
      uv.setXY(k + 1, 0.98, t);
    }
    uv.needsUpdate = true;
  }
}

// the window over them
export const windowOf = (w, h, m = 'black') => stamp(`window ${w} ${h} ${m}`, () => group(mesh(frame(w + 3, h + 3, 0.9, 0.9), mat[m])));
export { glow, mesh, group, at, seenAt, lampOf, FACE };
