// The page: one board on the cable or the twin, its settings in a form, what it said in words.
import { Link } from './link.js';
import { makeTwin } from './twinport.js';

const $ = (id) => document.getElementById(id);
const F = (k) => document.getElementById(`f-${k}`);   // a field of the form, by its id
const bytes = (s) => new TextEncoder().encode(s).length;   // the board's texts are counted in UTF-8 bytes

let link = null;
let cfg = null;                                        // what the board said last, to send only what changed
let busy = false;
let wifiWatch = null;

const THEMES = [
  { name: 'Night', bg: '#0e1526', fg: '#9fd3ff' },
  { name: 'Day', bg: '#efe9dc', fg: '#1b2a3a' },
  { name: 'Amber', bg: '#1a1206', fg: '#ffb347' },
  { name: 'Sea', bg: '#05282c', fg: '#7fe0d0' },
];

function say(text, kind = '') {
  const p = $('say');
  p.textContent = text;
  p.className = kind;
}

/* the password's value never reaches the page's own log */
const mask = (line) => line.replace(/("pass"\s*:\s*)"(?:[^"\\]|\\.)*"/g, '$1"***"');

function log(dir, line) {
  const pre = $('log');
  pre.textContent += `${dir} ${line}\n`;
  const all = pre.textContent.split('\n');
  if (all.length > 400) {
    pre.textContent = all.slice(-400).join('\n');
  }
  pre.scrollTop = pre.scrollHeight;
}

function wifiWords(code) {
  if ([15, 202, 204].includes(code)) {
    return 'the password looks wrong';
  }
  if ([201, 210, 211].includes(code)) {
    return 'the network is not found: is it 2.4 GHz, and is the name exact?';
  }
  return `reason ${code}`;
}

function showFace(c) {
  const t = THEMES[c.theme] ?? THEMES[0];
  const face = $('face');
  face.style.background = t.bg;
  face.style.color = t.fg;
  face.style.setProperty('--glow', String(0.35 + c.bright * 0.16));
  $('face-name').textContent = c.name;
  $('face-home').textContent = `${c.lat.toFixed(5)}, ${c.lon.toFixed(5)}`;
  $('face-every').textContent = `a reading every ${c.every} s, ${c.units ? 'imperial' : 'metric'}`;
  $('face-bars').textContent = '\u2588'.repeat(c.bright) + '\u2591'.repeat(4 - c.bright);
}

function showWifi(c) {
  const words = { off: 'off, no network kept', joining: `joining ${c.ssid}`, up: `on ${c.ssid} as ${c.ip}`, down: `${c.ssid} not joined yet` };
  $('who-wifi').textContent = words[c.wifi] ?? c.wifi;
}

function fill(c) {
  cfg = c;
  F('name').value = c.name;
  F('lat').value = c.lat;
  F('lon').value = c.lon;
  F('theme').value = String(c.theme);
  F('units').value = String(c.units);
  F('bright').value = String(c.bright);
  $('bright-out').textContent = String(c.bright);
  F('every').value = String(c.every);
  F('ssid').value = c.ssid;
  F('pass').value = '';
  F('open').checked = false;
  F('pass').disabled = false;
  F('pass').placeholder = c.pass_kept ? 'a password is kept: empty keeps it' : 'none kept';
  showFace(c);
  showWifi(c);
}

/* a write the cable did not take, in words */
const cableWords = (e) => `Nothing went: ${e.message}. Take the cable out, put it back, and connect again.`;

async function read() {
  let c;
  try {
    c = await link.config();
  } catch (e) {
    say(cableWords(e), 'bad');
    return null;
  }
  if (!c) {
    say('The board did not say its settings. Is it restarting? READ WHAT IT HAS again in a second.', 'bad');
    return null;
  }
  fill(c);
  return c;
}

async function let_go() {
  stopWatch();
  const l = link;
  link = null;
  cfg = null;
  $('board').hidden = true;
  $('form').hidden = true;
  $('leave').hidden = true;
  await l?.close();
}

async function attach(port, twin) {
  if (busy) {
    return;
  }
  busy = true;
  try {
    await let_go();
    $('twinbox').hidden = !twin;
    const l = new Link(port);
    link = l;
    window.page.link = l;
    l.onLine = (line) => {
      log('<', line);
      heardWifi(line);
    };
    l.onSent = (line) => log('>', mask(line));
    say(twin ? 'Waking the twin...' : 'Asking the board who it is...');
    try {
      await l.open();
    } catch (e) {
      link = null;
      say(e.message, 'bad');
      return;
    }
    l.onLost = () => {
      if (link === l) {
        say('The cable went quiet: the board was unplugged, or its USB chip stopped. Connect it again.', 'bad');
        let_go();
      }
    };
    const who = await l.hello();
    if (!who || who.other) {
      say(who ? `This board runs other firmware (${who.other}). Flash this one first: esp32\\BUILD.BAT with its port.`
        : 'No board of ours answered: the wrong port, or this firmware is not on it yet.', 'bad');
      await let_go();
      return;
    }
    $('who-fw').textContent = `settings-over-usb ${who.version}`;
    $('who-build').textContent = who.build;
    $('who-mac').textContent = who.mac.match(/../g).join(':');
    if (!(await read())) {
      return;
    }
    $('board').hidden = false;
    $('form').hidden = false;
    $('leave').hidden = false;
    say(twin ? 'The twin answers: the board\'s own code, in this page. Change something and SEND.'
      : 'The board answers. Change something and SEND.', 'good');
  } finally {
    busy = false;
  }
}

function stopWatch() {
  clearTimeout(wifiWatch?.timer);
  wifiWatch = null;
}

/* after a SET with a network: the board's WIFI lines, said in words. three DOWNs in a row is an answer */
function watchWifi() {
  clearTimeout(wifiWatch?.timer);
  wifiWatch = { downs: 0 };
  wifiWatch.timer = setTimeout(() => {
    wifiWatch = null;
    say('No news of the WiFi in 40 s. The settings are kept; the board keeps trying.', 'bad');
  }, 40000);
}

function heardWifi(line) {
  const m = /^OWLOS WIFI (JOINING|UP|DOWN|OFF) ?(.*)$/.exec(line);
  if (!m || !cfg) {
    return;
  }
  cfg.wifi = { JOINING: 'joining', UP: 'up', DOWN: 'down', OFF: 'off' }[m[1]];
  cfg.ip = m[1] === 'UP' ? m[2] : '';
  showWifi(cfg);
  if (!wifiWatch) {
    return;
  }
  if (m[1] === 'UP') {
    stopWatch();
    say(`Kept, and on the WiFi as ${m[2]}.`, 'good');
  } else if (m[1] === 'DOWN' && ++wifiWatch.downs >= 3) {
    stopWatch();
    say(`Kept, but the board cannot join the WiFi: ${wifiWords(Number(m[2]))}. It keeps trying.`, 'bad');
  } else if (m[1] === 'OFF') {
    stopWatch();
    say('Kept. The WiFi is off: no network is kept now.', 'good');
  }
}

/* only what changed goes: a field left as the board said it stays as it is on the board */
function changes() {
  const set = {};
  const name = F('name').value.trim();
  if (name !== cfg.name) {
    if (bytes(name) < 1 || bytes(name) > 23) {
      throw new Error('The name is 1 to 23 bytes (a letter past English takes two or more).');
    }
    set.name = name;
  }
  for (const k of ['lat', 'lon']) {
    const v = Math.round(Number(F(k).value) * 1e5) / 1e5;
    if (F(k).value.trim() === '' || !Number.isFinite(v)) {
      throw new Error('Home is two numbers, latitude and longitude.');
    }
    if (Math.abs(v - cfg[k]) > 5e-6) {
      set[k] = v;
    }
  }
  for (const k of ['theme', 'units', 'bright', 'every']) {
    const v = Number(F(k).value);
    if (v !== cfg[k]) {
      set[k] = v;
    }
  }
  const ssid = F('ssid').value;
  if (ssid !== cfg.ssid) {
    if (bytes(ssid) > 32) {
      throw new Error('A network\'s name is up to 32 bytes.');
    }
    set.ssid = ssid;
  }
  if (F('open').checked) {
    set.pass = '';
  } else if (F('pass').value !== '') {
    if (bytes(F('pass').value) < 8 || bytes(F('pass').value) > 63) {
      throw new Error('A WiFi password is 8 to 63 bytes.');
    }
    set.pass = F('pass').value;
  }
  return set;
}

async function send(e) {
  e.preventDefault();
  if (busy || !link) {
    return;
  }
  let set;
  try {
    set = changes();
  } catch (err) {
    say(err.message, 'bad');
    return;
  }
  if (!Object.keys(set).length) {
    say('Nothing changed: nothing sent.');
    return;
  }
  busy = true;
  try {
    const wifi = 'ssid' in set || 'pass' in set;
    if (wifi) {
      watchWifi();                                     // before the SET: the board says JOINING right after it
    }
    let a;
    try {
      a = await link.sendSet(set);
    } catch (err) {
      stopWatch();
      say(cableWords(err), 'bad');
      return;
    } finally {
      F('pass').value = '';                            // typed once, sent once, gone from the page
    }
    if (!a) {
      stopWatch();
      say('The board did not confirm the settings. Is it restarting? READ WHAT IT HAS to see what it kept.', 'bad');
      return;
    }
    if (a.startsWith('OWLOS ERR')) {
      stopWatch();
      say(`The board refused, and kept none of it: ${a.slice(10)}.`, 'bad');
      return;
    }
    await read();
    if (!wifi) {
      say('Kept: the board has it in its flash.', 'good');
    } else if (wifiWatch) {
      say('Kept. Joining the WiFi...');
    }                                                  // else the WiFi's news came first, and said it already
  } finally {
    busy = false;
  }
}

window.page = { link: null };                          // a test reaches the link: window.page.link

$('connect').addEventListener('click', async () => {
  if (!('serial' in navigator)) {
    say('This browser has no Web Serial. Use Chrome or Edge on a computer, or TRY THE TWIN.', 'bad');
    return;
  }
  let port;
  try {
    port = await navigator.serial.requestPort();
  } catch (e) {
    say(e.name === 'NotFoundError' ? 'No port was picked.' : `No port: ${e.message}`, 'bad');
    return;
  }
  attach(port, false);
});

$('try').addEventListener('click', async () => {
  const port = await makeTwin();
  window.twinPort = port;                              // a test breaks its cable: twinPort.mute = true
  attach(port, true);
});

$('leave').addEventListener('click', async () => {
  await let_go();
  say('Let go: the port is free for the flasher or a monitor.');
});

$('read').addEventListener('click', async () => {
  if (busy || !link) {
    return;
  }
  busy = true;
  try {
    if (await read()) {
      say('That is what the board has.');
    }
  } finally {
    busy = false;
  }
});

$('form').addEventListener('submit', send);
F('bright').addEventListener('input', () => {
  $('bright-out').textContent = F('bright').value;
});
F('open').addEventListener('change', () => {
  F('pass').disabled = F('open').checked;
});

for (const [id, act] of [['t-mute', (p) => { p.mute = !p.mute; return p.mute ? 'The cable carries nothing back now.' : 'The cable carries again.'; }],
  ['t-stuck', (p) => { p.stuck = !p.stuck; return p.stuck ? 'The USB chip takes nothing now.' : 'The USB chip takes again.'; }],
  ['t-noise', (p) => { p.noise(); return 'A framing error on the line, as a restart makes.'; }],
  ['t-restart', (p) => { p.restart(); return 'The twin was powered off and on.'; }],
  ['t-erase', (p) => { p.erase(); return 'The twin\'s flash was erased: a new board.'; }],
  ['t-unplug', (p) => { p.unplug(); setTimeout(() => p.plug(), 1000); return 'The cable was pulled out; it is back in a second.'; }]]) {
  $(id).addEventListener('click', () => {
    if (window.twinPort) {
      $('break-said').textContent = act(window.twinPort);
    }
  });
}

// index.html?check: the page's own check against the twin, each thing it tries ok or FAIL (check.js)
if (new URLSearchParams(location.search).has('check')) {
  import('./check.js').then((m) => m.check());
}
