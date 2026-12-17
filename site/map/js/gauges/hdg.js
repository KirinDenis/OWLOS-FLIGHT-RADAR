// The heading indicator of the plane card's panel (panel.js): a compass card that turns under a fixed aeroplane, the
// heading read under the index at the top. A numeral every 30 degrees in tens (N 3 6 E 12 15 S 21 24 W 30 33), a
// tick every 5. The crew's selected heading is a cyan bug on the card's edge. The card lies deeper than the aeroplane:
// the glass bends it more. The board sends the track over the ground, not the heading: the card turns to that.

import { PAL, DEG, letters, leastPx, Glass, drawPennant } from './glass.js';

const CARD = 0.9;                   // the card's radius in glass radii; the fixed ring with its marks lies over the rest
const BEND = [0.93, 0.22];          // how the dome bends the card (glass.js deepK)
const FLAG_PIVOT = [0.80, 0.62];
export const FLAG_HIDDEN = 125 * DEG;
export const FLAG_SHOWN = 215 * DEG;

// the card's paint: N pixels across, its own radius 1, y up; its figures no smaller than least of its radius
function paintCard(N, least) {
  const cv = document.createElement('canvas');
  cv.width = N;
  cv.height = N;
  const g = cv.getContext('2d');
  const R = N / 2;
  g.setTransform(R, 0, 0, -R, R, R);
  const px = 1 / R;
  const disc = g.createRadialGradient(-0.25, 0.3, 0.05, 0, 0, 1);
  disc.addColorStop(0, '#13284a');
  disc.addColorStop(1, '#081329');
  g.fillStyle = disc;
  g.beginPath();
  g.arc(0, 0, 1, 0, Math.PI * 2);
  g.fill();
  g.strokeStyle = PAL.high;
  for (let d = 0; d < 360; d += 5) {
    const t = d * DEG;
    const long = d % 10 === 0;
    g.lineWidth = (long ? 9 : 5) * px * N / 2048;
    const r0 = long ? 0.81 : 0.88;
    g.beginPath();
    g.moveTo(Math.sin(t) * r0, Math.cos(t) * r0);
    g.lineTo(Math.sin(t) * 0.97, Math.cos(t) * 0.97);
    g.stroke();
  }
  const names = { 0: 'N', 90: 'E', 180: 'S', 270: 'W' };
  for (let d = 0; d < 360; d += 30) {
    g.save();
    g.rotate(-d * DEG);                       // the numeral's top towards the card's edge
    const s = names[d] || String(d / 10);
    letters(g, s, 0, 0.64, R, Math.max(names[d] ? 0.22 : 0.18, least), PAL.high);
    g.restore();
  }
  return cv;
}

const CARD_CODE = `
uniform sampler2D uCard;
uniform vec2 uHdg;            // cos, sin of the heading
uniform float uCardR;

// the card at q: turned so the heading stands at the top
vec3 deep(vec2 q) {
  vec2 c = vec2(q.x * uHdg.x + q.y * uHdg.y, -q.x * uHdg.y + q.y * uHdg.x);
  float r = length(c);
  if (r > uCardR) {
    return vec3(0.006, 0.014, 0.035);
  }
  vec3 col = texture2D(uCard, c / uCardR * 0.5 + 0.5, -0.5).rgb;   // a little sharper than its mipmaps: its figures read
  // a flat card under the glass: a little brighter towards the light, its own edge in the shade
  col *= 0.9 + 0.15 * dot(normalize(vec2(-0.6, 0.8)), q) - 0.35 * smoothstep(0.9, 1.0, r / uCardR);
  return col;
}
`;

// the aeroplane: fixed in the middle, amber, nose up, standing off the card so it throws a shadow on it
function planePath(g) {
  g.beginPath();
  g.moveTo(0, 0.34);
  g.lineTo(0.03, 0.27);
  g.lineTo(0.03, 0.08);
  g.lineTo(0.30, -0.02);
  g.lineTo(0.30, -0.07);
  g.lineTo(0.03, -0.04);
  g.lineTo(0.025, -0.22);
  g.lineTo(0.11, -0.28);
  g.lineTo(0.11, -0.32);
  g.lineTo(0, -0.30);
  g.lineTo(-0.11, -0.32);
  g.lineTo(-0.11, -0.28);
  g.lineTo(-0.025, -0.22);
  g.lineTo(-0.03, -0.04);
  g.lineTo(-0.30, -0.07);
  g.lineTo(-0.30, -0.02);
  g.lineTo(-0.03, 0.08);
  g.lineTo(-0.03, 0.27);
  g.closePath();
}

function paintRing(S, Rg) {
  const cv = document.createElement('canvas');
  cv.width = S;
  cv.height = S;
  const g = cv.getContext('2d');
  g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
  const px = 1 / Rg;
  const ring = g.createLinearGradient(-1, 1, 1, -1);
  ring.addColorStop(0, '#0d1b35');
  ring.addColorStop(1, '#050b19');
  g.fillStyle = ring;
  g.beginPath();
  g.arc(0, 0, 1.05, 0, Math.PI * 2);
  g.arc(0, 0, CARD, 0, Math.PI * 2, true);
  g.fill();
  // the card lies deep: the ring's lip throws its shadow on it
  const lip = g.createRadialGradient(0.03, -0.04, CARD - 0.12, 0.01, -0.012, CARD + 0.01);
  lip.addColorStop(0, 'rgba(0, 4, 14, 0)');
  lip.addColorStop(0.6, 'rgba(0, 4, 14, 0.2)');
  lip.addColorStop(1, 'rgba(0, 4, 14, 0.7)');
  g.fillStyle = lip;
  g.beginPath();
  g.arc(0, 0, CARD + px, 0, Math.PI * 2);
  g.fill();
  // a mark every 45 degrees on the ring, and the index at the top the heading is read against: amber, as is all
  // that belongs to the aeroplane
  g.fillStyle = PAL.high;
  for (let d = 45; d < 360; d += 45) {
    if (d % 90 === 0) {
      continue;
    }
    g.save();
    g.rotate(-d * DEG);
    g.beginPath();
    g.moveTo(0, 0.905);
    g.lineTo(-0.03, 0.975);
    g.lineTo(0.03, 0.975);
    g.closePath();
    g.fill();
    g.restore();
  }
  for (const d of [90, 180, 270]) {
    g.save();
    g.rotate(-d * DEG);
    g.fillRect(-0.012, 0.91, 0.024, 0.07);
    g.restore();
  }
  g.fillStyle = PAL.radio;
  g.beginPath();
  g.moveTo(0, 0.86);
  g.lineTo(-0.05, 0.985);
  g.lineTo(0.05, 0.985);
  g.closePath();
  g.fill();
  g.strokeStyle = 'rgba(40, 18, 0, 0.9)';
  g.lineWidth = px;
  g.stroke();
  return cv;
}

// the selected heading's bug: on the card's edge, cyan
function drawBug(g, a, px) {
  g.save();
  g.rotate(-a);
  g.beginPath();
  g.moveTo(-0.07, 0.895);
  g.lineTo(-0.07, 0.80);
  g.lineTo(-0.025, 0.80);
  g.lineTo(0, 0.84);
  g.lineTo(0.025, 0.80);
  g.lineTo(0.07, 0.80);
  g.lineTo(0.07, 0.895);
  g.closePath();
  g.shadowColor = 'rgba(92, 225, 255, 0.7)';
  g.shadowBlur = 0.03 / px;
  g.fillStyle = PAL.wire;
  g.fill();
  g.restore();
}

function drawPlane(g, px, Rg) {
  g.save();
  g.shadowColor = 'rgba(0, 0, 0, 0.6)';
  g.shadowBlur = 0.035 * Rg;
  g.shadowOffsetX = 0.016 * Rg;
  g.shadowOffsetY = 0.03 * Rg;
  g.fillStyle = PAL.radio;
  planePath(g);
  g.fill();
  g.restore();
  g.strokeStyle = 'rgba(40, 18, 0, 0.9)';
  g.lineWidth = 1.2 * px;
  planePath(g);
  g.stroke();
  g.strokeStyle = 'rgba(255, 236, 205, 0.6)';
  g.lineWidth = px;
  g.beginPath();
  g.moveTo(0, 0.3);
  g.lineTo(0, -0.26);
  g.stroke();
}

export class Hdg {
  constructor(gl, S) {
    this.glass = new Glass(gl, S, CARD_CODE, BEND);
    // its figures read (LEAST): on the screen a figure is CARD * Rg of the card's radius, less what the dome squeezes
    // where they stand, its scale's growth there (glass.js under: the deep point is p (k0 + k1 p^2))
    const at = 0.64 * CARD;
    const squeeze = BEND[0] + 3 * BEND[1] * at * at;
    // painted some twice as big as the screen shows it, not more: its figures drawn near their own size stay sharper
    // than ones brought down from a big paint
    const N = Math.min(1024, 2 ** Math.ceil(Math.log2(4 * CARD * this.glass.Rg)));
    this.glass.texture(0, 'uCard', paintCard(N, leastPx() * squeeze / (CARD * this.glass.Rg)), true);
    gl.uniform1f(this.glass.loc('uCardR'), CARD);
    this.ring = paintRing(this.glass.S, this.glass.Rg);
  }

  // the heading and the selected one (degrees; null: none said), the flag's angle
  draw(hdg, bug, flag) {
    const g = this.glass.fg;
    const S = this.glass.S;
    const Rg = this.glass.Rg;
    const px = 1 / Rg;
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.clearRect(0, 0, S, S);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    drawPennant(g, flag, FLAG_PIVOT, px, Rg, 'HDG', 0.11);   // between the card and the ring: folded, the ring hides it
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.drawImage(this.ring, 0, 0);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    if (bug !== null) {
      drawBug(g, (bug - hdg) * DEG, px);
    }
    drawPlane(g, px, Rg);
    this.glass.use();
    this.glass.gl.uniform2f(this.glass.loc('uHdg'), Math.cos(hdg * DEG), Math.sin(hdg * DEG));
    this.glass.draw();
  }
}
