// What flies and sails over the map: planes, helicopters, ships. A connected board's own, from its SKY and SEA lines
// (takePlanes, takeShips); with none, made up round New York's harbour for the demo. Each is drawn as the film drew its ships: a bright shape and a ring under it. A
// plane flies over its own point, with a thin line down to it and its way behind it; a ship leaves a wake.
// Things show only once the reveal's ring has passed them, each with a ping as it comes. A tap picks one: a card with
// what is known and where to look it up (adsb.lol, Flightradar24, MarineTraffic ...), new tabs.
import * as THREE from 'three';
import { HARBOUR, shipKind } from './fleet.js';
import { pixelOf, kmPerPixel, ZOOM, shown } from './map.js';
import { emergencyOf, squawkFor, conflictsOf, Drama, emergColor, closeColor } from './alerts.js';
const COMPASS = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];

const KT = 1.852 / 3600;                                // knots in km a second
const FT = 0.0003048;                                   // a foot in km
const DEG = Math.PI / 180;
const C = (hex, k = 1) => new THREE.Color(hex).multiplyScalar(k);
const HIGH = '#eaf7ff', WIRE = '#5ce1ff', RADIO = '#ffb848', BLINK = '#ff4a3d';

// what flies, each kind its own colour (red is kept for an emergency, amber for home and the ships at anchor). a
// board's plane says its kind by its ADS-B category (A1 light .. A5 heavy, A7 rotorcraft), else by its type
export const KINDS = {
  airliner: { name: 'AIRLINER', color: '#eaf7ff' },
  heavy: { name: 'WIDE-BODY', color: '#b59cff' },
  regional: { name: 'REGIONAL', color: '#4fd8ff' },
  light: { name: 'LIGHT', color: '#7dffa6' },
  heli: { name: 'HELICOPTER', color: '#ff8fd2' },
};
const TYPE_KIND = { B77W: 'heavy', A333: 'heavy', B789: 'heavy', A359: 'heavy', B744: 'heavy', E75L: 'regional', CRJ9: 'regional', AT76: 'regional', DH8D: 'regional', C172: 'light', PA28: 'light', SR22: 'light' };
export function planeKind(type, category) {
  const byCat = { A1: 'light', A2: 'regional', A5: 'heavy', A7: 'heli' }[category];
  return byCat ?? TYPE_KIND[type] ?? 'airliner';
}

// the flight levels drawn as rings round home when the camera is low, to read the heights against: FL50 .. FL400
const LEVELS = [50, 100, 200, 300, 400];
const CIRCLE = (() => {
  const p = [];
  for (let i = 0; i < 128; i++) {
    const a = i / 128 * Math.PI * 2;
    p.push(Math.cos(a), 0, Math.sin(a));
  }
  return new THREE.BufferGeometry().setAttribute('position', new THREE.Float32BufferAttribute(p, 3));
})();
const PATH_MAX = 900;                                   // a track's points: 30 minutes of a plane, an hour of a ship

function rng(seed) {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6D2B79F5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// ------------------------------------------------------------------ shapes, from above, the nose north, a unit long
function laid(shapes) {
  const g = new THREE.ShapeGeometry(shapes);
  g.rotateX(-Math.PI / 2);
  return g;
}
function outline(half) {                                // a shape from its right half, mirrored
  const s = new THREE.Shape();
  s.moveTo(half[0][0], half[0][1]);
  for (const [x, y] of half.slice(1)) {
    s.lineTo(x, y);
  }
  for (const [x, y] of half.slice(0, -1).reverse()) {
    s.lineTo(-x, y);
  }
  return s;
}
function rect(x0, y0, x1, y1) {
  const s = new THREE.Shape();
  s.moveTo(x0, y0);
  s.lineTo(x1, y0);
  s.lineTo(x1, y1);
  s.lineTo(x0, y1);
  return s;
}
const PLANE = laid(outline([[0, 0.5], [0.045, 0.42], [0.05, 0.12], [0.48, -0.02], [0.48, -0.09], [0.05, 0.0], [0.04, -0.3], [0.17, -0.4], [0.17, -0.45], [0, -0.41]]));
const HELI = laid([new THREE.Shape().absellipse(0, 0.12, 0.11, 0.17, 0, Math.PI * 2, false, 0), rect(-0.025, -0.42, 0.025, 0), rect(-0.09, -0.45, 0.09, -0.41)]);
// the same from the side, standing up along the nose: what the side view sees (fuselage and fin)
function standing(shapes) {
  const g = new THREE.ShapeGeometry(shapes);
  g.rotateY(Math.PI / 2);                               // the shape's x, the nose, to the north
  return g;
}
const PLANE_SIDE = standing([rect(-0.41, -0.035, 0.46, 0.035), (() => {
  const n = new THREE.Shape();
  n.moveTo(0.46, -0.035);
  n.lineTo(0.5, 0);
  n.lineTo(0.46, 0.035);
  return n;
})(), (() => {
  const f = new THREE.Shape();
  f.moveTo(-0.41, 0.03);
  f.lineTo(-0.27, 0.03);
  f.lineTo(-0.4, 0.19);
  f.lineTo(-0.45, 0.19);
  return f;
})()]);
const HELI_SIDE = standing([new THREE.Shape().absellipse(0.12, 0, 0.17, 0.085, 0, Math.PI * 2, false, 0), rect(-0.42, -0.012, 0, 0.022), rect(-0.45, -0.01, -0.4, 0.11)]);
const ROTOR = laid([rect(-0.55, -0.018, 0.55, 0.018), rect(-0.018, -0.55, 0.018, 0.55)]);
const HULL = laid(outline([[0, 0.5], [0.5, 0.2], [0.5, -0.44], [0.38, -0.5], [0, -0.5]]));
const RING = new THREE.RingGeometry(0.86, 1, 64);
RING.rotateX(-Math.PI / 2);
const THIN = new THREE.RingGeometry(0.985, 1, 128);     // a wide ring that stays a line
THIN.rotateX(-Math.PI / 2);
const DISC = new THREE.CircleGeometry(1, 24);
DISC.rotateX(-Math.PI / 2);

// ------------------------------------------------------------------ a ship in the round
// built once per ship in km: a hull with its deck, the bridge and the funnel aft (a passenger ship's decks along her
// middle, a tug's cabin forward). its faces lit by the moon (the map's light), dark as the night; its edges glow, as
// the film's lines did. sizes as she is, the beam half again, the height twice (the map's own scale), never less than
// a mark the eye can find
function shipSolid(info, L, B) {
  const kind = shipKind(info.type), H = Math.max(0.007, L * 0.05);
  const parts = [];
  const hull = new THREE.ExtrudeGeometry(outline([[0, 0.5], [0.5, 0.22], [0.5, -0.44], [0.4, -0.5], [0, -0.5]]), { depth: 1, bevelEnabled: false, curveSegments: 1 });
  hull.rotateX(-Math.PI / 2);                           // the shape's y to the north, its depth up
  hull.scale(B, H, L);
  parts.push(hull);
  const box = (w, h, d, z, y = H) => {                  // w across, h up, d along; z its middle (+ aft), y its floor
    const g = new THREE.BoxGeometry(B * w, h, L * d);
    g.translate(0, y + h / 2, L * z);
    parts.push(g);
  };
  if (kind === 'PASSENGER') {
    box(0.8, H * 1.4, 0.62, 0.06);
    box(0.62, H * 0.9, 0.42, 0.1, H * 2.4);
    box(0.22, H * 0.9, 0.08, 0.16, H * 3.3);
  } else if (kind === 'TUG' || kind === 'PILOT' || L < 0.06) {
    box(0.6, H * 1.3, 0.3, -0.05);
    box(0.3, H * 0.8, 0.1, 0.05, H * 2.3);
  } else {
    box(0.86, H * 2.2, 0.13, 0.36);                     // the bridge, aft
    box(0.22, H * 1.2, 0.06, 0.42, H * 3.2);           // the funnel
    if (kind === 'CARGO') {
      for (let i = 0; i < 5; i++) {
        box(0.78, H * 0.7, 0.1, -0.3 + i * 0.12);       // the boxes on her deck
      }
    }
  }
  return { fill: joined(parts, true), edges: joined(parts.map((g) => new THREE.EdgesGeometry(g, 20)), false) };
}
const MOON = new THREE.Vector3(-0.6, 1.1, -0.7).normalize();
function joined(geos, shade) {
  let n = 0;
  const flat = geos.map((g) => {
    const f = g.index ? g.toNonIndexed() : g;
    n += f.attributes.position.count;
    return f;
  });
  const pos = new Float32Array(n * 3), col = shade ? new Float32Array(n * 3) : null;
  let o = 0;
  const a = new THREE.Vector3(), b = new THREE.Vector3(), c = new THREE.Vector3();
  for (const f of flat) {
    const p = f.attributes.position.array;
    pos.set(p, o * 3);
    if (shade) {
      for (let i = 0; i < p.length; i += 9) {          // each face as bright as it turns to the moon
        a.fromArray(p, i);
        b.fromArray(p, i + 3);
        c.fromArray(p, i + 6);
        const lit = 0.3 + 0.7 * Math.max(0, b.sub(a).cross(c.sub(a)).normalize().dot(MOON));
        for (let k = 0; k < 9; k++) {
          col[o * 3 + i + k] = lit;
        }
      }
    }
    o += f.attributes.position.count;
  }
  const g = new THREE.BufferGeometry().setAttribute('position', new THREE.BufferAttribute(pos, 3));
  if (shade) {
    g.setAttribute('color', new THREE.BufferAttribute(col, 3));
  }
  return g;
}

// the shapes all things share; a ship's own shape and every thing's colours are its own, freed when it goes
const SHARED = new Set([CIRCLE, PLANE, HELI, PLANE_SIDE, HELI_SIDE, ROTOR, HULL, RING, THIN, DISC]);
function free(t) {
  for (const part of [t.g, t.ring]) {
    part?.traverse((o) => {
      o.material?.dispose();
      if (o.geometry && !SHARED.has(o.geometry)) {
        o.geometry.dispose();
      }
    });
  }
}

const glowing = (color, opacity = 1) => new THREE.MeshBasicMaterial({ color, transparent: true, opacity, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide });

// ------------------------------------------------------------------ where to look a thing up
export const PLANE_LINKS = [
  ['ADSB.LOL', (p) => `https://adsb.lol/?icao=${encodeURIComponent(p.hex)}`],
  ['ADS-B EXCHANGE', (p) => `https://globe.adsbexchange.com/?icao=${encodeURIComponent(p.hex)}`],
  ['FLIGHTRADAR24', (p) => `https://www.flightradar24.com/${encodeURIComponent(p.call)}`],
  ['PLANESPOTTERS', (p) => `https://www.planespotters.net/hex/${encodeURIComponent(p.hex.toUpperCase())}`],
  ['GOOGLE', (p) => `https://www.google.com/search?q=${encodeURIComponent(`${p.call} flight`)}`],
];
// ------------------------------------------------------------------ the airline a callsign is flown for
// as the board says it (core/ui.c airline_name): its first three letters are ICAO's designator when a digit follows
// them, DLH4AB is LUFTHANSA; a registration has a letter there. The names: airlines.json, OpenFlights' airlines as
// tools/AirlineBake --json writes them from core/airlines.c. Asked for when the first card needs one; in the card
// from the next time it is filled (main.js, every second)
let airlines = null;
export function airlineOf(call) {
  if (!/^[A-Z]{3}[0-9]/.test(call ?? '')) {
    return null;
  }
  if (!airlines) {
    airlines = {};
    fetch(new URL('../airlines.json', import.meta.url))
      .then((r) => (r.ok ? r.json() : null))
      .then((j) => {
        airlines = j?.airlines ?? {};
      })
      .catch((err) => console.warn(err));
    return null;
  }
  return airlines[call.slice(0, 3)] ?? null;
}
export const SHIP_LINKS = [
  ['MARINETRAFFIC', (s) => `https://www.marinetraffic.com/en/ais/details/ships/mmsi:${encodeURIComponent(s.mmsi)}`],
  ['VESSELFINDER', (s) => `https://www.vesselfinder.com/vessels/details/${encodeURIComponent(s.mmsi)}`],
  ['GOOGLE', (s) => `https://www.google.com/search?q=${encodeURIComponent(`${s.name} ship`)}`],
];
// ------------------------------------------------------------------ units: the page's UNITS button, kept
export const UNIT_SETS = ['aviation', 'metric', 'imperial'];
export const UNIT_NAMES = { aviation: 'FT KT NM', metric: 'M KM/H KM', imperial: 'FT MPH MI' };
export function units(set) {
  const m = set === 'metric', i = set === 'imperial';
  return {
    alt: (ft) => (m ? `${Math.round(ft * 0.3048 / 50) * 50} M` : `${Math.round(ft / 100) * 100} FT`),
    level: (ft) => (set === 'aviation' && ft >= 18000 ? `FL${String(Math.round(ft / 100)).padStart(3, '0')}` : m ? `${(ft * 0.0003048).toFixed(1)} KM` : `${Math.round(ft / 100) * 100} FT`),
    speed: (kt) => (m ? `${Math.round(kt * 1.852)} KM/H` : i ? `${Math.round(kt * 1.15078)} MPH` : `${Math.round(kt)} KT`),
    boat: (kt) => (m ? `${(kt * 1.852).toFixed(1)} KM/H` : i ? `${(kt * 1.15078).toFixed(1)} MPH` : `${kt.toFixed(1)} KN`),
    dist: (km) => (m ? `${km.toFixed(1)} KM` : i ? `${(km / 1.609344).toFixed(1)} MI` : `${(km / 1.852).toFixed(1)} NM`),
    metres: (x) => (i ? `${Math.round(x / 0.3048)} FT` : `${x} M`),
    rate: (fpm) => (m ? `${(fpm * 0.00508).toFixed(1)} M/S` : `${Math.round(fpm / 100) * 100} FT/MIN`),
    // the weather's: C or F, hPa or inHg (an American pilot's and barometer's), visibility in km or miles
    temp: (c) => `${Math.round(i ? c * 1.8 + 32 : c)}\u00b0`,
    press: (hpa) => (i ? (hpa * 0.02953).toFixed(2) : String(Math.round(hpa))),
    pressUnit: i ? 'INHG' : 'HPA',
    pressDelta: (d) => (i ? `${d < 0 ? '-' : '+'}${Math.abs(d * 0.02953).toFixed(2)} INHG` : `${d < 0 ? '-' : '+'}${Math.abs(Math.round(d))} HPA`),
    windNum: (kt) => String(Math.round(m ? kt * 1.852 : i ? kt * 1.15078 : kt)),
    windUnit: m ? 'KM/H' : i ? 'MPH' : 'KT',
    vis: (metres) => (i ? `${(metres / 1609.344).toFixed(metres < 16000 ? 1 : 0)} MI` : `${(metres / 1000).toFixed(metres < 10000 ? 1 : 0)} KM`),
  };
}
const course = (deg) => String(((Math.round(deg) % 360) + 360) % 360).padStart(3, '0');
export const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));

// ------------------------------------------------------------------ the sky and the sea
export class Sky {
  constructor(scene, overlay) {
    this.scene = scene;
    this.overlay = overlay;
    this.root = new THREE.Group();
    scene.add(this.root);
    this.things = [];
    this.place = null;
    this.selected = null;
    this.loading = false;
    this.beatAt = 0;
    this.v = new THREE.Vector3();
    // the lines: the planes' ways and their lines down, the ships' wakes. one buffer, filled each frame
    this.maxV = 12000;
    this.lp = new Float32Array(this.maxV * 3);
    this.lc = new Float32Array(this.maxV * 3);
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(this.lp, 3).setUsage(THREE.DynamicDrawUsage));
    g.setAttribute('color', new THREE.BufferAttribute(this.lc, 3).setUsage(THREE.DynamicDrawUsage));
    this.lines = new THREE.LineSegments(g, new THREE.LineBasicMaterial({ vertexColors: true, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending }));
    this.lines.frustumCulled = false;
    scene.add(this.lines);
    // home: an amber light on the ground
    this.home = new THREE.Group();
    this.homeDot = new THREE.Mesh(DISC, glowing(C(RADIO, 3)));
    this.homeDot.scale.setScalar(0.045);
    this.homeRing = new THREE.Mesh(RING, glowing(C(RADIO, 1.4), 0.8));
    this.homeRing.scale.setScalar(0.13);
    this.home.add(this.homeDot, this.homeRing);
    scene.add(this.home);
    // the pings: rings that grow from a point and go
    this.pings = [];
    for (let i = 0; i < 24; i++) {
      const m = new THREE.Mesh(i < 2 ? THIN : RING, glowing(C(WIRE, 1), 0));
      m.visible = false;
      scene.add(m);
      this.pings.push({ m, t: 1, s: 1, r0: 0, r1: 1, a: 1, wide: i < 2 });
    }
    // the tracks: a thing's whole way since it was first heard, drawn for all (showTracks) or for the one picked; under
    // the picked one's, a curtain down to the ground shows how it climbed and came down
    this.showTracks = false;
    this.u = units('aviation');
    const cg = new THREE.BufferGeometry();
    this.cp = new Float32Array(PATH_MAX * 6 * 3);
    this.cc = new Float32Array(PATH_MAX * 6 * 3);
    cg.setAttribute('position', new THREE.BufferAttribute(this.cp, 3).setUsage(THREE.DynamicDrawUsage));
    cg.setAttribute('color', new THREE.BufferAttribute(this.cc, 3).setUsage(THREE.DynamicDrawUsage));
    this.curtain = new THREE.Mesh(cg, new THREE.MeshBasicMaterial({ vertexColors: true, transparent: true, depthWrite: false, blending: THREE.AdditiveBlending, side: THREE.DoubleSide }));
    this.curtain.frustumCulled = false;
    this.curtain.visible = false;
    scene.add(this.curtain);
    this.levels = LEVELS.map((fl) => {
      const line = new THREE.LineLoop(CIRCLE, new THREE.LineBasicMaterial({ color: C(WIRE, 0.9), transparent: true, opacity: 0, depthWrite: false, blending: THREE.AdditiveBlending }));
      line.visible = false;
      scene.add(line);
      const el = document.createElement('div');
      el.className = 'level';
      el.textContent = this.u.level(fl * 100);
      overlay.appendChild(el);
      return { fl, line, el };
    });
    this.ringEl = document.createElement('div');
    this.ringEl.className = 'picked';
    overlay.appendChild(this.ringEl);
    // trouble: emergencies always shown; the close passes (alerts.js) shown while showConflicts
    this.showConflicts = true;
    this.layer = { planes: true, ships: true };        // the page's layers: which of them are shown
    // a board's: real is on while the place is its home; what it said last waits here for the map to come
    this.real = false;
    this.boardSel = null;                               // the plane picked on the board (OWLOS SEL), named as picked here too
    this.lastPlanes = null;
    this.lastShips = null;
    this.conflicts = [];
    this.drama = new Drama();
    this.closeEls = [];
    for (let i = 0; i < 4; i++) {
      const el = document.createElement('div');
      el.className = 'label close';
      overlay.appendChild(el);
      this.closeEls.push(el);
    }
  }

  // a plane's colours: its kind's, or red while it is in trouble
  paint(t) {
    t.color.set(emergencyOf(t) ? emergColor : KINDS[t.class].color);
    t.body.material.color.copy(t.color).multiplyScalar(t.kind === 'heli' ? 2.2 : 2.4);
    t.side.material.color.copy(t.color).multiplyScalar(t.kind === 'heli' ? 1.8 : 2.0);
    t.ring.material.color.copy(t.color).multiplyScalar(0.9);
  }

  // a plane sent from (x, z) on a track, for the demo's close pass (alerts.js Drama): a new one, unseen at the edge
  sendAt(t, x, z, track, gs, alt) {
    Object.assign(t, { x, z, track, gs, alt, vs: 0, trail: [], path: [], pathAt: -99 });
    t.type = ['A320', 'B738', 'A21N', 'E75L', 'B39M', 'CRJ9'][Math.floor(Math.random() * 6)];
    t.class = planeKind(t.type);
    t.call = `OWL${100 + Math.floor(Math.random() * 900)}`;
    t.name = t.call;
    t.squawk = squawkFor(Math.random, false, false);
    t.size = t.class === 'regional' ? 0.88 : 1;
    this.paint(t);
  }

  ping(x, y, z, color, r0, r1, s, a) {
    const wide = r1 > 2;                                // home's slow ring: a line, not a band
    const p = this.pings.find((q) => q.wide === wide && q.t >= q.s) ?? this.pings.find((q) => q.wide === wide);
    Object.assign(p, { t: 0, s, r0, r1, a });
    p.m.material.color.copy(color);
    p.m.position.set(x, y + 0.004, z);
    p.m.visible = true;
  }

  // a new place: { lat, lon, fleet } and its ground (map.js). things are made, hidden till the ring comes
  clear() {
    this.drama.reset();
    this.conflicts = [];
    for (const t of this.things) {
      this.root.remove(t.g, t.ring);
      t.el.remove();
      free(t);
    }
    this.things = [];
    this.selected = null;
  }

  setPlace(p, ground) {
    this.clear();
    this.place = p;
    this.ground = ground;
    this.real = !!p.board;
    this.home.position.set(0, ground.ground(0, 0) + 0.003, 0);
    if (this.real) {                                    // a board's home: its own planes and ships, none made up
      if (this.lastPlanes) {
        this.takePlanes(this.lastPlanes.list, this.lastPlanes.at, this.lastPlanes.fr24);
      }
      if (this.lastShips) {
        this.takeShips(this.lastShips.list, this.lastShips.at);
      }
      return;
    }
    const rnd = rng(Math.round(p.lat * 1000) ^ Math.round(p.lon * 1000) * 7919);
    for (let i = 0; i < 10; i++) {
      this.addPlane(rnd, true);
    }
    for (let i = 0; i < 3; i++) {
      this.addHeli(rnd, i);
    }
    if (p.fleet) {
      const hp = pixelOf(p.lat, p.lon, ZOOM), k = kmPerPixel(p.lat, ZOOM);
      for (const s of HARBOUR) {
        const q = pixelOf(s.lat, s.lon, ZOOM);
        this.addShip(s, (q.x - hp.x) * k, (q.y - hp.y) * k, rnd);
      }
    }
  }

  make(kind, name) {
    const t = { kind, name, made: true, appear: 0, seen: false, alpha: 1, vis: 1, trail: [], trailAt: 0, path: [], pathAt: -99, sx: 0, sy: 0, on: false };
    t.g = new THREE.Group();
    t.el = document.createElement('div');
    t.el.className = `label ${kind}`;
    this.overlay.appendChild(t.el);
    this.root.add(t.g);
    this.things.push(t);
    return t;
  }

  addPlane(rnd, anywhere) {
    const t = this.make('plane', '');
    this.planeParts(t);
    this.launch(t, rnd, anywhere);
    return t;
  }

  planeParts(t) {
    t.body = new THREE.Mesh(PLANE, glowing(C(HIGH, 2.4)));
    t.side = new THREE.Mesh(PLANE_SIDE, glowing(C(HIGH, 2.0)));
    t.tilt = new THREE.Group();                         // the nose up as it climbs, down as it comes down
    t.tilt.add(t.body, t.side);
    t.g.add(t.tilt);
    t.ring = new THREE.Mesh(RING, glowing(C(WIRE, 0.9), 0.4));
    this.root.add(t.ring);
    t.color = new THREE.Color();
  }

  // from the edge across the map: a new call sign, height and speed each time
  launch(t, rnd, anywhere) {
    const a = rnd() * Math.PI * 2, R = 15.5;
    const sx = R * Math.sin(a), sz = -R * Math.cos(a);
    const ax = (rnd() - 0.5) * 11, az = (rnd() - 0.5) * 11;
    t.track = Math.atan2(ax - sx, -(az - sz)) / DEG;
    const f = anywhere ? rnd() * 1.5 : 0;
    t.x = sx + (ax - sx) * f;
    t.z = sz + (az - sz) * f;
    t.type = ['A320', 'B738', 'A21N', 'B77W', 'E75L', 'B39M', 'A333', 'CRJ9', 'C172', 'B789', 'PA28', 'AT76'][Math.floor(rnd() * 12)];
    t.class = planeKind(t.type);
    const light = t.class === 'light', low = light || rnd() < 0.3;
    t.alt = light ? 2500 + Math.round(rnd() * 30) * 100 : low ? 3000 + Math.round(rnd() * 60) * 100 : 20000 + Math.round(rnd() * 19) * 1000;
    t.gs = light ? 95 + rnd() * 35 : low ? 220 + rnd() * 60 : 420 + rnd() * 60;
    t.vs = light ? 0 : low ? (rnd() < 0.5 ? -1 : 1) * (700 + rnd() * 800) : (rnd() < 0.2 ? 1000 : 0);
    t.call = light ? `N${100 + Math.floor(rnd() * 900)}OW` : `OWL${100 + Math.floor(rnd() * 900)}`;
    t.name = t.call;
    t.squawk = squawkFor(rnd, light, (this.place?.lon ?? 0) > -30);
    t.emergency = null;
    t.staged = false;
    t.divert = false;
    this.paint(t);
    t.size = t.class === 'heavy' ? 1.25 : t.class === 'light' ? 0.7 : t.class === 'regional' ? 0.88 : 1;
    t.trail = [];
    t.path = [];
    t.pathAt = -99;
  }

  addHeli(rnd, i) {
    const t = this.make('heli', `OWL H${i + 3}`);
    const a = rnd() * Math.PI * 2, d = 1.4 + rnd() * 3.6;
    t.cx = d * Math.sin(a);
    t.cz = -d * Math.cos(a);
    t.r = 0.6 + rnd() * 1.0;
    t.phi = rnd() * Math.PI * 2;
    t.dir = rnd() < 0.5 ? -1 : 1;
    t.gs = 80 + rnd() * 30;
    t.alt = 700 + Math.round(rnd() * 8) * 100;
    t.vs = 0;
    t.call = t.name;
    t.squawk = squawkFor(rnd, true, (this.place?.lon ?? 0) > -30);
    t.type = ['AS50', 'B407', 'EC35'][i % 3];
    t.class = 'heli';
    this.heliParts(t);
    this.heliMove(t, 0);
    return t;
  }

  heliParts(t) {
    const hc = KINDS.heli.color;
    t.body = new THREE.Mesh(HELI, glowing(C(hc, 2.2)));
    t.side = new THREE.Mesh(HELI_SIDE, glowing(C(hc, 1.8)));
    t.rotor = new THREE.Mesh(ROTOR, glowing(C(hc, 0.9), 0.5));
    t.rotor.position.y = 0.01;
    t.blink = new THREE.Mesh(DISC, glowing(C(BLINK, 4)));
    t.blink.scale.setScalar(0.05);
    t.blink.position.set(0, 0.02, 0.36);
    t.g.add(t.body, t.side, t.rotor, t.blink);
    t.ring = new THREE.Mesh(RING, glowing(C(hc, 0.9), 0.4));
    this.root.add(t.ring);
    t.color = C(hc, 1);
    t.size = 0.75;
  }

  // ------------------------------------------------------------------ a board's own
  // its planes (site/map-link.js passes its OWLOS PLANE lines on): each kept by its ICAO address and moved on from
  // where it was heard, by its speed and track, till the board's next word, which it eases to in a second and a half.
  // one the board no longer has fades out. at: when the site had them; fr24: from Flightradar24, which answers every
  // 20 s or more (its card waits longer before it says the signal is lost, gauges/panel.js)
  takePlanes(list, at = Date.now(), fr24 = false) {
    this.lastPlanes = { list, at, fr24 };
    if (!this.real || !this.place) {
      return;
    }
    const P = this.place, hp = pixelOf(P.lat, P.lon, ZOOM), k = kmPerPixel(P.lat, ZOOM), now = Date.now();
    const U = this.ground.perKm;                        // km into the world's units (map.js: fewer on a wider map)
    const have = new Map(), heard = new Set();
    for (const t of this.things) {
      if (t.real && t.kind !== 'ship') {
        have.set(t.hex, t);
      }
    }
    for (const p of list) {
      if (!p || !Number.isFinite(p.lat) || !Number.isFinite(p.lon) || typeof p.hex !== 'string' || !p.hex) {
        continue;
      }
      const q = pixelOf(p.lat, p.lon, ZOOM), gs = Number(p.gs) || 0, track = Number(p.track) || 0;
      const age = Math.min(60, Math.max(0, (Number(p.seen_pos) || 0) + (now - at) / 1000));
      const x = ((q.x - hp.x) * k + Math.sin(track * DEG) * gs * KT * age) * U;
      const z = ((q.y - hp.y) * k - Math.cos(track * DEG) * gs * KT * age) * U;
      const cls = planeKind(p.t, p.category), ground = p.alt_baro === 'ground', alt = ground ? 0 : Number(p.alt_baro) || 0;
      let t = have.get(p.hex);
      if (t && (t.kind === 'heli') !== (cls === 'heli')) {
        this.drop(t);                                   // its kind came late: made again as what it is
        t = null;
      }
      let jumped = false;
      if (!t) {
        t = this.make(cls === 'heli' ? 'heli' : 'plane', '');
        if (cls === 'heli') {
          this.heliParts(t);
        } else {
          this.planeParts(t);
        }
        Object.assign(t, { real: true, made: false, hex: p.hex, x, z, alt, dx: 0, dz: 0, da: 0 });
      } else if (Math.hypot(x - t.x, z - t.z) > 3 * U) {
        Object.assign(t, { x, z, alt, dx: 0, dz: 0, da: 0, trail: [], path: [] });   // far from where it was: there at once, its way new
        jumped = true;
      } else {
        Object.assign(t, { dx: x - t.x, dz: z - t.z, da: alt - t.alt });
      }
      t.call = String(p.flight ?? '').trim() || p.hex.toUpperCase();
      t.name = t.call;
      t.reg = String(p.r ?? '').trim();
      t.type = String(p.t ?? '').trim() || '?';
      t.class = cls;
      // what its instruments show in its card (gauges/panel.js): the time of its position, how fast its track turns
      // from one position to the next, what it says of its speed through the air, the heading set, the wind. 0 is
      // what the board sends for what its source did not say. The turn as the board works it out (core/sky.c
      // sky_take): from a position 2 to 60 s after the one before, as it was for one hardly newer (the same position
      // again: its time comes a little off with each answer), none over 12.7 degrees a second (a track that came
      // wrong, or not one flight), none for one that jumped (lost and found, made again at the edge) or with no speed
      const fixAt = at - (Number(p.seen_pos) || 0) * 1000;
      const flying = gs > 0 && !ground;
      if (!t.fixAt || jumped || !flying || !t.flying) {
        t.turn = 0;
      } else if (fixAt - t.fixAt >= 2000) {
        const s = (fixAt - t.fixAt) / 1000;
        const rate = s <= 60 ? ((((track - t.track) % 360) + 540) % 360 - 180) / s : 0;
        t.turn = Math.abs(rate) >= 0.25 && Math.abs(rate) <= 12.7 ? rate : 0;
      }
      t.fixAt = fixAt;
      t.flying = flying;
      t.fr24 = fr24;
      t.ias = Number(p.ias) || 0;
      t.mach = Number(p.mach) || 0;
      t.selHdg = Number(p.nav_heading) || null;
      t.wd = Number(p.wd) || 0;
      t.ws = Number(p.ws) || 0;
      t.gs = gs;
      t.track = track;
      t.vs = ground ? 0 : Number(p.baro_rate) || 0;
      t.ground = ground;
      t.noAlt = !ground && !Number.isFinite(p.alt_baro);   // no height said: no close pass by a guess of 0
      t.squawk = /^\d{4}$/.test(p.squawk ?? '') ? p.squawk : '----';
      t.emergency = null;
      t.gone = false;
      t.size = cls === 'heavy' ? 1.25 : cls === 'light' ? 0.7 : cls === 'regional' ? 0.88 : cls === 'heli' ? 0.75 : 1;
      this.paint(t);
      heard.add(p.hex);
    }
    for (const t of have.values()) {
      t.gone = t.gone || !heard.has(t.hex);
    }
  }

  // its ships (OWLOS SHIP lines, GeoJSON points with AIS's words), kept by MMSI as the planes are by their address. a
  // buoy or a search plane the board also lists is left out here
  takeShips(list, at = Date.now()) {
    this.lastShips = { list, at };
    if (!this.real || !this.place) {
      return;
    }
    const P = this.place, hp = pixelOf(P.lat, P.lon, ZOOM), k = kmPerPixel(P.lat, ZOOM), now = Date.now(), U = this.ground.perKm;
    const have = new Map(), heard = new Set();
    for (const t of this.things) {
      if (t.real && t.kind === 'ship') {
        have.set(t.mmsi, t);
      }
    }
    for (const f of list) {
      const s = f?.properties, c = f?.geometry?.coordinates;
      if (!s || !Array.isArray(c) || !Number.isFinite(c[0]) || !Number.isFinite(c[1]) || (s.kind && s.kind !== 'vessel')) {
        continue;
      }
      if (s.mmsi == null || s.mmsi === '' || heard.has(s.mmsi)) {
        continue;                                       // one ship a number: AIS has numbers many ships send
      }
      const sog = Number(s.sog) || 0, cog = Number(s.cog ?? s.heading) || 0;
      const age = Math.min(600, Math.max(0, s.seen ? (now - Date.parse(s.seen)) / 1000 : (now - at) / 1000)) || 0;
      const q = pixelOf(c[1], c[0], ZOOM);
      const x = ((q.x - hp.x) * k + Math.sin(cog * DEG) * sog * KT * age) * U, z = ((q.y - hp.y) * k - Math.cos(cog * DEG) * sog * KT * age) * U;
      const info = {
        name: String(s.name ?? '').trim() || String(s.mmsi), dest: String(s.destination ?? '').trim(), flag: String(s.flag ?? '').trim() || '?',
        type: Number(s.type) || 0, nav: Number(s.nav_status ?? 0), sog, cog, len: Number(s.length) || 40, beam: Number(s.beam) || 10,
        draught: Number(s.draught) || 0,
      };
      let t = have.get(s.mmsi);
      if (!t) {
        t = this.addShip(info, x, z, Math.random);
        Object.assign(t, { real: true, made: false, mmsi: s.mmsi, dx: 0, dz: 0 });
      } else if (Math.hypot(x - t.x, z - t.z) > 2 * U) {
        Object.assign(t, { x, z, dx: 0, dz: 0, path: [] });
      } else {
        Object.assign(t, { dx: x - t.x, dz: z - t.z });
      }
      Object.assign(t, { name: info.name, info, sog, cog, base: cog, gone: false });
      heard.add(s.mmsi);
    }
    for (const t of have.values()) {
      t.gone = t.gone || !heard.has(t.mmsi);
    }
  }

  // a thing taken off the map: its shape, its ring and its name
  drop(t) {
    this.root.remove(t.g, t.ring);
    t.el.remove();
    free(t);
    this.things = this.things.filter((q) => q !== t);
    t.dropped = true;
    if (this.selected === t) {
      this.selected = null;
    }
  }

  addShip(s, x, z, rnd) {
    const t = this.make('ship', s.name);
    Object.assign(t, { x, z, sog: s.sog, cog: s.cog, base: s.cog, info: s, len: s.len, turn: rnd() < 0.5 ? -1 : 1, phase: rnd() * 6.28 });
    const col = s.nav === 1 || s.nav === 5 ? RADIO : s.len < 40 ? WIRE : HIGH;   // at anchor or moored: amber
    t.color = C(col, 1);
    const solid = shipSolid(s, Math.max(s.len / 1000, 0.07), Math.max(s.beam / 1000 * 1.5, 0.022));
    t.body = new THREE.Mesh(solid.fill, new THREE.MeshBasicMaterial({ vertexColors: true, color: C(col, 0.16), transparent: true }));
    t.edges = new THREE.LineSegments(solid.edges, new THREE.LineBasicMaterial({ color: C(col, 1.5), transparent: true, depthWrite: false, blending: THREE.AdditiveBlending }));
    t.g.add(t.body, t.edges);
    t.ring = new THREE.Mesh(RING, glowing(C(col, 0.8), 0.35));
    t.ringR = Math.max(s.len / 1000 * 0.75, 0.11);
    this.root.add(t.ring);
    return t;
  }

  heliMove(t, dt) {
    t.phi += t.dir * (t.gs * KT / t.r) * dt;
    t.x = t.cx + t.r * Math.sin(t.phi);
    t.z = t.cz - t.r * Math.cos(t.phi);
    t.track = (t.phi / DEG + 90 * t.dir + 360) % 360;
  }

  // one frame. view: the camera's (orbit.now); reveal: how far the ring has come (km); q: the quality's step
  update(dt, time, camera, view, reveal, q, w, h, calm) {
    const P = this.place, G = this.ground, U = G ? G.perKm : 1;   // km into the world's units
    let nv = 0;
    const lp = this.lp, lc = this.lc, maxV = this.maxV;
    const seg = (x0, y0, z0, c0, x1, y1, z1, c1) => {
      if (nv + 2 > maxV) {
        return;
      }
      lp.set([x0, y0, z0, x1, y1, z1], nv * 3);
      lc.set([c0.r, c0.g, c0.b, c1.r, c1.g, c1.b], nv * 3);
      nv += 2;
    };
    const ca = new THREE.Color(), cb = new THREE.Color();
    const size = Math.max(0.14, Math.min(0.55, view.dist * 0.026));

    // home's light: beats while the map comes, then now and then a slow ring
    this.homeRing.scale.setScalar(0.13 * (1 + 0.08 * Math.sin(time * 2.2)));
    if (this.loading && time - this.beatAt > 1.1) {
      this.beatAt = time;
      this.ping(0, this.home.position.y, 0, C(WIRE, 1), 0.05, 1.3, 1.1, 0.9);
    } else if (!this.loading && q.beats && !calm && P && this.revealDone && time - this.beatAt > 9) {
      this.beatAt = time;
      this.ping(0, this.home.position.y, 0, C(WIRE, 1), 0.1, 4.5, 3.6, 0.5);
    }

    for (const t of this.things) {
      if (!P) {
        break;
      }
      // move
      if (t.kind === 'plane' || (t.real && t.kind === 'heli')) {
        if (t.divert) {                                 // in trouble: it turns for home's airport, two degrees a second
          const want = Math.atan2(-t.x, t.z) / DEG, turn = ((want - t.track) % 360 + 540) % 360 - 180;
          t.track = (t.track + Math.max(-2 * dt, Math.min(2 * dt, turn)) + 360) % 360;
          t.divert = Math.hypot(t.x, t.z) > 1;          // over home: on it flies, as one would to land beyond
        }
        t.x += Math.sin(t.track * DEG) * t.gs * KT * U * dt;
        t.z -= Math.cos(t.track * DEG) * t.gs * KT * U * dt;
        if (t.real) {
          t.alt = Math.max(0, t.alt + t.vs / 60 * dt);
          if (t.rotor) {
            t.rotor.rotation.y += dt * 28;
            t.blinkOn = (time * 1.1) % 1 < 0.12;
          }
        } else {
          t.alt = Math.max(2000, Math.min(41000, t.alt + t.vs / 60 * dt));
        }
        if (!t.real && t !== this.selected && Math.hypot(t.x, t.z) > 16.5 && t.x * Math.sin(t.track * DEG) - t.z * Math.cos(t.track * DEG) > 0) {
          this.launch(t, Math.random, false);
          this.drama.launched(this, t);
        }
      } else if (t.kind === 'heli') {
        this.heliMove(t, dt);
        t.rotor.rotation.y += dt * 28;
        t.blinkOn = (time * 1.1) % 1 < 0.12;
      } else if (t.sog > 0.3) {
        const dx = Math.sin(t.cog * DEG), dz = -Math.cos(t.cog * DEG), look = 0.12 + t.len / 1000;
        if (!t.real && (!G.water(t.x + dx * look, t.z + dz * look) || Math.hypot(t.x, t.z) > 8.5)) {
          t.cog = (t.cog + t.turn * 22 * dt + 360) % 360;   // the shore ahead: it turns till there is water
        }
        t.x += Math.sin(t.cog * DEG) * t.sog * KT * U * dt;
        t.z -= Math.cos(t.cog * DEG) * t.sog * KT * U * dt;
      } else {
        t.cog = t.base + 9 * Math.sin(time / 50 + t.phase);   // at anchor it swings
      }
      if (t.real) {                                     // a board's: eased to where it last said it was
        const c = Math.min(1, dt / 1.5);
        t.x += t.dx * c;
        t.z += t.dz * c;
        t.dx -= t.dx * c;
        t.dz -= t.dz * c;
        if (t.da) {
          t.alt = Math.max(0, t.alt + t.da * c);
          t.da -= t.da * c;
        }
      }

      const gy = G.ground(t.x, t.z), d = Math.hypot(t.x, t.z);   // (from home: the ring that shows them comes from there)
      // faded at the map's edge, round its middle: home's, or the one gone along with a thing followed (main.js)
      t.alpha = 1 - smooth(G.edge * 0.62, G.edge * 0.98 + (t.kind === 'plane' ? 1.5 : 0), Math.hypot(t.x - G.cx, t.z - G.cz));
      // its layer (main.js LAYERS): off, it fades out and with it its name, its rings, its track, its alerts
      t.vis += ((this.layer[t.kind === 'ship' ? 'ships' : 'planes'] && !t.gone ? 1 : 0) - t.vis) * Math.min(1, dt * 5);
      t.alpha *= t.vis;
      if (!t.seen && reveal > d) {
        t.seen = true;
        if (!calm && q.pings && t.alpha > 0.2) {
          this.ping(t.x, gy, t.z, t.color, 0.03, t.kind === 'ship' ? 0.38 : 0.7, 1.3, 0.8);
        }
      }
      t.appear = t.seen ? Math.min(1, t.appear + dt / 0.45) : 0;
      const a = t.alpha * t.appear;
      const air = t.kind !== 'ship';
      const y = air ? Math.max(shown(t.alt * FT), gy + 0.02) : gy + 0.004;   // one scale for the air and the ground (map.js)
      t.y = y;
      t.gy = gy;
      t.g.position.set(t.x, y, t.z);
      t.g.rotation.y = -(air ? t.track : t.cog) * DEG;
      if (air) {
        t.g.scale.setScalar(size * t.size * (0.6 + 0.4 * t.appear));
        if (t.tilt) {                                   // its climb, three times as steep as it is, so it reads
          const want = Math.max(-0.3, Math.min(0.3, 3 * Math.atan2(t.vs, t.gs * 101.27)));
          t.tilt.rotation.x += (want - t.tilt.rotation.x) * Math.min(1, dt * 2);
        }
      }
      t.g.visible = a > 0.01;
      setOpacity(t.body, a);
      if (t.side) {
        setOpacity(t.side, a);
      }
      if (t.edges) {
        setOpacity(t.edges, a);
        t.body.material.depthWrite = a > 0.98;
      }
      if (t.rotor) {
        setOpacity(t.rotor, 0.5 * a);
        setOpacity(t.blink, t.blinkOn ? a : 0);
      }
      if (air) {
        t.ring.material.color.copy(t.conflict && this.showConflicts ? closeColor : t.color).multiplyScalar(0.9);
        if (emergencyOf(t) && t.seen && a > 0.2 && !calm && q.pings && time - (t.sosAt ?? -9) > 1.5) {
          t.sosAt = time;                               // a red ring now and then from the ground under it
          this.ping(t.x, gy, t.z, emergColor, 0.05, 1.1, 1.5, 0.9);
        }
      }
      const rr = t.kind === 'ship' ? t.ringR * (1 + (q.pings && !calm ? 0.05 * Math.sin(time * 1.3 + t.phase) : 0)) : size * 0.28;
      t.ring.position.set(t.x, gy + 0.003, t.z);
      t.ring.scale.setScalar(rr);
      t.ring.visible = a > 0.01;
      const close = t.kind === 'ship' ? Math.max(0.05, Math.min(1, (view.dist - 0.6) / 3)) : 1;   // near, the ship is seen: her ring goes
      setOpacity(t.ring, (t.kind === 'ship' ? 0.35 : 0.3) * a * (t === this.selected ? 2.4 : 1) * close);

      // its track: a point every 2 s in the air, 4 s on the water, from when it was first heard
      if (t.seen && time - t.pathAt > (air ? 2 : 4)) {
        const last = t.path[t.path.length - 1];
        if (!last || Math.hypot(last[0] - t.x, last[2] - t.z) > 0.01) {
          t.path.push([t.x, y, t.z]);
          if (t.path.length > PATH_MAX) {
            t.path.shift();
          }
        }
        t.pathAt = time;
      }
      if ((this.showTracks || t === this.selected) && a > 0.01 && t.path.length) {
        const k = (t === this.selected ? 0.75 : 0.3) * a;
        ca.copy(t.color).multiplyScalar(k);
        for (let i = 1; i < t.path.length; i++) {
          const p0 = t.path[i - 1], p1 = t.path[i];
          seg(p0[0], p0[1], p0[2], ca, p1[0], p1[1], p1[2], ca);
        }
        const p = t.path[t.path.length - 1];
        seg(p[0], p[1], p[2], ca, t.x, y, t.z, ca);
      }

      const lit = t === this.selected ? 2 : 1;
      if (air && a > 0.01) {
        // the line down, bright at the top
        ca.copy(t.color).multiplyScalar(0.5 * a * lit);
        cb.copy(t.color).multiplyScalar(0.04 * a);
        seg(t.x, y, t.z, ca, t.x, gy, t.z, cb);
      }
      if (q.trails && a > 0.01) {
        if (air) {
          if (time - t.trailAt > 0.4) {
            t.trailAt = time;
            t.trail.push([t.x, y, t.z]);
            if (t.trail.length > (t.kind === 'heli' ? 22 : 36)) {
              t.trail.shift();
            }
          }
          const n = t.trail.length;
          for (let i = 1; i < n; i++) {
            const p0 = t.trail[i - 1], p1 = t.trail[i];
            ca.copy(t.color).multiplyScalar(0.42 * a * lit * ((i - 1) / n) ** 1.5);
            cb.copy(t.color).multiplyScalar(0.42 * a * lit * (i / n) ** 1.5);
            seg(p0[0], p0[1], p0[2], ca, p1[0], p1[1], p1[2], cb);
          }
          if (n) {
            const p = t.trail[n - 1];
            seg(p[0], p[1], p[2], cb, t.x, y, t.z, cb);
          }
        } else if (t.sog > 0.3) {
          // the wake: two lines back from the stern, opening as a ship's do
          const fx = Math.sin(t.cog * DEG), fz = -Math.cos(t.cog * DEG), half = Math.max(t.len / 2000, 0.025);
          const L = 0.06 + t.sog * 0.022, sx = t.x - fx * half, sz = t.z - fz * half;
          ca.copy(t.color).multiplyScalar(0.55 * a * lit);
          cb.setRGB(0, 0, 0);
          for (const s of [-1, 1]) {
            const ang = (t.cog + 180 + s * 19.5) * DEG;
            seg(sx, gy + 0.004, sz, ca, sx + Math.sin(ang) * L, gy + 0.004, sz - Math.cos(ang) * L, cb);
          }
        }
      }
    }
    for (const t of this.things.filter((q) => q.gone && q.vis < 0.02)) {
      this.drop(t);                                     // the board no longer has it, and it has faded
    }
    // the close passes: a line from each to where it will be at the closest, and between those two points
    if (!this.real) {
      this.drama.step(this, time);                      // the made-up planes' staged trouble, never a board's
    }
    const seen = (t) => t.seen && t.alpha * t.appear > 0.3;
    this.conflicts = P ? conflictsOf(this.things, seen, this.ground.perKm) : [];
    for (const t of this.things) {
      t.conflict = null;
    }
    for (const c of this.conflicts) {
      c.a.conflict ??= c;
      c.b.conflict ??= c;
    }
    if (this.showConflicts) {
      const k = 0.55 + 0.45 * Math.sin(time * 5);       // it beats, so the eye goes to it
      // the way ahead dashed (a guess, not a track), a diamond where they will be closest
      const dash = (x0, y0, z0, x1, y1, z1) => {
        const n = Math.max(1, Math.round(Math.hypot(x1 - x0, z1 - z0) / (size * 0.9)));
        for (let i = 0; i < n; i++) {
          const u0 = i / n, u1 = (i + 0.6) / n;
          ca.copy(closeColor).multiplyScalar(k * (0.35 + 0.75 * u1));
          seg(x0 + (x1 - x0) * u0, y0 + (y1 - y0) * u0, z0 + (z1 - z0) * u0, ca, x0 + (x1 - x0) * u1, y0 + (y1 - y0) * u1, z0 + (z1 - z0) * u1, ca);
        }
      };
      for (const c of this.conflicts.slice(0, 4)) {
        const ya = shown(c.pa[1] * FT), yb = shown(c.pb[1] * FT);
        dash(c.a.x, c.a.y, c.a.z, c.pa[0], ya, c.pa[2]);
        dash(c.b.x, c.b.y, c.b.z, c.pb[0], yb, c.pb[2]);
        ca.copy(closeColor).multiplyScalar(1.4 * k);
        seg(c.pa[0], ya, c.pa[2], ca, c.pb[0], yb, c.pb[2], ca);
        c.mid = [(c.pa[0] + c.pb[0]) / 2, (ya + yb) / 2, (c.pa[2] + c.pb[2]) / 2];
        const r = size * 0.55, [mx, my, mz] = c.mid;
        const d4 = [[r, 0], [0, r], [-r, 0], [0, -r]];
        for (let i = 0; i < 4; i++) {
          const p = d4[i], q = d4[(i + 1) % 4];
          seg(mx + p[0], my, mz + p[1], ca, mx + q[0], my, mz + q[1], ca);
        }
      }
    }
    this.lines.geometry.setDrawRange(0, nv);
    this.lines.geometry.attributes.position.needsUpdate = true;
    this.lines.geometry.attributes.color.needsUpdate = true;
    this.lines.visible = nv > 0;

    for (const p of this.pings) {
      if (p.t >= p.s) {
        p.m.visible = false;
        continue;
      }
      p.t += dt;
      const u = Math.min(1, p.t / p.s), e = 1 - (1 - u) ** 3;
      p.m.scale.setScalar(p.r0 + (p.r1 - p.r0) * e);
      setOpacity(p.m, p.a * (1 - u) ** 1.6);
    }
    this.drawCurtain();
  }

  // the picked thing's curtain: from its track down to the ground, bright at the top
  drawCurtain() {
    const t = this.selected;
    if (!t || t.kind === 'ship' || t.path.length < 1 || t.appear < 0.5) {
      this.curtain.visible = false;
      return;
    }
    const pts = [...t.path, [t.x, t.y, t.z]], G = this.ground, cp = this.cp, cc = this.cc;
    let n = 0;
    const top = new THREE.Color().copy(t.color).multiplyScalar(0.16 * t.alpha), low = new THREE.Color(0, 0, 0);
    const put = (p, y, c) => {
      cp[n * 3] = p[0];
      cp[n * 3 + 1] = y;
      cp[n * 3 + 2] = p[2];
      cc[n * 3] = c.r;
      cc[n * 3 + 1] = c.g;
      cc[n * 3 + 2] = c.b;
      n++;
    };
    for (let i = 1; i < pts.length && n + 6 <= PATH_MAX * 6; i++) {
      const a = pts[i - 1], b = pts[i], ga = G.ground(a[0], a[2]), gb = G.ground(b[0], b[2]);
      put(a, a[1], top);
      put(a, ga, low);
      put(b, b[1], top);
      put(b, b[1], top);
      put(a, ga, low);
      put(b, gb, low);
    }
    const g = this.curtain.geometry;
    g.setDrawRange(0, n);
    g.attributes.position.needsUpdate = true;
    g.attributes.color.needsUpdate = true;
    this.curtain.visible = n > 0;
  }

  // the names beside the things, where they do not cover each other: the planes first, then the bigger ships
  labels(camera, view, w, h) {
    this.levelsAt(camera, view, w, h);
    const placed = [];
    const cs = this.showConflicts ? this.conflicts.slice(0, 4) : [];
    this.closeEls.forEach((el, i) => {
      const c = cs[i];
      let on = false;
      if (c && c.mid) {
        const v = this.v.set(c.mid[0], c.mid[1], c.mid[2]).project(camera);
        const x = (v.x + 1) / 2 * w, y = (1 - v.y) / 2 * h;
        on = v.z < 1 && x > 0 && x < w - 60 && y > 20 && y < h - 20;
        if (on) {
          const html = `<b>CLOSE</b> ${this.closeWords(c)}`;
          if (el.innerHTML !== html) {
            el.innerHTML = html;
            el.dataset.w = el.offsetWidth || 160;
          }
          const lx = x + 12, ly = y + 6;
          el.style.transform = `translate(${lx.toFixed(1)}px, ${ly.toFixed(1)}px)`;
          placed.push({ x0: lx, y0: ly, x1: lx + Number(el.dataset.w || 160), y1: ly + 14 });
        }
      }
      el.style.opacity = on ? '1' : '0';
    });
    const order = [...this.things].sort((a, b) => rank(b) - rank(a));
    for (const t of order) {
      const v = this.v.set(t.x, t.y ?? 0, t.z).project(camera);
      t.sx = (v.x + 1) / 2 * w;
      t.sy = (1 - v.y) / 2 * h;
      t.on = v.z < 1 && t.sx > -40 && t.sx < w + 40 && t.sy > -20 && t.sy < h + 20 && t.alpha * t.appear > 0.35;
      let show = t.on && (t.kind !== 'ship' || view.dist < 10 || t.len >= 150 || t === this.selected);
      const text = this.labelOf(t);
      if (t.text !== text) {
        t.text = text;
        t.el.innerHTML = text;
        t.w = 0;
      }
      if (show) {
        t.w = t.w || t.el.offsetWidth || 80;
        const x = t.sx + 12, y = t.sy - 16, r = { x0: x, y0: y, x1: x + t.w, y1: y + 15 };
        if (t !== this.selected && placed.some((q) => r.x0 < q.x1 && r.x1 > q.x0 && r.y0 < q.y1 && r.y1 > q.y0)) {
          show = false;
        } else {
          placed.push(r);
          t.el.style.transform = `translate(${x.toFixed(1)}px, ${y.toFixed(1)}px)`;
        }
      }
      t.el.style.opacity = show ? Math.min(1, t.alpha * t.appear).toFixed(2) : '0';
      t.el.classList.toggle('sel', t === this.selected || (!!t.hex && t.hex === this.boardSel));
      t.el.classList.toggle('sos', !!(t.kind !== 'ship' && emergencyOf(t)));
    }
    const s = this.selected;
    if (s && s.on) {
      this.ringEl.style.display = 'block';
      this.ringEl.style.transform = `translate(${(s.sx - 16).toFixed(1)}px, ${(s.sy - 16).toFixed(1)}px)`;
    } else {
      this.ringEl.style.display = 'none';
    }
  }

  // the flight levels' rings, seen only as the camera comes down to the side (under some 30 degrees), each named at the
  // edge of its ring on the screen's right
  levelsAt(camera, view, w, h) {
    const a = this.place ? 1 - smooth(14 * DEG, 32 * DEG, view.pitch) : 0, R = 7, gy = this.home.position.y;
    const mx = this.ground ? this.ground.cx : 0, mz = this.ground ? this.ground.cz : 0;   // round the map's middle
    const rx = Math.cos(view.yaw), rz = -Math.sin(view.yaw);
    for (const l of this.levels) {
      const y = Math.max(shown(l.fl * 100 * FT), gy + 0.02);
      l.line.position.set(mx, y, mz);
      l.line.scale.setScalar(R);
      l.line.material.opacity = 0.22 * a;
      l.line.visible = a > 0.01;
      const v = this.v.set(mx + rx * R, y, mz + rz * R).project(camera);
      const x = (v.x + 1) / 2 * w, sy = (1 - v.y) / 2 * h, on = a > 0.05 && v.z < 1 && x > 0 && x < w - 40 && sy > 10 && sy < h - 10;
      l.el.style.opacity = on ? (0.85 * a).toFixed(2) : '0';
      if (on) {
        l.el.style.transform = `translate(${(x + 6).toFixed(1)}px, ${(sy - 7).toFixed(1)}px)`;
      }
    }
  }

  setUnits(set) {
    this.u = units(set);
    this.levelNames();
  }

  // the winds aloft at the rings (weather.js aloft, 850 .. 200 hPa for FL050 .. FL400), named after each ring's level
  setLevelWinds(aloft) {
    this.levelWinds = aloft;
    this.levelNames();
  }

  levelNames() {
    this.levels.forEach((l, i) => {
      const a = this.levelWinds?.[i];
      l.el.innerHTML = `${this.u.level(l.fl * 100)}${a ? ` <span>${COMPASS[Math.round(a.from / 45) % 8]} ${this.u.windNum(a.kt)} ${this.u.windUnit}</span>` : ''}`;
    });
  }

  labelOf(t) {
    if (t.kind === 'ship') {
      return `<b>${esc(t.name)}</b>`;
    }
    const e = emergencyOf(t);
    return `<b>${esc(t.call)}</b> ${this.u.level(t.alt)}${e ? ` <em>${esc(e.code || 'SOS')}</em>` : ''}`;
  }

  // how close, how far apart in height, how soon: "0.6 NM, 400 FT, IN 45 S"
  closeWords(c) {
    return `${this.u.dist(c.km)}, ${this.u.alt(c.ft)}, ${c.s < 1 ? 'NOW' : `IN ${Math.round(c.s)} S`}`;
  }

  // the thing nearest a tap, within a finger's reach
  pick(x, y) {
    let best = null, bd = 30;
    for (const t of this.things) {
      if (!t.on) {
        continue;
      }
      const d = Math.hypot(t.sx - x, t.sy - y);
      if (d < bd) {
        bd = d;
        best = t;
      }
    }
    return best;
  }

  card(t) {
    const rows = [], plane = [], flight = [], u = this.u;
    let title = t.name, sub = '', links = [], made = '';
    if (t.kind === 'ship') {
      const s = t.info;
      sub = `${shipKind(s.type)}, ${s.flag} FLAG`;
      rows.push(['STATUS', s.nav === 1 ? 'AT ANCHOR' : s.nav === 5 ? 'MOORED' : s.nav === 8 ? 'SAILING' : 'UNDER WAY']);
      if (s.dest) {
        rows.push(['BOUND FOR', s.dest]);
      }
      rows.push(['SPEED', u.boat(t.sog)], ['COURSE', course(t.cog)], ['LENGTH', `${u.metres(s.len)}, ${u.metres(s.beam)} BEAM`], ['DRAUGHT', u.metres(s.draught)]);
      links = SHIP_LINKS;
      made = 'Made up for the demo, so the links stay off. A board\'s real ships open there by their MMSI.';
    } else {
      // a plane: an emergency or a close pass across the top, then two columns, what the plane is (its call sign,
      // airline, type, registration, address, squawk) and how it flies
      title = t.call;
      sub = KINDS[t.class].name;
      const e = emergencyOf(t);
      if (e) {
        rows.push(['SQUAWK', `${e.code} ${e.word}`.trim(), 'sos']);
      }
      if (t.conflict && this.showConflicts) {
        const c = t.conflict, other = c.a === t ? c.b : c.a;
        rows.push(['CLOSE TO', `${other.call}: ${this.closeWords(c)}`, 'close']);
      }
      plane.push(['CALL SIGN', t.call]);
      const airline = airlineOf(t.call);
      if (airline) {
        plane.push(['AIRLINE', airline]);
      }
      plane.push(['TYPE', t.type]);
      if (t.reg) {
        plane.push(['REGISTRATION', t.reg]);
      }
      if (t.hex) {
        plane.push(['ICAO ADDRESS', t.hex.toUpperCase()]);
      }
      if (!e) {
        plane.push(['SQUAWK', t.squawk]);
      }
      flight.push(['ALTITUDE', t.ground ? 'ON THE GROUND' : u.alt(t.alt)], ['SPEED', u.speed(t.gs)], ['HEADING', course(t.track)]);
      if (Math.abs(t.vs) > 100) {
        flight.push([t.vs > 0 ? 'CLIMBING' : 'DESCENDING', u.rate(Math.abs(t.vs))]);
      }
      links = PLANE_LINKS;
      made = 'Made up for the demo, so the links stay off. A board\'s real planes open there by their ICAO address and call sign.';
    }
    (t.kind === 'ship' ? rows : flight).push(['FROM HOME', u.dist(Math.hypot(t.x, t.z) / this.ground.perKm)]);
    const sample = t.kind === 'ship' ? { mmsi: 'MMSI', name: t.name } : { hex: 'icao', call: t.call };
    const a = links.map(([name, url]) => (t.made
      ? `<a class="off" title="${esc(url(sample))}">${name}</a>`
      : `<a href="${esc(url(t))}" target="_blank" rel="noopener noreferrer">${name}</a>`)).join('');
    const dl = (list) => `<dl>${list.map(([k, v, c]) => `<dt class="${c ?? ''}">${k}</dt><dd class="${c ?? ''}">${esc(v)}</dd>`).join('')}</dl>`;
    const cols = plane.length ? `<div class="cols"><section><div class="col">PLANE</div>${dl(plane)}</section>
      <section><div class="col">FLIGHT</div>${dl(flight)}</section></div>` : '';
    // its top and the rest: a plane's instruments go between the two (main.js fillCard)
    return {
      head: `<button class="x" type="button" aria-label="Close">X</button>
      <h3>${esc(title)}</h3><div class="sub">${esc(sub)}</div>`,
      body: `${rows.length ? dl(rows) : ''}${cols}
      <div class="find">LOOK IT UP</div><div class="links">${a}</div>
      ${t.made ? `<p class="made">${made}</p>` : ''}`,
    };
  }
}

function rank(t) {
  if (t.kind !== 'ship' && emergencyOf(t)) {
    return 9000;
  }
  if (t.kind === 'plane') {
    return 3000 + t.alt / 100;
  }
  if (t.kind === 'heli') {
    return 2000;
  }
  return t.len;
}

function smooth(a, b, x) {
  const u = Math.max(0, Math.min(1, (x - a) / (b - a)));
  return u * u * (3 - 2 * u);
}

function setOpacity(m, a) {
  m.material.opacity = a;
  m.visible = a > 0.005;
}
