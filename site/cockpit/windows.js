// The settings of a board that has windows and not only looks: the window on its screen and the panel under it go together,
// a plane or a ship picked there brings its instruments. The 7", the 3.5" CYD and the e-paper are made of it.
import { Cockpit } from './cockpit.js';

const RAD = Math.PI / 180;
// the panel that belongs to what is on the screen, if the board's cockpit has it; VIEW, ALARM, DATA and BOARD go with any
const OWN = { PLANES: 'planes', SHIPS: 'ship', WEATHER: 'meteo', SKY: 'sky' };
export const BOUND = { planes: 'PLANES', flight: 'PLANES', ship: 'SHIPS', meteo: 'WEATHER', sky: 'SKY' };

export class CockpitW extends Cockpit {
  // what the twin says of its windows: { app, ships, ship }
  win(cfg = this.cfg) {
    return cfg.win;
  }

  // whose window it is: MAP has the planes or the ships on it
  about(cfg = this.cfg) {
    const { app, ships } = this.win(cfg);
    return app === 'MAP' ? (ships ? 'SHIPS' : 'PLANES') : app === 'RADAR' ? 'PLANES' : app;
  }

  // the window with the planes to go back to: the last one that had them, if it has them still. A board may have been on
  // its ships since the page was opened, and MAP may have the ships on it by now
  back() {
    const { planes = 'RADAR' } = this;
    return planes === 'MAP' && this.win().ships ? 'RADAR' : planes;
  }

  press(name) {
    const { twin, sea } = this;
    this.came = false;
    this.before = null;
    const want = BOUND[name];
    if (want && this.about() !== want) {
      this.aside = this.bay;
      twin.app(want === 'PLANES' ? this.back() : want);
      this.read(twin.cfg());
    }
    if (name === 'flight' && !twin.picked()) {
      twin.m._twin_pick(this.nearest()?.icao ?? 0);
      twin.due?.();
      this.sel = twin.picked();
      this.before = this.bay;
      this.came = true;
    }
    if (name === 'ship' && !this.win().ship) {         // the nearest that moves
      const s = sea.ships.filter((k) => k.sog > 1).reduce((a, b) => (a && Math.hypot(a.x, a.y) <= Math.hypot(b.x, b.y) ? a : b), sea.ships[0]);
      twin.m._twin_ship(s?.mmsi ?? 0);
      twin.due?.();
      this.ship = s?.mmsi ?? 0;
      this.before = this.bay;
      this.came = true;
    }
    this.open(name);
  }

  heard(cfg) {
    const was = this.about();
    this.read(cfg);
    const now = this.about();
    if (now === was || !this.bay) {
      return;
    }
    const own = this.D[OWN[now]] && OWN[now];
    if (own && own !== 'planes') {                     // the weather, the sky, the ships: each brings its panel
      if (!BOUND[this.bay]) {
        this.aside = this.bay;
      }
      this.open(own);
    } else if (own && BOUND[this.bay] && BOUND[this.bay] !== 'PLANES') {
      this.open(this.aside && !BOUND[this.aside] ? this.aside : 'planes');
    }
  }

  doze() {
    super.doze();
    if (this.cable && this.twin.m && this.twin.moved()) {
      this.heard(this.twin.cfg());
      this.after();
    }
  }

  tell(now) {
    if (this.twin.m && this.twin.moved()) {            // its SET, its keys: a finger on the screen
      this.heard(this.twin.cfg());
      this.after();
    }
    super.tell(now);
    const { ship } = this.win();
    if (ship !== this.ship) {                          // a ship picked on the screen: her instruments come by themselves
      this.ship = ship;
      this.boarded(ship);
    }
  }

  boarded(ship) {
    if (ship && this.bay !== 'ship') {
      this.before = this.bay;
      this.came = true;
      this.open('ship');
    } else if (!ship && this.came && this.bay === 'ship') {
      this.came = false;
      this.open(this.before);
    }
  }

  needles(every, plane) {
    super.needles(every, plane);
    if (this.bay === 'ship') {
      const { ships } = this.sea;
      this.sail(ships.find((s) => s.mmsi === this.win().ship) ?? ships[0]);
    }
  }

  sail(s) {
    s ??= { x: 0, y: 0, sog: 0, head: 0, course: 0, draught: 0, length: 0, beam: 0, nav: -1 };
    const by = this.bays.ship.by;
    const far = Math.hypot(s.x, s.y) / 1.852;         // ships are told in knots and nautical miles whatever the planes have
    by.s_speed.read({ v: s.sog });
    by.s_heading.show({ v: s.head, set: s.course });
    by.s_from.show({ from: Math.atan2(s.x, s.y) / RAD + 180, speed: far, gusts: false });    // the arrow points at her
    by.s_draught.show({ v: s.draught / 15 });
    const [long, wide, deep] = by.s_size.rows;
    long(String(s.length));
    wide(String(s.beam));
    deep(s.draught.toFixed(1));
    for (const n of [0, 1, 5, 7, 8, 6]) {
      by[`s_nav${n}`].go(s.nav === n ? 1 : 0);
    }
  }

  // a flight on the list, and what is known of it
  is(id) {
    const { sky } = this;
    const p = sky.planes.find((o) => o.flight === id || o.reg === id);
    return !p ? 'LOOKING' : p.ground ? 'LANDED' : sky.far(p) < this.km ? 'IN RANGE' : 'FLYING';
  }
}
