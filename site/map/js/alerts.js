// What the sky says is wrong, and what may go wrong: an emergency a plane declares (its transponder code, or ADS-B's
// own emergency field when a board sends it), and two that will pass close if they fly on as they fly now.
//
// The close passes are a guess from straight lines: where each is, its track, its speed and its climb, the point of
// their closest approach within the next two minutes. It is not what a controller or a TCAS sees, and no one should fly
// by it: it shows a person why two dots on the map are worth a look. Helicopters with each other are left out: they
// work close by sight, and their circles are not straight lines.
import * as THREE from 'three';

export const EMERG = '#ff3b3b';                          // red: kept for this alone
export const CLOSE = '#ffe14a';                          // yellow, as a TCAS's traffic advisory

const KT = 1.852 / 3600;                                 // knots in km a second
const DEG = Math.PI / 180;
export const LOOK = 120;                                 // s ahead
export const NEAR_KM = 1.5 * 1.852;                      // closer than 1.5 NM ...
export const NEAR_FT = 800;                              // ... and less than 800 ft apart in height (1000 is the rule)

// the codes a pilot sets for trouble, the same the world over
const SQUAWKS = { 7500: 'UNLAWFUL INTERFERENCE', 7600: 'RADIO FAILURE', 7700: 'EMERGENCY' };
// ADS-B's emergency field, as adsb.lol gives it
const FIELD = { general: 'EMERGENCY', lifeguard: 'MEDICAL', minfuel: 'MINIMUM FUEL', nordo: 'RADIO FAILURE', unlawful: 'UNLAWFUL INTERFERENCE', downed: 'DOWNED' };

// { code, word } when it says it is in trouble, else null
export function emergencyOf(t) {
  if (SQUAWKS[t.squawk]) {
    return { code: t.squawk, word: SQUAWKS[t.squawk] };
  }
  if (FIELD[t.emergency]) {
    return { code: t.squawk ?? '', word: FIELD[t.emergency] };
  }
  return null;
}

// a code a plane flies with: 1200 (America) or 7000 (Europe) for one under visual rules, else one the controller gave
export function squawkFor(rnd, visual, europe) {
  if (visual) {
    return europe ? '7000' : '1200';
  }
  for (;;) {
    const s = `${1 + Math.floor(rnd() * 6)}${Math.floor(rnd() * 8)}${Math.floor(rnd() * 8)}${Math.floor(rnd() * 8)}`;
    if (!SQUAWKS[s] && s !== '1200' && s !== '7000') {
      return s;
    }
  }
}

// k: the map's units a km (map.js perKm; 1 at zoom 13)
function velocity(t, k = 1) {
  const v = t.gs * KT * k;
  return [Math.sin(t.track * DEG) * v, -Math.cos(t.track * DEG) * v];
}
function altAt(t, s) {
  return Math.max(0, Math.min(45000, t.alt + t.vs / 60 * s));
}

// their closest approach in the next LOOK seconds: when (s), how far apart (km across, ft up), and where each is then
export function closest(a, b, k = 1) {
  const va = velocity(a, k), vb = velocity(b, k);
  const px = b.x - a.x, pz = b.z - a.z, vx = vb[0] - va[0], vz = vb[1] - va[1];
  const vv = vx * vx + vz * vz;
  const s = vv > 1e-9 ? Math.max(0, Math.min(LOOK, -(px * vx + pz * vz) / vv)) : 0;
  return {
    s,
    km: Math.hypot(px + vx * s, pz + vz * s) / k,
    ft: Math.abs(altAt(b, s) - altAt(a, s)),
    pa: [a.x + va[0] * s, altAt(a, s), a.z + va[1] * s],
    pb: [b.x + vb[0] * s, altAt(b, s), b.z + vb[1] * s],
  };
}

// every pair that will pass close; seen(t) says which are on the map enough to count
export function conflictsOf(things, seen, k = 1) {
  const air = things.filter((t) => t.kind !== 'ship' && !t.ground && !t.noAlt && seen(t));   // in the air, its height known
  const out = [];
  for (let i = 0; i < air.length; i++) {
    for (let j = i + 1; j < air.length; j++) {
      const a = air[i], b = air[j];
      if (a.kind === 'heli' && b.kind === 'heli') {
        continue;
      }
      const c = closest(a, b, k);
      if (c.km < NEAR_KM && c.ft < NEAR_FT) {
        out.push({ a, b, ...c });
      }
    }
  }
  return out.sort((p, q) => p.s - q.s);
}

// ------------------------------------------------------------------ the made-up sky's own drama
// so the page shows what it does: now and then a plane squawks 7700 and turns for home, now and then one is sent to
// pass another close. a board's real planes need none of it
export class Drama {
  constructor() {
    this.sosAt = null;
    this.pairAt = null;
  }

  reset() {
    this.sosAt = null;
    this.pairAt = null;
  }

  step(sky, time) {
    if (!sky.revealDone || !sky.place) {
      return;
    }
    this.sosAt ??= time + 14;
    this.pairAt ??= time + 4;
    const planes = sky.things.filter((t) => t.kind === 'plane');
    const inTrouble = planes.find((t) => t.staged);
    if (!inTrouble && this.sosAt === Infinity) {
      this.sosAt = time + 150;                           // the last one has flown off: another in a while
    }
    if (time > this.sosAt && !inTrouble) {
      const t = planes.find((p) => p.alpha > 0.6 && Math.hypot(p.x, p.z) < 9 && p.alt > 6000 && !p.conflict);
      if (t) {
        t.squawk = '7700';
        t.staged = true;
        t.divert = true;                                 // it turns for home's airport and comes down
        t.vs = -3500;                                    // down to where it can breathe and land
        t.gs = Math.min(t.gs, 320);
        sky.paint(t);
        this.sosAt = Infinity;
      } else {
        this.sosAt = time + 3;
      }
    }
    if (time > this.pairAt) {                            // one far out at the edge, faint, will do as well as a new one
      const B = planes.find((p) => !p.staged && p.alpha < 0.08);
      if (B && this.sendClose(sky, B)) {
        this.pairAt = time + 100;
      }
    }
    this.now = time;
  }

  // a plane has just come in at the map's edge, unseen yet (things.js launch): when a close pass is due, it is the one
  // sent to make it
  launched(sky, B) {
    if (this.pairAt !== null && this.now > this.pairAt && this.sendClose(sky, B)) {
      this.pairAt = this.now + 100;
    }
  }

  // one plane (A) flies on; B, unseen past the map's edge, is sent from just beyond it to pass 1 km (0.5 NM) from A and
  // 400 ft above or below, a minute from now, crossing at 60..120 degrees, at an airliner's speed
  sendClose(sky, B) {
    const R = sky.ground.edge * 0.98 + 1.6;
    for (const T of [60, 45, 80]) {
      const As = sky.things.filter((p) => p.kind === 'plane' && p !== B && !p.staged && p.alt > 3000 && p.alt < 40000 && Math.hypot(...where(p, T)) < 6.5);
      for (const A of As) {                              // then, near home: where it is seen
        const [px, pz] = where(A, T), va = velocity(A);
        const off = Math.random() < 0.5 ? -1 : 1;
        const start = Math.floor(Math.random() * 24);
        for (let k = 0; k < 24; k++) {
          const a = ((start + k) % 24) * 15 * DEG, sx = R * Math.sin(a), sz = -R * Math.cos(a);
          // aimed 1 km off A, square to the way they close on each other: that is how far apart they pass
          let ax = px, az = pz;
          for (let it = 0; it < 3; it++) {
            const rx = (ax - sx) / T - va[0], rz = (az - sz) / T - va[1], rl = Math.hypot(rx, rz) || 1;
            ax = px - rz / rl * off;
            az = pz + rx / rl * off;
          }
          const gs = Math.hypot(ax - sx, az - sz) / T / KT;
          const track = Math.atan2(ax - sx, -(az - sz)) / DEG;
          const cross = Math.abs(((track - A.track) % 360 + 540) % 360 - 180);
          if (gs > 250 && gs < 520 && cross > 60 && cross < 120) {
            const alt = Math.round((altAt(A, T) + (Math.random() < 0.5 ? -400 : 400)) / 100) * 100;
            sky.sendAt(B, sx, sz, track, gs, alt);
            return true;
          }
        }
      }
    }
    return false;
  }
}

function where(t, s) {
  const v = velocity(t);
  return [t.x + v[0] * s, t.z + v[1] * s];
}

export const emergColor = new THREE.Color(EMERG);
export const closeColor = new THREE.Color(CLOSE);
