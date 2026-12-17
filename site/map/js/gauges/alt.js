// The altimeter of the plane card's panel (panel.js), behind the same glass as the others (glass.js). One pointer: a
// numeral is a hundred feet (or metres), a turn is a thousand. The thousands roll on drums in a window under the dial,
// as on a counter-drum-pointer altimeter; in feet, below 10,000 ft the ten-thousands drum shows yellow stripes where
// its 0 would be, so that 4,000 cannot be read as 14,000. The pressure setting rolls on drums of its own: hPa, or
// inches of mercury for FT MPH MI. ADS-B sends the pressure altitude, the height on the standard 1013.25 hPa; the
// board sends no setting, so the dial reads that height, as a crew's does above the transition level.

import { PAL, DEG, letters, atLeast, readable, Glass, drawPointer } from './glass.js';
import { DRUM_CODE, DrumSet, windowOf, widthOf, drumAtLeast, cutWindow, drawBarFlag, odometer } from './drums.js';
import { INHG, FT } from './air.js';

export const FLAG_UP = 45 * DEG;    // the failure flag tipped up under the dial
export const FLAG_DOWN = 0;         // the flag across the counter

// the pressure window: hPa four drums, inches two and two either side of the point
function baroWindows(kind, x, y, r) {
  if (kind === 'inhg') {
    const half = widthOf([r, r]);
    const bridge = 0.036;
    const x0 = x - half - bridge / 2;
    const hi = windowOf(x0, y, [{ r: r }, { r: r }]);
    const lo = windowOf(x0 + half + bridge, y, [{ r: r }, { r: r }]);
    return { list: [{ w: hi, what: 'inhgHi' }, { w: lo, what: 'inhgLo' }], dot: [x, hi.y0 + 0.014], label: 'IN HG' };
  }
  const specs = [{ r: r }, { r: r }, { r: r }, { r: r }];
  const w = windowOf(x - widthOf([r, r, r, r]) / 2, y, specs);
  return { list: [{ w: w, what: 'hpa' }], dot: null, label: 'hPa' };
}

// where everything sits, in glass radii with y up, for a set of units: the counter low, one pressure window high left.
// On a small dial (glass.js LEAST) the counter's drums grow till their digits read, round the same middle; the
// pressure window, with no room for drums that read, goes with its word (the board sends no setting: it is always
// the standard one), and ALT too, the unit growing in its place
function layoutFor(set, Rg) {
  const feet = set !== 'metric';
  const big = drumAtLeast(0.34, Rg);
  const small = drumAtLeast(0.25, Rg);
  const counter = windowOf(-0.088 - widthOf([big, big, small]) / 2, -0.28, [{ r: big, kind: feet ? 1 : 0 }, { r: big }, { r: small }]);
  const roomy = drumAtLeast(0.22, Rg) === 0.22;
  const baro = roomy ? baroWindows(set === 'imperial' ? 'inhg' : 'hpa', -0.317, 0, 0.22) : { list: [], dot: null };
  const labels = [];
  if (roomy) {
    labels.push([baro.label, -0.317, 0.14, 0.085]);
  }
  if (readable(0.11, Rg)) {
    labels.push(['ALT', 0.31, 0.05, 0.11], [feet ? 'FT' : 'M', 0.31, -0.075, 0.1]);
  } else {
    labels.push([feet ? 'FT' : 'M', 0.31, -0.01, atLeast(0.1, Rg)]);
  }
  return {
    feet: feet, counter: counter, windows: [{ w: counter, what: 'alt' }].concat(baro.list), dots: baro.dot ? [baro.dot] : [], labels: labels,
  };
}

// the dial, painted once for its units: a tick every 20 (ft or m), a numeral every 100, the windows cut through it,
// the fixed 00 after the counter, the inches' decimal point and the words
function paintDial(S, Rg, lay) {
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
  for (const x of lay.windows) {
    cutWindow(g, x.w, px);
  }
  g.strokeStyle = PAL.high;
  for (let i = 0; i < 50; i++) {
    const t = i * 7.2 * DEG;
    const major = i % 5 === 0;
    const r0 = major ? 0.79 : 0.875;
    g.lineWidth = (major ? 0.02 : 0.008) * B;
    g.beginPath();
    g.moveTo(Math.sin(t) * r0, Math.cos(t) * r0);
    g.lineTo(Math.sin(t) * 0.935, Math.cos(t) * 0.935);
    g.stroke();
  }
  for (let k = 0; k < 10; k++) {
    const t = k * 36 * DEG;
    letters(g, String(k), Math.sin(t) * 0.63, Math.cos(t) * 0.63, Rg, atLeast(0.21, Rg), PAL.high);
  }
  const c = lay.counter;
  const zeros = atLeast(0.13, Rg);
  letters(g, '00', c.x1 + 0.02 + zeros * 0.6, c.y, Rg, zeros, PAL.high);
  g.fillStyle = PAL.high;
  for (const [x, y] of lay.dots) {
    g.beginPath();
    g.arc(x, y, 0.009 * B, 0, Math.PI * 2);
    g.fill();
  }
  for (const [s, x, y, size] of lay.labels) {
    letters(g, s, x, y, Rg, size, PAL.dim);
  }
  return cv;
}

export class Altimeter {
  constructor(gl, S) {
    this.glass = new Glass(gl, S, DRUM_CODE, [0.94, 0.2]);
    this.drums = new DrumSet(this.glass);
    this.setUnits('aviation');
  }

  // the map's units: things.js UNITS
  setUnits(set) {
    this.lay = layoutFor(set, this.glass.Rg);
    this.dial = paintDial(this.glass.S, this.glass.Rg, this.lay);
    this.drums.place(this.lay.windows.map((x) => x.w));
  }

  // the altitude the dial reads (ft); the setting (hPa); the flag's angle
  draw(altFt, qnh, flag) {
    const alt = Math.max(0, this.lay.feet ? altFt : altFt * FT);
    const inches = odometer(Math.round(qnh * INHG * 100), 4);   // a setting stands still: whole digits
    let values = [];
    for (const x of this.lay.windows) {
      if (x.what === 'alt') {
        values = values.concat(odometer(alt / 100, 3));
      } else if (x.what === 'hpa') {
        values = values.concat(odometer(Math.round(qnh), 4));
      } else if (x.what === 'inhgHi') {
        values = values.concat(inches.slice(0, 2));
      } else {
        values = values.concat(inches.slice(2));
      }
    }
    this.drums.turn(values);
    const g = this.glass.fg;
    const S = this.glass.S;
    const Rg = this.glass.Rg;
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.clearRect(0, 0, S, S);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    drawBarFlag(g, flag, this.lay.counter, 1 / Rg, Rg, 'ALT');   // under the dial: it shows only through the counter
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.drawImage(this.dial, 0, 0);
    g.setTransform(Rg, 0, 0, -Rg, S / 2, S / 2);
    drawPointer(g, ((alt % 1000) / 1000) * Math.PI * 2, 1 / Rg, Rg, 1.45, 0.915);
    this.glass.draw();
  }
}
