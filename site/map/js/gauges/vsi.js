// The vertical speed indicator of the plane card's panel (panel.js), as an airliner's: 0 at nine o'clock, a climb
// turns the pointer up, a descent down, the scale spread wide near 0 and pressed together towards 6,000 ft a minute
// (or 30 m/s). ADS-B sends the rate of climb from the barometer. A servo instrument: when its data fails a red flag
// shows in the small window.

import { PAL, DEG, letters, atLeast, readable, Glass, drawPointer } from './glass.js';
import { windowOf, cutWindow, drawBarFlag } from './drums.js';
import { MS } from './air.js';

// how far round from nine o'clock a rate (ft a minute) puts the pointer, in degrees
const POINTS = [[0, 0], [500, 40], [1000, 75], [2000, 115], [4000, 150], [6000, 170]];

function around(fpm) {
  const a = Math.min(Math.abs(fpm), 6400);
  for (let i = 1; i < POINTS.length; i++) {
    const [v1, d1] = POINTS[i];
    const [v0, d0] = POINTS[i - 1];
    if (a <= v1 || i === POINTS.length - 1) {
      return d0 + (a - v0) * (d1 - d0) / (v1 - v0);
    }
  }
  return 0;
}

// the pointer's angle, clockwise from the top
export function rateAngle(fpm) {
  return (270 + Math.sign(fpm) * around(fpm)) * DEG;
}

// each set of units: how many ft a minute to one, the numerals (value in its units, its words), the ticks as runs of
// [from, to, step], the words
const SCALES = {
  feet: { k: 1, labels: [[500, '.5'], [1000, '1'], [2000, '2'], [4000, '4'], [6000, '6']], ticks: [[100, 1000, 100], [1500, 2000, 500], [3000, 6000, 1000]], unit: '1000 FT/MIN' },
  metric: { k: 1 / MS, labels: [[2, '2'], [5, '5'], [10, '10'], [20, '20'], [30, '30']], ticks: [[1, 10, 1], [15, 30, 5]], unit: 'M/S' },
};

function paintDial(S, Rg, scale, flagWin) {
  const cv = document.createElement('canvas');
  cv.width = S;
  cv.height = S;
  const g = cv.getContext('2d');
  g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
  const px = 1 / Rg;
  const B = 1.45;
  const plate = g.createRadialGradient(-0.3, 0.35, 0.05, 0, 0, 1.05);
  plate.addColorStop(0, '#11233f');
  plate.addColorStop(1, '#050b19');
  g.fillStyle = plate;
  g.beginPath();
  g.arc(0, 0, 1.05, 0, Math.PI * 2);
  g.fill();
  cutWindow(g, flagWin, px);
  g.strokeStyle = PAL.high;
  const tick = (v, major) => {
    for (const sign of [1, -1]) {
      const t = rateAngle(sign * v * scale.k);
      const r0 = major ? 0.80 : 0.875;
      g.lineWidth = (major ? 0.02 : 0.008) * B;
      g.beginPath();
      g.moveTo(Math.sin(t) * r0, Math.cos(t) * r0);
      g.lineTo(Math.sin(t) * 0.935, Math.cos(t) * 0.935);
      g.stroke();
    }
  };
  tick(0, true);
  const majors = scale.labels.map(([v]) => v);
  for (const [from, to, step] of scale.ticks) {
    for (let v = from; v <= to + 0.001; v += step) {
      tick(v, majors.includes(v));
    }
  }
  letters(g, '0', Math.sin(rateAngle(0)) * 0.64, 0, Rg, atLeast(0.19, Rg), PAL.high);
  for (const [v, s] of scale.labels) {
    for (const sign of [1, -1]) {
      const t = rateAngle(sign * v * scale.k);
      letters(g, s, Math.sin(t) * 0.64, Math.cos(t) * 0.64, Rg, atLeast(0.18, Rg), PAL.high);
    }
  }
  // the words grow to be read (glass.js LEAST); a unit too long to grow there goes
  letters(g, 'UP', -0.36, 0.25, Rg, atLeast(0.09, Rg), PAL.dim);
  letters(g, 'DN', -0.36, -0.25, Rg, atLeast(0.09, Rg), PAL.dim);
  letters(g, 'V/S', 0.3, 0.13, Rg, atLeast(0.1, Rg), PAL.dim);
  if (readable(0.075, Rg) || scale.unit.length <= 4) {
    letters(g, scale.unit, 0.3, -0.13, Rg, atLeast(0.075, Rg), PAL.dim);
  }
  return cv;
}

const EMPTY_CODE = `
vec3 deep(vec2 q) {
  return vec3(0.006, 0.014, 0.035);           // nothing under the dial but the flag's dark window
}
`;

export class Vsi {
  constructor(gl, S) {
    this.glass = new Glass(gl, S, EMPTY_CODE, [0.94, 0.2]);
    this.flagWin = windowOf(0.17, -0.33, [{ r: 0.2 }, { r: 0.2 }, { r: 0.2 }]);
    this.setUnits('aviation');
  }

  // the map's units: things.js UNITS; only the metric ones are not feet a minute
  setUnits(set) {
    this.dial = paintDial(this.glass.S, this.glass.Rg, set === 'metric' ? SCALES.metric : SCALES.feet, this.flagWin);
  }

  // the rate (ft a minute), the flag's angle
  draw(fpm, flag) {
    const g = this.glass.fg;
    const S = this.glass.S;
    const Rg = this.glass.Rg;
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.clearRect(0, 0, S, S);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    drawBarFlag(g, flag, this.flagWin, 1 / Rg, Rg, 'V/S');
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.drawImage(this.dial, 0, 0);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    drawPointer(g, rateAngle(fpm), 1 / Rg, Rg, 1.45, 0.9);
    this.glass.draw();
  }
}
