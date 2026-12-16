// The instruments in a plane's card (main.js fillCard): the six places of a basic panel, the T of airspeed, attitude
// and altitude on top, under them the warning lights where the turn coordinator would be, the heading and the
// vertical speed. Each is held to the plate by four screws. One WebGL context draws the five under glass, each in its
// own square of one canvas (glass.js); the plate under them and the lights are 2D canvases.
//
// What the board says of the plane drives them (things.js takePlanes): its pressure altitude, its rate of climb, its
// track over the ground, its ground speed, and from many sources its indicated airspeed, Mach, selected heading and
// the wind it meets. No source the board reads sends its bank or its pitch: the bank is worked out from how fast its
// track turns (a turn at a speed takes that bank), the pitch from its climb and the angle a wing flies at that speed.
// Without its airspeed, that is worked out too: the ground speed, the wind taken off, as Mach at its height. The card
// says which are worked out. A board plane heard nothing of for half a minute drops the flags, as a panel whose data
// has failed does.

import { DEG, springFlag } from './glass.js';
import { Adi, FLAG_HIDDEN as ATT_HIDDEN, FLAG_SHOWN as ATT_SHOWN, REST } from './adi.js';
import { Altimeter, FLAG_UP, FLAG_DOWN } from './alt.js';
import { Asi, limitAt } from './asi.js';
import { Hdg, FLAG_HIDDEN as HDG_HIDDEN, FLAG_SHOWN as HDG_SHOWN } from './hdg.js';
import { Vsi } from './vsi.js';
import { Annunciator } from './lamps.js';
import { paintDigits } from './drums.js';
import { STD, casFromMach, machFromCas, soundAt } from './air.js';
import { emergencyOf } from '../alerts.js';

const CELL = 136;                   // an instrument's square (CSS px) till the page shows how big it is
const MIN_S = 48;                   // the squares painted (screen px): smaller or bigger, the browser scales the canvas
const MAX_S = 720;
const PAD = 0.07;                   // the plate round the six, in instrument widths
export const ASPECT = (3 + 2 * PAD) / (2 + 2 * PAD);   // the panel's width to its height
const STALE = 30;                   // s with no new position from the board: its signal is lost. as long as the board
const STALE_FR24 = 60;              // keeps a plane (core/sky.h SKY_FORGET): Flightradar24 answers every 20 s or more
const G = 9.81;
const KT_MS = 1852 / 3600;          // knots in metres a second
const FPM_MS = 0.3048 / 60;         // feet a minute in metres a second

// the lights for the words alerts.js gives a plane's trouble
const LAMP_OF = { 'EMERGENCY': 'emergency', 'UNLAWFUL INTERFERENCE': 'unlawful', 'RADIO FAILURE': 'radio' };

// the speed (kt, indicated) a kind of plane cruises at with its wing at about 2.5 degrees: slower, the wing flies at
// more, as the square of the speed (things.js KINDS)
const CRUISE = { airliner: 290, heavy: 300, regional: 240, light: 110 };

// the plate the instruments are screwed to: the site's cut frame, dark paint with a little grain in it
function paintPlate(canvas, W, H, dpr) {
  canvas.width = W;
  canvas.height = H;
  const g = canvas.getContext('2d');
  const cut = Math.round(10 * dpr);
  const shape = () => {
    g.beginPath();
    g.moveTo(cut, 0);
    g.lineTo(W, 0);
    g.lineTo(W, H - cut);
    g.lineTo(W - cut, H);
    g.lineTo(0, H);
    g.lineTo(0, cut);
    g.closePath();
  };
  shape();
  const paint = g.createLinearGradient(0, 0, W, H);
  paint.addColorStop(0, '#13284a');
  paint.addColorStop(0.55, '#0a1730');
  paint.addColorStop(1, '#050c1c');
  g.fillStyle = paint;
  g.fill();
  g.save();
  shape();
  g.clip();
  const grain = g.createImageData(W, H);
  let seed = 7;
  for (let i = 0; i < grain.data.length; i += 4) {
    seed = (seed * 1103515245 + 12345) & 0x7fffffff;
    const v = (seed >> 16) & 255;
    grain.data[i] = v;
    grain.data[i + 1] = v;
    grain.data[i + 2] = v;
    grain.data[i + 3] = 9;
  }
  const tmp = document.createElement('canvas');
  tmp.width = W;
  tmp.height = H;
  tmp.getContext('2d').putImageData(grain, 0, 0);
  g.drawImage(tmp, 0, 0);
  const light = g.createRadialGradient(W * 0.25, H * 0.1, 0, W * 0.25, H * 0.1, W * 0.8);
  light.addColorStop(0, 'rgba(120, 170, 230, 0.08)');
  light.addColorStop(1, 'rgba(120, 170, 230, 0)');
  g.fillStyle = light;
  g.fillRect(0, 0, W, H);
  g.restore();
  g.strokeStyle = 'rgba(92, 225, 255, 0.5)';
  g.lineWidth = dpr;
  g.save();
  g.translate(dpr / 2, dpr / 2);
  g.beginPath();
  g.moveTo(cut, 0);
  g.lineTo(W - dpr, 0);
  g.lineTo(W - dpr, H - dpr - cut);
  g.lineTo(W - dpr - cut, H - dpr);
  g.lineTo(0, H - dpr);
  g.lineTo(0, cut);
  g.closePath();
  g.stroke();
  g.restore();
}

// a canvas placed in the panel by its cells: x, y from the top left, w, h, all in instrument widths
function place(el, x, y, w, h) {
  const W = 3 + 2 * PAD;
  const H = 2 + 2 * PAD;
  el.style.left = `${(100 * (PAD + x)) / W}%`;
  el.style.top = `${(100 * (PAD + y)) / H}%`;
  el.style.width = `${(100 * w) / W}%`;
  el.style.height = `${(100 * h) / H}%`;
}

// the shortest way round from a to b, in degrees: -180 .. 180
function turnOf(a, b) {
  return ((((b - a) % 360) + 540) % 360) - 180;
}

// toward aim by a time constant: as a needle on its spring follows
function ease(v, aim, tau, dt) {
  return v + (aim - v) * (1 - Math.exp(-dt / tau));
}

// its speed through the air, as the panel shows it: the indicated airspeed (kt), the Mach, and whether the board
// said them. Worked out: the ground speed with the wind it meets taken off (or none said), at the speed of sound there
function airOf(t, ft) {
  if (t.ias > 0) {
    return { ias: t.ias, mach: t.mach > 0 ? t.mach : machFromCas(t.ias, ft), said: true };
  }
  if (t.mach > 0) {
    return { ias: casFromMach(t.mach, ft), mach: t.mach, said: true };
  }
  const tas = t.ws > 0 ? Math.max(0, t.gs + t.ws * Math.cos((t.wd - t.track) * DEG)) : t.gs;
  const mach = tas / soundAt(ft);
  return { ias: casFromMach(mach, ft), mach: mach, said: false };
}

export class Gauges {
  constructor() {
    this.el = document.createElement('div');
    this.el.className = 'gauges';
    this.six = document.createElement('div');
    this.six.className = 'six';
    this.six.setAttribute('aria-hidden', 'true');   // a picture of what the card's lines below say in words
    this.six.style.aspectRatio = `${3 + 2 * PAD} / ${2 + 2 * PAD}`;
    this.plate = document.createElement('canvas');
    this.plate.className = 'plate';
    this.dials = document.createElement('canvas');
    this.lights = document.createElement('canvas');
    this.lights.title = 'A master light goes out when pressed';
    this.note = document.createElement('p');
    this.note.className = 'worked';
    this.six.append(this.plate, this.dials, this.lights);
    this.el.append(this.six, this.note);
    this.plate.style.inset = '0';
    this.plate.style.width = this.plate.style.height = '100%';
    place(this.dials, 0, 0, 3, 2);
    place(this.lights, 0, 1, 1, 1);
    const gl = this.dials.getContext('webgl', { alpha: true, premultipliedAlpha: true, antialias: false });
    if (!gl) {
      throw new Error('no WebGL for the instruments');
    }
    this.gl = gl;
    this.dead = false;
    this.failed = false;
    this.dials.addEventListener('webglcontextlost', (e) => {
      e.preventDefault();
      this.dead = true;                         // the card goes on without them; main.js makes them again
    });
    this.digits = paintDigits();
    this.units = 'aviation';
    this.lamps = null;
    this.list = null;
    this.build(Math.round(CELL * Math.min(window.devicePixelRatio || 1, 2)));   // till the page shows how big they are
    // each canvas as many pixels as the screen shows it in, at any width of the card and any zoom of the page: drawn
    // pixel for pixel, their figures sharp. a browser that does not count the screen's pixels: the size on the page by
    // the screen's ratio
    this.sizing = 0;
    this.seen = { dials: null, lights: null };
    const sizer = new ResizeObserver((seen) => this.sized(seen));
    for (const el of [this.dials, this.lights]) {
      try {
        sizer.observe(el, { box: 'device-pixel-content-box' });
      } catch (err) {
        sizer.observe(el);
      }
    }
    this.t = null;
    this.shown = { ias: 0, mach: 0, alt: 0, vs: 0, hdg: 0, bug: 0, pitch: REST.pitch, roll: REST.roll };
    this.flags = {                              // all out at first: they fold away as the first plane's data comes
      att: { a: ATT_SHOWN, v: 0 }, hdg: { a: HDG_SHOWN, v: 0 }, alt: { a: FLAG_DOWN, v: 0 }, spd: { a: FLAG_DOWN, v: 0 }, vs: { a: FLAG_DOWN, v: 0 },
    };
    this.night = -1;
    this.wait = 0;
    this.trackWas = 0;
    this.turn = 0;
    this.noteSaid = '';
  }

  // the instruments painted for squares of S pixels of the screen; painted again at another size, the old ones given
  // back to the context. what they show and the lights lit stay
  build(S) {
    if (this.list) {
      for (const inst of this.list) {
        inst.glass.free();
      }
    }
    this.S = S;
    paintPlate(this.plate, Math.round((3 + 2 * PAD) * S), Math.round((2 + 2 * PAD) * S), window.devicePixelRatio || 1);
    const gl = this.gl;
    this.asi = new Asi(gl, S, this.digits);
    this.adi = new Adi(gl, S);
    this.alt = new Altimeter(gl, S, this.digits);
    this.hdg = new Hdg(gl, S);
    this.vsi = new Vsi(gl, S);
    if (!this.lamps) {
      this.lamps = new Annunciator(this.lights, S);
    }
    this.list = [this.asi, this.adi, this.alt, this.hdg, this.vsi];
    this.lay(3 * S, 2 * S, S, S);
    this.setUnits(this.units);
    this.night = -1;                            // the new glass hears the night with the next frame
  }

  // the instruments' canvas W x H pixels, each square in the middle of its cell; the lights' canvas Lw x Lh
  lay(W, H, Lw, Lh) {
    if (this.dials.width !== W || this.dials.height !== H) {
      this.dials.width = W;
      this.dials.height = H;
    }
    const S = this.S, cw = W / 3, ch = H / 2;
    // the cells, from the canvas's lower left: the top row airspeed, attitude, altitude; under them heading, climb
    const at = [[this.asi, 0, 1], [this.adi, 1, 1], [this.alt, 2, 1], [this.hdg, 1, 0], [this.vsi, 2, 0]];
    for (const [inst, i, j] of at) {
      inst.glass.x = Math.round(i * cw + (cw - S) / 2);
      inst.glass.y = Math.round(j * ch + (ch - S) / 2);
    }
    this.lamps.fit(Lw, Lh);
    this.wait = 0;                              // a canvas made anew is empty: drawn with the next frame
  }

  // the panel shown at another size, or the page zoomed: laid out again for it once it stands still, painted again if
  // its squares are another size. one that cannot be painted again gives its context back and says so (main.js
  // showGauges): the card goes on without it
  sized(seen) {
    const dpr = window.devicePixelRatio || 1;
    for (const e of seen) {
      const box = e.devicePixelContentBoxSize && e.devicePixelContentBoxSize[0];
      this.seen[e.target === this.dials ? 'dials' : 'lights'] = box ? [box.inlineSize, box.blockSize]
        : [Math.round(e.contentRect.width * dpr), Math.round(e.contentRect.height * dpr)];
    }
    clearTimeout(this.sizing);
    const [W, H] = this.seen.dials ?? [0, 0];
    if (!(W > 0 && H > 0) || this.dead || this.failed) {
      return;                                   // hidden
    }
    this.sizing = setTimeout(() => {
      if (this.dead || this.failed) {
        return;
      }
      try {
        const fits = Math.floor(Math.min(W / 3, H / 2));
        const S = Math.max(MIN_S, Math.min(MAX_S, fits));
        if (S !== this.S) {
          this.build(S);
        }
        const [Lw, Lh] = this.seen.lights ?? [S, S];
        if (S === fits && Lw > 0 && Lh > 0) {
          this.lay(W, H, Lw, Lh);
        }
      } catch (err) {
        console.warn(err);
        this.failed = true;
        this.gl.getExtension('WEBGL_lose_context')?.loseContext();
      }
    }, 150);
  }

  // the map's units: things.js UNITS
  setUnits(set) {
    this.units = set;
    this.asi.setUnits(set);
    this.alt.setUnits(set);
    this.vsi.setUnits(set);
    this.wait = 0;
  }

  // one map frame with the card open on plane t. night: 0 by day .. 1 at night (main.js look); close: whether the map
  // shows close passes
  frame(dt, t, night, close) {
    if (this.dead || this.failed) {
      return;
    }
    const s = this.shown;
    if (t !== this.t) {                         // another plane: the needles swing to it, the counter is there at once
      this.t = t;
      s.alt = t.alt;
      this.trackWas = t.track;
      this.turn = 0;
      this.lamps.reset();
      this.wait = 0;
    }
    // how fast its track turns (degrees a second): a board's plane says a new track with each new position
    // (things.js takePlanes), the map's own turn smoothly
    if (t.real) {
      this.turn = ease(this.turn, t.turn ?? 0, 1.2, dt);
    } else if (dt > 0) {
      this.turn = ease(this.turn, turnOf(this.trackWas, t.track) / dt, 1.2, dt);
    }
    this.trackWas = t.track;
    const lost = !!t.real && (t.gone || (Date.now() - (t.fixAt ?? Date.now())) / 1000 > (t.fr24 ? STALE_FR24 : STALE));
    const air = airOf(t, t.alt);
    if (!lost) {
      const tas = air.mach * soundAt(t.alt);
      let bank = 0;
      let pitch = 0;
      if (!t.ground) {
        bank = Number.isFinite(t.roll) ? t.roll : Math.atan(this.turn * DEG * tas * KT_MS / G) / DEG;
        bank = Math.max(-45, Math.min(45, bank));
        const path = Math.atan2(t.vs * FPM_MS, Math.max(tas * KT_MS, 20)) / DEG;
        const cruise = CRUISE[t.class];
        if (cruise) {
          pitch = path + Math.min(12, 2.5 * (cruise / Math.max(air.ias, 0.45 * cruise)) ** 2 / Math.cos(bank * DEG));
        } else {
          pitch = path - Math.min(5, air.ias / 25);   // a helicopter leans its rotor forward to go: the nose a little down
        }
      }
      s.ias = ease(s.ias, air.ias, 0.3, dt);
      s.mach = ease(s.mach, air.mach, 0.3, dt);
      s.alt = Math.abs(t.alt - s.alt) > 1500 ? t.alt : ease(s.alt, t.alt, 0.15, dt);
      s.vs = ease(s.vs, t.vs, 0.8, dt);            // a vertical speed indicator is the slowest of them
      s.pitch = ease(s.pitch, pitch, 0.6, dt);
      s.roll = ease(s.roll, bank, 0.8, dt);
      s.hdg += turnOf(s.hdg, t.track) * (1 - Math.exp(-dt / 0.3));
      if (Number.isFinite(t.selHdg)) {
        s.bug += turnOf(s.bug, t.selHdg) * (1 - Math.exp(-dt / 0.2));
      }
    } else {
      s.pitch = ease(s.pitch, REST.pitch, 1.8, dt);   // the gyro runs down: the ball comes to rest; the rest stop
      s.roll = ease(s.roll, REST.roll, 1.8, dt);
    }
    const noAlt = !!t.noAlt;
    springFlag(this.flags.att, lost ? ATT_SHOWN : ATT_HIDDEN, dt);
    springFlag(this.flags.hdg, lost ? HDG_SHOWN : HDG_HIDDEN, dt);
    springFlag(this.flags.spd, lost ? FLAG_DOWN : FLAG_UP, dt);
    springFlag(this.flags.alt, lost || noAlt ? FLAG_DOWN : FLAG_UP, dt);
    springFlag(this.flags.vs, lost || noAlt ? FLAG_DOWN : FLAG_UP, dt);
    const e = emergencyOf(t);
    const on = { traffic: !!t.conflict && close, signal: lost, ground: !!t.ground };
    if (e && LAMP_OF[e.word]) {
      on[LAMP_OF[e.word]] = true;
    }
    this.lamps.set(on);
    const said = air.said ? 'Bank and pitch are worked out from its turn and its climb: the board does not send them.'
      : 'Bank, pitch and airspeed are worked out from its turn, its climb and its ground speed.';
    if (said !== this.noteSaid) {
      this.noteSaid = said;
      this.note.textContent = said;
    }
    // drawn some thirty times a second, the lights only when one changes
    this.wait -= dt;
    if (this.wait > 0) {
      return;
    }
    this.wait = 1 / 30;
    const n = Math.max(0, Math.min(1, night));
    if (Math.abs(n - this.night) > 0.005) {
      this.night = n;
      for (const inst of this.list) {
        inst.glass.night = n;
      }
      this.plate.style.filter = n > 0 ? `brightness(${(1 - 0.72 * n).toFixed(3)})` : '';
    }
    const gl = this.gl;
    gl.viewport(0, 0, this.dials.width, this.dials.height);
    gl.clearColor(0, 0, 0, 0);
    gl.clear(gl.COLOR_BUFFER_BIT);
    this.asi.draw(s.ias, s.mach, limitAt(t.type, s.alt), this.flags.spd.a);
    this.adi.draw(s.pitch * DEG, s.roll * DEG, this.flags.att.a);
    this.alt.draw(s.alt, STD, this.flags.alt.a);
    this.hdg.draw(s.hdg, Number.isFinite(t.selHdg) ? s.bug : null, this.flags.hdg.a);
    this.vsi.draw(s.vs, this.flags.vs.a);
    this.lamps.draw(n);
  }
}
