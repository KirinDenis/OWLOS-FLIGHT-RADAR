// The airspeed indicator of the plane card's panel (panel.js), as an airliner's: one pointer for the indicated airspeed
// on a scale spread wide at the low speeds and pressed together above 250 kt; a red and white pointer for the most the
// type may fly (its Vmo, or above the height where the two meet the speed its Mmo is there); the Mach number on drums
// under the dial. The board sends the indicated airspeed and the Mach when its source has them; where it does not,
// panel.js works them out from the ground speed and the wind.

import { PAL, DEG, letters, atLeast, readable, Glass, drawPointer } from './glass.js';
import { DRUM_CODE, DrumSet, windowOf, widthOf, drumAtLeast, cutWindow, drawBarFlag, odometer } from './drums.js';
import { KMH, MPH, casFromMach } from './air.js';

// the scale: one angle for a speed in knots, whatever units are painted on it. 40 kt sits a little right of the top,
// 250 kt at 250 degrees, 400 kt just short of the top again
export function speedAngle(kt) {
  const v = Math.max(0, Math.min(kt, 420));
  let deg = 0;
  if (v <= 40) {
    deg = 15 * v / 40;
  } else if (v <= 250) {
    deg = 15 + (v - 40) * 235 / 210;
  } else {
    deg = 250 + (v - 250) * 95 / 150;
  }
  return deg * DEG;
}

// each set of units: how many to a knot, its word, the numerals, the ticks as runs of [from, to, step], the long marks
const SCALES = {
  aviation: { k: 1, unit: 'KNOTS', labels: [40, 80, 120, 160, 200, 240, 300, 350, 400], ticks: [[40, 250, 10], [260, 400, 10]], marks: [250] },
  metric: { k: KMH, unit: 'KM/H', labels: [100, 200, 300, 400, 500, 600, 700], ticks: [[80, 740, 20]], marks: [] },
  imperial: { k: MPH, unit: 'MPH', labels: [60, 100, 150, 200, 250, 300, 350, 400, 450], ticks: [[50, 460, 10]], marks: [] },
};

// the limits of the types whose flight manuals say them plainly: the most indicated airspeed (kt) and the most Mach.
// A type not here has no limit pointer: none is made up
const FAMILIES = [
  { vmo: 340, mmo: 0.82, types: ['B736', 'B737', 'B738', 'B739', 'B37M', 'B38M', 'B39M', 'B3XM'] },
  { vmo: 350, mmo: 0.82, types: ['A318', 'A319', 'A320', 'A321', 'A19N', 'A20N', 'A21N'] },
  { vmo: 330, mmo: 0.86, types: ['A332', 'A333', 'A338', 'A339'] },
  { vmo: 330, mmo: 0.89, types: ['B772', 'B773', 'B77L', 'B77W'] },
];

// the most it may fly at a height (kt indicated), or null for a type not known
export function limitAt(type, ft) {
  const f = FAMILIES.find((x) => x.types.includes(type));
  return f ? Math.min(f.vmo, casFromMach(f.mmo, ft)) : null;
}

function paintDial(S, Rg, scale, mach) {
  const cv = document.createElement('canvas');
  cv.width = S;
  cv.height = S;
  const g = cv.getContext('2d');
  g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);   // glass radii, y up
  const px = 1 / Rg;
  const B = 1.45;
  const plate = g.createRadialGradient(-0.3, 0.35, 0.05, 0, 0, 1.05);
  plate.addColorStop(0, '#11233f');
  plate.addColorStop(1, '#050b19');
  g.fillStyle = plate;
  g.beginPath();
  g.arc(0, 0, 1.05, 0, Math.PI * 2);
  g.fill();
  cutWindow(g, mach, px);
  g.strokeStyle = PAL.high;
  for (const [from, to, step] of scale.ticks) {
    for (let v = from; v <= to + 0.001; v += step) {
      const t = speedAngle(v / scale.k);
      const major = scale.labels.includes(v) || scale.marks.includes(v);
      const r0 = major ? 0.80 : 0.875;
      g.lineWidth = (major ? 0.02 : 0.008) * B;
      g.beginPath();
      g.moveTo(Math.sin(t) * r0, Math.cos(t) * r0);
      g.lineTo(Math.sin(t) * 0.935, Math.cos(t) * 0.935);
      g.stroke();
    }
  }
  for (const v of scale.labels) {
    const t = speedAngle(v / scale.k);
    letters(g, String(v), Math.sin(t) * 0.62, Math.cos(t) * 0.62, Rg, atLeast(0.18, Rg), PAL.high);
  }
  // the unit grows to be read (glass.js LEAST); MACH over its window has no room to: on a small dial it goes
  letters(g, scale.unit, 0, 0.3, Rg, atLeast(0.11, Rg), PAL.dim);
  if (readable(0.08, Rg)) {
    letters(g, 'MACH', mach.x0 + (mach.x1 - mach.x0) / 2, mach.y1 + 0.065, Rg, 0.08, PAL.dim);
  }
  g.fillStyle = PAL.high;
  g.beginPath();
  g.arc(mach.x0 - 0.03, mach.y0 + 0.022, 0.015, 0, Math.PI * 2);
  g.fill();
  return cv;
}

// the most the aeroplane may fly: a thin pointer striped red and white, under the airspeed's own
function drawLimit(g, a, px) {
  g.save();
  g.rotate(-a);
  g.shadowColor = 'rgba(0, 3, 12, 0.5)';
  g.shadowBlur = 0.02 / px;
  g.shadowOffsetX = 0.008 / px;
  g.shadowOffsetY = 0.016 / px;
  g.fillStyle = '#f4f7fb';
  g.fillRect(-0.02, 0.3, 0.04, 0.62);
  g.shadowColor = 'transparent';
  g.fillStyle = '#e0262f';
  for (let y = 0.3; y < 0.92; y += 0.09) {
    g.fillRect(-0.02, y, 0.04, Math.min(0.045, 0.92 - y));
  }
  g.strokeStyle = 'rgba(40, 0, 0, 0.8)';
  g.lineWidth = px;
  g.strokeRect(-0.02, 0.3, 0.04, 0.62);
  g.restore();
}

export class Asi {
  constructor(gl, S) {
    this.glass = new Glass(gl, S, DRUM_CODE, [0.94, 0.2]);
    this.drums = new DrumSet(this.glass);
    const r = drumAtLeast(0.24, this.glass.Rg);
    this.mach = windowOf(0.03 - widthOf([r, r, r]) / 2, -0.35, [{ r: r }, { r: r }, { r: r }]);
    this.drums.place([this.mach]);
    this.setUnits('aviation');
  }

  // the map's units: things.js UNITS
  setUnits(set) {
    this.dial = paintDial(this.glass.S, this.glass.Rg, SCALES[set] ?? SCALES.aviation, this.mach);
  }

  // the indicated airspeed (kt), the Mach, the limit (kt, or null), the flag's angle
  draw(ias, mach, limit, flag) {
    this.drums.turn(odometer(Math.max(0, Math.min(999, mach * 1000)), 3));
    const g = this.glass.fg;
    const S = this.glass.S;
    const Rg = this.glass.Rg;
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.clearRect(0, 0, S, S);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    drawBarFlag(g, flag, this.mach, 1 / Rg, Rg, 'SPD');
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.drawImage(this.dial, 0, 0);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    if (limit !== null) {
      drawLimit(g, speedAngle(limit), 1 / Rg);
    }
    drawPointer(g, speedAngle(ias), 1 / Rg, Rg, 1.45, 0.9);
    this.glass.draw();
  }
}
