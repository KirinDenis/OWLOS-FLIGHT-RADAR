// The map on top of the page (map/, in its frame): what the page tells it and what it answers. The board on show
// gives it its home, its planes, its ships and the plane picked on it; the console's map commands go to it and come
// back as lines. The board's desk (the big face's, firmware/main/deskpic.c) is told it too: its 3D MAP TO BOARD comes back
// as a picture to send. Messages only between this page and the frame, from the same origin.
// km in one of a board's distance units: DIST_KM, DIST_NM, DIST_MI (core/ui.c TO_KM)
const TO_KM = [1, 1.852, 1.609344];

export class MapLink {
  constructor(frame, box) {
    this.frame = frame;
    this.box = box;                                     // the frame's box: over the whole window while the map is full
    this.ready = false;
    this.last = { board: null, planes: null, ships: null, sel: null, deskpic: null };   // said again once the map listens
    this.asked = new Map();
    this.n = 0;
    this.onConsole = null;                              // Ctrl+` pressed in the map: the page's console, opened or put away
    this.onPick = null;                                 // a plane picked on the map by a hand (its hex), or let go (null)
    this.onDeskSend = null;                             // the map's 3D MAP TO BOARD: { frame, w, h, day, m, perKm, grid } for the board
    this.onDeskOff = null;                              // and its TAKE IT OFF
    const bar = document.getElementById('bar');          // the page's top line: the full map starts under it, as tall as it is now
    if (bar) {
      new ResizeObserver(() => document.documentElement.style.setProperty('--barh', `${bar.offsetHeight}px`)).observe(bar);
    }
    window.addEventListener('message', (e) => this.heard(e));
    // the map may have said ready before this page listened (its frame loads on its own): asked again now
    frame.contentWindow?.postMessage({ type: 'hello' }, location.origin);
    document.addEventListener('keydown', (e) => {
      if (e.key === 'Escape' && this.box.classList.contains('full') && e.target.tagName !== 'INPUT') {
        this.say({ type: 'full', on: false });          // Esc in the page, not in the map: the map back in the page too
        this.setFull(false);
      }
    });
  }

  heard(e) {
    const m = e.data;
    if (e.source !== this.frame.contentWindow || e.origin !== location.origin || !m || typeof m !== 'object') {
      return;
    }
    if (m.type === 'ready') {
      this.ready = true;
      for (const key of ['board', 'planes', 'ships', 'sel', 'deskpic']) {
        this.say(this.last[key] ?? (key === 'board' ? { type: 'board', home: null } : null));
      }
    } else if (m.type === 'full') {
      this.setFull(!!m.on);
    } else if (m.type === 'console') {
      this.onConsole?.();
    } else if (m.type === 'pick') {
      const hex = typeof m.hex === 'string' && /^[0-9a-f]{6}$/.test(m.hex) ? m.hex : null;
      this.last.sel = { type: 'sel', hex };             // the board's pick now: a map that loads again hears it
      this.onPick?.(hex);
    } else if (m.type === 'deskpic-send' && m.p && m.p.frame instanceof Uint8Array) {
      this.onDeskSend?.(m.p);
    } else if (m.type === 'deskpic-off') {
      this.onDeskOff?.();
    } else if (m.type === 'reply') {
      const done = this.asked.get(m.id);
      if (done) {
        this.asked.delete(m.id);
        done(m);
      }
    }
  }

  say(m) {
    if (m && this.ready && this.frame.contentWindow) {
      this.frame.contentWindow.postMessage(m, location.origin);
    }
  }

  // kept, so a map that comes later (or again) hears it too
  keep(key, m) {
    this.last[key] = m;
    this.say(m);
  }

  // the board on show: its home and range ({ lat, lon, range, dist_unit }, as its CFG line says them), or none
  board(home) {
    const now = this.last.board?.home;
    const km = home && Number.isFinite(home.range) ? home.range * (TO_KM[home.dist_unit] ?? 1) : null;   // said in its unit: the map's is km
    if (home && now && home.lat === now.lat && home.lon === now.lon && km === now.range) {
      return;
    }
    if (!home && !now && this.last.board) {
      return;
    }
    this.keep('board', { type: 'board', home: home ? { lat: home.lat, lon: home.lon, range: km } : null });   // range: km, the map as wide
    if (!home) {
      this.last.planes = this.last.ships = this.last.sel = null;
    }
  }

  // its planes, as its OWLOS PLANE lines said them (fr24: from Flightradar24, which answers every 20 s or more); its
  // ships, its OWLOS SHIP lines; the plane picked on it
  planes(list, fr24 = false) {
    this.keep('planes', { type: 'planes', list, at: Date.now(), fr24 });
  }

  ships(list) {
    this.keep('ships', { type: 'ships', list, at: Date.now() });
  }

  sel(hex) {
    this.keep('sel', { type: 'sel', hex });
  }

  // the desk of the board on show, as it said it (link.js deskSize: { w, h, room, kept }), or none; and how a wallpaper
  // sent to it goes: { state: 'sending', got, of }, { state: 'done', kept, why }, { state: 'failed', why }, { state: 'off' }
  deskpic(desk) {
    this.keep('deskpic', { type: 'deskpic', desk: desk ?? null });
  }

  deskState(m) {
    this.say({ type: 'deskpic-state', ...m });
  }

  // the map over the whole window but the bar: the frame's box fixed under it, the page still beneath
  setFull(on) {
    this.box.classList.toggle('full', on);
    document.body.classList.toggle('mapfull', on);
  }

  // a console command: its answer { code, lines: [[text, kind]], data }, or a word that the map is not there
  cmd(args) {
    if (!this.ready) {
      return Promise.resolve({ code: 1, lines: [['the map has not come yet', 'err']] });
    }
    const id = ++this.n;
    return new Promise((resolve) => {
      const late = setTimeout(() => {
        this.asked.delete(id);
        resolve({ code: 1, lines: [['the map did not answer', 'err']] });
      }, 15000);
      this.asked.set(id, (m) => {
        clearTimeout(late);
        resolve(m);
      });
      this.say({ type: 'cmd', id, args });
    });
  }
}
