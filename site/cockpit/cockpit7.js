// The 7"'s settings: the cockpit with this board's own windows, its ships and its sky. The panel under the picture is the one
// of the window on the screen (deck7.js); settle() keeps it so, whoever turned the window.
import { ON } from './cockpit.js';
import { CockpitW } from './windows.js';
import { WINDOWS } from './deck7.js';

// each window's own panel; the desk has two, as there is a 3D map on it or not
const HOME = { RADAR: 'radar', MAP: 'map', SHIPS: 'ships', WEATHER: 'meteo', SKY: 'sky', SCAN: 'scan', DESK: 'desk' };
const APP = { ...Object.fromEntries(Object.entries(HOME).map(([app, bay]) => [bay, app])), desk3d: 'DESK' };
const PICKED = { flight: 'PLANES', ship: 'SHIPS' };
const REST_MS = 600;                                   // the search takes the board to another window when the typing rests
const DOME = ['sky_names', 'sky_figures', 'sky_rings'];
const LIGHTS = [0, 1, 2, 3, 4, 5, 6];
const DESK = ['desk0', 'desk1', 'desk2', 'desk3'];    // AUTO, DAY, DUSK, NIGHT: core/ui.h BIGL_*
const clock = (s, shift) => new Date((s + shift) * 1000).toISOString().slice(11, 16);

export class Cockpit7 extends CockpitW {
  /* --- which panel --- */

  // over a window there may be SETUP or the keyboard: it is still that one's
  own() {
    const app = WINDOWS[this.step('window')];
    return app === 'DESK' && this.mapped() ? 'desk3d' : HOME[app];
  }

  // a 3D map on the desk: the board says so before its picture has come to the twin
  mapped() {
    const { kept, here } = this.cable?.u.deskpic ?? {};
    return !!this.cfg.win.pictured || !!(kept && here);
  }

  first() {
    return this.own();
  }

  leads(to) {
    return to === 'here' ? this.own() : to === 'picked' ? (this.about() === 'SHIPS' ? 'ship' : 'flight') : to;
  }

  // the window went on: its panel comes. The instruments of a plane stay only over planes, a ship's over ships
  settle() {
    const { bay } = this;
    if (bay && ((bay in APP && bay !== this.own()) || (bay in PICKED && PICKED[bay] !== this.about()))) {
      this.open(this.own());
    }
    this.name();
  }

  // the two words on the row of keys: the window, and who is picked. NONE: its panel is out, and there is nobody to pick
  name() {
    const { sky, sea, cfg, pick } = this;
    const ships = this.about() === 'SHIPS';
    const p = ships ? sea.ships.find((s) => s.mmsi === cfg.win.ship) : this.about() === 'PLANES' && sky.planes.find((o) => o.icao === this.twin.picked());
    const who = p ? (ships ? p.name || 'NO NAME' : p.flight || p.reg || p.icao.toString(16)) : this.bay in PICKED ? 'NONE' : '';
    const says = { here: WINDOWS[this.step('window')], picked: who };
    for (const [id, text] of Object.entries(says)) {
      if (this.named?.[id] !== text) {
        pick.by[id].show({ text: text.toUpperCase() });
      }
    }
    this.named = says;
  }

  open(name) {
    super.open(name);
    this.name();
  }

  heard(cfg) {
    this.read(cfg);
    this.settle();
  }

  tell(now) {
    super.tell(now);
    if (!now) {                                        // at once is while a panel comes out: it is the right one
      this.settle();
    }
  }

  // picked on the screen, or let go
  chosen() {
    this.brings('flight', !!this.sel);
  }

  boarded(ship) {
    this.brings('ship', !!ship);
  }

  brings(name, picked) {
    if (picked && this.bay && this.bay !== name && this.about() === PICKED[name]) {
      this.before = this.bay;
      this.open(name);
    } else if (!picked && this.bay === name) {
      this.open(this.before && !(this.before in APP) && !(this.before in PICKED) ? this.before : this.own());
    }
  }

  /* --- the search: the panels that can be out now first, then another window's, and the board goes to it --- */

  near(list) {
    const now = [this.bay, this.own(), ...list.filter((b) => !(b in APP) && !(b in PICKED))];
    return [...new Set(now.filter((b) => list.includes(b)))];
  }

  look(text) {
    clearTimeout(this.rests);
    super.look(text);
  }

  // which panel has the best of it, and is it to come at once
  best(worth) {
    const can = this.deck.BAYS.filter((b) => worth(b) > 0 && b !== (this.own() === 'desk3d' ? 'desk' : 'desk3d'));
    const top = (list) => list.reduce((a, b) => (a && worth(a) >= worth(b) ? a : b), null);
    const now = top(this.near(can));
    const other = top(can);
    if (other && (!now || (worth(now) < 100 && worth(other) >= 100))) {   // a hundred: the word is in its name, not only in what it says
      this.rests = setTimeout(() => this.bring(other), REST_MS);
      return null;
    }
    return now;
  }

  // a panel, its window with it, on the board too
  bring(name) {
    if (name in APP || name in PICKED) {
      this.hand();
      if (name in PICKED) {
        this.press(name);
      } else {
        this.twin.app(APP[name]);
        this.read(this.twin.cfg());
        this.open(this.own());
      }
      this.after(this.control('window'));
    } else {
      this.open(name);
    }
    this.mark();
  }

  lookOn() {
    clearTimeout(this.rests);
    const some = this.deck.BAYS.filter((b) => this.found?.[b] && b !== (this.own() === 'desk3d' ? 'desk' : 'desk3d'));
    if (some.length) {
      this.bring(some[(some.indexOf(this.bay) + 1) % some.length]);
    }
  }

  /* --- what a hand did --- */

  onset(o) {
    const { twin } = this;
    const i = o.at;
    const id = o.c.id;
    switch (id) {
      case 'window':
        twin.app(WINDOWS[i]);
        this.read(twin.cfg());
        if (this.bay) {                                // a hand on it wants that window's, whatever was out
          this.open(this.own());
        }
        break;
      case 'look': case 'beam': twin.window({ [id]: i }); break;
      case 'labels': case 'lines': case 'rings': twin.window({ [id]: ON(i) }); break;
      case 'behind': twin.window({ behind: 2 - i }); break;
      case 'sky_names': case 'sky_figures': case 'sky_rings': twin.window({ sky: DOME.reduce((m, k, n) => m | (ON(this.step(k)) << n), 0) }); break;
      case 'face': twin.face(i * 15); break;
      case 'map_ships': twin.window({ ships: i }); this.heard(twin.cfg()); break;
      case 'map_light':
        if (twin.more().app === 'MAP') {               // the window itself goes by the look: the dark map, or CLASSIC
          twin.set({ look: i ? 2 : 1 });
        }
        twin.window({ light: i });
        this.heard(twin.cfg());
        break;
      case 'side': twin.side(ON(i)); break;
      case 'desk_bare': twin.bare(i); break;
      case 'led_near':
        this.control('arm4').go(1);                    // how near is asked of an alert that is in
      case 'arm0': case 'arm1': case 'arm2': case 'arm3': case 'arm4': case 'arm5': case 'arm6': case 'led_hold':
        twin.m._twin_light(LIGHTS.reduce((m, k) => m | (this.step(`arm${k}`) << k), 0), this.step('led_near'), this.step('led_hold'));
        this.lamps();
        break;
      case 'backlight': case 'night': case 'dimming':
        this.control('check')?.put(0);                 // turned again: it blinks again
        super.onset(o);
        return;
      default: super.onset(o); return;
    }
    this.cfg = twin.cfg();
    this.darken();
    this.on.over?.(o);
  }

  onact(o, v) {
    if (o.c.id === 'watched') {                        // where they are typed
      this.press('data');
      setTimeout(() => this.bays.data.fields.querySelectorAll('input')[4].focus({ preventScroll: true }), 60);   // after the press has taken the focus away
    } else if (DESK.includes(o.c.id)) {                // one of the four is lit
      this.twin.desk(DESK.indexOf(o.c.id));
      this.read(this.twin.cfg());
      this.on.over?.(o);
    } else {
      super.onact(o, v);
    }
  }

  /* --- what the board says --- */

  read(cfg) {
    this.cfg = cfg;
    const tube = cfg.win;
    if (this.about(cfg) === 'PLANES') {
      this.planes = tube.app;                          // the one to come back to
    }
    const go = (id, i) => this.each(id).forEach((o) => o.go(i));
    if (WINDOWS.includes(tube.app)) {                  // over a window there may be SETUP or the keyboard: the knob stays
      go('window', WINDOWS.indexOf(tube.app));
    }
    this.ranged(cfg.range);
    go('distance', cfg.dist_unit);
    go('near_unit', cfg.dist_unit);
    go('altitude', cfg.alt_unit);
    go('f_alt_unit', cfg.alt_unit);
    go('f_speed_unit', cfg.speed_unit);
    go('map', ON(cfg.map));
    go('theme', cfg.theme % 3);
    go('up', Math.round(cfg.up / 15) % 24);
    go('ground', ON(cfg.ground));
    go('highest', cfg.fl_hi);
    go('lowest', cfg.fl_lo);
    go('look', tube.look);
    go('beam', tube.beam);
    go('behind', 2 - tube.behind);
    for (const id of ['labels', 'lines', 'rings']) {
      go(id, ON(tube[id]));
    }
    go('side', tube.away & tube.bit ? 1 : 0);
    go('map_ships', tube.ships);
    go('map_light', tube.light);
    DOME.forEach((id, n) => go(id, ON(tube.sky >> n & 1)));
    go('face', Math.round((tube.dome + 180) % 360 / 15) % 24);   // the dome says what is up on the glass, the ring the way you face
    LIGHTS.forEach((k) => go(`arm${k}`, tube.lamp >> k & 1));
    [0, 1, 2, 3].forEach((k) => go(`warn${k}`, tube.alerts >> k & 1));
    go('led_near', tube.near);
    go('led_hold', tube.hold);
    [0, 1].forEach((k) => go(`page${k}`, tube.wxpage === k ? 1 : 0));
    DESK.forEach((id, k) => go(id, tube.desk === k ? 1 : 0));
    go('desk_bare', cfg.desk_bare ? 1 : 0);
    go('is3d', 1);
    ['temp', 'pressure', 'wind', 'rain'].forEach((id, k) => {
      twinUnit(this.twin, id, tube.units[k]);
      go(id, tube.units[k]);
    });
    this.darken();
  }

  dark() {
    const out = new Set();
    const put = (when, ...ids) => { if (when) { ids.forEach((id) => out.add(id)); } };
    put(!this.step('arm4'), 'near');
    ['storm', 'press', 'air_bad', 'gamma'].forEach((id, i) => put(!this.step(`warn${i}`), id));
    put(!this.step('turns'), 'turns.inner');
    put(this.bare(), 'backlight', 'night');
    return out;
  }

  why(id) {
    return this.bare() && ['backlight', 'night'].includes(id) ? 'With this firmware the board\'s light is only on or off. FLASH the newest one: it dims the picture.' : super.why(id);
  }

  // no wire, and a firmware that cannot draw its picture darker: on is all it can
  bare() {
    return this.step('dimming') === 1 && !!this.cable && !this.cable.told.dim_pic;
  }

  // its two lights stand side by side: the green lamp is under the one the board goes by now
  dim() {
    const night = this.night() && this.step('night') > 0 && this.percent('night') <= this.percent('backlight');
    for (const [id, counts] of [['backlight', !night], ['night', night]]) {
      const o = this.control(id);
      if (o && o.counts !== counts) {
        o.counts = counts;
        o.wake();
      }
    }
    this.control('check')?.go(this.step('dimming') === 0 && (this.step('backlight') || this.step('night')) ? 1 : 0, 4);
    if (this.bare()) {
      this.twin.canvas.style.filter = '';
    } else {
      super.dim();
    }
  }

  /* --- the needles --- */

  needles(every, plane) {
    super.needles(every, plane);
    if (this.bay === 'sky' && every(8)) {
      this.heavens(this.bays.sky.by, this.twin.heavens());
    } else if (this.bay === 'alarm' && every(4)) {
      this.bays.alarm.by.watched.show({ list: this.cfg.win.watch.map((id) => [id, this.is(id)]) });
    }
  }

  heavens(by, h) {
    const shift = this.wx?.shift ?? 0;
    const now = Math.floor(Date.now() / 1000);
    by.sun.read({ v: h.sun });
    by.moon.show({ phase: h.phase });
    by.rises.rows.forEach((say, i) => { const s = [h.rise, h.set, h.moonrise, h.moonset][i]; say(s ? clock(now + s, shift) : '  -  '); });
    by.clouds.show({ v: (this.wx?.cloud ?? 0) / 100 });
  }
}

function twinUnit(twin, id, v) {
  twin.units[id] = v;
}
