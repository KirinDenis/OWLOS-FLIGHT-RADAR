// the film's director: a headless browser with the stage in it, moved a picture at a time. a take is a function that
// is given D and tells what happens (example/takes.js). every line of a take that needs time is waited for: await
const { spawn } = require('child_process');
const fs = require('fs');
const os = require('os');
const path = require('path');
const { LAYOUT, fitZoom, toFrame } = require('./layout.js');
const { lineLength } = require('./lines.js');

const FPS = 30;
const BROWSERS = [
  'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',
  'C:/Program Files/Google/Chrome/Application/chrome.exe',
  '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',
  '/usr/bin/google-chrome',
  '/usr/bin/chromium',
];

const wait = (ms) => new Promise((done) => setTimeout(done, ms));
const ease = (q) => (q < 0.5 ? 4 * q * q * q : 1 - Math.pow(2 - 2 * q, 3) / 2);

async function openBrowser(film) {
  const program = process.env.BROWSER || BROWSERS.find((f) => fs.existsSync(f));
  if (!program) {
    throw new Error('no browser found: set BROWSER to the path of Chrome or Edge');
  }
  // an empty profile for every take: what a page kept from the take before (a login, "seen it") changes what it shows
  const profile = fs.mkdtempSync(path.join(os.tmpdir(), 'page-film-'));
  const args = [
    '--headless=new', '--remote-debugging-port=0', `--user-data-dir=${profile}`, '--no-first-run', '--mute-audio',
    '--disable-background-timer-throttling', '--disable-renderer-backgrounding', '--enable-unsafe-swiftshader',
    `--window-size=${LAYOUT.frame.w},${LAYOUT.frame.h}`,
    // the filmed page speaks to nobody (no visit counted, nothing sent), but to the hosts the film names
    `--host-resolver-rules=${['MAP * ~NOTFOUND', 'EXCLUDE 127.0.0.1', ...film.allow.map((h) => `EXCLUDE ${h}`)].join(', ')}`,
  ];
  const child = spawn(program, [...args, 'about:blank'], { stdio: 'ignore' });
  const portFile = path.join(profile, 'DevToolsActivePort');
  let target = null;
  for (let i = 0; i < 100 && !target; i++) {
    await wait(150);
    try {
      const port = fs.readFileSync(portFile, 'utf8').split('\n')[0];
      const list = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
      target = list.find((x) => x.type === 'page');
    } catch (e) {
      // not up yet
    }
  }
  if (!target) {
    child.kill();
    throw new Error('the browser did not start');
  }
  const socket = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise((done) => {
    socket.onopen = done;
  });
  const asked = new Map();
  let id = 0;
  socket.onmessage = (m) => {
    const d = JSON.parse(m.data);
    if (d.id) {
      asked.get(d.id)?.(d.result ?? { error: d.error });
      asked.delete(d.id);
    } else if (d.method === 'Runtime.exceptionThrown') {
      const e = d.params.exceptionDetails;
      console.log('  the page threw:', (e.exception?.description ?? e.text).slice(0, 300));
    }
  };
  const send = (method, params = {}) => new Promise((done) => {
    asked.set(++id, done);
    socket.send(JSON.stringify({ id, method, params }));
  });
  const close = async () => {
    await Promise.race([send('Browser.close'), wait(2000)]);
    await wait(400);
    child.kill();
    try {
      fs.rmSync(profile, { recursive: true, force: true });
    } catch (e) {
      // the browser still holds it: the system's own cleaning takes it
    }
  };
  return { send, close };
}

module.exports = async function shoot({ folder, film, port, name, take, every }) {
  const out = path.join(folder, 'out', name);
  fs.rmSync(out, { recursive: true, force: true });
  fs.mkdirSync(out, { recursive: true });
  const { send, close } = await openBrowser(film);

  const D = {};
  const log = [];                                      // the voice, the taps, the keys: what happens when
  const now = {};                                      // the stage as it was last told
  let change = {};                                     // what the next picture changes
  let moves = [];                                      // what is under way
  let t = 0;                                           // the film's clock, ms
  let begun = 0;                                       // where this take began on it
  let pictures = 0;
  let stepping = false;
  let broken = '';                                     // why this take cannot go on
  let held = false;                                    // the mouse button is down

  // ---- asking the browser. D.top: js on the stage, D.page: js in the filmed page
  D.top = async (js) => {
    const r = await send('Runtime.evaluate', { expression: `(async () => { ${js} })()`, awaitPromise: true, returnByValue: true });
    if (r.exceptionDetails) {
      const e = r.exceptionDetails;
      throw new Error(`${(e.exception?.description ?? e.text).slice(0, 400)}\n  in: ${js.slice(0, 200)}`);
    }
    return r.result?.value;
  };
  D.page = (js) => D.top(`return await document.getElementById('page').contentWindow.eval(${JSON.stringify(`(async () => { ${js} })()`)});`);

  // ---- before the first picture: the page is loaded and made ready, its clock runs with the PC's
  // at: where the take begins in the film, seconds, so that a clock on the page agrees from take to take
  // lead: how long the page is given to get ready, seconds
  D.load = async ({ query = '', at = 0, lead = 6 } = {}) => {
    await send('Page.navigate', { url: `http://127.0.0.1:${port}/__film/stage.html` });
    for (let i = 0; i < 100 && !(await D.top('return !!window.stepTo;').catch(() => false)); i++) {
      await wait(100);
    }
    Object.assign(now, await D.top('return { ...now };'));
    const start = Date.parse(film.start) + at * 1000;
    D.starts = start;
    await D.top(`__film.wall = ${start - lead * 1000} - __film.now(); const page = document.getElementById('page');
      const loaded = new Promise((done) => { page.onload = done; }); page.src = ${JSON.stringify(film.page + query)}; await loaded;`);
  };
  // wait for something in the page before the film rolls: a js condition
  D.ready = async (js, seconds = 30) => {
    const until = Date.now() + seconds * 1000;
    while (!(await D.page(`return !!(${js});`).catch(() => false))) {
      if (Date.now() > until) {
        throw new Error(`waited in vain for: ${js}`);
      }
      await wait(60);
    }
  };
  D.wait = wait;
  // the clock is stopped: from here it moves a picture at a time
  D.roll = async () => {
    const early = await D.top(`return ${D.starts} - Date.now();`);
    if (early > 0) {
      await wait(early);
    } else {
      console.log(`  ${name}: ready ${(-early / 1000).toFixed(1)} s late, give load a longer lead`);
    }
    t = await D.top('return stopTime();');
    begun = t;
  };

  // ---- a picture further
  D.time = () => (t - begun) / 1000;
  D.step = async () => {
    if (stepping) {
      broken = 'two things step the film at once: an await is missing in the take';
    }
    if (broken) {
      throw new Error(broken);
    }
    stepping = true;
    t += 1000 / FPS;
    for (const m of moves) {
      m.put(t);
    }
    moves = moves.filter((m) => !m.done);
    const told = change;
    change = {};
    await D.top(`stepTo(${t}, ${JSON.stringify(told)});`);
    // a real mouse of the browser's, so :hover, drags and presses are the page's own
    await send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: now.px, y: now.py, button: held ? 'left' : 'none', buttons: held ? 1 : 0 });
    pictures++;
    if (pictures % every === 0) {
      const shot = await send('Page.captureScreenshot', { format: 'jpeg', quality: 93, optimizeForSpeed: true });
      if (!shot.data) {
        throw new Error(`no picture: ${JSON.stringify(shot.error)}`);
      }
      fs.writeFileSync(path.join(out, `${String(pictures / every).padStart(5, '0')}.jpg`), Buffer.from(shot.data, 'base64'));
    }
    stepping = false;
  };
  D.until = async (seconds) => {
    while (D.time() < seconds - 0.001) {
      await D.step();
    }
  };
  D.hold = (seconds) => D.until(D.time() + seconds);
  D.stepTill = async (js, seconds = 8) => {
    const until = D.time() + seconds;
    while (!(await D.page(`return !!(${js});`))) {
      if (D.time() > until) {
        throw new Error(`did not come: ${js}`);
      }
      await D.step();
    }
  };

  // ---- the stage. set: at once; go: over some time, not waited for (await D.after(it) to wait). a value of go may
  // be a function: then it is asked anew at every picture, so the pointer stays on its button while the camera moves
  D.now = now;
  D.set = (values) => {
    Object.assign(now, values);
    Object.assign(change, values);
  };
  D.go = (values, ms) => {
    const from = {};
    for (const k of Object.keys(values)) {
      from[k] = now[k];
    }
    const start = t;
    const move = { done: false };
    move.put = (at) => {
      const q = Math.min(1, (at - start) / ms);
      const next = {};
      for (const k of Object.keys(values)) {
        const to = typeof values[k] === 'function' ? values[k]() : values[k];
        next[k] = from[k] + (to - from[k]) * ease(q);
      }
      D.set(next);
      move.done = q >= 1;
    };
    moves.push(move);
    return move;
  };
  D.after = async (move) => {
    while (!move.done) {
      await D.step();
    }
  };
  D.words = (title, line = '') => D.set({ title, line });
  D.camera = (x, y, zoom, ms = 1000) => D.go({ cx: x, cy: y, z: zoom }, ms);
  D.whole = (ms = 1000) => D.camera(film.size.w / 2, film.size.h / 2, fitZoom(film.size), ms);

  // ---- the voice: say begins a line and does not wait, said waits till it is over (and a little more)
  let quiet = 0;
  D.say = (id) => {
    log.push({ t: D.time(), voice: id });
    quiet = D.time() + lineLength(folder, id).seconds;
  };
  D.said = (more = 0) => D.until(quiet + more);
  D.sound = (sound, side = 0) => {
    log.push({ t: D.time(), sound, side });
  };

  // ---- the mouse. a place is a css selector (its middle), [selector, across, down] with 0 to 1 inside it, or
  // the page's own pixels [x, y]
  D.place = async (place) => {
    if (Array.isArray(place) && typeof place[0] === 'number') {
      return place;
    }
    const [selector, across, down] = Array.isArray(place) ? place : [place, 0.5, 0.5];
    const at = await D.page(`const e = document.querySelector(${JSON.stringify(selector)}); if (!e) { return null; }
      const r = e.getBoundingClientRect(); return [r.left + r.width * ${across}, r.top + r.height * ${down}];`);
    if (!at) {
      throw new Error(`nothing on the page is ${selector}`);
    }
    return at;
  };
  D.move = async (place, ms = 700) => {
    const [x, y] = await D.place(place);
    await D.after(D.go({ px: () => toFrame(film.size, now, x, y)[0], py: () => toFrame(film.size, now, x, y)[1] }, ms));
  };
  D.down = async () => {
    held = true;
    await D.top(`ring(${now.px}, ${now.py});`);
    await send('Input.dispatchMouseEvent', { type: 'mousePressed', x: now.px, y: now.py, button: 'left', buttons: 1, clickCount: 1 });
  };
  D.up = async () => {
    await send('Input.dispatchMouseEvent', { type: 'mouseReleased', x: now.px, y: now.py, button: 'left', buttons: 0, clickCount: 1 });
    held = false;
  };
  D.click = async (place, ms = 700) => {
    await D.move(place, ms);
    await D.step();
    await D.down();
    await D.step();
    await D.step();
    await D.up();
  };
  D.drag = async (from, to, ms = 800) => {
    await D.move(from);
    await D.down();
    await D.move(to, ms);
    await D.step();
    await D.up();
  };
  D.type = async (text, each = 0.1) => {
    for (const letter of text) {
      await send('Input.insertText', { text: letter });
      D.sound('key', 0.2);
      await D.hold(each);
    }
  };

  // ---- a finger on the device's screen, 0 to 1 across and down. it is only drawn: what it does, tell the page
  D.finger = async (x, y, ms = 600) => {
    if (!now.finger) {
      D.set({ fx: x + 0.2, fy: y + 0.5 });
      D.go({ finger: 1 }, 250);
    }
    await D.after(D.go({ fx: x, fy: y }, ms));
    await D.after(D.go({ press: 1 }, 90));
    await D.top('ringOnDevice();');
    D.sound('tap', -0.2);
  };
  D.fingerAway = () => {
    D.go({ press: 0 }, 120);
    D.go({ finger: 0, fx: now.fx + 0.15, fy: now.fy + 0.4 }, 600);
  };

  // ---- the take itself
  await send('Page.enable');
  await send('Runtime.enable');
  await send('Emulation.setTimezoneOverride', { timezoneId: film.timezone });
  await send('Emulation.setDeviceMetricsOverride', { width: LAYOUT.frame.w, height: LAYOUT.frame.h, deviceScaleFactor: 1, mobile: false });
  const started = Date.now();
  let whole = true;
  try {
    await take(D);
  } catch (e) {
    whole = false;
    console.log(`  ${name} STOPPED: ${e.message}`);
    const shot = await send('Page.captureScreenshot', { format: 'jpeg', quality: 80 });
    if (shot.data) {
      fs.writeFileSync(path.join(folder, 'out', `${name}-stopped.jpg`), Buffer.from(shot.data, 'base64'));
    }
  }
  const heard = (await D.top('return __film.log;').catch(() => null)) ?? [];
  for (const s of heard) {
    log.push({ t: (s.t - begun) / 1000, sound: s.sound, side: s.side });
  }
  log.sort((a, b) => a.t - b.t);
  fs.writeFileSync(path.join(folder, 'out', `${name}.json`), JSON.stringify({ name, whole, pictures: Math.floor(pictures / every), every, log }, null, 1));
  await close();
  console.log(`${name}: ${pictures} pictures, ${D.time().toFixed(2)} s of film in ${((Date.now() - started) / 1000).toFixed(0)} s, ${heard.length} sounds${whole ? '' : ', STOPPED'}`);
  return whole;
};
