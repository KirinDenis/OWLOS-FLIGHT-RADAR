// A plate's paint and what is cut into it, one pixel of the picture to one pixel of the screen, so that the letters are
// as sharp as the screen can draw them. Two pictures a plate: its colour, and by night the light behind its letters.
import * as THREE from '../map/vendor/three/three.module.min.js';
import { textPath, textWidth } from './letters.js';

const CUTTER = 0.165;               // the cutter's width to a capital's height
const NARROW = 0.84;
const GAP = 2.4;
const APART = 1.8;                  // the screen's pixels between two letters' strokes at least, or they run together
export const CAP = { title: 3.4, name: 3.3, word: 3, fine: 2.6 };   // capitals, mm

const gapAt = (cap, narrow, k) => Math.max(GAP, APART * 10 / (cap * narrow * k));
// a word's breadth, mm, where the screen has k pixels to one
export const wide = (text, cap, narrow = NARROW, k = 3) => textWidth(text, cap, gapAt(cap, narrow, k), narrow);

function canvasOf(w, h) {
  const c = document.createElement('canvas');
  c.width = w;
  c.height = h;
  return c;
}

// the same dice every time
export function dice(seed) {
  let s = seed >>> 0;
  return () => {
    s = (s + 0x6d2b79f5) >>> 0;
    let t = Math.imul(s ^ (s >>> 15), 1 | s);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// noise that repeats every N pixels, blurred to grains about r pixels wide, -1 to 1
function noise(N, r, seed) {
  const rnd = dice(seed);
  let a = new Float32Array(N * N).map(() => rnd() * 2 - 1);
  for (let pass = 0; pass < 2 && r > 0; pass++) {
    for (const [sx, sy] of [[1, 0], [0, 1]]) {
      const b = new Float32Array(N * N);
      for (let y = 0; y < N; y++) {
        for (let x = 0; x < N; x++) {
          let s = 0;
          for (let k = -r; k <= r; k++) {
            s += a[((y + k * sy + N) % N) * N + ((x + k * sx + N) % N)];
          }
          b[y * N + x] = s / (2 * r + 1);
        }
      }
      a = b;
    }
  }
  let most = 0;
  for (const v of a) {
    most = Math.max(most, Math.abs(v));
  }
  return a.map((v) => v / most);
}

const N = 256;
const FINE = noise(N, 0, 11);       // the paint's own skin
const BROAD = noise(N, 6, 23);      // its slow waves

function speckle(field, amount) {
  const c = canvasOf(N, N);
  const g = c.getContext('2d');
  const d = g.createImageData(N, N);
  for (let i = 0; i < field.length; i++) {
    const v = 128 + field[i] * 127;
    d.data.set([v, v, v, 255 * amount], i * 4);
  }
  g.putImageData(d, 0, 0);
  return c;
}
const SKIN = [speckle(FINE, 0.16), speckle(BROAD, 0.11)];

// the skin's slopes, for the light to play on: one small picture for all the plates, repeated
let skin = null;
export function skinTexture() {
  if (!skin) {
    const c = canvasOf(N, N);
    const g = c.getContext('2d');
    const d = g.createImageData(N, N);
    for (let y = 0; y < N; y++) {
      for (let x = 0; x < N; x++) {
        const i = y * N + x;
        const r = y * N + (x + 1) % N;
        const u = ((y + 1) % N) * N + x;
        const nx = -(FINE[r] - FINE[i]) * 0.045 - (BROAD[r] - BROAD[i]) * 0.10;
        const ny = -(FINE[u] - FINE[i]) * 0.045 - (BROAD[u] - BROAD[i]) * 0.10;
        const k = 127.5 / Math.hypot(nx, ny, 1);
        d.data.set([127.5 + nx * k, 127.5 + ny * k, 127.5 + k, 255], i * 4);
      }
    }
    g.putImageData(d, 0, 0);
    skin = new THREE.CanvasTexture(c);
    skin.wrapS = skin.wrapT = THREE.RepeatWrapping;
    skin.anisotropy = 4;
  }
  return skin;
}
export const SKIN_SIZE = N;

// what is cut into a plate, in its millimetres from the upper left corner
export class Cuts {
  constructor() {
    this.list = [];
    this.shades = [];
    this.stripes = [];
    this.owner = null;              // whose cuts come next: dead(owner) puts their light out
    this.x = 0;
    this.y = 0;
  }

  of(owner, x, y) {
    this.owner = owner;
    this.x = x;
    this.y = y;
    return this;
  }

  word(text, x, y, cap = CAP.word, align = 'center', narrow = NARROW) {
    if (!text) {                                       // a thing whose group's title names it
      return this;
    }
    this.list.push({ owner: this.owner, text, x: this.x + x, y: this.y + y, cap, align, narrow, w: cap * CUTTER });
    return this;
  }

  // a line through points x, y, x, y ...
  line(w, ...pts) {
    this.list.push({ owner: this.owner, pts: pts.map((v, i) => v + (i % 2 ? this.y : this.x)), w });
    return this;
  }

  arc(w, x, y, r, a0, a1) {
    this.list.push({ owner: this.owner, arc: [this.x + x, this.y + y, r, a0, a1], w });
    return this;
  }

  // a ray of a dial round x, y: degrees from the top to the right, from radius r0 to r1
  ray(w, x, y, deg, r0, r1) {
    const [s, c] = [Math.sin(deg * Math.PI / 180), -Math.cos(deg * Math.PI / 180)];
    return this.line(w, x + s * r0, y + c * r0, x + s * r1, y + c * r1);
  }

  // what stands on the plate keeps the light from it: round, or square with half sizes
  shade(x, y, r0, r1, a = 0.6) {
    this.shades.push({ x: this.x + x, y: this.y + y, r0, r1, a });
    return this;
  }

  shadeBox(x, y, w, h, a = 0.6) {
    this.shades.push({ x: this.x + x, y: this.y + y, w, h, a });
    return this;
  }

  // yellow and black round what is not to be thrown by accident
  warn(x, y, w, h) {
    this.stripes.push([this.x + x - w / 2, this.y + y - h / 2, w, h]);
    return this;
  }
}

function pathOf(c, k) {
  if (c.text) {
    return textPath(c.text, c.x * k, c.y * k, c.cap * k, c.align, gapAt(c.cap, c.narrow, k), c.narrow);
  }
  const p = new Path2D();
  if (c.arc) {
    const [x, y, r, a0, a1] = c.arc;
    p.arc(x * k, y * k, r * k, (a0 - 90) * Math.PI / 180, (a1 - 90) * Math.PI / 180);
    return p;
  }
  for (let i = 0; i < c.pts.length; i += 2) {
    p[i ? 'lineTo' : 'moveTo'](c.pts[i] * k, c.pts[i + 1] * k);
  }
  return p;
}

// the picture of a plate w by h mm at k pixels a millimetre. dead: whose letters are dark now. It is painted when the plate
// is drawn, not before; the lamps behind its letters when there is a night for them
export class Paint {
  constructor(w, h, k, cuts) {
    this.k = k;
    this.w = Math.round(w * k);
    this.h = Math.round(h * k);
    this.cuts = cuts;
    this.color = canvasOf(1, 1);
    this.light = canvasOf(1, 1);
    this.map = this.texture(this.color);
    this.lamps = this.texture(this.light);
    this.old();
  }

  // what is there is not so any more
  old() {
    this.day = this.night = false;
  }

  // true: something was painted
  ready(style, dead, night) {
    if (this.day && (this.night || !night)) {
      return false;
    }
    this.paths ??= this.cuts.list.map((c) => ({ path: pathOf(c, this.k), w: Math.max(1.15, c.w * this.k), word: !!c.text, owner: c.owner }));
    if (!this.day) {
      this.room(this.color, this.map);
      this.drawColor(style, dead);
      this.day = this.map.needsUpdate = true;
    }
    if (night && !this.night) {
      this.room(this.light, this.lamps);
      this.drawLight(style, dead);
      this.night = this.lamps.needsUpdate = true;
    }
    return true;
  }

  // a canvas at its full size; the picture the graphics card had was of another
  room(c, t) {
    if (c.width !== this.w || c.height !== this.h) {
      c.width = this.w;
      c.height = this.h;
      t.dispose();
    }
  }

  // the plate is not looked at for long: its pictures are let go, and painted again when it is
  sleep() {
    this.old();
    this.paths = null;
    for (const [c, t] of [[this.color, this.map], [this.light, this.lamps]]) {
      c.width = c.height = 1;
      t.dispose();
    }
  }

  texture(c) {
    const t = new THREE.CanvasTexture(c);
    t.colorSpace = THREE.SRGBColorSpace;
    t.generateMipmaps = false;
    t.minFilter = t.magFilter = THREE.LinearFilter;
    return t;
  }

  drawColor(style, dead) {
    const { k, w, h } = this;
    const g = this.color.getContext('2d');
    g.globalCompositeOperation = 'source-over';
    g.globalAlpha = 1;
    g.fillStyle = style.paint;
    g.fillRect(0, 0, w, h);
    g.globalCompositeOperation = 'soft-light';
    for (const s of SKIN) {
      g.fillStyle = g.createPattern(s, 'repeat');
      g.fillRect(0, 0, w, h);
    }
    g.globalCompositeOperation = 'source-over';
    g.strokeStyle = 'rgba(255,255,255,0.10)';          // the edge, rubbed thin
    g.lineWidth = 1.1 * k;
    g.strokeRect(0.8 * k, 0.8 * k, w - 1.6 * k, h - 1.6 * k);
    const rnd = dice(w * 7 + h);
    g.lineCap = 'round';
    g.lineJoin = 'round';
    for (let i = 0; i < w * h / 9000; i++) {           // hair scratches
      const [x, y, a, l] = [rnd() * w, rnd() * h, rnd() * Math.PI, (1 + rnd() * 5) * k];
      g.strokeStyle = `rgba(255,255,255,${0.02 + rnd() * 0.06})`;
      g.lineWidth = 0.5 + rnd() * 0.4;
      g.beginPath();
      g.moveTo(x, y);
      g.lineTo(x + Math.cos(a) * l, y + Math.sin(a) * l);
      g.stroke();
    }
    for (const s of this.cuts.shades) {
      if (s.w) {
        g.save();
        g.filter = `blur(${1.3 * k}px)`;
        g.fillStyle = `rgba(0,0,0,${s.a})`;
        g.fillRect((s.x - s.w / 2 - 0.7) * k, (s.y - s.h / 2 - 0.7) * k, (s.w + 1.4) * k, (s.h + 1.4) * k);
        g.restore();
        continue;
      }
      const p = g.createRadialGradient(s.x * k, s.y * k, s.r0 * k, s.x * k, s.y * k, s.r1 * k);
      p.addColorStop(0, `rgba(0,0,0,${s.a})`);
      p.addColorStop(0.4, `rgba(0,0,0,${s.a * 0.42})`);
      p.addColorStop(1, 'rgba(0,0,0,0)');
      g.fillStyle = p;
      g.beginPath();
      g.arc(s.x * k, s.y * k, s.r1 * k, 0, 7);
      g.fill();
    }
    for (const [x, y, sw, sh] of this.cuts.stripes) {
      g.save();
      g.beginPath();
      g.rect(x * k, y * k, sw * k, sh * k);
      g.rect((x + 1.7) * k, (y + 1.7) * k, (sw - 3.4) * k, (sh - 3.4) * k);
      g.clip('evenodd');
      g.fillStyle = '#b48a1c';
      g.fillRect(x * k, y * k, sw * k, sh * k);
      g.strokeStyle = '#131313';
      g.lineWidth = 1.5 * k;
      for (let d = -sh; d < sw + sh; d += 4.2) {
        g.beginPath();
        g.moveTo((x + d) * k, (y + sh) * k);
        g.lineTo((x + d + sh) * k, y * k);
        g.stroke();
      }
      g.restore();
    }
    // the light comes from the upper left: that wall of a groove is dark, the far edge catches it
    for (const [dx, dy, color, more] of [[0.16, 0.18, 'rgba(255,255,255,0.22)', 0.5], [-0.13, -0.15, 'rgba(0,0,0,0.6)', 0.9]]) {
      g.save();
      g.translate(dx * k, dy * k);
      g.strokeStyle = color;
      for (const c of this.paths) {
        g.lineWidth = c.w + more;
        g.stroke(c.path);
      }
      g.restore();
    }
    g.strokeStyle = style.letter;
    for (const c of this.paths) {
      g.globalAlpha = dead?.(c.owner) ? 0.2 : c.word ? 1 : 0.8;
      g.lineWidth = c.w;
      g.stroke(c.path);
    }
    g.globalAlpha = 1;
  }

  // the lamps behind the plate, seen through the letters only, and the little that leaks into the paint round them
  drawLight(style, dead) {
    const { k, w, h } = this;
    const g = this.light.getContext('2d');
    g.globalCompositeOperation = 'source-over';
    g.globalAlpha = 1;
    g.fillStyle = '#000';
    g.fillRect(0, 0, w, h);
    const one = canvasOf(w, h);
    const o = one.getContext('2d');
    o.lineCap = o.lineJoin = 'round';
    const pass = (color, more, alpha, blur) => {
      o.clearRect(0, 0, w, h);
      o.strokeStyle = color;
      for (const c of this.paths) {
        if (!dead?.(c.owner)) {
          o.globalAlpha = c.word ? 1 : 0.62;
          o.lineWidth = c.w + more;
          o.stroke(c.path);
        }
      }
      g.globalCompositeOperation = 'lighter';
      g.globalAlpha = alpha;
      g.filter = blur ? `blur(${blur * k}px)` : 'none';
      g.drawImage(one, 0, 0);
      g.filter = 'none';
    };
    pass(style.halo, 1.5, 0.34, 1.7);
    pass(style.halo, 0.8, 0.42, 0.5);
    pass(style.core, 0, 1, 0);
    // a few bulbs behind a plate, not a sheet of light: brighter by one, dimmer and redder between two
    g.globalAlpha = 1;
    const far = canvasOf(Math.ceil(w / 4), Math.ceil(h / 4));
    const f = far.getContext('2d');
    f.fillStyle = 'rgb(168,142,122)';
    f.fillRect(0, 0, far.width, far.height);
    const rnd = dice(41);
    for (let i = 0; i < w * h / (k * k) / 900; i++) {
      const [x, y, r] = [rnd() * far.width, rnd() * far.height, (16 + rnd() * 20) * k / 4];
      const s = f.createRadialGradient(x, y, 0, x, y, r);
      s.addColorStop(0, 'rgba(255,255,255,0.85)');
      s.addColorStop(1, 'rgba(255,255,255,0)');
      f.fillStyle = s;
      f.fillRect(x - r, y - r, 2 * r, 2 * r);
    }
    g.globalCompositeOperation = 'multiply';
    g.drawImage(far, 0, 0, w, h);
    g.globalCompositeOperation = 'source-over';
  }

  free() {
    this.map.dispose();
    this.lamps.dispose();
  }
}
