// The panels round a board, drawn as metal. One small WebGL picture does all the drawing, a piece of a plate at a time;
// what it has drawn is put on the plate's own canvas and stays there. So a plate that slides out costs nothing, a switch
// that moves costs its own few square centimetres, and ten boards need no more of the graphics card than one.
import * as THREE from '../map/vendor/three/three.module.min.js';
import { W, PLATES } from './plates.js';
import { STYLES, look } from './styles.js';
import { Cuts, Paint, skinTexture, SKIN_SIZE } from './engrave.js';
import { mat, screwOf } from './kit.js';
import { KINDS } from './kinds.js';
import { play } from './sound.js';
import { sheet } from './faces.js';

const EYE = 3400;                   // mm from the plates: as good as straight from the front
const LEAN = 0.085;                 // and a little from below, so that what stands up shows its side
const PIECE = 128;                  // mm, the most drawn at once
const SUNS = [[0, 0], [46, 18], [-46, -18], [18, -46], [-18, 46]];   // the window, up on the left: five lights for its breadth
const SHADOW = 512;                 // a shadow's picture, and how much of the panel it covers
const COVERS = 188;
const HIGHEST = 46;                 // mm, an open cover

// no WebGL here: this throws, and the page goes on without the panels (tiles.js)
const renderer = new THREE.WebGLRenderer({ canvas: document.createElement('canvas'), antialias: true, alpha: true });
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFShadowMap;
renderer.shadowMap.autoUpdate = false;
renderer.setPixelRatio(1);
renderer.debug.checkShaderErrors = false;              // asking for each shader's errors holds the page till it is made
const scene = new THREE.Scene();
scene.matrixWorldAutoUpdate = false;
const camera = new THREE.PerspectiveCamera();
const FROM = [W / 2, -(PLATES.bay.y + PLATES.bay.h) / 2 - LEAN * EYE];
camera.position.set(...FROM, EYE);
camera.updateMatrixWorld();

export { look };
export const fineness = () => Math.min(2, window.devicePixelRatio || 1);   // the panels' pixels to one of the page's: more nobody sees
export const idle = (fn) => ('requestIdleCallback' in window ? requestIdleCallback(fn, { timeout: 1000 }) : setTimeout(fn, 30));
let style = STYLES[look.style];
const plates = new Set();
const domes = new Set();            // the instruments' glasses: uniforms
const jewels = new Set();
let K = 3;                          // the screen's pixels to a millimetre

/* --- the light --- */

function sun(x, y, z, color) {
  const s = new THREE.DirectionalLight(color, 1);
  s.castShadow = true;
  s.shadow.mapSize.set(SHADOW, SHADOW);
  Object.assign(s.shadow.camera, { left: -COVERS / 2, right: COVERS / 2, top: COVERS / 2, bottom: -COVERS / 2, near: 200, far: 700 });
  s.shadow.bias = -0.0006;
  s.shadow.normalBias = 0.25;
  const D = new THREE.Vector3(x, y, z).normalize();
  const R = new THREE.Vector3(0, 1, 0).cross(D).normalize();
  s.userData = { D, R, U: D.clone().cross(R) };
  scene.add(s, s.target);
  return s;
}
const suns = SUNS.map(([dx, dy]) => { const s = sun(-150 + dx, 235 + dy, 300, '#fff4e4'); s.shadow.radius = 2; return s; });
const flood = sun(-60, 200, 190, '#ffd2a4');          // by night the lamp over the panel
flood.shadow.radius = 4.5;

// a light's shadow looks at the middle of what is drawn, moved by whole points of its own picture only: so a piece drawn
// again has the same shadows as its neighbours drawn before
const T = new THREE.Vector3();
function aim(s, x, y) {
  const q = COVERS / SHADOW;
  const { D, R, U } = s.userData;
  T.set(x, y, HIGHEST / 2);
  const [a, b] = [T.dot(R), T.dot(U)];
  T.addScaledVector(R, Math.round(a / q) * q - a).addScaledVector(U, Math.round(b / q) * q - b);
  s.target.position.copy(T);
  s.position.copy(T).addScaledVector(D, 420);
  s.updateMatrixWorld();
  s.target.updateMatrixWorld();
}

// what the metal and the glass mirror: a cabin with its windows, dark by night but for the other panels' lights
const cabin = new THREE.Scene();
const plain = new THREE.Scene();
function wall(color, x, y, z, w, h, into = cabin) {
  const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ color, side: THREE.DoubleSide }));
  m.position.set(x, y, z);
  m.lookAt(0, 0, 0);
  into.add(m);
  return m;
}
const AROUND = 'varying vec3 d; void main() { d = normalize(position); gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }';
const room = new THREE.Mesh(new THREE.SphereGeometry(40, 32, 24), new THREE.ShaderMaterial({
  side: THREE.BackSide,
  uniforms: { day: { value: 1 }, warm: { value: new THREE.Color() } },
  vertexShader: AROUND,
  fragmentShader: `varying vec3 d; uniform float day; uniform vec3 warm;
    void main() {
      vec3 c = mix(vec3(0.05, 0.045, 0.04), vec3(0.95, 1.0, 1.08), smoothstep(-0.15, 0.75, d.y)) * day;
      c += vec3(0.010, 0.014, 0.020) * (1.0 - day);
      c += warm * (1.0 - day) * (0.3 * smoothstep(0.1, -0.9, d.z) + 1.5 * smoothstep(0.0, 0.85, d.y) * smoothstep(1.0, 0.5, d.z));
      gl_FragColor = vec4(c, 1.0);
    }`,
}));
cabin.add(room);
const panes = [wall('#fff', -12, 15, 19, 14, 8), wall('#fff', 8, 17, 18, 11, 6), wall('#fff', -24, 0, 12, 4, 15), wall('#fff', -19, -12, 7.5, 3.4, 13), wall('#fff', 20, -11, 6, 2.6, 12)];
const glints = [wall('#fff', 6, 14, 18, 1.6, 0.5), wall('#fff', -9, -9, 19, 2.2, 0.4), wall('#fff', 15, -4, 14, 0.8, 0.8)];
const warmth = [wall('#fff', -5, 17, 15, 6, 1.6), wall('#fff', -17, 5, 17, 1.5, 11), wall('#fff', 19, 2, 15, 0.8, 8)];
plain.add(new THREE.Mesh(new THREE.SphereGeometry(40, 32, 24), new THREE.ShaderMaterial({
  side: THREE.BackSide,
  vertexShader: AROUND,
  fragmentShader: 'varying vec3 d; void main() { gl_FragColor = vec4(mix(vec3(0.045, 0.04, 0.036), vec3(0.42, 0.46, 0.52), smoothstep(-0.5, 0.9, d.y)), 1.0); }',
})));
for (const [k, ...at] of [[9, -13, 17, 15, 15, 9], [6.5, 9, 19, 13, 12, 7], [4.5, -24, 2, 9, 5, 13]]) {
  wall(new THREE.Color('#eaf2ff').multiplyScalar(k), ...at, plain);
}
let pmrem = new THREE.PMREMGenerator(renderer);
const mirrors = { day: null, night: null, cut: null };
function mirror(night) {
  const sky = new THREE.Color('#eaf2ff').multiplyScalar(night ? 0.022 : 9);
  panes.forEach((p, i) => p.material.color.copy(sky).multiplyScalar([1, 0.72, 0.5, 0.5, 0.26][i]));
  for (const g of glints) {
    g.material.color.set(style.core).multiplyScalar(1.5 * night);
  }
  warmth.forEach((w, i) => w.material.color.set('#ffd9b0').lerp(new THREE.Color(style.core), 0.6).multiplyScalar([9, 3.2, 2][i] * night));
  room.material.uniforms.day.value = 1 - night;
  room.material.uniforms.warm.value.set('#ffb880').lerp(new THREE.Color(style.core), 0.4).multiplyScalar(0.11);
  return pmrem.fromScene(cabin, 0.012, 0.1, 100);
}

// everything that is not of one plate: the colours of the metal, what it mirrors, which lights burn
function relight() {
  const night = look.night ? 1 : 0;
  mirrors.day ??= mirror(0);
  mirrors.cut ??= pmrem.fromScene(plain, 0.012, 0.1, 100);
  if (night) {
    mirrors.night?.dispose();
    mirrors.night = mirror(1);
  }
  scene.environment = (night ? mirrors.night : mirrors.day).texture;
  for (const s of suns) {
    s.visible = !night;
    s.intensity = 2.5 / suns.length;
  }
  flood.visible = !!night;
  flood.intensity = 1.35;
  flood.color.set('#ffd2a4').lerp(new THREE.Color(style.core), 0.6);
  mat.knob.color.set(style.knob);
  mat.chrome.color.set(style.metal);
  mat.line.color.set(style.line ?? '#f2eee2');       // on a light knob its line is dark
  mat.line.emissive.set(style.core);
  mat.hand.emissive.set(style.core);
  mat.drums.emissive.set(style.core);
  mat.line.emissiveIntensity = 0.62 * night;
  mat.hand.emissiveIntensity = 0.7 * night;
  mat.thin.emissiveIntensity = 0.7 * night;
  mat.orange.emissiveIntensity = 0.55 * night;
  mat.drums.emissiveIntensity = 0.5 * night;
  for (const g of domes) {
    g.day.value = 1 - night;
    g.warm.value.set('#ffd2a4').lerp(new THREE.Color(style.core), 0.6);
  }
  for (const m of jewels) {
    m.envMap = (night ? mirrors.night : mirrors.cut).texture;
  }
}

/* --- a plate and what is on it --- */

const BEVEL = 0.7;
function rounded(w, h, e, r) {
  const s = new THREE.Shape();
  s.absarc(w - e - r, -e - r, r, 0, Math.PI / 2, false);
  s.absarc(e + r, -e - r, r, Math.PI / 2, Math.PI, false);
  s.absarc(e + r, -h + e + r, r, Math.PI, Math.PI * 1.5, false);
  s.absarc(w - e - r, -h + e + r, r, Math.PI * 1.5, Math.PI * 2, false);
  s.closePath();
  return s;
}

// the same with a bite out of one side: the plate goes round something round. x, y, r: its middle and how wide, mm
function bitten(w, h, e, r, bite) {
  const right = bite.x > w / 2;
  const cx = right ? bite.x : w - bite.x;              // worked out for a bite at the right, turned over for one at the left
  const [cy, R] = [-bite.y, bite.r + e - 0.45];
  const p = [];
  const arc = (x, y, q, a0, a1, n) => { for (let i = 0; i <= n; i++) { const a = a0 + (a1 - a0) * i / n; p.push([x + q * Math.cos(a), y + q * Math.sin(a)]); } };
  const x1 = w - e;
  const a = Math.asin(Math.min(1, Math.sqrt(R * R - (cx - x1) * (cx - x1)) / R));
  arc(e + r, -e - r, r, Math.PI, Math.PI / 2, 6);
  p.push([x1, -e]);
  arc(cx, cy, R, Math.PI - a, Math.PI + a, 72);
  p.push([x1, -h + e]);
  arc(e + r, -h + e + r, r, -Math.PI / 2, -Math.PI, 6);
  const list = right ? p.reverse() : p.map(([x, y]) => [w - x, y]);
  return new THREE.Shape(list.map(([x, y]) => new THREE.Vector2(x, y)));
}

const fine = (mm) => Math.min(1024, Math.max(96, Math.ceil(mm * K * 2)));

class Control {
  constructor(plate, c) {
    this.plate = plate;
    this.c = c;
    this.kind = KINDS[c.kind];
    this.at = c.kind === 'breaker' && !c.words ? (c.on === false ? 0 : 1) : Number.isInteger(c.at) ? c.at : c.on ? 1 : 0;
    this.g = new THREE.Group();
    this.g.position.set(c.x, -c.y, 0);
    this.springs = [];
    this.lamps = [];
    this.dials = [];                // materials lit by the lamps under the rim
    this.domes = [];
    this.sheets = [];               // its dials' pictures
    this.dead = false;
    this.test = false;
    this.dirty = true;
    this.kind.make(this);
    this.first = [this.at, this.inner];                // as the panel is made: a real board gone, it is so again
    if (this.cut) {
      jewels.add(this.cut);
    }
    plate.group.add(this.g);
  }

  // a dial's picture, twice as fine as the screen; drawn anew when the plates have another size
  sheet(mm, paint) {
    const s = { t: sheet(fine(mm)), mm, paint };
    paint(s.t);
    this.sheets.push(s);
    return s.t;
  }

  fit() {
    for (const { t, mm, paint } of this.sheets) {
      const S = fine(mm);
      if (Math.abs(S / t.image.width - 1) > 0.12) {
        t.image.width = t.image.height = S;
        t.dispose();
        paint(t);
      }
    }
  }

  spring(x, k, c, put, small = 0.0004) {
    const s = { x, v: 0, aim: x, k, c, put, small };
    put(x);
    this.springs.push(s);
    return s;
  }

  lamp() {
    const l = { aim: 0, b: 0, since: 0, blinks: 0 };
    this.lamps.push(l);
    return l;
  }

  glass(uniforms) {
    domes.add(uniforms);
    this.domes.push({ u: uniforms, x: 0, y: 0, ax: 0, ay: 0 });
  }

  sound(kind) {
    play(kind, (this.plate.x + this.c.x) / (W / 2) - 1);
  }

  // by a hand: the control goes there, it is heard, and whoever listens is told. Its owner may have a stop for it
  set(to, noise) {
    const i = this.plate.owner.stop?.(this, to) ?? to;
    if (i !== this.at) {
      this.put(i);
      this.sound(noise);
      this.told();
    }
  }

  told() {
    this.plate.owner.hand?.();
    this.plate.owner.alike?.(this);
    this.plate.owner.onset?.(this);
    this.plate.owner.after?.(this);
    this.wake();
  }

  act(v) {
    this.plate.owner.hand?.();
    this.plate.owner.onact?.(this, v);
    this.plate.owner.after?.(this, v);
    this.wake();
  }

  again() {
    const [at, inner] = this.first;
    this.go(at);
    if (inner !== undefined && inner !== this.inner) {
      this.putInner(inner);
    }
  }

  // the panel turns it: no sound
  go(i, ...more) {
    if (i !== this.at) {
      this.put(i, ...more);
      this.dirty = true;
      this.wake();
    }
  }

  wake() {
    wake();
  }

  box() {
    const [x0, y0, x1, y1] = this.kind.box(this.c);
    return [this.c.x + x0, this.c.y + y0, this.c.x + x1, this.c.y + y1];
  }

  free() {
    for (const d of this.domes) {
      domes.delete(d.u);
    }
    jewels.delete(this.cut);
    for (const s of this.sheets) {
      s.t.dispose();
    }
    for (const m of this.dials) {
      m.dispose();
    }
  }
}

// a plate that is scrolled away is not drawn, its needles wait for it
const sight = new IntersectionObserver((all) => {
  for (const { target, isIntersecting } of all) {
    const p = [...plates].find((q) => q.canvas === target);
    if (p) {
      p.near = isIntersecting;
    }
  }
  wake();
}, { rootMargin: '150px' });

export class Plate {
  // list: the deck's controls; x, y, w, h: its place on the deck, mm; owner: who hears what a hand does (onset, onact)
  constructor(owner, name, list, { x, y, w, h, bite }) {
    Object.assign(this, { owner, name, list, x, y, w, h, bite });
    this.canvas = document.createElement('canvas');
    this.canvas.className = `plate ${name}`;
    this.pen = this.canvas.getContext('2d');
    this.group = new THREE.Group();
    this.group.visible = false;
    scene.add(this.group);
    this.cuts = new Cuts();
    this.controls = [];
    this.by = {};
    this.all = true;                // all of it is to be drawn
    this.dead = new Set();
    this.shown = false;
    this.make();
    this.size();
    plates.add(this);
    this.near = true;                                  // on the screen, or nearly
    sight.observe(this.canvas);
  }

  make() {
    const { w, h, list, cuts } = this;
    const shape = this.bite ? bitten(w, h, 0.45 + BEVEL, 1.8, this.bite) : rounded(w, h, 0.45 + BEVEL, 1.8);
    for (const c of list) {
      const kind = KINDS[c.kind];
      cuts.of(c.id, c.x ?? 0, c.kind === 'title' ? 0 : c.y);
      kind.cut?.(c, cuts);
      for (const o of kind.holes?.(c) ?? []) {
        const p = new THREE.Path();
        const [cx, cy] = [c.x + o.x, -(c.y + o.y)];
        if (o.r) {
          p.absarc(cx, cy, o.r, 0, Math.PI * 2, true);
        } else {
          p.moveTo(cx - o.w / 2, cy - o.h / 2);
          p.lineTo(cx - o.w / 2, cy + o.h / 2);
          p.lineTo(cx + o.w / 2, cy + o.h / 2);
          p.lineTo(cx + o.w / 2, cy - o.h / 2);
          p.closePath();
        }
        shape.holes.push(p);
      }
    }
    const spots = [[4, 4], [w - 4, 4], [4, h - 4], [w - 4, h - 4]];
    spots.forEach(([x, y], i) => {
      cuts.of('', x, y).shade(0, 0, 2.5, 4.2);
      const s = screwOf();
      s.position.set(x, -y, 0);
      s.rotation.z = (i * 1.7 + w * 0.13) % Math.PI;
      this.group.add(s);
    });
    this.geo = new THREE.ExtrudeGeometry(shape, { depth: 4, bevelEnabled: true, bevelThickness: BEVEL, bevelSize: BEVEL, bevelSegments: 4, curveSegments: 40 }).translate(0, 0, -4 - BEVEL);
    this.skin = skinTexture().clone();
    this.mat = new THREE.MeshStandardMaterial({ roughness: 0.59, normalMap: this.skin, emissive: '#ffffff', emissiveIntensity: 0 });
    const m = new THREE.Mesh(this.geo, this.mat);
    m.castShadow = m.receiveShadow = true;
    const back = new THREE.Mesh(new THREE.PlaneGeometry(w - 3, h - 3), mat.pit);
    back.position.set(w / 2, -h / 2, -12);
    this.group.add(m, back);
    for (const c of list) {
      if (KINDS[c.kind].make) {
        const o = new Control(this, c);
        this.controls.push(o);
        this.by[c.id] = o;
      }
    }
  }

  // the plate at the screen's size now: its canvas, its place on whole pixels, its paint one to one
  size() {
    const { x, y, w, h, canvas, geo } = this;
    this.k = K;
    this.X = Math.round(x * K);
    this.Y = Math.round(y * K);
    canvas.width = Math.round((x + w) * K) - this.X;
    canvas.height = Math.round((y + h) * K) - this.Y;
    this.place(1 / fineness());
    this.group.position.set(this.X / K, -this.Y / K, 0);
    const p = geo.attributes.position;
    const uv = geo.attributes.uv;
    this.paint?.free();
    this.paint = new Paint(w, h, K, this.cuts);
    for (let i = 0; i < p.count; i++) {
      uv.setXY(i, p.getX(i) * K / this.paint.w, 1 + p.getY(i) * K / this.paint.h);
    }
    uv.needsUpdate = true;
    this.skin.repeat.set(this.paint.w / SKIN_SIZE, this.paint.h / SKIN_SIZE);
    this.skin.needsUpdate = true;
    this.mat.map = this.paint.map;
    this.mat.emissiveMap = this.paint.lamps;
    this.mat.needsUpdate = true;
    this.repaint();
  }

  // where it is on the page: f of the page's pixels to one of its canvas's
  place(f) {
    const { canvas } = this;
    Object.assign(canvas.style, { left: `${this.X * f}px`, top: `${this.Y * f}px`, width: `${canvas.width * f}px`, height: `${canvas.height * f}px` });
  }

  repaint() {
    this.paint.old();
    this.all = true;
  }

  // a key that has another name now: its word is cut anew
  rename(id, text) {
    const c = this.cuts.list.find((o) => o.owner === id && o.text);
    if (c && c.text !== text) {
      c.text = text;
      this.paint.paths = null;
      this.repaint();
      wake();
    }
  }

  painted(night) {
    return this.paint.ready(style, (id) => this.dead.has(id), night);
  }

  // whose letters are dark now, their lamps with them
  darken(ids) {
    const mine = new Set([...this.cuts.list.map((c) => c.owner), ...Object.keys(this.by)].filter((id) => ids.has(id)));
    if (mine.size !== this.dead.size || [...mine].some((id) => !this.dead.has(id))) {
      this.dead = mine;
      for (const o of this.controls) {
        o.dead = mine.has(o.c.id);
      }
      this.repaint();
      wake();
    }
  }

  // the pointer on the plate, mm from its corner, at a height z over it
  point(e, z = 0) {
    const r = this.canvas.getBoundingClientRect();
    const f = this.canvas.width / r.width / K;
    const x = (e.clientX - r.left) * f + this.X / K;
    const y = -((e.clientY - r.top) * f + this.Y / K);
    return [x - (x - FROM[0]) * z / EYE - this.X / K, -(y - (y - FROM[1]) * z / EYE) - this.Y / K];
  }

  // the control there: of two that reach there, the smaller
  under(e) {
    const [x, y] = this.point(e);
    let best = null;
    for (const o of this.controls) {
      const [x0, y0, x1, y1] = o.kind.hit(o.c);
      const [dx, dy] = [x - o.c.x, y - o.c.y];
      if (dx >= x0 && dx <= x1 && dy >= y0 && dy <= y1) {
        const s = (x1 - x0) * (y1 - y0);
        if (!best || s < best.s) {
          best = { o, s };
        }
      }
    }
    return best?.o ?? null;
  }

  show(on) {
    this.shown = on;
    this.canvas.style.visibility = on ? '' : 'hidden';
    if (on) {
      wake();
      ahead();
    }
  }

  // of a board that was closed long ago: what it takes the most room for is let go
  sleep() {
    if (!this.shown) {
      this.paint.sleep();
      this.all = true;
    }
  }

  // drawn at once and not in the next frame: before it slides out
  now() {
    draw(this);
  }

  // the picture of what is there now, over the plate, while the new one comes up from under it
  fade(ms) {
    if (!this.canvas.isConnected || !this.shown) {
      return;
    }
    const old = document.createElement('canvas');
    old.width = this.canvas.width;
    old.height = this.canvas.height;
    old.getContext('2d').drawImage(this.canvas, 0, 0);
    old.className = this.canvas.className;
    old.style.cssText = this.canvas.style.cssText;
    old.style.pointerEvents = 'none';
    this.canvas.after(old);
    old.animate([{ opacity: 1 }, { opacity: 0 }], { duration: ms, easing: 'ease-in-out', fill: 'forwards' }).onfinish = () => old.remove();
  }

  free() {
    plates.delete(this);
    sight.unobserve(this.canvas);
    scene.remove(this.group);
    for (const o of this.controls) {
      o.free();
    }
    this.paint.free();
    this.skin.dispose();
    this.mat.dispose();
    this.geo.dispose();
    this.canvas.remove();
  }
}

/* --- drawing --- */

function drawPiece(p, x0, y0, w, h) {                  // pixels of the plate's canvas
  const [l, t] = [(p.X + x0) / K, -(p.Y + y0) / K];    // the same in millimetres of the deck
  const [r, b] = [l + w / K, t - h / K];
  const n = EYE - 60;
  const f = n / EYE;
  const [ex, ey] = FROM;
  camera.near = n;
  camera.far = EYE + 60;
  camera.projectionMatrix.makePerspective((l - ex) * f, (r - ex) * f, (t - ey) * f, (b - ey) * f, n, EYE + 60);
  camera.projectionMatrixInverse.copy(camera.projectionMatrix).invert();
  const c = renderer.domElement;
  renderer.setViewport(0, 0, w, h);
  renderer.setScissor(0, 0, w, h);
  renderer.render(scene, camera);
  p.pen.clearRect(x0, y0, w, h);
  p.pen.drawImage(c, 0, c.height - h, w, h, x0, y0, w, h);
}

// the shadows round a place on a plate, mm: made once for all that is drawn there, and not again while nothing there moved
let shaded = null;
function shade(p, x, y, moved) {
  if (!moved && shaded?.p === p && shaded.x === x && shaded.y === y && shaded.night === look.night) {
    return;
  }
  shaded = { p, x, y, night: look.night };
  for (const s of look.night ? [flood] : suns) {
    aim(s, p.X / K + x, -p.Y / K - y);
  }
  renderer.shadowMap.needsUpdate = true;
}

const wide = (b) => Math.max(b[2] - b[0], b[3] - b[1]);
const both = (a, b) => [Math.min(a[0], b[0]), Math.min(a[1], b[1]), Math.max(a[2], b[2]), Math.max(a[3], b[3])];

// what is to be drawn, put together by neighbours: each lot has one look of the shadows
function lots(list) {
  const out = [];
  for (const o of list) {
    const box = o.box();
    const lot = out.find((l) => wide(both(l.box, box)) <= PIECE);
    if (lot) {
      lot.box = both(lot.box, box);
      lot.boxes.push(box);
      lot.moved ||= o.dirty;
    } else {
      out.push({ box, boxes: [box], moved: o.dirty });
    }
  }
  return out;
}

function drawBox(p, box, lit) {
  const { width: w, height: h } = p.canvas;
  const [x0, y0] = [Math.max(0, Math.floor(box[0] * K)), Math.max(0, Math.floor(box[1] * K))];
  const [x1, y1] = [Math.min(w, Math.ceil(box[2] * K)), Math.min(h, Math.ceil(box[3] * K))];
  const most = Math.floor(PIECE * K);
  const [nx, ny] = [Math.ceil((x1 - x0) / most), Math.ceil((y1 - y0) / most)];
  for (let j = 0; j < ny; j++) {
    for (let i = 0; i < nx; i++) {
      const [a, b] = [x0 + Math.floor((x1 - x0) * i / nx), y0 + Math.floor((y1 - y0) * j / ny)];
      const [c, d] = [x0 + Math.floor((x1 - x0) * (i + 1) / nx), y0 + Math.floor((y1 - y0) * (j + 1) / ny)];
      if (!lit) {
        shade(p, (a + c) / 2 / K, (b + d) / 2 / K, true);
      }
      drawPiece(p, a, b, c - a, d - b);
    }
  }
}

function draw(p, rest) {
  const some = p.controls.filter((o) => (o.dirty || o.lit) && !(rest && CALM.has(o.c.kind)));
  if (gone || (!p.all && !some.length)) {
    return;
  }
  p.painted(look.night);
  for (const q of plates) {
    q.group.visible = q === p;
  }
  if (p.all) {
    p.controls.forEach((o) => o.fit());
  }
  const night = look.night ? 1 : 0;
  p.mat.emissiveIntensity = 1.2 * night;
  for (const o of p.controls) {
    o.light?.(night);
    for (const m of o.dials) {
      m.emissive.set(style.core);
      m.emissiveIntensity = 0.8 * night;
    }
  }
  p.group.updateMatrixWorld(true);
  const size = some.map((o) => o.box()).reduce((s, b) => s + (b[2] - b[0]) * (b[3] - b[1]), 0);
  if (p.all || size > p.w * p.h * 0.8) {
    drawBox(p, [0, 0, p.w + 1, p.h + 1]);
  } else {
    for (const lot of lots(some)) {
      const fits = wide(lot.box) <= PIECE;
      if (fits) {
        shade(p, (lot.box[0] + lot.box[2]) / 2, (lot.box[1] + lot.box[3]) / 2, lot.moved);
      }
      lot.boxes.forEach((b) => drawBox(p, b, fits));
    }
  }
  const whole = p.all;
  p.all = false;
  for (const o of whole ? p.controls : some) {
    o.dirty = o.lit = false;
  }
}

const BLINK = 620;                  // ms
const CALM = new Set(['gauge', 'rose', 'strip', 'clock', 'horizon', 'heading', 'drums', 'flag']);
const EVERY = 48;
let calm = 0;
let running = false;
let last = 0;

// one control moved on by dt seconds. true: it is still on its way
function step(o, dt, now, shown) {
  let busy = false;
  const steps = Math.ceil(dt / 0.005);
  for (const s of o.springs) {
    if (s.x === s.aim && s.v === 0) {
      continue;
    }
    for (let i = 0; i < steps; i++) {
      s.v += ((s.aim - s.x) * s.k - s.v * s.c) * dt / steps;
      s.x += s.v * dt / steps;
      s.stop?.(s);
    }
    if (Math.abs(s.x - s.aim) < s.small && Math.abs(s.v) < s.small * 20) {
      s.x = s.aim;
      s.v = 0;
    }
    s.put(s.x);
    o.dirty = busy = true;
  }
  for (const l of o.lamps) {
    const since = now - l.since;
    const blinks = l.aim && !o.test && since < BLINK * l.blinks;
    const to = l.aim && !(blinks && since % BLINK > BLINK * 0.58) ? 1 : 0;
    if (l.b !== to) {                                  // a filament takes a moment to heat and longer to cool
      const d = dt / (to > l.b ? 0.05 : 0.14);
      l.b = to > l.b ? Math.min(to, l.b + d) : Math.max(to, l.b - d);
      o.lit = busy = true;                             // brighter, but nothing moved: the shadows are as they were
    }
    busy ||= blinks && shown;                          // where nobody sees it, it need not blink
  }
  for (const g of o.domes) {
    if (Math.abs(g.ax - g.x) + Math.abs(g.ay - g.y) > 0.01) {
      const k = 1 - Math.exp(-dt * 7);
      g.x += (g.ax - g.x) * k;
      g.y += (g.ay - g.y) * k;
      g.u.aim.value.set(g.x, -g.y);
      o.lit = busy = true;
    }
  }
  return busy;
}

function frame(now) {
  if (gone) {                                          // the graphics card took the picture away: on when it gives it back
    running = false;
    return;
  }
  const from = performance.now();
  const dt = Math.min(0.25, (now - last) / 1000 || 0.016);
  last = now;
  let busy = false;
  const night = look.night ? 1 : 0;
  const rest = now - calm < EVERY;
  const slow = Math.min(0.25, (now - calm) / 1000);
  if (!rest) {
    calm = now;
  }
  for (const p of plates) {
    if (p.shown && !p.near) {
      continue;
    }
    for (const o of p.controls) {
      if (CALM.has(o.c.kind)) {
        if (rest) {
          busy ||= o.springs.some((s) => s.x !== s.aim || s.v !== 0) || o.domes.some((g) => Math.abs(g.ax - g.x) + Math.abs(g.ay - g.y) > 0.01) || o.dirty || o.lit;
        } else {
          busy = step(o, slow, now, p.shown) || busy;
        }
        continue;
      }
      if (o.lamps.length) {
        o.light?.(night);                              // says what its lamps are to be
      }
      busy = step(o, dt, now, p.shown) || busy;
    }
    if (p.shown) {
      draw(p, rest);
    }
  }
  if (busy) {
    requestAnimationFrame(frame);
  } else {
    running = false;
  }
}

export function wake() {
  if (!running) {
    running = true;
    last = performance.now();
    requestAnimationFrame(frame);
  }
}

// all that is shown, now and not in the next frame: before a plate slides out
export function drawNow() {
  for (const p of plates) {
    if (p.shown) {
      draw(p);
    }
  }
}

/* --- what the page asks for --- */

// later: the window is being pulled to a size. Till it stays, the plates are only stretched
let pulled = 0;
export function scale(k, later) {                      // k: the page's pixels to a millimetre
  clearTimeout(pulled);
  const to = k * fineness();
  if (later || to === K) {
    for (const p of plates) {
      p.place(k / K);
    }
    if (to !== K) {
      pulled = setTimeout(() => scale(k), 150);
    }
    return;
  }
  K = to;
  const side = Math.ceil(PIECE * K) + 2;
  renderer.setSize(side, side, false);
  for (const p of plates) {
    p.size();
  }
  wake();
}
renderer.setSize(Math.ceil(PIECE * K) + 2, Math.ceil(PIECE * K) + 2, false);
renderer.setScissorTest(true);

export function dress(change) {
  const same = Object.entries(change).every(([k, v]) => look[k] === v);
  if (same) {
    return;
  }
  for (const p of plates) {
    p.fade(700);
  }
  const paint = change.style && change.style !== look.style;
  Object.assign(look, change);
  style = STYLES[look.style];
  relight();
  for (const p of plates) {
    if (paint) {
      p.repaint();
    }
    p.all = true;
  }
  drawNow();
  ahead();
}

// the letters' light of what is out, painted while nobody waits, a plate at a time: then the first night comes at once
let going = false;
function ahead() {
  if (going) {
    return;
  }
  going = true;
  idle(() => {
    going = false;
    for (const p of plates) {
      if (p.shown && p.painted(true)) {
        ahead();
        return;
      }
    }
  });
}

// the pictures of a board that will be opened in a moment: a hand is over it. One at a time, while nobody waits
export function paintAhead(list) {
  const p = list.find((q) => !q.paint.day);
  if (p) {
    idle(() => {
      p.painted(look.night);
      paintAhead(list);
    });
  }
}

// the shaders made ready while nobody waits for them. night: the other light's, not the one that burns
export async function warm(other) {
  const lights = (night) => { flood.visible = !!night; suns.forEach((s) => { s.visible = !night; }); };
  for (const p of plates) {
    p.group.visible = true;
  }
  lights(other ? !look.night : look.night);
  const made = renderer.compileAsync(scene, camera);
  lights(look.night);
  shaded = null;
  await made;
}

// a graphics card may take a page's pictures away: another program wants it, a laptop slept. All is drawn again when it is back
let gone = false;
renderer.domElement.addEventListener('webglcontextlost', () => { gone = true; });
renderer.domElement.addEventListener('webglcontextrestored', () => {
  gone = false;
  mirrors.day = mirrors.night = mirrors.cut = null;
  pmrem = new THREE.PMREMGenerator(renderer);
  shaded = null;
  relight();
  for (const p of plates) {
    p.all = true;
  }
  wake();
});

relight();
