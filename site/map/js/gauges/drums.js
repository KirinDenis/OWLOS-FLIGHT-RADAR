// Drums that roll in a window under a dial, as in a counter: the altimeter's thousands, its pressure setting, the
// airspeed indicator's Mach (panel.js). One paint for all of them, the windows cut in the dial, the GLSL that draws
// the drums as the deep layer under the glass, and the red bar a failure drops across a window.

import { PAL, FIGURES, letters, leastPx } from './glass.js';

export const SHOW = 0.36;           // a window shows this much of a drum's radius above and below its middle
export const DRUM_HALF = 0.19635;   // a drum's half width per unit of its radius: its cells keep the shape they are painted in
export const GAP = 0.01;            // between two drums

// the low-altitude stripes: yellow and night, at 45 degrees
function stripes(g, x, y, w, h) {
  g.save();
  g.beginPath();
  g.rect(x, y, w, h);
  g.clip();
  g.fillStyle = PAL.close;
  g.fillRect(x, y, w, h);
  g.fillStyle = '#0a1426';
  const band = w * 0.2;
  for (let t = -h; t < w; t += 2 * band) {
    g.beginPath();
    g.moveTo(x + t, y + h);
    g.lineTo(x + t + band, y + h);
    g.lineTo(x + t + band + h, y);
    g.lineTo(x + t + h, y);
    g.closePath();
    g.fill();
  }
  g.restore();
}

// the drums' paint: two strips side by side, ten cells of cell pixels each up them, 0 at the bottom. The left strip
// is plain digits, the right one the ten-thousands drum's: stripes where its 0 would be. Painted as big as a drum
// shows it: the screen draws the digits at their own size, sharp and as bright as the dial's figures. Painted big and
// brought down twenty times, as they once were, their strokes came out thin and grey
export function paintDigits(cell) {
  const W = Math.round(cell * 0.625);         // a cell's shape on the drum: 2 x DRUM_HALF wide for 2 sin 18 high
  const H = 10 * cell;
  const cv = document.createElement('canvas');
  cv.width = 2 * W;
  cv.height = H;
  const g = cv.getContext('2d');
  g.fillStyle = '#081226';
  g.fillRect(0, 0, 2 * W, H);
  g.fillStyle = PAL.high;
  g.textAlign = 'center';
  g.textBaseline = 'alphabetic';
  g.font = `600 ${Math.round(cell * 0.92)}px ${FIGURES}`;
  const m = g.measureText('0');
  const lift = (m.actualBoundingBoxAscent - m.actualBoundingBoxDescent) / 2;
  for (let strip = 0; strip < 2; strip++) {
    for (let k = 0; k < 10; k++) {
      const top = H - (k + 1) * cell;
      if (strip === 1 && k === 0) {
        stripes(g, W, top + cell * 0.1, W, cell * 0.8);   // short of the cell's ends: no sliver of it shows under a 1
      } else {
        g.fillText(String(k), strip * W + W / 2, Math.round(top + cell / 2 + lift));
      }
    }
  }
  return cv;
}

// a window of drums side by side, from x0 at height y: each drum's radius and its paint (1: stripes for its 0)
export function windowOf(x0, y, specs) {
  const w = { slots: [], drums: [], x0: x0, x1: x0, y0: y, y1: y, y: y };
  for (const s of specs) {
    const hw = s.r * DRUM_HALF;
    const top = s.r * SHOW;
    w.drums.push({ x: w.x1 + GAP / 2 + hw, y: y, hw: hw, r: s.r, kind: s.kind || 0 });
    w.slots.push({ x0: w.x1, x1: w.x1 + GAP + 2 * hw, y0: y - top, y1: y + top });
    w.x1 += GAP + 2 * hw;
    w.y0 = Math.min(w.y0, y - top);
    w.y1 = Math.max(w.y1, y + top);
  }
  return w;
}

// a window's width for drums of these radii, to centre it
// a drum's radius, made big enough that its digits read (glass.js LEAST): a digit's paint is 0.92 of its cell, and a
// cell, 36 degrees of the drum, shows 2 sin 18 = 0.618 of its radius high in the window's middle
export function drumAtLeast(r, Rg) {
  return Math.max(r, leastPx() / (0.92 * 0.618 * Rg));
}

export function widthOf(radii) {
  let w = 0;
  for (const r of radii) {
    w += GAP + 2 * r * DRUM_HALF;
  }
  return w;
}

// a window's outline: along the tops of its slots, then back along their bottoms
export function windowPath(g, w) {
  g.beginPath();
  for (const s of w.slots) {
    g.lineTo(s.x0, s.y1);
    g.lineTo(s.x1, s.y1);
  }
  for (let i = w.slots.length - 1; i >= 0; i--) {
    g.lineTo(w.slots[i].x1, w.slots[i].y0);
    g.lineTo(w.slots[i].x0, w.slots[i].y0);
  }
  g.closePath();
}

// cut a window through a dial and give it a lip: its shadow on the drums under the top and the left edge, and a bevel
// round it, dark where the edge faces away from the light and pale where it faces it
export function cutWindow(g, w, px) {
  g.globalCompositeOperation = 'destination-out';
  windowPath(g, w);
  g.fill();
  g.globalCompositeOperation = 'source-over';
  g.save();
  windowPath(g, w);
  g.clip();
  for (const s of w.slots) {
    const top = g.createLinearGradient(0, s.y1, 0, s.y1 - 0.07);
    top.addColorStop(0, 'rgba(0, 3, 10, 0.85)');
    top.addColorStop(1, 'rgba(0, 3, 10, 0)');
    g.fillStyle = top;
    g.fillRect(s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0);
    const low = g.createLinearGradient(0, s.y0, 0, s.y0 + 0.035);
    low.addColorStop(0, 'rgba(0, 3, 10, 0.5)');
    low.addColorStop(1, 'rgba(0, 3, 10, 0)');
    g.fillStyle = low;
    g.fillRect(s.x0, s.y0, s.x1 - s.x0, s.y1 - s.y0);
  }
  const left = g.createLinearGradient(w.x0, 0, w.x0 + 0.04, 0);
  left.addColorStop(0, 'rgba(0, 3, 10, 0.6)');
  left.addColorStop(1, 'rgba(0, 3, 10, 0)');
  g.fillStyle = left;
  g.fillRect(w.x0, w.y0, w.x1 - w.x0, w.y1 - w.y0);
  g.restore();
  const bevel = g.createLinearGradient(w.x0, w.y1, w.x1, w.y0);
  bevel.addColorStop(0, '#000208');
  bevel.addColorStop(1, '#4a6286');
  g.strokeStyle = bevel;
  g.lineWidth = 2.2 * px;
  windowPath(g, w);
  g.stroke();
}

// the failure flag of a window: a red bar that swings down from under the dial across it
export function drawBarFlag(g, a, w, px, Rg, text) {
  const reach = 0.30;
  const len = w.x1 - w.x0 + 0.04;
  const h = (w.y1 - w.y0) * 0.4;
  g.save();
  windowPath(g, w);
  g.clip();
  g.translate(w.x0 - reach, w.y);
  g.rotate(a);
  g.shadowColor = 'rgba(0, 0, 0, 0.55)';
  g.shadowBlur = 0.03 * Rg;
  g.shadowOffsetX = 0.012 * Rg;
  g.shadowOffsetY = 0.02 * Rg;
  const paint = g.createLinearGradient(0, h, 0, -h);
  paint.addColorStop(0, '#ff6b5e');
  paint.addColorStop(1, '#c41e28');
  g.fillStyle = paint;
  g.fillRect(reach - 0.02, -h, len, 2 * h);
  g.shadowColor = 'transparent';
  g.strokeStyle = 'rgba(60, 0, 0, 0.85)';
  g.lineWidth = 1.2 * px;
  g.strokeRect(reach - 0.02, -h, len, 2 * h);
  // its word no smaller than LEAST where the bar has room for it
  letters(g, text, reach - 0.02 + len / 2, 0, Rg, Math.min(1.6 * h, Math.max(Math.min(h * 1.25, 0.1), leastPx() / Rg)), PAL.high);
  g.restore();
}

export const DRUM_CODE = `
uniform sampler2D uDigits;
uniform vec4 uDrum[12];       // a drum: x and y of its middle, half its width, its radius (glass radii); radius 0 is none
uniform vec2 uTurn[12];       // what it shows in the window's middle (0..10), and its paint: 0 digits, 1 stripes for its 0

// the drums under the dial at q: a digit every 36 degrees round each, the next one up above it
vec3 deep(vec2 q) {
  vec3 col = vec3(0.006, 0.014, 0.035);       // the dark inside the case, between the drums
  for (int i = 0; i < 12; i++) {
    vec4 d = uDrum[i];
    vec2 l = q - d.xy;
    if (d.w > 0.0 && abs(l.x) < d.z && abs(l.y) < 0.92 * d.w) {
      float v = l.y / d.w;
      float s = uTurn[i].x + asin(v) * 10.0 / (2.0 * PI);
      vec2 uv = vec2((uTurn[i].y + 0.5 + 0.5 * l.x / d.z) * 0.5, fract((s + 0.5) / 10.0));   // round: its 9 meets its 0
      vec3 c = texture2D(uDigits, uv).rgb;
      // the drum turns away from the eye above and below its middle, and its rims are in the shade
      float face = sqrt(1.0 - v * v);
      float rim = smoothstep(0.75, 1.0, abs(l.x) / d.z);
      col = c * (0.15 + 0.85 * face + 0.08 * v) * (1.0 - 0.5 * rim);
    }
  }
  return col;
}
`;

// a set of drums on one glass: the digits' paint, where each drum is, and each frame what they show
export class DrumSet {
  constructor(glass) {
    this.glass = glass;
    this.cell = 0;
    this.drums = [];
    this.turns = new Float32Array(24);
  }

  // the windows' drums, in the order their values will come. The digits painted for the biggest drum, as many pixels
  // high as its cell shows in the window's middle (the dome magnifies it by 1 / deepK[0]): a smaller drum takes them a
  // little smaller. No mipmaps for a paint seen at its own size, so its sides need not be powers of two, and a drum
  // goes round in the GLSL (fract)
  place(windows) {
    this.glass.use();
    this.drums = [];
    let biggest = 0;
    for (const w of windows) {
      for (const d of w.drums) {
        this.drums.push(d);
        biggest = Math.max(biggest, d.r);
      }
    }
    const cell = Math.max(8, Math.round((2 * Math.sin(18 * Math.PI / 180) * biggest * this.glass.Rg) / this.glass.deepK[0]));
    if (cell !== this.cell) {
      this.cell = cell;
      const gl = this.glass.gl;
      if (this.glass.tex[0]) {
        gl.deleteTexture(this.glass.tex[0]);
      }
      this.glass.texture(0, 'uDigits', paintDigits(cell), false);
    }
    const place = new Float32Array(48);
    for (let i = 0; i < this.drums.length; i++) {
      const d = this.drums[i];
      place.set([d.x, d.y, d.hw, d.r], i * 4);
    }
    this.glass.gl.uniform4fv(this.glass.loc('uDrum[0]'), place);
  }

  // what each drum shows, in the same order
  turn(values) {
    this.glass.use();
    for (let i = 0; i < this.drums.length; i++) {
      this.turns[i * 2] = values[i];
      this.turns[i * 2 + 1] = this.drums[i].kind;
    }
    this.glass.gl.uniform2fv(this.glass.loc('uTurn[0]'), this.turns);
  }
}

// a counter's drums for a value, the highest first: the lowest turns smoothly with the value,
// a higher one only while every drum below it rolls from 9 to 0
export function odometer(value, n) {
  const v = Math.max(0, value);
  const low = v % 10;
  const roll = Math.max(0, low - 9);
  const out = [low];
  let carry = true;
  for (let j = 1; j < n; j++) {
    carry = carry && Math.floor(v / Math.pow(10, j - 1)) % 10 === 9;
    out.unshift(Math.floor(v / Math.pow(10, j)) % 10 + (carry ? roll : 0));
  }
  return out;
}
