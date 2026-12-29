// a test only, never on the site: boards behind a pretend navigator.serial, speaking the console's lines.
// assemble.sh --test puts it in _public/test.html
(() => {
  const BOARDS = [
    { mac: 'aa0000000002', build: 'ili9341', theme: 2 },
    { mac: 'aa0000000001', build: 'st7796', theme: 0 },
    { mac: 'aa0000000003', build: 'gc9a01', theme: 1 },
    { mac: 'aa0000000004', build: 'ili9486', theme: 0 },
    { mac: 'aa0000000005', build: 'wave7', theme: 0, version: '0.19', deskpic: { w: 800, h: 480, room: 241664 } },
  ];
  /* zlib's CRC-32, as the firmware's esp_rom_crc32_le(0, ...): the wallpaper's lines carry it */
  const crc32 = (b) => {
    let c = 0xffffffff;
    for (let i = 0; i < b.length; i++) {
      c ^= b[i];
      for (let k = 0; k < 8; k++) {
        c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
      }
    }
    return ((c ^ 0xffffffff) >>> 0).toString(16).padStart(8, '0');
  };
  const bytesOf = (b64) => Uint8Array.from(atob(b64 ?? ''), (ch) => ch.charCodeAt(0));
  const SIDE_PAGES = 5;                                // as many as the 7"'s side has (firmware/main/tube.c)
  // a page line's four numbers. cut short, or none of it: null, and the board passes it by
  const fourOf = (s) => {
    const four = s.trim().split(/\s+/).map(Number);
    return four.length === 4 && four.every((v) => Number.isInteger(v) && v >= 0) ? four : null;
  };
  class FakePort extends EventTarget {
    constructor(b) {
      super();
      this.b = b;
      this.text = '';
      this.connected = true;
    }

    getInfo() {
      return { usbVendorId: 0x1a86 };
    }

    async open() {
      if (this.readable) {
        throw new DOMException('The port is already open.', 'InvalidStateError');
      }
      this.opens = (this.opens ?? 0) + 1;               // a test counts them: one try, one open
      this.fresh();
      this.writable = new WritableStream({
        // stuck: a USB chip that takes nothing, its writes end only when aborted
        write: (chunk, c) => (this.b.stuck ? new Promise((resolve, reject) => {
          c.signal.addEventListener('abort', () => reject(c.signal.reason));
        }) : this.heard(new TextDecoder().decode(chunk))),
      });
      if (this.b.build === 'ili9486') {                // a CP210x says so when a board restarts: the read breaks
        setTimeout(() => this.noise(), 30);
      }
    }

    fresh() {
      this.readable = new ReadableStream({
        start: (c) => {
          this.out = c;
        },
      });
    }

    noise() {
      const broken = this.out;
      this.fresh();
      broken?.error(new DOMException('A framing error', 'FramingError'));
    }

    async setSignals() {
    }

    /* the cable out, and in again: a NetworkError for the reader, and here no connect event */
    unplug() {
      this.connected = false;
      clearInterval(this.sky);
      const broken = this.out;
      this.out = null;
      this.readable = null;
      this.writable = null;
      broken?.error(new DOMException('The device has been lost.', 'NetworkError'));
    }

    plug() {
      this.connected = true;
    }

    async close() {
      if (this.readable?.locked || this.writable?.locked) {   // as the browser's: a stream in use keeps the port open
        throw new TypeError('Cannot close: a stream is locked');
      }
      clearInterval(this.sky);
      this.out = null;
      this.readable = null;
      this.writable = null;
    }

    line(text) {
      this.out?.enqueue(new TextEncoder().encode(`${text}\r\n`));
    }

    // a test's: b.lose = 2 loses the next two pages turned, as a busy cable does
    lost() {
      return this.b.lose > 0 && this.b.lose-- > 0;
    }

    /* a board with the desk (a test's: fakePorts[0].b.desk = true): the app it is on (b.app, DESK at first), its
     * servers' lines, and on SHIPS two ships, as main.c say_net and sea_out write them */
    deskSay(tellApp = true) {
      if (!this.b.desk || !this.sky) {                 // nobody listens: a board says none of it
        return;
      }
      if (tellApp) {
        this.line(`OWLOS APP ${this.b.app ?? 'DESK'}`);
        if (this.b.build === 'wave7') {                // the 7"'s side: the page each window has it on
          this.line(`OWLOS SIDE ${this.b.side ?? '0 0 0 0'}`);
        }
        if (this.b.build !== 'gc9a01') {               // the ship picked on it: the round boards have no SHIPS
          this.line(`OWLOS SEASEL ${this.b.ship ?? 0}`);
        }
      }
      // the WiFi on, -58 dBm, the bytes; then each server: http, ms, asked and answered how long ago (-1 never)
      this.line('OWLOS NET 1 1 0 -58 734512 61230 200 420 3100 2700 0 0 -1 -1 200 610 64000 63400 200 380 120000 119600 200 250 9000 8800 200 900 21000 20100');
      if (this.b.app === 'SCAN' && !this.b.deaf) {     // three networks, as main.c air_step writes them
        const all = (of) => Array.from({ length: 13 }, (_, k) => of(k + 1)).join(' ');
        this.line('OWLOS AIR NEW 60000');
        for (let r = 0; r < 8; r++) {
          this.line(`OWLOS AIR ROW ${all((c) => 10 + (c * 37 + r * 11) % 90)}`);
        }
        this.line('OWLOS AIR NET 1 6 0 4 6 7 61 -480 -485 90 60000 200 Blue Heron');
        this.line('OWLOS AIR NET 2 1 0 3 4 -1 -1 -570 -568 40 60000 900 Maple 12');
        this.line('OWLOS AIR NET 3 11 1 0 4 12 117 -660 -655 160 60000 400 ');
        this.line(`OWLOS AIR NOW 11 0 5120 2 ${all((c) => `${20 + (c * 53) % 200} ${60 + (c * 71) % 400}`)}`);
        this.line(`OWLOS AIR AT ${this.b.at ?? '0 0 0 0'}`);
      }
      if (this.b.app === 'SHIPS') {
        const ship = (k, name, sog, cog) => `OWLOS SHIP {"type":"Feature","geometry":{"type":"Point","coordinates":[${(4.48 + k * 0.05).toFixed(5)},${(50.9 - k * 0.04).toFixed(5)}]},`
          + `"properties":{"mmsi":25700010${k},"kind":"vessel","type":70,"source":"station","name":"${name}","nav_status":0,"sog":${sog},"cog":${cog},"heading":${cog},"length":120,"beam":18}}`;
        this.line('OWLOS SEA BEGIN 0 50.9000 4.4800');
        this.line(ship(1, 'TEST OWL', 12.5, 45));
        this.line(ship(2, 'NIGHT HERON', 8, 200));
        this.line('OWLOS SEA END 2');
      }
    }

    /* a board with the big face's desk (b.deskpic: { w, h, room }): its wallpaper's lines as firmware/main/deskpic.c
     * answers them. What came is kept in b.pic: { frame, day, cam (16 numbers and the scale), grid { n, x0, z0, step, y } }.
     * b.garble = 25: every 25th part comes wrong, as the UART garbles a line now and then */
    desk(l) {
      const d = this.b.deskpic;
      if (l === 'OWLOS DESKPIC SIZE') {
        this.line(`OWLOS DESKPIC SIZE ${d.w} ${d.h} ${d.room} ${d.kept ? 1 : 0} ${d.grid ?? 97}`);
      } else if (l.startsWith('OWLOS DESKPIC BEGIN ')) {
        const [w, h, len] = l.slice(20).split(' ').map(Number);
        d.day = l.slice(20).split(' ')[3] === 'DAY';        // BEGIN's last word: drawn by day
        if (w !== d.w || h !== d.h) {
          this.line('OWLOS ERR DESKPIC not this glass\'s size');
          return;
        }
        d.in = new Uint8Array(len);
        d.got = 0;
        d.parts = 0;
        this.line('OWLOS DESKPIC OK 0');
      } else if (l === 'OWLOS DESKPIC END') {
        if (!d.in || d.got !== d.in.length) {
          this.line('OWLOS ERR DESKPIC END before all of it came');
          return;
        }
        this.b.pic = { frame: d.in, day: d.day, cam: null, grid: null };
        d.in = null;
        this.line('OWLOS DESKPIC SHOWN 78 636');
      } else if (l === 'OWLOS DESKPIC OFF') {
        d.kept = false;
        this.b.pic = null;
        this.line('OWLOS DESKPIC OFF');
      } else if (l.startsWith('OWLOS DESKCAM ')) {
        const [crc, ...nums] = l.slice(14).split(' ');
        if (crc32(new TextEncoder().encode(nums.join(' '))) !== crc || !this.b.pic) {
          this.line('OWLOS ERR DESKCAM AGAIN');
          return;
        }
        this.b.pic.cam = nums.map(Number);
        this.line('OWLOS DESKCAM OK');
      } else if (l.startsWith('OWLOS DESKGND ')) {
        const [n, x0, z0, step, j, crc, b64] = l.slice(14).split(' ');
        const row = bytesOf(b64);
        if (crc32(row) !== crc || row.length !== n * 2 || !this.b.pic) {
          this.line('OWLOS ERR DESKGND AGAIN');
          return;
        }
        const g = (this.b.pic.grid ??= { n: Number(n), x0: Number(x0), z0: Number(z0), step: Number(step), y: [] });
        for (let i = 0; i < n; i++) {
          g.y[j * n + i] = ((row[2 * i] | (row[2 * i + 1] << 8)) << 16) >> 16;
        }
        this.line(`OWLOS DESKGND OK ${j}`);
        if (Number(j) === n - 1) {
          d.kept = true;
          this.line(`OWLOS DESKPIC KEPT ${this.b.pic.frame.length}`);
        }
      } else if (d.in) {                                 // a part: OWLOS DESKPIC at crc base64
        const [at, crc, b64] = l.slice(14).split(' ');
        const part = bytesOf(b64);
        d.parts++;
        if (Number(at) !== d.got || crc32(part) !== crc || d.got + part.length > d.in.length || (this.b.garble && d.parts % this.b.garble === 0)) {
          this.line(`OWLOS ERR DESKPIC AT ${d.got}`);
          return;
        }
        d.in.set(part, d.got);
        d.got += part.length;
        this.line(`OWLOS DESKPIC OK ${d.got}`);
      }
    }

    /* mute: a cable that carries nothing back, as a CH340 sometimes does until it is plugged in again */
    heard(text) {
      if (this.b.mute) {
        return;
      }
      this.text += text;
      let i;
      while ((i = this.text.indexOf('\n')) >= 0) {
        const l = this.text.slice(0, i).trim();
        this.text = this.text.slice(i + 1);
        if (l === 'OWLOS HELLO') {
          this.line(`OWLOS READY flight-radar ${this.b.version ?? '0.8'} ${this.b.build} ${this.b.mac}`);
        } else if (l === 'OWLOS GET') {
          this.line(`OWLOS CFG ${JSON.stringify({
            ssid: 'test-net', nets: ['test-net'], lat: 50.9, lon: 4.48, place: 'Testville Sčín', country: 'XX', up: 0, theme: this.b.theme, look: 0, map: 1, ground: 1, range: 50, dist_unit: 0,
            alt_unit: 0, labels: 1, vectors: 0, beam_step: 0, clock: 0, block: 0, autopilot: 0, lost: 0, conflict: 0, fl_lo: 0, fl_hi: 0, version: this.b.version ?? '0.8', screen: this.b.screen ?? 1, flip: this.b.flip ?? 0,
            ...this.b.cfg,                             // a test's own: fakePorts[1].b.cfg = { ships_home: 1 }
          })}`);
        } else if (l === 'OWLOS SKIP') {
          this.line('OWLOS ALIGN 0');
        } else if (l === 'OWLOS SKY ON') {
          clearInterval(this.sky);
          this.line(`OWLOS ALIGN ${this.b.build === 'gc9a01' ? 1 : 0}`);
          const answer = () => {
            this.line('OWLOS SKY BEGIN TEST');
            for (let k = 0; k < 3; k++) {
              this.line(`OWLOS PLANE {"hex":"abc00${k}","flight":"TST${k}","lat":${50.9 + k * 0.1},"lon":${4.48 + k * 0.1},"alt_baro":${20000 + k * 5000},"gs":400,"track":${k * 90}}`);
            }
            this.line('OWLOS SKY END 3');
          };
          this.sky = setInterval(answer, 15000);
          answer();
          this.deskSay();
        } else if (l === 'OWLOS SKY OFF') {
          clearInterval(this.sky);
          this.sky = 0;
        } else if (l.startsWith('OWLOS DESK') && this.b.deskpic) {   // the big face's wallpaper
          this.desk(l);
        } else if (l.startsWith('OWLOS APP ') && this.b.desk) {   // the twin opened one: here too, and said
          this.b.app = l.slice(10);
          (this.b.apps ??= []).push(this.b.app);
          this.deskSay(false);                         // not said back: the board knows the page asked
        } else if (l.startsWith('OWLOS SEASEL ')) {    // a ship picked on the twin: here too, and said back
          (this.b.picks ??= []).push(l.slice(13));
          if (!this.lost()) {
            this.b.ship = parseInt(l.slice(13), 10) || 0;
            this.line(`OWLOS SEASEL ${this.b.ship}`);
          }
        } else if (l.startsWith('OWLOS AIR AT ')) {    // WIFI SCAN's page turned on the twin
          (this.b.ats ??= []).push(l.slice(13));
          if (!this.lost() && fourOf(l.slice(13))) {
            this.b.at = l.slice(13);
            this.line(`OWLOS AIR AT ${this.b.at}`);
          }
        } else if (l.startsWith('OWLOS SIDE ')) {      // PAGE pressed on the 7"'s twin: here too, and said back
          (this.b.sides ??= []).push(l.slice(11));
          const pages = fourOf(l.slice(11));
          if (!this.lost() && pages) {
            const was = fourOf(this.b.side ?? '0 0 0 0');
            this.b.side = pages.map((v, i) => (v < SIDE_PAGES ? v : was[i])).join(' ');   // a page there is none of: as it was
            this.line(`OWLOS SIDE ${this.b.side}`);
          }
        } else if (l.startsWith('OWLOS SET ')) {
          let set;
          try {
            set = JSON.parse(l.slice(10));
          } catch (e) {
            this.line('OWLOS ERR the settings came cut short, send them again');   // as a board now says it
            continue;
          }
          if ((set.lat !== undefined && !(Math.abs(set.lat) <= 90)) || (set.lon !== undefined && !(Math.abs(set.lon) <= 180))) {
            this.line('OWLOS ERR home is not on Earth');   // and nothing of it is kept
            continue;
          }
          if (set.screen !== undefined) {
            this.b.screen = set.screen;
          }
          if (set.flip !== undefined) {
            this.b.flip = set.flip;
          }
          if (set.touch) {                             // TOUCH: the crosses, as a board says it; nothing kept
            delete set.touch;
            this.line('OWLOS ALIGN 1');
          }
          if (set.ships_home || set.ships_lat !== undefined) {   // round home, or a point: the board says one or the other
            this.b.cfg = set;
          } else {                                       // any other setting: kept, and said back on the next GET
            this.b.cfg = { ...(this.b.cfg ?? {}), ...set };
          }
          this.line('OWLOS OK');
        }
      }
    }
  }
  const ports = BOARDS.map((b) => new FakePort(b));
  // test.html?allow=0,1: the ports this browser was allowed before, given back at the start as getPorts does
  for (const i of (new URLSearchParams(location.search).get('allow') ?? '').split(',').filter(Boolean)) {
    ports[Number(i)].allowed = true;
  }
  let given = 0;
  const fake = new EventTarget();
  fake.requestPort = async () => {
    const port = ports[given++ % ports.length];
    port.allowed = true;
    return port;
  };
  fake.getPorts = async () => ports.filter((p) => p.allowed && p.connected);
  Object.defineProperty(navigator, 'serial', { value: fake, configurable: true });
  window.fakePorts = ports;                            // a test reaches its boards: fakePorts[0].b.mute = true
  window.fakeNext = (i) => {                            // and picks the port the next list gives
    given = i;
  };
  /* the cable out, or in again: the browser's disconnect and connect events, their target the port */
  const tell = (name, port) => {
    const e = new Event(name);
    Object.defineProperty(e, 'target', { value: port });
    fake.dispatchEvent(e);
  };
  window.fakeUnplug = (i) => {
    ports[i].unplug();
    tell('disconnect', ports[i]);
  };
  window.fakePlug = (i) => {
    ports[i].plug();
    tell('connect', ports[i]);
  };
})();
