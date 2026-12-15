// The weather in the map's 3D: what the HUD says in words, here where it is.
//   the wind: thin streaks going its way, low over the ground; and in the side view, at each flight level's ring, the
//     wind aloft there (the HUD's numbers on the rings' names, things.js). sped up forty times, so it is seen to blow
//   the clouds: three sheets, low (some 1.4 km), middle (4.5) and high (9), each as covered as Open-Meteo says, going
//     with its own level's wind; lit by the moon from above and the town from below. round what the camera looks at
//     they thin, a window the radar sees through
//   rain and snow under the low clouds, slanting with the wind; in a thunderstorm, now and then a stroke of lightning
//     and the clouds lit by it (not with ?calm or reduced motion)
//   fog: the map goes into the night nearer (main.js, the map's fade)
// Two layers (main.js LAYERS): WEATHER the wind, rain, snow, lightning and fog (its sheet too); CLOUDS the clouds, off at
// first (to one who comes new they are a haze over the map).
// Quality steps (main.js LEVELS): Q3 and Q2 three cloud sheets, Q1 two, Q0 one and half the streaks.
// The clouds' noise is a picture made once (clouds.wasm, or the same sums here without it), read by the sheets; it
// was worked out for every pixel of every frame before, some 6.5 ms of a GT 710's frame (measured).
import * as THREE from 'three';
import { shown } from './map.js';
import { KIND } from './weather.js';

const KT = 1.852 / 3600;                                 // knots in km a second
const FT = 0.0003048;
const DEG = Math.PI / 180;
const FAST = 40;                                         // the wind and the clouds sped up this much
const RINGS = [50, 100, 200, 300, 400];                  // the flight levels the winds aloft are drawn at (things.js LEVELS)
export const NOISE = { size: 1024, period: 16, octaves: 4, seed: 7 };   // the noise's picture: pixels across, cells across, octaves
const CLOUD_KM = [1.4, 4.5, 9];

// The three sheets in one pass (they were a mesh each: in a storm 1.3 ms of a GT 710's frame at 1171x676, the one pass
// 1.06, measured side by side in one page; most of it is working each pixel out, not the blending): a plane carries
// the pass, and each of its pixels follows the eye's ray to every sheet's height, reads the noise there and lays the
// sheets one over another, the far one first, blended into the picture once. The ground still hides them as it did: only the low sheet can be behind a hill (the middle one is at
// 4.5 km), so the plane that carries the rays going down is the low sheet's own, drawn twice - where the ground is not
// in front of it all three, and where it is (a depth test the other way) only the two above it; each pixel is drawn
// by one of the two. The rays going up are carried by the lowest sheet above the camera: a hill in front of that one
// hides all of them.
const CLOUD_VERT = `varying vec3 vP; void main() { vec4 w = modelMatrix * vec4(position, 1.0); vP = w.xyz; gl_Position = projectionMatrix * viewMatrix * w; }`;
const CLOUD_FRAG = `
uniform float height[3]; uniform float on[3]; uniform vec2 drift[3]; uniform float cover[3]; uniform float alpha[3];
uniform float scale[3]; uniform vec2 along[3]; uniform float squash[3]; uniform vec3 cLit[3]; uniform vec3 cDark[3];
uniform vec3 cWarm[3]; uniform vec2 seedAt[3]; uniform vec2 target; uniform float edge; uniform vec2 mid; uniform float flash;
uniform sampler2D noiseTex; uniform float period; uniform float from;
varying vec3 vP;
// (each sheet called by its number written out, never by one worked out: an array read by a worked-out number is put
// in slow memory, and the pass cost more than the three meshes it replaced: 1.6 ms - measured)
// where the ray meets sheet i: ahead of the camera only, if the sheet is shown and this carrier draws it
bool meets(int i, vec3 ray, out vec2 w) {
  float s = (height[i] - cameraPosition.y) / ray.y;
  w = cameraPosition.xz + ray.xz * s;
  return s > 0.0 && on[i] > 0.5 && float(i) >= from;
}
// its fade at the map's edge
float rim(vec2 w) { return 1.0 - smoothstep(edge * 0.5, edge * 0.95, length(w - mid)); }
// sheet i where the ray meets it (at w, faded at the edge by r): its colour, and how much of it there is (0: none)
vec4 sheet(int i, bool met, vec2 w, float r) {
  if (!met) { return vec4(0.0); }
  // in the wind's frame, drawn out along it (the high ones most: cirrus); the noise from its picture, each sheet at
  // its own place in it
  vec2 q = w + drift[i];
  vec2 p = vec2(dot(q, along[i]), dot(q, vec2(-along[i].y, along[i].x)) * squash[i]) / scale[i];
  float n = texture2D(noiseTex, p / period + seedAt[i]).r;
  float t = mix(0.86, 0.18, cover[i]);
  float d = smoothstep(t - 0.1, t + 0.22, n);
  float k = d * alpha[i] * r;
  k *= mix(0.1, 1.0, smoothstep(1.2, 5.0, length(w - target)));   // the window round what the camera looks at
  k = k < 0.002 ? 0.0 : k;                             // clear sky: nothing of it
  vec3 col = mix(cDark[i], cLit[i], smoothstep(t, t + 0.5, n)) + cWarm[i] * (1.0 - d * 0.5) + vec3(0.75, 0.75, 1.0) * flash * d;
  return vec4(col, k);
}
// a sheet laid over what is behind it
void over(vec4 s, inout vec3 c, inout float a) {
  c = s.rgb * s.a + c * (1.0 - s.a);
  a = s.a + a * (1.0 - s.a);
}
void main() {
  vec3 ray = vP - cameraPosition;
  // beyond the map's edge for every sheet: nothing, left before the noise is read
  vec2 w0, w1, w2;
  bool m0 = meets(0, ray, w0), m1 = meets(1, ray, w1), m2 = meets(2, ray, w2);
  float r0 = m0 ? rim(w0) : 0.0, r1 = m1 ? rim(w1) : 0.0, r2 = m2 ? rim(w2) : 0.0;
  if (max(r0, max(r1, r2)) <= 0.0) { discard; }
  // the far one first: going down the low sheet, going up the high one
  vec4 s0 = sheet(0, m0, w0, r0), s1 = sheet(1, m1, w1, r1), s2 = sheet(2, m2, w2, r2);
  vec3 c = vec3(0.0); float a = 0.0;
  over(ray.y < 0.0 ? s0 : s2, c, a);
  over(s1, c, a);
  over(ray.y < 0.0 ? s2 : s0, c, a);
  if (a < 0.002) { discard; }                          // clear sky: nothing blended into the picture
  gl_FragColor = vec4(c / a, a);
  #include <colorspace_fragment>
}`;

export class WeatherScene {
  constructor(scene) {
    this.scene = scene;
    this.w = null;
    this.mx = this.mz = 0;                              // the map's middle (setGround)
    this.on = true;                                     // the weather in the picture: wind, rain, snow, lightning (WEATHER)
    this.cloudsOn = true;                               // the clouds, a layer of their own (CLOUDS)
    this.fogKm = 0.08;                                  // the fog's top (setGround)
    this.ground = null;
    this.time = 0;
    // the streaks, the rain and the lightning: one buffer of lines each, filled each frame
    this.lines = lineSet(9000, 1);
    this.bolt = lineSet(160, 3);
    scene.add(this.lines.obj, this.bolt.obj);
    // the clouds: three sheets, drawn in one pass (CLOUD_FRAG) by three carriers that share its uniforms
    this.clouds = CLOUD_KM.map((km) => ({ km, drift: new THREE.Vector2() }));
    const three = (make) => [make(0), make(1), make(2)];
    this.cloudU = {
      height: { value: [0, 0, 0] }, on: { value: [0, 0, 0] }, drift: { value: three(() => new THREE.Vector2()) },
      cover: { value: [0, 0, 0] }, alpha: { value: [0.42, 0.3, 0.22] }, scale: { value: [1.6, 2.6, 3.4] },
      along: { value: three(() => new THREE.Vector2(1, 0)) }, squash: { value: [1, 1.3, 3.2] },
      cLit: { value: three(() => new THREE.Color()) }, cDark: { value: three(() => new THREE.Color()) }, cWarm: { value: three(() => new THREE.Color()) },
      seedAt: { value: three((i) => new THREE.Vector2(0.13 + i * 0.37, 0.71 + i * 0.29)) },
      target: { value: new THREE.Vector2() }, edge: { value: 10 }, mid: { value: new THREE.Vector2() }, flash: { value: 0 }, noiseTex: { value: null }, period: { value: NOISE.period },
    };
    const disc = new THREE.CircleGeometry(1, 64).rotateX(-Math.PI / 2);
    const carrier = (from, depthFunc, order) => {
      const mat = new THREE.ShaderMaterial({
        vertexShader: CLOUD_VERT,
        fragmentShader: CLOUD_FRAG,
        transparent: true,
        depthWrite: false,
        depthFunc,
        side: THREE.DoubleSide,
        uniforms: { ...this.cloudU, from: { value: from } },
      });
      const mesh = new THREE.Mesh(disc, mat);
      mesh.renderOrder = order;                          // after the sky, before what flies: a plane above it stays bright
      mesh.frustumCulled = false;
      mesh.visible = false;
      scene.add(mesh);
      return mesh;
    };
    this.down = carrier(0, THREE.LessEqualDepth, -0.5);        // the rays going down, where the ground is behind the low sheet
    this.up = carrier(0, THREE.LessEqualDepth, -0.5);          // the rays going up
    this.downOver = carrier(1, THREE.GreaterDepth, -0.45);     // going down where the ground is in front of the low sheet:
                                                               // the two above it only (last: the depth test the other way)
    this.streaks = [];
    this.drops = [];
    this.strikeAt = 3;
    this.flash = 0;
    this.boltLife = 0;
    this.onStrike = null;                                // (x, y, z): a ping where it struck (main.js)
    // the noise's picture: the sheets wait for it (a few ms)
    this.noise = null;
    this.noiseBy = '';
    cloudNoise().then(({ data, by, ms }) => {
      const tex = new THREE.DataTexture(data, NOISE.size, NOISE.size, THREE.RedFormat, THREE.UnsignedByteType);
      tex.wrapS = THREE.RepeatWrapping;
      tex.wrapT = THREE.RepeatWrapping;
      tex.generateMipmaps = true;                       // far off the sheet reads it smaller: no glitter
      tex.minFilter = THREE.LinearMipmapLinearFilter;
      tex.magFilter = THREE.LinearFilter;
      tex.needsUpdate = true;
      this.cloudU.noiseTex.value = tex;
      this.noise = tex;
      this.noiseBy = `${by} in ${Math.round(ms)} ms`;
    });
  }

  // a new place's ground, or a new weather
  setGround(g) {
    this.ground = g;
    this.mx = g.cx;                                     // the map's middle: home's, or where it went along with a thing
    this.mz = g.cz;
    this.streaks = [];
    this.drops = [];
    // the fog's top: 80 m over the low ground of the place (a quarter of the map lower, the sea as 0), so it fills the
    // valleys and the hills stand out of it. it lay at 80 m over the sea, under the ground of any place higher
    const hs = [];
    for (let iz = -15; iz <= 15; iz++) {
      for (let ix = -15; ix <= 15; ix++) {
        const x = ix / 15 * g.edge * 0.9, z = iz / 15 * g.edge * 0.9;
        if (x * x + z * z <= g.edge * g.edge * 0.81) {
          hs.push(Math.max(0, g.metres(g.cx + x, g.cz + z)));
        }
      }
    }
    hs.sort((a, b) => a - b);
    this.fogKm = (hs.length ? hs[Math.floor(hs.length / 4)] : 0) / 1000 + 0.08;
  }

  setWeather(w) {
    this.w = w;
    this.drops = [];
  }

  // the wind at level i (0 the ground's, 1..5 the rings'), as a way and km a second (sped up)
  windAt(i) {
    const w = this.w;
    const a = i === 0 ? { kt: w.wind, from: w.from } : w.aloft[i - 1];
    const to = (a.from + 180) * DEG, v = a.kt * KT * FAST;
    return { x: Math.sin(to) * v, z: -Math.cos(to) * v, kt: a.kt };
  }

  // the planes that carry the clouds' pass this frame (CLOUD_FRAG), round the camera c: under it the low sheet's, as
  // far out as a ray going down still meets a lit sheet there (the higher a sheet is, the further on the ray meets
  // the low one's height; held inside the camera's 220); over it the lowest sheet above it, as far as the map reaches
  carry(c, edge) {
    const h = this.cloudU.height.value, on = this.cloudU.on.value;
    const out = Math.hypot(c.x, c.z) + edge;
    let fan = 0;
    for (let i = 0; i < 3; i++) {
      if (on[i] && h[i] < c.y - 1e-3) {
        fan = Math.max(fan, (c.y - h[0]) / (c.y - h[i]));
      }
    }
    if (fan > 0) {
      for (const m of [this.down, this.downOver]) {
        m.position.set(c.x, h[0], c.z);
        m.scale.setScalar(Math.min(200, out * fan));
        m.visible = true;
      }
    }
    const above = h.findIndex((y) => y > c.y + 1e-3);
    if (above >= 0 && on.some((o, i) => o && i >= above)) {
      this.up.position.set(c.x, h[above], c.z);
      this.up.scale.setScalar(out);
      this.up.visible = true;
    }
  }

  // one frame. view: the camera's (orbit.now); q: the quality step; light: heavens.light(); sideK: how far down to the
  // side the camera is (the rings' own fade, 0..1); cam: the camera, where it is now
  update(dt, view, q, light, sideK, calm, cam) {
    const w = this.w, G = this.ground;
    const show = (this.on || this.cloudsOn) && w && G;
    this.down.visible = false;
    this.downOver.visible = false;
    this.up.visible = false;
    this.lines.n = 0;
    this.bolt.n = 0;
    if (!show) {
      this.lines.flush();
      this.bolt.flush();
      return;
    }
    this.time += dt;
    const R = G.edge * 0.92;

    // the clouds
    const layers = [1, 2, 3, 3][Number(q.name.slice(1))] ?? 3;   // Q0 one sheet, Q1 two, Q2 and Q3 all three
    this.flash = Math.max(0, this.flash - dt * 4);
    const moon = Math.min(1.3, light.k), day = light.day;
    const u = this.cloudU;
    u.target.value.set(view.tx, view.tz);
    u.edge.value = G.edge;
    u.mid.value.set(this.mx, this.mz);
    u.flash.value = this.flash;
    this.clouds.forEach((c, i) => {
      const fog = i === 0 && w.kind === KIND.FOG;     // fog: the low sheet lies on the ground, thin; it is the weather's (WEATHER)
      const cover = fog ? 0.75 : w.clouds[i];
      u.height.value[i] = shown(fog ? this.fogKm : c.km);
      u.on.value[i] = (fog ? this.on : this.cloudsOn) && i < layers && cover >= 0.04 && this.noise ? 1 : 0;
      if (!u.on.value[i]) {
        return;
      }
      const wind = this.windAt(i === 0 ? 1 : i === 1 ? 3 : 4);   // low with 850, middle with 500, high with 300 hPa
      c.drift.x -= wind.x * dt;
      c.drift.y -= wind.z * dt;
      u.drift.value[i].copy(c.drift);
      u.cover.value[i] = cover;
      const len = Math.hypot(wind.x, wind.z) || 1;
      u.along.value[i].set(wind.x / len, wind.z / len);
      // day: the map's day look (main.js), so the clouds by day are white and grey over it; by night lit by the moon
      const lit = 0.1 + 0.14 * moon + 0.55 * day;
      u.cLit.value[i].setRGB(0.62 * lit, 0.68 * lit, 0.82 * lit);
      u.cDark.value[i].setRGB(0.05 + 0.2 * day, 0.07 + 0.22 * day, 0.13 + 0.26 * day);
      u.cWarm.value[i].setRGB(0.09, 0.05, 0.02).multiplyScalar(i === 0 ? 1 - day : 0.25 * (1 - day));   // the town's light from below
      u.alpha.value[i] = fog ? 0.3 : [0.42, 0.3, 0.22][i];
    });
    this.carry(cam.position, G.edge);
    if (!this.on) {                                     // CLOUDS without WEATHER: the clouds only
      this.lines.flush();
      this.bolt.flush();
      return;
    }

    // the wind's streaks: low over the ground always; at the rings only as the camera comes down to the side
    const k = q.name === 'Q0' ? 0.5 : 1;
    const want = [Math.round(240 * k), ...RINGS.map(() => (sideK > 0.05 ? Math.round(60 * k) : 0))];
    for (let lv = 0; lv < want.length; lv++) {
      let have = 0;
      for (const s of this.streaks) {
        have += s.lv === lv ? 1 : 0;
      }
      for (; have < want[lv]; have++) {
        this.streaks.push(this.spawn(lv, R, true));
      }
    }
    const winds = want.map((_, lv) => this.windAt(lv));
    const keep = [];
    for (const s of this.streaks) {
      if (want[s.lv] === 0) {
        continue;
      }
      const wd = winds[s.lv];
      s.age += dt;
      s.x += wd.x * dt;
      s.z += wd.z * dt;
      if (s.age > s.life || Math.hypot(s.x - this.mx, s.z - this.mz) > R) {
        Object.assign(s, this.spawn(s.lv, R, false));
      }
      keep.push(s);
      const life = Math.sin(Math.PI * Math.min(1, s.age / s.life));
      const fade = 1 - smooth(R * 0.6, R, Math.hypot(s.x - this.mx, s.z - this.mz));
      const strong = Math.min(1, 0.35 + wd.kt / 40);
      const a = life * fade * strong * (s.lv === 0 ? 0.32 : 0.42 * sideK);
      const y = s.lv === 0 ? G.ground(s.x, s.z) + s.dy : s.y;
      const l = 0.45;                                     // its length: where it was half a second ago
      this.lines.seg(s.x - wd.x * l, y, s.z - wd.z * l, 0, s.x, y, s.z, a, 0.7, 0.88, 1.0);
    }
    this.streaks = keep;

    // rain and snow, under the low clouds
    const rate = (w.rain ?? 0) * 4, snowRate = (w.snow ?? 0) * 4;
    const snow = w.kind === KIND.SNOW || snowRate > rate * 0.5;
    const wet = snow ? snowRate > 0.02 || w.kind === KIND.SNOW : rate > 0.05 || w.kind === KIND.RAIN || w.kind === KIND.DRIZZLE || w.kind === KIND.STORM;
    const nDrops = !wet ? 0 : Math.round(k * Math.min(1600, snow ? 500 + snowRate * 500 : (w.kind === KIND.DRIZZLE ? 350 : 500) + rate * 160));
    const top = shown(CLOUD_KM[0]), wind = this.windAt(0);
    while (this.drops.length < nDrops) {
      this.drops.push(this.drop(R, top, true));
    }
    this.drops.length = Math.min(this.drops.length, nDrops);
    for (const d of this.drops) {
      d.y -= (snow ? 0.13 : 0.9) * dt * d.v;
      d.x += wind.x * dt * (snow ? 0.6 : 0.25) + (snow ? Math.sin(this.time * 1.7 + d.ph) * 0.02 * dt : 0);
      d.z += wind.z * dt * (snow ? 0.6 : 0.25);
      const gy = G.ground(d.x, d.z);
      if (d.y < gy) {
        Object.assign(d, this.drop(R, top, false));
        continue;
      }
      const fade = (1 - smooth(R * 0.55, R, Math.hypot(d.x - this.mx, d.z - this.mz))) * Math.min(1, (top - d.y) / 0.15);
      if (snow) {
        this.lines.seg(d.x, d.y, d.z, 0.55 * fade, d.x + 0.006, d.y - 0.012, d.z, 0.55 * fade, 0.92, 0.95, 1.0);
      } else {
        const l = 0.07;
        this.lines.seg(d.x - wind.x * 0.02, d.y + l, d.z - wind.z * 0.02, 0, d.x, d.y, d.z, 0.42 * fade, 0.3, 0.65, 1.0);
      }
    }

    // a thunderstorm: now and then a stroke
    if (w.kind === KIND.STORM && !calm) {
      this.strikeAt -= dt;
      if (this.strikeAt <= 0) {
        this.strikeAt = 2.5 + Math.random() * 5;
        this.strike(R, top);
      }
    }
    if (this.boltLife > 0) {
      this.boltLife -= dt;
      const on = this.boltLife > 0.16 || (this.boltLife > 0.04 && this.boltLife < 0.1);   // it flickers twice
      for (const s of on ? this.boltSegs : []) {
        this.bolt.seg(s[0], s[1], s[2], s[6], s[3], s[4], s[5], s[6], 0.85, 0.8, 1.0);
      }
    }
    this.lines.flush();
    this.bolt.flush();
  }

  spawn(lv, R, anywhere) {
    const a = Math.random() * Math.PI * 2, r = R * Math.sqrt(Math.random());
    const y = lv === 0 ? 0 : shown(RINGS[lv - 1] * 100 * FT) + (Math.random() - 0.5) * 0.06;
    const life = 1.5 + Math.random() * 2.5;
    return { lv, x: this.mx + Math.sin(a) * r, z: this.mz - Math.cos(a) * r, y, dy: 0.03 + Math.random() * 0.14, age: anywhere ? Math.random() * life : 0, life };
  }

  drop(R, top, anywhere) {
    const a = Math.random() * Math.PI * 2, r = R * 0.85 * Math.sqrt(Math.random());
    return { x: this.mx + Math.sin(a) * r, z: this.mz - Math.cos(a) * r, y: anywhere ? top * Math.random() : top, v: 0.8 + Math.random() * 0.4, ph: Math.random() * 6.28 };
  }

  // a stroke from the low cloud to the ground: a jagged line and a branch, bright, a quarter of a second
  strike(R, top) {
    const G = this.ground, a = Math.random() * Math.PI * 2, r = R * 0.75 * Math.sqrt(Math.random());
    const x = this.mx + Math.sin(a) * r, z = this.mz - Math.cos(a) * r, gy = G.ground(x, z);
    const segs = [];
    const path = (x0, y0, z0, x1, y1, z1, n, wob, k) => {
      let px = x0, py = y0, pz = z0;
      for (let i = 1; i <= n; i++) {
        const u = i / n, j = i === n ? 0 : wob;
        const nx = x0 + (x1 - x0) * u + (Math.random() - 0.5) * j, ny = y0 + (y1 - y0) * u, nz = z0 + (z1 - z0) * u + (Math.random() - 0.5) * j;
        segs.push([px, py, pz, nx, ny, nz, k]);
        px = nx;
        py = ny;
        pz = nz;
      }
    };
    path(x + (Math.random() - 0.5) * 0.4, top, z + (Math.random() - 0.5) * 0.4, x, gy, z, 10, 0.12, 1);
    const b = segs[3];
    path(b[3], b[4], b[5], b[3] + (Math.random() - 0.5) * 0.6, b[4] * 0.45 + gy * 0.55, b[5] + (Math.random() - 0.5) * 0.6, 5, 0.08, 0.5);
    this.boltSegs = segs;
    this.boltLife = 0.26;
    this.flash = 1;
    this.onStrike?.(x, gy, z);
  }
}

// a buffer of lines with their colours, additive; seg(x0, y0, z0, a0, x1, y1, z1, a1, r, g, b)
function lineSet(max, gain) {
  const p = new Float32Array(max * 6), c = new Float32Array(max * 6);
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(p, 3).setUsage(THREE.DynamicDrawUsage));
  g.setAttribute('color', new THREE.BufferAttribute(c, 3).setUsage(THREE.DynamicDrawUsage));
  const obj = new THREE.LineSegments(g, new THREE.LineBasicMaterial({ vertexColors: true, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending }));
  obj.frustumCulled = false;
  const set = {
    obj,
    n: 0,
    seg(x0, y0, z0, a0, x1, y1, z1, a1, r, gg, b) {
      if (set.n >= max) {
        return;
      }
      const i = set.n * 6;
      p[i] = x0; p[i + 1] = y0; p[i + 2] = z0; p[i + 3] = x1; p[i + 4] = y1; p[i + 5] = z1;
      c[i] = r * a0 * gain; c[i + 1] = gg * a0 * gain; c[i + 2] = b * a0 * gain;
      c[i + 3] = r * a1 * gain; c[i + 4] = gg * a1 * gain; c[i + 5] = b * a1 * gain;
      set.n++;
    },
    // to the GPU only the part filled this frame, not the whole buffer (9000 lines are 432 KB a frame)
    flush() {
      g.setDrawRange(0, set.n * 2);
      for (const a of [g.attributes.position, g.attributes.color]) {
        a.clearUpdateRanges();
        if (set.n > 0) {
          a.addUpdateRange(0, set.n * 6);
          a.needsUpdate = true;
        }
      }
      obj.visible = set.n > 0;
    },
  };
  return set;
}

function smooth(a, b, x) {
  const u = Math.max(0, Math.min(1, (x - a) / (b - a)));
  return u * u * (3 - 2 * u);
}

// ------------------------------------------------------------------ the clouds' noise: clouds.wasm, and the same without it
// (wasm/clouds.c has the sums and their words; noiseMaker below the same, for when it does not load: change both
// together). the whole picture is some 65 ms of a CPU, so it is made in slices of rows, one between two frames
const SLICE = 64;
const breathe = () => new Promise((r) => setTimeout(r, 0));   // the page draws a frame between two slices

async function cloudNoise() {
  const { size, period, octaves, seed } = NOISE, n = size * size;
  let ms = 0;
  try {
    const res = await fetch(new URL('./clouds.wasm', import.meta.url));
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    const x = instance.exports;
    if (x._initialize) {
      x._initialize();
    }
    x.hb_reset();
    const out = x.hb_alloc(n);
    let ok = out !== 0 && x.clouds_begin(period, octaves, seed) === 0;
    for (let row = 0; ok && row < size; row += SLICE) {
      const t0 = performance.now();
      ok = x.clouds_rows(out, size, row, Math.min(SLICE, size - row)) === 0;
      ms += performance.now() - t0;
      await breathe();
    }
    if (ok) {
      const data = new Uint8Array(x.memory.buffer.slice(out, out + n));   // (a view made after: the memory may grow)
      x.hb_reset();
      return { data, by: 'wasm', ms };
    }
  } catch (e) {
    console.warn('clouds.wasm did not load: the clouds are made the plain way', e);
  }
  const maker = noiseMaker(size, period, octaves, seed);
  ms = 0;
  for (let row = 0; row < size; row += SLICE) {
    const t0 = performance.now();
    maker.rows(row, Math.min(SLICE, size - row));
    ms += performance.now() - t0;
    await breathe();
  }
  return { data: maker.out, by: 'js', ms };
}

// the picture's numbers (clouds_begin) and its rows (clouds_rows): { out, rows(row0, rows) }
export function noiseMaker(size, period, octaves, seed) {
  const stir = (x) => {
    x ^= x >>> 16;
    x = Math.imul(x, 0x7feb352d);
    x ^= x >>> 15;
    x = Math.imul(x, 0x846ca68b);
    x ^= x >>> 16;
    return x >>> 0;
  };
  const lattice = (x, y, p, sd) => {
    const h = stir(Math.imul(x & (p - 1), 0x9e3779b1) ^ stir(((y & (p - 1)) + sd) >>> 0));
    return (h >>> 8) / 16777216;
  };
  const noise = (x, y, p, table) => {
    const xi = Math.floor(x), yi = Math.floor(y);
    let fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const m = p - 1, x0 = xi & m, x1 = (xi + 1) & m, y0 = (yi & m) * p, y1 = ((yi + 1) & m) * p;
    const a = table[y0 + x0], b = table[y0 + x1], c = table[y1 + x0], d = table[y1 + x1];
    const top = a + (b - a) * fx, bottom = c + (d - c) * fx;
    return top + (bottom - top) * fy;
  };
  let norm = 0, strength = 0.5;
  for (let o = 0; o < octaves; o++) {
    norm += strength;
    strength *= 0.5;
  }
  const tables = [];                                     // each octave's lattice once
  let p = period;
  for (let o = 0; o < octaves; o++) {
    const t = new Float32Array(p * p);
    for (let y = 0; y < p; y++) {
      for (let x = 0; x < p; x++) {
        t[y * p + x] = lattice(x, y, p, (seed + o * 1013) >>> 0);
      }
    }
    tables.push(t);
    p *= 2;
  }
  const out = new Uint8Array(size * size), cell = period / size;
  return {
    out,
    rows(row0, rows) {
      for (let j = row0; j < row0 + rows; j++) {
        for (let i = 0; i < size; i++) {
          let x = (i + 0.5) * cell, y = (j + 0.5) * cell, n = 0, k = 0.5, q = period;
          for (let o = 0; o < octaves; o++) {
            n += k * noise(x, y, q, tables[o]);
            x *= 2;
            y *= 2;
            q *= 2;
            k *= 0.5;
          }
          out[j * size + i] = Math.max(0, Math.min(255, Math.round(n / norm * 255)));
        }
      }
    },
  };
}
