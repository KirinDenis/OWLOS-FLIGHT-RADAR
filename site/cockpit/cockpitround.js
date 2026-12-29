// The round board's settings: the plane's instruments stand round its glass all the time, and the rim of the glass lights.
import { CockpitW, RAD } from './windows.js';

// which wins when several alerts are lit, and its colour on a screen: the board's own (core/light.c ORDER, light_screen_rgb)
const RIM = [['sos', '#ff3838'], ['weather', '#ffcd28'], ['inrange', '#46eb64'], ['takeoff', '#5a96ff'], ['landing', '#28e1eb'], ['near', '#f2f6fc'], ['nodata', '#ff8714']];
const KM = [1, 1.852, 1.609];

export class CockpitRound extends CockpitW {
  constructor(stage, more) {
    super(stage, more);
    this.rim = document.createElement('i');
    this.rim.className = 'rim';
    this.rim.hidden = true;
    this.twin.canvas.after(this.rim);
    const [left, right] = this.beside;
    this.six = { ...left.by, ...right.by };
  }

  onact(o, v) {
    super.onact(o, v);
    if (o.c.id === 'test') {
      this.lit(this.alerts ?? {});
    }
  }

  chosen() { /* nothing slides out: the instruments are there */ }

  tell(now) {
    super.tell(now);
    if (!this.twin.m) {
      return;
    }
    const { sky, six } = this;
    const sel = this.twin.picked();
    const near = this.nearest();
    const p = sky.planes.find((o) => o.icao === sel) ?? sky.planes.find((o) => o === this.near && !o.ground && sky.far(o) < 1.25 * sky.far(near)) ?? near;
    this.near = p;                                     // two planes as near as each other: the needles stay with the one they had
    this.fly(p, six);
    six.f_name.show({ text: p?.flight ?? '' });
    six.f_type.show({ text: p?.type ?? '' });
    six.f_squawk.show({ text: p?.squawk ?? '' });
    six.f_reg.show({ text: p?.reg ?? '' });
    six.f_from.show(!p ? { from: 180, speed: 0, gusts: false } : { from: Math.atan2(p.x, p.y) / RAD + 180, speed: Math.min(99, sky.far(p) / KM[this.cfg.dist_unit]), gusts: false });   // the arrow points at it
  }

  // the rim of its glass: a band five pixels wide in the colour of the alert that wins
  lit(on) {
    this.alerts = on;
    const now = { ...on, weather: on.storm || on.press || on.air_bad || on.gamma };
    const first = this.step('led_screen') ? null : RIM.find(([id]) => now[id]);
    if (this.rimmed !== first?.[0]) {
      this.rimmed = first?.[0];
      this.rim.hidden = !first;
      if (first) {
        this.rim.style.setProperty('--c', first[1]);
      }
    }
  }
}
