// One board on one cable: the lines of firmware/main/console.h over Web Serial.

const within = (promise, ms) => Promise.race([promise, new Promise((r) => {
  setTimeout(r, ms);
})]);

/* the link on each port: a port left open by a try that failed must be let go, or it stays busy */
const links = new WeakMap();

/* what a serial line can say and still go on: the read breaks, a new reader carries on. a board
 * restarting is full of them, a CP210x reports them, a CH340 hardly ever */
const LINE_ERRORS = ['BreakError', 'BufferOverrunError', 'FramingError', 'ParityError'];

/* a write the cable has not taken in this long is dropped. a USB chip that stopped answering would
 * otherwise hold the port's writer for ever, and a port with a writer on it can never close again */
const WRITE_MS = 2000;

/* zlib's CRC-32, the board's esp_rom_crc32_le(0, ...): each line of a wallpaper carries it, the UART garbles one now
 * and then */
const CRC = new Uint32Array(256);
for (let n = 0; n < 256; n++) {
  let c = n;
  for (let k = 0; k < 8; k++) {
    c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  }
  CRC[n] = c >>> 0;
}
const crc32 = (b) => {
  let c = 0xffffffff;
  for (let i = 0; i < b.length; i++) {
    c = CRC[(c ^ b[i]) & 255] ^ (c >>> 8);
  }
  return ((c ^ 0xffffffff) >>> 0).toString(16).padStart(8, '0');
};
const base64 = (b) => btoa(String.fromCharCode(...b));
const unbase64 = (s) => {
  try {
    return Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
  } catch {
    return new Uint8Array(0);                          // garbled on the way: its CRC is another then
  }
};
const PART = 720;                                  /* a wallpaper's bytes a line: 960 of base64, the console takes 1023 */

export class Link {
  constructor(port) {
    this.port = port;
    this.encoder = new TextEncoder();
    this.lines = [];
    this.writing = Promise.resolve();
    this.onLine = null;                                // every line, the log too
    this.onSent = null;                                // every line the page sends
    this.onLost = null;
    this.bytes = 0;                                    // all that came, lines or not
    this.attached = false;                             // a board of ours, sending its planes
    this.ended = false;                                // nothing more comes from the port
    this.pages = {};                                   // keepPage's, by their word
    this.setTexts = new Map();                         // keepSet's, by who sends them
  }

  async open() {
    await links.get(this.port)?.close();
    links.set(this.port, this);
    try {
      await this.port.open({ baudRate: 115200, bufferSize: 65536 });
    } catch (e) {
      const why = new Error(`The port did not open (${e.message}). Another tab or program may have it: the previous page, a serial monitor. Or its USB chip stopped answering: take the cable out and put it back`);
      why.notOpened = true;
      throw why;
    }
    this.opened = true;
    // the browser opens a port with DTR and RTS both on. RTS goes off first, then DTR: on the usual
    // two-transistor circuit EN is never pulled low that way, and on the chip's own USB the line state
    // never passes through "reset". so opening does not restart the board. DTR first did, on every
    // open, and on the chip's own USB under Windows, whose driver may not send an RTS change alone
    // (esptool works round it), it could hold the chip in reset: a dark screen until the cable came out
    await within(this.port.setSignals({ requestToSend: false }), 1000);
    await within(this.port.setSignals({ dataTerminalReady: false }), 1000);
    this.pumping = this.pump();
  }

  async pump() {
    const decoder = new TextDecoder();
    let text = '';
    while (this.port.readable && !this.closing) {
      this.reader = this.port.readable.getReader();
      try {
        for (;;) {
          const { value, done } = await this.reader.read();
          if (done) {
            this.closing = true;
            break;
          }
          this.bytes += value.length;
          text += decoder.decode(value, { stream: true });
          let i;
          while ((i = text.indexOf('\n')) >= 0) {
            /* the board's colours out, every other control sequence too, and the control letters but the tab: a line
             * with ESC [2J in it cleared the console, the errors being read in it too (a review of 2026-12-16) */
            const line = text.slice(0, i).replace(/\x1b\[[0-9;?]*[ -\/]*[@-~]/g, '').replace(/[\x00-\x08\x0b-\x1f\x7f]/g, '');
            text = text.slice(i + 1);
            try {
              this.take(line);
            } catch (e) {
              console.warn('a line the page could not take', e);   // the page's fault, not the cable's
            }
          }
          if (text.length > 16384) {                    // no line end for 16 KB: not a line of ours, let go
            text = '';
          }
        }
      } catch (e) {
        if (LINE_ERRORS.includes(e.name)) {
          text = '';                                   // what came before the break is not the start of the next line
          this.take(`(${e.name} on the line)`);
        } else {
          console.warn('the port went away', e);
          this.closing = true;
        }
      } finally {
        this.reader.releaseLock();
      }
    }
    this.ended = true;
    clearInterval(this.keep);                          // nothing more comes: asking for the planes is over
    this.onLost?.();
  }

  take(line) {
    if (line.startsWith('OWLOS ') && !line.startsWith('OWLOS PLANE') && !line.startsWith('OWLOS SKY') && !line.startsWith('OWLOS AIR')) {
      this.lines.push(line);
      if (this.lines.length > 64) {
        this.lines.shift();
      }
      this.heard?.();                                  // an expect waiting looks at once
    }
    this.onLine?.(line);
  }

  // a newline first: bytes garbled while the board restarts would otherwise glue onto the command.
  // one at a time: the port has one writer. a write that failed fails alone, the next ones still go
  send(line) {
    this.writing = this.writing.catch(() => {}).then(async () => {
      const writable = this.port.writable;
      if (!writable) {
        throw new Error('the port is closed');         // and nothing went
      }
      const writer = writable.getWriter();
      this.onSent?.(line);
      try {
        const went = await within(writer.write(this.encoder.encode(`\n${line}\n`)).then(() => true), WRITE_MS);
        if (!went) {
          await within(writer.abort().catch(() => {}), 1000);
          throw new Error(`the cable took nothing for ${WRITE_MS / 1000} s`);
        }
      } finally {
        writer.releaseLock();
      }
    });
    return this.writing;
  }

  async expect(prefix, ms) {
    const prefixes = Array.isArray(prefix) ? prefix : [prefix];   // the first line that starts with any of them
    const until = Date.now() + ms;
    while (Date.now() < until) {
      const i = this.lines.findIndex((l) => prefixes.some((p) => l.startsWith(p)));
      if (i >= 0) {
        return this.lines.splice(i, 1)[0];
      }
      await new Promise((r) => {
        this.heard = r;
        setTimeout(r, 60);
      });
      this.heard = null;
    }
    return null;
  }

  /* settings, and what the board said to them: 'OWLOS OK', 'OWLOS ERR why', or null when nothing came in time (a
   * board restarting). the page said "Sent" whatever came back, an ERR or nothing (a review of 2026-12-16). an
   * answer to an earlier SET that nobody waited for is not taken for this one's */
  async sendSet(json, ms = 5000) {
    this.lines = this.lines.filter((l) => l !== 'OWLOS OK' && !l.startsWith('OWLOS ERR'));
    await this.send(`OWLOS SET ${typeof json === 'string' ? json : JSON.stringify(json)}`);
    return this.expect(['OWLOS OK', 'OWLOS ERR'], ms);
  }

  /* the radar's settings, all of them in one line, and the line again when the board did not take it. it is longer than
   * the 128 bytes a board's UART holds, and a board writing a map tile to its flash reads nothing meanwhile: the line
   * was lost or came cut short, about one in forty while maps were made, and the board stayed with the old setting.
   * text gives the settings as they are when they go: a row of presses waits for the answer and goes as one, the last.
   * not taken three times: the board is asked what it has, and the page shows that. asked too when it said its settings
   * meanwhile (setSaid). took hears the line the board took. who: the twin sends all of its settings, the panel round
   * it what was turned there; neither takes the place of the other. text giving '' has nothing to send any more */
  async keepSet(text, took = null, who = 'twin') {
    const waits = this.setTexts;
    waits.set(who, { text, took });
    if (this.setting) {
      return;
    }
    this.setting = true;
    let ask = false;
    try {
      while (waits.size) {
        const [from, now] = waits.entries().next().value;
        waits.delete(from);
        let taken = false;
        for (let t = 0; t < 3 && !taken && !waits.has(from) && !this.ended; t++) {
          const line = now.text();
          taken = !line || await this.sendSet(line, 3000) === 'OWLOS OK';
          if (line && taken) {
            now.took?.(line);
          }
        }
        ask ||= !taken && !waits.has(from);
      }
    } finally {
      waits.clear();
      this.setting = false;                            // before the GET: its answer may come while it is still being sent
    }
    if ((ask || this.setHeld) && !this.ended) {
      this.setHeld = false;
      await this.send('OWLOS GET');
    }
  }

  /* the board said its settings. false: one pressed here is still on its way, and they may be from before it: shown, they
   * put the twin back, and the press went out as the old value */
  setSaid() {
    this.setHeld = this.setting;
    return !this.setting;
  }

  /* the page a twin was turned to (word SIDE, or AIR AT), a ship picked (SEASEL): the board says back where it then is, and with nothing said
   * the line goes again, as keepSet's do. it went once, and a lost one left the page and the board apart */
  async keepPage(word, text) {
    const k = this.pages[word] ??= { text: null, busy: false, heard: null };
    k.text = text;
    if (k.busy) {
      return;
    }
    k.busy = true;
    try {
      while (k.text) {
        const now = k.text;
        k.text = null;
        let said = false;
        for (let t = 0; t < 3 && !said && !k.text && !this.ended; t++) {
          const answer = new Promise((r) => {
            k.heard = r;
            setTimeout(r, 1500, false);
          });
          await this.send(`OWLOS ${word} ${now()}`);
          said = await answer;
        }
      }
    } finally {
      k.text = null;
      k.busy = false;
      k.heard = null;
    }
  }

  /* the board said where it is. false: a newer turn here is still to go to it, and is not to be turned back */
  pageSaid(word) {
    const k = this.pages[word];
    k?.heard?.(true);
    return !k?.text;
  }

  /* who is on the cable: { version, build, mac }, build and mac only from 0.8 on. null: no Flight Radar */
  async hello(tries = 8) {
    for (let t = 0; t < tries; t++) {
      await this.send('OWLOS HELLO');
      const line = await this.expect('OWLOS READY', 800);
      if (line) {
        const [, , what, version, build, mac] = line.split(' ');
        /* each in its own shape, or it is not ours: they go into the page and the mac into localStorage, and a
         * device that said `"><svg onload=...>` ran it there at every visit (the 2026-11-27 review) */
        const shaped = /^\d+(\.\d+)*$/.test(version ?? '') && (build === undefined || /^[a-z0-9_]+$/.test(build)) &&
          (mac === undefined || /^[0-9a-f]{12}$/i.test(mac));
        return what === 'flight-radar' && shaped ? { version, build, mac } : null;
      }
    }
    return null;
  }

  /* the board's settings, or null. a settings line the UART garbled (noise while the board starts) is asked for once
   * more: JSON.parse threw, and the page let the board go (a review of 2026-12-16) */
  async config() {
    for (let t = 0; t < 2; t++) {
      await this.send('OWLOS GET');
      const line = await this.expect('OWLOS CFG ', 3000);
      if (!line) {
        return null;
      }
      try {
        return JSON.parse(line.slice(10));
      } catch (e) {
        console.warn('a settings line not whole', e);
      }
    }
    return null;
  }

  /* the big face's wallpaper (firmware/main/deskpic.c): { w, h, room, kept } as the board's desk wants it, room the most
   * a packed picture may be to be kept, kept whether one is; null: a board without it (the round, the paper, the small,
   * one before 0.19). they say nothing to it. len: the kept one's bytes, 0 where the board does not give it back (0.19's
   * first beta); crc: its CRC-32; day: drawn by day; here: made for home as it is now, so it is under the desk */
  async deskSize() {
    await this.send('OWLOS DESKPIC SIZE');
    const line = await this.expect('OWLOS DESKPIC SIZE ', 2000);
    const words = (line ?? '').slice(19).trim().split(' ');
    const [w, h, room, kept, grid, , len, day, here] = words.map(Number);
    return w > 0 && h > 0 ? { w, h, room: room || 0, kept: kept === 1, grid: grid || 33, crc: words[5] ?? '', len: len || 0, day: day === 1, here: here === 1 } : null;
  }

  /* the wallpaper the board keeps, d its deskSize: as deskPicture takes one. A line asked for at a time, so what the board
   * says meanwhile comes between them, and one that came garbled is asked for again. on(bytes, of) at each, false: no more
   * of it. It resolves to the picture, or null where it was stopped; it throws what went wrong */
  async deskBack(d, on) {
    const ask = async (what, starts, takes) => {
      for (let t = 0; t < 6; t++) {
        this.lines = this.lines.filter((l) => !l.startsWith(starts) && !l.startsWith('OWLOS ERR DESKPIC'));
        await this.send(`OWLOS DESKPIC GET ${what}`);
        const a = await this.expect([starts, 'OWLOS ERR DESKPIC'], 3000);
        const got = a?.startsWith(starts) ? takes(a.slice(starts.length).split(' ')) : null;
        if (got) {
          return got;
        }
        if (this.ended) {
          break;
        }
      }
      throw new Error(`its ${what} did not come`);
    };
    const whole = (crc, b) => (b.length && crc32(b) === crc ? b : null);
    const frame = new Uint8Array(d.len);
    for (let at = 0; at < d.len;) {
      const part = await ask(String(at), 'OWLOS DESKPIC PART ', ([from, crc, b]) => (Number(from) === at ? whole(crc, unbase64(b ?? '')) : null));
      frame.set(part.subarray(0, d.len - at), at);
      at += part.length;
      if (on?.(at, d.len) === false) {
        return null;
      }
    }
    if (crc32(frame) !== d.crc) {
      throw new Error('it came changed');
    }
    const cam = await ask('CAM', 'OWLOS DESKCAM ', ([crc, ...n]) => (n.length === 17 && crc32(this.encoder.encode(n.join(' '))) === crc ? n.map(Number) : null));
    let grid = null;
    for (let j = 0; j < (grid?.n ?? 1); j++) {
      const row = await ask(`GND ${j}`, 'OWLOS DESKGND ', ([n, x0, z0, step, of, crc, b]) => {
        const y = Number(of) === j ? whole(crc, unbase64(b ?? '')) : null;
        return y?.length === Number(n) * 2 ? { n: Number(n), x0: Number(x0), z0: Number(z0), step: Number(step), y } : null;
      });
      grid ??= { ...row, y: new Int16Array(row.n * row.n) };
      for (let i = 0; i < grid.n; i++) {
        grid.y[j * grid.n + i] = row.y[2 * i] | row.y[2 * i + 1] << 8;
      }
    }
    return { frame, w: d.w, h: d.h, day: d.day, m: cam.slice(0, 16), perKm: cam[16], grid };
  }

  hasDesk(d, p) {                                      // is p the one the board keeps
    return crc32(p.frame) === d.crc;
  }

  /* a wallpaper to the board: p = { frame (the packed picture, map/js/deskpic.js), w, h, m (the camera that drew it,
   * projection times view, 16 numbers as three.js has them), perKm, grid: { n, x0, z0, step, y (n * n heights, in
   * thousandths of the scene's units) } }. A line at a time, each answered: a part the UART garbled is sent again from
   * where the board says, the camera and a row of the ground again till they come whole. progress(bytes, of). It
   * resolves to whether the board kept it for its next start ({ kept, why }), or throws why it did not take it */
  async deskPicture(p, progress) {
    const drop = () => {                               // answers to lines sent before: not this line's
      this.lines = this.lines.filter((l) => !/^OWLOS (DESKPIC|DESKCAM|DESKGND|ERR DESK)/.test(l));
    };
    const err = (a, what) => new Error(a ? a.replace(/^OWLOS ERR DESK[A-Z]* /, '') : `the board did not answer ${what}`);
    const f = p.frame;
    drop();
    await this.send(`OWLOS DESKPIC BEGIN ${p.w} ${p.h} ${f.length}${p.day ? ' DAY' : ''}`);   // DAY: drawn by day, its colours kept
    const begun = await this.expect(['OWLOS DESKPIC OK', 'OWLOS ERR DESKPIC'], 3000);
    if (begun !== 'OWLOS DESKPIC OK 0') {
      throw err(begun, 'its start');
    }
    let at = 0, lost = 0, quiet = 0;                  // quiet: the parts in a row that nothing answered
    while (at < f.length) {
      const part = f.subarray(at, Math.min(f.length, at + PART));
      drop();
      await this.send(`OWLOS DESKPIC ${at} ${crc32(part)} ${base64(part)}`);
      const a = await this.expect(['OWLOS DESKPIC OK', 'OWLOS ERR DESKPIC'], 3000);
      const m = /^OWLOS (DESKPIC OK|ERR DESKPIC AT) (\d+)$/.exec(a ?? '');
      if (m) {
        lost += m[1] === 'DESKPIC OK' ? 0 : 1;
        at = Number(m[2]);
        quiet = 0;
      } else if (a) {
        throw err(a);
      } else {
        lost++;                                          // nothing came: sent again, the board says where it is
        if (++quiet === 3) {
          throw new Error('the board stopped answering');
        }
      }
      if (lost > 40) {
        throw new Error('the cable lost too many lines');
      }
      progress?.(at, f.length);
    }
    drop();
    await this.send('OWLOS DESKPIC END');
    const shown = await this.expect(['OWLOS DESKPIC SHOWN', 'OWLOS ERR DESKPIC'], 15000);   // kept in the flash first: 2 s
    if (!shown?.startsWith('OWLOS DESKPIC SHOWN')) {
      throw err(shown, 'its end');
    }
    const nums = [...p.m, p.perKm].map(String).join(' ');
    let a = null;
    for (let t = 0; t < 6 && a !== 'OWLOS DESKCAM OK'; t++) {
      drop();
      await this.send(`OWLOS DESKCAM ${crc32(this.encoder.encode(nums))} ${nums}`);
      a = await this.expect(['OWLOS DESKCAM OK', 'OWLOS ERR DESKCAM'], 3000);
    }
    if (a !== 'OWLOS DESKCAM OK') {
      throw err(null, 'its camera');
    }
    const g = p.grid, head = `${g.n} ${g.x0} ${g.z0} ${g.step}`;
    for (let j = 0; j < g.n; j++) {
      const row = new Uint8Array(g.n * 2);
      for (let i = 0; i < g.n; i++) {
        const v = g.y[j * g.n + i];
        row[2 * i] = v & 255;
        row[2 * i + 1] = (v >> 8) & 255;
      }
      a = null;
      for (let t = 0; t < 6 && a !== `OWLOS DESKGND OK ${j}`; t++) {
        drop();
        await this.send(`OWLOS DESKGND ${head} ${j} ${crc32(row)} ${base64(row)}`);
        a = await this.expect([`OWLOS DESKGND OK ${j}`, 'OWLOS ERR DESKGND'], 3000);
      }
      if (a !== `OWLOS DESKGND OK ${j}`) {
        throw err(null, 'its ground');
      }
    }
    const kept = await this.expect(['OWLOS DESKPIC KEPT', 'OWLOS DESKPIC NOT KEPT'], 8000);   // said after the last row
    return kept?.startsWith('OWLOS DESKPIC KEPT') ? { kept: true } : { kept: false, why: kept ? kept.slice(23) : 'it did not say' };
  }

  /* the board's own map under its desk again, and none kept for its next start */
  async deskOff() {
    this.lines = this.lines.filter((l) => l !== 'OWLOS DESKPIC OFF');
    await this.send('OWLOS DESKPIC OFF');
    return !!(await this.expect('OWLOS DESKPIC OFF', 3000));
  }

  async close() {
    this.onLost = null;
    this.onLine = null;
    clearInterval(this.keep);
    if (links.get(this.port) === this) {              // a newer link on this port stays known
      links.delete(this.port);
    }
    if (!this.opened) {
      return;
    }
    this.opened = false;
    if (this.attached) {
      this.send('OWLOS SKY OFF').catch((e) => console.warn(e));   // the board stops sending its planes
    }
    await this.writing.catch(() => {});                // every write done or dropped: none holds the port
    this.closing = true;
    try {
      await within(this.reader?.cancel(), 1000);
    } catch (e) {
      console.warn(e);                                 // it broke already: the port still has to close
    }
    await within(this.pumping, 1000);
    try {
      await within(this.port.close(), 2000);
    } catch (e) {
      console.warn(e);
    }
  }
}
