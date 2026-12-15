// The day on a dial, as the radar's WEATHER look draws it (core/ui_weather.c): a clock of the next 24 hours, noon at
// the top, midnight at the bottom, a hand at now. Round its edge a ring of sky, each hour in the colour the sky will
// have then (the sun's height, heavens.js), the night with its stars; the clouds of each hour on the ring, as big as
// the sky will be covered, grey where it rains, and the rain falling through it; inside, the temperature as a loop in
// the colours of how warm, nearer the rim the warmer, its number and the wind every three hours. In the middle now.
// What the browser adds to the board's: the glow, the smooth sky, and the pointer: over an hour, the middle says it.
import { sunAt, moonAt } from './heavens.js';
import { KIND, kindName } from './weather.js';

const RAD = Math.PI / 180;
const RAIN_C = '#4da6ff', SUN_C = '#ffcd50', DAWN_C = '#ff9648', FOCUS = '#5ce1ff', PRIM = '#3d8fc0', AMBER = '#ffb848';

// the board's colours of how warm (temp_colour), by the degree C
const TT = [-15, -5, 0, 8, 16, 23, 30];
const TC = [[160, 140, 255], [110, 168, 255], [165, 212, 255], [214, 236, 242], [246, 236, 196], [255, 192, 88], [255, 104, 84]];
export function tempColour(t) {
  if (t <= TT[0]) {
    return rgb(TC[0]);
  }
  for (let i = 1; i < TT.length; i++) {
    if (t < TT[i]) {
      return rgb(mix3(TC[i - 1], TC[i], (t - TT[i - 1]) / (TT[i] - TT[i - 1])));
    }
  }
  return rgb(TC[TC.length - 1]);
}

// the board's sky by the sun's height (sky_colour): night, dusk's violet, dawn's orange, the day's blue
function skyColour(el) {
  if (el < -12) {
    return [3, 6, 18];
  }
  if (el < -6) {
    return mix3([3, 6, 18], [48, 30, 104], (el + 12) / 6);
  }
  if (el < 0) {
    return mix3([48, 30, 104], [255, 132, 56], (el + 6) / 6);
  }
  if (el < 10) {
    return mix3([255, 132, 56], [40, 122, 222], el / 10);
  }
  return mix3([40, 122, 222], [70, 162, 246], Math.min(1, (el - 10) / 40));
}

export class WeatherDial {
  constructor(canvas) {
    this.cv = canvas;
    this.ctx = canvas.getContext('2d');
    this.base = document.createElement('canvas');      // what stands still: glass, sky, the loop, rims, hours
    this.w = null;
    this.u = null;
    this.key = '';
    this.hover = null;                                 // the degree under the pointer, or null
    this.onHour = null;                                // (words or null): the hour pointed at, said under the dial
    this.saidHour = '';
    const at = (e) => {
      const r = canvas.getBoundingClientRect(), x = e.clientX - r.left - r.width / 2, y = e.clientY - r.top - r.height / 2;
      const d = Math.hypot(x, y);
      this.hover = d > this.g?.core && d < this.g?.rout + 4 ? (Math.atan2(x, -y) / RAD + 360) % 360 : null;
    };
    canvas.addEventListener('pointermove', at);
    canvas.addEventListener('pointerdown', at);
    canvas.addEventListener('pointerleave', () => {
      this.hover = null;
    });
  }

  set(w, u) {
    this.w = w;
    this.u = u;
    this.key = '';
  }

  // the place's clock hour at ms, and where it stands on the dial: noon up, the day clockwise
  localH(ms) {
    return ((((ms + this.w.off) / 3600000) % 24) + 24) % 24;
  }
  deg(ms) {
    return (((this.localH(ms) - 12) * 15) % 360 + 360) % 360;
  }

  // the forecast's hour ah hours from now, between its whole hours
  hourAt(ah, f) {
    const w = this.w, H = w.hours;
    const x = w.i0 + (this.now - H[w.i0].ms) / 3600000 + ah;
    const i = Math.max(0, Math.min(H.length - 2, Math.floor(x))), k = Math.max(0, Math.min(1, x - i));
    return H[i][f] * (1 - k) + H[i + 1][f] * k;
  }

  // the tables, each minute or when the forecast or the size changes: the sky and the loop by the degree
  make() {
    const w = this.w, css = this.cv.clientWidth, dpr = Math.min(2, window.devicePixelRatio || 1);
    const R = css / 2 - 7;
    this.g = { R, rout: R - 3, rin: R - 27 * R / 128, tmax: R - 46 * R / 128, tmin: R * 0.3, core: R * 0.25, k: R / 128 };
    const g = this.g;
    g.mid = (g.rin + g.rout) / 2;
    this.cv.width = this.base.width = Math.round(css * dpr);
    this.cv.height = this.base.height = Math.round(css * dpr);
    this.dpr = dpr;
    this.cx = css / 2;
    this.nowDeg = this.deg(this.now);
    // the sun at each whole hour ahead; the degrees between drawn straight from them, as the board does
    const sun = [];
    for (let h = 0; h <= 24; h++) {
      sun.push(sunAt(this.now + h * 3600000, w.lat, w.lon).el / RAD);   // the place in degrees, as heavens.js takes it
    }
    let lo = Infinity, hi = -Infinity;
    for (let i = 0; i <= 24; i++) {
      const t = this.hourAt(i, 'temp');
      lo = Math.min(lo, t);
      hi = Math.max(hi, t);
    }
    if (hi - lo < 4) {                                   // a flat day stays a ring, not a scribble
      hi = lo + 4;
    }
    this.el = new Float32Array(360);
    this.loop = new Float32Array(360);
    this.lcol = [];
    for (let d = 0; d < 360; d++) {
      const ah = ((d - this.nowDeg + 360) % 360) / 15, h0 = Math.min(23, Math.floor(ah));
      this.el[d] = sun[h0] + (sun[h0 + 1] - sun[h0]) * (ah - h0);
      const t = this.hourAt(ah, 'temp');
      this.loop[d] = g.tmin + (t - lo) / (hi - lo) * (g.tmax - g.tmin);
      this.lcol.push(tempColour(t));
    }
    const moon = moonAt(this.now, w.lat, w.lon);
    this.moon = { lit: moon.lit, waxing: moon.waxing };
    this.drawBase();
  }

  at(deg, r) {
    return [this.cx + Math.sin(deg * RAD) * r, this.cx - Math.cos(deg * RAD) * r];
  }

  drawBase() {
    const c = this.base.getContext('2d'), g = this.g, cx = this.cx;
    c.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    c.clearRect(0, 0, cx * 2, cx * 2);
    // the glass: dark in the middle, lighter out to the ring, the middle darker still for the digits
    const glass = c.createRadialGradient(cx, cx, 0, cx, cx, g.rout);
    glass.addColorStop(0, '#02060f');
    glass.addColorStop(g.core / g.rout, '#030a18');
    glass.addColorStop(g.rin / g.rout * 0.75, '#071a33');
    glass.addColorStop(g.rin / g.rout, '#0f3050');
    glass.addColorStop(1, '#0f3050');
    c.fillStyle = glass;
    c.beginPath();
    c.arc(cx, cx, g.rout, 0, Math.PI * 2);
    c.fill();
    // the ring of sky, a degree at a time
    for (let d = 0; d < 360; d++) {
      const a0 = (d - 90 - 0.6) * RAD, a1 = (d - 90 + 0.6) * RAD + RAD;
      c.fillStyle = rgb(skyColour(this.el[d]));
      c.beginPath();
      c.arc(cx, cx, g.rout, a0, a1);
      c.arc(cx, cx, g.rin, a1, a0, true);
      c.fill();
    }
    // a soft shine over the ring's outer half, as on glass
    const shine = c.createRadialGradient(cx, cx, g.rin, cx, cx, g.rout);
    shine.addColorStop(0, 'rgba(0, 0, 0, 0.25)');
    shine.addColorStop(0.5, 'rgba(255, 255, 255, 0)');
    shine.addColorStop(1, 'rgba(255, 255, 255, 0.10)');
    c.fillStyle = shine;
    c.beginPath();
    c.arc(cx, cx, g.rout, 0, Math.PI * 2);
    c.arc(cx, cx, g.rin, Math.PI * 2, 0, true);
    c.fill();
    // the temperature: a loop in the colours of how warm, filled faintly
    for (let d = 0; d < 360; d++) {
      if (d === Math.floor(this.nowDeg)) {
        continue;                                      // the seam: now and a day on meet here
      }
      const a0 = (d - 90) * RAD, a1 = a0 + RAD * 1.05;
      c.globalAlpha = 0.13;
      c.fillStyle = this.lcol[d];
      c.beginPath();
      c.arc(cx, cx, this.loop[d], a0, a1);
      c.arc(cx, cx, g.core + 2, a1, a0, true);
      c.fill();
      c.globalAlpha = 1;
      const n = (d + 1) % 360;
      const [x0, y0] = this.at(d, this.loop[d]), [x1, y1] = this.at(d + 1, this.loop[n]);
      c.strokeStyle = this.lcol[d];
      c.lineWidth = 2.2 * g.k;
      c.lineCap = 'round';
      c.shadowColor = this.lcol[d];
      c.shadowBlur = 6;
      c.beginPath();
      c.moveTo(x0, y0);
      c.lineTo(x1, y1);
      c.stroke();
      c.shadowBlur = 0;
    }
    // the sky's inner edge, the rim and its glow
    c.strokeStyle = PRIM;
    c.lineWidth = 1;
    c.globalAlpha = 0.7;
    c.beginPath();
    c.arc(cx, cx, g.rin, 0, Math.PI * 2);
    c.stroke();
    c.globalAlpha = 1;
    c.strokeStyle = FOCUS;
    c.lineWidth = 1.4;
    c.shadowColor = FOCUS;
    c.shadowBlur = 10;
    c.beginPath();
    c.arc(cx, cx, g.rout + 1, 0, Math.PI * 2);
    c.stroke();
    c.shadowBlur = 0;
    // the hours: a tick each on the ring's inner edge, a longer one and its number every six
    c.font = `${Math.round(9 * g.k + 1)}px ${this.font()}`;
    c.textAlign = 'center';
    c.textBaseline = 'middle';
    for (let h = 0; h < 24; h++) {
      const d = (h - 12) * 15, l = (h % 6 ? 3 : 7) * g.k;
      const [x0, y0] = this.at(d, g.rin - l), [x1, y1] = this.at(d, g.rin);
      c.strokeStyle = h % 6 ? PRIM : FOCUS;
      c.lineWidth = 1;
      c.beginPath();
      c.moveTo(x0, y0);
      c.lineTo(x1, y1);
      c.stroke();
      if (h % 6 === 0) {
        const [lx, ly] = this.at(d, g.rin - 14 * g.k);
        c.fillStyle = PRIM;
        c.fillText(String(h).padStart(2, '0'), lx, ly);
      }
    }
    // sunrise and sunset: where the sun crosses the horizon on the ring, in the colour of the sun low
    c.strokeStyle = DAWN_C;
    c.lineWidth = 1.6;
    c.shadowColor = DAWN_C;
    c.shadowBlur = 6;
    for (let d = 0; d < 360; d++) {
      if ((this.el[d] >= 0) !== (this.el[(d + 1) % 360] >= 0)) {
        const [x0, y0] = this.at(d + 0.5, g.rin), [x1, y1] = this.at(d + 0.5, g.rout);
        c.beginPath();
        c.moveTo(x0, y0);
        c.lineTo(x1, y1);
        c.stroke();
      }
    }
    c.shadowBlur = 0;
    // the rain: a bar under the ring each hour it rains, as long as it rains hard
    c.strokeStyle = RAIN_C;
    c.lineCap = 'round';
    for (let i = 0; i < 24; i++) {
      const hr = this.w.hours[this.w.i0 + i];
      if (!hr || hr.rain < 0.05) {
        continue;
      }
      const d = this.deg(hr.ms) + 7.5, len = Math.max(3, Math.min(16, 3 + hr.rain * 8)) * g.k;
      const [x0, y0] = this.at(d, g.rin - 7 * g.k), [x1, y1] = this.at(d, g.rin - 7 * g.k - len);
      c.lineWidth = 2.6 * g.k;
      c.beginPath();
      c.moveTo(x0, y0);
      c.lineTo(x1, y1);
      c.stroke();
    }
  }

  font() {
    return getComputedStyle(this.cv).fontFamily || 'monospace';
  }

  // one frame: t in seconds, for what moves
  draw(t) {
    const w = this.w;
    if (!w || !this.cv.clientWidth) {
      return;
    }
    this.now = Date.now();
    const key = `${w.at}|${this.cv.clientWidth}|${Math.floor(this.now / 60000)}|${this.u?.name ?? ''}`;
    if (key !== this.key) {
      this.key = key;
      this.make();
    }
    const c = this.ctx, g = this.g, cx = this.cx, k = g.k;
    c.setTransform(1, 0, 0, 1, 0, 0);
    c.clearRect(0, 0, this.cv.width, this.cv.height);
    c.drawImage(this.base, 0, 0);
    c.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    const rnd = (v) => {
      let x = Math.imul(v ^ (v >>> 16), 0x7feb352d);
      x = Math.imul(x ^ (x >>> 15), 0x846ca68b);
      return ((x ^ (x >>> 16)) >>> 0) / 4294967295;
    };

    // the wind now, in the glass: fine streaks the way it blows, north up, as fast as it blows
    const kmh = w.wind * 1.852;
    if (kmh > 1) {
      const to = (w.from + 180) * RAD, vx = Math.sin(to), vy = -Math.cos(to), speed = (3 + kmh * 0.6) * k;
      const gusty = w.gust > w.wind + 7, n = 30 + Math.min(60, Math.round(kmh * 1.2)), life = 2.6;
      c.strokeStyle = FOCUS;
      c.lineWidth = 1;
      for (let i = 0; i < n; i++) {
        const cyc = t / life + rnd(i * 3 + 7), kk = Math.floor(cyc), ph = cyc - kk;
        const ang = rnd(kk * 131 + i * 7) * Math.PI * 2, rad = Math.sqrt(rnd(kk * 977 + i * 13)) * (g.rin - 6);
        const gg = gusty ? 1 + 0.5 * Math.sin(t * 1.7 + i * 0.37) : 1, run = speed * gg * ph * life;
        const x = cx + Math.sin(ang) * rad + vx * run, y = cx - Math.cos(ang) * rad + vy * run;
        const r = Math.hypot(x - cx, y - cx);
        if (r > g.rin - 5 || r < g.core + 3) {
          continue;
        }
        const len = 2.5 * k + speed * gg * 0.25;
        c.globalAlpha = 0.5 * Math.sin(ph * Math.PI);
        c.beginPath();
        c.moveTo(x - vx * len, y - vy * len);
        c.lineTo(x, y);
        c.stroke();
      }
      c.globalAlpha = 1;
    }
    // stars in the night's part of the ring, twinkling each at its own pace
    for (let i = 0; i < 90; i++) {
      const d = rnd(i * 2 + 1) * 360;
      if (this.el[Math.floor(d) % 360] > -8) {
        continue;
      }
      const [x, y] = this.at(d, g.rin + 3 + rnd(i * 2 + 2) * (g.rout - g.rin - 6));
      const tw = 0.5 + 0.5 * Math.sin(t * (0.8 + rnd(i + 99) * 1.6) + i);
      c.fillStyle = '#ffffff';
      c.globalAlpha = 0.4 + 0.6 * tw;
      c.beginPath();
      c.arc(x, y, i % 7 === 0 ? 1.1 * k : 0.6 * k, 0, Math.PI * 2);
      c.fill();
    }
    c.globalAlpha = 1;
    // the hand at now, as a clock's
    const [hx0, hy0] = this.at(this.nowDeg, g.core + 3), [hx1, hy1] = this.at(this.nowDeg, g.rin - 2);
    c.lineCap = 'round';
    c.strokeStyle = FOCUS;
    c.globalAlpha = 0.18;
    c.lineWidth = 4.5 * k;
    c.beginPath();
    c.moveTo(hx0, hy0);
    c.lineTo(hx1, hy1);
    c.stroke();
    c.globalAlpha = 1;
    c.lineWidth = 1.7 * k;
    c.shadowColor = FOCUS;
    c.shadowBlur = 8;
    c.beginPath();
    c.moveTo(hx0, hy0);
    c.lineTo(hx1, hy1);
    c.stroke();
    c.shadowBlur = 0;
    // the hours' clouds on the ring: puffs along it as big as the sky is covered, running into one band in an
    // overcast; grey where it rains, dark at night. every edge first, then every fill: no seams in a band
    const band = g.rout - g.rin, clouds = [];
    for (let i = 0; i < 24; i++) {
      const hr = w.hours[w.i0 + i];
      if (!hr || hr.cloud < 15) {
        continue;
      }
      const d = this.deg(hr.ms) + 7.5 + 2 * Math.sin(t * 0.3 + i * 1.7);
      const night = this.el[Math.floor((d + 360) % 360)] < -3;
      const [x, y] = this.at(d, g.mid - 1.5 * k + (i % 2 ? k : -k) + k * Math.sin(t * 0.45 + i));
      const fill = hr.rain >= 0.1 ? (night ? [62, 72, 96] : [168, 178, 196]) : night ? [74, 86, 114] : [244, 248, 253];
      clouds.push({ x, y, wd: band * (0.45 + 0.62 * hr.cloud / 100), fill });
    }
    for (const pass of [0, 1]) {
      for (const cl of clouds) {
        this.puffs(c, cl.x, cl.y, cl.wd, pass ? rgb(cl.fill) : rgb(mix3(cl.fill, [0, 0, 0], 0.28)), pass ? 0 : 1.5);
      }
    }
    // the rain falling through the ring at its hours, slanted by the wind; snow drifting
    for (let i = 0; i < 24; i++) {
      const hr = w.hours[w.i0 + i];
      if (!hr || hr.rain < 0.05) {
        continue;
      }
      const snow = hr.kind === KIND.SNOW, drops = 3 + Math.min(5, Math.floor(hr.rain * 4)), d0 = this.deg(hr.ms) + 7.5;
      for (let j = 0; j < drops; j++) {
        const ph = (t * (snow ? 0.3 : 1.3) + rnd(i * 16 + j)) % 1;
        let [x, y] = this.at(d0 + (j / (drops - 1) - 0.5) * 13, g.mid);
        y += (ph - 0.5) * band * 1.3;
        x += (ph - 0.5) * 5 * k * (w.from > 180 ? 1 : -1);
        const rr = Math.hypot(x - cx, y - cx);
        if (rr < g.rin + 2 || rr > g.rout - 2) {
          continue;
        }
        c.globalAlpha = Math.min(1, Math.sin(ph * Math.PI) * 1.6);
        if (snow) {
          c.fillStyle = '#ffffff';
          c.beginPath();
          c.arc(x + Math.sin(t * 2 + j) * 1.5, y, 1.3 * k, 0, Math.PI * 2);
          c.fill();
        } else {
          c.strokeStyle = '#8cc8ff';
          c.lineWidth = 1.3;
          c.beginPath();
          c.moveTo(x, y);
          c.lineTo(x - 1.6, y + 6 * k);
          c.stroke();
        }
      }
    }
    c.globalAlpha = 1;
    // now on the ring: the sun, or the moon as it is tonight
    const [nx, ny] = this.at(this.nowDeg, g.mid);
    if (this.el[Math.floor(this.nowDeg) % 360] > -1) {
      sunPic(c, nx, ny, 6.5 * k, t);
    } else {
      const glow = c.createRadialGradient(nx, ny, 0, nx, ny, 16 * k);
      glow.addColorStop(0, 'rgba(160, 176, 210, 0.35)');
      glow.addColorStop(1, 'rgba(160, 176, 210, 0)');
      c.fillStyle = glow;
      c.fillRect(nx - 16 * k, ny - 16 * k, 32 * k, 32 * k);
      moonPic(c, nx, ny, 7 * k, this.moon.lit, this.moon.waxing);
    }
    // every three hours: the wind there on the loop, the temperature outside it in its colour
    c.font = `600 ${Math.round(10 * k + 1)}px ${this.font()}`;
    c.textAlign = 'center';
    c.textBaseline = 'middle';
    for (let i = 0; i < 24; i += 3) {
      const hr = w.hours[w.i0 + i];
      if (!hr) {
        continue;
      }
      const d = this.deg(hr.ms), rl = this.loop[Math.floor(d) % 360];
      const [px, py] = this.at(d, rl), [lx, ly] = this.at(d, rl + 11 * k);
      windArrow(c, px, py, hr.from, hr.wind * 1.852, hr.gust * 1.852, k);
      c.fillStyle = tempColour(hr.temp);
      c.fillText(this.u.temp(hr.temp), lx, ly);
    }
    // the hour under the pointer: a line across the dial there, and the middle says that hour
    let said = null;
    if (this.hover !== null) {
      const ah = ((this.hover - this.nowDeg + 360) % 360) / 15, ms = this.now + ah * 3600000;
      const idx = Math.max(0, Math.min(w.hours.length - 1, w.i0 + Math.floor((ms - w.hours[w.i0].ms) / 3600000)));
      said = { ms, hr: w.hours[idx], temp: this.hourAt(ah, 'temp') };
      const [x0, y0] = this.at(this.hover, g.core + 2), [x1, y1] = this.at(this.hover, g.rout + 2);
      c.strokeStyle = '#eaf7ff';
      c.globalAlpha = 0.5;
      c.lineWidth = 1;
      c.setLineDash([2, 3]);
      c.beginPath();
      c.moveTo(x0, y0);
      c.lineTo(x1, y1);
      c.stroke();
      c.setLineDash([]);
      c.globalAlpha = 1;
      const [dx, dy] = this.at(this.hover, this.loop[Math.floor(this.hover) % 360]);
      c.fillStyle = tempColour(said.temp);
      c.beginPath();
      c.arc(dx, dy, 3 * k, 0, Math.PI * 2);
      c.fill();
    }
    this.core(c, t, said);
  }

  // the middle: now's picture, its temperature big in its colour, the place's clock; or the hour pointed at
  core(c, t, said) {
    const w = this.w, g = this.g, cx = this.cx, k = g.k, f = this.font();
    const temp = said ? said.temp : w.temp, night = this.el[Math.floor(said ? this.hover : this.nowDeg) % 360] < -1;
    const kind = said ? said.hr.kind : w.kind;
    icon(c, kind, night, cx, cx - g.core * 0.62, g.core * 0.42, t);
    c.textAlign = 'center';
    c.textBaseline = 'middle';
    c.fillStyle = tempColour(temp);
    c.shadowColor = tempColour(temp);
    c.shadowBlur = 8;
    c.font = `700 ${Math.round(24 * k)}px ${f}`;
    c.fillText(this.u.temp(temp), cx + 3 * k, cx + 2 * k);
    c.shadowBlur = 0;
    c.font = `600 ${Math.round(9 * k + 1)}px ${f}`;
    c.fillStyle = said ? '#eaf7ff' : FOCUS;
    const clock = (ms) => {
      const h = this.localH(ms), hh = Math.floor(h), mm = Math.floor((h - hh) * 60);
      return `${String(hh).padStart(2, '0')}:${String(mm).padStart(2, '0')}`;
    };
    c.fillText(said ? `${clock(said.ms - (said.ms % 3600000))}` : clock(this.now), cx, cx + g.core * 0.62);
    // that hour in words, under the dial (main.js): its sky, rain, wind and cloud
    let words = '';
    if (said) {
      const u = this.u, hr = said.hr, rain = hr.rain >= 0.05 ? `, RAIN ${hr.rain.toFixed(1)} MM` : '';
      words = `${clock(said.ms - (said.ms % 3600000))} ${kindName(kind)}${rain}, ${u.windNum(hr.wind)}-${u.windNum(hr.gust)} ${u.windUnit}, CLOUD ${Math.round(hr.cloud)}%`;
    }
    if (words !== this.saidHour) {
      this.saidHour = words;
      this.onHour?.(words || null);
    }
  }

  // a cloud on the ring: five puffs along it, the middle one biggest, a rounder top outward
  puffs(c, x, y, wd, colour, grow) {
    const AT = [-0.55, -0.28, 0, 0.28, 0.55], R = [0.17, 0.23, 0.29, 0.24, 0.18], OUT = [0.02, 0.07, 0.09, 0.05, 0];
    let rx = x - this.cx, ry = y - this.cx;
    const l = Math.hypot(rx, ry) || 1;
    rx /= l;
    ry /= l;
    c.fillStyle = colour;
    for (let i = 0; i < 5; i++) {
      c.beginPath();
      c.arc(x - ry * AT[i] * wd + rx * OUT[i] * wd, y + rx * AT[i] * wd + ry * OUT[i] * wd, R[i] * wd + grow, 0, Math.PI * 2);
      c.fill();
    }
  }
}

function sunPic(c, x, y, r, t) {
  const glow = c.createRadialGradient(x, y, 0, x, y, r * 2.8);
  glow.addColorStop(0, 'rgba(255, 205, 80, 0.55)');
  glow.addColorStop(1, 'rgba(255, 205, 80, 0)');
  c.fillStyle = glow;
  c.fillRect(x - r * 3, y - r * 3, r * 6, r * 6);
  c.fillStyle = SUN_C;
  c.beginPath();
  c.arc(x, y, r, 0, Math.PI * 2);
  c.fill();
  c.strokeStyle = SUN_C;
  c.lineWidth = r > 6 ? 1.6 : 1.1;
  const turn = t * 0.14;                               // a turn in some 45 seconds
  for (let i = 0; i < 8; i++) {
    const q = i * Math.PI / 4 + turn;
    c.beginPath();
    c.moveTo(x + Math.sin(q) * r * 1.45, y - Math.cos(q) * r * 1.45);
    c.lineTo(x + Math.sin(q) * r * 1.9, y - Math.cos(q) * r * 1.9);
    c.stroke();
  }
}

// the moon as it is tonight: lit as much as it is, on the side the sun is (the right while it waxes, seen from the
// north), the rest a faint disc of earthshine
export function moonPic(c, x, y, r, lit, waxing) {
  c.fillStyle = 'rgba(238, 242, 250, 0.16)';
  c.beginPath();
  c.arc(x, y, r, 0, Math.PI * 2);
  c.fill();
  const s = waxing ? 1 : -1, e = Math.abs(1 - 2 * lit) * r;
  c.fillStyle = '#eef2fa';
  c.beginPath();
  c.arc(x, y, r, -Math.PI / 2, Math.PI / 2, s < 0);   // the lit side's edge, top to bottom
  c.ellipse(x, y, Math.max(0.01, e), r, 0, Math.PI / 2, -Math.PI / 2, (lit < 0.5) === (s > 0));   // the terminator back up
  c.fill();
}

function windArrow(c, x, y, from, kmh, gust, k) {
  const to = (from + 180) * RAD, len = Math.max(7, Math.min(16, 5 + kmh * 0.35)) * k;
  const dx = Math.sin(to), dy = -Math.cos(to), nx = -dy, ny = dx;
  const col = gust >= 50 ? AMBER : FOCUS, x1 = x + dx * len * 0.5, y1 = y + dy * len * 0.5;
  c.strokeStyle = col;
  c.fillStyle = col;
  c.lineWidth = 1.5;
  c.beginPath();
  c.moveTo(x - dx * len * 0.5, y - dy * len * 0.5);
  c.lineTo(x1 - dx * 2, y1 - dy * 2);
  c.stroke();
  c.beginPath();
  c.moveTo(x1 + dx * 1.5, y1 + dy * 1.5);
  c.lineTo(x1 - dx * 3.5 + nx * 3, y1 - dy * 3.5 + ny * 3);
  c.lineTo(x1 - dx * 3.5 - nx * 3, y1 - dy * 3.5 - ny * 3);
  c.fill();
}

// the sky's picture in the middle: the sun or the moon, a cloud, rain, snow, a bolt, fog
function icon(c, kind, night, x, y, s, t) {
  const cloud = (cx, cy, w, fill) => {
    c.fillStyle = fill;
    c.strokeStyle = '#cfe6f5';
    c.lineWidth = 1.1;
    c.beginPath();
    c.arc(cx - 0.22 * w, cy + 0.02 * w, 0.2 * w, Math.PI * 0.5, Math.PI * 1.5);
    c.arc(cx + 0.02 * w, cy - 0.1 * w, 0.27 * w, Math.PI * 1.1, Math.PI * 1.95);
    c.arc(cx + 0.26 * w, cy + 0.03 * w, 0.18 * w, Math.PI * 1.5, Math.PI * 0.5);
    c.closePath();
    c.fill();
    c.stroke();
  };
  const light = (cx, cy, r) => {
    if (night) {
      c.fillStyle = '#dfe8f5';
      c.beginPath();
      c.arc(cx, cy, r, 0, Math.PI * 2);
      c.fill();
      c.fillStyle = '#030a18';
      c.beginPath();
      c.arc(cx + r * 0.45, cy - r * 0.3, r * 0.85, 0, Math.PI * 2);
      c.fill();
    } else {
      sunPic(c, cx, cy, r, t);
    }
  };
  if (kind === KIND.CLEAR) {
    light(x, y, s * 0.55);
    return;
  }
  if (kind === KIND.FOG) {
    c.strokeStyle = '#cfe6f5';
    c.lineWidth = 1.6;
    c.lineCap = 'round';
    for (let i = 0; i < 3; i++) {
      c.beginPath();
      c.moveTo(x - s * (0.8 - i * 0.12), y - s * 0.3 + i * s * 0.35);
      c.lineTo(x + s * (0.8 - i * 0.12), y - s * 0.3 + i * s * 0.35);
      c.stroke();
    }
    return;
  }
  if (kind === KIND.PARTLY) {
    light(x - s * 0.35, y - s * 0.25, s * 0.42);
  }
  cloud(x + (kind === KIND.PARTLY ? s * 0.15 : 0), y, s * 1.6, '#0b1a33');
  if (kind === KIND.DRIZZLE || kind === KIND.RAIN || kind === KIND.STORM) {
    c.strokeStyle = RAIN_C;
    c.lineWidth = 1.4;
    for (const dx of kind === KIND.DRIZZLE ? [-0.3, 0.3] : [-0.45, 0, 0.45]) {
      const ph = (t * 1.6 + dx * 3) % 1;
      c.globalAlpha = Math.sin(ph * Math.PI);
      c.beginPath();
      c.moveTo(x + dx * s, y + s * (0.35 + ph * 0.4));
      c.lineTo(x + dx * s - s * 0.1, y + s * (0.6 + ph * 0.4));
      c.stroke();
    }
    c.globalAlpha = 1;
  }
  if (kind === KIND.SNOW) {
    c.fillStyle = '#eaf7ff';
    for (const dx of [-0.45, 0, 0.45]) {
      const ph = (t * 0.5 + dx * 3 + 1) % 1;
      c.globalAlpha = Math.sin(ph * Math.PI);
      c.beginPath();
      c.arc(x + dx * s + Math.sin(t * 2 + dx * 9) * 1.2, y + s * (0.4 + ph * 0.5), 1.4, 0, Math.PI * 2);
      c.fill();
    }
    c.globalAlpha = 1;
  }
  if (kind === KIND.STORM) {
    c.fillStyle = AMBER;
    c.globalAlpha = (t % 2.2) < 0.25 ? 1 : 0.7;
    c.beginPath();
    c.moveTo(x + s * 0.05, y + s * 0.2);
    c.lineTo(x - s * 0.2, y + s * 0.65);
    c.lineTo(x + s * 0.02, y + s * 0.65);
    c.lineTo(x - s * 0.1, y + s * 1.0);
    c.lineTo(x + s * 0.28, y + s * 0.5);
    c.lineTo(x + s * 0.06, y + s * 0.5);
    c.lineTo(x + s * 0.2, y + s * 0.2);
    c.closePath();
    c.fill();
    c.globalAlpha = 1;
  }
}

function mix3(a, b, f) {
  const k = Math.max(0, Math.min(1, f));
  return [a[0] + (b[0] - a[0]) * k, a[1] + (b[1] - a[1]) * k, a[2] + (b[2] - a[2]) * k];
}
function rgb(c) {
  return `rgb(${Math.round(c[0])}, ${Math.round(c[1])}, ${Math.round(c[2])})`;
}
