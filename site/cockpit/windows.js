// The settings of a board: which panel is under its picture. It is always the one of the window on the screen, whoever turned
// that: the knob here, one of its keys, a finger on the board. settle() keeps it so. A plane or a ship picked there brings its
// instruments. Every board's settings are made of this.
import { Cockpit, RAD, ON } from './cockpit.js';

// a window that has two panels says so under another name (HOME in its deck): the light map, the desk with a 3D map on it
const FORMS = { CLASSIC: 'MAP', DESK3D: 'DESK' };
const LIGHT_MAP = 2;                                   // core/ui.h LOOK_CLASSIC, the dark one is 1
const PICKED = { flight: 'PLANES', ship: 'SHIPS' };    // whose instruments go with what is on the screen
const TURNS = ['RADAR', 'MAP', 'SHIPS'];               // these and the weather take turns, the others do not
const REST_MS = 600;                                   // the search takes the board to another window when the typing rests
const KM = [1, 1.852, 1.609];
const clock = (s, shift) => new Date((s + shift) * 1000).toISOString().slice(11, 16);
const STILL = [1, 5, 6];                               // at anchor, moored, aground: not under way, however she swings (core/sea.c)

export class CockpitW extends Cockpit {
  /* --- which panel --- */

  // the window that panel is of; none, it is the whole board's or a picked plane's
  windowOf(bay) {
    const { HOME } = this.deck;
    const word = Object.keys(HOME).find((k) => HOME[k] === bay);
    return FORMS[word] ?? word;
  }

  // the panel of the window on the screen. Over it there may be SETUP or the keyboard: it is still that one's
  own() {
    const { HOME, WINDOWS } = this.deck;
    const app = WINDOWS[this.step('window')];
    return HOME[this.form(app)] ?? HOME[app];
  }

  form(app) {
    return app === 'MAP' && this.cfg.look === LIGHT_MAP ? 'CLASSIC' : app;
  }

  // whose window it is: MAP has the planes or the ships on it
  about(cfg = this.cfg) {
    const { app, ships } = cfg.win;
    return app === 'MAP' ? (ships ? 'SHIPS' : 'PLANES') : app === 'RADAR' ? 'PLANES' : app;
  }

  // the window with the planes to go back to: the last one that had them, if it has them still. A board may have been on
  // its ships since the page was opened, and MAP may have the ships on it by now
  back() {
    const { planes = 'RADAR' } = this;
    return planes === 'MAP' && this.cfg.win.ships ? 'RADAR' : planes;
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
    if (bay && ((this.windowOf(bay) && bay !== this.own()) || (bay in PICKED && PICKED[bay] !== this.about()))) {
      this.open(this.own());
    }
    this.name();
  }

  // the two words on the row of keys: the window, on its own key, and who is picked. NONE: its panel is out, and there is
  // nobody to pick
  name() {
    const { sky, sea, cfg, pick } = this;
    const ships = this.about() === 'SHIPS';
    const p = ships ? sea.ships.find((s) => s.mmsi === cfg.win.ship) : this.about() === 'PLANES' && sky.planes.find((o) => o.icao === this.twin.picked());
    const who = p ? (ships ? p.name || 'NO NAME' : p.flight || p.reg || p.icao.toString(16)) : this.bay in PICKED ? 'NONE' : '';
    const here = this.deck.WINDOWS[this.step('window')];
    pick.rename('to_here', here);
    if (this.named?.picked !== who) {
      pick.by.picked?.show({ text: who.toUpperCase() });
    }
    this.named = { here, picked: who };
    this.staying();
  }

  // the double knob of SCREEN in words, and which of the two is on the screen
  staying() {
    const p = this.bays.screen;
    if (!p) {
      return;
    }
    const { at, inner, c } = p.by.turns;
    const { app } = this.cfg.win;
    const says = { stay_wx: at ? `${c.steps[at]} MIN` : 'OFF', stay_win: at ? `${c.inner[inner]} MIN` : 'ALWAYS' };
    for (const [id, text] of Object.entries(says)) {
      if (this.stays?.[id] !== text) {
        p.by[id].show({ text });
      }
    }
    this.stays = says;
    p.by.now_wx.put(app === 'WEATHER' ? 1 : 0);
    p.by.now_win.put(TURNS.includes(app) ? 1 : 0);
  }

  open(name) {
    super.open(name);
    this.name();
  }

  // a key of the row, or the search: a panel with somebody's instruments brings the window with them, and somebody
  press(name) {
    const { twin, sea } = this;
    this.before = null;
    const want = PICKED[name];
    if (want && this.about() !== want) {
      twin.app(want === 'PLANES' ? this.back() : want);
      this.read(twin.cfg());
    }
    if (name === 'flight' && !twin.picked()) {
      twin.m._twin_pick(this.nearest()?.icao ?? 0);
      twin.due();
      this.sel = twin.picked();
      this.before = this.bay;
    }
    if (name === 'ship' && !this.cfg.win.ship) {       // the nearest that moves
      const s = sea.ships.filter((k) => k.sog > 1).reduce((a, b) => (a && Math.hypot(a.x, a.y) <= Math.hypot(b.x, b.y) ? a : b), sea.ships[0]);
      twin.m._twin_ship(s?.mmsi ?? 0);
      twin.due();
      this.ship = s?.mmsi ?? 0;
      this.before = this.bay;
    }
    this.open(name);
  }

  // the window on the screen, by a hand here: its panel comes, whatever was out
  turnTo(word) {
    this.twin.app(word);
    this.read(this.twin.cfg());
    if (this.bay) {
      this.open(this.own());
    }
  }

  heard(cfg) {
    this.read(cfg);
    this.settle();
  }

  // a finger on its screen, or its keys, turned something the twin does not tell by itself
  felt() {
    if (this.twin.m && this.twin.moved()) {
      this.heard(this.twin.cfg());
      this.after();
    }
  }

  doze() {
    super.doze();
    if (this.cable) {
      this.felt();
    }
  }

  tell(now) {
    this.felt();
    super.tell(now);
    const { ship } = this.cfg.win;
    if (ship !== this.ship) {                          // a ship picked on the screen, or let go
      this.ship = ship;
      this.brings('ship', !!ship);
    }
    if (!now) {                                        // at once is while a panel comes out: it is the right one
      this.settle();
    }
  }

  chosen() {
    this.brings('flight', !!this.sel);
  }

  brings(name, picked) {
    if (picked && this.bay && this.bay !== name && this.about() === PICKED[name]) {
      this.before = this.bay;
      this.open(name);
    } else if (!picked && this.bay === name) {
      const { before } = this;
      this.open(before && !this.windowOf(before) && !(before in PICKED) ? before : this.own());
    }
  }

  /* --- the search: the panels that can be out now first, then another window's, and the board goes to it --- */

  handy(list) {
    const now = [this.bay, this.own(), ...list.filter((b) => !this.windowOf(b) && !(b in PICKED))];
    return [...new Set(now.filter((b) => list.includes(b)))];
  }

  // of MAP's two panels the one it has now, if it has what is looked for; else the dark map's, that has the most
  can(list) {
    const light = this.own() === 'maplight' && list.includes('maplight');
    return list.filter((b) => b !== (light ? 'map' : 'maplight'));
  }

  look(text) {
    clearTimeout(this.rests);
    super.look(text);
  }

  // which panel has the best of it, and is it to come at once
  best(worth) {
    const can = this.can(this.deck.BAYS.filter((b) => worth(b) > 0));
    const top = (list) => list.reduce((a, b) => (a && worth(a) >= worth(b) ? a : b), null);
    const now = top(this.handy(can));
    const other = top(can);
    if (other && (!now || (worth(now) < 100 && worth(other) >= 100))) {   // a hundred: the word is in its name, not only in what it says
      this.rests = setTimeout(() => this.bring(other), REST_MS);
      return null;
    }
    return now;
  }

  // a panel, its window with it, on the board too
  bring(name) {
    const app = this.windowOf(name);
    if (app || name in PICKED) {
      this.hand();
      if (app) {
        this.turnTo(app);
        if (name === 'map' && this.own() === 'maplight' && !this.found?.maplight) {   // what only the dark map has
          this.dress(0);
        }
        this.open(this.own());
      } else {
        this.press(name);
      }
      this.after(this.control('window'));
    } else {
      this.open(name);
    }
    this.mark();
  }

  // Enter: the next panel that has some
  lookOn() {
    clearTimeout(this.rests);
    const some = this.can(this.deck.BAYS.filter((b) => this.found?.[b]));
    if (some.length) {
      this.bring(some[(some.indexOf(this.bay) + 1) % some.length]);
    }
  }

  /* --- what a hand did --- */

  // MAP dark or light: two looks of the same window
  dress(light) {
    this.twin.set({ look: light ? LIGHT_MAP : LIGHT_MAP - 1 });
    this.heard(this.twin.cfg());
  }

  onset(o) {
    const { id } = o.c;
    if (id === 'window') {
      this.turnTo(this.deck.WINDOWS[o.at]);
      this.on.over?.(o);
    } else if (id === 'map_light') {
      this.dress(o.at);
      this.on.over?.(o);
    } else {
      super.onset(o);
      if (id === 'turns') {
        this.staying();
      }
    }
  }

  onact(o, v) {
    const { id, opens } = o.c;
    if (opens) {                                       // a tile of the desk
      this.turnTo(opens);
    } else if (id === 'watched') {                     // where they are typed
      this.press('data');
      setTimeout(() => this.bays.data.fields.querySelectorAll('input')[4].focus({ preventScroll: true }), 60);   // after the press has taken the focus away
    } else {
      super.onact(o, v);
    }
  }

  words(o) {
    const w = super.words(o);
    return o.c.id === 'to_here' ? { ...w, name: this.named?.here ?? w.name } : w;
  }

  /* --- what the board says --- */

  read(cfg) {
    super.read(cfg);
    this.windowed(cfg);
  }

  windowed(cfg) {
    const { app } = cfg.win;
    if (this.about(cfg) === 'PLANES') {
      this.planes = app;                               // the one to come back to
    }
    const at = this.deck.WINDOWS.indexOf(app);
    if (at >= 0) {                                     // over a window there may be SETUP or the keyboard: the knob stays
      this.each('window').forEach((o) => o.go(at));
    }
    if (this.deck.HOME.CLASSIC) {
      this.each('map_light').forEach((o) => o.go(cfg.look === LIGHT_MAP ? 1 : 0));
    }
  }

  // its two lights stand side by side: the green lamp is under the one the board goes by now
  dim() {
    if (this.of('backlight')) {
      const night = this.night() && this.step('night') > 0 && this.percent('night') <= this.percent('backlight');
      for (const [id, counts] of [['backlight', !night], ['night', night]]) {
        const o = this.control(id);
        if (o && o.counts !== counts) {
          o.counts = counts;
          o.wake();
        }
      }
    }
    super.dim();
  }

  /* --- the needles --- */

  needles(every, plane) {
    super.needles(every, plane);
    const { by } = this.bays[this.bay] ?? {};
    if (!by) {
      return;
    }
    const { twin, sky, sea, cfg } = this;
    by.utc?.show(Date.now());
    if (this.bay === 'ship') {
      this.sail(sea.ships.find((s) => s.mmsi === cfg.win.ship) ?? sea.ships[0]);
    }
    if (by.sun && every(8)) {
      this.heavens(by, twin.heavens());
    }
    if (by.watched && every(4)) {
      by.watched.show({ list: cfg.win.watch.map((id) => [id, this.is(id)]) });
    }
    if (by.nearest && every(4)) {
      const { heads } = by.nearest.c;
      by.nearest.show({ list: sky.planes.filter((p) => !p.ground).sort((a, b) => sky.far(a) - sky.far(b)).map((p) => heads.map((h) => this.row(p)[h])) });
    }
    if (by.near_ships && every(4)) {
      const far = (s) => Math.hypot(s.x, s.y);
      by.near_ships.show({ list: [...sea.ships].sort((a, b) => far(a) - far(b)).map((s) => [(s.name || 'NO NAME').toUpperCase(), s.sog.toFixed(1).padStart(4), (far(s) / KM[cfg.dist_unit]).toFixed(1).padStart(4)]) });
    }
    if (by.fleet && every(4)) {
      const go = sea.ships.filter((s) => s.sog >= 0.5 && !STILL.includes(s.nav)).length;
      [sea.ships.length, go, sea.ships.length - go].forEach((n, i) => by.fleet.rows[i](String(n)));
    }
    if (by.heard && every(4)) {
      this.air(by, twin.air());
    }
  }

  // a plane in words, by the heads of the columns
  row(p) {
    const { sky, cfg } = this;
    const high = cfg.alt_unit ? String(Math.round(p.alt * 0.3048)) : p.alt >= 10000 ? `FL${String(Math.round(p.alt / 100)).padStart(3, '0')}` : String(Math.round(p.alt));
    return { FLIGHT: p.flight, TYPE: p.type, HEIGHT: high.padStart(5), AWAY: (sky.far(p) / KM[cfg.dist_unit]).toFixed(1).padStart(4) };
  }

  sail(s) {
    s ??= { x: 0, y: 0, sog: 0, head: 0, course: 0, draught: 0, length: 0, beam: 0, nav: -1 };
    const by = this.bays.ship.by;
    by.s_speed.read({ v: s.sog });
    by.s_heading.show({ v: s.head, set: s.course });
    by.s_from.show({ from: Math.atan2(s.x, s.y) / RAD + 180, speed: Math.min(99, Math.hypot(s.x, s.y) / KM[this.cfg.dist_unit]), gusts: false });    // the arrow points at her
    by.s_draught.show({ v: s.draught / 15 });
    const [long, wide, deep] = by.s_size.rows;
    long(String(s.length));
    wide(String(s.beam));
    deep(s.draught.toFixed(1));
    for (const n of [0, 1, 5, 7, 8, 6]) {
      by[`s_nav${n}`].go(s.nav === n ? 1 : 0);
    }
  }

  // the sky over home, and is it a night to look at it
  heavens(by, h) {
    const shift = this.wx?.shift ?? 0;
    const now = Math.floor(Date.now() / 1000);
    by.sun.read({ v: h.sun });
    by.moon.show({ phase: h.phase });
    by.rises.rows.forEach((say, i) => { const s = [h.rise, h.set, h.moonrise, h.moonset][i]; say(s ? clock(now + s, shift) : '  -  '); });
    by.clouds.show({ v: (this.wx?.cloud ?? 0) / 100 });
    if (by.st_dark) {
      const thin = 1 - Math.cos(2 * Math.PI * h.phase) < 0.4;                                      // less than a fifth of her is lit
      const up = h.moonset && (!h.moonrise || h.moonset < h.moonrise);                             // she goes down before she comes up: she is there
      by.st_dark.go(h.sun < -12 ? 1 : 0);
      by.st_clear.go(this.wx && (this.wx.cloud ?? 100) < 33 ? 1 : 0);
      by.st_moon.go(thin || !up ? 1 : 0);
    }
  }

  // the WiFi round the board, as WIFI SCAN has it
  air(by, a) {
    a.busy.forEach((v, i) => by[`ch${i + 1}`].show({ v: Math.max(0, v) / 100 }));
    const [nets, mine, quiet] = by.heard.rows;
    nets(String(a.nets));
    mine(String(a.mine));
    quiet(String(a.quiet));
  }

  // a flight on the list, and what is known of it
  is(id) {
    const { sky } = this;
    const p = sky.planes.find((o) => o.flight === id || o.reg === id);
    return !p ? 'LOOKING' : p.ground ? 'LANDED' : sky.far(p) < this.km ? 'IN RANGE' : 'FLYING';
  }
}

export { ON, RAD };
