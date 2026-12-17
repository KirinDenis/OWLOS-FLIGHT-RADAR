// The annunciator of the plane card's panel (panel.js): the place of the sixth instrument taken by warning lights, as
// a panel has them. What lights them is what the radar already works out for a plane: the emergency codes it squawks
// (alerts.js), a close pass, its signal lost, a plane on the ground. The colours keep their meaning (14 CFR 25.1322):
// red a warning, amber a caution, the yellow of the radar's own close pass, green only to say how things are. A red
// light lights MASTER WARNING, an amber one MASTER CAUTION, until pressed or until its lights go out; a new one lights
// them again.

import { PAL, FIGURES, panelScrew, leastPx } from './glass.js';

// each light: its name, its legend's two lines and the one line it keeps on a lens too small for two, its colour,
// which master light it calls
const LIGHTS = [
  { id: 'emergency', lines: ['EMERGENCY', '7700'], short: '7700', color: PAL.sos, master: 'warning' },
  { id: 'unlawful', lines: ['UNLAWFUL', '7500'], short: '7500', color: PAL.sos, master: 'warning' },
  { id: 'radio', lines: ['NO RADIO', '7600'], short: '7600', color: PAL.radio, master: 'caution' },
  { id: 'traffic', lines: ['TRAFFIC', 'CLOSE'], short: 'CLOSE', color: PAL.close, master: null },
  { id: 'signal', lines: ['SIGNAL', 'LOST'], short: 'LOST', color: PAL.radio, master: 'caution' },
  { id: 'ground', lines: ['ON', 'GROUND'], short: 'GROUND', color: PAL.good, master: null },
];

const MASTERS = [
  { id: 'warning', lines: ['MASTER', 'WARNING'], short: 'WARNING', color: PAL.sos },
  { id: 'caution', lines: ['MASTER', 'CAUTION'], short: 'CAUTION', color: PAL.radio },
];

// where each lens sits, in parts of the unit's square: the two master lights across the top, the six in two columns.
// On a small unit, where a legend as the lens is drawn would be under LEAST (glass.js), the lenses take the room of
// the gaps between them: wider, their words need not be squeezed
const MASTER_BOX = [[0.12, 0.12, 0.36, 0.14], [0.52, 0.12, 0.36, 0.14]];
const GRID = { x0: 0.12, y0: 0.31, w: 0.36, h: 0.155, dx: 0.40, dy: 0.185 };
const MASTER_WIDE = [[0.08, 0.12, 0.40, 0.14], [0.52, 0.12, 0.40, 0.14]];
const GRID_WIDE = { x0: 0.08, y0: 0.31, w: 0.40, h: 0.155, dx: 0.44, dy: 0.185 };

function small(S) {
  return Math.round(S * GRID.h * 0.32) < leastPx();
}

function masterBox(i, wide) {
  return (wide ? MASTER_WIDE : MASTER_BOX)[i];
}

function boxOf(i, wide) {
  const k = wide ? GRID_WIDE : GRID;
  return [k.x0 + (i % 2) * k.dx, k.y0 + Math.floor(i / 2) * k.dy, k.w, k.h];
}

function rounded(g, x, y, w, h, r) {
  g.beginPath();
  g.moveTo(x + r, y);
  g.lineTo(x + w - r, y);
  g.arcTo(x + w, y, x + w, y + r, r);
  g.lineTo(x + w, y + h - r);
  g.arcTo(x + w, y + h, x + w - r, y + h, r);
  g.lineTo(x + r, y + h);
  g.arcTo(x, y + h, x, y + h - r, r);
  g.lineTo(x, y + r);
  g.arcTo(x, y, x + r, y, r);
  g.closePath();
}

// between two colours: t 0 is a, 1 is b
function mixHex(a, b, t) {
  const p = parseInt(a.slice(1), 16);
  const q = parseInt(b.slice(1), 16);
  const ch = (sh) => Math.round(((p >> sh) & 255) * (1 - t) + ((q >> sh) & 255) * t);
  return `rgb(${ch(16)}, ${ch(8)}, ${ch(0)})`;
}

function rgba(hex, a) {
  const n = parseInt(hex.slice(1), 16);
  return `rgba(${(n >> 16) & 255}, ${(n >> 8) & 255}, ${n & 255}, ${a})`;
}

// a lit legend's core: its colour gone a little towards white, as a lamp behind coloured glass looks
function hot(hex) {
  const n = parseInt(hex.slice(1), 16);
  const lift = (c) => Math.round(c + (255 - c) * 0.45);
  return `rgb(${lift((n >> 16) & 255)}, ${lift((n >> 8) & 255)}, ${lift(n & 255)})`;
}

// the unit's plate, painted once: its face, the four screws, a dark well and a metal frame round every lens
function paintUnit(S, wide) {
  const cv = document.createElement('canvas');
  cv.width = S;
  cv.height = S;
  const g = cv.getContext('2d');
  // the unit's shadow on the panel, then its face plate
  g.fillStyle = 'rgba(0, 2, 8, 0.55)';
  rounded(g, S * 0.075, S * 0.085, S * 0.87, S * 0.87, S * 0.05);
  g.fill();
  const face = g.createLinearGradient(0, 0, S, S);
  face.addColorStop(0, '#1d2d4a');
  face.addColorStop(0.5, '#111c31');
  face.addColorStop(1, '#0a1222');
  g.fillStyle = face;
  rounded(g, S * 0.055, S * 0.055, S * 0.89, S * 0.89, S * 0.05);
  g.fill();
  g.strokeStyle = 'rgba(92, 225, 255, 0.35)';
  g.lineWidth = 1;
  g.stroke();
  const bevel = g.createLinearGradient(0, 0, S, S);
  bevel.addColorStop(0, 'rgba(120, 150, 190, 0.45)');
  bevel.addColorStop(1, 'rgba(0, 0, 0, 0.5)');
  g.strokeStyle = bevel;
  g.lineWidth = S * 0.008;
  rounded(g, S * 0.065, S * 0.065, S * 0.87, S * 0.87, S * 0.045);
  g.stroke();
  const k = S * 0.075;
  for (const [x, y] of [[k, k], [S - k, k], [k, S - k], [S - k, S - k]]) {
    panelScrew(g, x, y, S * 0.026);
  }
  const boxes = MASTERS.map((m, i) => masterBox(i, wide)).concat(LIGHTS.map((l, i) => boxOf(i, wide)));
  for (const [bx, by, bw, bh] of boxes) {
    const x = bx * S;
    const y = by * S;
    const w = bw * S;
    const h = bh * S;
    const m = S * 0.009;
    const frame = g.createLinearGradient(x, y - m, x, y + h + m);
    frame.addColorStop(0, '#5a7096');
    frame.addColorStop(0.5, '#25344f');
    frame.addColorStop(1, '#0b1322');
    g.fillStyle = frame;
    rounded(g, x - m, y - m, w + 2 * m, h + 2 * m, S * 0.016);
    g.fill();
    g.strokeStyle = 'rgba(0, 0, 0, 0.7)';
    g.lineWidth = 1;
    g.stroke();
  }
  g.fillStyle = PAL.dim;
  g.font = `600 ${Math.max(Math.round(S * 0.034), Math.ceil(leastPx()))}px ${FIGURES}`;
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  g.fillText('ALERTS', S * 0.5, S * 0.9);
  return cv;
}

// a lens's legend: the instruments' face, bold, in its own narrow cut where it has one (Bahnschrift's semi-condensed), as
// annunciators' legends are cut: a narrow design, not wide letters squeezed. A face without such a cut stays as it is
function legend(g, size) {
  g.font = `700 ${size}px ${FIGURES}`;
  g.fontStretch = 'semi-condensed';
}

// one lens: dark glass with the legend in it. Lit, the legend shines in its colour and the light fills the glass.
// At night (night 1) a dark lens is darker still and the room's light is gone from its glass
function drawLens(g, S, box, say, color, lit, night) {
  const x = box[0] * S;
  const y = box[1] * S;
  const w = box[2] * S;
  const h = box[3] * S;
  const r = S * 0.012;
  g.save();
  rounded(g, x, y, w, h, r);
  g.clip();
  const glass = g.createLinearGradient(x, y, x, y + h);
  glass.addColorStop(0, '#0d1320');
  glass.addColorStop(1, '#03060c');
  g.fillStyle = glass;
  g.fillRect(x, y, w, h);
  if (lit) {
    const wash = g.createRadialGradient(x + w / 2, y + h / 2, 0, x + w / 2, y + h / 2, w * 0.7);
    wash.addColorStop(0, rgba(color, 0.34));
    wash.addColorStop(1, rgba(color, 0.1));
    g.fillStyle = wash;
    g.fillRect(x, y, w, h);
  }
  // the legend as big as the lens takes, narrowed a little if a word is long, as engraved legends are. A lens too
  // small for that (LEAST, glass.js): its legend at LEAST and not narrowed, a narrowed letter smears; in one line, its
  // short word, where two lines do not fit
  let size = Math.round(h * 0.32);
  let lines = say.lines;
  let squeeze = 1;
  const widest = (list) => Math.max(...list.map((s) => g.measureText(s).width));
  legend(g, size);
  if (size >= leastPx()) {
    squeeze = Math.min(1, (w * 0.88) / widest(lines));
    if (squeeze < 0.74) {
      size = Math.floor(size * squeeze / 0.74);
      squeeze = 0.74;
      legend(g, size);
    }
  } else {
    size = Math.ceil(leastPx());
    legend(g, size);
    if (2.1 * size > h || widest(lines) > w * 0.92) {
      lines = [say.short];
      squeeze = Math.min(1, (w * 0.92) / widest(lines));
    }
  }
  g.textAlign = 'center';
  g.textBaseline = 'middle';
  const gap = lines.length > 1 ? Math.round(size * 1.12) : 0;
  const cx = Math.round(x + w / 2);           // on whole pixels: the screen draws them sharp
  const cy = Math.round(y + h / 2);
  for (let pass = 0; pass < (lit ? 2 : 1); pass++) {
    if (lit && pass === 0) {
      g.shadowColor = color;
      g.shadowBlur = size * (0.9 + 0.6 * night);
    } else {
      g.shadowColor = 'transparent';
    }
    if (!lit) {
      g.fillStyle = mixHex('#5d6f8a', '#2b3850', night);   // dark, the legend can still be read in daylight
    } else if (pass === 0) {
      g.fillStyle = color;                    // the glow round the letters
    } else {
      g.fillStyle = hot(color);               // the letters themselves, hotter
    }
    g.save();
    g.translate(cx, cy);
    g.scale(squeeze, 1);
    if (lines.length > 1) {
      g.fillText(lines[0], 0, -Math.floor(gap / 2));
      g.fillText(lines[1], 0, Math.ceil(gap / 2));
    } else {
      g.fillText(lines[0], 0, 0);
    }
    g.restore();
  }
  g.shadowColor = 'transparent';
  // the glass's own shine: a band of the room's light across its top
  const shine = g.createLinearGradient(x, y, x, y + h * 0.45);
  shine.addColorStop(0, `rgba(200, 225, 255, ${0.16 * (1 - 0.8 * night)})`);
  shine.addColorStop(1, 'rgba(200, 225, 255, 0)');
  g.fillStyle = shine;
  g.fillRect(x, y, w, h * 0.45);
  g.restore();
  g.strokeStyle = lit ? rgba(color, 0.7) : 'rgba(0, 0, 0, 0.8)';
  g.lineWidth = 1;
  rounded(g, x + 0.5, y + 0.5, w - 1, h - 1, r);
  g.stroke();
}

export class Annunciator {
  // canvas: its own, at first S pixels square
  constructor(canvas, S) {
    this.canvas = canvas;
    this.g = canvas.getContext('2d');
    this.S = 0;
    this.fit(S, S);
    this.on = {};
    this.masters = { warning: false, caution: false };
    canvas.addEventListener('click', (ev) => {
      const rect = canvas.getBoundingClientRect();
      const u = (((ev.clientX - rect.left) / rect.width) * canvas.width - this.ox) / this.S;
      const v = (((ev.clientY - rect.top) / rect.height) * canvas.height - this.oy) / this.S;
      MASTERS.forEach((m, i) => {
        const [x, y, w, h] = masterBox(i, this.wide);
        if (u >= x && u <= x + w && v >= y && v <= y + h) {
          this.masters[m.id] = false;           // pressed: the crew has seen it
        }
      });
    });
  }

  // the canvas W x H pixels, as many as the screen shows it in: the unit as big as it fits, in its middle, painted
  // again when that is another size. the lights lit stay lit
  fit(W, H) {
    const S = Math.min(W, H);
    if (S !== this.S) {
      this.S = S;
      this.wide = small(S);
      this.unit = paintUnit(S, this.wide);
    }
    if (this.canvas.width !== W || this.canvas.height !== H) {
      this.canvas.width = W;
      this.canvas.height = H;
    }
    this.ox = Math.floor((W - S) / 2);
    this.oy = Math.floor((H - S) / 2);
    this.drawn = '';
  }

  // another plane's lights: all out, so what it has lit is new and lights its master light
  reset() {
    this.on = {};
    this.masters = { warning: false, caution: false };
  }

  // which lights the data lights now; a light that comes on lights its master light again
  set(on) {
    for (const l of LIGHTS) {
      const now = Boolean(on[l.id]);
      if (now && !this.on[l.id] && l.master) {
        this.masters[l.master] = true;
      }
      this.on[l.id] = now;
    }
    // a master light with none of its lights on goes out by itself
    for (const m of MASTERS) {
      if (!LIGHTS.some((l) => l.master === m.id && this.on[l.id])) {
        this.masters[m.id] = false;
      }
    }
  }

  // night: 0 by day .. 1 at night, the unit in the dark and only the lit lenses bright
  draw(night) {
    const n = Math.round(night * 40) / 40;
    const key = JSON.stringify([this.on, this.masters, n]);
    if (key === this.drawn) {
      return;                                   // nothing changed: the lights stand still
    }
    this.drawn = key;
    const g = this.g;
    const S = this.S;
    g.clearRect(0, 0, this.canvas.width, this.canvas.height);
    g.save();
    g.translate(this.ox, this.oy);
    g.drawImage(this.unit, 0, 0);
    if (n > 0) {
      g.save();
      g.globalCompositeOperation = 'source-atop';   // only over the unit: the panel round it is the plate's
      g.fillStyle = `rgba(0, 2, 8, ${0.78 * n})`;
      g.fillRect(0, 0, S, S);
      g.restore();
    }
    MASTERS.forEach((m, i) => {
      drawLens(g, S, masterBox(i, this.wide), m, m.color, this.masters[m.id], n);
    });
    LIGHTS.forEach((l, i) => {
      drawLens(g, S, boxOf(i, this.wide), l, l.color, this.on[l.id], n);
    });
    g.restore();
  }
}
