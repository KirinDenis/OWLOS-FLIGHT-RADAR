// One board's settings: the plates round its picture, what each control does to the live twin, what the twin and the sky
// say back to the lamps and the needles.
import * as CYD from './deck.js';
import { Plate, wake, look } from './panels.js';
import { kinds as made } from './kit.js';
import { reach } from './keyboard.js';
import { HIGH } from './plates.js';

const { W, PLATES, FIND } = CYD;
const FL_MAX = 450;
export const RAD = Math.PI / 180;
const LOOKS = ['radar', 'map_look', 'classic', 'wx'];
const WX = 3;
const IDLE = { icao: 0, flight: '', type: '', reg: '', squawk: '', x: 0, y: 0, gs: 0, track: 0, alt: 0, vs: 0, turn: 0, ground: true };   // no plane: the needles at rest
// the lands where AUTO is not metric (the board's own lists, core/ui_weather.c)
const LANDS = { F: 'us lr bs bz ky pw fm mh pr gu vi as mp', INHG: 'us pr gu vi as mp', MPH: 'us gb lr pr gu vi as mp' };
export const { ON } = CYD;
const PRESSURE = { MMHG: 0.750062, INHG: 0.02953 };
export const SPEED = { 'KM/H': 1, 'M/S': 1 / 3.6, MPH: 0.621371, KT: 0.539957 };
const DIALS = {
  KNOTS: ['60', '100', '150', '200', '250', '300', '350', '400'], 'KM/H': ['100', '200', '300', '400', '500', '600', '700', '800'], MPH: ['60', '120', '180', '240', '300', '360', '420', '480'],
  FEET: ['-6', '-4', '-2', '0', '2', '4', '6'], METRES: ['-30', '-20', '-10', '0', '10', '20', '30'],
  C: ['-30', '-20', '-10', '0', '10', '20', '30', '40'], F: ['-20', '0', '20', '40', '60', '80', '100'],
  HPA: ['970', '990', '1010', '1030', '1050'], MMHG: ['730', '745', '760', '775', '790'], INHG: ['28.6', '29.2', '29.8', '30.4', '31.0'],
};
const SLEEP_MS = 60000;
const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;
const EASE = 'cubic-bezier(0.3, 0.9, 0.3, 1)';

const TITLE = { window: 'WINDOW', map_ships: 'WHAT IS ON THE MAP', flip: 'MOUNTED', altitude: 'ALTITUDE', here: 'ON THE SCREEN', picked: 'PICKED', to_here: 'THE PANEL OF THIS WINDOW', to_picked: 'ITS INSTRUMENTS', behind: 'THE OTHERS BEHIND', beam: 'BEAM', watched: 'WATCHED', face: 'THE WAY YOU FACE', sun: 'THE SUN', moon: 'THE MOON', rises: 'UP AND DOWN', clouds: 'CLOUDS', psram: 'MEMORY BESIDE THE CHIP', memory: 'MEMORY',
  f_from: 'FROM HOME', f_name: 'FLIGHT', f_type: 'TYPE', f_reg: 'REGISTRATION', f_squawk: 'SQUAWK', nearest: 'THE NEAREST', k_menu: 'MENU', k_dial: 'THE DIAL', k_exit: 'EXIT', printing: 'PRINTING', keywait: 'KEYS WAIT', nextlook: 'LOOKS AGAIN', p_ms: 'THE LAST PRINT', p_next: 'THE NEXT WHOLE ONE', p_count: 'PRINTS',
  gust_far: 'STORM, HOW FAR', press_far: 'PRESSURE, HOW FAR', air_far: 'AIR, HOW FAR', gamma_far: 'RADIATION, HOW FAR',
  s_speed: 'SPEED', s_heading: 'HEADING', s_from: 'FROM HOME', s_draught: 'DRAUGHT', s_size: 'SIZE',
   up: 'MAP UP', theme: 'COLOURS', turns: 'TURNS', night: 'NIGHT', t_dial: 'TEMPERATURE', rose: 'WIND', wind: 'WIND, SCALE', pressure: 'PRESSURE, SCALE', baro: 'PRESSURE', humid: 'HUMIDITY', rain_tube: 'RAIN',
  f_horizon: 'HORIZON', f_heading: 'HEADING', f_speed: 'SPEED', f_alt: 'ALTITUDE', f_climb: 'CLIMB', f_speed_unit: 'SPEED, SCALE', f_alt_unit: 'ALTITUDE, SCALE', distance: 'DISTANCE', near_unit: 'DISTANCE', temp: 'TEMPERATURE, SCALE', rain: 'RAIN, SCALE', utc: 'TIME', led_near: 'NEAR IS', twin: 'THE BOARD', typing: 'TYPE HERE', traffic: 'TRAFFIC', hours: 'THIS BOARD' };
export const nameOf = (c) => (['SCALE', 'SPEED IN', 'KNOTS', 'FEET', '1000 FT'].includes(c.name) ? TITLE[c.id] : c.name) || (c.lines && !Array.isArray(c.lines[0]) ? c.lines.join(' ') : TITLE[c.id] ?? c.id.toUpperCase());

/* --- the search: every word typed begins a word of the control's name, its positions or what it says --- */

const said = (list) => list.join(' ').toLowerCase().split(/[^\p{L}\p{N}/%]+/u);
const names = (c) => [c.name, TITLE[c.id], ...(c.words ?? []), ...(c.steps ?? []), ...(c.lines ?? []).flat()];
const has = (list, find) => { const all = said(list); return find.toLowerCase().split(/\s+/).every((w) => all.some((x) => x.startsWith(w))); };
const fits = (c, find) => !!c.id && !c.to && !c.shut && has([...names(c), c.says], find);
const worth = (list, find) => list.reduce((sum, c) => sum + (fits(c, find) ? (has(names(c), find) ? 100 : 1) : 0), 0);

export class Cockpit {
  // deck: the board's own (deck.js, deck7.js); null, with twin and sky, for a board whose panels are not laid out
  // cable: the real board behind the twin (live.js), what a hand does goes to it; none for the demo
  constructor(stage, { deck, twin, cable = null, sky, sea, state, on }) {
    Object.assign(this, { stage, deck, twin, cable, sky, sea, state, on, bay: null, bays: {}, find: '', warned: false, acked: true });
    this.D = (deck ?? CYD).DECK;
    this.says = this.plate('says', deck ? this.D.says : []);
    this.hands = this.plate('hands', deck ? this.D.hands : []);
    this.pick = this.plate('pick', deck ? this.D.pick : this.D.pick.filter((c) => c.shut));
    this.fixed = [this.says, this.hands, this.pick];
    this.beside = Object.entries(deck?.BESIDE ?? {}).map(([name, place]) => this.plate(name, this.D[name], place));   // plates between them and the board's picture
    this.fixed.push(...this.beside);
    for (const p of this.fixed) {
      p.show(true);
    }
    stage.classList.add('dark');
    if (deck) {
      this.marks = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
      this.marks.setAttribute('class', 'marks');
      this.marks.setAttribute('viewBox', `0 0 ${W} ${HIGH}`);
      stage.append(this.marks);
      this.field();
      this.read(twin.cfg());
      this.dim();
      this.darken();
      this.beat = 0;
    }
  }

  // the fields that take letters, as the board has them. What somebody typed stays till it is sent
  typed(has) {
    for (const f of this.letters()) {
      if (!f.dataset.typed && document.activeElement !== f) {
        f.value = has[f.name] ?? '';
      }
    }
  }

  letters() {
    return [...this.bays.data?.fields.querySelectorAll('input') ?? []];
  }

  // a hand is on a control: what changes from here on is its doing, not the board's
  hand() {
    this.cable?.hand();
  }

  // a hand did something: a real board hears of it
  after(o, v) {
    this.cable?.after(o, v);
  }

  // the nearest in the air, if there is one
  nearest() {
    const { sky } = this;
    return sky.planes.filter((p) => !p.ground).reduce((a, b) => (a && sky.far(a) <= sky.far(b) ? a : b), null);
  }

  plate(name, list, place = PLATES[name]) {
    const p = new Plate(this, name, list, place);
    this.stage.append(p.canvas);
    this.hold(p);
    if (this.deck) {
      reach(this, p);
    }
    return p;
  }

  field() {
    const f = this.input = document.createElement('input');
    f.type = 'search';
    f.className = 'find';
    f.placeholder = 'Find a setting';
    f.setAttribute('aria-label', 'Find a setting');
    this.over(f, FIND.x, FIND.y, FIND.w, FIND.h);
    f.oninput = () => this.look(f.value);
    f.onkeydown = (e) => {
      if (e.key === 'Enter') {
        this.lookOn();
      }
    };
    this.stage.append(f);
  }

  over(el, x, y, w, h) {
    for (const [k, v] of [['left', x], ['top', y], ['width', w], ['height', h]]) {
      el.style[k] = `calc(var(--k) * ${v}px)`;
    }
  }

  /* --- the bay --- */

  // a panel is made the first time it is wanted, or before, while nobody waits
  ready(name) {
    if (!this.bays[name]) {
      const p = this.bays[name] = this.plate('bay', this.D[name]);
      p.canvas.dataset.bay = name;
      this.visible(p, false);
      if (name === 'data') {
        this.fields(p);
      }
      this.fill(p);
      this.cable?.tune();                              // and to what only the board knows
    }
    return this.bays[name];
  }

  all() {
    return [...this.fixed, ...Object.values(this.bays)];
  }

  // every one of that name: a setting may have its control on several panels, all of them stand alike
  each(id) {
    return this.all().map((p) => p.by[id]).filter(Boolean);
  }

  // the one on the panel that is out, if it is on that
  control(id) {
    const here = this.bay && this.bays[this.bay]?.by[id];
    if (here) {
      return here;
    }
    for (const p of this.all()) {
      if (p.by[id]) {
        return p.by[id];
      }
    }
    return null;
  }

  // a hand turned one: the others of its name go along
  alike(o) {
    for (const q of this.each(o.c.id)) {
      if (q !== o) {
        q.go(o.at);
      }
    }
  }

  // which panel comes out first, and which one a key of the row brings
  first() {
    return 'view';
  }

  leads(to) {
    return to;
  }

  // the panel that is to be out, or null. It slides from under the row of keys over the one that was there
  open(name) {
    if (name === this.bay) {
      return;
    }
    const was = this.bay && this.bays[this.bay];
    const p = name && this.ready(name);
    this.bay = name;
    this.stage.classList.toggle('out', !!name);
    for (const k of this.D.pick.filter((c) => c.to)) {
      this.pick.by[k.id].go(this.leads(k.to) === name ? 1 : 0);
    }
    this.darken();
    this.tell(true);
    const far = -PLATES.bay.h - 2;
    const go = (q, frames, ms, done) => {
      q.fields?.animate([{ opacity: 0 }, { opacity: 1 }], { duration: 160, delay: ms * 0.6, fill: 'backwards' });
      if (reduced || this.resting) {
        done?.();
        return;
      }
      q.canvas.animate(frames, { duration: ms, easing: EASE }).onfinish = () => done?.();
    };
    // the one that leaves takes no presses any more: a quick hand must not switch what it no longer means
    const takes = (q, yes) => { for (const e of [q?.canvas, q?.fields]) { if (e) { e.style.pointerEvents = yes ? '' : 'none'; } } };
    takes(was, false);
    takes(p, true);
    // out of the slot under the keys: what is still above it is not seen
    const out = (mm) => ({ transform: `translateY(calc(var(--k) * ${mm}px))`, clipPath: `inset(calc(var(--k) * ${-mm}px) 0 0 0)` });
    if (p) {
      p.canvas.style.zIndex = 2;
      this.visible(p, !this.resting);
      if (!this.resting) {
        p.now();
      }
      go(p, [out(far), out(0)], was ? 260 : 340, () => { if (was && this.bays[this.bay] !== was) { this.visible(was, false); } });
      if (was) {
        was.canvas.style.zIndex = 1;
        if (reduced) {
          this.visible(was, false);
        }
      }
    } else if (was) {
      go(was, [out(0), out(far)], 300, () => { if (this.bays[this.bay] !== was) { this.visible(was, false); } });
      if (reduced) {
        this.visible(was, false);
      }
    }
    this.mark();
    if (!this.resting) {                               // a real board may ask for a panel while its settings are shut
      this.on.bay?.(name);
    }
  }

  visible(p, on) {
    p.show(on);
    if (p.reach) {
      p.reach.hidden = !on;
    }
    if (p.fields) {
      p.fields.hidden = !on;
    }
  }

  // the four things that take letters: real fields on the dark glass
  fields(p) {
    const c = this.D.data.find((o) => o.id === 'typing');
    const box = p.fields = document.createElement('div');
    box.className = 'typing';
    box.hidden = true;
    this.over(box, c.x - c.w / 2 + 5, PLATES.bay.y + c.y - c.h / 2 + 5, c.w - 10, c.h - 10);
    const { cable } = this;                            // none: the demo's, there is nobody to send them to
    box.innerHTML = c.lines.map(([name, v]) => `<label><span>${name}</span><input name="${name}" ${name === 'PASSWORD' ? 'type="password"' : 'type="text"'} ${cable ? '' : `value="${name === 'WIFI' ? '' : v}" readonly`} spellcheck="false" autocomplete="${name === 'PASSWORD' ? 'new-password' : 'off'}"></label>`).join('')
      + '<p><button class="send">SEND</button><button class="drop">FORGET</button><small role="status"></small></p>';
    box.addEventListener('pointermove', () => this.on.over?.(null));
    box.addEventListener('input', (e) => { e.target.dataset.typed = '1'; });
    box.addEventListener('keydown', (e) => { if (e.key === 'Enter' && e.target.matches('input')) { send(); } });
    const say = (text) => { box.querySelector('small').textContent = text; };
    const send = async () => {
      const typed = Object.fromEntries(this.letters().filter((f) => f.dataset.typed).map((f) => [f.name, f.value.trim()]));
      say(cable ? '...' : 'NO BOARD HERE');
      if (cable && await cable.send(typed, say)) {
        for (const f of this.letters()) {
          delete f.dataset.typed;
          if (f.name === 'PASSWORD') {
            f.value = '';
          }
        }
      }
    };
    box.querySelector('.send').onclick = send;
    box.querySelector('.drop').onclick = () => { if (cable) { cable.drop(this.letters().find((f) => f.name === 'WIFI').value.trim(), say); } else { say('NO BOARD HERE'); } };
    this.stage.append(box);
  }

  /* --- the hand --- */

  hold(p) {
    const c = p.canvas;
    let hand = null;                                   // what the finger holds, and what it does
    let last = null;                                   // the control clicked last: while the mouse stays, its wheel turns it
    const cursor = (o) => { c.style.cursor = !o || o.c.out || !o.kind.hand ? 'default' : o.kind.drags ? (hand ? 'grabbing' : 'grab') : 'pointer'; };
    const at = (o) => (z) => { const [x, y] = p.point(hand.e, z); return [x - o.c.x, y - o.c.y]; };
    c.addEventListener('pointermove', (e) => {
      const o = hand?.o ?? p.under(e);
      if (hand) {
        hand.e = e;
        hand.does.move?.(at(hand.o));
        wake();
      }
      if (o !== last) {
        last = null;
      }
      cursor(o);
      this.on.over?.(o);
      if (reduced) {
        return;
      }
      const [x, y] = p.point(e);
      for (const g of p.controls) {                    // the glasses near it follow
        for (const d of g.domes) {
          const [dx, dy] = [(x - g.c.x) / 60, (y - g.c.y) / 60];
          const near = Math.hypot(dx, dy) < 1.3;
          d.ax = near ? Math.max(-1, Math.min(1, dx)) : 0;
          d.ay = near ? Math.max(-1, Math.min(1, dy)) : 0;
        }
      }
      if (p.controls.some((g) => g.domes.length)) {
        wake();
      }
    });
    c.addEventListener('pointerdown', (e) => {
      const o = p.under(e);
      if (!o || o.c.out || !o.kind.hand || e.button || hand) {
        return;
      }
      const [x, y] = p.point(e, 4);
      const does = o.kind.hand(o, x - o.c.x, y - o.c.y);
      if (!c.isConnected) {                            // CLOSE took the panels away, and the finger's end with them
        does?.up?.();
        return;
      }
      last = o;
      if (does) {
        hand = { o, does, e };
        try { c.setPointerCapture(e.pointerId); } catch { /* a made-up pointer */ }
      }
      cursor(o);
      this.on.over?.(o);
      wake();
    });
    for (const end of ['pointerup', 'pointercancel']) {
      c.addEventListener(end, () => {
        if (hand) {
          const { o, does } = hand;
          hand = null;
          does.up?.();
          cursor(o);
          this.on.over?.(o);
          wake();
        }
      });
    }
    c.addEventListener('pointerleave', () => {
      last = null;
      this.on.over?.(null);
      for (const g of p.controls) {
        for (const d of g.domes) {
          d.ax = d.ay = 0;
        }
      }
      wake();
    });
    // the page scrolls under a knob as anywhere; only the one just clicked is turned by the wheel
    c.addEventListener('wheel', (e) => {
      const o = p.under(e);
      if (o && o === last && o.kind.wheel) {
        e.preventDefault();
        const [x, y] = p.point(e, 4);
        o.kind.wheel(o, e.deltaY < 0 ? 1 : -1, x - o.c.x, y - o.c.y);
        this.on.over?.(o);
        wake();
      }
    }, { passive: false });
  }

  /* --- what a hand did --- */

  onset(o) {
    const { twin } = this;
    const i = o.at;
    const id = o.c.id;
    switch (id) {
      case 'range': twin.set({ range: Number(o.c.steps[i]) }); this.reach(Number(o.c.steps[i])); break;
      case 'map': twin.set({ map: ON(i) }); break;
      case 'labels': twin.set({ labels: i }); break;
      case 'theme': twin.set({ theme: i }); break;
      case 'up': twin.set({ up: i * 15 }); break;
      case 'distance': twin.set({ dist_unit: i }); this.control('near_unit')?.go(i); break;
      case 'altitude': case 'f_alt_unit': twin.set({ alt_unit: i }); this.control(id === 'altitude' ? 'f_alt_unit' : 'altitude')?.go(i); break;
      case 'ground': twin.set({ ground: ON(i) }); break;
      case 'names': twin.names(i); break;
      case 'frames': case 'sweep': twin.opt({ [id]: i }); break;
      case 'f_speed_unit': twin.opt({ speed_unit: i }); break;
      case 'cards': case 'type': case 'block': case 'autopilot': case 'vectors': case 'conflict': case 'lost': case 'beam_step': case 'clock': twin.opt({ [id]: ON(i) }); break;
      case 'temp': case 'pressure': case 'wind': case 'rain': twin.unit({ [id]: i }); this.weather(); break;
      case 'backlight': this.under(i); this.dim(); break;
      case 'night': this.dim(); break;
      case 'warn0': case 'warn1': case 'warn2': case 'warn3': twin.alerts([0, 1, 2, 3].reduce((m, k) => m | (this.step(`warn${k}`) << k), 0)); this.lamps(); break;
      default: this.lamps();
    }
    this.cfg = twin.cfg();
    this.darken();
    this.on.over?.(o);
  }

  onact(o, v) {
    const { c } = o;
    if (c.shut) {
      this.on.close();
    } else if (c.to) {
      const to = this.leads(c.to);
      this.press(this.bay === to ? null : to);
    } else if (c.set === 'look') {
      this.twin.set({ look: LOOKS.indexOf(c.id) });
      this.heard(this.twin.cfg());
    } else if (c.set === 'wxpage') {
      const i = Number(c.id.slice(4));
      this.twin.page(i);
      [0, 1, 2].forEach((k) => this.control(`page${k}`)?.go(k === i ? 1 : 0));
    } else if (c.kind === 'wheels') {
      this.level(c.id === 'highest', v);
    } else if (c.id === 'test') {
      for (const a of this.says.controls) {
        a.test = !!v;
      }
      wake();
    } else if (c.id === 'master') {
      this.acked = true;
      this.lamps();
    }
  }

  of(id) {
    return Object.values(this.D).flat().find((k) => k.id === id);
  }

  // how far this board looks: the made-up sky is as wide as the widest of them
  reach(km) {
    this.km = Math.max(10, km);
    this.on.range?.();
  }

  step(id) {
    const c = this.of(id);
    if (!c) {
      return id.startsWith('arm') ? 1 : 0;             // no breaker for it: the alert is always in
    }
    return this.control(id)?.at ?? (c.kind === 'breaker' && !c.words ? (c.on === false ? 0 : 1) : c.at ?? 0);
  }

  // what is on the screen and the panel under it go together: WEATHER with METEO, the planes' looks with PLANES and FLIGHT.
  // VIEW, LED, DATA and BOARD go with any. This is the panel's key pressed; the search only shows a panel
  press(name) {
    const { twin } = this;
    this.came = false;
    this.before = null;
    const wx = this.cfg.look === WX;
    if ((name === 'meteo' && !wx) || ((name === 'planes' || name === 'flight') && wx)) {
      this.aside = name === 'meteo' ? this.bay : null;
      twin.set({ look: name === 'meteo' ? WX : this.planes });
      this.read(twin.cfg());
    }
    if (name === 'flight' && !twin.picked()) {         // whose instruments? the nearest one's, and the screen says so too
      twin.m._twin_pick(this.nearest()?.icao ?? 0);
      this.sel = twin.picked();
      this.before = this.bay;
      this.came = true;
    }
    this.open(name);
  }

  // the look was changed, by its key here or by a finger on the board's own screen: the panel follows, if one is out
  heard(cfg) {
    const was = this.cfg.look === WX;
    this.read(cfg);
    const wx = cfg.look === WX;
    if (wx === was || !this.bay) {
      return;
    }
    if (wx) {
      this.aside = this.bay;
      this.open('meteo');
    } else if (this.bay === 'meteo') {
      this.open(this.aside && this.aside !== 'meteo' ? this.aside : 'planes');
    }
  }

  // LOWEST and HIGHEST as the board's own SET steps them (core/ui_pages.c fl_step): 0 is ALL
  level(high, d) {
    const o = this.twin.opts;
    let v = ((high ? o.fl_hi : o.fl_lo) || (high ? FL_MAX + 10 : 0)) + d * 10;
    if (v > FL_MAX) {
      v = high ? 0 : FL_MAX;
    } else if (v < 10) {
      v = high ? 10 : 0;
    }
    if (!high && o.fl_hi && v > o.fl_hi) {
      v = o.fl_hi;
    }
    if (high && v && o.fl_lo > v) {
      v = o.fl_lo;
    }
    this.twin.opt(high ? { fl_hi: v } : { fl_lo: v });
    this.control(high ? 'highest' : 'lowest').go(v);
  }

  /* --- what the board says --- */

  // its settings, after a finger on its own screen too: the controls go where it says
  read(cfg) {
    this.cfg = cfg;
    if (cfg.look !== WX) {
      this.planes = cfg.look;                          // the one to come back to from the weather
    }
    const go = (id, i) => this.each(id).forEach((o) => o.go(i));
    LOOKS.forEach((id, i) => go(id, cfg.look === i ? 1 : 0));
    this.ranged(cfg.range);
    go('map', ON(cfg.map));
    go('labels', cfg.labels);
    go('theme', cfg.theme);
    go('up', Math.round(cfg.up / 15) % 24);
    go('distance', cfg.dist_unit);
    go('near_unit', cfg.dist_unit);
    go('altitude', cfg.alt_unit);
    go('f_alt_unit', cfg.alt_unit);
    go('f_speed_unit', cfg.speed_unit);
    go('ground', ON(cfg.ground));
    go('names', cfg.names);
    go('frames', cfg.frames);
    go('sweep', Math.min(2, cfg.sweep));
    for (const id of ['cards', 'type', 'block', 'autopilot', 'vectors', 'conflict', 'lost', 'beam_step', 'clock']) {
      go(id, ON(cfg[id]));
    }
    go('highest', cfg.fl_hi);
    go('lowest', cfg.fl_lo);
    const page = this.twin.m._twin_wx_page();
    [0, 1, 2].forEach((k) => go(`page${k}`, k === page ? 1 : 0));
    this.darken();
  }

  // the knob to the figure nearest what the board has: two fingers on its screen zoom to any
  ranged(range) {
    const steps = this.of('range').steps.map(Number);
    const to = steps.reduce((best, v, i) => (Math.abs(v - range) < Math.abs(steps[best] - range) ? i : best), 0);
    this.each('range').forEach((o) => o.go(to));
    if (range !== this.km) {
      this.reach(range);
    }
  }

  // a panel just made: it is brought to where the board is
  fill(p) {
    for (const id of ['highest', 'lowest']) {
      p.by[id]?.put(0);
    }
    for (const o of p.controls) {
      const u = { temp: 1, pressure: 1, wind: 1, rain: 1 }[o.c.id];
      if (u) {
        o.go(this.twin.units[o.c.id]);
      }
    }
    this.read(this.twin.cfg());
    this.weather();
  }

  night() {                                            // is it after dusk at the board's home now, as the board has it (main.c)
    const home = this.cable?.sky.home;
    return home ? sun(home.lat, home.lon) < -3 : this.wx ? !this.wx.day : false;
  }

  // NIGHT is never brighter than BACKLIGHT: that is where it stops, and OFF is as BACKLIGHT is. Their steps are the same ones
  stop(o, to) {
    return o.c.id === 'night' && to ? Math.max(to, this.step('backlight')) : to;
  }

  // and BACKLIGHT turned down takes it along
  under(i) {
    const o = this.control('night');
    if (o?.at && o.at < i) {
      o.go(i);
    }
  }

  percent(id) {
    return Number(this.of(id).steps[this.step(id)]);
  }

  // after dusk the board takes the dimmer of its two lights
  byNight() {
    return !!this.of('night') && this.step('night') > 0 && this.night() && this.percent('night') < this.percent('backlight');
  }

  // the board's own light, as an eye sees it: half the current is not half as bright
  dim() {
    if (!this.of('backlight')) {
      return;
    }
    const by = this.byNight() ? this.percent('night') : this.percent('backlight');
    this.twin.canvas.style.filter = by >= 100 ? '' : `brightness(${(0.2 + 0.8 * Math.pow(by / 100, 0.6)).toFixed(2)})`;
  }

  dark() {
    const weather = this.cfg.look === WX;
    const out = new Set();
    const put = (when, ...ids) => { if (when) { ids.forEach((id) => out.add(id)); } };
    put(weather, 'range', 'map', 'labels');
    put(!weather, 'page0', 'page1', 'page2');
    put(!this.cfg.map, 'names');
    put(!this.step('arm4'), 'led_near', 'near');
    ['storm', 'press', 'air_bad', 'gamma'].forEach((id, i) => put(!this.step(`warn${i}`), id));
    put(!this.step('turns'), 'turns.inner');
    put(this.byNight(), 'backlight');
    return out;
  }

  // why a control's letters are dark, where the glass does not say it
  why(id) {
    return id === 'backlight' ? 'It is dark at home now: the screen is as NIGHT in VIEW has it.' : '';
  }

  darken() {
    const ids = this.dark();
    this.cable?.mute().forEach((id) => ids.add(id));
    for (const p of this.all()) {
      p.darken(ids);
    }
    this.dim();
  }

  /* --- the lamps --- */

  // what is the matter now: a lamp for each, if its breaker is in
  lamps() {
    const { sky, state } = this;
    const dusk = this.night();
    if (dusk !== this.dusk) {                          // the sun went under, or came up: the other light counts
      this.dusk = dusk;
      this.darken();
    }
    const arm = (i) => this.step(`arm${i}`);
    const near = this.of('led_near') ? Number(this.of('led_near').steps[this.step('led_near')]) * [1, 1.852, 1.609][this.cfg.dist_unit] : 0;
    const on = {
      sos: arm(0) && sky.planes.some((p) => /^7[567]00$/.test(p.squawk)),
      nodata: arm(5) && state.lost,
      inrange: arm(1) && state.inrange, takeoff: arm(2) && state.takeoff, landing: arm(3) && state.landing,
      near: arm(4) && sky.planes.some((p) => !p.ground && sky.far(p) < near),
      storm: arm(6) && this.step('warn0') && (state.storm || this.wx?.warn.storm),
      press: arm(6) && this.step('warn1') && this.wx?.warn.press,
      air_bad: arm(6) && this.step('warn2') && this.wx?.warn.air,
      gamma: 0,
    };
    const caution = ['sos', 'nodata', 'storm', 'press', 'air_bad', 'gamma'];
    if (caution.some((id) => on[id] && !this.says.by[id].at)) {
      this.acked = false;                              // a new one: the master light again, whatever was seen before
    }
    for (const [id, v] of Object.entries(on)) {
      this.says.by[id]?.go(v ? 1 : 0, 4);
    }
    this.lit?.(on);
    const master = !this.acked && caution.some((id) => on[id]);
    this.says.by.master.go(master ? 1 : 0, 1e9);
    this.pick.by.to_data?.warn(!!on.nodata && !this.acked && this.bay !== 'data');
    this.pick.by.to_meteo?.warn(!!(on.storm || on.press || on.air_bad) && !this.acked && this.bay !== 'meteo');
  }

  /* --- the needles --- */

  // four times a second, and at once when a panel comes out
  // its settings are shut, its picture is there: the round's rim still lights, a finger on the picture is still heard of
  doze() {
    if (!this.twin.m) {
      return;
    }
    this.beat++;
    if (this.beat % 2 === 0) {
      this.lamps();
    }
    if (this.cable && this.twin.picked() !== this.dozed) {
      this.dozed = this.twin.picked();
      this.after();
    }
  }

  tell(now) {
    if (!this.deck) {
      return;
    }
    const { twin, sky, state } = this;
    if (!twin.m) {
      return;
    }
    this.beat++;
    const every = (n) => now || this.beat % n === 0;
    if (every(2)) {
      this.lamps();
    }
    if (every(8)) {
      this.says.by.wifi.show({ v: state.lost || state.dbm === null ? -0.02 : (Math.round(state.dbm) + 90) / 60 });
    }
    const sel = twin.picked();
    const plane = sel && sky.planes.find((p) => p.icao === sel);
    if (sel !== this.sel) {                            // a plane picked on the screen: its instruments come by themselves
      this.sel = sel;
      this.after();
      this.chosen(plane);
    }
    this.needles(every, plane);
    wake();
  }

  chosen(plane) {
    if (plane && this.bay !== 'flight') {
      this.before = this.bay;
      this.came = true;
      this.open('flight');
    } else if (!plane && this.came && this.bay === 'flight') {
      this.came = false;
      this.open(this.before);
    }
  }

  // the panel that is out
  needles(every, plane) {
    const { twin, sky, state } = this;
    if (this.bay === 'flight') {
      this.fly(plane || sky.planes[0]);
    } else if (this.bay === 'data' && every(2)) {
      const by = this.bays.data.by;
      by.answer.show({ v: state.lost ? 1 : state.answer / 10, second: (state.second ?? 0) / 10 });
      by.ask0.show({ v: state.lost || state.asking ? 1 : 0 });
      by.ask1.show({ v: twin.asks.weather ? 1 : 0 });
      by.ask2.show({ v: twin.asks.map ? 1 : 0 });
      const [inn, out, seen] = by.traffic.rows;
      inn(String(Math.floor(state.got ?? 482 + state.in)));
      out(String(Math.floor(state.gave ?? 31 + state.in / 14)));
      seen(String(sky.planes.filter((p) => sky.far(p) < this.km).length));
      by.traffic.wake();
    } else if (this.bay === 'board') {
      const by = this.bays.board.by;
      by.utc.show(Date.now());
      const { told, log } = this.cable ?? {};
      const own = this.of('hours').rows;
      [own[0][1], told ? told.version.slice(0, 4) : own[1][1], told ? String(Math.floor((told.ran ?? 0) / 3600)).padStart(5, '0') : own[2][1]].forEach((s, i) => by.hours.rows[i](s));
      if (told) {                                      // how much memory it has, how fast it draws: a line of its log, every 10 s
        by.memory.show({ v: Math.min(1, (log.kb ?? 0) / 160) });
        by.fps?.read({ v: log.fps ?? 0 });
        by.psram?.show({ v: Math.min(1, (log.mb ?? 0) / 8) });
      } else if (every(4)) {
        by.memory.show({ v: ((this.deck.FREE ?? 118) + Math.sin(this.beat / 9) * 5) / 160 });
        by.fps?.read({ v: twin.drawn.length / 2 });
        by.psram?.show({ v: (1.9 + 0.1 * Math.sin(this.beat / 13)) / 8 });
      }
    }
  }

  fly(p, by = this.bays.flight.by) {
    p ??= IDLE;
    const { wind = { kt: 0, from: 0 } } = this.sky;    // the demo's: a board does not say how the wind is up there
    const tas = Math.max(0, p.gs + wind.kt * Math.cos((wind.from - p.track) * RAD));
    const ias = p.ias ? p.ias : p.ground ? p.gs : tas * Math.sqrt(Math.exp(-p.alt / 30000));
    const ms = Math.max(20, tas * 0.5144);
    const bank = p.ground ? 0 : Math.max(-45, Math.min(45, Math.atan(p.turn * RAD * ms / 9.81) / RAD));
    const climb = Math.atan2(p.vs * 0.00508, ms) / RAD;
    const speed = ['KNOTS', 'KM/H', 'MPH'][this.cfg.speed_unit];
    const height = ['FEET', 'METRES'][this.cfg.alt_unit];
    if (this.flown !== `${speed} ${height}`) {         // a scale rolled over: the dials are printed again
      this.flown = `${speed} ${height}`;
      by.f_speed.face(DIALS[speed], speed, '');
      by.f_alt.face(by.f_alt.c.marks, height, '');
      by.f_climb.face(DIALS[height], ...(height === 'FEET' ? ['1000 FT', 'A MINUTE'] : ['METRES', 'A SECOND']));
    }
    const high = height === 'FEET' ? p.alt : p.alt * 0.3048;
    by.f_speed.read({ v: ias * { KNOTS: 1, 'KM/H': 1.852, MPH: 1.15078 }[speed] });
    by.f_alt.show({ v: (high / 10000) % 1, second: (high / 1000) % 1, bug: high / 100000 });
    by.f_horizon.show({ pitch: p.ground ? 0 : climb + 2.2, bank });
    by.f_heading.show({ v: p.track, set: p.turn ? (p.track + Math.sign(p.turn) * 40) % 360 : p.track });
    by.f_climb.read({ v: height === 'FEET' ? p.vs / 1000 : p.vs * 0.00508 });
  }

  // the forecast's own answers, as the board asked for them
  forecast(main, air, past) {
    const now = main.current;
    const h = past?.hourly?.pressure_msl ?? [];
    const uv = main.daily?.time ? now.uv_index : 0;
    this.wx = {
      t: now.temperature_2m, feels: now.apparent_temperature, hum: now.relative_humidity_2m, hpa: now.pressure_msl, ago: h[Math.max(0, h.length - 13)] ?? now.pressure_msl,
      wind: now.wind_speed_10m, from: now.wind_direction_10m, gust: now.wind_gusts_10m, code: now.weather_code, rain: main.hourly.precipitation[0] ?? 0, uv, aqi: air?.current?.european_aqi ?? 0,
      cloud: main.hourly.cloud_cover?.[0], shift: main.utc_offset_seconds ?? 0,
      day: sun(main.latitude, main.longitude) > -0.8, warn: warnings(main, air), ahead: ahead(main, air),
    };
    this.weather();
    this.darken();
    this.lamps();
  }

  weather() {
    const p = this.bays.meteo;
    const w = this.wx;
    if (!p) {
      return;
    }
    const word = (id, auto) => { const c = p.by[id].c; const s = (c.words ?? c.steps)[p.by[id].at]; return s === 'AUTO' ? auto : s; };
    const auto = (unit, else_) => (LANDS[unit].split(' ').includes(this.twin.cc) ? unit : else_);
    const deg = word('temp', auto('F', 'C'));
    const press = word('pressure', auto('INHG', 'HPA'));
    const wind = word('wind', auto('MPH', 'KM/H'));
    const t = (c) => (deg === 'F' ? c * 1.8 + 32 : c);
    const b = (hpa) => hpa * (PRESSURE[press] ?? 1);
    if (this.scales !== `${deg} ${press}`) {
      this.scales = `${deg} ${press}`;
      p.by.t_dial.face(DIALS[deg], deg === 'F' ? '\u00b0F' : '\u00b0C', 'thin: FEELS');
      p.by.baro.face(DIALS[press], { HPA: 'hPa', MMHG: 'mmHg', INHG: 'inHg' }[press], 'mark: 12 H AGO');
    }
    if (!w) {
      return;
    }
    p.by.t_dial.read({ v: t(w.t), second: t(w.feels) });
    p.by.baro.read({ v: b(w.hpa), bug: b(w.ago) });
    p.by.rose.show({ from: w.from, speed: w.wind * SPEED[wind], gusts: w.gust > w.wind + 8 });
    p.by.humid.read({ v: w.hum });
    p.by.rain_tube.show({ v: Math.min(1, w.rain / 8) });
    p.by.aqi.show({ v: w.aqi / 100 });
    p.by.uv.show({ v: w.uv / 11 });
    wake();
  }

  /* --- the search --- */

  look(text) {
    this.find = text.trim();
    this.found = Object.fromEntries(this.deck.BAYS.map((b) => [b, this.find ? this.D[b].filter((c) => fits(c, this.find)).length : 0]));
    const best = this.find && this.best((b) => worth(this.D[b], this.find));
    if (best) {
      this.open(best);
    }
    this.mark();
  }

  best(worth) {
    const top = this.deck.BAYS.reduce((a, b) => (worth(b) > worth(a) ? b : a));
    return worth(top) ? top : null;
  }

  // Enter: the next panel that has some
  lookOn() {
    const some = this.deck.BAYS.filter((b) => this.found?.[b]);
    if (some.length) {
      this.open(some[(some.indexOf(this.bay) + 1) % some.length]);
    }
  }

  // round what was found, and on each key how many its panel has
  mark() {
    if (!this.marks) {
      return;
    }
    const box = (c, p) => { const [x0, y0, x1, y1] = this.control(c.id).kind.hit(c); return `<rect x="${p.x + c.x + x0 - 1}" y="${p.y + c.y + y0 - 1}" width="${x1 - x0 + 2}" height="${y1 - y0 + 2}" rx="1.5"/>`; };
    let s = '';
    if (this.find) {
      for (const [name, p] of [['says', PLATES.says], ['hands', PLATES.hands], ...Object.entries(this.deck.BESIDE ?? {}), [this.bay, PLATES.bay]]) {
        s += (this.D[name] ?? []).filter((c) => fits(c, this.find) && this.control(c.id)).map((c) => box(c, p)).join('');
      }
      for (const c of this.D.pick.filter((k) => k.to && this.found[this.leads(k.to)])) {
        s += `<circle cx="${c.x + 11.6}" cy="${PLATES.pick.y + c.y}" r="3.1"/><text x="${c.x + 11.6}" y="${PLATES.pick.y + c.y + 1.45}">${this.found[this.leads(c.to)]}</text>`;
      }
    }
    this.marks.innerHTML = s;
    if (s && !reduced) {
      this.marks.animate([{ opacity: 0 }, { opacity: 0, offset: 0.6 }, { opacity: 1 }], { duration: 420 });
    }
  }

  // the words for the card beside a control
  words(o) {
    const { c } = o;
    const word = c.kind === 'wheels' ? (o.at ? `FL${o.words(o.at)}` : 'ALL') : c.kind === 'gyro' ? (o.at ? `${o.at * 15}\u00b0` : 'NORTH') : c.kind === 'breaker' && !c.words ? (o.at ? 'IN' : 'OUT') : c.words?.[o.at] ?? (Array.isArray(c.steps) ? c.steps[o.at] : '');
    const ties = this.deck.LINKS.filter(([from, to]) => from === c.id || to.includes(c.id)).map((l) => l[2]);
    return { name: nameOf(c), word, why: o.dead ? this.why(c.id) : '', says: c.says, ties: [...new Set(ties)] };
  }

  // the board is closed: nothing is drawn, all of it is kept for the next time; after a while without its pictures
  rest(on) {
    this.resting = on;
    clearTimeout(this.sleeps);
    if (on) {
      this.sleeps = setTimeout(() => this.all().forEach((p) => p.sleep()), SLEEP_MS);
    }
    for (const p of this.fixed) {
      p.show(!on);
    }
    if (on) {
      this.twin.canvas.style.filter = '';              // the tile's picture is as bright as any
    } else {
      this.dim();
    }
    if (this.bay) {
      this.visible(this.bays[this.bay], !on);
    }
  }

  free() {
    for (const p of this.all()) {
      p.free();
      p.reach?.remove();
      p.fields?.remove();
    }
    this.marks?.remove();
    this.input?.remove();
  }
}

// the board's own rules (core/wx_alert.c): the worst of now and of the 12 hours ahead
const TO = 13;
function warnings(main, air) {
  const worst = ahead(main, air);
  return { storm: worst.gust >= 75 || main.current.weather_code >= 95 || main.hourly.weather_code.slice(0, TO).some((c) => c >= 95), press: worst.press >= 6, air: worst.air >= 60 };
}
function ahead(main, air) {
  const h = main.hourly;
  const now = main.current;
  return {
    gust: Math.max(now.wind_gusts_10m, ...h.wind_gusts_10m.slice(0, TO)),
    press: Math.max(0, ...h.pressure_msl.slice(1, TO).map((p) => Math.abs(p - now.pressure_msl))),
    air: Math.max(air?.current?.european_aqi ?? 0, ...(air?.hourly?.european_aqi ?? []).slice(0, TO)),
  };
}

// how high the sun is there now, degrees: near enough for a lamp
function sun(lat, lon, now = Date.now()) {
  const d = now / 864e5 - 10957.5;
  const g = (357.53 + 0.98560028 * d) * RAD;
  const l = (280.46 + 0.98564736 * d + 1.915 * Math.sin(g) + 0.02 * Math.sin(2 * g)) * RAD;
  const dec = Math.asin(Math.sin(23.44 * RAD) * Math.sin(l));
  const ra = Math.atan2(Math.cos(23.44 * RAD) * Math.sin(l), Math.cos(l));
  const h = (280.4606 + 360.9856473 * d + lon) * RAD - ra;
  return Math.asin(Math.sin(lat * RAD) * Math.sin(dec) + Math.cos(lat * RAD) * Math.cos(dec) * Math.cos(h)) / RAD;
}

export { made, look };
