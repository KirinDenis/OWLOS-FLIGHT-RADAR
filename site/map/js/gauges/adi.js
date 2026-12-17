// The attitude indicator of the plane card's panel (panel.js), as a classic one: a ball painted sky and ground turns
// behind a fixed mask; the little aeroplane in the middle stays level with the cockpit, so the horizon tips and climbs
// round it. The ball lies deep under the dome: the glass bends it more than the mask (glass.js). Drawn for a small
// instrument: fewer marks on the ball, thicker, bigger numbers.
// ADS-B sends no pitch and, from the board, no bank: panel.js works them out from the plane's turn and climb.

import { PAL, FIGURES, DEG, letters, leastPx, readable, Glass, drawPennant } from './glass.js';

const WINDOW = 0.74;                    // the mask's round window, in glass radii
const BALL = 1.22;                      // the ball's radius in glass radii: 37 degrees each way show through the window
export const FLAG_HIDDEN = 125 * DEG;   // the flag folded behind the mask
export const FLAG_SHOWN = 215 * DEG;    // the flag across the window
const FLAG_PIVOT = [0.80, 0.62];        // where it turns, under the mask, high right
export const REST = { pitch: -7, roll: 21 };   // where a ball with no data comes to rest

// the ball's paint: x is longitude -90..90, y latitude 90..-90, N pixels each way; its numbers least degrees high or more
function paintBall(N, least) {
  const ppd = N / 180;
  const B = 1.8 * N / 2048;
  const cv = document.createElement('canvas');
  cv.width = N;
  cv.height = N;
  const g = cv.getContext('2d');
  const Y = (lat) => (90 - lat) * ppd;
  const sky = g.createLinearGradient(0, 0, 0, Y(0));
  sky.addColorStop(0, '#0a2548');
  sky.addColorStop(0.62, '#1b5e98');
  sky.addColorStop(1, '#3aa6da');
  g.fillStyle = sky;
  g.fillRect(0, 0, N, Y(0));
  const earth = g.createLinearGradient(0, Y(0), 0, N);
  earth.addColorStop(0, '#6b4420');
  earth.addColorStop(0.4, '#462a10');
  earth.addColorStop(1, '#1d1006');
  g.fillStyle = earth;
  g.fillRect(0, Y(0), N, N - Y(0));
  // the paint stands a little off the ball: a soft dark edge under every line
  g.shadowColor = 'rgba(2, 8, 24, 0.55)';
  g.shadowBlur = 5 * B;
  g.shadowOffsetY = 2 * B;
  g.fillStyle = PAL.high;
  g.fillRect(0, Y(0) - 3 * B, N, 6 * B);
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  g.font = `600 ${Math.round(Math.max(3.4 * 1.6, least) * ppd)}px ${FIGURES}`;
  const gap = 6.8;
  const end = 16;
  for (let lat = -60; lat <= 60; lat += 5) {
    if (lat === 0 || (lat % 10 !== 0 && Math.abs(lat) > 20)) {
      continue;
    }
    g.save();
    g.translate(N / 2, Y(lat));
    g.scale(1 / Math.cos(lat * DEG), 1);      // a line or a number keeps its shape on the sphere
    if (lat % 10 === 0) {
      g.fillRect(-end * ppd, -3 * B, (end - gap) * ppd, 6 * B);
      g.fillRect(gap * ppd, -3 * B, (end - gap) * ppd, 6 * B);
      g.fillText(String(Math.abs(lat)), 0, 2 * B);
    } else {
      g.fillRect(-4 * ppd, -2.2 * B, 8 * ppd, 4.4 * B);
    }
    g.restore();
  }
  return cv;
}

// the aeroplane: fixed, amber, standing off the ball so it throws a shadow on it
function wing(g, s) {
  g.beginPath();
  g.moveTo(s * 0.58, 0.018);
  g.lineTo(s * 0.17, 0.018);
  g.lineTo(s * 0.17, -0.072);
  g.lineTo(s * 0.205, -0.072);
  g.lineTo(s * 0.205, -0.018);
  g.lineTo(s * 0.58, -0.018);
  g.closePath();
}

function drawPlane(g, px, Rg) {
  g.save();
  g.shadowColor = 'rgba(0, 0, 0, 0.6)';
  g.shadowBlur = 0.035 * Rg;
  g.shadowOffsetX = 0.014 * Rg;
  g.shadowOffsetY = 0.026 * Rg;              // device pixels: down and right, away from the light
  g.fillStyle = PAL.radio;
  for (const s of [-1, 1]) {
    wing(g, s);
    g.fill();
  }
  g.beginPath();
  g.arc(0, 0, 0.03, 0, Math.PI * 2);
  g.fill();
  g.restore();
  g.strokeStyle = 'rgba(40, 18, 0, 0.9)';
  g.lineWidth = 1.2 * px;
  for (const s of [-1, 1]) {
    wing(g, s);
    g.stroke();
  }
  g.beginPath();
  g.arc(0, 0, 0.03, 0, Math.PI * 2);
  g.stroke();
  g.strokeStyle = 'rgba(255, 236, 205, 0.7)';
  g.lineWidth = px;
  for (const s of [-1, 1]) {
    g.beginPath();
    g.moveTo(s * 0.575, 0.011);
    g.lineTo(s * 0.212, 0.011);
    g.stroke();
  }
}

function paintFace(g, S, Rg, roll, flag) {
  const B = 1.5;
  g.setTransform(1, 0, 0, 1, 0, 0);
  g.clearRect(0, 0, S, S);
  g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);   // glass radii, y up
  const px = 1 / Rg;
  drawPennant(g, flag, FLAG_PIVOT, px, Rg, 'ATT', 0.12);   // under the mask: it shows only across the window
  // the mask: the face plate round the ball's window
  const plate = g.createLinearGradient(-1, 1, 1, -1);
  plate.addColorStop(0, '#0d1b35');
  plate.addColorStop(1, '#050b19');
  g.fillStyle = plate;
  g.beginPath();
  g.arc(0, 0, 1.3, 0, Math.PI * 2);
  g.arc(0, 0, WINDOW, 0, Math.PI * 2, true);
  g.fill();
  // the ball lies deep: the window's lip throws its shadow on it, widest on the side the light comes from
  const lip = g.createRadialGradient(0.04, -0.05, WINDOW - 0.16, 0.012, -0.015, WINDOW + 0.02);
  lip.addColorStop(0, 'rgba(0, 4, 14, 0)');
  lip.addColorStop(0.6, 'rgba(0, 4, 14, 0.22)');
  lip.addColorStop(1, 'rgba(0, 4, 14, 0.75)');
  g.fillStyle = lip;
  g.beginPath();
  g.arc(0, 0, WINDOW + px, 0, Math.PI * 2);
  g.fill();
  // the bank scale, fixed on the plate, zero at the bottom: short marks at 10, 20 and 45, long ones at 30 and 60
  g.strokeStyle = PAL.high;
  for (const a of [10, 20, 30, 45, 60]) {
    for (const sgn of [-1, 1]) {
      const t = sgn * a * DEG;
      const big = a === 30 || a === 60;
      const r2 = big ? 0.875 : 0.83;
      g.lineWidth = (big ? 3 : 2) * B * px;
      g.beginPath();
      g.moveTo(Math.sin(t) * 0.77, -Math.cos(t) * 0.77);
      g.lineTo(Math.sin(t) * r2, -Math.cos(t) * r2);
      g.stroke();
      if (big && readable(0.12, Rg)) {          // at the rim, with no room to grow: on a small dial they go
        letters(g, String(a), Math.sin(t) * 0.935, -Math.cos(t) * 0.935, Rg, 0.12, PAL.high);
      }
    }
  }
  // the zero index and the wings-level marks: the aeroplane's own, fixed, amber
  g.beginPath();
  g.moveTo(0, -0.78);
  g.lineTo(-0.045, -0.875);
  g.lineTo(0.045, -0.875);
  g.closePath();
  g.strokeStyle = PAL.radio;
  g.lineWidth = 1.6 * B * px;
  g.stroke();
  g.fillStyle = PAL.radio;
  g.globalAlpha = 0.85;
  g.fillRect(0.75, -0.012, 0.11, 0.024);
  g.fillRect(-0.86, -0.012, 0.11, 0.024);
  g.globalAlpha = 1;
  // the bank pointer turns with the ball: in a right bank it runs right, towards the low wing
  g.save();
  g.rotate(roll);
  g.beginPath();
  g.moveTo(0, -0.775);
  g.lineTo(-0.042, -0.69);
  g.lineTo(0.042, -0.69);
  g.closePath();
  g.shadowColor = 'rgba(92, 225, 255, 0.8)';
  g.shadowBlur = 0.03 * Rg;
  g.fillStyle = PAL.wire;
  g.fill();
  g.restore();
  drawPlane(g, px, Rg);
}

const BALL_CODE = `
uniform sampler2D uBall;
uniform float uBallR;
uniform vec2 uPitch;          // cos, sin
uniform vec2 uRoll;           // cos, sin; a right bank is positive

// the ball at q (glass radii, y up): undo the roll, then the pitch, and read the paint at that latitude and longitude
vec3 deep(vec2 q) {
  float R = uBallR;
  vec3 s = vec3(q, sqrt(max(R * R - dot(q, q), 0.0))) / R;
  vec3 a = vec3(s.x * uRoll.x + s.y * uRoll.y, -s.x * uRoll.y + s.y * uRoll.x, s.z);
  vec3 b = vec3(a.x, a.y * uPitch.x + a.z * uPitch.y, -a.y * uPitch.y + a.z * uPitch.x);
  vec2 uv = vec2(atan(b.x, b.z) / PI + 0.5, asin(clamp(b.y, -1.0, 1.0)) / PI + 0.5);
  vec3 c = texture2D(uBall, uv, -0.5).rgb;   // a little sharper than its mipmaps: its figures read
  // a satin ball lit from high left: brighter there, a soft gloss, darker towards the low right
  vec3 Lb = normalize(vec3(-0.35, 0.5, 0.8));
  float d = dot(s, Lb);
  float gloss = pow(max(dot(2.0 * s.z * s - vec3(0.0, 0.0, 1.0), Lb), 0.0), 30.0);
  return c * (0.52 + 0.56 * d) + vec3(0.75, 0.88, 1.0) * gloss * 0.10;
}
`;

export class Adi {
  constructor(gl, S) {
    this.glass = new Glass(gl, S, BALL_CODE, [0.92, 0.24]);
    // a degree near the middle shows BALL * Rg * DEG pixels: the numbers no smaller than LEAST
    this.glass.texture(0, 'uBall', paintBall(1024, leastPx() / (BALL * this.glass.Rg * DEG)), true);
    gl.uniform1f(this.glass.loc('uBallR'), BALL);
  }

  // pitch and roll in radians, a right bank positive; the flag's angle
  draw(pitch, roll, flag) {
    const gl = this.glass.gl;
    paintFace(this.glass.fg, this.glass.S, this.glass.Rg, roll, flag);
    this.glass.use();
    gl.uniform2f(this.glass.loc('uPitch'), Math.cos(pitch), Math.sin(pitch));
    gl.uniform2f(this.glass.loc('uRoll'), Math.cos(roll), Math.sin(roll));
    this.glass.draw();
  }
}
