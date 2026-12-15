// The sun and the moon over the map, where they really are now: worked out here in the page, no service asked.
// The moon in its phase, its lit side turned where the sun is, its seas where they are on its face; its light is the
// map's light (map.js moonDir, moonK): the slopes that face it are lit, as bright as it is full and high. The sun:
// its glow on the horizon at dusk and dawn, a disc when it is up, the stars go as it comes. A tap on either: a card.
// The sums are the short ones of the almanacs (Meeus's main terms): the moon right to a few tenths of a degree, the
// sun to a hundredth, rises and sets to a minute or two. ?time=2026-12-14T21:30:00Z shows another moment.
import * as THREE from 'three';

const RAD = Math.PI / 180;
const DAY = 86400000;

// ------------------------------------------------------------------ the sums
function days(t) {                                      // days from 2000-01-01 12:00 TT (near enough UTC here)
  return t / DAY + 2440587.5 - 2451545.0;
}

function sunEq(d) {
  const g = (357.529 + 0.98560028 * d) * RAD;
  const L = (280.459 + 0.98564736 * d + 1.915 * Math.sin(g) + 0.020 * Math.sin(2 * g)) * RAD;
  const e = (23.439 - 0.00000036 * d) * RAD;
  return {
    ra: Math.atan2(Math.cos(e) * Math.sin(L), Math.cos(L)),
    dec: Math.asin(Math.sin(e) * Math.sin(L)),
    lon: L,
    km: 149598000 * (1.00014 - 0.01671 * Math.cos(g) - 0.00014 * Math.cos(2 * g)),
  };
}

function moonEq(d) {
  const Lp = (218.316 + 13.176396 * d) * RAD, M = (134.963 + 13.064993 * d) * RAD, F = (93.272 + 13.229350 * d) * RAD;
  const D = (297.850 + 12.190749 * d) * RAD, Ms = (357.529 + 0.98560028 * d) * RAD;
  const lon = Lp + RAD * (6.289 * Math.sin(M) + 1.274 * Math.sin(2 * D - M) + 0.658 * Math.sin(2 * D)
    + 0.214 * Math.sin(2 * M) - 0.186 * Math.sin(Ms) - 0.114 * Math.sin(2 * F));
  const lat = RAD * (5.128 * Math.sin(F) + 0.2806 * Math.sin(M + F) + 0.2777 * Math.sin(M - F) + 0.1732 * Math.sin(2 * D - F));
  const km = 385001 - 20905 * Math.cos(M) - 3699 * Math.cos(2 * D - M) - 2956 * Math.cos(2 * D);
  const e = (23.439 - 0.00000036 * d) * RAD;
  return {
    ra: Math.atan2(Math.sin(lon) * Math.cos(e) - Math.tan(lat) * Math.sin(e), Math.cos(lon)),
    dec: Math.asin(Math.sin(lat) * Math.cos(e) + Math.cos(lat) * Math.sin(e) * Math.sin(lon)),
    lon,
    km,
  };
}

// where it stands in the sky of a place: az from the north through the east, el over the horizon, q the turn of
// its north from straight up (the parallactic angle)
function horizon(eq, d, lat, lon) {
  const lst = (280.46061837 + 360.98564736629 * d + lon) * RAD;
  const H = lst - eq.ra, phi = lat * RAD;
  const el = Math.asin(Math.sin(phi) * Math.sin(eq.dec) + Math.cos(phi) * Math.cos(eq.dec) * Math.cos(H));
  const az = Math.atan2(Math.sin(H), Math.cos(H) * Math.sin(phi) - Math.tan(eq.dec) * Math.cos(phi)) + Math.PI;
  const q = Math.atan2(Math.sin(H), Math.tan(phi) * Math.cos(eq.dec) - Math.sin(eq.dec) * Math.cos(H));
  return { az: (az + 2 * Math.PI) % (2 * Math.PI), el, q };
}

function sunAt(t, lat, lon) {
  const d = days(t), s = sunEq(d);
  return { ...horizon(s, d, lat, lon), eq: s };
}

function moonAt(t, lat, lon) {
  const d = days(t), m = moonEq(d), s = sunEq(d), h = horizon(m, d, lat, lon);
  h.el -= Math.asin(6378.14 / m.km * Math.cos(h.el));  // seen from the ground, not the earth's middle: up to a degree lower
  const cpsi = Math.sin(s.dec) * Math.sin(m.dec) + Math.cos(s.dec) * Math.cos(m.dec) * Math.cos(s.ra - m.ra);
  const psi = Math.acos(Math.max(-1, Math.min(1, cpsi)));
  const i = Math.atan2(s.km * Math.sin(psi), m.km - s.km * Math.cos(psi));
  // the bright limb's angle from the moon's north, through the east
  const chi = Math.atan2(Math.cos(s.dec) * Math.sin(s.ra - m.ra), Math.sin(s.dec) * Math.cos(m.dec) - Math.cos(s.dec) * Math.sin(m.dec) * Math.cos(s.ra - m.ra));
  const age = ((m.lon - s.lon) % (2 * Math.PI) + 2 * Math.PI) % (2 * Math.PI);
  return { ...h, i, chi, lit: (1 + Math.cos(i)) / 2, waxing: age < Math.PI, eq: m };
}

// the next time el crosses h0 going up (rise) and going down (set), within 26 hours; null if not (a polar day)
function nextCross(at, t0, lat, lon, h0) {
  const STEP = 5 * 60000;
  let rise = null, set = null, t = t0, was = at(t, lat, lon).el - h0;
  for (let k = 0; k < 26 * 12 && (rise === null || set === null); k++) {
    const t1 = t + STEP, now = at(t1, lat, lon).el - h0;
    if (was < 0 && now >= 0 && rise === null) {
      rise = t + STEP * (-was / (now - was));
    } else if (was >= 0 && now < 0 && set === null) {
      set = t + STEP * (was / (was - now));
    }
    t = t1;
    was = now;
  }
  return { rise, set };
}

// ------------------------------------------------------------------ words
const WINDS = ['NORTH', 'NORTH-EAST', 'EAST', 'SOUTH-EAST', 'SOUTH', 'SOUTH-WEST', 'WEST', 'NORTH-WEST'];
const wind = (az) => WINDS[Math.round(az / RAD / 45) % 8];
function inTime(ms) {
  const m = Math.max(0, Math.round(ms / 60000)), h = Math.floor(m / 60);
  return h ? `IN ${h} H ${m % 60} MIN` : `IN ${m} MIN`;
}
function phaseName(m) {
  if (m.lit < 0.03) {
    return 'NEW MOON';
  }
  if (m.lit > 0.97) {
    return 'FULL MOON';
  }
  if (Math.abs(m.lit - 0.5) < 0.04) {
    return m.waxing ? 'FIRST QUARTER' : 'LAST QUARTER';
  }
  return `${m.waxing ? 'WAXING' : 'WANING'} ${m.lit < 0.5 ? 'CRESCENT' : 'GIBBOUS'}`;
}

// ------------------------------------------------------------------ the pictures
const MOON_FRAG = `
uniform vec3 lightDir; uniform vec2 eAxis; uniform vec2 nAxis; uniform float lit; uniform float alpha;
varying vec2 vUv;
float sea(vec2 p, vec2 c, vec2 r) { vec2 d = (p - c) / r; return exp(-dot(d, d) * 2.2); }
void main() {
  vec2 p = (vUv * 2.0 - 1.0) * 2.6;                     // the disc 1 across the middle, its halo round it
  float r = length(p);
  vec3 n = vec3(p, sqrt(max(0.0, 1.0 - r * r)));
  float day = smoothstep(-0.05, 0.07, dot(n, lightDir));
  vec2 f = vec2(dot(p, eAxis), dot(p, nAxis));           // on its face: east, north as seen from here
  float seas = sea(f, vec2(-0.72, 0.28), vec2(0.13, 0.11)) + sea(f, vec2(-0.33, 0.12), vec2(0.2, 0.17))
    + sea(f, vec2(-0.3, 0.45), vec2(0.15, 0.14)) + sea(f, vec2(0.28, 0.5), vec2(0.24, 0.2))
    + sea(f, vec2(0.55, 0.0), vec2(0.22, 0.42)) + sea(f, vec2(0.12, -0.38), vec2(0.17, 0.13)) + sea(f, vec2(-0.58, -0.12), vec2(0.13, 0.16));
  vec3 face = vec3(0.93, 0.95, 1.0) * (1.0 - 0.32 * min(seas, 1.0));
  float disc = 1.0 - smoothstep(0.96, 1.0, r);
  vec3 c = face * disc * (day * 0.62 + 0.012);           // under the glow's cut: the seas and the phase stay; the dark part the earth's light, just
  c += vec3(0.55, 0.7, 0.95) * (1.0 - disc) * exp(-(r - 1.0) * 2.4) * 0.22 * lit;   // a halo, as bright as it is full
  gl_FragColor = vec4(c * alpha, 1.0);
  #include <colorspace_fragment>
}`;
const GLOW_FRAG = `
uniform vec3 inner; uniform vec3 outer; uniform float alpha; uniform float disc; uniform float warm;
varying vec2 vUv;
void main() {
  vec2 p = vUv * 2.0 - 1.0;
  float r = length(p * vec2(1.0, 2.6));                  // wide along the horizon, low
  float fall = exp(-r * r * 3.2) * (1.0 - smoothstep(0.55, 1.0, length(p)));   // nothing left at the quad's edge
  vec3 c = mix(mix(outer, inner, warm), outer, smoothstep(0.0, 0.8, r)) * fall;
  float s = length(p) * 14.0;                            // the sun itself, when it is up
  c += vec3(1.0, 0.93, 0.78) * disc * (1.0 - smoothstep(0.8, 1.0, s)) * 1.6;
  gl_FragColor = vec4(c * alpha, 1.0);
  #include <colorspace_fragment>
}`;
const VERT = `varying vec2 vUv; void main() { vUv = uv; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }`;
const ORANGE = new THREE.Color('#ff9a4a'), NOON = new THREE.Color('#ffe7b8');
const additive = (frag, uniforms) => new THREE.ShaderMaterial({ vertexShader: VERT, fragmentShader: frag, uniforms, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending });

/* drawn on the stars' dome round home, as the stars are, and their height over the horizon squeezed, as the planes'
 * heights are: a camera that looks down at the map sees only the sky's lowest band, and the moon at 55 degrees would
 * be out of every view but the side's. so the way it is (its azimuth) is true, its height a quarter, and the card
 * says the real one. the light on the relief comes from its true way */
const DOME = 75;
const shownEl = (el) => (el > 0 ? 2 * RAD + el * 0.25 : el);
const MOON_SIZE = 3.0 * RAD;                             // six times as wide as it is: a mark the eye finds over a map

export class Heavens {
  constructor(scene, overlay, time) {
    this.time = time;                                    // () => the moment, ms
    this.lat = 0;
    this.lon = 0;
    this.at = -1e12;
    this.moonMat = additive(MOON_FRAG, { lightDir: { value: new THREE.Vector3(0, 0, 1) }, eAxis: { value: new THREE.Vector2(-1, 0) }, nAxis: { value: new THREE.Vector2(0, 1) }, lit: { value: 1 }, alpha: { value: 1 } });
    this.moon = new THREE.Mesh(new THREE.PlaneGeometry(1, 1), this.moonMat);
    this.moon.frustumCulled = false;
    this.moon.renderOrder = -1;
    this.glowMat = additive(GLOW_FRAG, { inner: { value: new THREE.Color('#ff9a4a') }, outer: { value: new THREE.Color('#3b3a8e') }, alpha: { value: 0 }, disc: { value: 0 }, warm: { value: 0 } });
    this.glow = new THREE.Mesh(new THREE.PlaneGeometry(1, 1), this.glowMat);
    this.glow.frustumCulled = false;
    this.glow.renderOrder = -1;
    scene.add(this.moon, this.glow);
    this.moonEl = document.createElement('div');
    this.moonEl.className = 'label sky';
    this.sunEl = document.createElement('div');
    this.sunEl.className = 'label sky';
    overlay.append(this.moonEl, this.sunEl);
    this.onPick = null;                                  // a tap on a name held at the edge: its card
    this.moonEl.addEventListener('click', () => this.onPick?.({ heavenly: 'moon' }));
    this.sunEl.addEventListener('click', () => this.onPick?.({ heavenly: 'sun' }));
    this.v = new THREE.Vector3();
    this.m0 = new THREE.Vector3();                      // the ground under the camera (frame)
    this.m = null;
    this.s = null;
    this.moonPx = null;
    this.sunPx = null;
  }

  setPlace(lat, lon) {
    this.lat = lat;
    this.lon = lon;
    this.at = -1e12;
  }

  // the sums every 10 s, rises and sets every minute
  sums() {
    const t = this.time();
    if (t - this.at < 10000) {
      return;
    }
    const again = t - this.at > 60000;
    this.at = t;
    this.m = moonAt(t, this.lat, this.lon);
    this.s = sunAt(t, this.lat, this.lon);
    if (again) {
      this.moonTimes = nextCross(moonAt, t, this.lat, this.lon, 0.125 * RAD - 0.95 * RAD);
      this.sunTimes = nextCross(sunAt, t, this.lat, this.lon, -0.833 * RAD);
    }
  }

  // what the map and the sky take from them: the light's way and strength, the stars, the dusk
  light() {
    this.sums();
    const m = this.m, s = this.s;
    const up = Math.max(0, Math.sin(m.el));
    const day = smoothstep(-2 * RAD, 4 * RAD, s.el);    // by day the sun lights the hills, by night the moon
    const mk = 0.35 + 0.95 * Math.min(1, up * 3) * (0.25 + 0.75 * m.lit);   // never quite gone: the relief still reads
    const dir = new THREE.Vector2(Math.sin(m.az), -Math.cos(m.az)).lerp(new THREE.Vector2(Math.sin(s.az), -Math.cos(s.az)), day);
    return {
      dir: dir.lengthSq() > 1e-6 ? dir.normalize() : new THREE.Vector2(-Math.SQRT1_2, -Math.SQRT1_2),
      k: mk + (1.3 - mk) * day,
      stars: 1 - smoothstep(-12 * RAD, -4 * RAD, s.el),
      dusk: Math.pow(smoothstep(-16 * RAD, -1 * RAD, s.el), 2) * (1 - smoothstep(4 * RAD, 20 * RAD, s.el)),   // faint long after the sun is down
      day: smoothstep(-6 * RAD, 6 * RAD, s.el),
    };
  }

  dirOf(az, el, out) {
    return out.set(Math.sin(az) * Math.cos(el), Math.sin(el), -Math.cos(az) * Math.cos(el));
  }

  frame(camera, w, h) {
    this.sums();
    const m = this.m, s = this.s;
    // the moon: turned to the camera; its lit side to the sun, its north as the sky turns it
    const d = this.dirOf(m.az, shownEl(m.el), this.v);
    // on a dome round the ground under the camera, not round home: the camera goes far out with a thing followed, and the
    // sun's glow, a plane, stood in the ground there
    const under = this.m0.set(camera.position.x, 0, camera.position.z);
    this.moon.position.copy(d).multiplyScalar(DOME).add(under);
    this.moon.quaternion.copy(camera.quaternion);
    this.moon.scale.setScalar(DOME * Math.tan(MOON_SIZE / 2) * 2 * 2.6);
    const th = m.chi - m.q;                              // the bright limb from straight up, through the east (left)
    const bx = -Math.sin(th), by = Math.cos(th);
    this.moonMat.uniforms.lightDir.value.set(bx * Math.sin(m.i), by * Math.sin(m.i), Math.cos(m.i));
    this.moonMat.uniforms.eAxis.value.set(-Math.cos(m.q), Math.sin(m.q));   // its north turned by q from up, its east
    this.moonMat.uniforms.nAxis.value.set(Math.sin(m.q), Math.cos(m.q));    // a quarter turn on, to the left
    this.moonMat.uniforms.lit.value = m.lit;
    const mUp = smoothstep(-2 * RAD, 1 * RAD, m.el);
    this.moonMat.uniforms.alpha.value = mUp;
    this.moon.visible = mUp > 0.01;
    // the sun: a glow along the horizon under it at dusk and dawn, the disc over it when it is up
    const lt = this.light();
    this.dirOf(s.az, Math.max(shownEl(s.el), 1.5 * RAD), this.v);
    this.glow.position.copy(this.v).multiplyScalar(DOME).add(under);
    this.glow.quaternion.copy(camera.quaternion);
    this.glow.scale.set(DOME * 0.95, DOME * 0.95, 1);
    this.glowMat.uniforms.alpha.value = 0.7 * Math.max(lt.dusk, 0.6 * lt.day);
    this.glowMat.uniforms.warm.value = smoothstep(-8 * RAD, -1 * RAD, s.el);   // orange near the sun's going, deep blue after,
    this.glowMat.uniforms.inner.value.copy(ORANGE).lerp(NOON, smoothstep(6 * RAD, 20 * RAD, s.el));   // pale when it is high
    this.glowMat.uniforms.disc.value = smoothstep(-0.5 * RAD, 1 * RAD, s.el);
    this.glow.visible = this.glowMat.uniforms.alpha.value > 0.01;
    // their names
    this.moonPx = this.put(this.moonEl, this.moon.position, camera, w, h, this.moon.visible, `<b>MOON</b> ${Math.round(m.lit * 100)}%`);
    const sunWord = s.el > 0 ? 'SUN' : s.el > -18 * RAD ? (s.az > Math.PI ? 'DUSK' : 'DAWN') : '';
    this.sunPx = this.put(this.sunEl, this.glow.position, camera, w, h, this.glow.visible && sunWord, `<b>${sunWord}</b>`);
  }

  // its name beside it. out of the picture: held at the edge nearest to it, with an arrow to where it is, so the eye
  // knows it is there and a turn finds it
  put(el, p, camera, w, h, on, html) {
    const v = this.v.copy(p).project(camera);
    let x = (v.x + 1) / 2 * w, y = (1 - v.y) / 2 * h;
    const inside = v.z < 1 && x > 0 && x < w - 60 && y > 30 && y < h - 30;
    let edge = false;
    if (on && !inside) {
      const c = this.v.copy(p).applyMatrix4(camera.matrixWorldInverse);   // where it is from the camera: x right, z back
      if (c.z < 0 && x > 0 && x < w - 60 && y <= 30) {
        y = 48;
        html += ' \u25B2';
      } else {
        const right = c.x >= 0;
        x = right ? w - 130 : 4;
        y = Math.max(200, Math.min(h - 130, c.z < 0 ? y : h * 0.4));
        html = right ? html + ' \u25B6\uFE0E' : '\u25C0\uFE0E ' + html;   // FE0E: as text, never a coloured emoji
      }
      edge = true;
    }
    const shown = on && (inside || edge);
    el.style.opacity = shown ? (edge ? '0.6' : '0.9') : '0';
    el.style.pointerEvents = shown && edge ? 'auto' : 'none';   // at the edge it is a button; in the sky a tap finds it
    el.style.cursor = shown && edge ? 'pointer' : '';
    if (!shown) {
      return null;
    }
    if (el.innerHTML !== html) {
      el.innerHTML = html;
    }
    el.style.transform = `translate(${(edge && x < 10 ? x : x + 16).toFixed(1)}px, ${(y - 7).toFixed(1)}px)`;
    return edge ? null : { x, y };
  }

  // a tap near either: { heavenly: 'moon' | 'sun' }
  pick(x, y) {
    if (this.moonPx && Math.hypot(this.moonPx.x - x, this.moonPx.y - y) < 32) {
      return { heavenly: 'moon' };
    }
    if (this.sunPx && Math.hypot(this.sunPx.x - x, this.sunPx.y - y) < 40) {
      return { heavenly: 'sun' };
    }
    return null;
  }

  card(which) {
    this.sums();
    const t = this.time(), rows = [];
    let title, sub;
    const when = (x, word) => (x.rise !== null && (x.set === null || x.rise < x.set) ? [word[0], inTime(x.rise - t)] : x.set !== null ? [word[1], inTime(x.set - t)] : null);
    if (which.heavenly === 'moon') {
      const m = this.m;
      title = 'THE MOON';
      sub = phaseName(m);
      rows.push(['LIT', `${Math.round(m.lit * 100)}%`]);
      rows.push(m.el > 0 ? ['UP', `${Math.round(m.el / RAD)}° IN THE ${wind(m.az)}`] : ['DOWN', `${Math.round(-m.el / RAD)}° UNDER, ${wind(m.az)}`]);
      rows.push(['AWAY', `${Math.round(m.eq.km).toLocaleString('en-US')} KM`]);
      const n = when(this.moonTimes, ['RISES', 'SETS']);
      if (n) {
        rows.push(n);
      }
    } else {
      const s = this.s;
      title = 'THE SUN';
      sub = s.el > 0 ? 'DAY' : s.el > -6 * RAD ? 'CIVIL TWILIGHT' : s.el > -12 * RAD ? 'NAUTICAL TWILIGHT' : s.el > -18 * RAD ? 'ASTRONOMICAL TWILIGHT' : 'NIGHT';
      rows.push(s.el > 0 ? ['UP', `${Math.round(s.el / RAD)}° IN THE ${wind(s.az)}`] : ['DOWN', `${Math.round(-s.el / RAD)}° UNDER, ${wind(s.az)}`]);
      const n = when(this.sunTimes, ['RISES', 'SETS']);
      if (n) {
        rows.push(n);
      }
    }
    return `<button class="x" type="button" aria-label="Close">X</button>
      <h3>${title}</h3><div class="sub">${sub}</div>
      <dl>${rows.map(([k, v]) => `<dt>${k}</dt><dd>${v}</dd>`).join('')}</dl>
      <p class="made">Where it is now over this map, worked out in this page.</p>`;
  }
}

function smooth01(u) {
  return u * u * (3 - 2 * u);
}
function smoothstep(a, b, x) {
  return smooth01(Math.max(0, Math.min(1, (x - a) / (b - a))));
}

export const _test = { sunAt, moonAt, nextCross, phaseName };
export { sunAt, moonAt };
