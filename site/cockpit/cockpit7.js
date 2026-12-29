// The 7"'s settings: this board's windows have a side and three looks, its desk a map of its own, its sky a dome that turns.
import { CockpitW, ON } from './windows.js';

const DOME = ['sky_names', 'sky_figures', 'sky_rings'];
const LIGHTS = [0, 1, 2, 3, 4, 5, 6];
const DESK = ['desk0', 'desk1', 'desk2', 'desk3'];    // AUTO, DAY, DUSK, NIGHT: core/ui.h BIGL_*

export class Cockpit7 extends CockpitW {
  // its map is one panel, dark and light; its desk is another with a 3D map on it
  form(app) {
    return app === 'DESK' && this.mapped() ? 'DESK3D' : app;
  }

  can(list) {
    return list.filter((b) => b !== (this.own() === 'desk3d' ? 'desk' : 'desk3d'));
  }

  // a 3D map on the desk: the board says so before its picture has come to the twin
  mapped() {
    const { kept, here } = this.cable?.u.deskpic ?? {};
    return !!this.cfg.win.pictured || !!(kept && here);
  }

  /* --- what a hand did --- */

  onset(o) {
    const { twin } = this;
    const i = o.at;
    const id = o.c.id;
    switch (id) {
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
    if (DESK.includes(o.c.id)) {                       // one of the four is lit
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
    const go = (id, i) => this.each(id).forEach((o) => o.go(i));
    this.windowed(cfg);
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
    const out = super.dark();
    if (this.bare()) {
      ['backlight', 'night'].forEach((id) => out.add(id));
    }
    return out;
  }

  why(id) {
    return this.bare() && ['backlight', 'night'].includes(id) ? 'With this firmware the board\'s light is only on or off. FLASH the newest one: it dims the picture.' : super.why(id);
  }

  // no wire, and a firmware that cannot draw its picture darker: on is all it can
  bare() {
    return this.step('dimming') === 1 && !!this.cable && !this.cable.told.dim_pic;
  }

  dim() {
    super.dim();
    this.control('check')?.go(this.step('dimming') === 0 && (this.step('backlight') || this.step('night')) ? 1 : 0, 4);
    if (this.bare()) {
      this.twin.canvas.style.filter = '';
    }
  }
}

function twinUnit(twin, id, v) {
  twin.units[id] = v;
}
