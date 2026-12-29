// The boards under the map, a tile each: its picture and little more. SETTINGS opens one across the page, its panel round
// the picture (cockpit/) or, for a board no panel is drawn for, its settings beside it; the others go under it. So for one
// board and for five.
import { W, PLATES, HIGH } from './cockpit/plates.js';
import { P, load, make, idle } from './cockpit/index.js';

const CHOICE = 'owlos.panel';                          // how the visitor likes the panels: colours, night, sound, two across
const PHOTO = { top: 34, right: 78, bottom: 24, left: 100, w: 522 };   // the photo of a CYD round the screen: where the glass lies in img/board-35.png, index.html's border-image
const CASE = { round: 1 / 59, paper: 1 / 68 };         // the case round the other glasses, a part of the picture's width
// a 2.8" CYD in its photo is 429 pixels wide at one to one and 858 at two: that is a tile's picture, and an open board's
const TILE = [429, 276];
const BIG = [858, 551];
const GAP = 16;
const ROOM = 1700;                                     // two open boards side by side: in a narrower window the letters could not be read
const LEAST = 980;                                     // and in one narrower than this those of one: the settings beside it then
const SIDE = 400;                                      // how wide those are, with the gap
const KEYS = 80;                                       // the e-paper's keys and the gap before them (flow.js paperKeys)
const MOVE = { duration: 420, easing: 'cubic-bezier(0.3, 0.9, 0.3, 1)' };
const CLOSE = '<svg viewBox="0 0 12 12" aria-hidden="true"><path d="M2 2l8 8M10 2l-8 8" /></svg>';
const STYLES = { ours: ['BLUE', '#152a4c'], teal: ['TEAL', '#2f6d6e'], grey: ['GREY', '#3f4143'], brown: ['BROWN', '#705a48'] };   // cockpit/styles.js

const still = matchMedia('(prefers-reduced-motion: reduce)').matches;
const round2 = (v) => Math.round(v * 100) / 100;
const wide = () => document.documentElement.clientWidth;
const spot = (el) => { const r = el.getBoundingClientRect(); return { x: r.left + scrollX, y: r.top + scrollY, w: r.width }; };

/* a board in the list. it has what a window of the desk has (win.js), as far as the page asks a board's */
class Tile {
  constructor(tiles, id, title, { onFront = () => {}, onClose = () => {}, source = () => ({}) }) {
    Object.assign(this, { tiles, id, onFront, onClose, source, maxed: false, open: false, quiet: false, kind: null, panel: null, stage: null, making: null, awake: null, frame: '', glass: null });
    this.root = document.createElement('section');
    this.root.className = 'b';
    this.root.hidden = true;
    this.root.innerHTML = `<h3 class="bhead"><span class="bname"></span><span class="bair onair"></span><span class="bstate"></span><button class="winbtn close" title="Close" aria-label="close">${CLOSE}</button></h3><div class="bbody"></div>`;
    this.bar = this.root.querySelector('.bhead');
    this.body = this.root.querySelector('.bbody');
    this.setTitle(title);
    this.root.addEventListener('pointerdown', () => this.front(), true);
    for (const name of ['pointerdown', 'keydown']) {   // one that came by itself (quiet): a hand is on it now
      this.root.addEventListener(name, () => { this.quiet = false; }, true);
    }
    this.root.addEventListener('pointerenter', () => {   // it may be opened in a moment
      if (this.panel && !this.open) {
        P.paintAhead(this.panel.fixed);
      }
    });
    this.root.querySelector('.close').addEventListener('click', () => this.hide());
  }

  q(selector) {
    return this.root.querySelector(selector);
  }

  get screen() {
    return this.source().screen;
  }

  setTitle(text) {
    this.root.querySelector('.bname').textContent = text;
  }

  setState(tone, text) {
    const el = this.root.querySelector('.bstate');
    if (el.textContent !== text) {
      el.textContent = text;
    }
    for (const t of ['good', 'warn', 'bad']) {
      this.root.classList.toggle(t, t === tone);
    }
  }

  show() {
    if (this.root.hidden) {
      this.root.hidden = false;
      this.tiles.arrange();
    }
  }

  hide() {
    if (this.open) {
      this.tiles.turn(this, false);
    }
    this.root.hidden = true;
    this.tiles.arrange();
    this.onClose();
  }

  front() {
    for (const t of this.tiles.all.values()) {
      t.root.classList.toggle('active', t === this);
    }
    this.onFront();
  }

  // the board has another twin now, or is gone: its panel was for the old one
  drop() {
    this.making = null;
    if (this.panel) {
      this.panel.rest(true);
      this.panel.from.end?.();
      this.panel.free();
      this.panel = null;
      this.awake = null;
    }
    this.stage?.remove();
    this.stage = null;
  }
}

export class Tiles {
  // add: the last tile's press
  constructor(el, { add }) {
    Object.assign(this, { el, all: new Map(), opened: [], over: null, waits: 0, k: 3, choice: { style: 'ours', night: false, sound: true, two: false } });
    try {
      Object.assign(this.choice, JSON.parse(localStorage.getItem(CHOICE) ?? '{}'));
    } catch (e) {
      console.warn(e);
    }
    this.add = document.createElement('button');
    this.add.className = 'badd';
    this.add.textContent = '+ ADD A BOARD';
    this.add.addEventListener('click', add);
    this.add.hidden = !('serial' in navigator);
    this.keys = this.panelKeys();
    this.card = document.createElement('div');
    this.card.id = 'cockpitsays';
    this.card.hidden = true;
    document.body.append(this.card);
    addEventListener('resize', () => this.arrange(true));
    this.was = performance.now();
    setInterval(() => this.world(), 250);
    this.dark();
  }

  get(id) {
    return this.all.get(id);
  }

  make(id, title, options) {
    const t = new Tile(this, id, title, options);
    this.all.set(id, t);
    return t;
  }

  remove(id) {
    const t = this.all.get(id);
    if (t) {
      this.opened = this.opened.filter((o) => o !== t);
      t.drop();
      t.root.remove();
      this.all.delete(id);
      this.arrange();
    }
  }

  /* --- the panels, made when one is wanted or while nobody waits --- */

  // false: this board has no panel here, or this browser none at all: its settings beside its picture
  async prepare(t) {
    t.making ??= this.build(t).catch((e) => {
      console.warn(e);
      return false;
    });
    const making = t.making;
    const ok = await making;
    return ok && t.making === making;
  }

  async build(t) {
    const from = t.source();
    if (!t.kind || !from.screen.m?._twin_panel || !(await load(this.choice, () => this.k))) {   // a twin of a version before the panels says nothing to one
      return false;
    }
    this.sounds();
    const stage = document.createElement('div');
    stage.className = 'stage';
    const panel = await make(t.kind, stage, {
      ...from,
      on: { close: () => this.turn(t, false), over: (o) => this.says(t, o), bay: () => { this.atBoard(t); this.sight(t); }, range: () => {} },
    });
    if (t.source().screen !== from.screen) {           // another twin came meanwhile
      panel.from.end?.();
      panel.free();
      return false;
    }
    panel.rest(true);
    t.stage = stage;
    t.panel = panel;
    if (from.screen.wx) {
      panel.forecast(...from.screen.wx);
    }
    from.screen.onWeather = (...all) => t.panel?.forecast(...all);
    panel.ready(panel.first());
    await P.warm();
    this.rest(t, panel);
    return true;
  }

  // the panels nobody has asked for yet, one at a time while nobody waits: then any slides out at once
  async rest(t, panel) {
    for (const bay of panel.deck.BAYS) {
      await idle();
      if (t.panel !== panel) {
        return;
      }
      panel.ready(bay);
    }
    await P.warm();
    await P.warm(true);
  }

  // its tile is on the page: its panel is made before it is asked for
  async early(t) {
    if (t.kind && !t.panel && wide() >= LEAST) {
      await new Promise((go) => {
        if ('requestIdleCallback' in window) {
          requestIdleCallback(go, { timeout: 4000 });
        } else {
          setTimeout(go, 1500);
        }
      });
      await this.prepare(t);
    }
  }

  async sounds() {
    if (!this.sound) {
      const { sound, ready } = await import('./cockpit/sound.js');
      this.sound = sound;
      sound.on = this.choice.sound;
      ready().catch((e) => console.warn('no sounds', e));
    }
  }

  /* --- where everything is --- */

  shown() {
    return [...this.all.values()].filter((t) => !t.root.hidden);
  }

  // is there room for a panel round a picture
  get roomy() {
    return wide() >= LEAST;
  }

  pair(all = wide()) {
    return this.choice.two && all >= ROOM;
  }

  dress(t) {
    const rigged = t.open && !!t.panel && !!t.glass;   // no glass: it is off its cable, and says so instead
    t.root.classList.toggle('open', t.open);
    t.root.classList.toggle('rigged', rigged);
    const slot = t.q('.glrow');
    if (t.glass && rigged && t.glass.parentElement !== t.stage) {
      t.stage.append(t.glass);
    } else if (t.glass && slot && !rigged && t.glass.parentElement !== slot) {
      slot.prepend(t.glass);
    }
    if (rigged && t.stage.parentElement !== t.root) {
      t.bar.after(t.stage);
    } else if (!rigged) {
      t.stage?.remove();
    }
    const side = t.q('.side');
    if (side) {
      side.hidden = !t.open || rigged;
    }
    if (t.panel && t.awake !== rigged) {
      t.awake = rigged;
      t.panel.rest(!rigged);
    }
    this.atBoard(t);
  }

  // its BOARD panel is out: its firmware and its name can be changed in the line over it (flow.js boardWords)
  atBoard(t) {
    t.root.classList.toggle('atboard', t.panel?.bay === 'board');
  }

  // the picture as big as its place lets it be, with what is round it
  size(t, across, high) {
    const { screen: s, glass } = t;
    if (!glass || !s?.m) {
      return;
    }
    const photo = t.frame === 'yellow';
    const ring = CASE[t.frame] ?? 0;
    const px = photo ? (PHOTO.left + PHOTO.right) / PHOTO.w : 2 * ring;
    const py = photo ? (PHOTO.top + PHOTO.bottom) / PHOTO.w : 2 * ring;
    let k = Math.min(across / (s.w * (1 + px)), high / (s.h + s.w * py));
    const one = Math.floor(k * devicePixelRatio + 0.02) / devicePixelRatio;
    if (!photo && one && k / one < 1.12) {             // nearly one to one: then one to one, every pixel as the board has it
      k = one;
    }
    s.size(k);
    if (ring) {
      glass.style.setProperty('--ring', `${round2(s.w * k * ring)}px`);   // the case round the glass, and the rim that lights: 5 of the glass's own pixels
      glass.style.setProperty('--band', `${round2(5 * k)}px`);
    }
    if (photo) {
      const f = s.w * k / PHOTO.w;
      glass.style.borderWidth = [PHOTO.top, PHOTO.right, PHOTO.bottom, PHOTO.left].map((v) => `${round2(v * f)}px`).join(' ');
    }
  }

  // pulled: the window is on its way to a size
  arrange(pulled) {
    const list = this.shown();
    const all = wide();
    this.opened = this.opened.filter((t) => list.includes(t));
    const two = this.pair(all) && list.length > 1;
    const half = Math.min(1388, 2 * Math.floor((all - 32 - GAP) / 4));   // even: then each of its two columns is whole pixels too
    const k = this.k = this.pair(all) ? half / W : Math.min(BIG[0] / PLATES.stand.w, (all - 32) / W);
    const whole = two ? 2 * half + GAP : W * k;
    P?.scale(k, pulled);
    const { el } = this;
    el.hidden = !list.length;
    el.style.setProperty('--k', k);
    el.style.width = `${Math.round(whole)}px`;
    el.style.marginLeft = `${Math.round((all - whole) / 2)}px`;   // whole pixels: the letters on the plates are drawn for them
    el.classList.toggle('single', list.length === 1);
    el.classList.toggle('two', two);
    for (const t of list) {
      this.dress(t);
    }
    // the open ones first, in the order they were opened: what is open never moves for the next
    const order = [...this.opened, ...list.filter((t) => !t.open)].map((t) => t.root).concat(list.length > 1 ? [this.add] : []);
    if (order.length !== el.children.length || order.some((e, i) => el.children[i] !== e)) {
      el.replaceChildren(...order);
    }
    for (const t of list) {
      if (t.open && t.panel) {
        this.size(t, PLATES.stand.w * k, t.frame === 'yellow' ? BIG[1] / BIG[0] * PLATES.stand.w * k : PLATES.stand.h * k);   // the photo's own clear edge may go over
        t.stage.style.marginTop = '';
        const y = t.stage.getBoundingClientRect().top + scrollY;
        t.stage.style.marginTop = `${round2(Math.ceil(y) - y)}px`;
        continue;
      }
      const has = t.root.clientWidth - 18 - (t.q('.pkeys') && all > 600 ? KEYS : 0);
      if (t.open) {
        this.size(t, all >= LEAST ? has - SIDE : has, Math.max(BIG[1], innerHeight * 0.78));
      } else {
        const [w, h] = list.length === 1 ? BIG : TILE;
        this.size(t, Math.min(has, w), h * Math.min(1, has / w));
      }
    }
    this.keysShow();
  }

  // a board opens or closes: every picture goes from where it was to where it is now, the plates come out from under it
  async turn(t, open) {
    if (open === t.open) {
      return;
    }
    if (open && t.kind && wide() >= LEAST && !t.panel) {   // not ready yet: it opens as soon as it is
      if (t.waits) {
        return;
      }
      t.waits = true;
      t.root.classList.add('waits');
      await this.prepare(t);
      t.waits = false;
      t.root.classList.remove('waits');
      if (t.root.hidden || !this.all.has(t.id) || t.open || !t.glass) {
        return;
      }
    }
    t.front();
    const was = new Map(this.shown().filter((o) => o.glass).map((o) => [o, spot(o.glass)]));
    const typed = t.root.contains(document.activeElement) && document.activeElement.matches(':focus-visible');
    t.open = open;
    this.opened = open ? [...this.opened, t] : this.opened.filter((o) => o !== t);
    this.says(t, null);
    this.arrange();
    const c = open ? t.panel : null;
    c?.fixed.forEach((p) => p.now());
    if (!still) {
      for (const [o, from] of was) {
        const to = spot(o.glass);
        if (from.x !== to.x || from.y !== to.y || from.w !== to.w) {
          o.glass.animate([{ transformOrigin: '0 0', transform: `translate(${from.x - to.x}px, ${from.y - to.y}px) scale(${from.w / to.w})` }, { transformOrigin: '0 0', transform: 'none' }], MOVE);
        }
      }
      if (c) {
        const slide = (p, x, y, delay) => p.canvas.animate([{ transform: `translate(calc(var(--k) * ${x}px), calc(var(--k) * ${y}px))`, opacity: 0 }, { opacity: 1, offset: 0.2 }, { transform: 'none', opacity: 1 }], { ...MOVE, delay, fill: 'backwards' });
        slide(c.says, PLATES.says.w, 0, 200);
        slide(c.hands, -PLATES.hands.w, 0, 200);
        c.beside.forEach((p, i) => slide(p, i ? -p.w : p.w, 0, 120));
        slide(c.pick, 0, -PLATES.pick.h, 380);
        c.input?.animate([{ opacity: 0 }, { opacity: 1 }], { duration: 200, delay: 700, fill: 'backwards' });
      }
    }
    if (c && !c.bay) {
      const first = t.source().first?.() ?? c.first();
      setTimeout(() => {
        if (t.open && t.panel === c && !c.bay) {
          c.open(first);
        }
      }, still ? 0 : 620);
    }
    if (typed) {                                       // a keyboard goes on where the hand is now
      (open ? t.q('.reach button, .sfind') : t.q('.set'))?.focus({ preventScroll: true });
    }
    t.source().turned?.(open, !!c);
    this.sight(t);
  }

  // so far down that all of the open board is on the page, or if it is taller, its lower end. one nobody asked for
  // (quiet) leaves the page where it is
  sight(t) {
    if (t.quiet) {
      return;
    }
    const rigged = t.open && t.panel;
    const r = (rigged ? t.stage : t.root).getBoundingClientRect();
    const end = rigged ? r.top + this.k * HIGH : Math.min(r.bottom, r.top + innerHeight);   // where it will end: the bay may still be on its way
    const top = document.getElementById('bar').offsetHeight + 4 + (rigged ? t.bar.offsetHeight + 8 : 0);
    const d = end > innerHeight - 2 && end - r.top < innerHeight - top ? end - innerHeight + 2 : r.top < top || end > innerHeight - 2 ? (rigged ? end - innerHeight + 2 : r.top - top) : 0;
    if (Math.abs(d) > 1) {
      scrollBy({ top: Math.round(d), behavior: still ? 'auto' : 'smooth' });
    }
  }

  // what the control under the mouse does, on a card beside it
  says(t, o) {
    const { card } = this;
    clearTimeout(this.waits);
    if (!o) {
      this.over = null;
      card.hidden = true;
      return;
    }
    const put = () => {
      if (!t.panel || !t.open) {
        return;
      }
      const w = t.panel.words(o);
      card.replaceChildren();
      const line = (tag, text) => { const e = document.createElement(tag); e.textContent = text; card.append(e); };
      line('b', w.name);
      line('span', w.word ? ` ${w.word}` : '');
      if (w.why) {
        line('em', w.why);
      }
      line('p', w.says);
      if (w.ties.length) {
        line('i', w.ties.join('. '));
      }
      card.hidden = false;
      const c = o.plate.canvas.getBoundingClientRect();
      const k = c.width / o.plate.w;
      const [x0, y0, x1, y1] = o.kind.hit(o.c).map((v, i) => (v + (i % 2 ? o.c.y : o.c.x)) * k + (i % 2 ? c.top : c.left));
      const r = card.getBoundingClientRect();
      const y = y0 - r.height - 12 > 40 ? y0 - r.height - 12 : y1 + 12;
      card.style.transform = `translate(${Math.round(Math.max(8, Math.min(innerWidth - r.width - 24, (x0 + x1) / 2 - r.width / 2)))}px, ${Math.round(y)}px)`;
    };
    if (this.over === o && !card.hidden) {
      put();
    } else {                                           // a mouse on its way somewhere is not asking
      this.over = o;
      card.hidden = true;
      this.waits = setTimeout(put, 350);
    }
  }

  /* --- as the visitor likes them: in the line over the first open board --- */

  panelKeys() {
    const box = document.createElement('span');
    box.className = 'bkeys';
    box.setAttribute('role', 'group');
    box.setAttribute('aria-label', 'how the panel looks');
    box.innerHTML = `${Object.entries(STYLES).map(([id, [name, paint]]) => `<button class="paint" data-style="${id}" style="--paint: ${paint}" title="${name}" aria-label="the panel ${name.toLowerCase()}"></button>`).join('')}
      <button data-key="night" title="The panel by day or by night">NIGHT</button><button data-key="sound" title="The clicks of its switches">SOUND</button><button data-key="two" title="Two open boards side by side">2 ACROSS</button>`;
    box.addEventListener('click', (e) => {
      const b = e.target.closest('button');
      if (!b) {
        return;
      }
      const { choice } = this;
      if (b.dataset.style) {
        choice.style = b.dataset.style;
      } else {
        choice[b.dataset.key] = !choice[b.dataset.key];
      }
      try {
        localStorage.setItem(CHOICE, JSON.stringify(choice));
      } catch (err) {
        console.warn(err);
      }
      if (this.sound) {
        this.sound.on = choice.sound;
      }
      P?.dress({ style: choice.style, night: choice.night });
      this.dark();
      if (b.dataset.key === 'two') {
        this.arrange();
        this.sight(this.opened[0]);
      }
      this.keysShow();
    });
    return box;
  }

  dark() {
    this.el.classList.toggle('dark', this.choice.night);
  }

  keysShow() {
    const { keys, choice } = this;
    const first = this.opened.find((t) => t.panel);
    if (!first) {
      keys.remove();
      return;
    }
    if (keys.parentElement !== first.bar) {
      first.q('.close').before(keys);
    }
    for (const b of keys.children) {
      b.setAttribute('aria-pressed', String(b.dataset.style ? b.dataset.style === choice.style : !!choice[b.dataset.key]));
    }
    keys.querySelector('[data-key="two"]').hidden = wide() < ROOM;
  }

  /* --- four times a second --- */

  world() {
    const now = performance.now();
    const dt = Math.min(2, (now - this.was) / 1000);
    this.was = now;
    for (const t of this.all.values()) {
      const { panel, screen } = t;
      const { demo } = t.source();
      if (!panel) {
        demo?.step(dt);
        continue;
      }
      panel.from.step(dt);
      if (t.root.hidden) {
        continue;
      }
      if (t.open) {
        panel.tell();
      } else {
        panel.doze();
      }
      screen.wxAlso = t.open && ['meteo', 'sky', 'alarm'].includes(panel.bay);   // its instruments are out: the forecast for them
      screen.every = t.open && t.frame === 'bezel' ? 32 : 66;   // the tube's beam, looked at: as smooth as on the board
    }
  }
}
