// The board behind a panel: what a hand does goes to it, what it says comes to the lamps, the needles and the controls. Only
// what was turned is sent, and only what the board itself knows. The cable, the twin and the settings are the page's own
// (flow.js): host is what the page does for a panel.
import { ON } from './deck.js';

const RAD = Math.PI / 180;
const QUIET_MS = 45000;                                // no answer of its servers for so long: NO DATA
const NEWS_MS = 30000;                                 // how long a take-off is news
const REST_MS = 220;                                   // the hand has rested: a knob turned through five steps is one line, one write to the board's flash
const CLASSIC = 2;
const NEAR = [1, 2, 5, 10];
const RED = [4, 22];
const SRC = ['free', 'fr24'];
// the board's own name for what a control sets (its GET). One it does not say it does not have: the letters stay dark
const same = (...ids) => Object.fromEntries(ids.map((id) => [id, id]));
const SETS = {
  ...same('backlight', 'night', 'server', 'flip', 'screen', 'led_red', 'led_near', 'led_hold', 'led_level', 'led_screen', 'names', 'frames', 'sweep', 'cards', 'type', 'block', 'autopilot', 'vectors', 'conflict', 'lost', 'beam_step', 'clock'),
  temp: 'temp_unit', pressure: 'pressure_unit', wind: 'wind_unit', rain: 'rain_unit', source: 'src', count_me: 'help', dimming: 'bl_pwm', turns: 'wx_for', f_speed_unit: 'speed_unit',
  highest: 'fl_hi', lowest: 'fl_lo', arm0: 'led', arm1: 'led', arm2: 'led', arm3: 'led', arm4: 'led', arm5: 'led', arm6: 'led', warn0: 'alerts', warn1: 'alerts', warn2: 'alerts', warn3: 'alerts',
};
// the 7"'s windows have their own
const TUBE = { look: 'tube_look', labels: 'tube_labels', lines: 'tube_lines', rings: 'tube_rings', beam: 'tube_beam', behind: 'tube_behind', side: 'tube_away', sky_names: 'sky_show', sky_figures: 'sky_show', sky_rings: 'sky_show',
  face: 'dome_up', map_ships: 'map_ships', map_light: 'map_light', desk0: 'desk_light', desk1: 'desk_light', desk2: 'desk_light', desk3: 'desk_light', desk_bare: 'desk_bare' };
// and how the twin says those (web/twin.c twin_panel)
const SAYS = { tube_look: 'look', tube_labels: 'labels', tube_lines: 'lines', tube_rings: 'rings', tube_beam: 'beam', tube_behind: 'behind', tube_away: 'away', sky_show: 'sky', dome_up: 'dome', map_ships: 'ships', map_light: 'light', desk_light: 'desk' };
// after these it is asked what it has: a source without its key, a server, a list it writes its own way
const ASKED = ['src', 'server', 'help', 'screen', 'bl_pwm', 'watch', 'flip'];
const bits = (n, of) => Array.from({ length: n }, (_, k) => k).reduce((m, k) => m | (of(k) << k), 0);

/* --- its planes and its ships, kilometres from home, flying on between two answers --- */

class Air {
  constructor() {
    Object.assign(this, { home: { lat: 0, lon: 0 }, range: 25, planes: [], known: new Map() });
  }

  km(lat, lon) {
    return [(lon - this.home.lon) * 111.32 * Math.cos(this.home.lat * RAD), (lat - this.home.lat) * 110.574];
  }

  // a whole answer of the board's
  take(list) {
    this.planes = list.map((q) => this.one(q));
    this.known = new Map(this.planes.map((p) => [p.icao, p]));
  }

  one(q) {
    const icao = parseInt(q.hex, 16);
    const now = performance.now();
    const p = this.known.get(icao) ?? { icao, turn: 0 };
    const ground = q.alt_baro === 'ground';
    const track = ((q.track ?? 0) % 360 + 360) % 360;
    if (p.at) {                                        // how it turns: from one answer to the next
      const by = (((track - p.told) % 360) + 540) % 360 - 180;
      const rate = by / Math.max(1, (now - p.at) / 1000);
      p.turn = Math.abs(rate) < 0.15 || ground ? 0 : Math.max(-3, Math.min(3, rate));
      if (p.ground !== ground) {
        p[ground ? 'down' : 'up'] = now;
      }
    }
    const [x, y] = this.km(q.lat, q.lon);
    return Object.assign(p, { at: now, told: track, track, x, y, ground, alt: ground ? 0 : q.alt_baro ?? 0, gs: Math.max(0, q.gs ?? 0), vs: ground ? 0 : q.baro_rate ?? 0, flight: q.flight || q.r || q.hex.toUpperCase(), reg: q.r ?? '', type: q.t ?? '',
      squawk: /^\d{4}$/.test(q.squawk ?? '') && q.squawk !== '0000' ? q.squawk : '', ias: q.ias > 0 ? q.ias : 0 });
  }

  step(dt) {
    for (const p of this.planes) {
      const km = p.gs * 1.852 / 3600 * dt;
      p.x += km * Math.sin(p.track * RAD);
      p.y += km * Math.cos(p.track * RAD);
    }
  }

  far(p) {
    return Math.hypot(p.x, p.y);
  }
}

class Water {
  constructor(air) {
    Object.assign(this, { air, ships: [] });
  }

  take(list) {
    this.ships = list.map(({ geometry, properties: q }) => {
      const [x, y] = this.air.km(geometry.coordinates[1], geometry.coordinates[0]);
      return { mmsi: q.mmsi, name: q.name ?? '', type: q.type, sog: q.sog ?? 0, nav: q.nav_status, course: q.cog ?? 0, head: q.heading ?? q.cog ?? 0, length: Math.round(q.length ?? 0), beam: Math.round(q.beam ?? 0), draught: q.draught ?? 0, x, y };
    });
  }
}

/* --- the board --- */

export class Cable {
  constructor(u, twin, host) {
    Object.assign(this, { u, twin, host, panel: null, owed: {}, keys: [], log: {}, timer: 0, again: false });
    twin.cable = this;
    u.cable = this;
    this.sky = new Air();
    this.sea = new Water(this.sky);
    this.state = { dbm: null, lost: false, asking: false, sailing: false, answer: 0, in: 0, storm: false, inrange: false, takeoff: false, landing: false };
    this.heard = performance.now();
  }

  // the twin it was for is gone
  end() {
    clearTimeout(this.timer);
    this.timer = 0;
    this.keys = [];
    if (this.u.cable === this) {
      this.u.cable = null;
    }
  }

  // its settings as it last said them, and its version
  get told() {
    return { ...this.u.cfg, version: this.u.version };
  }

  // its panel is made: what the board said before that is caught up with
  start(panel) {
    this.panel = panel;
    this.tune();
    this.sky.take(this.u.sky);
    this.sea.take(this.u.sea ?? []);
    if (this.u.net) {
      this.net(this.u.net);
    }
  }

  // no word of these comes over the cable, or none goes: their letters stay dark
  mute() {
    const { told, log } = this;
    const no = [];
    const put = (when, ...ids) => { if (when) { no.push(...ids); } };
    put(this.state.dbm === null, 'wifi', 'answer', 'traffic');
    put(log.kb === undefined, 'memory');
    put(log.mb === undefined, 'psram');
    put(log.fps === undefined, 'fps');
    put(!this.host.versions(this.u), 'version');
    put(!told.touch, 'touch');
    put(!this.host.three(this.u), 'screen');
    put(!told.key, 'source');                          // FR24 takes the board's own key
    for (const [id, key] of Object.entries({ ...SETS, ...(told.tube_look === undefined ? {} : TUBE) })) {
      put(told[key] === undefined, id);
    }
    return no;
  }

  /* --- from the board --- */

  // a hand is on a control just now: settings the board says are from before it
  moving() {
    this.again ||= this.timer !== 0;
    return this.timer !== 0;
  }

  // a hand's change has not gone yet, or is not taken: what the board says is older than that, and is asked for again
  holds() {
    const holds = this.timer !== 0 || Object.keys(this.owed).length > 0;
    this.again ||= holds;
    return holds;
  }

  // every control goes where the board has it. Nobody hears that, and nothing is sent back. said: its settings came just now
  tune(said = false) {
    const { panel, u } = this;
    if (!panel || (!said && this.holds())) {
      return;
    }
    if (this.timer) {
      this.again = true;
      return;
    }
    const c = this.told;
    const go = (id, i) => { if (Number.isInteger(i) && i >= 0) { panel.each(id).forEach((o) => o.go(i)); } };
    if (c.lat !== this.sky.home.lat || c.lon !== this.sky.home.lon) {
      this.sky.home = { lat: c.lat, lon: c.lon };
    }
    this.twin.cc = c.cc || '';
    for (const id of ['temp', 'pressure', 'wind', 'rain']) {
      this.twin.units[id] = c[`${id}_unit`] ?? 0;
      go(id, this.twin.units[id]);
    }
    go('backlight', c.backlight);
    go('night', c.night);
    go('server', c.server);
    go('source', SRC.indexOf(c.src));
    go('count_me', c.help === 1 ? 0 : 1);
    go('flip', c.flip);
    go('screen', c.screen);
    go('led_red', RED.indexOf(c.led_red));
    go('led_near', NEAR.indexOf(c.led_near));
    go('led_hold', c.led_hold);
    go('led_level', 2 - c.led_level);
    go('led_screen', ON(c.led_screen));
    go('dimming', ON(c.bl_pwm));
    go('version', this.host.versions(u)?.beta ? 0 : 1);
    go('flash', 0);
    go('forget', 0);
    for (let k = 0; k < 7 && c.led !== undefined; k++) {
      go(`arm${k}`, c.led >> k & 1);
    }
    for (let k = 0; k < 4 && c.alerts !== undefined; k++) {
      go(`warn${k}`, c.alerts >> k & 1);
    }
    const turns = panel.control('turns');
    if (turns) {
      go('turns', turns.c.steps.findIndex((s) => (Number(s) || 0) === c.wx_for));
      turns.putInner(Math.max(0, turns.c.inner.indexOf(String(c.look_for))));
    }
    panel.typed({ WIFI: c.ssid, HOME: c.place, 'SHIPS AT': c.ships_place || 'HOME', WATCH: c.watch });
    panel.read(this.twin.cfg());
    panel.weather();
    panel.lamps();
    this.owed = {};
    this.had = this.stands();
  }

  // its word, or a finger on its picture, took the twin somewhere: the panel goes along
  follow() {
    this.panel?.heard(this.twin.cfg());
  }

  // a finger on its picture did something. What its settings do not say of that (web/twin.c twin_set_json: the 7"'s lamps,
  // units, warnings, set on its own pages) goes to the board from here, the rest the page sends
  finger() {
    if (!this.panel || this.timer) {
      return;
    }
    this.follow();
    const stands = this.stands();
    const change = this.differs(this.had, stands);
    this.had = stands;
    if (Object.keys(change).length) {
      this.ask(change);
    }
  }

  // a line of the board's, after the page and the twin have taken it
  hear(line) {
    const { state, u } = this;
    const now = performance.now();
    if (line.startsWith('OWLOS SKY BEGIN')) {
      this.heard = now;
      state.asking = true;
      setTimeout(() => { state.asking = false; }, 700);
    } else if (line.startsWith('OWLOS SKY END')) {
      this.sky.take(u.sky);
      this.news(now);
    } else if (line.startsWith('OWLOS SEA BEGIN')) {
      state.sailing = true;
      setTimeout(() => { state.sailing = false; }, 700);
    } else if (line.startsWith('OWLOS SEA END')) {
      this.sea.take(u.sea ?? []);
    } else if (line.startsWith('OWLOS NET ')) {
      this.net(line);
    } else if (!line.startsWith('OWLOS ')) {           // its log says every 10 s how fast it draws and how much memory is free
      const [, fps, heap] = /(\d+) fps, \d+ ms a frame.*, heap (\d+)/.exec(line) ?? [];
      const [, inside] = /flight: RAM (\d+) free, /.exec(line) ?? [];     // a board with memory beside its chip says the chip's own too
      if (heap || inside) {
        const was = Object.keys(this.log).join();
        this.free = { ...this.free, ...(heap ? { fps: Number(fps), heap: Number(heap) } : { inside: Number(inside) }) };
        const { heap: all = 0, inside: own } = this.free;
        const room = own !== undefined ? { kb: own / 1e3, mb: Math.max(0, all - own) / 1e6 } : all > 400000 ? { mb: all / 1e6 } : { kb: all / 1e3 };
        this.log = { ...(this.free.fps !== undefined ? { fps: this.free.fps } : {}), ...room };
        if (Object.keys(this.log).join() !== was) {
          this.panel?.darken();
        }
      }
    }
  }

  net(line) {
    const { state } = this;
    const n = line.slice(10).trim().split(/\s+/).map(Number);
    const first = state.dbm === null;
    Object.assign(state, { wifi: n[0], dbm: n[3], got: n[4] / 1e6, gave: n[5] / 1e6, answer: (n[7] || 0) / 1000, second: (n[11] || 0) / 1000 });
    if (first) {
      this.panel?.darken();
    }
  }

  // of the flights it watches: one here, one that took off, one that landed
  news(now) {
    const { sky, state } = this;
    const ids = (this.u.cfg?.watch ?? '').split(/[\s,]+/).filter(Boolean);
    const mine = sky.planes.filter((p) => ids.includes(p.flight) || ids.includes(p.reg) || ids.includes(p.icao.toString(16).toUpperCase()));
    state.inrange = mine.some((p) => sky.far(p) < this.panel.km);
    state.takeoff = mine.some((p) => p.up && now - p.up < NEWS_MS);
    state.landing = mine.some((p) => p.down && now - p.down < NEWS_MS);
  }

  step(dt) {
    this.sky.step(dt);
    this.sky.range = this.panel.km;
    this.state.lost = this.state.wifi === 0 || performance.now() - this.heard > QUIET_MS;
  }

  /* --- to the board --- */

  // how the twin stands, by the board's own names
  goes() {
    const { twin } = this;
    const { win, ...c } = twin.cfg();
    if (win.look !== undefined) {                      // the 7"'s windows' own
      for (const [key, word] of Object.entries(SAYS)) {
        c[key] = win[word];
      }
      c.desk_bare = win.tiles ? 0 : 1;
    }
    return { ...c, wxpage: twin.m._twin_wx_page(), app: twin.word(), side: twin.screen.sidePages(), air: twin.screen.airAt(), sel: twin.picked(), ship: twin.screen.ship() };
  }

  // and what stands on the panel alone
  stands() {
    const { panel, twin } = this;
    const at = (id) => panel.step(id);
    const turns = panel.control('turns');
    return { temp_unit: twin.units.temp, pressure_unit: twin.units.pressure, wind_unit: twin.units.wind, rain_unit: twin.units.rain, backlight: at('backlight'), night: at('night'), server: at('server'), src: SRC[at('source')], help: at('count_me') ? 2 : 1,
      flip: at('flip'), screen: at('screen'), led_red: RED[at('led_red')], led_near: NEAR[at('led_near')], led_hold: at('led_hold'), led_level: 2 - at('led_level'), led_screen: ON(at('led_screen')), bl_pwm: ON(at('dimming')),
      led: bits(7, (k) => at(`arm${k}`)), alerts: bits(4, (k) => at(`warn${k}`)), ...(turns ? { wx_for: Number(turns.c.steps[turns.at]) || 0, look_for: Number(turns.c.inner[turns.inner]) } : {}) };
  }

  // a hand is on a control, and the twin has not gone along yet
  hand() {
    if (!this.timer) {
      this.was = this.goes();
    }
  }

  after(o, v) {
    if (!o) {                                          // a finger on the picture: that way is the page's own
      return;
    }
    const { id } = o.c;
    const { host, u } = this;
    if (id === 'flash' || id === 'forget') {           // the lever under its cover, thrown
      if (o.at === 1) {
        host[id](u);
      }
      return;
    }
    if (id === 'version') {
      host.pick(u, o.at === 0);
      return;
    }
    if (id === 'test' || id === 'touch') {
      if (v && (id === 'touch' ? u.cfg.touch : host.led(u))) {
        this.ask({ [id === 'test' ? 'led_test' : 'touch']: 1 });
      }
      return;
    }
    clearTimeout(this.timer);
    this.timer = setTimeout(() => { this.timer = 0; this.flush(); }, REST_MS);
  }

  // what is another now, of what the board has
  differs(from, to) {
    return Object.fromEntries(Object.entries(to).filter(([k, x]) => k in from && x !== from[k] && k in this.u.cfg));
  }

  flush() {
    const { u, was } = this;
    const now = this.goes();
    const stands = this.stands();
    const change = { ...this.differs(was, now), ...this.differs(this.had, stands) };
    this.had = stands;
    if (!u.link) {
      this.host.say(u, 'not connected: nothing went to the board');
      return;
    }
    let what = 0;                                      // web/twin.c TWIN_*: as if a finger had done it, and the page sends it its own way
    if (now.app !== was.app && u.desk) {
      u.screen.onChange?.(8);                          // first the window: it brings its look along, but for MAP's two. Of those the 7" says its own (map_light)
      if (now.look !== CLASSIC && (now.app !== 'MAP' || now.tube_look !== undefined)) {
        delete change.look;
      }
    }
    if (Object.keys(change).length) {
      this.ask(change);
    }
    for (const [k, bit] of [['sel', 2], ['wxpage', 4], ['side', 16], ['air', 32], ['ship', 64]]) {
      what |= now[k] !== was[k] ? bit : 0;
    }
    if (what) {
      u.screen.onChange?.(what);
    }
    this.anew();
  }

  // the board said something while a hand's change was on its way, and it was not listened to: once more, all of it. The
  // plane picked is told after the first, the rest after the second
  anew() {
    const { u } = this;
    if (this.again && u.link && !this.timer && !Object.keys(this.owed).length) {
      this.again = false;
      u.link.send('OWLOS SKY ON').then(() => u.link?.send('OWLOS GET')).catch((e) => console.warn(e));
    }
  }

  // changes that did not get through go with the next one. One the board does not take: it is asked what it has, and all of
  // the panel goes back to that (link.js keepSet)
  ask(change) {
    const { u, host } = this;
    if (!u.link) {
      host.say(u, 'not connected: nothing went to the board');
      return;
    }
    Object.assign(this.owed, change);
    host.echo(u, change);
    u.link.keepSet(() => (Object.keys(this.owed).length ? JSON.stringify(this.owed) : ''), (line) => this.took(JSON.parse(line)), 'panel').catch((e) => host.say(u, e.message));
  }

  took(got) {
    const { u } = this;
    for (const [k, x] of Object.entries(got)) {
      if (this.owed[k] === x) {
        delete this.owed[k];
      }
      if (k in u.cfg && k !== 'touch') {
        u.cfg[k] = x;                                  // the board says no settings after a change it was sent
      }
    }
    this.host.took(u, got);
    if (ASKED.some((k) => k in got)) {
      u.link?.send('OWLOS GET').catch((e) => console.warn(e));
    }
    this.anew();
  }

  // what was typed in DATA. say: the words under the fields. true: all of it went
  async send(typed, say) {
    const { u, host } = this;
    if (!u.link) {
      say('not connected');
      return false;
    }
    let watch = null;
    if (typed.WATCH !== undefined) {
      watch = host.watch(typed.WATCH);
      if (watch === null) {
        say('WATCH: 8 planes at most, letters, digits and the dash');
        return false;
      }
    }
    if (typed.PASSWORD !== undefined && !(typed.WIFI ?? u.cfg.ssid)) {
      say('which WiFi is it for?');
      return false;
    }
    const wifi = typed.WIFI || typed.PASSWORD !== undefined;
    const ok = !(wifi || typed.HOME || typed['SHIPS AT']) || await host.data(u, { ssid: wifi ? typed.WIFI ?? u.cfg.ssid : '', pass: typed.PASSWORD ?? '', town: typed.HOME ?? '', ships: typed['SHIPS AT'] ?? '' }, say);
    if (ok && watch !== null) {
      this.ask({ watch });
      say('sent');
    }
    return ok;
  }

  // the network in the field is taken off the board's list
  drop(ssid, say) {
    if (!ssid) {
      say('type the name of the WiFi to forget');
    } else {
      say(this.host.drop(this.u, ssid) ? 'forgotten' : `the board has no "${ssid}"`);
    }
  }

  /* --- the e-paper's keys: one at a time, the next when it has printed --- */

  key(code) {
    this.keys.push(code);
    this.press();
  }

  press() {
    if (this.keys.length && !this.host.keyed(this.u, this.keys[0])) {
      this.keys.shift();
    }
  }

  printing() {
    return this.keys.length > 0 || !!this.u.keyBusy;
  }
}
