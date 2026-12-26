// A pretend serial port with the twin behind it: core/ built for WebAssembly (twin.c), the board's own code. It
// behaves as a real port does where the page must survive it: open twice throws, close throws while a stream is
// locked, and a test can break the cable the ways real ones break.

export class TwinPort extends EventTarget {
  constructor(twin) {
    super();
    this.twin = twin;                                  // the module twin.js made
    this.out = null;                                   // the readable's controller while the port is open
    this.opens = 0;                                    // a test counts them: one try, one open
    this.mute = false;                                 // a cable that carries nothing back
    this.stuck = false;                                // a USB chip that takes nothing: writes end only when aborted
    this.connected = true;
    twin.onBytes = (bytes) => {
      if (!this.mute) {
        this.out?.enqueue(bytes);                      // a closed port hears nothing, as a UART's line
      }
    };
  }

  getInfo() {
    return {};                                         // no USB chip: a page that asks gets nothing to go by
  }

  async open() {
    if (!this.connected) {
      throw new DOMException('The device has been lost.', 'NetworkError');
    }
    if (this.readable) {
      throw new DOMException('The port is already open.', 'InvalidStateError');
    }
    this.opens++;
    this.isOpen = true;
    this.fresh();
    this.w = null;
  }

  /* as a real port's: a stream that was aborted is gone, and the next look at writable makes a new one */
  get writable() {
    if (!this.isOpen) {
      return null;
    }
    this.w ??= new WritableStream({
      write: (chunk, c) => (this.stuck ? new Promise((resolve, reject) => {
        c.signal.addEventListener('abort', () => reject(c.signal.reason));
      }) : this.feed(chunk)),
      abort: () => {
        this.w = null;
      },
    });
    return this.w;
  }

  fresh() {
    this.readable = new ReadableStream({
      start: (c) => {
        this.out = c;
      },
    });
  }

  feed(chunk) {
    const buf = this.twin._twin_buf();
    for (let at = 0; at < chunk.length; at += 256) {
      const part = chunk.subarray(at, at + 256);
      this.twin.HEAPU8.set(part, buf);
      this.twin._twin_bytes(part.length);
    }
  }

  async setSignals() {
  }

  async close() {
    if (this.readable?.locked || this.writable?.locked) {   // as the browser's: a stream in use keeps the port open
      throw new TypeError('Cannot close: a stream is locked');
    }
    this.out = null;
    this.readable = null;
    this.isOpen = false;
    this.w = null;
  }

  /* the breaks a test can make */

  noise() {                                            // a FramingError, as a CP210x says when a board restarts
    const broken = this.out;
    this.fresh();
    broken?.error(new DOMException('A framing error', 'FramingError'));
  }

  restart() {                                          // the power out and in: junk on the line, then the boot
    this.out?.enqueue(new Uint8Array([0x13, 0xfe, 0x00, 0x7f]));
    this.twin._twin_restart(performance.now());
  }

  erase() {                                            // an erased flash, then the power on
    this.twin._twin_erase(performance.now());
  }

  unplug() {                                           // the cable out: the reader gets a NetworkError
    this.connected = false;
    const broken = this.out;
    this.out = null;
    this.readable = null;
    this.isOpen = false;
    this.w = null;
    broken?.error(new DOMException('The device has been lost.', 'NetworkError'));
  }

  plug() {                                             // and in again: the board was powered off, it starts again
    this.connected = true;
    this.twin._twin_restart(performance.now());
  }
}

// the twin, made once a page: its flash is the page's memory, kept while the page stays
let made = null;
export function makeTwin() {
  made ??= (async () => {
    const twin = await globalThis.Twin();              // twin.js, loaded by index.html
    const port = new TwinPort(twin);
    twin._twin_start(performance.now());
    setInterval(() => twin._twin_tick(performance.now()), 100);
    return port;
  })();
  return made;
}
