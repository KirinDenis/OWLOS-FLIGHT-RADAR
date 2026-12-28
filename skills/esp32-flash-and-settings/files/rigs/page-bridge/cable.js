// navigator.serial of a test page, its ports the real boards of this PC over the bridge (Bridge.cs). A plain script, before
// the page's own. test.html?ports=COM5,COM7 names them; &bridge=8899 where the bridge listens.
// ports the page may have at once: all of them, or with &ask none, and window.pick = 'COM5' is what the next
// requestPort() gives. cables[i] is a port: .sent the lines the page sent, .cfg the board's last settings, .bad its crashes.
(() => {
  if (top !== window) { return; }                      // the page's own frames keep theirs
  const query = new URLSearchParams(location.search);
  const names = (query.get('ports') ?? '').split(',').filter(Boolean);
  const bridge = `ws://localhost:${query.get('bridge') ?? 8899}/`;

  class Port extends EventTarget {
    constructor(name) {
      super();
      Object.assign(this, { name, readable: null, writable: null, sent: [], tail: '', cfg: null, cfgs: 0, bad: [], errors: [] });
    }
    getInfo() { return { usbVendorId: 0x1a86, usbProductId: 0x7523 }; }
    async open() {
      if (this.ws) { throw new DOMException('The port is already open.', 'InvalidStateError'); }
      const ws = this.ws = new WebSocket(bridge + this.name);
      ws.binaryType = 'arraybuffer';
      await new Promise((ok, no) => {
        ws.onmessage = ok;                             // the bridge's one word: the port is open
        ws.onclose = ws.onerror = () => { this.ws = null; no(new DOMException('Failed to open serial port.', 'NetworkError')); };
      });
      let out;
      const said = new TextDecoder(), heard = new TextDecoder();
      this.readable = new ReadableStream({ start: (c) => { out = c; }, cancel: () => {} });
      ws.onmessage = (e) => {
        this.listen(heard.decode(new Uint8Array(e.data), { stream: true }));
        try { out.enqueue(new Uint8Array(e.data)); } catch { /* the page let its reader go */ }
      };
      ws.onclose = ws.onerror = () => {
        if (this.ws !== ws) { return; }
        this.ws = null;
        try { out.error(new DOMException('The device has been lost.', 'NetworkError')); } catch { /* let go */ }
        this.readable = this.writable = null;
      };
      this.writable = new WritableStream({ write: (b) => {
        this.sent.push(...said.decode(b).split('\n').filter(Boolean));
        ws.send(b);
      } });
    }
    // what the board says, looked at beside the page
    listen(text) {
      this.tail += text;
      for (let i; (i = this.tail.indexOf('\n')) >= 0;) {
        const line = this.tail.slice(0, i).replace(/\x1b\[[0-9;]*m/g, '').trim();
        this.tail = this.tail.slice(i + 1);
        if (/Guru Meditation|abort\(\)|Backtrace:|Brownout|rst:0x/.test(line)) { this.bad.push(line.slice(0, 60)); }
        if (line.startsWith('OWLOS ERR')) { this.errors.push(line); }
        if (line.startsWith('OWLOS CFG ')) {
          try { this.cfg = JSON.parse(line.slice(10)); this.cfgs++; } catch { /* cut by the log: asked again */ }
        }
      }
    }
    // the board's settings now, null: it did not say
    async ask(ms = 4000) {
      const before = this.cfgs;
      for (const t0 = Date.now(); Date.now() - t0 < ms;) {
        this.ws?.send(new TextEncoder().encode('\nOWLOS GET\n'));
        for (let k = 0; k < 15 && this.cfgs === before; k++) { await new Promise((r) => setTimeout(r, 60)); }
        if (this.cfgs > before) { return this.cfg; }
      }
      return null;
    }
    async setSignals() {}
    async getSignals() { return {}; }
    async close() {
      const ws = this.ws;
      this.ws = this.readable = this.writable = null;
      if (ws) { await new Promise((r) => { ws.onclose = r; ws.close(); setTimeout(r, 1500); }); }
    }
    async forget() {}
  }

  const ports = window.cables = names.map((n) => new Port(n));
  const given = new Set(query.has('ask') ? [] : ports);
  const serial = new EventTarget();
  serial.getPorts = async () => [...given];
  serial.requestPort = async () => {
    const p = ports.find((q) => q.name === window.pick);
    if (!p) { throw new DOMException('No port selected by the user.', 'NotFoundError'); }
    given.add(p);
    return p;
  };
  Object.defineProperty(navigator, 'serial', { configurable: true, value: serial });
})();
