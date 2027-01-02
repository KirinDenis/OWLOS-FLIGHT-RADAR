// The map on top of the site: home at night (or by day) with its planes, helicopters and ships, turned and neared by
// the hand, coming up with a ring from home each time the place changes. Drawn with three.js r170 and the glow of our
// chess game Shah Mat (post.js); the map made a night by map.wasm. The site holds it in a frame (site/index.html) and
// feeds it a connected board's home, planes and ships and the console's map commands (site/map-link.js); with no board,
// or opened by itself, the planes and ships round New York's harbour are made up.
// It watches its own cost: the GPU's time for each frame (EXT_disjoint_timer_query_webgl2; where there is none, the
// time between frames), and steps the effects down when the frame is over its budget. Never the resolution while
// the picture is in sight (Shah Mat: a picture going soft and sharp again is worse than anything), and a step is
// taken only while the place is coming up, or after a long overload; never up again till the next place.
//   ?q=0..3   a quality step held     ?stats=1   the numbers open     ?calm=1   as for prefers-reduced-motion
//   ?place=ny|trencin   where it opens with no board
import * as THREE from 'three';
import { Post } from './post.js';
import { Orbit, HOME_VIEW } from './camera.js';
import { loadPlace, zoomFor } from './map.js';
import { packFrame } from './deskpic.js';
import { Sky, KINDS, UNIT_SETS, UNIT_NAMES, esc } from './things.js';
import { Heavens } from './heavens.js';
import { emergencyOf, EMERG, CLOSE } from './alerts.js';
import { fetchWeather, staged } from './weather.js';
import { WeatherScene, NOISE } from './wxscene.js';
import { hudHtml, hudLine } from './wxhud.js';
import { WeatherDial, moonPic } from './wxdial.js';
import { kindName } from './weather.js';
import { Gauges, ASPECT } from './gauges/panel.js';

const $ = (id) => document.getElementById(id);
const params = new URLSearchParams(location.search);
const hero = $('hero'), canvas = $('view');
const inFrame = window.parent !== window;           // in the site's frame (the map's own page alone: none of the site)
let host = null, cardWin = null, wxPage = null;     // the site's page holding the card and the weather's window (lendWins)
let lendable = false;                               // till all they need is made
let cardAt = null;                                  // where the card was dragged to in the map (placeCard), or its corner
const calm = matchMedia('(prefers-reduced-motion: reduce)').matches || params.get('calm') === '1';

const PLACES = {
  ny: { name: 'NEW YORK HARBOUR', lat: 40.67, lon: -74.05, fleet: true },
  trencin: { name: 'TRENČÍN', lat: 48.8945, lon: 18.0444, fleet: false },   // the project's own home: a board's first one up to 0.17
};

// the steps, the dearest last, each dropping what costs most for what the eye misses least. measured on a GT 710 at
// 1905 x 778 (2026-12-14): all of it 15.6 ms; the water's moving gleam 2.6, the km wire 1.9, the glow's eighth-size
// halo 1.3, the glow 3.2, the picture of its own with FXAA some 4.5. the lines, rings and pings cost nothing to see.
// (those with a second hero tab drawing beside it. alone, pass by pass at 1171 x 676, 2026-12-15: all of Q3 7.6, the
// map's shader 2.4 of it, FXAA 1.6, the clouds 0.5 a sheet; the gleam, read now from the clouds' noise, 0.14. then the
// map's shader made cheaper (5.3 to 3.9 ms), FXAA with three steps (0.4 less), the clouds in one pass: in a storm 1.06
// against 1.3 as three meshes, side by side; most of their cost is working each pixel out, not blending it)
const LEVELS = [
  { name: 'Q0', post: false, glow: 0, scales: 0, shimmer: 0, grid: 0, trails: true, beats: false, pings: true, stars: false },
  { name: 'Q1', post: true, glow: 0.85, scales: 1, shimmer: 0, grid: 0, trails: true, beats: true, pings: true, stars: true },
  { name: 'Q2', post: true, glow: 0.85, scales: 2, shimmer: 0, grid: 1, trails: true, beats: true, pings: true, stars: true },
  { name: 'Q3', post: true, glow: 0.85, scales: 2, shimmer: 1, grid: 1, trails: true, beats: true, pings: true, stars: true },
];
const BUDGET = Number(params.get('budget')) || 12;     // ms of the GPU a frame: 60 a second with room for the page (?budget= to try)
let pinned = params.has('q');                         // a step held: ?q=, or the console's map quality
let level = pinned ? Math.max(0, Math.min(3, Number(params.get('q')) || 0)) : 3;
let ratio = Math.min(window.devicePixelRatio || 1, 2);  // set once; lowered only in the dark between two places

// ------------------------------------------------------------------ three
const renderer = new THREE.WebGLRenderer({ canvas, antialias: false, powerPreference: 'high-performance' });
const NIGHT = new THREE.Color('#050e22').multiplyScalar(0.5);
renderer.setClearColor(NIGHT);
const scene = new THREE.Scene();
scene.background = NIGHT;                               // till the frame takes BG
const camera = new THREE.PerspectiveCamera(42, 1, 0.05, 220);
const post = new Post(renderer, { glow: 0.85, cut: 0.9, scales: 2, steps: 3 });
const orbit = new Orbit(camera, canvas);
const sky = new Sky(scene, $('labels'));
// the sun and the moon where they are now over the place; ?time=2026-12-14T21:30:00Z another moment, running on from it
const T0 = Date.parse(params.get('time') ?? ''), startedAt = performance.now();
const heavens = new Heavens(scene, $('labels'), () => (Number.isFinite(T0) ? T0 + (performance.now() - startedAt) : Date.now()));
heavens.onPick = (which) => showCard(which);            // its name held at the edge is a button
// the weather over the place (weather.js), in the scene (wxscene.js) and in its HUD (wxhud.js)
const wxScene = new WeatherScene(scene);
const wxWin = $('wxwin'), wxTab = $('wxtab'), dial = new WeatherDial($('wxdial'));
const wxHour = $('wxhour'), wxInfo = $('wxinfo');       // held: lent to the site's page they are no longer in this one
dial.onHour = (words) => {                              // the hour pointed at on the dial, said under it
  wxHour.textContent = words ?? 'POINT AT AN HOUR';
  wxHour.classList.toggle('on', !!words);
};
let wx = null, wxFor = null;                            // the weather now, and for which place
// the layers, the panel at the top left: each on unless the visitor turned it off, kept
const layers = { planes: true, ships: true, weather: true, clouds: false, stars: true, relief: true };   // the clouds off at first: to one who comes new they are a haze over the map
try {
  Object.assign(layers, JSON.parse(localStorage.getItem('owlos.map.layers') ?? '{}'));
} catch (e) {
  console.warn(e);
}
sky.layer.planes = layers.planes;
sky.layer.ships = layers.ships;
// day or night: the night's look at first, whatever the time (the map's own palette); the day's, or as it is at the
// place now (AUTO), when the visitor picks it; kept once picked. look is where the map is between the two, 0 night ..
// 1 day, going there gently
let dnMode = 'night', look = -1, starsShown = 1, reliefNow = layers.relief ? 1 : 0;
try {
  const m = localStorage.getItem('owlos.map.look');
  dnMode = ['auto', 'day', 'night'].includes(m) ? m : 'night';
} catch (e) {
  console.warn(e);
}
const BG = NIGHT.clone(), DAY_BG = new THREE.Color('#17324f');   // the sky round the map, the map's own edge colour
wxScene.onStrike = (x, y, z) => sky.ping(x, y, z, new THREE.Color('#c9b8ff'), 0.05, 0.9, 0.9, 1);
const stars = starsOf(900);
scene.add(stars);

function starsOf(n) {
  const p = new Float32Array(n * 3), rnd = mulberry(7);
  for (let i = 0; i < n; i++) {
    const a = rnd() * Math.PI * 2, y = 0.03 + rnd() * 0.97, r = Math.sqrt(1 - y * y);
    p.set([Math.cos(a) * r * 90, y * 90, Math.sin(a) * r * 90], i * 3);
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(p, 3));
  return new THREE.Points(g, new THREE.PointsMaterial({ color: new THREE.Color('#eaf7ff').multiplyScalar(0.8), size: 1.6, sizeAttenuation: false, transparent: true, opacity: 0.75, depthWrite: false }));
}
function mulberry(seed) {
  let a = seed;
  return () => {
    a = (a + 0x6D2B79F5) >>> 0;
    let t = Math.imul(a ^ (a >>> 15), a | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// ------------------------------------------------------------------ the GPU's time
class GpuClock {
  constructor(gl) {
    this.gl = gl;
    this.ext = gl.getExtension('EXT_disjoint_timer_query_webgl2');
    this.open = null;
    this.waiting = [];
  }
  begin() {
    if (!this.ext || this.open || this.waiting.length > 5) {
      return;
    }
    this.open = this.gl.createQuery();
    this.gl.beginQuery(this.ext.TIME_ELAPSED_EXT, this.open);
  }
  end() {
    if (!this.open) {
      return;
    }
    this.gl.endQuery(this.ext.TIME_ELAPSED_EXT);
    this.waiting.push(this.open);
    this.open = null;
  }
  // the frames that are done: their ms, oldest first
  read() {
    const gl = this.gl, out = [];
    while (this.waiting.length) {
      const q = this.waiting[0];
      if (!gl.getQueryParameter(q, gl.QUERY_RESULT_AVAILABLE)) {
        break;
      }
      const lost = gl.getParameter(this.ext.GPU_DISJOINT_EXT);
      const ns = gl.getQueryParameter(q, gl.QUERY_RESULT);
      gl.deleteQuery(q);
      this.waiting.shift();
      if (!lost) {
        out.push(ns / 1e6);
      }
    }
    return out;
  }
}
const gpu = new GpuClock(renderer.getContext());

// ------------------------------------------------------------------ the steps, watched
// roomSince: since when the frames have left room for more; upAt: no step up tried before it; upWait: how long the
// next try waits after one that did not fit (doubled each time, 1 minute again at a new place)
const UP_ROOM = 0.75, UP_AFTER = 10000, UP_WAIT = 60000, UP_WAIT_MAX = 8 * 60000;
const watch = { gpu: [], frame: [], cpu: [], calibrate: 0, lastStep: 0, log: [], roomAt: 0, roomSince: 0, upAt: 0, upWait: UP_WAIT, trial: false };
function setLevel(n, why) {
  if (n === level) {
    return;
  }
  watch.log.unshift(`${LEVELS[level].name} to ${LEVELS[n].name}: ${why}`);
  watch.log.length = Math.min(watch.log.length, 5);
  level = n;
  watch.roomSince = performance.now();                  // the room is measured again at the new step
  applyLevel();
}
function applyLevel() {
  const L = LEVELS[level];
  post.glow = L.glow;
  post.scales = L.scales;
  stars.visible = L.stars;
  if (place) {
    place.mat.uniforms.grid.value = L.grid;             // (the water's gleam: each frame, it waits for the noise)
  }
}
const pct = (a, p) => {
  if (!a.length) {
    return 0;
  }
  const s = [...a].sort((x, y) => x - y);
  return s[Math.min(s.length - 1, Math.floor(s.length * p))];
};
// each frame's cost in: while the place comes up, the first 40 frames decide; after, only a long overload steps down
function judge(ms, now) {
  watch.gpu.push(ms);
  if (watch.gpu.length > 120) {
    watch.gpu.shift();
  }
  if (pinned) {
    return;
  }
  if (watch.calibrate > 0) {
    if (now < watch.calibrateAfter) {
      return;                                           // the ring has not lit enough of the map yet to cost what it will
    }
    watch.calibrate--;
    if (watch.calibrate === 0) {
      const p50 = pct(watch.gpu.slice(-40), 0.5);
      const trial = watch.trial;
      watch.trial = false;
      if (p50 > BUDGET && level > 0) {
        if (trial) {
          watch.upAt = now + watch.upWait;               // the step up did not fit: back, and the next try waits longer
          setLevel(level - 1, `${p50.toFixed(1)} ms, over ${BUDGET}: back, tried again in ${Math.round(watch.upWait / 60000)} min`);
          watch.upWait = Math.min(watch.upWait * 2, UP_WAIT_MAX);
        } else {
          setLevel(level - 1, `${p50.toFixed(1)} ms, over ${BUDGET} as the place came`);
        }
        watch.calibrate = state === 'reveal' ? 40 : 0;
      } else if (p50 > BUDGET * 1.5 && level === 0 && ratio > 1) {
        watch.lowerRatio = true;                         // at the next place, in the dark
      } else if (trial) {
        watch.upWait = UP_WAIT;                          // it fits
      }
    }
    return;
  }
  if (watch.gpu.length >= 120 && now - watch.lastStep > 10000 && level > 0) {
    const p75 = pct(watch.gpu, 0.75);
    if (p75 > BUDGET * 1.7) {
      watch.lastStep = now;
      watch.gpu.length = 0;
      setLevel(level - 1, `${p75.toFixed(1)} ms for two seconds`);
    }
  }
  // room for more: the GPU well under the budget for ten seconds (the middle of its frames, looked at once a second: the
// odd dear frame, another program on the GPU, does not count), so a step up is tried. a
  // place's first frames are often dearer than the rest (the ring, the shaders made, another program on the GPU then),
  // and without this a step dropped then stayed dropped till the next place. the try is judged as a place's first
  // frames are: 40 frames, back if their middle is over the budget
  if (now - watch.roomAt > 1000) {
    watch.roomAt = now;
    if (watch.gpu.length < 60 || pct(watch.gpu, 0.5) > BUDGET * UP_ROOM) {
      watch.roomSince = now;
    }
  }
  if (level < 3 && state === 'live' && now - watch.roomSince > UP_AFTER && now > watch.upAt) {
    const p50 = pct(watch.gpu, 0.5);
    watch.trial = true;
    watch.lastStep = now;
    setLevel(level + 1, `${p50.toFixed(1)} ms for ${UP_AFTER / 1000} s: room for more`);
    watch.calibrate = 40;
    watch.calibrateAfter = now + 500;
    watch.gpu.length = 0;
  }
}

// ------------------------------------------------------------------ the size
function resize() {
  const w = Math.max(1, hero.clientWidth), h = Math.max(1, hero.clientHeight);
  renderer.setPixelRatio(ratio);
  renderer.setSize(w, h, false);
  hero.style.setProperty('--hero-h', `${h}px`);      // the weather's HUD keeps under the legend
  camera.aspect = w / h;
  // the width is what is kept: some 64 degrees across, as the film framed it; a wide hero sees less above and below,
  // not the night past the map's edge at its sides
  const across = 64 * Math.PI / 180;
  camera.fov = Math.max(24, Math.min(58, 2 * Math.atan(Math.tan(across / 2) / camera.aspect) * 180 / Math.PI));
  camera.updateProjectionMatrix();
  post.resize();
  size.w = w;
  size.h = h;
  if (finding) {
    placeFinder();
  }
}
const size = { w: 1, h: 1 };
new ResizeObserver(resize).observe(hero);

// ------------------------------------------------------------------ a place, and its coming up
let place = null, state = 'dark', revealT = 0, token = 0, oldMap = null, atKey = null;
const status = $('status');
// again: the same place at a new scale (the board's range changed): the camera stays where it is
async function go(p, again = false) {
  const my = ++token;
  atKey = p.key;
  showWall();                                           // 3D MAP TO BOARD's viewfinder only on the board's home
  dropLeaving();
  for (const b of document.querySelectorAll('.places button')) {
    b.classList.toggle('on', b.dataset.place === p.key);
  }
  state = 'dark';
  sky.loading = true;
  sky.revealDone = false;
  sky.beatAt = -9;
  if (place) {
    oldMap = place;                                     // the old map fades while the new one comes
    place = null;
  }
  sky.clear();                                          // the old things go at once
  showCard(null, true);
  status.textContent = `LOOKING ROUND ${p.name}`;
  heavens.setPlace(p.lat, p.lon);
  let loaded;
  try {
    loaded = await loadPlace(p.lat, p.lon, (f) => {
      if (my === token) {
        status.textContent = `THE MAP OF ${p.name}: ${Math.round(f * 100)}%`;
      }
    }, p.zoom);
  } catch (e) {
    console.warn(e);
    status.textContent = 'THE MAP DID NOT COME';
    return;
  }
  if (my !== token) {
    loaded.dispose();
    return;
  }
  if (oldMap) {
    scene.remove(oldMap.mesh);
    oldMap.dispose();
    oldMap = null;
  }
  if (watch.lowerRatio) {
    watch.lowerRatio = false;
    ratio = Math.max(1, ratio * 0.75);
    resize();
    watch.log.unshift(`the pixels to ${ratio.toFixed(2)} a dot, in the dark`);
  }
  place = loaded;
  place.key = p.key;
  install(place);
  sky.setPlace(p, place);
  sky.loading = false;
  madeUp(!sky.real);
  wxScene.setGround(place);
  loadWeather(p, my);
  watch.trial = false;                                  // a new place: its own first frames judge, the waits begin again
  watch.upWait = UP_WAIT;
  watch.upAt = 0;
  if (!pinned && level < 3) {
    setLevel(level + 1, 'a new place: tried again');
  }
  applyLevel();
  state = 'reveal';
  revealT = 0;
  watch.calibrate = 40;
  watch.calibrateAfter = performance.now() + 1500;
  watch.gpu.length = 0;
  const r = place.report;
  status.textContent = `${p.name}: ${r.tiles} TILES, LIT BY ${r.by.toUpperCase()} IN ${Math.round(r.ms)} MS`;
  if (calm) {
    Object.assign(orbit.goal, { pitch: orbit.goal.pitch });
  } else if (!again) {
    orbit.fly(3.0);
  }
}
// a map's ground put in the picture: as RELIEF has it now, the camera on it
function install(m) {
  const realGround = m.ground;
  m.ground = (x, z) => realGround(x, z) * reliefNow;   // RELIEF off: the ground lies flat, and all that stands on it
  m.mesh.scale.y = Math.max(0.001, reliefNow);
  m.fade0 = [m.mat.uniforms.fadeA.value, m.mat.uniforms.fadeB.value];
  m.mat.uniforms.grid.value = LEVELS[level].grid;
  scene.add(m.mesh);
  orbit.ground = m.ground;
}

// a thing followed out towards the map's edge: the map is made again round where it is going, and the one left
// behind is let go (it fades over the new one, then it is gone, and all on it: the things there fade by the new
// map's middle). nothing followed any more and the map away from home: home's map again, and the camera home
let moving = false, leaving = null;
function keepGround() {
  if (!place || moving || state !== 'live') {
    return;
  }
  const f = orbit.follow ? orbit.follow.t : null;
  let cx = 0, cz = 0;
  if (f) {
    if (Math.hypot(f.x - place.cx, f.z - place.cz) < place.edge * 0.5) {
      return;
    }
    const way = (f.kind === 'ship' ? f.cog : f.track) * Math.PI / 180;   // the new middle ahead of it, on its way
    cx = f.x + Math.sin(way) * place.edge * 0.4;
    cz = f.z - Math.cos(way) * place.edge * 0.4;
  } else if ((place.cx === 0 && place.cz === 0) || orbit.drag) {
    return;                                             // at home; or a hand on the map: when it lets go
  } else {
    orbit.home();
  }
  moveGround(cx, cz);
}
async function moveGround(cx, cz) {
  moving = true;
  const my = token, was = place;
  let loaded = null;
  try {
    loaded = await loadPlace(was.lat, was.lon, null, was.zoom, cx, cz);
  } catch (e) {
    console.warn(e);
  }
  moving = false;
  if (!loaded) {
    return;
  }
  if (my !== token || place !== was) {                  // a new place came meanwhile
    loaded.dispose();
    return;
  }
  const u = loaded.mat.uniforms;
  u.reveal.value = 1e4;                                // up already: no ring, no dark
  u.revealing.value = 0;
  u.time.value = time;
  loaded.key = was.key;
  install(loaded);
  dropLeaving();
  leaving = was;                                       // over the new one, fading: drawn after it, nearer by a hair
  leaving.fadeT = 0;
  Object.assign(was.mat, { transparent: true, depthWrite: false, polygonOffset: true, polygonOffsetFactor: -1, polygonOffsetUnits: -4 });
  was.mat.needsUpdate = true;
  was.mesh.renderOrder = -1;                           // before the things' glows, not over them
  place = loaded;
  sky.ground = place;
  wxScene.setGround(place);
  showWeather();                                       // the fog's fade, on the new map
}
function dropLeaving() {
  if (leaving) {
    scene.remove(leaving.mesh);
    leaving.dispose();
    leaving = null;
  }
}
const ringAt = (t) => (t < 0.35 ? 0 : 0.15 + 14 * (1 - Math.exp(-(t - 0.35) / 1.0)));

// ------------------------------------------------------------------ the loop
// it draws while it is seen and the tab is shown, and in one loop only: a frame asked for before is let go first (one
// asked for before the tab was hidden comes when it is shown again, and two loops drew twice as much). Its windows
// lent to the site's page and seen there (in the page's view, lentIn) keep it going with the map out of sight: then
// only what they show goes on, the things, the card and the weather's dial, and the map waits to be seen
let running = true, inView = true, rafId = 0, last = performance.now(), held = 0, tick = 0, time = 0;
let rafWin = window;                                    // whose frames drive it (ask)
const fps = { n: 0, at: performance.now(), now: 0 };
function wake() {
  const was = running;
  running = (inView || lentSeen()) && !document.hidden;
  if (running && !was) {
    rafWin.cancelAnimationFrame(rafId);
    last = performance.now();
    ask();
  }
}
// the next frame: the map's own, or with the map out of sight and its windows on the page the page's, as a browser
// slows the frames of a frame it does not see (Firefox to one a second, Safari more) and they would crawl. this
// frame's own clock is read then: the page's counts from another start
function ask() {
  if (!inView && host) {
    rafWin = window.parent;
    rafId = rafWin.requestAnimationFrame(() => frame(performance.now()));
  } else {
    rafWin = window;
    rafId = requestAnimationFrame(frame);
  }
}
new IntersectionObserver((list) => {
  const was = inView;
  inView = list[list.length - 1].intersectionRatio > 0.04;   // the newest word, if two came at once
  if (running && inView !== was) {
    rafWin.cancelAnimationFrame(rafId);                 // the next frame from the right side at once, not after a slowed one
    ask();
  }
  wake();
}, { threshold: [0, 0.04, 0.2] }).observe(hero);
document.addEventListener('visibilitychange', wake);

function frame(now) {
  if (!running) {
    return;
  }
  ask();
  const dt = Math.min(0.1, Math.max(0, (now - last) / 1000));
  last = now;
  held += dt;
  tick++;
  // still: every other frame is enough for things this slow (a thing followed is never still), and for the windows on
  // the page with the map out of sight
  const idle = !inView || (!orbit.busy() && state === 'live' && now - orbit.handAt > 2500);
  if (idle && tick % 2 === 1) {
    return;
  }
  const step = held;
  held = 0;
  time += step;
  const t0 = performance.now();
  const L = LEVELS[level];
  let reveal = 1e4;
  if (state === 'reveal' && place) {
    revealT += step;
    const R = calm ? 1e4 : ringAt(revealT);
    reveal = R;
    const u = place.mat.uniforms;
    u.reveal.value = R;
    u.revealing.value = 1;
    u.dim.value = calm ? Math.min(1, revealT / 0.6) : 1;
    if (R > place.edge + 1 || (calm && revealT > 0.6)) {
      state = 'live';
      u.revealing.value = 0;
      u.reveal.value = 1e4;
      u.dim.value = 1;
      sky.revealDone = true;
    }
  } else if (state === 'dark') {
    reveal = 0;
    if (oldMap) {
      oldMap.mat.uniforms.dim.value = Math.max(0, oldMap.mat.uniforms.dim.value - step / 0.35);
    }
  }
  if (place) {
    place.mat.uniforms.time.value = time;
  }
  if (leaving) {
    leaving.fadeT += step;
    leaving.mat.uniforms.alpha.value = Math.max(0, 1 - leaving.fadeT / 0.8);
    if (leaving.fadeT >= 0.8) {
      dropLeaving();
    }
  }
  sky.update(step, time, camera, orbit.now, reveal, L, size.w, size.h, calm);   // the things move first,
  if (cardFor && cardFor.dropped) {
    showCard(null, true);                               // the board lost it: its card goes, the camera stays
    followBoardSel();                                   // or made it again (its kind came late): picked again
  }
  if (gauges && cardFor && card.classList.contains('gauged') && cardSeen()) {   // its instruments: the night lights them
    gauges.frame(step, cardFor, 1 - Math.max(0, look), sky.showConflicts);
  }
  // out of sight with its windows seen on the page, what only the map shows waits: its tiles, the names, the moon and
  // the sun, the weather over it, its notes; the camera goes on with a thing followed, the night with the sun
  if (inView) {
    keepGround();                                       // the map goes along with a thing followed, and home after
  }
  orbit.update(step);                                   // then the camera, held to one of them if picked,
  if (inView) {
    sky.labels(camera, orbit.now, size.w, size.h);      // then the names where both are now: nothing a frame behind
    heavens.frame(camera, size.w, size.h);              // the moon and the sun, round the camera, as far as the sky
  }
  stars.position.set(camera.position.x, 0, camera.position.z);   // the stars too
  const sl = heavens.light();
  // day or night: the map's look goes with the sun at the place, or as the visitor chose; the stars with it
  const want = dnMode === 'auto' ? sl.day : dnMode === 'day' ? 1 : 0;
  look = look < 0 ? want : look + (want - look) * Math.min(1, step * 2.5);
  const starsWant = layers.stars ? (dnMode === 'auto' ? sl.stars : 1 - look) : 0;
  starsShown += (starsWant - starsShown) * Math.min(1, step * 4);
  stars.material.opacity = 0.75 * starsShown;            // the stars go as the sun comes
  stars.visible = LEVELS[level].stars && starsShown > 0.01;   // Q0 has none, whatever the layer
  reliefNow += ((layers.relief ? 1 : 0) - reliefNow) * Math.min(1, step * 3);   // RELIEF: the hills go down, come up
  BG.lerpColors(NIGHT, DAY_BG, look);
  scene.background = BG;
  if (inView) {
    const sideK = 1 - smoothstep(14 * Math.PI / 180, 32 * Math.PI / 180, orbit.now.pitch);
    wxScene.update(step, orbit.now, L, { ...sl, day: look }, sideK, calm, camera);
  }
  for (const m of [place, oldMap, leaving]) {
    if (m) {
      m.mat.uniforms.moonDir.value.copy(sl.dir);        // the relief lit from where the moon is, as bright as it is
      m.mat.uniforms.moonK.value = sl.k;
      m.mat.uniforms.look.value = look;
      m.mat.uniforms.reliefK.value = reliefNow;
      m.mat.uniforms.noiseTex.value = wxScene.noise;    // the water's gleam reads the clouds' noise: none till it is made
      m.mat.uniforms.noisePeriod.value = NOISE.period;
      m.mat.uniforms.shimmer.value = wxScene.noise ? L.shimmer : 0;
      m.mesh.scale.y = Math.max(0.001, reliefNow);
    }
  }
  if (place) {
    sky.home.position.y = place.ground(0, 0) + 0.003;
  }
  if (wxSeen() && time - dialAt > 1 / 30) {
    dialAt = time;
    dial.draw(time);
  }
  if (time - dnAt > 1) {
    dnAt = time;
    dayNightNow(sl);
  }
  const cpu = performance.now() - t0;
  if (finding) {
    wallSend.disabled = !shootable();
  }
  if (inView) {                                         // out of sight with its windows seen on the page: not drawn
    const was = finding ? bare() : null;               // the viewfinder: the map alone, as its picture will be
    gpu.begin();
    if (L.post) {
      post.render(scene, camera);
    } else {
      renderer.setRenderTarget(null);
      renderer.render(scene, camera);
    }
    gpu.end();
    if (was) {
      clothe(was);
    }
    for (const ms of gpu.read()) {
      judge(ms, now);
    }
    if (!gpu.ext && !idle) {
      judge(dt * 1000 - 4, now);                        // no clock in the GPU: the time between frames, less the page's
    }
  }
  watch.cpu.push(cpu);
  if (watch.cpu.length > 60) {
    watch.cpu.shift();
  }
  fps.n++;
  if (now - fps.at > 500) {
    fps.now = fps.n * 1000 / (now - fps.at);
    fps.n = 0;
    fps.at = now;
    if (inView) {
      showStats(idle);
    }
  }
  if (cardFor && tick % 30 === 0) {
    fillCard();
  }
  if (inView && tick % 15 === 0) {
    showAlerts();
  }
}

// what is wrong, at the top left: the planes in trouble first, then the close passes; a tap goes to the plane
const alertsEl = $('alerts');
let alertsHtml = '';
let alertThings = [];
function showAlerts() {
  const rows = [];
  alertThings = [];
  const demo = !!place && !sky.real;                    // made-up planes and ships: said so, here and on each alert
  const tag = demo ? '<i>DEMO</i> ' : '';
  for (const t of sky.things) {
    const e = t.kind !== 'ship' && t.seen && t.alpha > 0.2 ? emergencyOf(t) : null;
    if (e) {
      rows.push(`<button type="button" class="sos" data-i="${alertThings.length}">${tag}${e.code} <b>${esc(t.call)}</b> ${e.word}</button>`);
      alertThings.push(t);
    }
  }
  if (sky.showConflicts) {
    for (const c of sky.conflicts.slice(0, 3)) {
      rows.push(`<button type="button" class="close" data-i="${alertThings.length}">${tag}<b>${esc(c.a.call)}</b> AND <b>${esc(c.b.call)}</b>: ${sky.closeWords(c)}</button>`);
      alertThings.push(c.a);
    }
  }
  if (demo) {
    rows.push('<div class="demo">DEMO: THE PLANES AND SHIPS HERE ARE MADE UP<br>YOUR OWN NEED A BOARD: A SMALL ESP32 WITH A SCREEN</div>');
  }
  const html = rows.join('');
  if (html !== alertsHtml) {
    alertsHtml = html;
    alertsEl.innerHTML = html;
  }
}
alertsEl.addEventListener('click', (e) => {
  const b = e.target.closest('button');
  if (b) {
    showCard(alertThings[Number(b.dataset.i)] ?? null);
  }
});
let cardFor = null;                                     // the thing whose card is open (the hand, below)
let pickTold = null;                                    // the plane picked on the board on show, as this map knows it (hex)
// the close passes: on unless the visitor turned them off (kept)
function setConflicts(on) {
  sky.showConflicts = on;
  $('conflicts').classList.toggle('on', on);
  if (cardFor) {
    fillCard();
  }
  try {
    localStorage.setItem('owlos.map.close-passes', on ? '1' : '0');
  } catch (e) {
    console.warn(e);
  }
}
$('conflicts').addEventListener('click', () => setConflicts(!sky.showConflicts));
try {
  setConflicts(localStorage.getItem('owlos.map.close-passes') !== '0');
} catch (e) {
  console.warn(e);
}

// ------------------------------------------------------------------ the numbers
const statsEl = $('stats');
let statsOpen = params.get('stats') === '1';
function showStats(idle) {
  const g = pct(watch.gpu.slice(-30), 0.5), c = pct(watch.cpu, 0.5), info = renderer.info.render;
  const head = `${Math.round(fps.now)} FPS &nbsp;${gpu.ext ? `GPU ${g.toFixed(1)} MS` : 'NO GPU CLOCK'} &nbsp;${LEVELS[level].name}`;
  statsEl.title = `${idle ? 'Still: nothing moves, so few frames are drawn. ' : ''}What the page costs the GPU, and its step of the effects. F or a click: more`;
  let body = '';
  if (statsOpen) {
    const r = place ? place.report : null;
    body = `<dl>
      <dt>CPU</dt><dd>${c.toFixed(2)} ms a frame</dd>
      <dt>BUDGET</dt><dd>${BUDGET} ms of the GPU${pinned ? ', the step held (?q)' : ''}</dd>
      <dt>PIXELS</dt><dd>${size.w} x ${size.h}, ${ratio.toFixed(2)} a dot</dd>
      <dt>DRAWN</dt><dd>${post.calls || info.calls} calls, ${Math.round((post.triangles || info.triangles) / 1000)}k triangles</dd>
      <dt>MAP</dt><dd>${r ? `${r.tiles} tiles${r.failed ? `, ${r.failed} missing` : ''}, relief ${r.relief}, lit by ${r.by} in ${Math.round(r.ms)} ms` : 'coming'}</dd>
      <dt>CLOUDS</dt><dd>${wxScene.noiseBy ? `noise made by ${wxScene.noiseBy}` : 'noise coming'}</dd>
      <dt>THINGS</dt><dd>${sky.things.length}</dd>
      ${watch.log.map((l, i) => `<dt>${i ? '' : 'STEPS'}</dt><dd>${l}</dd>`).join('')}
    </dl>`;
  }
  statsEl.innerHTML = `<div class="head">${head}</div>${body}`;
}
statsEl.addEventListener('click', () => {
  statsOpen = !statsOpen;
  showStats(false);
});

// ------------------------------------------------------------------ the hand
const card = $('card');
const cardIn = document.createElement('div');          // what it says, scrolled where the map is too short for all of it
cardIn.className = 'cardin';
const cardHead = document.createElement('div');        // its title, then a plane's instruments, then the rest
cardHead.className = 'chead';
const cardBody = document.createElement('div');
cardIn.append(cardHead, cardBody);
card.append(cardIn);
let gauges = null;                                      // the instruments (gauges/panel.js), made with the first plane's card
let gaugesFailed = false;                               // no WebGL for them here: the cards go on without
// quiet: not a hand's (the board's pick, a new place, the board lost it): not told to the board
function showCard(t, quiet = false) {
  if (!quiet) {
    tellPick(t);
  }
  cardFor = t;
  setCardShown(!!t);
  placeWx();                                             // the card where the weather's window lets it be
  if (t && t.heavenly) {                                // the moon or the sun: a card, the camera stays
    sky.selected = null;
    orbit.letGo();
    fillCard();
    return;
  }
  sky.selected = t;
  if (t) {
    fillCard();
    orbit.followThing(t, t.kind === 'ship' ? 2.2 : 4.5);   // the camera goes with it and turns round it
  } else {
    orbit.letGo();
  }
}
/* a plane picked here by a hand, or let go (another thing picked, the card closed): the page picks it on the board on
 * show too, which follows it past its rim (map-link.js onPick). the map's own made-up planes are no board's. called
 * before cardFor changes: only the card of the board's own plane lets it go; a click on the map, Esc or HOME with
 * that card shut already (the planes hidden here) leaves the board's pick as it is */
function tellPick(t) {
  const hex = t && t.real && !t.heavenly && t.kind !== 'ship' && t.hex ? t.hex : null;
  if (hex) {                                            // a plane picked by a hand is told again: one the board's watch list
    pickTold = sky.boardSel = hex;                      // picked by itself is followed once a person picks it
    tell({ type: 'pick', hex });
  } else if (pickTold && cardFor && cardFor.real && !cardFor.heavenly && cardFor.hex === pickTold) {
    pickTold = sky.boardSel = null;
    tell({ type: 'pick', hex: null });
  }
}
// the plane picked on the board: picked here too, its card open and the camera with it, once it is on the map (now, or
// with the next planes: a new scale makes the map again)
function followBoardSel() {
  if (!sky.boardSel || !layers.planes) {
    return;                                             // none, or the planes hidden here: the card comes back with them
  }
  const t = sky.things.find((q) => q.real && q.hex === sky.boardSel && !q.gone);
  if (t && cardFor !== t) {
    showCard(t, true);
  }
}
function fillCard() {
  const said = cardFor.heavenly ? { head: heavens.card(cardFor), body: '' } : sky.card(cardFor);
  cardHead.innerHTML = said.head;
  cardBody.innerHTML = said.body;
  showGauges(!cardFor.heavenly && cardFor.kind !== 'ship');
  placeCard();                                          // as tall as what it says now
  cardHead.querySelector('.x').addEventListener('click', () => showCard(null));
  if (host) {
    cardWin.setTitle(cardHead.querySelector('h3')?.textContent ?? '');   // its name on the window's bar
    if (!placedOnPage.has('mapcard')) {
      placeCardWin();
    }
  }
}
// a plane's instruments in its card, between its title and the rest: made the first time a plane's card opens (their
// glass and paint take a moment), kept after; made again if the browser took their WebGL away, never again if they
// could not be painted at a new size (panel.js sized)
function showGauges(on) {
  if (gauges && (gauges.dead || gauges.failed)) {
    gaugesFailed = gauges.failed;
    gauges.el.remove();
    gauges = null;
  }
  if (on && !gauges && !gaugesFailed) {
    try {
      gauges = new Gauges();
      gauges.setUnits(unitsBtn.dataset.set || 'aviation');
      cardIn.insertBefore(gauges.el, cardBody);
    } catch (err) {
      console.warn(err);
      gaugesFailed = true;
      gauges = null;
    }
  }
  const shown = on && !!gauges;
  if (gauges) {
    gauges.el.hidden = !shown;
  }
  card.classList.toggle('gauged', shown);
  cardWin?.root.classList.toggle('gauged', shown);       // on the page its window as wide for them
}
orbit.onTap = (x, y) => {
  if (finding) {
    return;                                             // the viewfinder: the things are off, nothing to pick
  }
  const hit = sky.pick(x, y) ?? heavens.pick(x, y);
  if (!hit && orbit.follow) {
    showCard(null);                                     // following one, a click on the map: home again, its middle
    orbit.home();                                       // (out where the thing took it, one is lost)
    return;
  }
  showCard(hit);
};
orbit.onLetGo = () => {                                 // the hand moved the point away: the card stays, the camera is free
  sky.selected = cardFor && !cardFor.heavenly ? cardFor : null;
};
const hint = $('hint');
let hintTimer = 0;
orbit.onWheelHint = () => {
  hint.classList.add('on');
  clearTimeout(hintTimer);
  hintTimer = setTimeout(() => hint.classList.remove('on'), 1400);
};
window.addEventListener('keydown', (e) => {
  if (inFrame && e.ctrlKey && e.code === 'Backquote') {
    e.preventDefault();
    tell({ type: 'console' });                         // the site's console, as Ctrl+` does on the page
    return;
  }
  if (e.target.tagName === 'INPUT') {
    return;
  }
  if (e.key === 'Escape') {
    if (finding) {
      closeFinder();
      return;
    }
    showHelp(false);
    if (hero.classList.contains('full')) {
      goFull(false);                                    // out of the whole window first, as Esc in the page does: the card stays
    } else {
      showCard(null);                                   // then the card, its plane let go on the board too
    }
  } else if (e.key === 'f' || e.key === 'F') {
    statsOpen = !statsOpen;
    showStats(false);
  }
});
$('home').addEventListener('click', () => {
  showCard(null);
  orbit.home();
});
// what the mouse does: shown once, on the first visit; a click anywhere closes it, ? brings it back
const help = $('help');
function showHelp(on) {
  help.classList.toggle('on', on);
  if (!on) {
    try {
      localStorage.setItem('owlos.map.help-seen', '1');
    } catch (e) {
      console.warn(e);
    }
  }
}
if (matchMedia('(pointer: coarse)').matches) {
  $('helpMouse').style.display = 'none';
  $('helpTouch').style.display = '';
}
help.addEventListener('pointerdown', (e) => {
  e.stopPropagation();
  showHelp(false);
});
$('ask').addEventListener('click', () => showHelp(true));
let seen = false;
try {
  seen = localStorage.getItem('owlos.map.help-seen') === '1';
} catch (e) {
  console.warn(e);
}
if (!seen) {
  setTimeout(() => showHelp(true), 3600);               // once the map has come, not over its reveal
}
// ------------------------------------------------------------------ the layers, top left
// each a box to tick; under PLANES and SHIPS the colours they come in; while no board is connected they are made up,
// and the panel says so. A click on LAYERS folds it (kept)
const layersEl = $('layers');
const dot = (c, ring = false) => `<i style="color: ${c}; background: ${ring ? 'transparent' : c}${ring ? `; border: 1px solid ${c}` : ''}"></i>`;
const layerRow = (key, name, extra = '') => `<div class="lrow"><label><input type="checkbox" data-layer="${key}"${layers[key] ? ' checked' : ''}><b></b><span>${name}</span></label>${extra}</div>`;
layersEl.innerHTML = `<button type="button" class="lhead" aria-expanded="true"><span>LAYERS</span><svg viewBox="0 0 10 10" aria-hidden="true"><path d="M2 3.5l3 3 3-3"/></svg></button>
  <div class="lbody">
    ${layerRow('planes', 'PLANES', '<em class="demo" title="No board is connected: these are made up">MADE UP</em>')}
    <div class="kinds" data-of="planes">${Object.values(KINDS).map((k) => `<span>${dot(k.color)}${k.name}</span>`).join('')}<span>${dot(EMERG)}EMERGENCY</span><span><i class="dash" style="color: ${CLOSE}; background: ${CLOSE}"></i>CLOSE PASS</span></div>
    ${layerRow('ships', 'SHIPS', '<em class="demo" title="No board is connected: these are made up">MADE UP</em>')}
    <div class="kinds" data-of="ships"><span>${dot('#eaf7ff', true)}SHIP</span><span>${dot('#ffb848', true)}AT ANCHOR</span></div>
    ${layerRow('weather', 'WEATHER', '<button type="button" id="wxopen" class="lmini" title="Open or close the weather\'s window">WINDOW</button>')}
    ${layerRow('clouds', 'CLOUDS')}
    ${layerRow('stars', 'STARS')}
    ${layerRow('relief', 'RELIEF')}
    <p class="note">No board is connected, so the planes and ships are made up. Connect one and they are its own.</p>
  </div>`;
function markLayers() {
  for (const el of layersEl.querySelectorAll('.kinds')) {
    el.classList.toggle('off', !layers[el.dataset.of]);
  }
}
markLayers();
layersEl.addEventListener('change', (e) => {
  const key = e.target.dataset.layer;
  if (!key) {
    return;
  }
  layers[key] = e.target.checked;
  try {
    localStorage.setItem('owlos.map.layers', JSON.stringify(layers));
  } catch (err) {
    console.warn(err);
  }
  markLayers();
  if (key === 'planes' || key === 'ships') {
    sky.layer[key] = layers[key];
    if (cardFor && !cardFor.heavenly && !layers[cardFor.kind === 'ship' ? 'ships' : 'planes']) {
      showCard(null, true);                             // its card goes with it. the board keeps its plane, the card is back with them
    }
    followBoardSel();
  } else if (key === 'weather' || key === 'clouds') {
    wantWx();
    showWeather();
  }
});
layersEl.querySelector('.lhead').addEventListener('click', () => setLayersFolded(!layersEl.classList.contains('folded')));
function setLayersFolded(f) {
  layersEl.classList.toggle('folded', f);
  layersEl.querySelector('.lhead').setAttribute('aria-expanded', String(!f));
  try {
    localStorage.setItem('owlos.map.layers-folded', f ? '1' : '0');
  } catch (e) {
    console.warn(e);
  }
}
try {
  setLayersFolded((localStorage.getItem('owlos.map.layers-folded') ?? (hero.clientWidth < 700 ? '1' : '0')) === '1');   // a phone: folded at first
} catch (e) {
  console.warn(e);
}

// ------------------------------------------------------------------ day or night, the whole window: top right
// AUTO goes with the sun at the place (the sun or the moon it has now glows); the sun or the moon the visitor's. The
// moon's button is the moon as it is tonight
const dnEl = $('daynight');
let dnAt = -9, dialAt = -9;
function setDayNight(mode, keep = true) {
  dnMode = mode;
  for (const b of dnEl.querySelectorAll('button')) {
    b.classList.toggle('on', b.dataset.mode === mode);
    b.setAttribute('aria-pressed', String(b.dataset.mode === mode));
  }
  if (!keep) {
    return;
  }
  try {
    localStorage.setItem('owlos.map.look', mode);   // only what the visitor picked: the night stays the start for the rest
  } catch (e) {
    console.warn(e);
  }
}
dnEl.addEventListener('click', (e) => {
  const b = e.target.closest('button');
  if (b) {
    setDayNight(b.dataset.mode);
  }
});
setDayNight(dnMode, false);
const moonIcon = $('moonicon');
function dayNightNow(sl) {
  const isDay = sl.day > 0.5;
  dnEl.querySelector('[data-mode=day]').classList.toggle('now', isDay);
  dnEl.querySelector('[data-mode=night]').classList.toggle('now', !isDay);
  const m = heavens.m;
  if (m && moonIcon.dataset.lit !== m.lit.toFixed(2)) {
    moonIcon.dataset.lit = m.lit.toFixed(2);
    const c = moonIcon.getContext('2d'), k = moonIcon.width / 20;
    c.setTransform(k, 0, 0, k, 0, 0);
    c.clearRect(0, 0, 20, 20);
    moonPic(c, 10, 10, 7.5, m.lit, m.waxing);
  }
}
const fullBtn = $('full');
const GROW = '<svg viewBox="0 0 14 14" aria-hidden="true"><path d="M1.5 5V1.5H5M9 1.5h3.5V5M12.5 9v3.5H9M5 12.5H1.5V9"/></svg>';
const SHRINK = '<svg viewBox="0 0 14 14" aria-hidden="true"><path d="M5 1.5V5H1.5M12.5 5H9V1.5M9 12.5V9h3.5M1.5 9H5v3.5"/></svg>';
// the whole window: the map over the page, edge to edge; then the browser's F11 makes it the whole screen
function setFull(on) {
  tell({ type: 'full', on });                           // in the site's frame: the frame goes over the whole window too
  hero.classList.toggle('full', on);
  document.body.classList.toggle('full', on);
  fullBtn.classList.toggle('on', on);
  fullBtn.innerHTML = on ? SHRINK : GROW;
  if (inFrame) {
    fullBtn.title = on ? 'Back into the page (Esc)' : 'The map on the whole window; then F11 for the whole screen';
  } else {
    fullBtn.title = on ? 'Back into the window (Esc)' : 'The map on the whole screen';
  }
  fullBtn.setAttribute('aria-pressed', String(on));
  orbit.full = on;                                      // no page to scroll under it: the wheel is the map's
  lendWins();                                           // over the whole window its windows are its own again
}
// the map's own page is the whole window from the start: there the button asks the browser for the whole screen,
// and follows the browser however that is left (Esc, the button); a browser with no whole screen for a page (a
// phone's) shows no button there
function followScreen() {
  setFull(!!document.fullscreenElement);
}
function goFull(on) {
  if (inFrame) {
    setFull(on);
  } else if (on && !document.fullscreenElement) {
    document.documentElement.requestFullscreen().catch(followScreen);
  } else if (!on && document.fullscreenElement) {
    document.exitFullscreen().catch(followScreen);
  } else {
    followScreen();
  }
}
if (!inFrame) {
  document.addEventListener('fullscreenchange', followScreen);
  fullBtn.hidden = !document.fullscreenEnabled;
  fullBtn.setAttribute('aria-label', 'the whole screen');
}
fullBtn.addEventListener('click', () => goFull(!hero.classList.contains('full')));
setFull(false);
// the wheel is the map's: kept
const lockBtn = $('lock');
function setLock(on) {
  orbit.lock = on;
  lockBtn.classList.toggle('on', on);
  try {
    localStorage.setItem('owlos.map.zoom-lock', on ? '1' : '0');
  } catch (e) {
    console.warn(e);
  }
}
lockBtn.addEventListener('click', () => setLock(!orbit.lock));
// the units: kept
const unitsBtn = $('units');
function setUnits(set) {
  sky.setUnits(set);
  if (wx) {
    showWeather();
  }
  unitsBtn.textContent = UNIT_NAMES[set];
  unitsBtn.dataset.set = set;
  if (gauges) {
    gauges.setUnits(set);
  }
  if (cardFor) {
    fillCard();
  }
  try {
    localStorage.setItem('owlos.map.units', set);
  } catch (e) {
    console.warn(e);
  }
}
unitsBtn.addEventListener('click', () => setUnits(UNIT_SETS[(UNIT_SETS.indexOf(unitsBtn.dataset.set) + 1) % UNIT_SETS.length]));
try {
  setLock(localStorage.getItem('owlos.map.zoom-lock') === '1');
  setUnits(UNIT_SETS.includes(localStorage.getItem('owlos.map.units')) ? localStorage.getItem('owlos.map.units') : 'aviation');
} catch (e) {
  console.warn(e);
}
$('tracks').addEventListener('click', (e) => {
  sky.showTracks = !sky.showTracks;
  e.currentTarget.classList.toggle('on', sky.showTracks);
});
$('side').addEventListener('click', () => {
  orbit.flight = null;
  orbit.goal.pitch = orbit.goal.pitch > 0.2 ? 0.07 : 0.63;   // down to the side and the heights, or back up
});
for (const b of document.querySelectorAll('.places button')) {
  b.addEventListener('click', () => go(b.dataset.place === 'home' ? homePlace() : { ...PLACES[b.dataset.place], key: b.dataset.place }));
}
// a town or a port by its name, from OpenStreetMap's Nominatim: the place, or null when it knows none
async function findPlace(text) {
  status.textContent = 'LOOKING IT UP ON OPENSTREETMAP';
  const url = `https://nominatim.openstreetmap.org/search?format=jsonv2&limit=1&accept-language=en&q=${encodeURIComponent(text)}`;
  let hit = null;
  try {
    [hit] = await (await fetch(url)).json();
  } catch (err) {
    console.warn(err);
    status.textContent = 'OPENSTREETMAP DID NOT ANSWER';
    throw new Error('OpenStreetMap did not answer');
  }
  if (!hit) {
    status.textContent = 'NOT FOUND';
    return null;
  }
  const p = { name: String(hit.display_name ?? hit.name ?? text).split(',')[0].toUpperCase(), lat: Number(hit.lat), lon: Number(hit.lon), fleet: false, key: 'found' };
  if (!Number.isFinite(p.lat) || !Number.isFinite(p.lon)) {
    status.textContent = 'NOT FOUND';
    return null;
  }
  go(p);
  return p;
}
$('find').addEventListener('submit', (e) => {
  e.preventDefault();
  const text = $('where').value.trim();
  if (text) {
    findPlace(text).catch(() => {});
  }
});

// ------------------------------------------------------------------ the weather
// asked for while something shows it: WEATHER or CLOUDS in the picture, or its window (open or down to its tab); the
// three are apart, WINDOW opens and closes the window whatever is ticked
function needWx() {
  return layers.weather || layers.clouds || wxState !== 'closed';
}
let wxAsked = null;                                     // the place it was last asked for (a failed ask waits for the half hour)
function wantWx() {
  if (needWx() && !wx && wxFor && wxAsked !== wxFor) {
    loadWeather(wxFor, token);
  }
}
async function loadWeather(p, my) {
  wxFor = p;
  if (!needWx()) {
    wx = null;                                          // asked for when something shows it; none of the old place's meanwhile
    wxAsked = null;
    wxScene.setWeather(null);
    showWeather();
    return;
  }
  wxAsked = p;
  try {
    let w = await fetchWeather(p.lat, p.lon);
    if (params.get('wx')) {
      w = staged(w, params.get('wx'));
    }
    if (wxFor !== p || my !== token) {
      return;
    }
    wx = w;
  } catch (e) {
    console.warn(e);
    if (wxFor !== p || my !== token) {
      return;
    }
    wx = null;
  }
  wxScene.setWeather(wx);
  showWeather();
}
setInterval(() => {                                     // every half hour, as the board
  if (wxFor && needWx()) {
    loadWeather(wxFor, token);
  }
}, 30 * 60 * 1000);
function showWeather() {
  const ok = layers.weather && !!wx;                    // the weather in the picture
  sky.setLevelWinds(ok ? wx.aloft : null);
  wxScene.on = layers.weather;
  wxScene.cloudsOn = layers.clouds;
  if (place && place.fade0) {                            // fog: the map goes into the night nearer, the less one can see
    const u = place.mat.uniforms, k = ok && Number.isFinite(wx.vis) ? Math.min(1, wx.vis / 8000) : 1;
    const far = 4.5 + k * (place.fade0[1] - 4.5);
    u.fadeA.value = k < 1 ? far * 0.4 : place.fade0[0];
    u.fadeB.value = far;
  }
  if (wx) {
    wxInfo.innerHTML = hudHtml(wx, sky.u);
    const warn = wxInfo.querySelector('.warn.red') ? 'bad' : wxInfo.querySelector('.warn') ? 'warn' : '';
    for (const el of [wxWin, wxTab]) {
      el.classList.remove('warn', 'bad');
      if (warn) {
        el.classList.add(warn);
      }
    }
    wxWin.querySelector('.winstate').textContent = `${sky.u.temp(wx.temp)} ${kindName(wx.kind)}`;
    wxPage?.setState(warn, `${sky.u.temp(wx.temp)} ${kindName(wx.kind)}`);   // on the site's page: its window's bar
    wxTab.innerHTML = `<i class="windot"></i>${hudLine(wx, sky.u)}`;
    dial.set(wx, sky.u);
  }
  setWxState(wxState);
}
// the window: open, down to its tab in the corner, or closed (LAYERS, WINDOW brings it back); dragged by its bar, and
// where it was put kept. At first in the bottom right corner (its tab stays at the top right)
let wxState = 'open', wxAt = null;
try {
  wxState = ['open', 'min', 'closed'].includes(localStorage.getItem('owlos.map.wx-win')) ? localStorage.getItem('owlos.map.wx-win') : hero.clientWidth < 700 ? 'min' : 'open';
  wxAt = JSON.parse(localStorage.getItem('owlos.map.wx-at') ?? 'null');
} catch (e) {
  console.warn(e);
}
function setWxState(s) {
  wxState = s;
  wxWin.hidden = !(wx && s === 'open') || !!host;
  wxTab.hidden = !(wx && s === 'min') || !!host;          // lent to the site's page: its tab is in the page's tray
  if (host) {
    showWxPage(s);
  }
  $('wxopen').classList.toggle('on', s === 'open');
  $('credit').toggleAttribute('data-wx', !!wx && needWx());   // Open-Meteo named while something shows its weather
  try {
    localStorage.setItem('owlos.map.wx-win', s);
  } catch (e) {
    console.warn(e);
  }
  placeWx();
  wake();
}
function placeWx() {
  if (host) {
    wxPage.root.classList.toggle('wide', hero.clientWidth >= 1100);   // on the page it stands where it was put
    return;
  }
  if (wxWin.hidden) {
    placeCard();
    return;
  }
  const W = hero.clientWidth, H = hero.clientHeight;
  wxWin.classList.toggle('wide', W >= 1100);
  if (wxAt) {
    const x = Math.max(8, Math.min(W - wxWin.offsetWidth - 8, wxAt.x)), y = Math.max(8, Math.min(H - 40, wxAt.y));
    wxWin.style.left = `${x}px`;
    wxWin.style.top = `${y}px`;
    wxWin.style.right = wxWin.style.bottom = 'auto';
  } else {
    wxWin.style.left = wxWin.style.top = wxWin.style.right = wxWin.style.bottom = '';
    const tools = hero.querySelector('.tools');           // in its corner: over the map's buttons where it would lie on them
    if (!matchMedia('(max-width: 620px)').matches && wxWin.offsetTop + wxWin.offsetHeight > tools.offsetTop - 8
      && wxWin.offsetLeft < tools.offsetLeft + tools.offsetWidth + 8) {   // (a phone has it at the top)
      wxWin.style.bottom = `${H - tools.offsetTop + 8}px`;
    }
  }
  placeCard();
}
// the card of a thing picked stands at the top right; where the weather's window is in its way it goes to the window's
// left, and where there is no room for that, over it. The window is never rolled up or moved for a card (it was, and
// that it folded by itself puzzled). Dragged by its head, it stays where it was put (cardAt, below); on the site's
// page its window stands where the page has it
function placeCard() {
  if (host) {
    return;
  }
  card.style.right = card.style.left = card.style.top = '';
  if (cardAt && !card.hidden) {
    const rim = card.offsetHeight - cardIn.offsetHeight;   // no lower than its frame and fitCard's least, 120 px, fit
    card.style.left = `${Math.max(8, Math.min(hero.clientWidth - card.offsetWidth - 8, cardAt.x))}px`;
    card.style.top = `${Math.max(8, Math.min(hero.clientHeight - rim - 132, cardAt.y))}px`;
    card.style.right = 'auto';
  }
  fitCard();
  if (card.hidden || wxWin.hidden || cardAt) {
    return;
  }
  const x0 = wxWin.offsetLeft, x1 = x0 + wxWin.offsetWidth, y0 = wxWin.offsetTop, y1 = y0 + wxWin.offsetHeight;
  const c0 = card.offsetLeft, c1 = c0 + card.offsetWidth;
  const meet = x0 < c1 && x1 > c0 && y0 < card.offsetTop + card.offsetHeight && y1 > card.offsetTop;
  if (meet && x0 - card.offsetWidth - 12 >= 16) {
    card.style.right = `${hero.clientWidth - x0 + 12}px`;
  }
}
// the card no taller than the map has room for: a plane's instruments shrink first, to some 300 px wide, then what the
// card says scrolls in it
function fitCard() {
  if (card.hidden) {
    return;
  }
  const room = hero.clientHeight - card.offsetTop - 12 - (card.offsetHeight - cardIn.offsetHeight);
  cardIn.style.maxHeight = `${Math.max(120, room)}px`;
  if (gauges && card.classList.contains('gauged')) {
    gauges.six.style.maxWidth = '';
    const over = cardIn.scrollHeight - room;
    if (over > 0) {
      gauges.six.style.maxWidth = `${Math.max(300, gauges.six.offsetWidth - over * ASPECT)}px`;
    }
  }
}
// the card dragged by its head, as the weather's window by its bar, and where it was put kept; a double click on its
// head brings it back to its corner. Its buttons and links are pressed, not dragged
try {
  cardAt = JSON.parse(localStorage.getItem('owlos.map.card-at') ?? 'null');
} catch (e) {
  console.warn(e);
}
cardHead.addEventListener('pointerdown', (e) => {
  if (host || e.button !== 0 || e.target.closest('button, a')) {
    return;                                             // on the site's page its window's bar drags it
  }
  e.preventDefault();
  const sx = e.clientX - card.offsetLeft, sy = e.clientY - card.offsetTop;
  try {
    cardHead.setPointerCapture(e.pointerId);
  } catch (err) {
    console.warn(err);                                  // a pointer the browser no longer has: dragged without it
  }
  card.classList.add('dragging');
  const move = (m) => {
    cardAt = { x: m.clientX - sx, y: m.clientY - sy };
    placeCard();
  };
  const up = () => {
    cardHead.removeEventListener('pointermove', move);
    cardHead.removeEventListener('pointerup', up);
    cardHead.removeEventListener('pointercancel', up);
    card.classList.remove('dragging');
    try {
      if (cardAt) {
        localStorage.setItem('owlos.map.card-at', JSON.stringify(cardAt));
      }
    } catch (err) {
      console.warn(err);
    }
  };
  cardHead.addEventListener('pointermove', move);
  cardHead.addEventListener('pointerup', up);
  cardHead.addEventListener('pointercancel', up);
});
cardHead.addEventListener('dblclick', (e) => {
  if (!host && !e.target.closest('button, a')) {
    cardAt = null;
    try {
      localStorage.removeItem('owlos.map.card-at');
    } catch (err) {
      console.warn(err);
    }
    placeCard();
  }
});
wxWin.querySelector('.winbar').addEventListener('click', (e) => {
  const act = e.target.closest('[data-act]')?.dataset.act;
  if (act === 'min') {
    setWxState('min');
  } else if (act === 'close') {
    setWxState('closed');
  }
});
wxTab.addEventListener('click', () => setWxState('open'));
$('wxopen').addEventListener('click', () => {
  setWxState(wxState === 'open' ? 'closed' : 'open');
  wantWx();
});
wxWin.querySelector('.winbar').addEventListener('pointerdown', (e) => {
  if (e.target.closest('[data-act]')) {
    return;
  }
  e.preventDefault();
  const bar = e.currentTarget, sx = e.clientX - wxWin.offsetLeft, sy = e.clientY - wxWin.offsetTop;
  try {
    bar.setPointerCapture(e.pointerId);
  } catch (err) {
    console.warn(err);                                  // a pointer the browser no longer has: dragged without it
  }
  wxWin.classList.add('dragging');
  const move = (m) => {
    wxAt = { x: m.clientX - sx, y: m.clientY - sy };
    placeWx();
  };
  const up = () => {
    bar.removeEventListener('pointermove', move);
    bar.removeEventListener('pointerup', up);
    bar.removeEventListener('pointercancel', up);
    wxWin.classList.remove('dragging');
    try {
      localStorage.setItem('owlos.map.wx-at', JSON.stringify(wxAt));
    } catch (err) {
      console.warn(err);
    }
  };
  bar.addEventListener('pointermove', move);
  bar.addEventListener('pointerup', up);
  bar.addEventListener('pointercancel', up);
});
wxWin.querySelector('.winbar').addEventListener('dblclick', (e) => {
  if (!e.target.closest('[data-act]')) {
    wxAt = null;                                        // a double click on the bar: back to its corner
    try {
      localStorage.removeItem('owlos.map.wx-at');
    } catch (err) {
      console.warn(err);
    }
    placeWx();
  }
});

// ------------------------------------------------------------------ its windows on the site's page
// In the site's page the card and the weather's window are windows of the page (site/flow.js owlosMapDesk): at first
// over the map where the map has them, then dragged anywhere on the page, put in its tray or made big, as the page's
// own are. What they show is lent to them, and taken back while the map is over the whole window (the page's windows
// are not seen then) or the page is a phone's (its windows follow each other down the page). They go when the map goes
const wxBody = wxWin.querySelector('.winbody');        // the map's own window keeps its bar: the dial and its words go
const placedOnPage = new Set();                         // the windows put where the map has them once: after, the page's
const lentIn = new Set();                               // those of them in the page's view now: shown and not scrolled away
let lentEyes = null;                                    // what says it (the page's IntersectionObserver)
function pageDesk() {
  try {
    return inFrame ? window.parent.owlosMapDesk ?? null : null;
  } catch (e) {
    return null;                                        // a page of another site: they stay in the map
  }
}
function lendWins() {
  if (!lendable) {
    return;
  }
  const desk = pageDesk();
  const want = !!desk && !desk.flat() && !hero.classList.contains('full');
  if (want === !!host) {
    return;
  }
  if (want) {
    host = desk;
    cardWin = host.make('mapcard', 'PLANE', 'mapcard', (act) => {
      if (act !== 'min') {
        showCard(null);                                 // closed there: let go, as by its X here
      }
      wake();
    });
    wxPage = host.make('mapwx', 'WEATHER', 'mapwx', (act) => setWxState(act === 'min' ? 'min' : 'closed'), () => {
      if (wxState !== 'open' && !wxPage.root.hidden) {
        setWxState('open');                             // brought back from the page's tray
      }
    });
    cardWin.body.append(cardIn);
    wxPage.body.append(...wxBody.children);
    if (!lentEyes) {
      lentEyes = new window.parent.IntersectionObserver((list) => {
        for (const e of list) {
          if (e.isIntersecting) {
            lentIn.add(e.target);
          } else {
            lentIn.delete(e.target);
          }
        }
        wake();                                         // one seen again, from the tray too: the loop goes on
      });
    }
    lentEyes.observe(cardWin.root);
    lentEyes.observe(wxPage.root);
  } else {
    card.append(cardIn);
    wxBody.append(...wxPage.body.children);
    cardWin.hide();                                     // kept, hidden: back where they were when lent again
    wxPage.hide();
    lentEyes.disconnect();
    lentIn.clear();
    host = cardWin = wxPage = null;
  }
  cardIn.style.maxHeight = '';                          // the map's card fits the map again, the page's its window
  if (gauges) {
    gauges.six.style.maxWidth = '';
  }
  setCardShown(!!cardFor);
  if (cardFor) {
    fillCard();
  }
  showWeather();
}
// whether its windows are on the page and seen there, and each of them, where it is now: on the page, shown and in its
// view, not scrolled away
function lentSeen() {
  return !!host && (cardSeen() || wxSeen());
}
function cardSeen() {
  return host ? !cardWin.root.hidden && lentIn.has(cardWin.root) : !card.hidden;
}
function wxSeen() {
  return host ? !wxPage.root.hidden && lentIn.has(wxPage.root) : !wxWin.hidden;
}
// the card shown or put away: the map's own, or on the site's page its window
function setCardShown(on) {
  card.hidden = !on || !!host;
  if (host) {
    if (!on) {
      cardWin.hide();
    } else {
      if (cardWin.root.hidden) {
        cardWin.show();
      }
      cardWin.front();
    }
  }
  wake();
}
// the card's window, the first time it shows something (fillCard), put where the map would have the card: at the top
// right, at the weather's window's left where that is in its way
function placeCardWin() {
  placedOnPage.add('mapcard');
  const w = cardWin.root.offsetWidth, h = cardWin.root.offsetHeight;
  let x = hero.clientWidth - w - 16;
  if (!wxPage.root.hidden) {
    const f = frameElement.getBoundingClientRect(), r = wxPage.root.getBoundingClientRect();
    const x0 = r.left - f.left;
    if (x0 < x + w && r.right - f.left > x && r.top - f.top < 52 + h && r.bottom - f.top > 52 && x0 - w - 12 >= 16) {
      x = x0 - w - 12;
    }
  }
  host.place(cardWin, x, 52);
}
// the weather's window on the site's page as the map would have it: open (the first time where the map has it), its tab
// in the page's tray, or closed
function showWxPage(s) {
  wxPage.root.classList.toggle('wide', hero.clientWidth >= 1100);
  if (!wx || s === 'closed') {
    wxPage.hide();
  } else if (s === 'min') {
    if (!wxPage.mintab) {
      wxPage.minimize();                                // and it says min, as by its own button
    }
  } else {
    if (wxPage.root.hidden) {
      wxPage.show();
    }
    if (!placedOnPage.has('mapwx')) {                   // (first shown from the page's tray, as it was kept there)
      placedOnPage.add('mapwx');
      const W = hero.clientWidth, H = hero.clientHeight, w = wxPage.root.offsetWidth, h = wxPage.root.offsetHeight;
      host.place(wxPage, wxAt ? Math.min(W - w - 8, wxAt.x) : W - w - 16, wxAt ? Math.min(H - h - 8, wxAt.y) : H - h - 40);
    }
  }
}
// the map goes (its frame loaded again): its windows with it. Kept for Back with the page round it (persisted) they
// stay as they are: the page comes back with them, lent
addEventListener('pagehide', (e) => {
  if (e.persisted) {
    return;
  }
  lentEyes?.disconnect();
  const desk = pageDesk();
  desk?.drop('mapcard');
  desk?.drop('mapwx');
});
lendable = true;
lendWins();
new ResizeObserver(() => {
  lendWins();                                           // a page narrowed to a phone's, or widened again
  placeWx();
}).observe(hero);
setInterval(() => {                                     // its words' clock and "by when" each minute
  if (wx) {
    showWeather();
  }
}, 60000);
function smoothstep(a, b, x) {
  const u = Math.max(0, Math.min(1, (x - a) / (b - a)));
  return u * u * (3 - 2 * u);
}

// ------------------------------------------------------------------ the board's wallpaper
// A board with the big face (firmware/main/deskpic.c) takes this map as the picture under its desk. 3D MAP TO BOARD opens a
// viewfinder the board's shape over the map, its windows drawn where they will lie on it, frosted as its glass frosts
// what is under it; the visitor turns it, by day or by night (the board keeps a day's own colours, its glass darker over
// them), home held in the middle, where the board marks it. Its tilt and its distance are the board's own (DESK_VIEW).
// What moves is off it: the planes, the ships, their lines, the rings, the clouds, the sun, the moon, the stars would
// stand still in a picture, and the board draws its own planes on it, where the camera that drew it puts them. SEND
// draws it at the board's size, packs it (deskpic.js) and gives it to the page, which sends it on the cable (site/link.js
// deskPicture). The board keeps it for its next start; another home than this one, and its own map is back.
let deskpic = null;                                     // the board's desk: { w, h, room, kept, grid }; null: none
let finding = false, sending = false, shotBox = null, noteTimer = 0;
const wallBtn = $('wall'), finderEl = $('finder'), frameEl = $('finderframe'), wallSend = $('wallsend'), wallOff = $('walloff');
const wallNote = $('wallnote'), wallLook = $('walllook');
const DESK_VIEW = { pitch: 20 * Math.PI / 180, dist: HOME_VIEW.dist };   // the picture's camera, always: 20 degrees up, as far off as HOME
let finderWas = null;                                   // the visitor's day or night, theirs again when the viewfinder shuts

// the board's desk as core/ui_bigdesk.c lays it out (lay), in its pixels: the four windows, their corners round, the
// owl up in the top line, home where it stood (a dot in a ring), and the two buttons. its unit is the 7"'s pixel: 1.25
// of them on the 7B's 1024 x 600
function deskLayout(w, h) {
  if (h < 400) {
    return smallDeskLayout(w, h);
  }
  const u = (n) => n * h / 480;
  const ww = u(224), wh = u(206), top = u(44), low = u(258), x1 = w - u(8) - ww;
  const chips = [u(56), u(106)], gap = u(10), x0 = w / 2 - (chips[0] + chips[1] + gap) / 2;
  return {
    wins: [
      { name: 'RADAR', x: u(8), y: top },
      { name: 'WEATHER', x: x1, y: top },
      { name: 'SKY', x: u(8), y: low },
      { name: 'SHIPS', x: x1, y: low },
    ].map((k) => ({ ...k, w: ww, h: wh })),
    owl: { x: w / 2, y: u(56), r: u(34) },             // G.ox, G.oy, G.orr
    home: { x: w / 2, y: (u(40) + h - u(46)) / 2, r: u(8) },   // G.hx, G.hy: where the camera looks
    chips: [{ name: 'MAP', x: x0, w: chips[0] }, { name: 'WIFI SCAN', x: x0 + chips[0] + gap, w: chips[1] }].map((c) => ({ ...c, y: h - u(56), h: u(30) })),
    round: u(18),                                       // its windows' corners (WIN_R), its buttons' (KEY_R)
    key: u(7),
  };
}
// the small boards' (the 2.8", the 3.5"), as core/ui_smalldesk.c lays it out: four square tiles, three keys, the owl in
// the head's corner. its unit is the 2.8"'s pixel
function smallDeskLayout(w, h) {
  const u = (n) => n * h / 240;
  const s = u(84), x1 = w - u(5) - s, gap = u(6), kw = (w - u(10) - 2 * gap) / 3;
  return {
    wins: [
      { name: 'RADAR', x: u(5), y: u(27) },
      { name: 'WEATHER', x: x1, y: u(27) },
      { name: 'SKY', x: u(5), y: u(115) },
      { name: 'SHIPS', x: x1, y: u(115) },
    ].map((k) => ({ ...k, w: s, h: s })),
    owl: { x: u(14), y: u(11), r: u(9) },
    home: { x: w / 2, y: u(118.5), r: u(5) },          // HOME_Y: where the camera looks
    chips: ['MAP', 'WIFI SCAN', 'ALL'].map((name, i) => ({ name, x: u(5) + i * (kw + gap), y: u(204), w: kw, h: u(32) })),
    round: u(9),                                        // its tiles' corners, its keys'
    key: u(6),
  };
}
// its ghosts in the frame, in hundredths of it: they go with it whatever its size
function buildFinder() {
  const { w, h } = deskpic, L = deskLayout(w, h);
  const at = (b) => `left: ${(b.x / w * 100).toFixed(3)}%; top: ${(b.y / h * 100).toFixed(3)}%; width: ${(b.w / w * 100).toFixed(3)}%; height: ${(b.h / h * 100).toFixed(3)}%`;
  frameEl.innerHTML = L.wins.map((k) => `<div class="ghost" style="${at(k)}"><span>${k.name}</span></div>`).join('') +
    `<div class="ghost owl" style="${at({ x: L.owl.x - L.owl.r, y: L.owl.y - L.owl.r, w: 2 * L.owl.r, h: 2 * L.owl.r })}"></div>` +
    `<div class="ghost home" style="${at({ x: L.home.x - L.home.r, y: L.home.y - L.home.r, w: 2 * L.home.r, h: 2 * L.home.r })}"></div>` +
    L.chips.map((c) => `<div class="ghost chip" style="${at(c)}"><span>${c.name}</span></div>`).join('');
  frameEl.dataset.size = `${w}x${h}`;
}
// the frame: the board's shape, as big as the map has room for under its top line and over the finder's bar, with
// home (the middle of the map's picture, where the camera looks) where the board marks it
function placeFinder() {
  if (!deskpic) {
    return;
  }
  const { w, h } = deskpic, W = size.w, H = size.h, L = deskLayout(w, h), oy = L.home.y / h;
  const fh = Math.max(60, Math.min((W - 24) * h / w, (H / 2 - 52) / oy, (H / 2 - 64) / (1 - oy)));
  const fw = fh * w / h;
  shotBox = { x: W / 2 - fw / 2, y: H / 2 - fh * oy, w: fw, h: fh };
  Object.assign(frameEl.style, { left: `${shotBox.x}px`, top: `${shotBox.y}px`, width: `${fw}px`, height: `${fh}px` });
  frameEl.style.setProperty('--round', `${(L.round * fw / w).toFixed(1)}px`);
  frameEl.style.setProperty('--key', `${(L.key * fw / w).toFixed(1)}px`);
}
// 3D MAP TO BOARD: with a board that has the desk, wherever the map is; away from home it takes the map home first
// (its click, below). the viewfinder is open on its home's map only
function showWall() {
  const can = !!deskpic && !!board;
  wallBtn.hidden = !can;
  wallBtn.disabled = sending;
  if (finding && (!can || atKey !== 'home')) {
    closeFinder();
  }
}
// the picture's look, DAY or NIGHT, and the map's with it while the viewfinder is open: not kept, the visitor's own
// comes back when it shuts
function setWallLook(mode) {
  setDayNight(mode, false);
  for (const b of wallLook.querySelectorAll('button')) {
    b.classList.toggle('on', b.dataset.look === mode);
    b.setAttribute('aria-pressed', String(b.dataset.look === mode));
  }
}
function openFinder() {
  if (!deskpic || finding) {
    return;
  }
  if (frameEl.dataset.size !== `${deskpic.w}x${deskpic.h}`) {
    buildFinder();
  }
  finding = true;
  showCard(null, true);
  showHelp(false);
  orbit.letGo();
  orbit.panLock = true;                                 // home to the middle, as HOME takes it, and kept there
  orbit.fixed = DESK_VIEW;                              // the tilt and the distance the board's: only the turn the visitor's
  finderWas = dnMode;
  setWallLook(look > 0.5 ? 'day' : 'night');            // as the map is now: what is seen is what goes
  document.body.classList.add('finding');
  lentAside(true);
  finderEl.hidden = false;
  wallOff.hidden = !deskpic.kept;
  placeFinder();
  wake();
}
function closeFinder() {
  finding = false;
  orbit.panLock = false;
  orbit.fixed = null;
  if (finderWas) {
    setDayNight(finderWas, false);                      // the visitor's own again
    finderWas = null;
  }
  document.body.classList.remove('finding');
  lentAside(false);
  finderEl.hidden = true;
  wake();
}
// the map's windows on the site's page (lendWins) are over the map there: out of sight while the viewfinder is open
function lentAside(on) {
  for (const w of [cardWin, wxPage]) {
    if (w) {
      w.root.style.visibility = on ? 'hidden' : '';
    }
  }
}
// the map alone, for the viewfinder and its picture: all but the ground off, its range rings and its wire too. what was
// on goes on again after (clothe)
function bare() {
  const ground = new Set([place?.mesh, oldMap?.mesh, leaving?.mesh]), was = [];
  for (const o of scene.children) {
    if (!ground.has(o)) {
      was.push([o, o.visible]);
      o.visible = false;
    }
  }
  for (const m of [place, oldMap, leaving]) {
    if (m) {
      m.mat.uniforms.rings.value = 0;
      m.mat.uniforms.grid.value = 0;
    }
  }
  return was;
}
function clothe(was) {
  for (const [o, v] of was) {
    o.visible = v;
  }
  for (const m of [place, oldMap, leaving]) {
    if (m) {
      m.mat.uniforms.rings.value = 1;
      m.mat.uniforms.grid.value = LEVELS[level].grid;
    }
  }
}
// ready to be taken: the map up and at home, the camera there at the board's tilt and distance, the day or the night come
const shootable = () => !!place && state === 'live' && !moving && place.cx === 0 && place.cz === 0 &&
  Math.hypot(orbit.now.tx, orbit.now.tz) < 0.01 && Math.abs(look - (dnMode === 'day' ? 1 : 0)) < 0.004 &&
  Math.abs(orbit.now.pitch - DESK_VIEW.pitch) < 1e-3 && Math.abs(orbit.now.dist - DESK_VIEW.dist) < 1e-3;
// the picture as the board's glass will have it: drawn at its size with all the steps' glow, by the camera as it is
// with its view cut to the frame; then the map's own size again, drawn at once (no frame of nothing between)
function shoot() {
  const { w, h } = deskpic, b = shotBox;
  const cam = camera.clone();
  cam.setViewOffset(size.w, size.h, b.x, b.y, b.w, b.h);
  cam.updateProjectionMatrix();
  const was = bare(), best = LEVELS[LEVELS.length - 1], keep = [post.glow, post.scales];
  post.glow = best.glow;
  post.scales = best.scales;
  renderer.setPixelRatio(1);
  renderer.setSize(w, h, false);
  post.resize();
  post.render(scene, cam);
  const gl = renderer.getContext(), raw = new Uint8Array(w * h * 4);
  gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, raw);
  [post.glow, post.scales] = keep;
  resize();
  if (LEVELS[level].post) {
    post.render(scene, camera);
  } else {
    renderer.setRenderTarget(null);
    renderer.render(scene, camera);
  }
  clothe(was);
  const rgba = new Uint8Array(w * h * 4);
  for (let y = 0; y < h; y++) {
    rgba.set(raw.subarray((h - 1 - y) * w * 4, (h - y) * w * 4), y * w * 4);   // GL's rows go from the bottom
  }
  cam.updateMatrixWorld();
  return { rgba, m: cam.projectionMatrix.clone().multiply(cam.matrixWorldInverse).elements.slice() };
}
// the ground under the picture, for the board to stand its planes on: 33 x 33 heights over the map, in thousandths of
// the scene's units (core/ui.h bigcam_t)
// the ground under the picture, for the board to put its planes over it and hide the ships a hill hides: as fine as
// the board takes it, some 1 km a step at zoom 11 (97 a side)
function groundGrid() {
  const n = Math.max(2, Math.min(97, deskpic.grid || 33)), e = place.edge, step = 2 * e / (n - 1), y = new Int16Array(n * n);
  for (let j = 0; j < n; j++) {
    for (let i = 0; i < n; i++) {
      y[j * n + i] = Math.max(-32768, Math.min(32767, Math.round(place.ground(-e + i * step, -e + j * step) * 1000)));
    }
  }
  return { n, x0: -e, z0: -e, step, y: Array.from(y) };
}
function send() {
  if (!deskpic || sending || !shootable()) {
    return;
  }
  const { w, h } = deskpic, shot = shoot();
  frameEl.classList.remove('flash');
  void frameEl.offsetWidth;                             // the shutter's light again, if it was just used
  frameEl.classList.add('flash');
  let pack = packFrame(shot.rgba, w, h);
  for (const most of [160, 96, 64]) {                   // too big to be kept: fewer colours pack smaller
    if (!deskpic.room || pack.bytes.length <= deskpic.room) {
      break;
    }
    pack = packFrame(shot.rgba, w, h, most);
  }
  sending = true;
  showWall();
  note('TO THE BOARD: 0%');
  tell({ type: 'deskpic-send', p: { frame: pack.bytes, w, h, day: dnMode === 'day', m: shot.m, perKm: place.perKm, grid: groundGrid() } });
  setTimeout(closeFinder, 380);                         // the shutter seen, then the map as it was
}
function note(text, kind = '') {
  clearTimeout(noteTimer);
  wallNote.textContent = text;
  wallNote.className = kind;
  wallNote.hidden = false;
  if (kind) {
    noteTimer = setTimeout(() => {
      wallNote.hidden = true;
    }, kind === 'err' ? 9000 : 5000);
  }
}
// what the page says of it: the board's desk, and how a picture is going
function deskState(m) {
  if (m.state === 'sending') {
    note(`TO THE BOARD: ${Math.floor(m.got / Math.max(1, m.of) * 100)}%`);
  } else if (m.state === 'done') {
    sending = false;
    if (deskpic) {
      deskpic.kept = !!m.kept;
    }
    note(m.kept ? 'ON THE BOARD' : `ON THE BOARD, BUT NOT KEPT FOR ITS NEXT START: ${String(m.why ?? '').toUpperCase()}`, 'good');
  } else if (m.state === 'failed') {
    sending = false;
    note(`IT DID NOT GO: ${String(m.why ?? '').toUpperCase()}`, 'err');
  } else if (m.state === 'off') {
    if (deskpic) {
      deskpic.kept = false;
    }
    note('THE BOARD\'S OWN MAP AGAIN', 'good');
  }
  showWall();
}
// away from home: home first, as its HOME takes the map there, then the viewfinder; not if another place was asked
// for meanwhile, the map did not come or the board went
wallBtn.addEventListener('click', async () => {
  if (board && atKey !== 'home') {
    await go(homePlace());
    if (atKey !== 'home' || !place || !board) {
      return;
    }
  }
  openFinder();
});
wallSend.addEventListener('click', send);
wallOff.addEventListener('click', () => {
  tell({ type: 'deskpic-off' });
  closeFinder();
});
$('wallshut').addEventListener('click', closeFinder);
wallLook.addEventListener('click', (e) => {
  const b = e.target.closest('button');
  if (b && finding) {
    setWallLook(b.dataset.look);
  }
});

// ------------------------------------------------------------------ the site round it
// In the site's frame the map hears the page (site/map-link.js) by messages from the same origin only: board, the home
// of the board on show (null: none); planes and ships, its lines as the site has them; sel, the plane picked on the
// board; full, the whole window from the site's side (Esc there); cmd, a console command, answered with its lines;
// deskpic, the board's desk, and deskpic-state, how its wallpaper went. It says ready once it listens, full when its
// own button or Esc changes it, deskpic-send and deskpic-off for the wallpaper. Its windows are no message: they go to the
// page's own desk, a page of the same origin (lendWins)
let board = null;                                       // { lat, lon }: the board's home
let started = false;
function tell(m) {
  if (inFrame) {
    window.parent.postMessage(m, location.origin);
  }
}
window.addEventListener('message', (e) => {
  const m = e.data;
  if (e.source !== window.parent || e.origin !== location.origin || !m || typeof m !== 'object') {
    return;
  }
  if (m.type === 'hello') {
    tell({ type: 'ready' });                            // the page listens only now: ready again
    lendWins();                                         // and has its windows now
  } else if (m.type === 'board') {
    takeBoard(m.home);
  } else if (m.type === 'planes') {
    sky.takePlanes(Array.isArray(m.list) ? m.list : [], m.at, m.fr24 === true);
    followBoardSel();
  } else if (m.type === 'ships') {
    sky.takeShips(Array.isArray(m.list) ? m.list : [], m.at);
  } else if (m.type === 'sel') {                       // picked on the board, or on its twin in the page: not told back
    pickTold = sky.boardSel = m.hex || null;
    if (sky.boardSel) {
      followBoardSel();
    } else if (cardFor && cardFor.real && !cardFor.heavenly && cardFor.kind !== 'ship') {
      showCard(null, true);                             // let go there: here too
    }
  } else if (m.type === 'full') {
    setFull(!!m.on);
  } else if (m.type === 'deskpic') {                   // the board on show has the big face's desk, or not
    const d = m.desk;
    deskpic = d && d.w > 0 && d.h > 0 ? { w: d.w | 0, h: d.h | 0, room: Number(d.room) || 0, kept: !!d.kept, grid: Number(d.grid) || 33 } : null;
    showWall();
  } else if (m.type === 'deskpic-state') {
    deskState(m);
  } else if (m.type === 'cmd') {
    command(Array.isArray(m.args) ? m.args.map(String) : []).then(
      (r) => tell({ type: 'reply', id: m.id, ...r }),
      (err) => tell({ type: 'reply', id: m.id, code: 1, lines: [[String(err?.message ?? err), 'err']] }));
  }
});
// its map as wide as the board's range (map.js zoomFor)
const homePlace = () => ({ name: 'HOME', lat: board.lat, lon: board.lon, fleet: false, board: true, key: 'home', zoom: zoomFor(board.lat, board.lon, board.range) });
// the board on show: its home, where the map goes and its things are its own; none (or one with no home yet): the
// made-up ones round New York
function takeBoard(home) {
  const ok = !!home && Number.isFinite(home.lat) && Number.isFinite(home.lon) && (home.lat !== 0 || home.lon !== 0);
  const was = board;
  board = ok ? { lat: home.lat, lon: home.lon, range: Number(home.range) } : null;
  $('homeplace').hidden = !board;
  if (!board) {
    sky.lastPlanes = null;
    sky.lastShips = null;
    sky.boardSel = null;
  }
  if (!started || (board && (!was || was.lat !== board.lat || was.lon !== board.lon)) || (!board && was)) {
    started = true;
    go(board ? homePlace() : { ...PLACES.ny, key: 'ny' });
  } else if (board && atKey === 'home' && zoomFor(board.lat, board.lon, board.range) !== zoomFor(was.lat, was.lon, was.range)) {
    go(homePlace(), true);                              // the board's range changed: its map at the new scale
  }
  madeUp(!sky.real);
}
// the MADE UP tags in LAYERS, its note and the credit's words: made up here, or the board's own
function madeUp(on) {
  for (const el of layersEl.querySelectorAll('.demo')) {
    el.hidden = !on;
  }
  layersEl.querySelector('.note').textContent = !on ? 'Your board\'s own planes and ships, round its home.'
    : board ? 'Here the planes and ships are made up. HOME shows your board\'s own.'
      : 'No board is connected, so the planes and ships are made up. Connect one and they are its own.';
  $('madeup').textContent = on ? ' The planes and ships here are made up.' : ' The planes and ships are your board\'s.';
}

// the console's map commands (site/map-console.js says each one's words): the answer's lines, each [text, kind]
const LAYER_KEYS = ['planes', 'ships', 'weather', 'clouds', 'stars', 'relief'];
async function command(args) {
  const [verb = 'status', ...rest] = args;
  const lines = [], data = {};
  const say = (text, kind = 'text') => lines.push([text, kind]);
  const fail = (text) => ({ code: 1, lines: [[text, 'err']] });
  const onOff = (w) => (w === 'on' ? true : w === 'off' ? false : null);
  const word = (rest[0] ?? '').toLowerCase();
  switch (verb.toLowerCase()) {
    case 'status': {
      const things = sky.things.filter((t) => !t.gone);
      const planes = things.filter((t) => t.kind !== 'ship').length, ships = things.length - planes;
      Object.assign(data, {
        place: place ? (place.key === 'home' ? 'HOME' : (wxFor?.name ?? '')) : null, board: !!board, real: sky.real, planes, ships,
        look: dnMode, day: look > 0.5, layers: { ...layers }, tracks: sky.showTracks, passes: sky.showConflicts, lock: orbit.lock,
        units: unitsBtn.dataset.set, weather: wxState, quality: LEVELS[level].name, held: pinned, full: hero.classList.contains('full'),
      });
      say(`PLACE    ${data.place ?? 'coming'}${board ? ' (a board is on show: go home is its home)' : ''}`);
      say(`THINGS   ${planes} planes and helicopters, ${ships} ships, ${sky.real ? 'the board\'s own' : 'made up'}`);
      say(`LOOK     ${dnMode}, ${look > 0.5 ? 'day' : 'night'} now`);
      say(`LAYERS   ${LAYER_KEYS.map((k) => `${k} ${layers[k] ? 'on' : 'off'}`).join(', ')}`);
      say(`WEATHER  its window ${wxState}`);
      say(`TRACKS   ${sky.showTracks ? 'on' : 'off'}, close passes ${sky.showConflicts ? 'on' : 'off'}, zoom lock ${orbit.lock ? 'on' : 'off'}, units ${unitsBtn.dataset.set}`);
      say(`QUALITY  ${LEVELS[level].name}${pinned ? ', held' : ', by the GPU\'s time'}`);
      break;
    }
    case 'show':
    case 'hide': {
      const keys = word === 'all' ? LAYER_KEYS : rest.map((w) => w.toLowerCase());
      const bad = keys.filter((k) => !LAYER_KEYS.includes(k));
      if (!keys.length || bad.length) {
        return fail(`${verb} takes the layers: ${LAYER_KEYS.join(' ')} or all`);
      }
      for (const k of keys) {
        const box = layersEl.querySelector(`[data-layer=${k}]`);
        if (box.checked !== (verb === 'show')) {
          box.checked = verb === 'show';
          box.dispatchEvent(new Event('change', { bubbles: true }));
        }
      }
      say(`${keys.join(', ')} ${verb === 'show' ? 'shown' : 'hidden'}`, 'good');
      break;
    }
    case 'day':
    case 'night':
    case 'auto':
      setDayNight(verb.toLowerCase());
      say(verb.toLowerCase() === 'auto' ? 'day or night as it is at the place now' : `the ${verb.toLowerCase()}'s look, whatever the time`, 'good');
      break;
    case 'view':
      if (word === 'home') {
        showCard(null);
        orbit.home();
      } else if (word === 'side') {
        orbit.flight = null;
        orbit.goal.pitch = 0.07;
      } else {
        return fail('view home (the usual one) or view side (down to the side, to see the heights)');
      }
      say(`the ${word === 'home' ? 'usual' : 'side'} view`, 'good');
      break;
    case 'go': {
      const text = rest.join(' ').trim();
      if (!text) {
        return fail('go home, go ny, go trencin, or go and a town or a port');
      }
      if (word === 'home') {
        if (!board) {
          return fail('no board with a home is on show: connect one, or set its home');
        }
        go(homePlace());
        say('to the board\'s home', 'good');
      } else if (word === 'ny' || text.toLowerCase() === 'new york harbour') {
        go({ ...PLACES.ny, key: 'ny' });
        say('to New York harbour', 'good');
      } else if (word === 'trencin' || text.toLowerCase() === 'trenčín') {
        go({ ...PLACES.trencin, key: 'trencin' });
        say('to Trenčín', 'good');
      } else {
        const p = await findPlace(text);
        if (!p) {
          return fail(`${text}: OpenStreetMap knows no such place`);
        }
        say(`to ${p.name}`, 'good');
      }
      break;
    }
    case 'weather':
      if (!['open', 'close', 'min'].includes(word)) {
        return fail('weather open, weather min (down to its tab) or weather close');
      }
      setWxState(word === 'close' ? 'closed' : word);
      wantWx();
      say(`the weather's window ${word === 'close' ? 'closed' : word === 'min' ? 'down to its tab' : 'open'}`, 'good');
      break;
    case 'tracks':
    case 'passes':
    case 'lock': {
      const v = onOff(word);
      if (v === null) {
        return fail(`${verb} on or ${verb} off`);
      }
      if (verb === 'tracks') {
        sky.showTracks = v;
        $('tracks').classList.toggle('on', v);
      } else if (verb === 'passes') {
        setConflicts(v);
      } else {
        setLock(v);
      }
      say(`${verb === 'passes' ? 'close passes' : verb === 'lock' ? 'zoom lock' : 'tracks'} ${word}`, 'good');
      break;
    }
    case 'units':
      if (!UNIT_SETS.includes(word)) {
        return fail(`units ${UNIT_SETS.join(', ')}`);
      }
      setUnits(word);
      say(`units ${UNIT_NAMES[word]}`, 'good');
      break;
    case 'full': {
      const v = onOff(word);
      if (v === null) {
        return fail('full on or full off');
      }
      setFull(v);
      say(v ? 'the map on the whole window: Esc brings it back' : 'the map back in the page', 'good');
      break;
    }
    case 'list': {
      const shown = sky.things.filter((t) => !t.gone && t.seen && t.alpha > 0.05);
      for (const t of shown.sort((a, b) => Math.hypot(a.x, a.z) - Math.hypot(b.x, b.z))) {
        const far = sky.u.dist(Math.hypot(t.x, t.z));
        if (t.kind === 'ship') {
          say(`${t.name.padEnd(16)} SHIP   ${sky.u.boat(t.sog).padEnd(10)} ${far}`);
          data[t.mmsi ?? t.name] = { kind: 'ship', name: t.name, mmsi: t.mmsi ?? null, sog: t.sog, cog: Math.round(t.cog), km: +Math.hypot(t.x, t.z).toFixed(1) };
        } else {
          say(`${t.call.padEnd(16)} ${(t.kind === 'heli' ? 'HELI' : 'PLANE').padEnd(6)} ${(t.ground ? 'GROUND' : sky.u.alt(t.alt)).padEnd(10)} ${far}`);
          data[t.hex ?? t.call] = { kind: t.kind, call: t.call, hex: t.hex ?? null, alt: t.ground ? 'ground' : Math.round(t.alt), gs: Math.round(t.gs), km: +Math.hypot(t.x, t.z).toFixed(1) };
        }
      }
      if (!shown.length) {
        say('nothing on the map now', 'muted');
      }
      break;
    }
    case 'pick': {
      const text = rest.join(' ').trim().toLowerCase();
      if (!text) {
        showCard(null);
        say('the card closed', 'good');
        break;
      }
      const of = (t) => [t.call, t.name, t.hex, t.mmsi].filter(Boolean).map((v) => String(v).toLowerCase());
      const live = sky.things.filter((t) => !t.gone && t.seen);
      const t = live.find((q) => of(q).includes(text)) ?? live.find((q) => of(q).some((v) => v.startsWith(text)));
      if (!t) {
        return fail(`${text}: nothing of that name on the map: map list says what is`);
      }
      showCard(t);
      say(`${t.kind === 'ship' ? t.name : t.call}: its card, the camera goes with it`, 'good');
      break;
    }
    case 'quality':
      if (word === 'auto') {
        pinned = false;
        say('the effects stepped by the GPU\'s time again', 'good');
      } else if (/^[0-3]$/.test(word)) {
        pinned = true;
        setLevel(Number(word), 'the console');
        say(`${LEVELS[level].name}, held`, 'good');
      } else {
        return fail('quality auto, or quality 0 to 3 (3 all the effects)');
      }
      break;
    default:
      return fail(`${verb}: no such word for the map: man map lists them`);
  }
  return { code: 0, lines, data };
}

resize();
applyLevel();
rafId = requestAnimationFrame(frame);
if (inFrame) {
  tell({ type: 'ready' });                              // the site answers with the board on show, or none
  setTimeout(() => {
    if (!started) {
      takeBoard(null);                                  // no word from the page: the made-up ones
    }
  }, 1500);
} else {
  const first = PLACES[params.get('place')] ? params.get('place') : 'ny';
  started = true;
  go({ ...PLACES[first], key: first });
}
// for tests in a hidden tab (the frame stops there): hero.run(seconds) steps it by hand
window.hero = { takeBoard, command, wall: { open: openFinder, send, shootable }, run(secs) { running = true; for (let i = 0; i < secs * 30; i++) { frame(last + 1000 / 30); } }, wxScene, dial, layers, setDayNight, setFull, setWxState, get look() { return look; }, get wx() { return wx; }, scene, camera, orbit, sky, heavens, renderer, post, go, showAlerts, showCard, PLACES, watch, LEVELS, get level() { return level; }, setLevel, get place() { return place; }, get state() { return state; } };
