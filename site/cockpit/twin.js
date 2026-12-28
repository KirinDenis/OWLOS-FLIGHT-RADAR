// What a panel asks of its board's twin and turns on it: the page's own running radar (flow.js Screen) by the panel's words.
// What is set here the twin does not take for a finger's: a board hears of it from live.js.
export const KEYS = { up: 1, down: 2, pressed: 3, held: 4 };   // the e-paper's, core/ui.h KEY_*
export const MENU = { pressed: 5, held: 6 };
export const EXIT = 7;

export class Twin {
  constructor(screen) {
    this.screen = screen;
    this.units = { temp: 0, pressure: 0, wind: 0, rain: 0 };
    this.cc = 'us';                                    // the country at home: the units of AUTO
    this.cable = null;                                 // the real board it stands for
    this.seen = '';
  }

  get m() {
    return this.screen.m;
  }

  get canvas() {
    return this.screen.canvas;
  }

  get opts() {
    return this.screen.opts;
  }

  get asks() {                                         // what it waits for just now: the weather, the map
    return this.screen.asks;
  }

  get drawn() {                                        // when the last pictures were drawn, for the frames a second
    return this.screen.times;
  }

  get prints() {
    return this.screen.prints;
  }

  get took() {
    return this.screen.took;
  }

  now() {
    return this.screen.now();
  }

  cfg() {
    return { ...this.screen.cfg(), win: this.more() };
  }

  // its windows' own, as its settings do not say them (web/twin.c twin_panel)
  more() {
    return JSON.parse(this.m.UTF8ToString(this.m._twin_panel(this.now())));
  }

  // did a finger on its screen, or a key, change anything the twin does not tell by itself
  moved() {
    const { waits, seen, whole, keys, ...now } = this.more();
    const text = JSON.stringify(now);
    const was = this.seen;
    this.seen = text;
    return text !== was;
  }

  held(text, fn) {
    const at = this.m.stringToNewUTF8(text);
    fn(at);
    this.m._free(at);
  }

  // the e-paper looks in a quarter of a second at what was set, and not in five
  due() {
    this.m._twin_due?.(this.now());
  }

  // the settings by the board's own numbers (core/ui.h): only those said change
  set(change) {
    this.screen.apply(change);
    this.due();
  }

  opt(change) {
    Object.assign(this.screen.opts, change);
    this.screen.setOpts();
    this.due();
  }

  unit(change) {
    const u = Object.assign(this.units, change);
    this.held(this.cc, (cc) => this.m._twin_units(u.temp, u.pressure, u.wind, u.rain, cc));
    this.due();
  }

  names(i) {
    this.m._twin_names(i);
    this.screen.told = this.screen.cfg();
    this.due();
  }

  alerts(mask) {
    this.m._twin_alerts(mask);
    this.due();
  }

  page(i) {
    this.m._twin_wxpage(i);
    this.due();
  }

  picked() {
    return this.m ? this.m._twin_sel() >>> 0 : 0;
  }

  /* --- its windows --- */

  // the desk, or a window that stands on it
  app(word) {
    this.held(word, (at) => this.m._twin_app(at));
    this.due();
  }

  word() {
    return this.screen.appWord();
  }

  // the 3.5"'s: what the desk calls MAP is two there, the dark one and the one in OpenStreetMap's colours
  open(word) {
    if (word === 'MAP' || word === 'CLASSIC') {
      this.m._twin_map_app(word === 'CLASSIC' ? 1 : 0);
    } else {
      this.app(word);
    }
  }

  // the 7"'s windows' own: the look, what is shown, the beam, what is behind, the dome, whose map it is
  window(change) {
    const t = { ...this.more(), ...change };
    this.m._twin_tube(this.now(), t.look, t.labels, t.lines, t.rings, t.beam, t.behind, t.away, t.sky, t.dome, t.ships, t.light);
  }

  // the light on the desk's own map: by the sun, or always one
  desk(i) {
    this.m._twin_desk_light(i);
    this.due();
  }

  // its little windows: there, or the map alone
  bare(i) {
    this.m._twin_desk_bare(i);
    this.due();
  }

  face(deg) {                                          // the way you face: what is up on the dome is behind you
    this.window({ dome: (deg + 180) % 360 });
  }

  side(on) {
    const { away, bit } = this.more();
    this.window({ away: on ? away & ~bit : away | bit });
  }

  heavens() {
    return JSON.parse(this.m.UTF8ToString(this.m._twin_heavens(Math.floor(Date.now() / 1000))));
  }

  /* --- the e-paper's keys and its printer --- */

  key(code) {
    if (this.cable) {                                  // its twin follows what the board then says
      this.cable.key(code);
    } else {
      this.m._twin_key(code, this.now());
    }
  }

  // printing, keys it has and has not done yet, seconds to its next look, minutes to a whole sheet, what its keys mean
  state() {
    const { waits, seen, whole, keys } = this.more();
    const { print } = this.screen;
    return { printing: !!print, waits: waits > 0 || !!this.cable?.printing(), look: print ? 0 : Math.max(0, 5 - seen / 1000), whole: Math.max(0, 10 - whole / 60000), keys };
  }
}
