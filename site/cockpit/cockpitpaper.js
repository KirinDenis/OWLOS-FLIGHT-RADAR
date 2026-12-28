// The e-paper's settings: its own keys beside its glass, what its printer is at, and boards of falling letters.
import { Cockpit } from './cockpit.js';
import { CockpitW } from './windows.js';
import { KEYS, MENU, EXIT } from './twin.js';

const SCOPES = ['RADAR', 'MAP', 'SHIPS'];
const APPS = ['SKY', 'SHIPS', 'SCAN', 'DESK'];
const KM = [1, 1.852, 1.609];

export class CockpitPaper extends CockpitW {
  onset(o) {
    if (o.c.id === 'f_speed_in') {
      this.twin.opt({ speed_unit: o.at });
      this.read(this.twin.cfg());
      this.on.over?.(o);
      return;
    }
    super.onset(o);
    if (o.c.id === 'f_speed_unit') {
      this.control('f_speed_in')?.go(o.at);
    }
  }

  onact(o, v) {
    const { twin } = this;
    const { id, set } = o.c;
    if (id === 'k_menu') {
      twin.key(MENU[v]);
    } else if (id === 'k_exit') {
      twin.key(EXIT);
    } else if (id === 'k_dial') {
      twin.key(KEYS[v]);
    } else if (set === 'look' || set === 'app') {
      twin.app({ radar: 'RADAR', classic: 'MAP', wx: 'WEATHER' }[id] ?? id.slice(4));
      this.heard(twin.cfg());
    } else if (id === 'watched') {                     // where they are typed
      this.press('data');
      setTimeout(() => this.bays.data.fields.querySelectorAll('input')[4].focus({ preventScroll: true }), 60);
    } else {
      super.onact(o, v);
    }
  }

  // no light in this glass
  dim() {}

  read(cfg) {
    const { planes } = this;
    super.read(cfg);
    const { app, page } = cfg.win;
    this.planes = this.about(cfg) === 'PLANES' ? app : planes ?? 'RADAR';
    const go = (id, on) => this.control(id)?.go(on ? 1 : 0);
    go('radar', app === 'RADAR');
    go('classic', app === 'MAP');
    go('wx', app === 'WEATHER');
    APPS.forEach((n) => go(`app_${n}`, app === n));
    [0, 1, 2].forEach((k) => go(`page${k}`, k === page));
    this.control('f_speed_in')?.go(cfg.speed_unit);
  }

  dark() {
    const out = Cockpit.prototype.dark.call(this);
    const put = (when, ...ids) => ids.forEach((id) => (when ? out.add(id) : out.delete(id)));
    const { app } = this.cfg.win;
    put(!SCOPES.includes(app), 'range', 'map');
    put(app !== 'RADAR', 'up');
    put(app !== 'WEATHER', 'page0', 'page1', 'page2');
    return out;
  }

  tell(now) {
    super.tell(now);
    const { twin } = this;
    if (!twin.m) {
      return;
    }
    const s = twin.state();
    const [print] = this.beside;
    this.strip = s.keys;
    print.by.printing.go(s.printing ? 1 : 0);
    print.by.keywait.go(s.waits ? 1 : 0);
    print.by.nextlook.show({ v: s.look / 5 });
    if (this.bay === 'view') {
      const { by } = this.bays.view;
      by.p_ms.read({ v: twin.took });
      by.p_next.read({ v: s.whole });
      const [top, whole] = by.p_count.rows;
      top(String(twin.prints[1]));
      whole(String(twin.prints[2]));
    }
  }

  needles(every, plane) {
    super.needles(every, plane);
    if (this.bay === 'planes' && every(4)) {
      const { by } = this.bays.planes;
      const { sky, cfg } = this;
      const high = (p) => (cfg.alt_unit ? String(Math.round(p.alt * 0.3048)) : p.alt >= 10000 ? `FL${String(Math.round(p.alt / 100)).padStart(3, '0')}` : String(Math.round(p.alt)));
      by.nearest.show({ list: sky.planes.filter((p) => !p.ground).sort((a, b) => sky.far(a) - sky.far(b)).map((p) => [p.flight, p.type, high(p).padStart(5), (sky.far(p) / KM[cfg.dist_unit]).toFixed(1).padStart(4)]) });
      by.watched.show({ list: cfg.win.watch.map((id) => [id, this.is(id)]) });
    } else if (this.bay === 'alarm' && every(4) && this.wx) {
      const { by } = this.bays.alarm;
      const { ahead } = this.wx;
      by.gust_far.read({ v: ahead.gust });
      by.press_far.read({ v: ahead.press });
      by.air_far.read({ v: ahead.air });
      by.gamma_far.read({ v: 0.11 });
    }
  }

  // the card beside a key says what the glass says beside it
  words(o) {
    const w = super.words(o);
    const s = this.strip;
    if (s && o.c.set === 'key') {
      const [menu, up, ok, down, exit] = s.map((x) => x || 'NOTHING');
      w.word = { k_menu: menu, k_exit: exit, k_dial: `UP ${up}, PRESS ${ok}, DOWN ${down}` }[o.c.id];
    }
    return w;
  }
}
