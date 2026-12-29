// What is painted on the instruments: a dial's marks and figures, the compass cards, the clock, the horizon's ball. One
// picture serves by day and by night: the paint that shows is what the lamps under the rim light up.
import * as THREE from '../map/vendor/three/three.module.min.js';

const FACE = 'Bahnschrift, "DIN Alternate", Roboto, "Segoe UI", sans-serif';
const RAD = Math.PI / 180;
const INK = '#f1eee5';
const SOFT = '#aeb9c4';

export function sheet(S) {
  const c = document.createElement('canvas');
  c.width = c.height = S;
  const t = new THREE.CanvasTexture(c);
  t.colorSpace = THREE.SRGBColorSpace;
  t.anisotropy = 4;
  return t;
}

// a pen with the dial's middle at 0, 0 and its glass's edge at 1, y down
function pen(t) {
  const S = t.image.width;
  const g = t.image.getContext('2d');
  g.setTransform(1, 0, 0, 1, 0, 0);
  g.fillStyle = '#0b0c0f';
  g.fillRect(0, 0, S, S);
  g.setTransform(S / 2, 0, 0, S / 2, S / 2, S / 2);
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  g.lineCap = 'butt';
  return g;
}

const LEAST = 7.5;                  // the smallest letters, the screen's pixels: under that they are only grey
function say(g, s, x, y, size, color = INK, weight = 600) {
  size = Math.max(size, LEAST * (window.devicePixelRatio || 1) / (g.canvas.width / 4));
  g.save();
  g.translate(x, y);
  g.scale(size / 100, size / 100);                     // a font has whole pixels: drawn big, shown small
  g.font = `${weight} 100px ${FACE}`;
  g.fillStyle = color;
  g.fillText(s, 0, 6, 200 * Math.sqrt(Math.max(0.1, 0.86 - y * y)) / size);   // no wider than the dial is there
  g.restore();
}

function ray(g, deg, r0, r1, w, color = INK) {
  const [s, c] = [Math.sin(deg * RAD), -Math.cos(deg * RAD)];
  g.strokeStyle = color;
  g.lineWidth = w;
  g.beginPath();
  g.moveTo(s * r0, c * r0);
  g.lineTo(s * r1, c * r1);
  g.stroke();
}

function arc(g, a0, a1, r, w, color) {
  g.strokeStyle = color;
  g.lineWidth = w;
  g.beginPath();
  g.arc(0, 0, r, (a0 - 90) * RAD, (a1 - 90) * RAD);
  g.stroke();
}

export const sweep = (v, full) => (full ? 360 * v : -125 + 250 * v);

// where a value stands among the figures of a dial, 0 to 1: they need not be evenly far apart
export function amongst(marks, v) {
  const m = marks.map(Number);
  if (v <= m[0]) {
    return Math.max(-0.03, (v - m[0]) / (m[1] - m[0]) / (m.length - 1));
  }
  for (let i = 1; i < m.length; i++) {
    if (v <= m[i]) {
      return (i - 1 + (v - m[i - 1]) / (m[i] - m[i - 1])) / (m.length - 1);
    }
  }
  return 1.03;
}

const ZONES = {
  wifi: [['#e2231a', 0, 1 / 6], ['#f0a818', 1 / 6, 1 / 3], ['#2fae4a', 1 / 3, 1]],
  memory: [['#e2231a', 0, 0.16], ['#f0a818', 0.16, 0.3], ['#2fae4a', 0.3, 1]],
  answer: [['#2fae4a', 0, 0.3], ['#f0a818', 0.3, 0.6], ['#e2231a', 0.6, 1]],
  t_dial: [['#3a7dff', 0, 0.43], ['#37c6d8', 0.43, 0.57], ['#2fae4a', 0.57, 0.79], ['#f0a818', 0.79, 0.9], ['#e2231a', 0.9, 1]],
  humid: [['#f0a818', 0, 0.3], ['#2fae4a', 0.3, 0.6], ['#3a7dff', 0.6, 1]],
  f_climb: [],
  sun: [['#27408f', 0, 0.35], ['#7a5cc8', 0.35, 0.5], ['#f0a818', 0.5, 0.6], ['#ffe27a', 0.6, 1]],
};

// a needle's dial. marks: its figures; R: the glass's radius, mm: a small dial has bigger figures
export function gaugeFace(t, c, marks, name, unit, R) {
  const g = pen(t);
  const big = R > 30;
  const n = marks.length;
  const step = c.full ? 1 / n : 1 / (n - 1);
  for (const [color, a, b] of ZONES[c.id] ?? []) {
    arc(g, sweep(a), sweep(b), 0.955, 0.05, color);
  }
  const fine = R < 20 ? 2 : c.full || big ? 5 : 4;
  for (let i = 0; i < (c.full ? n : n - 1) * fine + (c.full ? 0 : 1); i++) {
    const major = i % fine === 0;
    ray(g, sweep(i * step / fine, c.full), 0.92, major ? 0.77 : 0.85, major ? 0.034 : 0.015);
  }
  const size = big ? 0.165 : R > 23 ? 0.19 : 0.21;
  const every = R < 20 && n > 7 && !c.full ? 2 : 1;      // many figures on a small dial: every other one is written
  marks.forEach((m, i) => {
    if ((n - 1 - i) % every) {
      return;
    }
    const a = sweep(i * step, c.full) * RAD;
    const r = big ? 0.61 : 0.575;
    say(g, m, Math.sin(a) * r, -Math.cos(a) * r, size);
  });
  if (c.full) {
    say(g, name, 0, -0.33, 0.13, SOFT);
  } else {
    const size1 = big ? 0.14 : R < 20 ? 0.24 : 0.165;      // under the hub, and over the gap between the first figure and the last
    say(g, name, 0, name.length > 5 ? (R < 20 && unit ? 0.52 : 0.62) : unit ? 0.46 : R < 20 ? 0.6 : 0.52, name.length > 5 ? size1 * 0.9 : size1, INK);
    say(g, unit, 0, name.length > 5 ? (R < 20 ? 0.75 : 0.78) : 0.68, big ? 0.115 : 0.125, SOFT);
  }
  t.needsUpdate = true;
}

// a card that turns: the heading's, every 5 degrees, or the map's, every 15, which is what its knob steps by
export function cardFace(t, coarse) {
  const g = pen(t);
  for (let d = 0; d < 360; d += coarse ? 15 : 5) {
    const major = coarse ? d % 90 === 0 : d % 10 === 0;
    ray(g, d, 0.955, major ? 0.82 : 0.88, major ? 0.032 : 0.016);
  }
  const names = coarse ? [['N', 0], ['E', 90], ['S', 180], ['W', 270], ['30', 30], ['60', 60], ['120', 120], ['150', 150], ['210', 210], ['240', 240], ['300', 300], ['330', 330]]
    : ['N', '3', '6', 'E', '12', '15', 'S', '21', '24', 'W', '30', '33'].map((s, i) => [s, i * 30]);
  for (const [s, d] of names) {
    const letter = /[NESW]/.test(s);
    g.save();
    g.rotate(d * RAD);
    say(g, s, 0, letter ? -0.68 : coarse ? -0.74 : -0.7, letter ? (coarse ? 0.25 : 0.21) : coarse ? 0.105 : 0.165, s === 'N' ? '#ffb53a' : letter ? INK : coarse ? SOFT : INK);
    g.restore();
  }
  t.needsUpdate = true;
}

export function roseFace(t) {
  const g = pen(t);
  for (let i = 0; i < 32; i++) {
    const major = i % 4 === 0;
    ray(g, i * 11.25, 0.95, major ? 0.8 : 0.88, major ? 0.034 : 0.016);
  }
  [['N', 0], ['E', 90], ['S', 180], ['W', 270]].forEach(([s, d]) => say(g, s, Math.sin(d * RAD) * 0.64, -Math.cos(d * RAD) * 0.64, 0.2, s === 'N' ? '#ffb53a' : INK));
  t.needsUpdate = true;
}

// the moon with its seas, lit from where the sun is: phase 0 new, 0.25 the right half, 0.5 full
const SEAS = [[-0.25, 0.52, 0.27, 0.27], [0.28, 0.47, 0.17, 0.17], [0.47, 0.14, 0.21, 0.18], [0.8, 0.29, 0.07, 0.11], [0.73, -0.08, 0.1, 0.17], [0.55, -0.26, 0.09, 0.09],
  [-0.7, 0.2, 0.17, 0.42], [-0.45, 0.1, 0.2, 0.2], [-0.57, -0.4, 0.1, 0.1], [-0.25, -0.33, 0.2, 0.15], [0, 0.82, 0.4, 0.05], [0.04, 0.06, 0.12, 0.08]];
export function moonFace(t, phase) {
  const S = t.image.width;
  const g = t.image.getContext('2d');
  g.setTransform(1, 0, 0, 1, 0, 0);
  const o = g.createImageData(S, S);
  const a = phase * 2 * Math.PI;
  const [lx, lz] = [Math.sin(a), -Math.cos(a)];
  const r = 0.6;
  const up = 0.12;
  const bump = (x, y) => Math.sin(x * 23 + Math.sin(y * 17) * 1.7) * Math.sin(y * 21 + Math.sin(x * 13) * 2.1);
  for (let j = 0, k = 0; j < S; j++) {
    for (let i = 0; i < S; i++, k += 4) {
      const [px, py] = [(i + 0.5) / S * 2 - 1, 1 - (j + 0.5) / S * 2];
      const [x, y] = [px / r, (py - up) / r];
      const q = x * x + y * y;
      let c = [5 + 5 * (1 + py), 8 + 6 * (1 + py), 16 + 13 * (1 + py)];
      if (q < 1.04) {
        const z = Math.sqrt(Math.max(0, 1 - q));
        let sea = 0;
        for (const [sx, sy, w, h] of SEAS) {
          sea = Math.max(sea, 1 - Math.min(1, Math.max(0, (Math.hypot((x - sx) / w, (y - sy) / h) + 0.16 * bump(x * 0.9, y * 0.9) + 0.07 * bump(x * 2.3, y * 2.1) - 0.45) / 0.95)));
        }
        const ray = Math.exp(-Math.hypot(x + 0.14, y + 0.68) * 5) * 0.3 + 0.1 * Math.max(0, Math.sin(Math.atan2(y + 0.68, x + 0.14) * 9)) * Math.exp(-Math.hypot(x + 0.14, y + 0.68) * 2.4);
        const skin = 0.78 - 0.34 * sea * sea * (3 - 2 * sea) + ray * 0.8 + 0.03 * bump(x * 3.1, y * 2.7);
        const sun = Math.min(1, Math.max(0, (x * lx + z * lz) * 3.2 + 0.08));
        const v = skin * (0.055 + 0.98 * Math.pow(sun, 0.7));
        const edge = Math.min(1, Math.max(0, (1 - Math.sqrt(q)) * r * S / 2 + 0.5));
        c = [c[0] * (1 - edge) + 252 * v * edge, c[1] * (1 - edge) + 246 * v * edge, c[2] * (1 - edge) + 232 * v * edge + 6 * edge];
      }
      o.data.set([...c, 255], k);
    }
  }
  g.putImageData(o, 0, 0);
  g.setTransform(S / 2, 0, 0, S / 2, S / 2, S / 2);
  for (let i = 0; i < 46; i++) {                       // stars, always the same ones
    const [x, y] = [Math.sin(i * 12.9898) * 43758.5453 % 1, Math.sin(i * 78.233) * 24634.6345 % 1];
    if (Math.hypot(x, y + up) > r + 0.06) {
      g.fillStyle = `rgba(230,238,255,${0.25 + 0.5 * Math.abs(x * y)})`;
      g.fillRect(x, y, 0.014, 0.014);
    }
  }
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  const lit = Math.round((1 - Math.cos(a)) * 50);
  const name = lit < 2 ? 'NEW' : lit > 98 ? 'FULL' : phase < 0.5 ? 'WAXING' : 'WANING';
  say(g, `${name} ${lit}%`, 0, 0.665, 0.14);
  t.needsUpdate = true;
}

export function clockFace(t) {
  const g = pen(t);
  for (let i = 0; i < 60; i++) {
    const major = i % 5 === 0;
    ray(g, i * 6, 0.94, major ? 0.8 : 0.88, major ? 0.036 : 0.015);
  }
  for (let i = 1; i <= 12; i++) {
    say(g, String(i), Math.sin(i * 30 * RAD) * 0.64, -Math.cos(i * 30 * RAD) * 0.64, i % 3 ? 0.15 : 0.21, i % 3 ? SOFT : INK);
  }
  say(g, 'UTC', 0, 0.32, 0.13, SOFT);
  t.needsUpdate = true;
}

// the ball: the sky over the ground, a line every five degrees of pitch. The picture is a square patch of its front, 150
// degrees round and 150 up
export const BALL = 150;
export function ballFace(t) {
  const S = t.image.width;
  const g = t.image.getContext('2d');
  const y = (deg) => S / 2 - deg / BALL * S;
  const sky = g.createLinearGradient(0, y(60), 0, y(0));
  sky.addColorStop(0, '#0f4c96');
  sky.addColorStop(1, '#4f9fe0');
  g.fillStyle = sky;
  g.fillRect(0, 0, S, S / 2);
  const ground = g.createLinearGradient(0, y(0), 0, y(-60));
  ground.addColorStop(0, '#8a5a2c');
  ground.addColorStop(1, '#3f2812');
  g.fillStyle = ground;
  g.fillRect(0, S / 2, S, S / 2);
  g.fillStyle = '#f6f8fa';
  g.fillRect(0, S / 2 - S * 0.004, S, S * 0.008);
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  const px = Math.max(S * 0.034, 2 * LEAST);
  const every = px > S * 0.045 ? 20 : 10;              // a small ball: fewer figures, and they can be read
  g.font = `600 ${px}px ${FACE}`;
  for (let d = -45; d <= 45; d += 5) {
    if (d) {
      const w = S * (d % 10 ? 0.045 : 0.10);
      g.fillRect(S / 2 - w, y(d) - S * 0.0028, 2 * w, S * 0.0056);
      if (d % every === 0) {
        g.fillText(Math.abs(d), S / 2 - w - px * 0.94, y(d) + 1);
        g.fillText(Math.abs(d), S / 2 + w + px * 0.94, y(d) + 1);
      }
    }
  }
  t.needsUpdate = true;
}

// the ring round the ball: how far it is banked. Its middle stays clear
export function bankFace(t) {
  const S = t.image.width;
  const g = pen(t);
  arc(g, 0, 360, 0.94, 0.14, '#14171b');
  for (const d of [-60, -45, -30, -20, -10, 0, 10, 20, 30, 45, 60]) {
    ray(g, d, 0.99, d % 30 === 0 ? 0.88 : 0.92, d % 30 === 0 ? 0.03 : 0.016);
  }
  g.globalCompositeOperation = 'destination-out';
  g.beginPath();
  g.arc(0, 0, 0.87, 0, 7);
  g.fill();
  g.globalCompositeOperation = 'source-over';
  t.needsUpdate = true;
  return S;
}

// a shutter's stripes: it is asking
export function stripes(t) {
  const S = t.image.width;
  const g = t.image.getContext('2d');
  g.fillStyle = '#17191c';
  g.fillRect(0, 0, S, S);
  g.fillStyle = '#ffd23a';
  for (let i = -S; i < 2 * S; i += S / 4) {
    g.beginPath();
    g.moveTo(i, S);
    g.lineTo(i + S / 8, S);
    g.lineTo(i + S / 8 + S / 2, 0);
    g.lineTo(i + S / 2, 0);
    g.fill();
  }
  t.needsUpdate = true;
}
