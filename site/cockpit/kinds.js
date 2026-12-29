// Each kind of control: what of it is cut into the plate, what stands on it, how it moves, what a hand does with it.
// Millimetres from its own middle, y down as on the plate's drawing; what stands on the plate has y up, as three.js has.
import * as THREE from '../map/vendor/three/three.module.min.js';
import { CAP, wide } from './engrave.js';
import * as kit from './kit.js';
import * as faces from './faces.js';

const { RAD, mat, at, group, mesh } = kit;
const THROW = 22 * RAD;             // a switch's lever from the middle to either side
const LID = 95 * RAD;               // how far a red cover opens
const within = (v, a, b) => Math.max(a, Math.min(b, v));
// a detent holds: near it the hand moves the thing less, half way over it jumps
const held = (v, step) => {
  const n = Math.round(v / step);
  const d = v / step - n;
  return (n + Math.sign(d) * 0.5 * Math.pow(Math.abs(d) * 2, 1.9)) * step;
};
const turnOf = (a, b) => ((((b - a) % 360) + 540) % 360) - 180;   // the short way round, degrees
const NAMES = { '#ff4a36': 'red', '#ffa726': 'amber', '#ffd23a': 'yellow', '#35e35a': 'green', '#4a90ff': 'blue', '#37d6e6': 'cyan', '#e6efff': 'white' };
const CELL = 4.1;                   // a flap board's letter, mm
const HOLD = 700;                   // ms a key of the board's own is held to mean its other thing, as the board counts it
const CLICK = 24;                   // degrees from one click of the dial to the next
const onOff = (w) => w.length === 2 && w[1] === 'OFF';
// a lamp's jewel as bright as b, 0 to 1
const shine = (jewel, b, night) => {
  const { glass, spill, halo } = jewel.userData;
  glass.emissiveIntensity = b * (2.5 - night * 0.9);
  spill.material.opacity = b * (0.06 + 0.24 * night);
  halo.material.opacity = b * (0.17 + 0.17 * night);
};

// a small lamp beside a word, as bright as b
const beadLit = (d, b, night) => {
  d.glass.emissiveIntensity = b * 2;
  d.halo.material.opacity = b * (0.35 + 0.3 * night);
  d.spill.material.opacity = b * (0.08 + 0.25 * night);
};

// a hand that turns something round 0, 0: told how far it has gone, degrees, from where it took it
function turning(me, dx, dy, z, go, done) {
  let was = Math.atan2(dx, -dy);
  let gone = 0;
  let turned = false;
  return {
    move(p) {
      const [x, y] = p(z);
      if (Math.hypot(x, y) < 1.5) {
        return;                                        // over the middle a hand has no angle
      }
      const now = Math.atan2(x, -y);
      gone += Math.atan2(Math.sin(now - was), Math.cos(now - was)) / RAD;
      was = now;
      turned ||= Math.abs(gone) > 4;
      if (turned) {
        go(gone);
      }
    },
    up: () => done(turned),
  };
}

// a hand on a knob with steps: it turns, a click on a figure goes there, a click on a side is a step to that side
function knobHand(me, dx, dy, z, r, far, deg, count, step, put, spring) {
  const now = () => put.at();
  if (Math.hypot(dx, dy) > r + 1.5) {
    const a = Math.atan2(dx, -dy) / RAD;
    let best = 0;
    for (let i = 1; i < count; i++) {
      if (Math.abs(turnOf(deg(i), a)) < Math.abs(turnOf(deg(best), a))) {
        best = i;
      }
    }
    if (Math.abs(turnOf(deg(best), a)) < step * 0.55) {
      put(best);
    }
    return null;
  }
  const from = deg(now());
  return turning(me, dx, dy, z, (gone) => {
    const v = within(from + gone, deg(0), deg(count - 1));
    put(Math.round((v - deg(0)) / step));
    spring.aim = held(v - deg(0), step) + deg(0);
  }, (turned) => {
    if (turned) {
      spring.aim = deg(now());
    } else {
      put(within(now() + (dx >= 0 ? 1 : -1), 0, count - 1));
    }
  });
}

// where a button's cap goes while a finger is on it
function pressing(me, spring, deep, up = 'button-out') {
  const from = performance.now();
  spring.aim = deep;
  me.sound('button-in');
  return {
    up() {
      setTimeout(() => {
        spring.aim = 0;
        me.sound(up);
        me.wake();
      }, Math.max(0, 90 - (performance.now() - from)));
    },
  };
}

export const KINDS = {
  title: {
    cut(c, e) {
      const m = c.at ?? (c.x0 + c.x1) / 2;             // at, to: the words stand at the left, and something up to there after them
      const half = wide(c.text, CAP.title) / 2 + 2.2;
      e.word(c.text, m, c.y, CAP.title);
      if (m - half > c.x0 + 1) {
        e.line(0.42, c.x0, c.y + 3.2, c.x0, c.y, m - half, c.y);
        e.line(0.42, c.to ?? m + half, c.y, c.x1, c.y, c.x1, c.y + 3.2);
      }
    },
  },

  toggle: {
    box: (c) => [-20, -24, c.lamps ? 32 : 22, 30],
    hit: (c) => [-11, -28, c.lamps ? 28 : 11, 20],
    // with a lamp before each of its three words: where the lamps are
    beads(c) {
      const x = 2.6 - (wide(c.words[0], CAP.word) + 7) / 2;
      return [[x, -16.6], [11.8, 0], [x, 16.6]];
    },
    cut(c, e) {
      const w = c.words;
      e.word(c.name, 0, -24.4, CAP.name);
      if (c.lamps) {
        KINDS.toggle.beads(c).forEach(([x, y], i) => e.word(w[i], x + 4.4, y, CAP.word, 'left').shade(x, y, 2.6, 4.6, 0.55));
      } else {
        e.word(w[0], 0, -16.6).word(w[w.length - 1], 0, 16.6);
        if (w.length === 3) {
          e.word(w[1], 9.8, 0, CAP.word, 'left');
        }
      }
      e.shade(0, 0, 7.2, 12.6, 0.62);
    },
    make(me) {
      const g = kit.toggleOf();
      g.scale.setScalar(0.86);
      me.g.add(g);
      const n = me.c.words.length;
      const angle = (i) => -THROW + 2 * THROW * i / (n - 1);
      const s = me.spring(angle(me.at), 5200, 92, (v) => { g.userData.lever.rotation.x = v; });
      const colors = onOff(me.c.words) ? ['green', 'red'] : ['white', 'white', 'white'];
      const beads = me.c.lamps ? KINDS.toggle.beads(me.c).map(([x, y]) => {
        const b = at(kit.beadOf(me.c.lamps), x, -y);
        me.g.add(b);
        return { d: b.userData, l: me.lamp() };
      }) : [];
      me.put = (i) => { me.at = i; s.aim = angle(i); };
      me.light = (night) => {
        beads.forEach(({ d, l }, i) => { l.aim = i === me.at && !me.dead ? 1 : 0; beadLit(d, l.b, night); });
        const t = (s.x + THROW) / (2 * THROW) * (n - 1);
        const i = within(Math.round(t), 0, n - 1);
        const b = within(1 - Math.abs(t - i) * 3.2, 0, 1);
        kit.lever(g.userData, colors[i], me.dead ? 0 : b, night, -s.x / THROW);
      };
    },
    hand(me, dx, dy) {
      const n = me.c.words.length;
      const row = dy < -6 ? 0 : dy > 6 ? n - 1 : 1;
      const to = n === 2 || row === me.at ? (me.at + 1) % n : row;
      me.set(to, to < me.at ? 'toggle-up' : 'toggle-down');
    },
  },

  rocker: {
    box: () => [-22, -24, 24, 28],
    hit: () => [-10, -23, 10, 16],
    cut(c, e) {
      e.word(c.name, 0, -21.4, CAP.name).shadeBox(0, 0, 19, 31);
      if (onOff(c.words)) {
        e.shade(0, 21.6, 4.6, 7.6, 0.6);
      }
    },
    make(me) {
      const w = me.c.words;
      const g = kit.rockerOf(w[0], w[1], onOff(w) ? 'green' : 'white', onOff(w) ? 'red' : 'white');
      me.g.add(g);
      const angle = (i) => (i ? 1 : -1) * kit.ROCK;
      const s = me.spring(angle(me.at), 5200, 92, (v) => { g.userData.saw.rotation.x = v; });
      me.put = (i) => { me.at = i; s.aim = angle(i); };
      const j = onOff(w) && at(kit.jewelOf('green'), 0, -21.6);   // under it a lamp: ON is seen from afar, as over a breaker
      const l = me.lamp();
      if (j) {
        j.scale.setScalar(0.55);
        me.g.add(j);
        l.b = l.aim = me.at ? 0 : 1;
      }
      me.light = (night) => {
        if (j) {
          l.aim = me.at || me.dead ? 0 : 1;
          shine(j, l.b, night);
        }
        const t = s.x / kit.ROCK;
        g.userData.halves.forEach((h, i) => {
          const b = me.dead ? 0 : within((i ? t : -t) * 2 - 1, 0, 1);
          h.glass.emissiveIntensity = b * (1.25 - 0.35 * night);
          h.glass.color.setScalar(1 - 0.94 * b);       // lit from behind its letters are dark: the paint on them goes with the light
          h.halo.material.opacity = b * (0.07 + 0.2 * night);
        });
      };
    },
    hand(me, dx, dy) {
      const half = dy < 0 ? 0 : 1;
      const to = half === me.at ? 1 - me.at : half;
      me.set(to, to ? 'toggle-down' : 'toggle-up');
    },
  },

  breaker: {
    box: () => [-15, -29, 16, 18],
    hit: () => [-11, -21, 11, 16],
    cut(c, e) {
      e.word(c.name, 0, 12.6).shade(0, 0, 6.6, 10.6, 0.6).shade(0, -15.5, 4.6, 7.6, 0.6);
    },
    make(me) {
      const isIn = (i) => (me.c.words ? 1 - i : i);
      const g = kit.breakerOf();
      const j = at(kit.jewelOf(NAMES[me.c.color] ?? 'green'), 0, 15.5);     // a lamp over it: in is on, and it is seen from afar
      j.scale.setScalar(0.55);
      me.cut = j.userData.glass;
      const l = me.lamp();
      l.b = l.aim = isIn(me.at);
      me.light = (night) => {
        l.aim = isIn(me.at) && !me.dead ? 1 : 0;
        shine(j, l.b, night);
      };
      me.g.add(g, j);
      const white = new THREE.Color('#f2f3f0');
      const dark = new THREE.Color('#0c0d0f');
      const s = me.spring(isIn(me.at) ? 0 : 1, 900, 42, (v) => {
        g.userData.cap.position.z = 5.4 * v;
        g.userData.sleeve.color.copy(dark).lerp(white, within(v * 1.6 - 0.4, 0, 1));
      });
      me.put = (i) => { me.at = i; s.aim = isIn(i) ? 0 : 1; };
    },
    hand(me) {
      me.set(me.at ? 0 : 1, (me.c.words ? !me.at : me.at) ? 'button-out' : 'button-in');
    },
  },

  knob: {
    box: (c) => { const s = c.r / kit.KNOB; return [-c.r - 3, -c.r - 4, c.r + 11 * s + 4, c.r + 16 * s + 4]; },
    hit: (c) => [-c.far - 6, -c.far - 3, c.far + 6, c.far * 0.86],
    cut(c, e) {
      const deg = (i) => (i - (c.steps.length - 1) / 2) * c.step;
      c.steps.forEach((s, i) => {
        const a = deg(i) * RAD;
        e.ray(c.r > 14 ? 0.8 : 0.5, 0, 0, deg(i), c.r + 1.8, c.r + (c.r > 14 ? 6 : 3.4));
        e.word(s, Math.sin(a) * c.far * (s.length > 2 && c.r < 14 ? 1.06 : 1), -Math.cos(a) * c.far, c.cap);
      });
      if (c.name) {
        e.word(c.name, 0, -c.far - 6.6, CAP.name);
      }
      e.shade(0, 0, c.r * 0.95, c.r * 1.45, 0.66);
    },
    make(me) {
      const { c } = me;
      const g = kit.knobOf();
      g.scale.setScalar(c.r / kit.KNOB);
      me.g.add(g);
      me.deg = (i) => (i - (c.steps.length - 1) / 2) * c.step;
      me.s = me.spring(me.deg(me.at), 2600, 66, (v) => { g.userData.turn.rotation.z = -v * RAD; }, 0.02);
      me.put = (i) => { me.at = i; me.s.aim = me.deg(i); };
    },
    hand(me, dx, dy) {
      const put = (i) => me.set(within(i, 0, me.c.steps.length - 1), 'knob');
      put.at = () => me.at;
      return knobHand(me, dx, dy, 14 * me.c.r / kit.KNOB, me.c.r, me.c.far, me.deg, me.c.steps.length, me.c.step, put, me.s);
    },
    wheel: (me, d) => me.set(within(me.at + d, 0, me.c.steps.length - 1), 'knob'),
    drags: true,
  },

  dual: {
    box: () => [-20, -21, 33, 40],
    hit: () => [-39, -37, 39, 36],
    cut(c, e) {
      const step = (list) => 300 / list.length;
      const all = (list, r, cap, r0, r1) => list.forEach((s, i) => {
        const d = (i - (list.length - 1) / 2) * step(list);
        if (r0) {
          e.ray(0.5, 0, 0, d, r0, r1);
        }
        e.word(s, Math.sin(d * RAD) * r, -Math.cos(d * RAD) * r, cap);
      });
      all(c.steps, 36, 3.1, 30.2, 32.6);
      e.arc(0.42, 0, 0, 28.8, -140, 140);
      e.word(c.names[0], 0, -46.4, CAP.fine).word(c.names[1], 0, -42.4, CAP.fine);
      e.shade(0, 0, 16.4, 24, 0.66);
      e.of(`${c.id}.inner`, e.x, e.y);
      all(c.inner, 23.4, CAP.word, 18, 19.8);
    },
    make(me) {
      const { c } = me;
      const g = kit.dualOf();
      me.g.add(g);
      const deg = (list) => (i) => (i - (list.length - 1) / 2) * 300 / list.length;
      me.degOuter = deg(c.steps);
      me.degInner = deg(c.inner);
      me.inner = 4;
      me.sOuter = me.spring(me.degOuter(me.at), 2600, 66, (v) => { g.userData.outer.rotation.z = -v * RAD; }, 0.02);
      me.sInner = me.spring(me.degInner(me.inner), 2600, 66, (v) => { g.userData.inner.rotation.z = -v * RAD; }, 0.02);
      me.put = (i) => { me.at = i; me.sOuter.aim = me.degOuter(i); };
      me.putInner = (i) => { me.inner = i; me.sInner.aim = me.degInner(i); };
      me.toldInner = (i) => { me.putInner(i); me.sound('knob'); me.byInner = true; me.told(); me.byInner = false; };
    },
    hand(me, dx, dy) {
      const r = Math.hypot(dx, dy);
      const { c } = me;
      if (r < 10.6 || (r > 18 && r < 28.8)) {
        const put = (i) => { if (i !== me.inner) { me.toldInner(within(i, 0, c.inner.length - 1)); } };
        put.at = () => me.inner;
        return knobHand(me, dx, dy, 17, 10, 23, me.degInner, c.inner.length, 300 / c.inner.length, put, me.sInner);
      }
      const put = (i) => me.set(within(i, 0, c.steps.length - 1), 'knob');
      put.at = () => me.at;
      return knobHand(me, dx, dy, 5, 17.4, 36, me.degOuter, c.steps.length, 300 / c.steps.length, put, me.sOuter);
    },
    wheel: (me, d, dx, dy) => (Math.hypot(dx, dy) < 10.6 ? me.toldInner(within(me.inner + d, 0, me.c.inner.length - 1)) : me.set(within(me.at + d, 0, me.c.steps.length - 1), 'knob')),
    drags: true,
  },

  hues: {
    box: () => [-34, -34, 34, 30],
    hit: () => [-41, -36, 41, 16],
    cut(c, e) {
      const mid = (c.steps.length - 1) / 2;
      c.steps.forEach((s, i) => {
        const d = (i - mid) * c.step * RAD;
        const [x, y] = [Math.sin(d) * (c.far - 3), -Math.cos(d) * (c.far - 3)];
        if (i === mid) {
          e.word(s, 0, y - 6.4);
        } else {
          e.word(s, x + (i < mid ? -4.6 : 4.6), y, CAP.word, i < mid ? 'right' : 'left');
        }
        e.shade(x, y, 2.6, 4.6, 0.55);
      });
      e.shade(0, 0, c.r * 0.95, c.r * 1.45, 0.66);
    },
    make(me) {
      const { c } = me;
      KINDS.knob.make(me);
      const beads = c.colors.map((color, i) => {
        const b = kit.beadOf(color);
        const d = me.deg(i) * RAD;
        b.position.set(Math.sin(d) * (c.far - 3), Math.cos(d) * (c.far - 3), 0);
        me.g.add(b);
        return { d: b.userData, l: me.lamp() };
      });
      me.light = (night) => beads.forEach(({ d, l }, i) => {
        l.aim = i === me.at ? 1 : 0;
        beadLit(d, l.b, night);
      });
    },
    hand: (me, dx, dy) => KINDS.knob.hand(me, dx, dy),
    wheel: (me, d) => KINDS.knob.wheel(me, d),
    drags: true,
  },

  // the ring itself turns, as a gyrocompass's; a knob beside it does it, or a hand on the glass
  gyro: {
    box: (c) => (c.under ? [-c.r - 3, -c.r - 1, c.r + 6, c.ky - c.y + 22] : [-c.r - 1, -c.r - 1, c.kx - c.x + 20, c.r + 12]),
    hit: (c) => (c.under ? [-c.r, -c.r, c.r, c.ky - c.y + 9] : [-c.r, -c.r, c.kx - c.x + 10, c.r]),
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }, ...(c.under ? [] : [{ x: c.kx - c.x, y: c.ky - 36 - c.y, w: 21, h: 11 }])],
    cut(c, e) {
      const [kx, ky] = [c.kx - c.x, c.ky - c.y];
      e.shade(0, 0, c.r - 0.4, c.r + 6, 0.6).shade(kx, ky, 8.6, 13, 0.6);
      if (c.under) {
        e.word('PRESS: NORTH', kx, ky + 13.6, CAP.fine);
        return;
      }
      e.word('TURN', kx, ky + 14.4).word('PRESS FOR NORTH', kx, ky + 18.6, CAP.fine).word('DEGREES', kx, ky - 26.4, CAP.fine);
      e.shadeBox(kx, ky - 36, 24, 14);
    },
    make(me) {
      const { c } = me;
      const [kx, ky] = [c.kx - c.x, -(c.ky - c.y)];
      const g = kit.caseOf(c.r);
      const { R, deep } = g.userData;
      const t = me.sheet(2 * R, (s) => faces.cardFace(s, true));
      const card = kit.dialOf(R, deep, t);
      const k = kit.smallKnobOf();
      const window_ = kit.windowOf(21, 11);
      const drums = new kit.Drums(3, 21, 11, -0.3);
      const plane = c.star ? kit.lineOf('own star', Array.from({ length: 8 }, (_, i) => { const r = i % 2 ? 2 : i % 4 ? 6 : 9.5; return [Math.sin(i * 45 * RAD) * r, Math.cos(i * 45 * RAD) * r]; }), 'orange', 0.6) : kit.lineOf('own plane', [[0, 8.5], [1.1, 6], [1.3, 2.4], [8, -1.6], [8, -3.2], [1.3, -1.6], [1, -5.6], [3.2, -7.4], [3.2, -8.5], [0, -7.8], [-3.2, -8.5], [-3.2, -7.4], [-1, -5.6], [-1.3, -1.6], [-8, -3.2], [-8, -1.6], [-1.3, 2.4], [-1.1, 6]], 'orange', 0.6);
      if (c.under) {
        window_.visible = drums.mesh.visible = false;
      }
      me.g.add(g, card, at(plane, 0, 0, deep + 1.6), at(kit.lineOf('lubber', [[-2, R * 0.99], [2, R * 0.99], [0, R * 0.84]], 'orange', 0.6), 0, 0, deep + 1.6), at(k, kx, ky), at(window_, kx, ky + 36), at(drums.mesh, kx, ky + 36));
      me.dials.push(card.material);
      me.glass(g.userData.glass, 0, 0);
      me.s = me.spring(me.at * 15, 900, 42, (v) => {
        card.rotation.z = v * RAD;
        k.userData.turn.rotation.z = -v * 1.6 * RAD;
        const deg = ((v % 360) + 360) % 360;
        drums.turn(0, Math.floor(deg / 100 + 0.02));
        drums.turn(1, Math.floor(deg / 10 + 0.02) % 10);
        drums.turn(2, deg % 10);
      }, 0.05);
      me.turns = me.at * 15;
      me.put = (i) => { me.turns += turnOf(me.turns, i * 15); me.at = i; me.s.aim = me.turns; };
    },
    hand(me, dx, dy) {
      const { c } = me;
      const own = Math.hypot(dx, dy) < c.r;            // a hand on the ring takes the ring, so it turns the other way
      const [x, y] = own ? [dx, dy] : [dx - (c.kx - c.x), dy - (c.ky - c.y)];
      if (!own && Math.hypot(x, y) > 11) {
        return null;
      }
      const from = me.at;
      const step = own ? -15 : 24;
      const h = turning(me, x, y, own ? 0 : 10, (gone) => me.set((((from + Math.round(gone / step)) % 24) + 24) % 24, 'knob'), (turned) => {
        if (!turned && !own) {
          me.set(0, 'button-in');
        }
      });
      return { ...h, move: (p) => h.move((z) => { const [px, py] = p(z); return own ? [px, py] : [px - (c.kx - c.x), py - (c.ky - c.y)]; }) };
    },
    wheel: (me, d) => me.set((me.at + d + 24) % 24, 'knob'),
    drags: true,
  },

  key: {
    box: () => [-19, -16, 22, 20],
    hit: () => [-9.5, -12, 9.5, 7],
    cut(c, e) {
      e.word(c.name, 0, -9.4, c.small ? CAP.word : CAP.name).shadeBox(0, 0, 15.6, 11.6);
      if (c.held) {
        e.word(c.held, 0, 9.8, CAP.fine);
      }
    },
    make(me) {
      const g = me.c.shut ? kit.shutOf() : kit.keyOf();
      const d = g.userData;
      me.g.add(g);
      const s = me.spring(0, 1400, 46, (v) => { d.cap.position.z = d.rest - v; });
      const l = me.lamp();
      l.b = l.aim = me.at ? 1 : 0;
      me.push = s;
      me.put = (i) => { me.at = i; };
      // amber and blinking: there is something to see on the panel this key brings
      me.warn = (on) => {
        if (on !== !!me.warned) {
          me.warned = on;
          d.color(on ? 'amber' : 'green');
          l.since = performance.now();
          l.blinks = on ? 1e9 : 0;
          me.dirty = true;
          me.wake();
        }
      };
      me.light = (night) => {
        l.aim = (me.at || me.warned) && !me.dead ? 1 : 0;
        d.glass.emissiveIntensity = l.b * (2.4 - night * 0.9);
        d.spill.material.opacity = l.b * (0.05 + 0.2 * night);
        d.halo.material.opacity = l.b * (0.16 + 0.17 * night);
      };
    },
    hand(me) {
      if (!me.c.held) {
        me.act();
        return pressing(me, me.push, 1.4);
      }
      const p = pressing(me, me.push, 1.4);            // short or long: known when it is let go, or when it has been long enough
      let long = false;
      const t = setTimeout(() => { long = true; me.act('held'); }, HOLD);
      return {
        up() {
          clearTimeout(t);
          p.up();
          if (!long) {
            me.act('pressed');
          }
        },
      };
    },
  },

  slider: {
    box: (c) => [-14, -c.h / 2 - 8, 17, c.h / 2 + (c.lamp ? 18 : 10)],
    hit: (c) => [-8, -c.h / 2 - 2, 17, c.h / 2 + 2],
    cut(c, e) {
      const y = KINDS.slider.y(c);
      c.steps.forEach((s, i) => e.line(0.5, 6.4, y(i), 8.2, y(i)).word(s, 9.6, y(i), CAP.word, 'left'));
      if (c.name) {
        e.word(c.name, 3, -c.h / 2 - 7.2, CAP.name);
      }
      e.shadeBox(0, 0, 10.4, c.h);
      if (c.lamp) {
        e.shade(0, c.h / 2 + 8.5, 4.6, 7.6, 0.6);
      }
    },
    y: (c) => (i) => -c.h / 2 + 7 + (c.h - 14) * i / (c.steps.length - 1),
    make(me) {
      const { c } = me;
      const K = 0.66;
      const g = kit.sliderOf((c.h - 14) / K);
      g.scale.setScalar(K);
      me.g.add(g);
      const y = KINDS.slider.y(c);
      me.s = me.spring(-y(me.at), 2600, 98, (v) => { g.userData.arm.position.y = v / K; });
      me.put = (i) => { me.at = i; me.s.aim = -y(i); };
      if (c.lamp) {                                    // under it a lamp: of two for one thing, the one that counts now
        const j = at(kit.jewelOf(c.lamp), 0, -c.h / 2 - 8.5);
        const l = me.lamp();
        j.scale.setScalar(0.55);
        me.g.add(j);
        me.light = (night) => {
          l.aim = me.counts && !me.dead ? 1 : 0;
          shine(j, l.b, night);
        };
      }
    },
    hand(me, dx, dy) {
      const { c } = me;
      const y = KINDS.slider.y(c);
      const n = c.steps.length;
      const step = (c.h - 14) / (n - 1);
      const from = dy + me.s.x;
      const grab = Math.abs(from) < 5.4 && dx < 7 ? from : 0;   // held where it was taken; beside it, it comes to the finger
      const go = (v) => {
        const d = within(v - grab, y(0), y(n - 1)) - y(0);
        const to = Math.round(d / step);
        me.set(to, 'slide');
        me.s.aim = -(me.at === to ? y(0) + held(d, step) : y(me.at));   // it stands at its stop, wherever the hand goes
      };
      go(dy);
      return { move: (p) => go(p(6)[1]), up: () => { me.s.aim = -y(me.at); } };
    },
    wheel: (me, d) => me.set(within(me.at - d, 0, me.c.steps.length - 1), 'slide'),
    drags: true,
  },

  push: {
    box: (c) => { const r = c.small ? 6 : 9; return [-r - 4, -r - 4, r + 7, r + 9]; },
    hit: (c) => { const r = c.small ? 6 : 9; return [-r, -r, r, r + 6]; },
    cut(c, e) {
      const r = c.small ? 6 : 9;
      e.word(c.name, 0, r + 5, c.small ? CAP.word : CAP.name).shade(0, 0, r * 0.95, r * 1.5);
    },
    make(me) {
      const g = kit.pushOf();
      g.scale.setScalar((me.c.small ? 6 : 9) / 9);
      me.g.add(g);
      me.push = me.spring(0, 1400, 46, (v) => { g.userData.cap.position.z = -v; });
    },
    hand(me) {
      const h = pressing(me, me.push, 2.6);
      me.act(1);
      return { up: () => { h.up(); me.act(0); } };
    },
  },

  // the switch under the red cover works only while the cover is up; coming down it throws the switch back
  guard: {
    box: () => [-22, -44, 40, 34],
    hit: () => [-12, -30, 12, 20],
    cut(c, e) {
      e.word(c.name, 0, 25, CAP.name).warn(0, 0, 27, 41).shade(0, 0, 9, 13, 0.6);
    },
    make(me) {
      const k = 0.82;
      const t = kit.toggleOf();
      const g = kit.guardOf();
      g.scale.setScalar(k);
      t.scale.setScalar(k);
      me.g.add(g, at(t, 0, 0, 0.8));
      me.up = false;
      me.at = 0;
      me.lever = me.spring(THROW, 5200, 92, (v) => { t.userData.lever.rotation.x = v; });
      me.lid = me.spring(0, 420, 27, (v) => { g.userData.lid.rotation.x = -v; });
      me.lid.stop = (s) => {
        if (s.x < 0 || s.x > LID) {
          s.x = s.x < 0 ? 0 : LID;
          if (!s.landed) {
            s.landed = true;
            me.sound(s.x ? 'cover-stop' : 'cover-shut');
          }
          s.v = Math.abs(s.v) > 1.5 ? -s.v * 0.22 : 0;
        }
        if (!me.up && me.at && s.x < 0.5) {
          me.at = 0;
          me.lever.aim = THROW;
          me.sound('toggle-down');
          me.told();
        }
      };
      me.put = (i) => { me.at = i; me.lever.aim = i ? -THROW : THROW; };
      me.light = (night) => {
        const v = me.lever.x / THROW;
        kit.lever(t.userData, v < 0 ? 'red' : 'green', within(Math.abs(v) * 1.6 - 0.6, 0, 1), night, -v);
      };
      me.cover = (up) => {
        me.up = up;
        me.lid.aim = up ? LID : 0;
        me.lid.landed = false;
        me.sound('cover-lift');
      };
    },
    hand(me, dx, dy) {
      if (!me.up) {
        me.cover(true);
      } else if (dy < -15) {
        me.cover(false);
      } else {
        me.set(me.at ? 0 : 1, me.at ? 'toggle-down' : 'toggle-up');
      }
    },
    danger: true,
  },

  // figures in a window and a ribbed wheel beside them, as an autopilot's height window
  wheels: {
    box: () => [-22, -14, 25, 16],
    hit: () => [-22, -12, 21, 11],
    holes: () => [{ x: -5, y: 0, w: 27, h: 12 }],
    cut(c, e) {
      e.word(c.name, -5, -12.6, CAP.name).word(c.unit, -22.4, 0, CAP.word, 'right').shadeBox(-5, 0, 30, 15).shadeBox(16, 0, 9.4, 19);
    },
    make(me) {
      const drums = new kit.Drums(3, 27, 12, -0.3);
      const w = kit.thumbOf();
      me.g.add(at(kit.windowOf(27, 12), -5, 0), at(drums.mesh, -5, 0), at(w, 16, 0));
      const say = [0, 1, 2].map((d) => me.spring(0, 320, 30, (v) => drums.turn(d, v), 0.004));
      me.roll = me.spring(0, 900, 50, (v) => { w.userData.wheel.rotation.x = -v * 24 * RAD; }, 0.004);
      me.say = (text) => [...text.padStart(3, ' ')].forEach((s, d) => { say[d].aim = kit.signAt(s); });
      me.at = 0;                                       // the level itself, tens of hundreds of feet: 0 is ALL
      me.put = (v) => { me.at = v; me.say(me.words(v)); };
      me.words = (v) => (v ? String(v).padStart(3, '0') : 'ALL');
    },
    hand(me, dx, dy) {
      if (dx < 10) {
        return null;
      }
      let was = dy;
      let turned = false;
      return {
        move(p) {
          const y = p(4)[1];
          while (Math.abs(y - was) > 2.6) {
            const d = y < was ? 1 : -1;
            was -= 2.6 * d;
            turned = true;
            KINDS.wheels.wheel(me, d);
          }
        },
        up() {
          if (!turned) {
            KINDS.wheels.wheel(me, dy < 0 ? 1 : -1);
          }
        },
      };
    },
    wheel(me, d) {
      me.roll.aim += d;
      me.sound('knob');
      me.act(d);
    },
    drags: true,
  },

  units: {
    box: (c) => [-9, -9, c.out ? 9 : 18, 11],
    hit: (c) => [-6.5, -5, c.out ? 6.5 : 15, 5],
    holes: () => [{ x: 0, y: 0, w: 10, h: 7 }],
    cut(c, e) {
      e.shadeBox(0, 0, 13, 10);
      if (!c.out) {
        e.shadeBox(11.4, 0, 5.8, 11.8);
      }
    },
    make(me) {
      const drums = new kit.Drums(2, 10, 7, -0.3);
      me.g.add(kit.windowOf(10, 7), drums.mesh);
      const w = me.c.out ? null : at(kit.thumbOf(), 11.4, 0);
      if (w) {
        w.scale.setScalar(0.62);
        me.g.add(w);
      }
      const sign = (d) => kit.signAt(me.c.words[me.at][d]);
      const say = [0, 1].map((d) => me.spring(sign(d), 160, 21, (v) => drums.turn(d, v), 0.004));
      const roll = me.spring(0, 900, 50, (v) => { if (w) { w.userData.wheel.rotation.x = -v * 24 * RAD; } }, 0.004);
      me.put = (i) => {
        roll.aim += 1;
        me.at = i;
        say.forEach((s, d) => { s.aim = sign(d); });
      };
    },
    hand: (me) => me.set((me.at + 1) % me.c.words.length, 'knob'),
    wheel: (me, d) => me.set((me.at + d + me.c.words.length) % me.c.words.length, 'knob'),
  },

  gauge: {
    box: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    hit: (c) => [-c.r, -c.r, c.r, c.r],
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }],
    cut(c, e) {
      e.shade(0, 0, c.r - 0.4, c.r + 6, 0.6);
    },
    make(me) {
      const { c } = me;
      const g = kit.caseOf(c.r);
      const { R, deep } = g.userData;
      let says = [c.marks, c.name, c.unit];
      const paint = (s) => faces.gaugeFace(s, c, ...says, R);
      const t = me.sheet(2 * R, paint);
      const dial = kit.dialOf(R, deep, t);
      me.marks = c.marks;
      me.face = (...all) => { says = all; me.marks = all[0]; paint(t); me.dirty = true; };
      me.dials.push(dial.material);
      const main = at(kit.handOf(c.full ? 'short' : 'needle', R), 0, 0, deep + 2.3);
      me.g.add(g, dial, main, at(kit.hubOf(R), 0, 0, deep + 2));
      me.glass(g.userData.glass, 0, 0);
      const hand = (h, v, small) => me.spring(faces.sweep(v, c.full), 46, 8.4, (d) => { h.rotation.z = -d * RAD; }, small ?? 0.03);
      const s = { v: hand(main, c.at) };
      if (c.second !== undefined) {
        const h = at(kit.handOf(c.full ? 'long' : 'thin', R), 0, 0, deep + 1.5);
        me.g.add(h);
        s.second = hand(h, c.second);
      }
      if (c.bug !== undefined) {
        const h = at(kit.bugOf(R), 0, 0, deep + 0.6);
        me.g.add(h);
        s.bug = hand(h, c.bug);
      }
      // what it shows: v, second, bug, each 0 to 1 along the scale
      me.show = (o) => {
        for (const [k, v] of Object.entries(o)) {
          if (v !== undefined && s[k]) {
            const d = faces.sweep(v, c.full);
            s[k].aim = c.full ? s[k].aim + turnOf(s[k].aim, d) : d;
          }
        }
      };
      me.read = (o) => me.show(Object.fromEntries(Object.entries(o).map(([k, v]) => [k, v === undefined ? v : faces.amongst(me.marks, v)])));
    },
  },

  rose: {
    box: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    hit: (c) => [-c.r, -c.r, c.r, c.r],
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }],
    cut: (c, e) => KINDS.gauge.cut(c, e),
    make(me) {
      const { c } = me;
      const g = kit.caseOf(c.r);
      const { R, deep } = g.userData;
      const t = me.sheet(2 * R, faces.roseFace);
      const dial = kit.dialOf(R, deep, t);
      me.dials.push(dial.material);
      const arrow = at(kit.stamp(`wind ${R}`, () => {
        const y = (v) => kit.seenAt(v) * R;
        const s = (pts) => mesh(new THREE.ExtrudeGeometry(new THREE.Shape(pts.map(([x, v]) => new THREE.Vector2(x, v))), { depth: 0.3, bevelEnabled: true, bevelThickness: 0.12, bevelSize: 0.1, bevelSegments: 1 }), mat.hand);
        return group(s([[-0.7, y(0.36)], [0.7, y(0.36)], [0.7, y(0.66)], [2.1, y(0.84)], [0, y(0.76)], [-2.1, y(0.84)], [-0.7, y(0.66)]]), s([[0.7, -y(0.36)], [-0.7, -y(0.36)], [-0.7, -y(0.62)], [-2.2, -y(0.62)], [0, -y(0.88)], [2.2, -y(0.62)], [0.7, -y(0.62)]]));
      }), 0, 0, deep + 2);
      const gust = at(kit.bugOf(R), 0, 0, deep + 0.6);
      const drums = new kit.Drums(2, R * 0.46, R * 0.32, deep + 1.4);
      const rim = at(kit.stamp(`wind window ${R}`, () => group(kit.mesh(new THREE.RingGeometry(R * 0.29, R * 0.36, 40), mat.dark, false))), 0, 0, deep + 1);
      me.g.add(g, dial, arrow, gust, drums.mesh, rim);
      me.glass(g.userData.glass, 0, 0);
      const turn = me.spring(c.from, 40, 7, (v) => { arrow.rotation.z = -v * RAD; }, 0.05);
      const far = me.spring(c.from, 40, 9, (v) => { gust.rotation.z = -v * RAD; }, 0.05);
      const f = [0, 1].map((d) => me.spring(kit.signAt(c.speed[d]), 200, 26, (v) => drums.turn(d, v), 0.004));
      me.show = ({ from, speed, gusts }) => {
        turn.aim += turnOf(turn.aim, from);
        far.aim += turnOf(far.aim, from + (gusts ? 18 : 0));
        [...String(Math.round(speed)).padStart(2, ' ').slice(-2)].forEach((s, d) => { f[d].aim = kit.signAt(s); });
        if (gust.visible !== gusts) {
          gust.visible = gusts;
          me.dirty = true;
        }
      };
    },
  },

  // a glass tube with something bright in it, its zones in colours beside it
  strip: {
    box: (c) => [-9, -c.h / 2 - 2, 11, c.h / 2 + 6],
    hit: (c) => [-7, -c.h / 2, 7, c.h / 2 + 8],
    cut(c, e) {
      if (c.name) {
        e.word(c.name, 0, c.h / 2 + 5.6);
      }
      e.shadeBox(0, 0, 7.4, c.h);
      c.marks.forEach((m, i) => {
        const y = (c.h - 4) * (0.5 - i / (c.marks.length - 1));
        e.line(0.5, 5, y, 6.8, y).word(m, 8.2, y, CAP.word, 'left');
      });
    },
    make(me) {
      const { c } = me;
      const H = c.h - 4;
      const g = kit.stamp(`tube ${c.h}`, () => group(mesh(kit.slabOf(7.4, c.h, 1.4, 1.2), mat.black), at(mesh(kit.box(3.4, H, 0.1), mat.pit, false), 0.9, 0, 1.75)));
      me.g.add(g);
      const zones = [];
      let from = 0;
      for (const [color, to] of c.zones) {
        const z = mesh(kit.box(1.1, H * (to - from) - 0.4, 0.2), new THREE.MeshStandardMaterial({ color, roughness: 0.5, emissive: color, emissiveIntensity: 0 }), false);
        z.position.set(-2.3, -H / 2 + H * (from + to) / 2, 1.75);
        me.g.add(z);
        zones.push(z.material);
        from = to;
      }
      const m = new THREE.MeshPhysicalMaterial({ color: '#0a1420', roughness: 0.2, clearcoat: 1, emissive: '#fff', emissiveIntensity: 1.1 });
      const rod = mesh(new THREE.CylinderGeometry(1.35, 1.35, 1, 16).translate(0, 0.5, 0), m, false);
      rod.position.set(0.9, -H / 2, 1.8);
      const glass = mesh(new THREE.CylinderGeometry(1.75, 1.75, H, 20), new THREE.MeshPhysicalMaterial({ color: '#ffffff', transparent: true, opacity: 0.10, roughness: 0.04, clearcoat: 1, depthWrite: false }), false);
      glass.position.set(0.9, 0, 1.8);
      glass.renderOrder = 4;
      me.g.add(rod, glass);
      const s = me.spring(c.at, 60, 12, (v) => {
        rod.scale.y = Math.max(0.02, within(v, 0, 1)) * H;
        const z = c.zones.find(([, to]) => v <= to) ?? c.zones[c.zones.length - 1];
        m.emissive.set(z[0]);
      }, 0.001);
      me.light = (night) => zones.forEach((z) => { z.emissiveIntensity = 0.55 * night; });
      me.show = ({ v }) => { s.aim = within(v, 0, 1); };
    },
  },

  clock: {
    box: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    hit: (c) => [-c.r, -c.r, c.r, c.r],
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }],
    cut: (c, e) => KINDS.gauge.cut(c, e),
    make(me) {
      const g = kit.caseOf(me.c.r);
      const { R, deep } = g.userData;
      const t = me.sheet(2 * R, faces.clockFace);
      const dial = kit.dialOf(R, deep, t);
      me.dials.push(dial.material);
      const [h, m, s] = [at(kit.handOf('short', R), 0, 0, deep + 0.9), at(kit.handOf('long', R), 0, 0, deep + 1.7), at(kit.handOf('tick', R), 0, 0, deep + 2.4)];
      me.g.add(g, dial, h, m, s, at(kit.hubOf(R * 0.7), 0, 0, deep + 2));
      me.glass(g.userData.glass, 0, 0);
      const tick = me.spring(0, 2200, 60, (v) => { s.rotation.z = -v * RAD; }, 0.05);
      me.show = (now) => {
        const sec = Math.floor(now / 1000) % 86400;
        h.rotation.z = -(sec / 120) * RAD;
        m.rotation.z = -(sec / 10) * RAD;
        tick.aim += turnOf(tick.aim, (sec % 60) * 6);
      };
    },
  },

  flag: {
    box: () => [-11, -7, 12, 9],
    hit: () => [-10, -6, 10, 13],
    holes: () => [{ x: 0, y: 0, w: 17, h: 9 }],
    cut(c, e) {
      e.word(c.name, 0, 10.4).shadeBox(0, 0, 20, 12);
    },
    make(me) {
      const t = kit.picture('stripes', 128, 128, (g, w) => {
        g.fillStyle = '#17191c';
        g.fillRect(0, 0, w, w);
        g.fillStyle = '#ffd23a';
        for (let i = -w; i < 2 * w; i += w / 4) {
          g.beginPath();
          g.moveTo(i, w);
          g.lineTo(i + w / 8, w);
          g.lineTo(i + w / 8 + w / 2, 0);
          g.lineTo(i + w / 2, 0);
          g.fill();
        }
      });
      const m = new THREE.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: '#fff', emissiveIntensity: 0, roughness: 0.6 });
      me.dials.push(m);
      const shutter = mesh(new THREE.PlaneGeometry(18, 10), m, false);
      me.g.add(at(kit.windowOf(17, 9), 0, 0), at(mesh(new THREE.PlaneGeometry(19, 11), mat.pit, false), 0, 0, -3.6), shutter);
      const s = me.spring(me.c.at, 340, 26, (v) => { shutter.position.set(0, 10.5 * (1 - v), -2); shutter.visible = v > 0.03; }, 0.002);
      me.show = ({ v }) => { s.aim = v; };
    },
  },

  // a real ball, sunk in its case
  horizon: {
    box: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    hit: (c) => [-c.r, -c.r, c.r, c.r],
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }],
    cut: (c, e) => KINDS.gauge.cut(c, e),
    make(me) {
      const g = kit.caseOf(me.c.r);
      const { R, deep } = g.userData;
      const B = R * 1.04;
      const FLAT = 0.3;
      const front = deep + 3.4;                        // the ball's nearest point
      const t = me.sheet(B * faces.BALL * RAD, faces.ballFace);
      const m = kit.crisp(new THREE.MeshStandardMaterial({ map: t, emissiveMap: t, emissive: '#fff', emissiveIntensity: 0, roughness: 0.5 }));
      const a = faces.BALL * RAD;
      const ball = mesh(new THREE.SphereGeometry(B, 40, 40, Math.PI * 1.5 - a / 2, a, Math.PI / 2 - a / 2, a).rotateY(Math.PI), m, false);
      const roll = new THREE.Group();
      roll.add(ball);
      roll.scale.z = FLAT;
      roll.position.z = front - B * FLAT;
      const u = me.sheet(2 * R, faces.bankFace);
      const ring = new THREE.Mesh(new THREE.RingGeometry(R * 0.86, R, 80), new THREE.MeshStandardMaterial({ map: u, emissiveMap: u, emissive: '#fff', emissiveIntensity: 0, roughness: 0.7 }));
      ring.receiveShadow = true;
      ring.position.z = front - 0.6;
      const pointer = new THREE.Group();
      pointer.add(kit.lineOf(`bank ${R}`, [[0, R * 0.86], [2, R * 0.76], [-2, R * 0.76]], 'orange', 0.4));
      pointer.position.z = front + 0.1;
      const wings = at(kit.lineOf('wings', [[-17, 0.8], [-6.4, 0.8], [-3.6, -2.4], [-2.4, -1.4], [-5.4, 2.2], [-5.6, 2.2], [-17, 2.2]].map(([x, y]) => [x, y - 0.8]), 'orange', 0.8), 0, 0, front + 0.5);
      const right = at(kit.lineOf('wings right', [[17, 0.8], [6.4, 0.8], [3.6, -2.4], [2.4, -1.4], [5.4, 2.2], [5.6, 2.2], [17, 2.2]].reverse().map(([x, y]) => [x, y - 0.8]), 'orange', 0.8), 0, 0, front + 0.5);
      const dot = at(kit.lineOf('dot', Array.from({ length: 16 }, (_, i) => [Math.cos(i * Math.PI / 8) * 1.1, Math.sin(i * Math.PI / 8) * 1.1]), 'orange', 0.8), 0, 0, front + 0.5);
      me.g.add(g, roll, ring, pointer, wings, right, dot);
      me.dials.push(m, ring.material);
      me.glass(g.userData.glass, 0, 0);
      const p = me.spring(0, 30, 9, (v) => { ball.rotation.x = v * RAD; }, 0.02);
      const b = me.spring(0, 30, 9, (v) => { roll.rotation.z = pointer.rotation.z = v * RAD; }, 0.02);
      me.show = ({ pitch, bank }) => { p.aim = pitch; b.aim = bank; };
    },
  },

  heading: {
    box: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    hit: (c) => [-c.r, -c.r, c.r, c.r],
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }],
    cut: (c, e) => KINDS.gauge.cut(c, e),
    make(me) {
      const g = kit.caseOf(me.c.r);
      const { R, deep } = g.userData;
      const t = me.sheet(2 * R, (s) => faces.cardFace(s, false));
      const card = kit.dialOf(R, deep, t);
      me.dials.push(card.material);
      const bug = at(kit.bugOf(R), 0, 0, deep + 0.7);
      const plane = at(me.c.ship ? kit.lineOf('heading ship', [[0, 13], [1.7, 10.4], [2.9, 7], [3.5, 2.6], [3.5, -10.6], [2.6, -12.6], [-2.6, -12.6], [-3.5, -10.6], [-3.5, 2.6], [-2.9, 7], [-1.7, 10.4]], 'hand', 0.6) : kit.lineOf('heading plane', [[0, 12], [1.7, 8.6], [1.9, 3.6], [12, -2], [12, -4.4], [1.9, -1.8], [1.4, -8], [4.8, -10.6], [4.8, -12], [0, -10.8], [-4.8, -12], [-4.8, -10.6], [-1.4, -8], [-1.9, -1.8], [-12, -4.4], [-12, -2], [-1.9, 3.6], [-1.7, 8.6]], 'hand', 0.6), 0, 0, deep + 2);
      const top = at(kit.lineOf(`top ${R}`, [[-1.6, R * 0.99], [1.6, R * 0.99], [0, R * 0.86]], 'hand', 0.6), 0, 0, deep + 2);
      me.g.add(g, card, bug, plane, top);
      me.glass(g.userData.glass, 0, 0);
      const h = me.spring(0, 40, 9, (v) => { card.rotation.z = v * RAD; }, 0.03);
      const b = me.spring(0, 40, 9, (v) => { bug.rotation.z = -v * RAD; }, 0.03);
      me.show = ({ v, set }) => { h.aim += turnOf(h.aim, v); b.aim += turnOf(b.aim, set - v); };
    },
  },

  // rows of figures on drums
  drums: {
    box: (c) => { const n = Math.max(...c.rows.map((r) => r[1].length)); const h = 10 * (c.rows.length - 1) + 8; return [-10, -h + 1, -8 + 5 * n + 4, h]; },
    hit: (c) => [-28, -10 * (c.rows.length - 1) - 6, 24, 10 * (c.rows.length - 1) + 6],
    holes: (c) => c.rows.map(([, v], i) => ({ x: -9 + 2.5 * v.length, y: 20 * i - 10 * (c.rows.length - 1), w: 5 * v.length, h: 8.6 })),
    cut(c, e) {
      c.rows.forEach(([name, v, unit], i) => {
        const y = 20 * i - 10 * (c.rows.length - 1);
        e.word(name, -12, y, CAP.word, 'right').shadeBox(-9 + 2.5 * v.length, y, 5 * v.length + 3, 11.6);
        if (unit) {
          e.word(unit, -6.4 + 5 * v.length, y, CAP.fine, 'left');
        }
      });
    },
    make(me) {
      me.rows = me.c.rows.map(([, v], i) => {
        const n = v.length;
        const d = new kit.Drums(n, 5 * n, 8.6, -0.3);
        const y = 10 * (me.c.rows.length - 1) - 20 * i;
        me.g.add(at(d.mesh, -9 + 2.5 * n, y), at(kit.windowOf(5 * n, 8.6), -9 + 2.5 * n, y));
        const s = [...v].map((ch, k) => me.spring(kit.signAt(ch), 260, 28, (x) => d.turn(k, x), 0.004));
        return (text) => [...text.padStart(n, '0').slice(-n)].forEach((ch, k) => {
          const to = kit.signAt(ch);
          if (to === 0 && s[k].aim === 9) {            // over the top: 9, and the 0 after it
            s[k].aim = 10;
          } else if (s[k].aim === 10 && to < 10) {
            s[k].x -= 10;
            s[k].aim = to;
          } else {
            s[k].aim = to;
          }
        });
      });
    },
  },

  // the moon as it is now: how much of it is lit, and from which side
  moon: {
    box: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    hit: (c) => [-c.r, -c.r, c.r, c.r],
    holes: (c) => [{ x: 0, y: 0, r: c.r - 3 }],
    cut: (c, e) => KINDS.gauge.cut(c, e),
    make(me) {
      const g = kit.caseOf(me.c.r);
      const { R, deep } = g.userData;
      const t = me.sheet(1.4 * R, (s) => faces.moonFace(s, me.phase ?? 0.3));
      const dial = kit.dialOf(R, deep, t);
      dial.material.emissiveIntensity = 0.5;
      me.g.add(g, dial);
      me.glass(g.userData.glass, 0, 0);
      me.moon = dial.material;
      me.light = (night) => { dial.material.emissiveIntensity = 0.38 + 0.5 * night; };
      me.show = ({ phase }) => {
        const p = Math.round(phase * 200) / 200;       // drawn again a few times a day
        if (p !== me.phase) {
          me.phase = p;
          faces.moonFace(t, p);
          me.dirty = true;
        }
      };
      me.show({ phase: 0.3 });
    },
  },
  // rows of letters that turn over, as the boards in stations did: a word, and what is the matter with it
  flaps: {
    w: (c) => CELL * c.cells.reduce((a, b) => a + b, 0) + 5 * (c.cells.length - 1),
    x: (c) => { let at = -KINDS.flaps.w(c) / 2; return c.cells.map((n) => { const x = at + CELL * n / 2; at += CELL * n + 5; return x; }); },
    y: (c) => (i) => (i - (c.rows - 1) / 2) * 14.4 + 2.6,
    box: (c) => { const w = KINDS.flaps.w(c) / 2 + 3; return [-w, -7.2 * c.rows, w + 1, 7.2 * c.rows + 6]; },
    hit: (c) => { const w = KINDS.flaps.w(c) / 2 + 2; return [-w, -7.2 * c.rows + 2, w, 7.2 * c.rows + 2]; },
    holes: (c) => { const x = KINDS.flaps.x(c); const y = KINDS.flaps.y(c); const n = c.cells.length; return Array.from({ length: n * c.rows }, (_, i) => ({ x: x[i % n], y: y(Math.floor(i / n)), w: CELL * c.cells[i % n], h: 8 })); },
    cut(c, e) {
      const x = KINDS.flaps.x(c);
      const y = KINDS.flaps.y(c);
      c.heads.forEach((s, k) => e.word(s, x[k], y(0) - 9.6));
      for (let i = 0; i < c.rows; i++) {
        c.cells.forEach((n, k) => e.shadeBox(x[k], y(i), CELL * n + 3, 11));
      }
    },
    make(me) {
      const { c } = me;
      const x = KINDS.flaps.x(c);
      const y = KINDS.flaps.y(c);
      me.rows = Array.from({ length: c.rows }, (_, i) => c.cells.map((n, k) => {
        const d = new kit.Drums(n, CELL * n, 8, -0.3);
        me.g.add(at(d.mesh, x[k], -y(i)), at(kit.windowOf(CELL * n, 8), x[k], -y(i)));
        return Array.from({ length: n }, (_, j) => me.spring(kit.signAt(' '), 90 - 5 * j, 17, (v) => d.turn(j, v), 0.004));   // the first letter is there first
      }));
      me.show = ({ list }) => me.rows.forEach((r, i) => r.forEach((cells, k) => cells.forEach((s, j) => { s.aim = kit.signAt((list[i]?.[k] ?? '')[j] ?? ' '); })));
    },
    hand(me) {
      if (!me.c.out) {
        me.sound('knob');
        me.act();
      }
    },
  },

  // one word on drums, its name over it or under it
  letters: {
    box: (c) => { const w = CELL * c.n / 2 + 3; return [-w, -8, w, 10]; },
    hit: (c) => { const w = CELL * c.n / 2 + 2; return [-w, c.under ? -6 : -13, w, c.under ? 13 : 6]; },
    holes: (c) => [{ x: 0, y: 0, w: CELL * c.n, h: 8 }],
    cut: (c, e) => e.word(c.name, c.dx ?? 0, c.under ? 10 : -10).shadeBox(0, 0, CELL * c.n + 3, 11),
    make(me) {
      const { n } = me.c;
      const d = new kit.Drums(n, CELL * n, 8, -0.3);
      me.g.add(d.mesh, kit.windowOf(CELL * n, 8));
      const s = Array.from({ length: n }, (_, j) => me.spring(kit.signAt(' '), 90 - 5 * j, 17, (v) => d.turn(j, v), 0.004));
      me.show = ({ text }) => s.forEach((o, j) => { o.aim = kit.signAt(text[j] ?? ' '); });
    },
  },

  // the board's own dial: it turns on and on, each click a step; pressed it is a key, held another
  dial: {
    box: (c) => [-c.r - 3, -c.r - 4, c.r + 12, c.r + 14],
    hit: (c) => [-c.r - 1, -c.r - 1, c.r + 1, c.r + 1],
    cut(c, e) {
      const R = c.r + 3.6;
      for (const s of [-1, 1]) {                       // two arrows round it: up is back, down is on
        e.arc(0.5, 0, 0, R, 90 - 38 * s, 90 - 12 * s);
      }
      e.word(c.name, 0, -c.r - 8.4, CAP.name).shade(0, 0, c.r * 0.96, c.r * 1.4, 0.66);
      c.words.forEach((w, i) => e.word(w, 0, c.r + 8.6 + 4.4 * i, CAP.fine));
    },
    make(me) {
      const g = kit.dialKnobOf();
      const cap = g.userData.turn;
      g.scale.setScalar(me.c.r / 15);
      me.g.add(g);
      me.turned = 0;
      me.s = me.spring(0, 2600, 66, (v) => { cap.rotation.z = -v * RAD; }, 0.02);
      me.push = me.spring(0, 1400, 46, (v) => { cap.position.z = -v; });
      me.step = (d) => {
        me.turned += d;
        me.s.aim = me.turned * CLICK;
        me.sound('knob');
        me.act(d > 0 ? 'down' : 'up');
      };
    },
    hand(me, dx, dy) {
      let done = 0;
      let long = false;
      me.push.aim = 1.6;
      const t = setTimeout(() => { long = true; me.sound('button-in'); me.act('held'); }, HOLD);
      const h = turning(me, dx, dy, 12, (gone) => {
        clearTimeout(t);
        me.push.aim = 0;
        for (const n = Math.round(gone / CLICK); done !== n && !long; done += Math.sign(n - done)) {
          me.step(Math.sign(n - done));
        }
      }, (turned) => {
        clearTimeout(t);
        me.push.aim = 0;
        if (!turned && !long) {
          me.sound('button-in');
          me.act('pressed');
        }
        me.wake();
      });
      return h;
    },
    wheel: (me, d) => me.step(-d),
    drags: true,
  },
  caption: {
    box: (c) => [-c.w / 2 - 9, -c.h / 2 - 8, c.w / 2 + 9, c.h / 2 + 10],
    hit: (c) => [-c.w / 2, -c.h / 2, c.w / 2, c.h / 2],
    cut: (c, e) => e.shadeBox(0, 0, c.w, c.h),
    make: (me) => KINDS.master.make(me, me.c.lines, false),
  },

  master: {
    box: (c) => [-c.w / 2 - 12, -c.h / 2 - 12, c.w / 2 + 12, c.h / 2 + 14],
    hit: (c) => [-c.w / 2, -c.h / 2, c.w / 2, c.h / 2],
    cut: (c, e) => e.shadeBox(0, 0, c.w, c.h),
    make(me, lines = me.c.lines, full = true) {
      const { c } = me;
      const g = kit.legendOf(c.w, c.h, lines, NAMES[c.color], full);
      const d = g.userData;
      me.g.add(g);
      const l = me.lamp();
      me.at = 0;
      me.put = (i, blinks = 0) => { if (i && !me.at) { l.since = blinks ? performance.now() : 0; l.blinks = blinks; } me.at = i; };
      me.push = me.spring(0, 1400, 46, (v) => { d.cap.position.z = d.rest - v; });
      me.light = (night) => {
        l.aim = me.test || (me.at && !me.dead) ? 1 : 0;   // the test lights a lamp whatever its breaker says
        d.glass.emissiveIntensity = l.b * (full ? 1.35 - 0.3 * night : 2.3 - night * 0.8);
        d.glass.color.setScalar(full ? 1 - 0.94 * l.b : 1);
        d.spill.material.opacity = l.b * (0.05 + 0.2 * night) * (full ? 1.2 : 0.8);
        d.halo.material.opacity = l.b * (0.13 + 0.15 * night);
      };
    },
    hand(me) {
      if (me.c.out) {
        return null;
      }
      me.act();
      return pressing(me, me.push, 0.7);
    },
  },

  lamp: {
    box: () => [-24, -24, 24, 24],
    hit: () => [-9, -8, 9, 14],
    cut: (c, e) => e.word(c.name, 0, 11.8, 2.75).shade(0, 0, 6.6, 10.6),
    make(me) {
      const g = kit.jewelOf(NAMES[me.c.color]);
      const d = g.userData;
      g.scale.setScalar(0.78);
      me.g.add(g);
      const l = me.lamp();
      me.at = 0;
      me.cut = d.glass;
      me.put = (i, blinks = 0) => { if (i && !me.at) { l.since = blinks ? performance.now() : 0; l.blinks = blinks; } me.at = i; };
      me.light = (night) => {
        l.aim = me.test || (me.at && !me.dead) ? 1 : 0;   // the test lights a lamp whatever its breaker says
        d.glass.emissiveIntensity = l.b * (2.5 - night * 0.9);
        d.spill.material.opacity = l.b * (0.06 + 0.24 * night);
        d.halo.material.opacity = l.b * (0.17 + 0.17 * night);
      };
    },
  },

  // a dark glass with lines of letters: the page's own fields stand on it
  typing: {
    box: (c) => [-c.w / 2 - 2, -c.h / 2 - 2, c.w / 2 + 2, c.h / 2 + 2],
    hit: (c) => [-c.w / 2, -c.h / 2, c.w / 2, c.h / 2],
    cut: (c, e) => e.shadeBox(0, 0, c.w, c.h),
    make(me) {
      const { c } = me;
      const g = kit.stamp(`screen ${c.w} ${c.h}`, () => group(mesh(kit.slabOf(c.w, c.h, 2, 2.2, 0.7), mat.black), at(mesh(kit.slabOf(c.w - 7, c.h - 7, 1.2, 0.2, 0.3), new THREE.MeshPhysicalMaterial({ color: '#04100c', roughness: 0.12, clearcoat: 1, clearcoatRoughness: 0.06 }), false), 0, 0, 2.9)));
      me.g.add(g);
    },
  },
};
