// The page: your boards over USB. Connect, flash, and each board's own screen beside its settings.
// A Screen is the radar's own code built for that display; with a board on the cable it shows that
// board's planes, and a touch on either side reaches the other.

import { Link } from './link.js';
import { Shell } from './console/shell.js';
import { CORE_COMMANDS, CORE_GROUPS } from './console/commands.js';
import { Terminal } from './term.js';
import { Desk } from './win.js';
import { Tiles } from './tiles.js';
import { kindOf } from './cockpit/index.js';
import { BoardPaths, BOARD_GROUPS, boardCommands } from './board-console.js';
import { startStats, askHelp, helpAnswer, onHelp, reportFlash, reportCable } from './stats.js';
import { MapLink } from './map-link.js';
import { unpackFrame } from './map/js/deskpic.js';
import { keepDesk, keptDesk, forgetDesk } from './desk-kept.js';
import { MAP_GROUPS, mapCommands } from './map-console.js';

const $ = (id) => document.getElementById(id);
const wait = (ms) => new Promise((r) => setTimeout(r, ms));
const fmt = (n) => n.toLocaleString('en-US');
const esc = (t) => String(t).replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));

// led: an RGB LED on the board (core/config.h RADAR_HAS_LED). SET's LED tab is ALARM on the others, the screen alone.
// redpin: its red on GPIO 4 or 22, nothing tells which (RADAR_LED_RED_PIN): SET's RED ON
// tube: the beam radar's face, 0.19 on (core/config.h RADAR_TUBE): three colours, one for the whole board (THEMES_TUBE)
// was: the twin a board had before its own came (twinFor): its versions from before that one show it
const BOARDS = {
  ili9341: { name: '2.8" CYD', spec: 'ESP32-2432S028R or E32R28T, 320x240, resistive touch', chip: 'esp32', w: 320, h: 240, inch: 2.8, touch: 'resistive', twin: 'Twin1', shot: 'boards/ili9341.png', yellow: true, screens: 'three', led: true, redpin: true },
  st7796: { name: '3.5" CYD', spec: 'ESP32-3248S035 or E32R35T, 480x320, touch', chip: 'esp32', w: 480, h: 320, inch: 3.5, touch: 'resistive or capacitive', twin: 'Twin2', shot: 'boards/st7796.png', yellow: true, led: true, redpin: true },
  esp2432s032: { name: '3.2" CYD', spec: 'ESP32-2432S032, 320x240 IPS, touch, experimental', chip: 'esp32', w: 320, h: 240, inch: 3.2, touch: 'resistive or capacitive', twin: 'Twin20', was: 'Twin1', shot: 'boards/ili9341.png', yellow: true, screens: 'two', led: true, redpin: true },
  ili9486: { name: '3.5" RPi LCD', spec: 'on OWLOSAirQuality, no touch', chip: 'esp32', w: 480, h: 320, inch: 3.5, touch: 'none', twin: 'Twin8', shot: 'boards/ili9486.png' },
  // LazyManJoe's (pull request #17): the ST77922 on QSPI, its own touch. USB-C is the S3's own USB
  fnk0104n: { name: '3.5" Freenove FNK0104N', spec: 'ESP32-S3, 480x320 IPS, capacitive touch, experimental', chip: 's3', w: 480, h: 320, inch: 3.5, touch: 'capacitive', twin: 'Twin21', was: 'Twin2', shot: 'boards/st7796.png', led: true },
  gc9a01: { name: '1.28" round', spec: 'Elecrow CrowPanel, ESP32-C3', chip: 'c3', w: 240, h: 240, inch: 1.28, touch: 'capacitive', round: true, twin: 'Twin4', shot: 'boards/gc9a01.png' },
  '2424s012c': { name: '1.28" round ESP32-2424S012C', spec: 'ESP32-C3, GC9A01 240x240, CST816 capacitive touch, experimental', chip: 'c3', w: 240, h: 240, inch: 1.28, touch: 'capacitive', round: true, twin: 'Twin4', shot: 'boards/gc9a01.png' },
  // 0.18.5 beta, not run on one yet: the 2424S012C's chips on an S3 with PSRAM, its USB-C through a CH343P
  wave128: { name: '1.28" round Waveshare Touch-LCD-1.28', spec: 'ESP32-S3, GC9A01 240x240, CST816 capacitive touch, experimental', chip: 's3', w: 240, h: 240, inch: 1.28, touch: 'capacitive', round: true, twin: 'Twin4', shot: 'boards/gc9a01.png' },
  nmcydc5: { name: '2.8" NM-CYD-C5', spec: 'ESP32-C5, 320x240, resistive touch', chip: 'c5', w: 320, h: 240, inch: 2.8, touch: 'resistive', twin: 'Twin17', was: 'Twin1', shot: 'boards/ili9341.png', screens: 'two', led: true },
  zlx2: { name: '2.8" ZLX-ESP32-2', spec: 'ESP32-C5, 320x240, resistive touch, experimental', chip: 'c5', w: 320, h: 240, inch: 2.8, touch: 'resistive', twin: 'Twin19', was: 'Twin1', shot: 'boards/ili9341.png', screens: 'two' },
  es3c28p: { name: '2.8" LCDWIKI ES3C28P', spec: 'ESP32-S3, 320x240, capacitive touch', chip: 's3', w: 320, h: 240, inch: 2.8, touch: 'capacitive', twin: 'Twin16', was: 'Twin1', shot: 'boards/ili9341.png', screens: 'three', led: true },
  cores3: { name: '2" M5Stack CoreS3', spec: 'ESP32-S3, 320x240 IPS, capacitive touch, the CoreS3 SE too, experimental', chip: 's3', w: 320, h: 240, inch: 2, touch: 'capacitive', twin: 'Twin1', shot: 'boards/ili9341.png', noboot: true },
  crowadv28: { name: '2.8" CrowPanel Advance', spec: 'ESP32-S3, 320x240 IPS, capacitive touch', chip: 's3', w: 320, h: 240, inch: 2.8, touch: 'capacitive', twin: 'Twin18', was: 'Twin1', shot: 'boards/ili9341.png', screens: 'two' },
  crowadv50: { name: '5" CrowPanel Advance', spec: 'ESP32-S3, 800x480 IPS, capacitive touch', chip: 's3', w: 800, h: 480, inch: 5, touch: 'capacitive', twin: 'Twin', shot: 'boards/crowadv50.png', screens: 'two' },
  // plain DIS07050H: BOOT is the panel clock
  crow50: { name: '5" CrowPanel', spec: 'ESP32-S3, 800x480, capacitive touch, experimental', chip: 's3', w: 800, h: 480, inch: 5, touch: 'capacitive', twin: 'Twin15', was: 'Twin', shot: 'boards/crowadv50.png', screens: 'two', noboot: true },
  jc8048w550: { name: '5" Guition JC8048W550', spec: 'ESP32-S3, 800x480, capacitive touch', chip: 's3', w: 800, h: 480, inch: 5, touch: 'capacitive', twin: 'Twin13', was: 'Twin', shot: 'boards/crowadv50.png', screens: 'two' },
  tab5: { name: '5" M5Stack Tab5', spec: 'ESP32-P4 and C6, 1280x720 IPS, capacitive touch, experimental', chip: 'p4', w: 1280, h: 720, inch: 5, touch: 'capacitive', twin: 'Twin11', was: 'Twin', shot: 'boards/tab5.png' },
  esp4827s043: { name: '4.3" ESP32-4827S043C', spec: 'ESP32-S3, 480x272, capacitive touch, experimental', chip: 's3', w: 480, h: 272, inch: 4.3, touch: 'capacitive', twin: 'Twin5', shot: 'boards/esp4827s043.png', screens: 'two' },
  // 0.19 beta: the same size, another board, its panel on QSPI. one build for the C (GT911) and the R (XPT2046)
  jc4827w543: { name: '4.3" Guition JC4827W543', spec: 'ESP32-S3, 480x272 IPS, touch, experimental', chip: 's3', w: 480, h: 272, inch: 4.3, touch: 'resistive or capacitive', twin: 'Twin5', shot: 'boards/esp4827s043.png', screens: 'negative' },
  // its BOOT is the screen's clock line: nothing to press while it runs
  crow70: { name: '7" CrowPanel 7.0', spec: 'ESP32-S3, 800x480, capacitive touch, experimental', chip: 's3', w: 800, h: 480, inch: 7, touch: 'capacitive', twin: 'Twin14', was: 'Twin', shot: 'boards/crowadv50.png', screens: 'two', noboot: true },
  // Michael Caldwell-Waller's (chipguyhere): the sweep at the panel's own frame rate. on the 7 and the
  // 7B BOOT is a line of the panel. the JC8012's touch firmware lives in NVS, so an erase takes it too
  wave7: { name: '7" Waveshare Touch-LCD-7', spec: 'ESP32-S3, 800x480, capacitive touch, experimental', chip: 's3', w: 800, h: 480, inch: 7, touch: 'capacitive', twin: 'Twin9', was: 'Twin', shot: 'boards/wave7.png', noboot: true, tube: true },
  wave7b: { name: '7" Waveshare Touch-LCD-7B', spec: 'ESP32-S3, 1024x600, capacitive touch, experimental', chip: 's3', w: 1024, h: 600, inch: 7, touch: 'capacitive', twin: 'Twin10', was: 'Twin', shot: 'boards/wave7b.png', noboot: true },
  jc8012: { name: '10.1" Guition JC8012P4A1C', spec: 'ESP32-P4 and C6, 1280x800, capacitive touch, experimental', chip: 'p4', w: 1280, h: 800, inch: 10.1, touch: 'capacitive, its firmware installed once (see the README)', twin: 'Twin12', was: 'Twin', shot: 'boards/jc8012.png', nvsfw: true },
  // the 4.2" e-paper (0.17 on): its own screen in 4 greys, printed when it changes. keys and a dial, no touch
  epd400: { name: '4.2" CrowPanel E-Paper', spec: 'ESP32-S3, 400x300 e-paper, 4 greys, keys and a dial', chip: 's3', w: 400, h: 300, inch: 4.2, touch: 'none, keys and a dial', twin: 'Twin6', shot: 'boards/epd400.png', keys: true },
  // 0.18 beta, none run on one yet: an ILI9488 wired by hand (18-bit pixels), the WT32S3 (its screen on an 8-bit
  // parallel bus), the 1.9" HW-656 (320x170, its own twin, BOOT alone as on the RPi LCD)
  ili9488s3: { name: '3.5" ILI9488 on an ESP32-S3', spec: 'wired by hand, 480x320, resistive touch, experimental', chip: 's3', w: 480, h: 320, inch: 3.5, touch: 'resistive', twin: 'Twin22', was: 'Twin2', shot: 'boards/st7796.png' },
  wt32s3: { name: '2.8" WT32S3-28S PRO', spec: 'ESP32-S3, 320x240 IPS, capacitive touch, experimental', chip: 's3', w: 320, h: 240, inch: 2.8, touch: 'capacitive', twin: 'Twin23', was: 'Twin1', shot: 'boards/ili9341.png', screens: 'two' },
  hw656: { name: '1.9" ESP32 HW-656', spec: 'ESP32, 320x170 IPS, no touch, experimental', chip: 'esp32', w: 320, h: 170, inch: 1.9, touch: 'none', twin: 'Twin7', shot: 'boards/hw656.png' },
};
const CHIP_NAME = { esp32: 'ESP32', s3: 'ESP32-S3', c3: 'ESP32-C3', c5: 'ESP32-C5', p4: 'ESP32-P4' };
const THEMES = ['arctic', 'phosphor', 'amber', 'crimson', 'synth'];
/* a tube board's colours (tube in BOARDS), 0.19 on: its radars' three, one for the whole board, in the places of the
 * first three (core/ui.c). it takes no other: offered all five, CRIMSON or SYNTH would show here and not on the board */
const THEMES_TUBE = ['sci-fi', 'emerald', 'amber'];
const themesOf = (build, version) => (BOARDS[build]?.tube && version && !older(version, '0.19') ? THEMES_TUBE : THEMES);
const LOOKS = ['radar', 'map', 'classic', 'weather'];  // core/ui.h LOOK_*, in its order
const WX_PAGES = ['dial', 'pressure', 'temperature'];  // the WEATHER look's pages, core/ui.h WXP_*
const WX_EVERY_MS = 30 * 60 * 1000;                    // a screen's forecast asked again, as often as the board asks
const WX_RETRY_MS = 60 * 1000;                         // and after an answer that did not come
const RANGES = [2, 5, 10, 25, 50, 100, 250];
// type and cards: 0.17 on (issues #12 and #20). cards on: the map seen through the cards under the writing
const SWITCHES = { vectors: 'Vectors', clock: 'UTC clock', block: 'Data block', conflict: 'Conflict', type: 'Type, not height', cards: 'Clear cards',
  autopilot: 'Autopilot', beam_step: 'Beam steps', lost: 'Lost planes' };
/* a few words each under the LOOK row: people new to radars came, and the names told them nothing. as the README
 * says them */
const LOOK_WORDS = { radar: 'the planes round your home on a radar scope', map: 'a map, north up, home in the middle', classic: 'the same map in OpenStreetMap\'s colours', weather: 'the forecast and the weather now' };
/* the console's words for the rest of the board's SET page, each list in the order the board numbers it: LABELS
 * (core/ui_pages.c: 0 ALL, 1 PICKED), DISTANCE, ALTITUDE and SPEED (core/ui.h DIST_*, ALT_*, SPEED_*), and the
 * LED's events, how bright and how long (core/light.h LIGHT_*) */
const LABELS = ['all', 'picked'];
const DISTANCES = ['km', 'nm', 'mi'];
const ALTITUDES = ['ft', 'm'];
const SPEEDS = ['kt', 'kmh', 'mph'];                   // the planes' speed (0.19 on), the words WIND has
const SPEEDS_SHOWN = ['KNOTS', 'KM/H', 'MPH'];         // as the board's own SET has them
const LED_EVENTS = ['sos', 'range', 'takeoff', 'landing', 'near', 'nodata', 'weather'];
const LED_LEVELS = ['low', 'mid', 'high'];
const LED_HOLDS = ['touch', '10s', 'while'];
const LED_NEAR = [1, 2, 5, 10];                        // HOW NEAR, in the board's distance unit
const FL_MAX = 450;                                    // LOWEST and HIGHEST go up to here: core/ui.h SCOPE_FL_MAX
const WATCH_MAX = 8;                                  // planes to follow: core/watch.h
/* the board's settings the page's radar has none of, by their console words: the key a SET sends it under, the
 * words in the order the board numbers them, the values sent instead of that number where they differ, and the
 * BOARDS mark a board needs for it to mean anything */
const OWN = {
  source: { key: 'src', words: ['free', 'fr24'], values: ['free', 'fr24'] },
  server: { key: 'server', words: ['adsb.lol', 'adsb.fi'] },          // FREE SERVER, core/ui.c SERVER_NAME's order
  count_me: { key: 'help', words: ['off', 'on'], values: [2, 1] },   // COUNT ME: 1 yes, 2 no, 0 never asked
  led_near: { key: 'led_near', words: LED_NEAR.map(String), values: LED_NEAR },
  led_level: { key: 'led_level', words: LED_LEVELS, need: 'led' },
  led_hold: { key: 'led_hold', words: LED_HOLDS },
  led_red: { key: 'led_red', words: ['4', '22'], values: [4, 22], need: 'redpin' },   // the GPIO the red is on
  dimming: { key: 'bl_pwm', words: ['off', 'on'] },
};
const owns = (u, n) => u.cfg?.[n.key] !== undefined && (!n.need || BOARDS[u.build][n.need]);
const SWEEPS = ['full', 'dim', 'off', 'medium', 'classic'];   // the radar's beam, core/ui.h SWEEP_*, in its order (0.17 on, issue #14)
// the big face (0.19 on, an S3 with 800x480 or more): its beam off, soft (FULL), medium or classic, DIM only if set before
const bigFace = (u) => Boolean(u && BOARDS[u.build].chip === 's3' && BOARDS[u.build].w >= 800 && u.version && !older(u.version, '0.19'));
function sweepChips(u, s) {
  const big = bigFace(u);
  const words = big ? ['off', ...(s.opts.sweep === 1 ? ['dim'] : []), 'full', 'medium', 'classic'] : SWEEPS.slice(0, 3);
  return words.map((w) => sChip(big && w === 'full' ? 'SOFT' : w.toUpperCase(), `sweep=${w}`, s.opts.sweep === SWEEPS.indexOf(w))).join('');
}
const FRAMES = ['glow', 'plain'];                      // the buttons and the screen's corners, core/ui.h scope_opt_t frames (0.18.5 on, issue #21)
const BACKLIGHTS = [100, 50, 25, 10, 5, 2];           // the board's BACKLIGHT steps, % as core/ui.h has them (5 and 2: 0.17)
/* the steps a board has: as many as it says (backlights, 0.17 on), 4 when it says none. offered all six, a 0.16
 * board dropped 5% and 2% and still said OK, and the console said they were set (the review of 2026-12-02) */
const lights = (u) => BACKLIGHTS.slice(0, u?.cfg?.backlights ?? 4);
const ALERTS = ['storm', 'pressure', 'air', 'radiation'];   // the board's weather warnings: bit k is WXA_* k (core/weather.h)
const NAMES = ['soft', 'thin', 'bold'];                // the map's names on the dark looks, core/ui.h NAMES_*, in its order
/* the weather and the look taking turns, minutes: the steps of the board's WEATHER FOR (0 off) and LOOK FOR, core/ui.c
 * TURN_WX and TURN_LOOK. the console's words: wx_for=off|1|2.., look_for=1|2.. */
const TURNS = { wx_for: [0, 1, 2, 3, 5, 10], look_for: [1, 2, 3, 5, 10, 15, 30, 60] };
/* the board's weather units: the console's words, in the order core/ui.h numbers them, 0 auto (home's country's own),
 * and what a chip says */
const UNITS = {
  temp: { key: 'temp_unit', title: 'Temperature', words: ['auto', 'c', 'f'], shown: ['AUTO', '°C', '°F'] },
  pressure: { key: 'pressure_unit', title: 'Pressure', words: ['auto', 'hpa', 'mmhg', 'inhg'], shown: ['AUTO', 'HPA', 'MMHG', 'INHG'] },
  wind: { key: 'wind_unit', title: 'Wind', words: ['auto', 'kmh', 'ms', 'mph', 'kt'], shown: ['AUTO', 'KM/H', 'M/S', 'MPH', 'KT'] },
  rain: { key: 'rain_unit', title: 'Rain', words: ['auto', 'mm', 'in'], shown: ['AUTO', 'MM', 'IN'] },
};
const KEPT = 'owlos.boards';                           // the boards this browser knows, by MAC. it stays here

// the weather's warnings or the LED's events that are on, as the console writes them: none, or their names with commas
function maskWords(mask, names) {
  return mask ? names.filter((a, i) => mask & (1 << i)).join(',') : 'none';
}

// and back: all, none, or names with commas. -1 for a name that is none of them
function wordsMask(value, names) {
  if (value === 'all') {
    return (1 << names.length) - 1;
  }
  if (value === 'none') {
    return 0;
  }
  let mask = 0;
  for (const name of (value ?? '').split(',')) {    // set alerts, with no = and no value: none of them
    const k = names.indexOf(name);
    if (k < 0) {
      return -1;
    }
    mask |= 1 << k;
  }
  return mask;
}

let newest = '0';                                      // the stable: what version.json says every board
let beta = '';                                         // the beta beside it, '' when there is none
let betaBoards = [];                                   // the boards the beta was built for (fw/versions.json)
let stableBoards = null;                               // and the stable, read with them. null: every board

const older = (a, b) => a.localeCompare(b, 'en', { numeric: true }) < 0;
// a board new in the beta has no stable build: the beta is the only version for it
const inStable = (build) => !stableBoards || stableBoards.includes(build);

/* the version a board goes to: one above the stable runs a beta and follows the betas, or the stable a
 * beta became. so does a board the stable has no build for. every other board follows the stable */
function follows(u) {
  const ahead = u.version && (older(newest, u.version) || !inStable(u.build));
  return beta && ahead && betaBoards.includes(u.build) ? beta : newest;
}

/* where a version of a board's firmware is on the site: the stable in fw/<board>, a beta in its own folder */
const fwDir = (build, ver) => (ver === newest ? `fw/${build}` : `fw/${ver}/${build}`);

/* each version's radar, so a board's window shows the screen of the version it runs: the site keeps them in
 * radar/<version>/ as it keeps their firmware (.github/twins.sh), radar/versions.json lists them. the page's own,
 * radar/twin*.js, is the newest build's: fetched when the demo or a board first needs it
 * (twinFactory). none listed (an older site, a look on this PC): every board gets the page's own */
let twinsKept = null;                                  // { current, versions: [{ version, twins }] }
const twinsAsked = fetch('radar/versions.json', { cache: 'no-cache' })
  .then((r) => (r.ok ? r.json() : null))
  .then((j) => {
    const fine = (x) => /^[0-9]+(\.[0-9]+)*$/.test(x?.version) && Array.isArray(x.twins) && x.twins.every((t) => /^twin[0-9]*$/.test(t));
    if (j && typeof j.current === 'string' && Array.isArray(j.versions) && j.versions.every(fine)) {
      twinsKept = j;
    }
  })
  .catch((e) => console.warn(e));

/* the radar for a board of this build on this version: its version's, or the oldest kept after it (a beta a newer
 * number replaced, a version from before the site kept them), or the newest kept. a board with a twin of its own
 * since a version (BOARDS was: the one before it) has the one before on the older versions. { src, version, name },
 * src null: the page's own, name: its factory */
function twinFor(build, version) {
  const b = BOARDS[build];
  const kept = (twinsKept?.versions ?? []).slice().sort((x, y) => (older(x.version, y.version) ? -1 : 1));
  const first = kept.find((x) => x.twins.includes(b.twin.toLowerCase()));      // the first version with its own
  const name = b.was && version && first && older(version, first.version) ? b.was : b.twin;
  const file = name.toLowerCase();
  const have = kept.filter((x) => x.twins.includes(file));
  const pick = (version && have.find((x) => !older(x.version, version))) || have[have.length - 1];
  if (!pick || pick.version === twinsKept.current) {
    return { src: null, version: twinsKept?.current ?? '', name };
  }
  return { src: `radar/${pick.version}/${file}.js`, version: pick.version, name };
}

/* --- a screen: one running radar --- */

const PAPER_WHITE = 0xffd8dcdc;                        // ABGR, as a canvas has them
const PAPER_BLACK = 0xff202020;
const PAPER_WHOLE = 2;                                 // web/twin.c twin_print
const PAPER_TAKES = [0, 900, 3000];                    // ms: what moved, printed on top; a whole sheet
const STILL = matchMedia('(prefers-reduced-motion: reduce)').matches;

class Screen {
  constructor(factory, first = {}) {
    this.factory = factory;
    this.first = first;
    this.raw = document.createElement('canvas');       // the radar's own pixels
    this.k = 1;                                        // screen pixels for one of them
    this.canvas = document.createElement('canvas');    // what is seen: the same, as big as its place is
    this.canvas.className = 'screen';
    this.canvas.setAttribute('aria-label', "the radar's screen");
    this.finger = { down: 0, pressed: 0, x: 0, y: 0 };
    this.opts = { vectors: 0, beam_step: 0, clock: 0, block: 0, autopilot: 0, lost: 0, conflict: 0, fl_lo: 0, fl_hi: 0, type: 0, cards: 0, sweep: 0, frames: 0, speed_unit: 0 };
    this.m = null;
    this.drawn = false;
    this.last = 0;
    this.told = null;
    this.every = 66;                                   // ms from one picture to the next
    this.times = [];                                   // when the last were drawn, for the frames a second
    this.asks = { planes: false, weather: false, map: false };   // what it waits for just now
    this.wx = null;                                    // the forecast's three answers, for the panel's instruments
    this.wxAlso = false;                               // they are out: asked for with no WEATHER on the screen
    this.onWeather = null;
    this.prints = [0, 0, 0];                           // an e-paper's twin: what it printed, on top and whole
    this.took = 0;
    this.home = null;                                  // a board's: lat, lon, place, country
    this.build = null;                                 // a board's build (boardScreen): the page's own radar has none
    this.themes = THEMES;                              // its colours by name, in their places: a board's own (fromBoard)
    this.onChange = null;                              // a touch changed something: (settings changed, plane picked)
    this.twinSrc = null;                               // another version's radar (twinFor), null: the page's own
    this.twinOf = '';                                  // the version it is, '' not known
    this.listen();
  }

  listen() {
    const c = this.canvas;
    const follow = (e) => {
      const box = c.getBoundingClientRect();
      this.finger.x = Math.round((e.clientX - box.left) * this.w / box.width);
      this.finger.y = Math.round((e.clientY - box.top) * this.h / box.height);
    };
    c.addEventListener('pointerdown', (e) => {
      follow(e);
      this.finger.down = 1;
      this.finger.pressed = 1;
      c.setPointerCapture(e.pointerId);
    });
    c.addEventListener('pointermove', (e) => {
      if (this.finger.down) {
        follow(e);
      }
    });
    for (const name of ['pointerup', 'pointercancel']) {
      c.addEventListener(name, () => {
        this.finger.down = 0;
      });
    }
  }

  async start() {
    let m = null;
    if (this.twinSrc) {                                // another version's radar. the page's own when it can't be had
      try {
        m = await (await twinFactory(this.twinSrc, this.factory))();
      } catch (e) {
        console.warn(e);
        this.twinSrc = null;
        this.twinOf = twinsKept?.current ?? '';
      }
    }
    if (!m) {                                          // the page's own
      const own = window[this.factory] ?? (await twinFactory(`radar/${this.factory.toLowerCase()}.js`, this.factory));
      m = await own();
    }
    let started = performance.now();
    this.now = () => Math.round(performance.now() - started) + 1;
    if (!m._twin_init(this.now())) {
      return;
    }
    this.m = m;
    this.w = m._twin_width();
    this.h = m._twin_height();
    this.raw.width = this.w;
    this.raw.height = this.h;
    this.rawPen = this.raw.getContext('2d');
    this.canvas.width = this.w;
    this.canvas.height = this.h;
    this.pen = this.canvas.getContext('2d');
    this.apply({ range: 5, ...this.first });           // New York's harbour, as a new board opens (core/ui.h FIRST_RANGE)
    started -= 60000;                                  // a new sky is empty till its next answer: that is now
  }

  cfg() {
    return JSON.parse(this.m.UTF8ToString(this.m._twin_set_json()));
  }

  apply(change) {
    const m = this.m;
    const c = { ...this.cfg(), ...change };
    const at = this.home ?? { lat: 40.67, lon: -74.05, place: 'DEMO SKY', country: '' };   // core/ui.h FIRST_LAT
    const place = m.stringToNewUTF8(at.place || 'HOME');
    const country = m.stringToNewUTF8(at.country || '');
    m._twin_cfg(at.lat, at.lon, place, country, c.range, c.up, c.theme, c.look, c.map, c.ground, c.dist_unit, c.alt_unit, c.labels);
    m._free(place);
    m._free(country);
    this.told = this.cfg();
  }

  setOpts() {
    const o = this.opts;
    this.m._twin_opt(o.vectors, o.beam_step, o.clock, o.block, o.autopilot, o.lost, o.conflict, o.fl_lo, o.fl_hi, o.type, o.cards, o.sweep ?? 0, o.frames ?? 0, o.speed_unit ?? 0);
  }

  /* one setting by its console word. false: no such thing */
  set(name, value) {
    if (name === 'theme' && this.themes.includes(value)) {
      this.apply({ theme: this.themes.indexOf(value) });
    } else if (name === 'look' && LOOKS.includes(value)) {
      this.apply({ look: LOOKS.indexOf(value) });
    } else if (name === 'range' && Number(value) >= 2 && Number(value) <= 250) {
      this.apply({ range: Number(value) });
    } else if (name in SWITCHES && this.opts[name] !== undefined && ['on', 'off'].includes(value)) {   // undefined: the board has no such switch
      this.opts[name] = value === 'on' ? 1 : 0;
      this.setOpts();
    } else if (name === 'sweep' && SWEEPS.includes(value) && this.opts.sweep !== undefined) {   // undefined: a board before 0.17
      this.opts.sweep = SWEEPS.indexOf(value);
      this.setOpts();
    } else if (name === 'frames' && FRAMES.includes(value) && this.opts.frames !== undefined) {   // undefined: a board before 0.18.5
      this.opts.frames = FRAMES.indexOf(value);
      this.setOpts();
    } else if (name === 'map_up' && (value === 'north' || (/^\d+$/.test(value ?? '') && Number(value) < 360))) {
      this.apply({ up: value === 'north' ? 0 : Number(value) });   // degrees from north, the board's MAP UP
    } else if ((name === 'map' || name === 'ground') && ['on', 'off'].includes(value)) {
      this.apply({ [name]: value === 'on' ? 1 : 0 });
    } else if (name === 'labels' && LABELS.includes(value)) {
      this.apply({ labels: LABELS.indexOf(value) });
    } else if (name === 'distance' && DISTANCES.includes(value)) {
      this.apply({ dist_unit: DISTANCES.indexOf(value) });
    } else if (name === 'altitude' && ALTITUDES.includes(value)) {
      this.apply({ alt_unit: ALTITUDES.indexOf(value) });
    } else if (name === 'speed' && SPEEDS.includes(value) && this.opts.speed_unit !== undefined) {   // undefined: a board before 0.19
      this.opts.speed_unit = SPEEDS.indexOf(value);
      this.setOpts();
    } else if ((name === 'lowest' || name === 'highest') && this.opts.fl_lo !== undefined) {
      // a flight level, hundreds of feet, or all. taken as it is, as the board's USB SET takes it: cat config into
      // another board's config gives it both whichever comes first. the pane's - and + step as the board's own SET
      const fl = value === 'all' ? 0 : /^\d+$/.test(value ?? '') ? Number(value) : -1;
      if (fl < 0 || fl > FL_MAX) {
        return false;
      }
      this.opts[name === 'lowest' ? 'fl_lo' : 'fl_hi'] = fl;
      this.setOpts();
    } else if (name === 'names' && NAMES.includes(value) && this.m._twin_names) {
      this.m._twin_names(NAMES.indexOf(value));
      this.told = this.cfg();
    } else {
      return false;
    }
    return true;
  }

  setJson() {
    return this.m.UTF8ToString(this.m._twin_set_json());
  }

  // the board took this line of setJson's. a twin of a version before it has no such word
  setTaken(json) {
    if (this.m._twin_set_taken) {
      const line = this.m.stringToNewUTF8(json);
      this.m._twin_set_taken(line);
      this.m._free(line);
    }
  }

  /* what a board says of itself: how this screen shows it from now on */
  fromBoard(c) {
    this.home = { lat: c.lat, lon: c.lon, place: c.place, country: c.country };
    this.themes = themesOf(this.build, c.version);
    this.m._twin_board(1);
    if (c.names !== undefined) {                       // the map's names as it draws them: before apply, which notes what was told
      this.m._twin_names?.(c.names);
    }
    // a board before 0.16 (no alerts) has three looks. one flashed back from a beta can keep WEATHER's 3, which it draws as MAP
    const look = c.alerts === undefined && c.look >= LOOKS.indexOf('weather') ? LOOKS.indexOf('map') : c.look;
    this.apply({ range: c.range, up: c.up, theme: c.theme, look, map: c.map, ground: c.ground, dist_unit: c.dist_unit, alt_unit: c.alt_unit, labels: c.labels });
    Object.assign(this.opts, { vectors: c.vectors, beam_step: c.beam_step, clock: c.clock, block: c.block, autopilot: c.autopilot, lost: c.lost, conflict: c.conflict, fl_lo: c.fl_lo, fl_hi: c.fl_hi, type: c.type, cards: c.cards, sweep: c.sweep, frames: c.frames, speed_unit: c.speed_unit });   // type, cards, sweep: undefined on a board before 0.17, which has none; frames before 0.18.5; speed_unit before 0.19
    this.setOpts();
    if (c.bare !== undefined) {                        // the radar without its panel: a board before 0.13 does not say
      this.m._twin_bare(c.bare);
    }
    if (c.desk_bare !== undefined) {                   // the big desk without its windows: 0.19's first beta does not say
      this.m._twin_desk_bare?.(c.desk_bare);
    }
    if (c.desk_light !== undefined) {                  // and the light on its own map
      this.m._twin_desk_light?.(c.desk_light);
    }
    if (c.alerts !== undefined) {                      // the weather's warnings it shows
      this.m._twin_alerts?.(c.alerts);
    }
    if (c.led !== undefined) {                         // what lights its side or its LED, and the planes it follows
      this.m._twin_light?.(c.led, Math.max(0, LED_NEAR.indexOf(c.led_near)), c.led_hold ?? 0);
    }
    if (c.watch !== undefined && this.m._twin_watch) {
      const list = this.m.stringToNewUTF8(c.watch);
      this.m._twin_watch(list);
      this.m._free(list);
    }
    if (c.temp_unit !== undefined && this.m._twin_units) {   // its units, and home's country for the AUTO ones
      const cc = this.m.stringToNewUTF8(c.cc || '');
      this.m._twin_units(c.temp_unit, c.pressure_unit ?? 0, c.wind_unit ?? 0, c.rain_unit ?? 0, cc);
      this.m._free(cc);
    }
    if (c.tube_look !== undefined && this.m._twin_tube) {   // the 7"'s windows' own: a firmware before them does not say
      this.m._twin_tube(this.now(), c.tube_look, c.tube_labels, c.tube_lines, c.tube_rings, c.tube_beam, c.tube_behind, c.tube_away, c.sky_show, c.dome_up, c.map_ships, c.map_light);
    }
    if ((c.ships_home !== undefined || c.ships_lat !== undefined) && this.m._twin_sea_at) {   // where SHIPS looks
      const place = this.m.stringToNewUTF8(c.ships_place || '');
      const country = this.m.stringToNewUTF8(c.ships_country || '');
      this.m._twin_sea_at(c.ships_lat !== undefined ? 1 : 0, c.ships_lat ?? 0, c.ships_lon ?? 0, place, country);
      this.m._free(place);
      this.m._free(country);
    }
    this.m._twin_due?.(this.now());                    // an e-paper prints it in a quarter of a second, not in five
  }

  /* the desk's picture the board has, as the site sent it (mapLink.onDeskSend) or keeps it since (desk-kept.js), under
   * this twin's desk too, with the camera that drew it so the planes stand on it. null: the desk's own map again. a
   * twin from before 0.19 has no such desk: nothing */
  desk(p) {
    const m = this.m;
    if (!m?._twin_desk_picture) {
      return;
    }
    if (!p) {
      m._twin_desk_picture(0, 0, 0, 0, 0, 0);
      return;
    }
    const pic = unpackFrame(p.frame, p.w, p.h);
    if (!pic) {
      console.warn('the desk picture kept here does not unpack');
      return;
    }
    const at = m._malloc(pic.length);
    m.HEAPU8.set(pic, at);
    const shown = m._twin_desk_picture(at, p.w, p.h, p.lat ?? 0, p.lon ?? 0, p.day ? 1 : 0);
    m._free(at);
    if (!shown || !p.m || !p.grid) {
      return;
    }
    const g = p.grid;
    const cam = m._malloc(16 * 4);
    const y = m._malloc(g.n * g.n * 2);
    new Float32Array(m.HEAPU8.buffer, cam, 16).set(p.m);
    new Int16Array(m.HEAPU8.buffer, y, g.n * g.n).set(g.y);
    m._twin_desk_camera(cam, p.perKm ?? 1, g.n, g.x0, g.z0, g.step, y);
    m._free(cam);
    m._free(y);
  }

  /* the app a tap here opened on the desk (TWIN_APP): its word for OWLOS APP */
  appWord() {
    return this.m?._twin_app_word ? this.m.UTF8ToString(this.m._twin_app_word()) : '';
  }

  /* the page of the 7"'s side in each of its windows (TWIN_SIDE): the numbers for OWLOS SIDE */
  sidePages() {
    return this.m?._twin_side_pages ? this.m.UTF8ToString(this.m._twin_side_pages()) : '';
  }

  /* the ship picked (TWIN_SHIP): its radio's number for OWLOS SEASEL, 0 none */
  ship() {
    return this.m?._twin_ship_now ? this.m._twin_ship_now() >>> 0 : 0;
  }

  /* where WIFI SCAN's picture is (TWIN_AIR): the numbers for OWLOS AIR AT */
  airAt() {
    return this.m?._twin_air_at ? this.m.UTF8ToString(this.m._twin_air_at()) : '';
  }

  /* the forecast for the WEATHER look: Open-Meteo asked as the board asks it, for home rounded to a tenth of a
   * degree, only while that look is up or the panel's instruments are out, every half an hour, a minute on after an
   * answer that did not come. a new home's question is another one: asked at once */
  async weather() {
    const m = this.m;
    if (!m?._twin_wants_weather || this.wxBusy || !(this.wxAlso || m._twin_wants_weather())) {
      return;
    }
    const urls = [0, 1, 2].map((k) => m.UTF8ToString(m._twin_wx_url(k)));
    if (this.wxFor === urls[0] && performance.now() - this.wxAt < (this.wxOk ? WX_EVERY_MS : WX_RETRY_MS)) {
      return;
    }
    this.wxBusy = true;
    this.asks.weather = true;
    this.wxFor = urls[0];
    this.wxAt = performance.now();
    try {
      const texts = await Promise.all(urls.map((url) => fetch(url).then((r) => (r.ok ? r.text() : '')).catch(() => '')));
      const at = texts.map((t) => m.stringToNewUTF8(t));
      this.wxOk = texts[0] !== '' && m._twin_weather(at[0], at[1], at[2]) === 1;
      at.forEach((p) => m._free(p));
      if (this.wxOk) {
        this.wx = texts.map((t) => (t ? JSON.parse(t) : null));
        this.onWeather?.(...this.wx);
        m._twin_due?.(this.now());
      }
    } finally {
      this.wxBusy = false;
      this.asks.weather = false;
    }
  }

  wxPage() {
    return this.m?._twin_wx_page ? this.m._twin_wx_page() : 0;
  }

  /* a board's planes, line by line as it sends them; and, from a board with the desk, the app it is on, its servers'
   * lines and its ships (main.c sea_out, say_net). a twin of a version before them has none of these: they pass by */
  take(line) {
    const m = this.m;
    const held = (text, fn) => {
      const at = m.stringToNewUTF8(text);
      fn(at);
      m._free(at);
    };
    if (line.startsWith('OWLOS SKY BEGIN ')) {
      held(line.slice(16), (at) => m._twin_sky_begin(this.now(), at));
      this.inAnswer = true;
    } else if (line.startsWith('OWLOS PLANE ') && this.inAnswer) {
      held(line.slice(12), (at) => m._twin_sky_plane(at));
    } else if (line.startsWith('OWLOS SKY END ') && this.inAnswer) {
      m._twin_sky_end(this.now(), parseInt(line.slice(14), 10) || 0);
      this.inAnswer = false;
      return true;
    } else if (line.startsWith('OWLOS SEL ')) {
      m._twin_pick(parseInt(line.slice(10), 16) || 0);
      m._twin_due?.(this.now());
    } else if (line.startsWith('OWLOS MID ') && m._twin_follow) {   // the board's middle: round a plane it follows, or HOME
      const [lat, lon] = line.slice(10).trim().split(/\s+/).map(Number);
      const on = Number.isFinite(lat) && Number.isFinite(lon);
      m._twin_follow(on ? 1 : 0, on ? lat : 0, on ? lon : 0);
    } else if (line.startsWith('OWLOS APP ') && m._twin_app) {
      held(line.slice(10).trim(), (at) => m._twin_app(at));
      m._twin_due?.(this.now());
    } else if (line.startsWith('OWLOS SIDE ') && m._twin_side) {     // the 7"'s side: the page each window has it on
      held(line.slice(11), (at) => m._twin_side(this.now(), at));
    } else if (line.startsWith('OWLOS SEASEL ') && m._twin_ship_now) {   // the ship picked there, 0 none
      m._twin_ship(parseInt(line.slice(13), 10) || 0);
      m._twin_due?.(this.now());
    } else if (line.startsWith('OWLOS AIR ') && m._twin_air) {       // WIFI SCAN: what the board hears
      held(line.slice(10), (at) => m._twin_air(this.now(), at));
    } else if (line.startsWith('OWLOS FOCUS ') && m._twin_focus) {   // the e-paper's desk: the card its dial is on
      m._twin_focus(parseInt(line.slice(12), 10) || 0);
      m._twin_due?.(this.now());
    } else if (line.startsWith('OWLOS NET ') && m._twin_net) {
      held(line.slice(10), (at) => m._twin_net(this.now(), at));
    } else if (line.startsWith('OWLOS SEA BEGIN ') && m._twin_sea_begin) {
      const [demo, lat, lon] = line.slice(16).trim().split(/\s+/).map(Number);
      m._twin_sea_begin(this.now(), demo || 0, lat || 0, lon || 0);
      this.inSea = true;
    } else if (line.startsWith('OWLOS SHIP ') && this.inSea) {
      held(line.slice(11), (at) => m._twin_sea_ship(at));
    } else if (line.startsWith('OWLOS SEA END') && this.inSea) {
      m._twin_sea_end(this.now());
      this.inSea = false;
    }
    return false;
  }

  async tile(k) {
    const m = this.m;
    const url = m.UTF8ToString(m._twin_map_url(k));
    if (!url) {
      return;
    }
    /* 15 s at most: one that never came held the map's making open, and a new home or range never got its map
     * till a reload (the 2026-11-27 review) */
    const answer = await fetch(url, AbortSignal.timeout ? { signal: AbortSignal.timeout(15000) } : {});
    if (!answer.ok) {
      return;
    }
    const bytes = new Uint8Array(await answer.arrayBuffer());
    const at = m._malloc(bytes.length);
    if (!at) {                                         // the twin's memory full: this tile left out
      return;
    }
    m.HEAPU8.set(bytes, at);
    m._twin_map_tile(k, at, bytes.length);
    m._free(at);
  }

  async map(tiles) {
    this.asks.map = true;
    let next = 0;
    const worker = async () => {
      while (next < tiles) {
        const k = next++;
        try {
          await this.tile(k);
        } catch (e) {
          console.warn('tile', k, e);
        }
      }
    };
    await Promise.all([worker(), worker(), worker(), worker()]);
    this.m._twin_map_end();
    this.asks.map = false;
    this.m._twin_due?.(this.now());
  }

  /* a finger on the screen changed something: the console says which command that was */
  noticeFinger() {
    const what = this.m._twin_changed();
    if (!what) {
      return;
    }
    if (what & 1) {
      let now = this.cfg();
      if (now.theme >= this.themes.length) {          // a colour the twin draws and its board has not (the twin's owl and SET
        this.apply({ theme: this.told?.theme ?? 0 });  // have five, a tube board three): the board's again, and nothing said
        now = this.cfg();
      }
      for (const [key, word] of [['theme', this.themes], ['look', LOOKS], ['names', NAMES]]) {
        if (this.told && now[key] !== this.told[key]) {
          say(`set ${key}=${word[now[key]]}`, 'cmd');
        }
      }
      if (this.told && now.range !== this.told.range) {
        say(`set range=${Math.round(now.range)}`, 'cmd');
      }
      /* a finger on the twin's own SET rows (TYPE, SWEEP, DATA BLOCK...) changes them in the twin: this copy follows.
       * it did not, and the next switch from the page or the console sent the old values back to the board (the
       * review of 2026-12-02). an option the board never said (one before 0.17) stays unsaid */
      for (const key of Object.keys(this.opts)) {
        if (this.opts[key] !== undefined && now[key] !== undefined) {
          this.opts[key] = now[key];
        }
      }
      this.told = now;
      drawPane();
    }
    this.onChange?.(what);
  }

  /* how big it is on the page, k of the page's pixels for one of the radar's. the canvas has the monitor's pixels, not
   * the page's: a Windows scale of 125% stretched and blurred it */
  size(k) {
    const dpr = devicePixelRatio || 1;
    const w = Math.round(this.w * k * dpr);
    const h = Math.round(this.h * k * dpr);
    const { canvas } = this;
    if (canvas.width !== w || canvas.height !== h) {
      canvas.width = w;
      canvas.height = h;
      canvas.style.width = `${w / dpr}px`;
      canvas.style.height = `${h / dpr}px`;
      this.k = w / this.w;
    }
    this.show();
  }

  /* the browser gets a picture already at its size, so it has nothing left to scale: smoothed here, but for a whole
   * number of times */
  show() {
    if (this.canvas.isConnected) {
      this.pen.imageSmoothingEnabled = !Number.isInteger(this.k);
      this.pen.imageSmoothingQuality = 'high';
      this.pen.drawImage(this.raw, 0, 0, this.canvas.width, this.canvas.height);
    }
  }

  frame(time) {
    if (time - this.last < this.every) {
      return;
    }
    this.last = time;
    this.times.push(time);
    while (this.times[0] < time - 2000) {
      this.times.shift();
    }
    const m = this.m;
    const f = this.finger;
    if (m._twin_print) {
      this.sheet();
    } else {
      const at = m._twin_frame(this.now(), Math.floor(Date.now() / 1000), f.down || f.pressed, f.x, f.y);
      f.pressed = 0;
      this.rawPen.putImageData(new ImageData(new Uint8ClampedArray(m.HEAPU8.buffer, at, this.w * this.h * 4), this.w, this.h), 0, 0);
      this.show();
    }
    this.drawn = true;
    this.noticeFinger();
    const tiles = m._twin_map_wanted();
    if (tiles) {
      this.map(tiles);
    }
    this.weather();
  }

  /* --- an e-paper does not draw, it prints: what moved over what was there, and now and then all of it, turned black
   * and white first (core/ui_paper.c, 0.19 on) --- */

  sheet() {
    const m = this.m;
    this.glass ??= new Uint32Array(this.w * this.h).fill(PAPER_WHITE);
    if (!this.print) {
      const kind = m._twin_print(this.now(), Math.floor(Date.now() / 1000));
      if (!kind) {
        return;
      }
      const at = m._twin_glass();
      this.print = { kind, from: performance.now(), stage: -1, was: this.glass, to: new Uint32Array(m.HEAPU8.slice(at, at + this.w * this.h * 4).buffer) };
      this.prints[kind]++;
    }
    const { kind, from, was, to } = this.print;
    const whole = kind === PAPER_WHOLE;
    const t = Math.min(1, (performance.now() - from) / PAPER_TAKES[kind]);
    const stage = Math.floor(t * (whole ? 14 : 8));
    if (stage === this.print.stage) {
      return;
    }
    this.print.stage = stage;
    const flip = (v) => ((v ^ 0xffffff) | 0xff000000) >>> 0;
    const mix = (a, b, k) => {
      const n = Math.round(k * 256);
      return a.map((v, i) => {
        const g = ((v & 255) * (256 - n) + (b[i] & 255) * n) >> 8;
        return (0xff000000 | g << 16 | g << 8 | g) >>> 0;
      });
    };
    let out = to;
    if (t >= 1) {
      this.glass = to;
      this.took = (performance.now() - from) / 1000;
      this.print = null;
    } else if (!whole || STILL) {
      out = mix(was, to, t);
    } else if (t < 0.18) {
      out = was.map(flip);
    } else if (t < 0.34) {
      out = was.map(() => PAPER_BLACK);
    } else if (t < 0.5) {
      out = was.map(() => PAPER_WHITE);
    } else if (t < 0.64) {
      out = to.map(flip);
    } else {
      out = mix(was.map(() => PAPER_WHITE), to, (t - 0.64) / 0.36);
    }
    this.rawPen.putImageData(new ImageData(new Uint8ClampedArray(out.buffer.slice(0)), this.w, this.h), 0, 0);
    this.show();
  }
}

/* a twin's script, fetched once, its factory taken as it runs: another version's, or the page's own. the browser
 * runs a script and fires its load at once, nothing between. another version's declares the same name as the page's
 * own (Twin1), so what was under the name is put back: the demo and the boards on the newest keep theirs */
const twinScripts = new Map();                         // src: the promise of its factory
function twinFactory(src, name) {
  if (!twinScripts.has(src)) {
    twinScripts.set(src, new Promise((ok, no) => {
      const own = window[name];
      const s = document.createElement('script');
      s.src = src;
      s.onload = () => {                               // it ran just now: the name is this script's
        const made = window[name];
        window[name] = own;
        ok(made);
      };
      s.onerror = () => {
        twinScripts.delete(src);
        no(new Error(`${src} did not load`));
      };
      document.head.append(s);
    }));
  }
  return twinScripts.get(src);
}

/* a board's screen: the radar of the version it runs (twinFor) */
function boardScreen(build, version) {
  const t = twinFor(build, version);
  const s = new Screen(t.name);
  s.build = build;
  s.twinSrc = t.src;
  s.twinOf = t.version;
  return s;
}

/* --- what the page knows --- */

const hero = new Screen('Twin9');                      // the demo is the 7", with the most on it: a visitor with no board tries its panel
hero.themes = THEMES_TUBE;
let heroSky = null;                                    // its made-up planes and ships (cockpit/demo.js)
let heroComing = null;
let demoCame = false;                                  // it is on the page because it came by itself (demoComes)
/* the demo's radar runs from when it is first wanted: nobody waits for it before. false: it did not come, the next
 * one who wants it asks again */
function heroUp() {
  heroComing ??= Promise.all([hero.start(), import('./cockpit/demo.js')]).then(([, { Demo }]) => {
    if (!hero.m) {
      return false;
    }
    heroSky = new Demo(hero);
    boardWin(null);                                    // its tile, not shown yet: the tiles' clock moves its planes
    return true;
  }).catch((e) => {
    console.warn('the radar did not start', e);
    heroComing = null;
    return false;
  });
  return heroComing;
}
const boards = new Tiles($('boards'), { add: () => addBoard() });   // your boards, a tile each
const desk = new Desk($('desk'), $('skymapbox'));
/* the map's card of a thing picked and its weather's window, windows of this page: the map makes them here and lends
 * them what they show (map/js/main.js lendWins), a page of the same origin. At first over the map where the map has
 * them, then dragged anywhere, put in the tray and made big as the page's own. x, y: from the map's top left */
window.owlosMapDesk = {
  make: (id, title, className, onClose, onFront) => desk.get(id) ?? desk.make(id, title, { className: `mapwin ${className}`, onClose, onFront }),
  drop: (id) => desk.remove(id),
  flat: () => desk.flat(),
  place(w, x, y) {
    const box = $('skymapbox').getBoundingClientRect(), d = desk.el.getBoundingClientRect();
    w.at = { x: box.left - d.left + Math.max(0, x), y: box.top - d.top + Math.max(0, y) };
    w.place();
    desk.layout();
  },
};
const mapLink = new MapLink($('skymap'), $('skymapbox'));   // the map on top: the board on show, its planes and ships
mapLink.onConsole = () => $('termhead').click();   // Ctrl+` in the map, as on the page
/* a plane picked on the map by a hand, or let go: picked on the board the map shows too, and on its twin here. the board
 * follows it past the rim then, its planes round it: on the map it no longer goes when it leaves the board's range */
mapLink.onPick = (hex) => {
  const u = skyUnit;
  if (!u?.link) {
    return;
  }
  u.sel = hex;
  u.link.send(`OWLOS PICK ${hex ?? '0'}`).catch((e) => console.warn(e));
  u.screen.m?._twin_pick(hex ? parseInt(hex, 16) : 0);
};
/* a picture the board took: under its twin's desk too, and kept here for after a reload (desk-kept.js), with the home
 * it was made for, the board's now, as the board keeps it */
function deskShown(u, p) {
  const g = p.grid;
  const kept = {
    frame: p.frame.slice(), w: p.w, h: p.h, day: !!p.day, m: Array.from(p.m), perKm: p.perKm,
    grid: { n: g.n, x0: g.x0, z0: g.z0, step: g.step, y: Int16Array.from(g.y) },
    lat: u.screen.home?.lat ?? 0, lon: u.screen.home?.lon ?? 0,
  };
  u.screen.desk(kept);
  keepDesk(u.mac, kept).catch((e) => console.warn(e));
}

/* the board's desk picture under its twin's desk as the board comes on its cable: the one kept here, if it is the one the
 * board keeps. one sent from another browser is not here: the board gives it back, once, and it is kept here too. a board
 * that does not give it (0.19's first beta) has its twin on the desk's own map then. none kept on the board: none here either */
async function deskToTwin(u, link, d) {
  if (!d) {
    return;                                            // no big desk, or a board before 0.19
  }
  if (!d.kept) {
    u.screen.desk(null);
    await forgetDesk(u.mac);
    return;
  }
  const p = await keptDesk(u.mac);
  if (u.link !== link) {
    return;
  }
  if (!d.len || (d.here && p && link.hasDesk(d, p))) {
    u.screen.desk(p ?? null);
    return;
  }
  u.screen.desk(null);
  if (d.here && !u.deskBack) {
    u.deskBack = fetchDesk(u, link, d);
    await u.deskBack;
    u.deskBack = null;
  }
}

/* that picture from the board, some 40 s of its cable: the page goes on meanwhile. one sent from here stops it (deskStop) */
async function fetchDesk(u, link, d) {
  const t0 = performance.now();
  u.deskStop = false;
  say(`${u.name}: its 3D map for its twin, ${Math.round(d.len / 1024)} KB`, 'dim');
  try {
    const p = await link.deskBack(d, () => !u.deskStop && u.link === link);
    if (p) {
      deskShown(u, p);
      say(`${u.name}: its twin has the 3D map too, in ${Math.round((performance.now() - t0) / 1000)} s`, 'dim');
    }
  } catch (e) {
    say(`${u.name}: its 3D map did not come, ${e.message}`, 'dim');
  }
}

/* the map's 3D MAP TO BOARD: its picture to the board it shows, on that board's cable (link.js deskPicture), each step told
 * back to the map; one at a time. TAKE IT OFF: the board's own map again */
mapLink.onDeskSend = async (p) => {
  const u = skyUnit;
  if (!u?.link || !u.deskpic || u.deskBusy) {
    mapLink.deskState({ state: 'failed', why: u?.deskBusy ? 'one is on its way already' : 'the board is not on its cable' });
    return;
  }
  u.deskBusy = true;
  u.deskStop = true;                                   // the old one on its way here: no more of it
  await u.deskBack;
  const t0 = performance.now();
  say(`${u.name}: the 3D map, ${Math.round(p.frame.length / 1024)} KB`, 'dim');
  try {
    const r = await u.link.deskPicture(p, (got, of) => mapLink.deskState({ state: 'sending', got, of }));
    u.deskpic.kept = r.kept;
    deskShown(u, p);
    mapLink.deskState({ state: 'done', kept: r.kept, why: r.why });
    say(`${u.name} has it, in ${Math.round((performance.now() - t0) / 1000)} s${r.kept ? '' : `, not kept: ${r.why}`}`, 'dim');
  } catch (e) {
    mapLink.deskState({ state: 'failed', why: e.message });
    say(`${u.name}: the 3D map did not go, ${e.message}`, 'dim');
  }
  u.deskBusy = false;
};
mapLink.onDeskOff = async () => {
  const u = skyUnit;
  if (u?.link && await u.link.deskOff().catch(() => false)) {
    if (u.deskpic) {
      u.deskpic.kept = false;
    }
    u.screen.desk(null);                               // its twin's desk too: its own map, and none kept here
    forgetDesk(u.mac).catch((e) => console.warn(e));
    mapLink.deskState({ state: 'off' });
  }
};
const app = {
  units: [],             // your boards
  cur: null,             // the one on show
  view: null,            // 'all', 'unit', 'demo' or null
  tab: 'view',
  port: null,            // the port of the board being connected
  chip: null,            // what its bootloader said
  mac: null,             // and its MAC
  troubleFor: null,      // the board the connect window's word of trouble is about
  kind: null,            // the board picked for it
  ours: false,           // it runs an older Flight Radar: its settings stay
  runs: null,            // the build a board on the cable runs, when the person picked another one for it
  erase: false,          // ticked by the person, never by the page
  wantsBeta: false,      // the beta for a new board: picked by the person, never by the page
  busy: null,            // { name, pct } while one is being flashed
};

function remember() {
  try {
    localStorage.setItem(KEPT, JSON.stringify(app.units.map((u) => ({ mac: u.mac, name: u.name, build: u.build, usb: u.usb }))));
  } catch (e) {
    console.warn(e);
  }
}

function addUnit({ mac, name, build, online = false, usb = null }) {
  const screen = boardScreen(build, '');
  const u = { mac, name, build, online, usb, version: '', wifi: null, nets: [], port: null, link: null, planes: 0, sky: [], net: '', cable: null, screen };   // cable: its panel's, once there is one (cockpit/live.js)
  /* its twin started when first waited for (attach, its window): at load every board this browser knows started one,
   * 16 MB of WebAssembly each, the ones not on the cable too (the 2026-11-27 review). rebuild sets a new one */
  let ready = null;
  Object.defineProperty(u, 'ready', {
    get() {
      if (!ready) {
        ready = u.screen.start();
      }
      return ready;
    },
    set(p) {
      ready = p;
    },
  });
  app.units.push(u);
  return u;
}

const screenNow = () => (app.cur ? app.cur.screen : hero);
const here = () => app.units.filter((u) => u.online);
const byMac = (mac) => app.units.find((u) => u.mac === mac);
const slug = (u) => u.name.toLowerCase().replace(/\s+/g, '-').replace(/[^\p{L}\p{N}.-]/gu, '');
/* a board's name in the console, and in the commands a board's window runs: its name, and the end of its MAC
 * when this page knows another board of that name (two 2.8" CYDs). by the name alone such a command went to
 * the first of them, often one not on the cable, and nothing happened */
const short = (u) => {
  const s = slug(u);
  return app.units.some((v) => v !== u && slug(v) === s) ? `${s}-${u.mac.slice(-4)}` : s;
};

const usbName = (port) => ({ 0x1a86: 'CH340', 0x10c4: 'CP210X', 0x303a: 'USB' }[port?.getInfo?.().usbVendorId] ?? 'USB');

/* --- the amber bar: what is going on now, and which board --- */

function barState() {
  if (app.busy) {
    return `FLASHING ${esc(app.busy.name.toUpperCase())} ${app.busy.pct}%`;
  }
  const old = here().find((u) => older(u.version, follows(u)));
  let text = '';
  if (!app.units.length) {
    text = 'NO BOARD: A DEMO SKY';
  } else if (app.view === 'unit' && app.cur?.online) {
    const u = app.cur;
    text = browned(u) ? `${esc(BOARDS[u.build].name)} / TOO LITTLE POWER`
      : `${esc(BOARDS[u.build].name)} / ${esc(u.version)} / ${u.wifi ? 'WIFI' : 'NO WIFI'} / ${u.planes} PLANES`;
  } else if (app.view === 'unit' && app.cur) {
    text = 'NOT CONNECTED';
  } else {
    text = `${here().length} OF ${app.units.length} CONNECTED`;
  }
  if (old) {
    text += ` <button class="baract" data-update="${esc(old.mac)}">${esc(old.name.toUpperCase())} RUNS ${esc(old.version)}: UPDATE</button>`;
  }
  const waits = here().find((u) => u.aligning);
  if (waits) {
    text += ` <button class="baract" data-skip="${esc(waits.mac)}">${esc(waits.name.toUpperCase())}: SKIP THE CROSSES</button>`;
  }
  return text;
}

/* --- the map on top (map/, through map-link.js): with a board on a cable its home, its planes and ships --- */

let skyUnit = null;                                    // the board the map shows

/* which board: the one on show, or the first on a cable. none: the demo again */
function pickSky() {
  const u = (app.cur?.online ? app.cur : here()[0]) ?? null;
  if (u === skyUnit) {
    return;
  }
  skyUnit = u;
  mapLink.board(u ? u.cfg : null);                     // the map on top goes to its home, or back to the made-up ones
  mapLink.deskpic(u?.deskpic ?? null);                 // its desk: the map's 3D MAP TO BOARD for it
  if (u) {
    planesFrom(u);                                     // what it said last: a board answers only every 15 s
    mapLink.ships(u.sea ?? []);                         // none said yet: none, not the board before's
    mapLink.sel(u.sel ?? null);
  }
}

/* a whole answer of a board's planes, and whether Flightradar24 gave it: it answers every 20 s or more, so the map's
 * card waits longer before it says a plane's signal is lost */
function planesFrom(u) {
  if (u === skyUnit) {
    mapLink.planes(u.sky, u.server === 'FLIGHTRADAR24');
  }
}

/* a board's ships and the plane picked on it, for the map on top: its OWLOS SHIP lines between SEA BEGIN and SEA END,
 * a whole answer at a time, and OWLOS SEL (its twin takes them too, in take) */
function seaAndPick(u, line) {
  if (line.startsWith('OWLOS SEA BEGIN ')) {
    u.seaNext = [];
  } else if (line.startsWith('OWLOS SHIP ') && u.seaNext) {
    try {
      u.seaNext.push(JSON.parse(line.slice(11)));
    } catch (e) {
      console.warn(e);
    }
  } else if (line.startsWith('OWLOS SEA END') && u.seaNext) {
    u.sea = u.seaNext;
    u.seaNext = null;
    if (u === skyUnit) {
      mapLink.ships(u.sea);
    }
  } else if (line.startsWith('OWLOS SEL ')) {
    u.sel = (parseInt(line.slice(10), 16) || 0) ? line.slice(10).trim().toLowerCase() : null;
    if (u === skyUnit) {
      mapLink.sel(u.sel);
    }
  }
}

/* what the window of a board says: is it on the cable, on the WiFi, does the plane network answer */
const STALE_MS = 60000;

/* the chip's own guard: the voltage fell, mostly when the WiFi starts. then the board restarts, for ever.
 * the page hears it say so, and a board that does this is not one that "has no WiFi" */
const BROWN_MS = 30000;
const LOW_POWER = 'It keeps restarting: its USB gives too little power. Try another USB port, a shorter cable or a powered hub';
const browned = (u) => Date.now() - (u.browned ?? 0) < BROWN_MS;

function unitState(u) {
  if (!u.online) {
    return ['bad', 'NOT CONNECTED'];
  }
  if (browned(u)) {
    return ['bad', 'TOO LITTLE POWER: IT KEEPS RESTARTING'];
  }
  if (u.aligning) {
    return ['warn', 'TOUCH THE CROSSES'];
  }
  if (!u.wifi) {
    return ['warn', 'NO WIFI'];
  }
  if (u.server === 'DEMO') {
    return ['warn', 'WIFI SET, NOT JOINED: DEMO'];
  }
  if (!u.heard || Date.now() - u.heard > STALE_MS) {
    return ['warn', 'WIFI, NO ANSWER FROM THE PLANES YET'];
  }
  return ['good', `WIFI / ${u.server} / ${u.planes} PLANES`];
}

function showStates() {
  for (const u of app.units) {
    const w = winOf(u);
    if (w) {
      w.setState(...unitState(u));
      const note = w.q('.livenote');
      if (note) {
        note.innerHTML = liveNote(u);
      }
    }
  }
}

let cwdOf = null;

function renderBar() {
  pickSky();
  showStates();
  const chips = [];
  if (app.units.length > 1) {
    chips.push(`<button class="uchip" data-all aria-pressed="${app.view === 'all'}">ALL</button>`);
  }
  for (const u of app.units) {
    chips.push(`<button class="uchip${u.online ? '' : ' off'}" data-u="${esc(u.mac)}" aria-pressed="${app.view === 'unit' && app.cur === u}"><i></i>${esc(u.name.toUpperCase())}</button>`);
  }
  if ('serial' in navigator) {
    chips.push('<button class="uchip add" data-add>+ ADD A BOARD</button>');
  }
  // the windows that float: the docked ones (the map of boards, the history) stay in their sections, and counted
  // with them ARRANGE was always there, doing nothing
  if ([...desk.wins.values()].filter((w) => !w.docked && !w.root.hidden).length > 1) {
    chips.push('<button class="uchip add" data-arrange>ARRANGE</button>');
  }
  $('barchips').innerHTML = chips.join('');
  $('barstate').innerHTML = barState();
  // the console goes along when another board comes on top, and only then: cd is the person's
  if (term && app.cur !== cwdOf) {
    cwdOf = app.cur;
    term.shell.cwd = app.cur ? `/boards/${short(app.cur)}` : '/boards';
    term.refresh();
  }
}

$('bar').addEventListener('click', (e) => {
  const b = e.target.closest('button');
  if (!b) {
    return;
  }
  if (b.dataset.all !== undefined) {
    showAll();
  } else if (b.dataset.add !== undefined) {
    addBoard();
  } else if (b.dataset.arrange !== undefined) {
    desk.arrange();
  } else if (b.dataset.u) {
    showLive(byMac(b.dataset.u));
  } else if (b.dataset.update) {
    updateThen(byMac(b.dataset.update));
  } else if (b.dataset.skip) {
    term.run(`skip --board ${short(byMac(b.dataset.skip))}`);
  }
});

/* --- the console --- */

/* what went along each cable: { port, text, dir }. dir: 'in' a board's line, 'page' what the page did with
 * the port and the flasher's words, 'out' a line the page sent, 'sky' a board's planes coming. the
 * console's log has the first two, a board's PORT window all four */
const boardLog = [];
let following = false;                                 // true: every board, or the one board
let term = null;

const named = (l) => {
  const u = app.units.find((x) => x.port === l.port);
  return u ? `${short(u)}: ${l.text}` : l.text;
};

/* what one board said, or with no board what they all said, each line with its name */
const logLines = (u) => boardLog.filter((l) => (l.dir === 'in' || l.dir === 'page') && (!u || l.port === u.port)).slice(-200).map((l) => (u ? l.text : named(l)));

/* a line the page sends, as the PORT window shows it: a password or a key never */
const secretless = (line) => line.replace(/"(pass|key)":"(?:[^"\\]|\\.)*(?:"|\\?$)/g, '"$1":"***"');

/* a CFG line's settings, or null for one not whole: JSON.parse threw out of the line's handler, and the line was
 * lost from the console and the PORT window too (a review of 2026-12-16) */
function cfgOf(line) {
  try {
    const cfg = JSON.parse(line.slice(10));
    return cfg && typeof cfg === 'object' ? cfg : null;
  } catch (e) {
    console.warn('a settings line not whole', e);
    return null;
  }
}

/* what WiFi takes: a name of 32 bytes at most, a password of 63 letters at most or 64 hex digits. the board cut a
 * longer one where it fell, in the middle of a letter too, and joined with what was left (a review of 2026-12-16).
 * a short one stays: a router with WEP alone takes 5 or 13. '' when both are fine */
function wifiWrong(ssid, pass) {
  const bytes = (text) => new TextEncoder().encode(text).length;
  if (bytes(ssid) > 32) {
    return `a network name is 32 bytes at most, "${ssid}" is ${bytes(ssid)}`;
  }
  if (bytes(pass) > 64 || (bytes(pass) === 64 && !/^[0-9a-f]{64}$/i.test(pass))) {
    return 'a WiFi password is 63 letters at most, or 64 hex digits';
  }
  return '';
}

function heard(port, text, dir) {
  if (!port) {
    return;
  }
  const l = { port, text, dir };
  boardLog.push(l);
  if (boardLog.length > 4000) {
    boardLog.shift();
  }
  for (const u of app.units.filter((v) => v.port === port)) {
    portRow(u, l);
    if (u.online && (dir === 'in' || dir === 'sky')) {
      winOf(u)?.q('.onair i')?.classList.add('beat');   // the LIVE dot beats with what the board says
    }
  }
}

/* what the page does, in the console: a button's command as if typed, its answer, a board's log.
 * 'board' a line the board said, 'page' what the page did with a board's port */
function say(text, kind = '', port = null) {
  if (kind === 'cmd') {
    term.echo(text);
  } else if (kind === 'board' || kind === 'page') {
    heard(port, text, kind === 'board' ? 'in' : 'page');
    if (following === true) {
      term.write(`\x1b[90m${named({ port, text })}\x1b[0m\r\n`);
    } else if (following && following.port === port) {
      term.write(`\x1b[90m${text}\x1b[0m\r\n`);
    }
  } else {
    term.write(`\x1b[90m${text}\x1b[0m\r\n`);
  }
}

/* a setting on one board: the screen here, and the board itself */
function setOne(u, name, value) {
  const s = u ? u.screen : hero;
  if (name === 'wxpage') {                             // the WEATHER look's page: here, and on the board, which does not keep it
    const k = WX_PAGES.indexOf(value);
    if (k < 0 || !s.m?._twin_wxpage) {
      return false;
    }
    s.m._twin_wxpage(k);
    if (u?.link) {
      u.link.send(`OWLOS SET ${JSON.stringify({ wxpage: k })}`).catch((e) => console.warn(e));
    }
    drawPane(u);                                       // this board's, not the one in front
    return true;
  }
  if (name === 'flip') {                               // the board's own screen: this page shows it upright anyway
    if (!u?.link || !['on', 'off'].includes(value)) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ flip: value === 'on' ? 1 : 0 })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'backlight') {                          // the board's own light: a board that says none can't turn it down
    const step = lights(u).indexOf(Number(value));
    if (!u?.link || step < 0 || u.cfg?.backlight === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ backlight: step })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'night') {                              // the light from dusk till dawn: off, or a step under full
    const step = value === 'off' ? 0 : lights(u).indexOf(Number(value));
    if (!u?.link || step < 0 || (step === 0 && value !== 'off') || u.cfg?.night === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ night: step })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'names' && u && u.cfg?.names === undefined) {   // the map's names: a board before 0.16.2 draws them one way only
    return false;
  }
  if (TURNS[name]) {                                   // the weather and the look taking turns: a board before 0.17 has none
    const m = value === 'off' ? 0 : Number(value);
    if (!u?.link || !TURNS[name].includes(m) || u.cfg?.[name] === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ [name]: m })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'led_screen') {                         // the LED's events on the board's screen too: a board before 0.17 has none
    if (!u?.link || !['on', 'off'].includes(value) || u.cfg?.led_screen === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ led_screen: value === 'on' ? 1 : 0 })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'led') {                                // the LED's events, as the alerts: all, none, or names with commas
    const mask = wordsMask(value, LED_EVENTS);
    if (!u?.link || mask < 0 || u.cfg?.led === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ led: mask })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (OWN[name]) {                                     // the board's alone: one that says none of it has none
    const n = OWN[name];
    const k = n.words.indexOf(value);
    // FR24 only with its key: the board would take free instead and say nothing
    if (!u?.link || k < 0 || !owns(u, n) || (value === 'fr24' && !u.cfg.key)) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ [n.key]: n.values ? n.values[k] : k })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'watch') {                              // the planes to follow, by commas: none empties the list
    const list = value === 'none' ? '' : value ?? '';
    const ids = list.split(',').filter(Boolean);
    if (!u?.link || u.cfg?.watch === undefined || !/^[A-Z0-9,-]*$/.test(list) || ids.length > WATCH_MAX || ids.some((id) => id.length > 10)) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ watch: list })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (name === 'touch') {                              // TOUCH: the crosses on its screen; the board says ALIGN 1, the page shows it
    if (!u?.link || value !== 'align' || u.cfg?.touch !== 1) {
      return false;
    }
    u.link.send('OWLOS SET {"touch":1}').catch((e) => console.warn(e));
    return true;
  }
  if (name === 'led_test') {                           // red, green, blue in turn, once: nothing is kept
    if (!u?.link || value !== 'on' || !BOARDS[u.build].led) {
      return false;
    }
    u.link.send('OWLOS SET {"led_test":1}').catch((e) => console.warn(e));
    return true;
  }
  if (name === 'alerts') {                             // the weather's warnings on every look: a board that says none has none
    const mask = wordsMask(value, ALERTS);
    if (!u?.link || mask < 0 || u.cfg?.alerts === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ alerts: mask })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (UNITS[name]) {                                   // the weather's units: a board that says none has none
    const n = UNITS[name];
    const k = n.words.indexOf(value);
    if (!u?.link || k < 0 || u.cfg?.[n.key] === undefined) {
      return false;
    }
    u.link.send(`OWLOS SET ${JSON.stringify({ [n.key]: k })}`).then(() => u.link.send('OWLOS GET')).catch((e) => console.warn(e));
    return true;
  }
  if (!s.m || !s.set(name, value)) {
    return false;
  }
  const { panel } = winOf(u) ?? {};
  panel?.heard(panel.twin.cfg());                      // its controls go along
  if (u?.link) {
    u.link.keepSet(() => s.setJson(), (line) => s.setTaken(line)).catch((e) => console.warn(e));
  }
  drawPane(u);
  return true;
}

const FILES = {
  info: (u) => unitFacts(u).map(([k, v]) => `${k}: ${v}`),
  config: (u) => {
    if (!u.screen.m) {                                 // its twin not started yet: nothing to read from
      return u.online ? ['(starting, ask again)'] : ['(not connected)'];
    }
    const c = u.screen.cfg();
    return [`theme=${u.screen.themes[c.theme]}`, `look=${LOOKS[c.look]}`, `range=${Math.round(c.range)}`, `flip=${u.cfg?.flip ? 'on' : 'off'}`,
      ...(u.cfg?.backlight !== undefined ? [`backlight=${BACKLIGHTS[u.cfg.backlight]}`] : []),
      ...(u.cfg?.night !== undefined ? [`night=${u.cfg.night ? BACKLIGHTS[u.cfg.night] : 'off'}`] : []),
      ...(u.cfg?.alerts !== undefined ? [`alerts=${maskWords(u.cfg.alerts, ALERTS)}`] : []),
      ...(u.cfg?.names !== undefined ? [`names=${NAMES[c.names] ?? NAMES[0]}`] : []),
      ...Object.keys(TURNS).filter((k) => u.cfg?.[k] !== undefined).map((k) => `${k}=${u.cfg[k] || 'off'}`),
      ...(u.cfg?.led_screen !== undefined ? [`led_screen=${u.cfg.led_screen ? 'on' : 'off'}`] : []),
      ...Object.entries(UNITS).filter(([, n]) => u.cfg?.[n.key] !== undefined).map(([name, n]) => `${name}=${n.words[u.cfg[n.key]] ?? 'auto'}`),
      ...Object.keys(SWITCHES).filter((k) => u.screen.opts[k] !== undefined).map((k) => `${k}=${u.screen.opts[k] ? 'on' : 'off'}`),
      ...(u.screen.opts.sweep !== undefined ? [`sweep=${SWEEPS[u.screen.opts.sweep] ?? SWEEPS[0]}`] : []),
      ...(u.screen.opts.frames !== undefined ? [`frames=${FRAMES[u.screen.opts.frames] ?? FRAMES[0]}`] : []),
      `map_up=${c.up || 'north'}`, `map=${c.map ? 'on' : 'off'}`, `ground=${c.ground ? 'on' : 'off'}`, `labels=${LABELS[c.labels] ?? LABELS[0]}`,
      `distance=${DISTANCES[c.dist_unit] ?? DISTANCES[0]}`, `altitude=${ALTITUDES[c.alt_unit] ?? ALTITUDES[0]}`,
      ...(u.screen.opts.speed_unit !== undefined ? [`speed=${SPEEDS[u.screen.opts.speed_unit] ?? SPEEDS[0]}`] : []),
      ...(u.screen.opts.fl_lo !== undefined ? [`lowest=${u.screen.opts.fl_lo || 'all'}`, `highest=${u.screen.opts.fl_hi || 'all'}`] : []),
      ...(u.cfg?.led !== undefined ? [`led=${maskWords(u.cfg.led, LED_EVENTS)}`] : []),
      ...(u.cfg?.watch !== undefined ? [`watch=${u.cfg.watch.replaceAll(' ', '') || 'none'}`] : []),
      ...Object.entries(OWN).filter(([, n]) => owns(u, n))
        .map(([name, n]) => `${name}=${n.words[n.values ? n.values.indexOf(u.cfg[n.key]) : u.cfg[n.key]] ?? n.words[0]}`)];
  },
  wifi: (u) => (u.nets?.length ? [...u.nets, '(passwords go in, never out)'] : ['no network set']),
  log: (u) => logLines(u),
};

const boardApi = {
  units: () => app.units,
  byName: (name) => app.units.find((u) => short(u) === name),
  short: (u) => short(u),
  kind: (u) => BOARDS[u.build].name,
  current: () => app.cur,
  showAll: () => showAll(),
  showLive: (u) => showLive(u),
  files: FILES,
  settings: [...THEMES.map((v) => `theme=${v}`), ...THEMES_TUBE.filter((v) => !THEMES.includes(v)).map((v) => `theme=${v}`), ...LOOKS.map((v) => `look=${v}`), ...RANGES.map((v) => `range=${v}`), ...Object.keys(SWITCHES).flatMap((k) => [`${k}=on`, `${k}=off`]), 'flip=on', 'flip=off',
    ...SWEEPS.map((v) => `sweep=${v}`), ...FRAMES.map((v) => `frames=${v}`), ...BACKLIGHTS.map((p) => `backlight=${p}`), 'night=off', ...BACKLIGHTS.slice(1).map((p) => `night=${p}`),
    'alerts=all', 'alerts=none', ...ALERTS.map((a) => `alerts=${a}`), ...NAMES.map((v) => `names=${v}`),
    ...Object.entries(UNITS).flatMap(([name, n]) => n.words.map((w) => `${name}=${w}`)), ...WX_PAGES.map((p) => `wxpage=${p}`),
    ...Object.entries(TURNS).flatMap(([k, steps]) => steps.map((m) => `${k}=${m || 'off'}`)), 'led_screen=on', 'led_screen=off',
    'map_up=north', 'map=on', 'map=off', 'ground=on', 'ground=off', 'watch=none', 'led_test=on', 'touch=align', ...LABELS.map((v) => `labels=${v}`), ...DISTANCES.map((v) => `distance=${v}`),
    ...ALTITUDES.map((v) => `altitude=${v}`), ...SPEEDS.map((v) => `speed=${v}`), 'lowest=all', 'highest=all', 'led=all', 'led=none', ...LED_EVENTS.map((v) => `led=${v}`),
    ...Object.entries(OWN).flatMap(([name, n]) => n.words.map((w) => `${name}=${w}`))],
  set: setOne,
  async send(u, line) {
    if (!u.link) {
      throw new Error(`${short(u)} is not connected`);
    }
    await u.link.send(line);
  },
  // a SET and what the board said to it: 'OWLOS OK', 'OWLOS ERR why', or null for nothing (link.js sendSet)
  async sendSet(u, json) {
    if (!u.link) {
      throw new Error(`${short(u)} is not connected`);
    }
    return u.link.sendSet(json);
  },
  wifiWrong,
  findHome: (text) => findHome(text),
  hasShips,
  shipsNow,
  shipsSet,
  screens: (u) => SCREENS[BOARDS[u.build].screens]?.names ?? [],
  flash: (u) => updateThen(u),
  key: (u, name, hold) => pressKey(u, name, hold),
  follow(on, u) {
    following = on ? (u ?? true) : false;
  },
  logLines,
};

function consoleWin() {
  let w = desk.get('console');
  if (!w) {
    w = desk.make('console', 'Console', { className: 'console', onClose: () => term.toggle(false), onResize: () => term.fit() });
    w.body.append($('termbody'));
  }
  return w;
}

term = new Terminal({
  makeShell: (io) => new Shell({
    ...io,
    commands: [...CORE_COMMANDS, ...boardCommands(boardApi), ...mapCommands(mapLink)],
    groups: [...BOARD_GROUPS, ...MAP_GROUPS, ...CORE_GROUPS],
    paths: (shell) => new BoardPaths(shell, boardApi),
    home: '/boards',
    host: 'radar',
    user: 'pilot',
  }),
  onToggle(open) {
    const w = consoleWin();
    if (open) {
      w.show();
      w.front();
    } else {
      w.root.hidden = true;
      desk.layout();
    }
  },
});

/* --- a board's own terminal: what went along its cable, as it went --- */

const portId = (u) => `port ${u.mac}`;

function rowOf(l) {
  const row = document.createElement('div');
  row.className = `l-${l.dir}`;
  row.textContent = l.dir === 'out' ? `> ${l.text}` : l.text;
  return row;
}

/* one line more in a board's PORT window, when it is open. the newest stay in sight unless scrolled back */
function portRow(u, l) {
  const w = desk.get(portId(u));
  if (!w || w.root.hidden) {
    return;
  }
  const log = w.q('.portlog');
  const end = log.scrollHeight - log.scrollTop - log.clientHeight < 24;
  log.querySelector('.none')?.remove();
  log.append(rowOf(l));
  while (log.childElementCount > 500) {
    log.firstElementChild.remove();
  }
  if (end) {
    log.scrollTop = log.scrollHeight;
  }
}

function fillPort(u) {
  const w = desk.get(portId(u));
  if (!w) {
    return;
  }
  const log = w.q('.portlog');
  const lines = u.port ? boardLog.filter((l) => l.port === u.port).slice(-500) : [];
  log.replaceChildren(...lines.map(rowOf));
  if (!lines.length) {
    const none = rowOf({ dir: 'page', text: u.port ? 'nothing yet' : 'no cable of this board in this page yet: plug it in, or FIND ITS PORT' });
    none.classList.add('none');
    log.append(none);
  }
  log.scrollTop = log.scrollHeight;
}

/* the planes' own lines are left out: a hundred every 15 seconds */
function portWin(u) {
  let w = desk.get(portId(u));
  if (!w) {
    w = desk.make(portId(u), `${u.name}: messages`, { className: 'port' });
    w.body.innerHTML = `<div class="portlog" role="log"></div>
      <form class="portsend"><span>&gt;</span><input aria-label="a line to the board" placeholder="a line to the board as it is, Enter sends it: OWLOS GET" autocomplete="off" spellcheck="false"></form>`;
    w.q('.portsend').addEventListener('submit', (e) => {
      e.preventDefault();
      const input = w.q('input');
      const line = input.value.trim();
      if (!line) {
        return;
      }
      input.value = '';
      if (u.link) {
        u.link.send(line).catch((err) => heard(u.port, err.message, 'page'));
      } else {
        portRow(u, { dir: 'page', text: 'not connected: nothing went to the board' });
      }
    });
  }
  w.show();
  fillPort(u);
  w.front();
  w.root.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  return w;
}

/* --- a board on a cable --- */

/* connecting and flashing lie over the map on top: the board they bring, its home, shows in it */
function wizard() {
  let w = desk.get('connect');
  if (!w) {
    w = desk.make('connect', 'Connect a device', { className: 'wide', dock: $('skymapbox') });
    w.body.innerHTML = '<ol class="steps" id="steps"><li>1 CONNECT</li><li>2 YOUR BOARD</li><li>3 FLASH</li><li>4 LIVE</li></ol><div id="stage"></div>';
  }
  w.show();
  w.front();
  w.root.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  return w;
}

function step(n) {
  wizard();
  $('steps').hidden = false;
  [...$('steps').children].forEach((li, i) => {
    li.className = i + 1 === n ? 'now' : i + 1 < n ? 'done' : '';
  });
}

function manage() {
  wizard();
  $('steps').hidden = true;
}

function stage(html) {
  wizard();
  app.troubleFor = null;
  const s = $('stage');
  s.innerHTML = `<div class="stage">${html}</div>`;
  desk.layout();
  return s;
}

/* unit: the board this was for, and its PORT window shows what came */
function trouble(title, text, { again = () => addBoard(), unit = null } = {}) {
  stage(`<h2>${esc(title)}</h2><p>${esc(text)}</p><div class="row"><button class="btn" id="again">TRY AGAIN</button>${unit ? '<button class="btn quiet" id="seeport">MESSAGES</button>' : ''}</div>`);
  app.troubleFor = unit;                               // that board coming back by itself closes this
  $('again').addEventListener('click', again);
  $('seeport')?.addEventListener('click', () => portWin(unit));
}

/* the USB chip a board's cable ends in: the browser's list can then show the ports with that chip alone */
function usbOf(port) {
  const { usbVendorId, usbProductId } = port?.getInfo?.() ?? {};
  if (!usbVendorId) {
    return null;
  }
  return usbProductId ? { usbVendorId, usbProductId } : { usbVendorId };
}

/* a board this page knows by its MAC that runs another build now, flashed here or anywhere else: its
 * screen and what an update flashes follow the board. a name the page gave it goes too, one its owner
 * gave stays. kept as it was, an update would flash the old build back */
function rebuild(u, build, port, version) {
  say(`${u.name} runs the ${BOARDS[build].name} build now`, 'page', port);
  if (u.name === BOARDS[u.build].name) {
    u.name = BOARDS[build].name;
    winOf(u)?.setTitle(u.name);
    desk.get(portId(u))?.setTitle(`${u.name}: messages`);
  }
  u.build = build;
  newScreen(u, version);
  remember();
}

/* a board's screen made again, for its build and the version it runs: its tile takes it at its next draw, its panel is
 * made anew */
function newScreen(u, version) {
  winOf(u)?.drop();
  u.screen = boardScreen(u.build, version);
  u.ready = u.screen.start();
}

const THEIRS = ['OWLOS SEL ', 'OWLOS MID ', 'OWLOS APP ', 'OWLOS WXPAGE ', 'OWLOS FOCUS '];   // where a board says it is now

/* a Flight Radar answered: it is one of your boards from now on. it goes live last of all: a try that
 * breaks before that leaves the board as it was, never on a link that is gone */
async function attach(link, port, who) {
  await Promise.race([twinsAsked, new Promise((ok) => {   // which versions' radars the site keeps, asked at load
    setTimeout(ok, 5000);
  })]);
  let u = byMac(who.mac);
  if (u && u.build !== who.build) {
    rebuild(u, who.build, port, who.version);
  }
  if (!u) {
    u = addUnit({ mac: who.mac, name: BOARDS[who.build].name, build: who.build });
    remember();
  }
  const twin = twinFor(u.build, who.version);
  if (twin.src !== u.screen.twinSrc || twin.name !== u.screen.factory) {
    newScreen(u, who.version);                         // it runs another version than the radar it had here: that one's
  }
  await u.ready;
  /* a page loaded again within the minute: the board still counts one there, and what it says after a GET (its window, the
   * side's page, WIFI SCAN's networks) came before this link listens. told that nobody is there it keeps it for SKY ON */
  await link.send('OWLOS SKY OFF');
  const c = await link.config();
  if (!c) {
    throw new Error('the board did not say what it has');
  }
  if (link.ended) {
    throw new Error('the cable went away');            // while the board was being asked
  }
  u.screen.fromBoard(c);
  u.screen.onChange = (what) => {
    if (what & 1) {
      link.keepSet(() => u.screen.setJson(), (line) => u.screen.setTaken(line)).catch((e) => console.warn(e));
      /* the board says no CFG for a SET it was sent: the range zoomed here is the page's to know, and the map's (it
       * went as wide only after a reload). the rest stays as the board said it: an older board has fewer settings */
      const { range, dist_unit } = u.screen.cfg();
      u.cfg = { ...u.cfg, range, dist_unit };
      if (u === skyUnit) {
        mapLink.board(u.cfg);
      }
    }
    if (what & 2) {
      const sel = u.screen.m._twin_sel() >>> 0;
      link.send(`OWLOS PICK ${sel.toString(16)}`).catch((e) => console.warn(e));
      u.sel = sel ? sel.toString(16).padStart(6, '0') : null;   // the board says no SEL for a pick it was sent: the map hears it here
      if (u === skyUnit) {
        mapLink.sel(u.sel);
      }
    }
    if (what & 4) {                                    // a tap on the WEATHER look's dial or graph here: its page on the board too
      link.send(`OWLOS SET ${JSON.stringify({ wxpage: u.screen.wxPage() })}`).catch((e) => console.warn(e));
      drawPane();
    }
    const word = u.screen.appWord();
    if (what & 8 && u.desk && word) {                  // the desk or an app opened here: on the board too, if it has the desk
      link.send(`OWLOS APP ${word}`).catch((e) => console.warn(e));
    }
    const pages = u.screen.sidePages();
    if (what & 16 && u.sided && pages) {               // PAGE pressed on the 7"'s twin: on the board too, if it says its own
      link.keepPage('SIDE', () => u.screen.sidePages()).catch((e) => console.warn(e));
    }
    if (what & 32) {                                   // WIFI SCAN's page turned here, or a network picked: only a board that says what it hears
      link.keepPage('AIR AT', () => u.screen.airAt()).catch((e) => console.warn(e));
    }
    if (what & 64 && u.shipSaid) {                     // a ship picked here or let go: on the board too, if it says its own
      link.keepPage('SEASEL', () => String(u.screen.ship())).catch((e) => console.warn(e));
    }
    u.cable?.finger();                                 // the panel's controls go along
  };
  link.onLine = (line) => {
    /* the board says where it is while a hand's change on the panel is on its way to it: older than the hand. shown, it
     * put the control back under the finger. asked for again after (cockpit/live.js) */
    if (THEIRS.some((word) => line.startsWith(word)) && u.cable?.holds()) {
      say(line, 'board', port);
      return;
    }
    if (line.includes('Brownout detector') && !line.startsWith('OWLOS ')) {   // the chip's own word, not a network's name
      u.browned = Date.now();
      renderBar();
      showStates();
    }
    seaAndPick(u, line);
    if (line.startsWith('OWLOS CFG ')) {
      const now = cfgOf(line);                         // null: a line the UART garbled, the next GET brings it whole
      if (now && link.setSaid() && !u.cable?.moving()) {
        const moved = now.lat !== u.cfg?.lat || now.lon !== u.cfg?.lon;
        u.wifi = now.ssid || null;
        u.nets = now.nets ?? [];
        u.cfg = now;
        u.screen.fromBoard(now);
        if (moved && u === skyUnit) {
          skyUnit = null;                              // a new home: the ground under it again
          pickSky();
        } else if (u === skyUnit) {
          mapLink.board(now);                          // its range: the map goes as wide (map-link.js: only if it changed)
        }
        const names = SCREENS[BOARDS[u.build].screens]?.names ?? [];
        winOf(u)?.body.querySelectorAll('[data-screen]').forEach((el) => {
          el.setAttribute('aria-pressed', String(names[now.screen] === el.dataset.screen));
        });
        u.cable?.tune(true);
        drawPane(u);
      }
    } else if (line.startsWith('OWLOS KEY READY')) {  // the e-paper printed what its key asked for: the next may go
      u.keysTell = true;
      keyDone(u);
    } else if (line.startsWith('OWLOS WXPAGE ')) {     // the WEATHER look's page, turned on the board: here too
      u.screen.m._twin_wxpage?.(parseInt(line.slice(13), 10) || 0);
      drawPane(u);
    } else if (line.startsWith('OWLOS ALIGN ')) {
      u.aligning = line.endsWith('1');
      renderBar();
    } else if (line.startsWith('OWLOS PLANE ')) {
      u.screen.take(line);
      try {
        u.sky.push(JSON.parse(line.slice(12)));
      } catch (e) {
        console.warn(e);
      }
    } else if (line.startsWith('OWLOS SKY BEGIN ')) {
      u.screen.take(line);
      u.sky = [];
      u.server = line.slice(16).trim().toUpperCase();
      u.heard = Date.now();
    } else if (line.startsWith('OWLOS NET ') || line.startsWith('OWLOS APP ')) {
      u.net = line.startsWith('OWLOS NET ') ? line : u.net;
      u.desk = true;                                   // a board with the desk: a tap on the twin's tiles opens them there too
      u.screen.take(line);
    } else if (line.startsWith('OWLOS SIDE ')) {
      u.sided = true;                                  // it keeps the side's page with its twin
      if (link.pageSaid('SIDE')) {
        u.screen.take(line);
      }
    } else if (line.startsWith('OWLOS SEASEL ')) {
      u.shipSaid = true;                               // it keeps the ship picked with its twin
      if (link.pageSaid('SEASEL')) {
        u.screen.take(line);
      }
    } else if (line.startsWith('OWLOS AIR AT ')) {
      if (link.pageSaid('AIR AT')) {
        u.screen.take(line);
      }
    } else if (line.startsWith('OWLOS READY')) {
      keyDone(u);                                      // a key it was printing went with the start
      /* the board started again on this cable (another colour order on the 5" CrowPanels, a crash): its planes and
       * its settings asked for at once. it said READY to nobody, and sent nothing till the next SKY ON, up to 30 s
       * on (the review of 2026-12-02) */
      link.send('OWLOS SKY ON').then(() => link.send('OWLOS GET')).catch((e) => console.warn(e));
    } else if (u.screen.take(line)) {
      u.planes = parseInt(line.slice(14), 10) || 0;
      renderBar();
      planesFrom(u);
    }
    u.cable?.hear(line);
    if (THEIRS.some((word) => line.startsWith(word)) || line.startsWith('OWLOS SIDE ') || line.startsWith('OWLOS SEASEL ') || line.startsWith('OWLOS AIR AT ')) {
      u.cable?.follow();
    }
    if (line.startsWith('OWLOS SKY') || line.startsWith('OWLOS SEA ')) {
      heard(port, line, 'sky');                        // in its PORT window, not in the console's log
    } else if (!line.startsWith('OWLOS PLANE') && !line.startsWith('OWLOS SHIP ') && !line.startsWith('OWLOS NET ') && !line.startsWith('OWLOS AIR ') &&
      !/^OWLOS (DESKPIC PART|DESKCAM [0-9a-f]{8} |DESKGND \d)/.test(line)) {
      say(line, 'board', port);                        // the ships one by one, the servers' lines every 5 s, the networks near, a picture's parts: none of them
    }
  };
  link.onLost = () => {
    if (u.link !== link) {
      return;                                          // the board is on a newer link already
    }
    u.online = false;
    u.link = null;
    u.screen.m._twin_board(0);
    say(`${u.name} is gone from its cable`, 'dim');
    heard(port, 'the cable went away', 'page');
    keyDone(u);
    if (winOf(u)) {
      fillBoard(u);
    }
    renderBar();
  };
  Object.assign(u, { link, port, online: true, nextLook: 0, version: who.version, wifi: c.ssid || null, nets: c.nets ?? [], cfg: c, desk: false, sided: false, shipSaid: false, net: '' });
  u.cable?.tune(true);
  fillPort(u);
  for (const v of app.units) {
    if (v !== u && v.port === port && !v.link) {
      v.port = null;                                   // a port tried for another board was this one's
      fillPort(v);
    }
  }
  const usb = usbOf(port);
  if (usb && JSON.stringify(usb) !== JSON.stringify(u.usb)) {
    u.usb = usb;
    remember();
  }
  link.attached = true;
  link.send('OWLOS SKY ON').catch((e) => console.warn(e));   // a send that fails is tried again below
  let kept = Date.now();
  link.keep = setInterval(() => {
    const slept = Date.now() - kept > 50000;           // a tab put to sleep: the board lets a page go after a minute,
    kept = Date.now();                                 // and what was changed on it since it said to nobody. asked for
    link.send('OWLOS SKY ON').then(() => (slept ? link.send('OWLOS GET') : null)).catch((e) => console.warn(e));
  }, 30000);
  link.deskSize().then(async (d) => {                  // the big face's desk, or none: not waited for, the others say nothing
    if (u.link === link) {
      u.deskpic = d;
      if (u === skyUnit) {
        mapLink.deskpic(d);
      }
      await deskToTwin(u, link, d);
    }
  }).catch((e) => console.warn(e));
  tellHelp(u, false);
  askHelp();
  return u;
}

/* the visitor's answer about counting, for a board: it reports itself only with a 1. a board its owner
 * answered on its own screen keeps that answer, unless the visitor answers here again */
function tellHelp(u, again) {
  const a = helpAnswer();
  const want = a === 'yes' ? 1 : 2;
  if (a && u.link && (again ? u.cfg?.help !== want : !u.cfg?.help)) {
    u.link.send(`OWLOS SET {"help":${want}}`).catch((e) => console.warn(e));
  }
}
onHelp(() => {
  for (const u of here()) {
    tellHelp(u, true);
  }
});

/* the try running on each port. the browser's connect event, the look for returns, a click and the
 * start can all reach one port at once: the second waits for the first, the port is opened once */
const trying = new WeakMap();

/* one port, whatever is on it. an answer of ours: attached. anything else: the caller goes on, told
 * whether anything at all came. a port a board of ours is live on is that board, left as it is */
function tryPort(port) {
  const live = app.units.find((u) => u.port === port && u.link);
  if (live) {
    return Promise.resolve({ unit: live });
  }
  if (!trying.has(port)) {
    // and never longer than this: a try that hangs would otherwise hold the port for every try after it
    const late = wait(30000).then(() => {
      throw new Error('the port gave no answer in 30 seconds');
    });
    trying.set(port, Promise.race([tryOnce(port), late]).finally(() => trying.delete(port)));
  }
  return trying.get(port);
}

async function tryOnce(port) {
  const link = new Link(port);
  let low = false;
  link.onLine = (line) => {                            // what a board says while it starts: `log` shows it
    low = low || (line.includes('Brownout detector') && !line.startsWith('OWLOS '));
    if (!line.startsWith('OWLOS AIR ')) {              // the networks near are not for the log
      say(line, 'board', port);
    }
  };
  link.onSent = (line) => heard(port, secretless(line), 'out');
  let who;
  try {
    await link.open();                                 // in the try: a port opened half way is closed again
    heard(port, 'port open, 115200 baud', 'page');
    who = await link.hello();
    if (who?.mac && BOARDS[who.build]) {
      return { unit: await attach(link, port, who) };
    }
  } catch (e) {
    await link.close();                                // a try that broke half way must not keep the port
    heard(port, e.notOpened ? 'the port did not open' : `port closed: ${e.message}`, 'page');
    throw low ? new Error(LOW_POWER) : e;
  }
  const silent = link.bytes === 0;
  if (!who) {
    say(silent ? 'no answer: not a byte came from this port' : `no answer of a Flight Radar: ${link.bytes} bytes came`, 'page', port);
  }
  await link.close();
  heard(port, 'port closed', 'page');
  if (low) {
    throw new Error(LOW_POWER);
  }
  return { who, silent };
}

/* wanted: a board this page knows and does not have. the browser does not always give a page back the
 * cable of a board plugged in before it started (seen with CH340 boards in Chrome): its own list
 * then, with this board's USB chip alone when the page knows it */
async function addBoard(wanted = null) {
  if (app.busy || app.settling) {
    wizard();                                          // one board at a time: the one being flashed is in it
    return;
  }
  let port;
  try {
    port = await navigator.serial.requestPort({ filters: wanted?.usb ? [wanted.usb] : [] });
  } catch (e) {
    if (e.name === 'NotFoundError') {
      trouble('No port picked', 'No port in the list? The cable may only charge: try another one. On Windows the board may need the CH340 driver. Or hold BOOT while you plug the cable in.', { again: () => addBoard(wanted) });
    } else {
      trouble('No port', e.message);
    }
    return;
  }
  const owner = app.units.find((u) => u.port === port && u.link);
  if (owner) {                                         // this cable is in use already: that is this board
    if (wanted && owner !== wanted) {
      say(`that port is ${owner.name}: ${wanted.name} is on another one`, 'dim');
    }
    showLive(owner);
    return;
  }
  step(1);
  stage('<h2>Asking the board</h2><p>One moment.</p>');
  say('connect', 'cmd');
  app.port = port;
  app.kind = null;
  app.ours = false;
  app.runs = null;
  app.chip = null;
  app.mac = null;
  const before = wanted?.port ?? null;
  if (wanted) {
    wanted.port = port;                                // what this cable carries shows in its PORT window, answer or not
    fillPort(wanted);
  }
  const notHere = () => {
    if (wanted) {
      wanted.port = before;
      fillPort(wanted);
    }
  };
  const again = () => addBoard(wanted);
  try {
    const { unit, who, silent } = await tryPort(port);
    if (unit) {
      say(`${unit.name}: Flight Radar ${unit.version}`, 'dim');
      if (wanted && unit !== wanted) {
        notHere();
        say(`that port is ${unit.name}: ${wanted.name} is on another one`, 'dim');
      }
      showLive(unit, { top: true });
      return;
    }
    if (who) {                                         // an older Flight Radar: it can't name itself
      notHere();
      app.ours = true;
      say(`Flight Radar ${who.version}`, 'dim');
      showBoards(true, who.version);
      return;
    }
    if (wanted) {
      // a board with this firmware on it that does not answer: its chip's bootloader would only keep it dark.
      // and no tries by themselves on this port: a cable that carries nothing back needs a hand
      wanted.nextLook = Infinity;
      trouble(silent ? 'Nothing came from that port' : 'That port does not answer as a Flight Radar', silent
        ? `The cable carried not a single byte back. Take the cable of ${wanted.name} out and put it back: it then comes back by itself, or with TRY AGAIN.`
        : 'Is it the right port? MESSAGES shows what came along it.', { again, unit: wanted });
      return;
    }
    say('no Flight Radar on it, asking the chip', 'dim');
    const { detect } = await import('./flasher.js');   // esptool is a third of the page's code: only for who needs it
    const found = await detect(port, (t) => say(t, 'page', port));
    app.chip = found.chip;
    app.mac = found.mac;                               // a board on its chip's own USB comes back on a new port after flashing
    say(`chip ${found.name}`, 'dim');
    showBoards(!found.chip);
  } catch (e) {
    console.warn(e);
    if (wanted) {
      wanted.nextLook = Infinity;
    }
    trouble(e.notOpened ? 'The port did not open' : 'The board did not answer', e.notOpened ? `${e.message}.`
      : `${e.message}. Hold its BOOT button while you plug the cable in, then TRY AGAIN. Still nothing? Is it the right port? What came along it: ${wanted ? 'MESSAGES' : 'CONSOLE, then log --all'}.`, { again, unit: wanted });
  }
}

const CHANNELS = 'STABLE: run on many boards. BETA: the newest things first, and it may still go wrong.';

function card(id) {
  const b = BOARDS[id];
  return `<button class="board" data-board="${id}" aria-pressed="${app.kind === id}"><img src="shots/${b.shot}" alt=""><b>${b.name}</b><span>${b.spec}</span></button>`;
}

function showBoards(all = false, oldVersion = null) {
  step(2);
  const fits = Object.keys(BOARDS).filter((id) => BOARDS[id].chip === app.chip);
  const list = all ? Object.keys(BOARDS) : fits;
  if (!all && fits.length === 1) {
    app.kind = fits[0];
  }
  const sure = !all && fits.length === 1;
  const back = ' Not sure which? Its name is printed on the back of the board.';
  const words = oldVersion ? `It runs Flight Radar ${esc(oldVersion)}, which can't say which board it is. Pick yours: your settings stay.${back}`
    : app.runs ? `The firmware on it now is for the ${BOARDS[app.runs].name}. Pick the board you really have, and it is flashed for it: with another board's firmware the screen stays dark.${back}`
      : all ? `All the boards we have firmware for. Pick yours.${back}`
        : sure ? 'This chip goes on one board of ours.'
          : `It has an ${CHIP_NAME[app.chip]}. The chip does not say which screen is on it, so pick yours.${back}`;
  const name = app.kind ? BOARDS[app.kind].name : null;
  // the stable, or the beta when there is one for this board and the person picked it
  const canBeta = Boolean(beta && app.kind && betaBoards.includes(app.kind));
  const onlyBeta = canBeta && !inStable(app.kind);
  const ver = canBeta && (app.wantsBeta || onlyBeta) ? beta : newest;
  const channel = onlyBeta ? `<div class="field channel"><span>Version</span><div class="chips">
      <button class="chip" aria-pressed="true">BETA ${beta}</button></div>
      <p class="note">This board is new in the beta: there is no stable version for it yet.</p></div>`
    : canBeta ? `<div class="field channel"><span>Version</span><div class="chips">
      <button class="chip" data-beta="0" aria-pressed="${ver === newest}">STABLE ${newest}</button>
      <button class="chip" data-beta="1" aria-pressed="${ver === beta}">BETA ${beta}</button></div>
      ${ver === beta ? `<p class="note">A beta brings the new things first, and it may still go wrong. ${newest} is one flash away.</p>` : `<p class="note">${CHANNELS}</p>`}</div>` : '';
  const s = stage(`<h2>${sure ? `We found your board: ${name}` : 'Which one is yours?'}</h2><p>${words}</p>
    <div class="boards">${list.map(card).join('')}</div>${channel}
    <div class="row"><button class="btn" id="go" ${app.kind ? '' : 'disabled'}>${app.kind ? `FLASH ${ver} TO THE ${name.toUpperCase()}` : 'PICK YOUR BOARD'}</button>
    ${all ? '' : '<button class="plain" id="all">Not this one? Show all boards</button>'}</div>
    <label class="erase"><input type="checkbox" id="erase" ${app.erase ? 'checked' : ''}> Erase the board first: its WiFi, settings and saved maps go too${app.kind && BOARDS[app.kind].nvsfw ? ', and its touch firmware: install that again after' : ''}.${app.ours ? '' : ' A new board, or one with other firmware on it: tick this.'}</label>`);
  $('erase').addEventListener('change', (e) => {
    app.erase = e.target.checked;
  });
  s.querySelectorAll('.board').forEach((el) => {
    el.addEventListener('click', () => {
      app.kind = el.dataset.board;
      showBoards(all, oldVersion);
    });
  });
  s.querySelectorAll('[data-beta]').forEach((el) => {
    el.addEventListener('click', () => {
      app.wantsBeta = el.dataset.beta === '1';
      showBoards(all, oldVersion);
    });
  });
  s.querySelector('#all')?.addEventListener('click', () => showBoards(true, oldVersion));
  s.querySelector('#go').addEventListener('click', () => flashNew(ver));
}

/* --- flashing --- */

async function flashing(port, build, name, erase, others, ver = newest) {
  app.busy = { name, pct: 0 };
  renderBar();
  stage(`<h2>Flashing ${esc(name)}</h2><p>Leave the cable in, it takes about a minute.${others ? ' The other boards go on running.' : ''}</p>
    <div class="flashing"><span id="what">Starting</span><b id="pct">0%</b></div><div class="bar"><i id="fill"></i></div>`);
  say(`flash ${ver}`, 'cmd');
  try {
    const { flash: writeFirmware } = await import('./flasher.js');
    await writeFirmware(port, fwDir(build, ver), erase, (pct) => {
      app.busy.pct = pct;
      if ($('pct')) {
        $('what').textContent = pct < 100 ? 'Writing' : 'Restarting';
        $('pct').textContent = `${pct}%`;
        $('fill').style.width = `${pct}%`;
      }
      $('barstate').textContent = `FLASHING ${name.toUpperCase()} ${pct}%`;
    }, (t) => say(t, 'page', port));
    reportFlash(build, ver);                           // counted for the map only when the visitor allowed it
  } finally {
    app.busy = null;
  }
}

/* the board restarts after flashing, and a board with its own USB comes back as a new port */
async function afterFlash(port) {
  app.why = 'it stayed silent';
  app.settling = true;                                 // this port is ours for now: lookForReturns keeps off
  try {
    await wait(1500);
    for (let t = 0; t < 4; t++) {
      try {
        const { unit } = await tryPort(port);
        if (unit) {
          return unit;
        }
        say('no answer yet', 'page', port);
      } catch (e) {
        console.warn(e);
        app.why = e.message;
        say(e.message, 'page', port);
      }
      await wait(1500);
    }
    return null;
  } finally {
    app.settling = false;
  }
}

/* a board flashed with another board's firmware answers as that board, and the page took it for one: its screen
 * stayed dark, and the cards came only with BOOT held while plugging it in, which a person new to boards does not
 * know. from its BOARD tab the cards of its chip come at once, and its cable is let go when one is flashed */
function pickAnother(u) {
  if (app.busy || app.settling) {
    wizard();                                          // one board at a time: the one being flashed is in it
    return;
  }
  if (!u.link) {
    return;
  }
  app.port = u.port;
  app.kind = null;
  app.ours = true;                                     // Flight Radar runs on it: its settings can stay
  app.runs = u.build;
  app.chip = BOARDS[u.build].chip;
  app.mac = u.mac;
  showBoards();
}

async function flashNew(ver) {
  step(3);
  const build = app.kind;
  const port = app.port;
  try {
    const live = app.units.find((x) => x.port === port && x.link);   // picked from its BOARD tab: its link has the port
    if (live) {
      const link = live.link;
      live.link = null;
      live.online = false;
      await link.close();
    }
    await flashing(port, build, BOARDS[build].name, app.erase, here().length, ver);
  } catch (e) {
    console.warn(e);
    trouble('Flashing stopped', `${e.message}. Nothing was left half way that a new try can't fix. Stopped at the start? Hold BOOT while you plug the cable in, then try again.`);
    return;
  }
  // a board on its chip's own USB comes back as a new port, and the browser's connect event brings it
  const u = (await afterFlash(port)) ?? app.units.find((x) => x.mac === app.mac && x.online);
  if (u) {
    showLive(u, { top: true });
  } else {
    stage(`<h2>Flashed</h2><p>The firmware is on the board, but the page could not reach it: ${esc(app.why)}. Press its reset button, or plug it in again, and connect it. What it said: CONSOLE, then log --all.</p><div class="row"><button class="btn" id="again">CONNECT</button></div>`);
    $('again').addEventListener('click', () => addBoard());
  }
}

/* a flash asked for while another runs: said, and the running one's window brought forward, its progress kept. as a
 * failure it took that window's place with "Flashing stopped" while the other board was still being written, and a
 * person told "stopped" may pull its cable (the review of 2026-12-02) */
class FlashBusy extends Error {}

function refused(e) {
  if (!(e instanceof FlashBusy)) {
    return false;
  }
  say(e.message);
  wizard();
  return true;
}

/* ver: the version to flash, the one the board follows unless its BOARD tab picked the other (a beta board gets
 * the beta again). no erase: the settings stay */
async function update(u, ver = follows(u)) {
  if (!u.link) {
    throw new Error(`${u.name} is not connected`);
  }
  if (app.busy || app.settling) {                      // two at once took each other's place on the page
    throw new FlashBusy(`${app.busy ? app.busy.name : 'a board'} is being flashed: one at a time`);
  }
  manage();
  const port = u.port;
  app.port = port;                                     // the connect window is about this port now
  const link = u.link;
  u.link = null;
  u.online = false;
  await link.close();
  await flashing(port, u.build, u.name, false, here().length, ver);
  u.pick = null;                                       // flashed: from now on it follows what it runs
  return (await afterFlash(port)) ?? u;
}

async function updateThen(u, ver = follows(u)) {
  try {
    showLive(await update(u, ver), { top: true });
  } catch (e) {
    console.warn(e);
    if (!refused(e)) {
      trouble('Flashing stopped', e.message);
    }
  }
}

async function updateAll() {
  try {
    for (const u of here().filter((v) => older(v.version, follows(v)))) {
      await update(u);
    }
  } catch (e) {                                        // one that failed: said, not "Flashing 37%" left up for good
    console.warn(e);
    if (refused(e)) {
      return;
    }
    trouble('Flashing stopped', `${e.message}. The boards after it were not flashed.`);
    return;
  }
  showAll();
}

/* --- a board's window --- */

function facts(u) {
  return u ? unitFacts(u) : [['Board', 'none, a demo sky in this page']];
}

function unitFacts(u) {
  const b = BOARDS[u.build];
  return [['Board', b.name], ['Chip', CHIP_NAME[b.chip]], ['Screen', `${b.w} x ${b.h}, ${b.inch}"`], ['Touch', b.touch], ['Firmware', u.version || 'not known yet'], ['Cable', u.online ? usbName(u.port) : 'not connected']];
}

/* the boards sold with more than one screen: the board can't tell which it has. the page switches it
 * at once, BOOT in the first 8 seconds does the same on the board itself. the order is board.h's */
const SCREENS = {
  negative: { names: ['NORMAL', 'INVERTED'], asks: 'Colours like a negative?', words: 'This board is sold with two screens, try the other:' },
  three: { names: ['V1', 'V2', 'V3'], asks: 'Picture mirrored, upside down or in wrong colours?', words: 'This board is sold with three screens, try the others:' },
  two: { names: ['RGB', 'BGR'], asks: 'Red and blue swapped?', words: 'Try the other colour order:' },
};

function screenWords(u) {
  const s = SCREENS[BOARDS[u.build].screens];
  if (!s) {
    return '';
  }
  const chips = s.names.map((n, i) => `<button class="chip" data-screen="${n}" aria-pressed="${u.cfg?.screen === i}">${n}</button>`).join('');
  const boot = BOARDS[u.build].noboot ? '' : ' Or press BOOT within 8 seconds after a restart.';
  return `<details class="note wait boothint"><summary>${s.asks}</summary><p>${s.words}</p><div class="chips">${chips}</div>
    <p>The board keeps the one you stop on.${boot} <a href="previous/#boot" target="_blank">More</a></p></details>`;
}

/* the boards that see only 2.4 GHz WiFi: all but the ESP32-C5 ones, whose 5 GHz is not tried here. a 5 GHz network
 * was not found, and nothing said why */
const band = (u) => BOARDS[u.build].chip !== 'c5';

function liveNote(u) {
  if (!u) {
    return '<p class="note wait"><b>A demo sky.</b> Tap a plane, drag the rim to turn the map, - and + change the range.</p>';
  }
  if (browned(u)) {
    return '<p class="note wait"><b>Too little power.</b> The board restarts each time its WiFi starts, so this picture is not what it shows. Try another USB port, a shorter cable or a powered hub.</p>';
  }
  if (u.aligning) {
    const touch = BOARDS[u.build].touch;
    const tool = touch === 'resistive' ? 'a fingernail or a stylus' : touch === 'capacitive' ? 'a finger' : 'a finger, or a fingernail on a resistive screen';
    return `<p class="note wait"><b>Touch the crosses.</b> The board shows crosses one by one: press the middle of each with ${tool}, so it learns where its screen is. Or SKIP THE CROSSES, up in the bar.</p>`;
  }
  if (!u.wifi) {
    return '<p class="note wait"><b>No WiFi yet.</b> Press SETTINGS and type the name and the password of your WiFi.</p>';
  }
  if (u.server === 'DEMO') {
    return `<p class="note wait"><b>Not on "${esc(u.wifi)}" yet.</b> If it stays so, check the password${band(u) ? ', and that the network is 2.4 GHz' : ''}.</p>`;
  }
  return `<p class="note"><b>On "${esc(u.wifi)}".</b></p>`;
}

/* OpenStreetMap's search: its list, or an Error that says why there is none. it takes a search a second and answers
 * 429 past that; no answer, or one that was no JSON, threw on with nothing said (a review of 2026-12-16) */
async function osmSearch(url) {
  let r;
  try {
    r = await fetch(url, { signal: AbortSignal.timeout(10000) });
  } catch (e) {
    throw new Error('OpenStreetMap did not answer');   // no network, a blocker, or 10 s gone
  }
  if (!r.ok) {
    throw new Error(`OpenStreetMap answered ${r.status}${r.status === 429 ? ', too many searches for now' : ''}`);
  }
  try {
    return await r.json();
  } catch (e) {
    throw new Error('OpenStreetMap answered with no list');
  }
}

async function findHome(text) {
  const url = `https://nominatim.openstreetmap.org/search?format=jsonv2&limit=1&accept-language=en&q=${encodeURIComponent(text)}`;
  const list = await osmSearch(url);
  return list[0] ? { lat: Number(list[0].lat), lon: Number(list[0].lon) } : null;
}

/* the desk's SHIPS round a point of its own, for a home far from the sea: a port or a town, with the names the board
 * writes in its corner, taken as its own search takes them (firmware main.c PLACE_KIND). "lat lon" has no names */
async function findPlace(text) {
  const point = text.match(/^\s*(-?\d+(?:\.\d+)?)[\s,]+(-?\d+(?:\.\d+)?)\s*$/);
  if (point) {
    const lat = Number(point[1]);
    const lon = Number(point[2]);
    return Math.abs(lat) <= 90 && Math.abs(lon) <= 180 ? { lat, lon, place: '', country: '' } : null;
  }
  const url = `https://nominatim.openstreetmap.org/search?format=jsonv2&limit=1&addressdetails=1&accept-language=en&q=${encodeURIComponent(text)}`;
  const list = await osmSearch(url);
  if (!list[0]) {
    return null;
  }
  const a = list[0].address ?? {};
  const kind = ['city', 'town', 'village', 'municipality', 'hamlet', 'county', 'state'].find((k) => a[k]);
  const place = kind ? a[kind] : (list[0].name ?? '');
  return { lat: Number(list[0].lat), lon: Number(list[0].lon), place: place.slice(0, 39), country: (a.country ?? '').slice(0, 31) };
}

// what SET's SHIPS AT says: round home, or the point's names, or its numbers
function shipsNow(u) {
  const c = u.cfg ?? {};
  if (c.ships_home || c.ships_lat === undefined) {
    return 'round home, with the planes';
  }
  return c.ships_place ? `${c.ships_place}${c.ships_country ? `, ${c.ships_country}` : ''}` : `${c.ships_lat.toFixed(3)} ${c.ships_lon.toFixed(3)}`;
}

// a board with SHIPS says where it looks in its settings line: the boards without send neither field
function hasShips(u) {
  return u?.cfg?.ships_home !== undefined || u?.cfg?.ships_lat !== undefined;
}

// "home", or a place: what OWLOS SET takes for it. null: OpenStreetMap does not know it
async function shipsSet(text) {
  if (text.toLowerCase() === 'home') {
    return { ships_home: 1 };
  }
  const at = await findPlace(text);
  return at ? { ships_lat: at.lat, ships_lon: at.lon, ships_place: at.place, ships_country: at.country } : null;
}

const winOf = (u) => boards.get(u ? u.mac : 'demo');

/* the settings, in the tabs of the board's own SET page (core/ui_pages.c ROWS): VIEW, DATA, UNITS, RADAR, LED (ALARM
 * on a board without one), and the site's BOARD. a row a setting, what it does under its name as the board says it,
 * every click a line in the console. the window maxed: every tab at once, in columns, and the picture keeps its size */
const SECTIONS = ['view', 'data', 'units', 'radar', 'led', 'board'];
const LED_ROWS = [['SOS', '7500 7600 7700 round home: red'], ['IN RANGE', 'a watched plane comes: green'],
  ['TAKE-OFF', 'a watched plane takes off: blue'], ['LANDING', 'a watched plane lands: cyan'], ['ANY NEAR', 'any plane in the air near: white'],
  ['NO DATA', 'no WiFi or no answer: amber'], ['WEATHER', 'a weather warning: yellow']];
const UNIT_WORDS = { temp: 'C or F, AUTO: home\'s country', pressure: 'hPa, mmHg at home\'s height, inHg', wind: 'km/h, m/s, mph or knots', rain: 'millimetres or inches' };

function hasSection(u, name) {
  if (!u) {
    return name === 'view' || name === 'radar' || name === 'board';
  }
  if (name === 'led') {                                // e-paper has neither the LED nor the screen's alarm
    return u.cfg?.led !== undefined && !BOARDS[u.build].keys;
  }
  return true;
}

// a tab's name as the board's bar says it
function sectionName(u, name) {
  return name === 'led' && !(u && BOARDS[u.build].led) ? 'ALARM' : name.toUpperCase();
}

function srow(label, desc, ctl, wide = false, note = '') {
  return `<div class="srow${wide ? ' wide' : ''}"><div class="sname"><b>${label}</b>${desc ? `<small>${desc}</small>` : ''}</div><div class="chips">${ctl}</div>${note ? `<p class="note">${note}</p>` : ''}</div>`;
}

function sChip(label, set, on) {
  return `<button class="chip" data-set="${set}" aria-pressed="${!!on}">${label}</button>`;
}

function sToggle(key, on) {
  return sChip(on ? 'ON' : 'OFF', `${key}=${on ? 'off' : 'on'}`, on);
}

function secView(u, el) {
  const s = u ? u.screen : hero;
  const c = s.cfg();
  const g = u?.cfg ?? {};
  const range = RANGES.reduce((best, r, i) => (Math.abs(r - c.range) < Math.abs(RANGES[best] - c.range) ? i : best), 0);
  const looks = u && g.alerts === undefined ? LOOKS.slice(0, 3) : LOOKS;
  const paper = u && BOARDS[u.build].keys;
  el.innerHTML = [
    srow('LOOK', 'radar, two maps, the weather', looks.map((l, i) => sChip(l.toUpperCase(), `look=${l}`, c.look === i)).join(''), true,
      looks.map((l) => `${l.toUpperCase()}: ${LOOK_WORDS[l]}.`).join(' ')),
    c.look === LOOKS.indexOf('weather') ? srow('WEATHER PAGE', 'the dial, or a graph', WX_PAGES.map((p, i) => sChip(p.toUpperCase(), `wxpage=${p}`, s.wxPage() === i)).join(''), true) : '',
    g.wx_for !== undefined ? srow('WEATHER FOR', 'comes by itself, then the look', TURNS.wx_for.map((m) => sChip(m ? `${m}` : 'OFF', `wx_for=${m || 'off'}`, g.wx_for === m)).join(''), true) : '',
    g.look_for !== undefined ? srow('LOOK FOR', 'then the weather again', TURNS.look_for.map((m) => sChip(`${m}`, `look_for=${m}`, g.look_for === m)).join(''), true) : '',
    srow('COLOURS', s.themes === THEMES ? 'five colour themes' : 'one for the whole board', s.themes.map((t, i) => sChip(t.toUpperCase(), `theme=${t}`, c.theme === i)).join(''), true),
    `<label class="srow wide"><div class="sname"><b>RANGE <span class="rangeword">${Math.round(c.range)}</span> KM</b><small>${s.themes === THEMES_TUBE ? 'or - and + on the side' : 'or drag inside the scope'}</small></div><input type="range" class="range" min="0" max="${RANGES.length - 1}" value="${range}"></label>`,
    srow('MAP UP', 'or drag the scope\'s rim', upStep(c.up ?? 0)),
    srow('MAP', 'OpenStreetMap under the scope', sToggle('map', !!c.map)),
    !u || g.names !== undefined ? srow('MAP NAMES', 'town names on the dark maps', NAMES.map((n, i) => sChip(n.toUpperCase(), `names=${n}`, c.names === i)).join('')) : '',
    srow('LABELS', 'names beside the planes', LABELS.map((w, i) => sChip(w.toUpperCase(), `labels=${w}`, c.labels === i)).join('')),
    !paper && s.opts.cards !== undefined ? srow('CARDS', 'under labels: solid or clear', sChip('SOLID', 'cards=off', !s.opts.cards) + sChip('CLEAR', 'cards=on', !!s.opts.cards)) : '',
    // the desk boards' (the ones with touch): the others draw their buttons and corners plain anyway
    !paper && s.opts.frames !== undefined && (!u || BOARDS[u.build].touch !== 'none') ?
      srow('FRAMES', 'buttons, corners: glow or plain', FRAMES.map((w, i) => sChip(w.toUpperCase(), `frames=${w}`, s.opts.frames === i)).join('')) : '',
    u ? srow('SCREEN', 'mounted upside down?', sChip('NORMAL', 'flip=off', !g.flip) + sChip('FLIPPED', 'flip=on', !!g.flip)) : '',
    g.backlight !== undefined ? srow('BACKLIGHT', 'how bright the screen is', lights(u).map((p, i) => sChip(`${p}`, `backlight=${p}`, g.backlight === i)).join(''), true) : '',
    g.night !== undefined ? srow('NIGHT', 'dimmer from dusk till dawn', lights(u).map((p, i) => sChip(i ? `${p}` : 'OFF', `night=${i ? p : 'off'}`, g.night === i)).join(''), true) : '',
    g.bl_pwm !== undefined ? srow('DIMMING', 'needs the GPIO 6 backlight mod', sToggle('dimming', !!g.bl_pwm)) : '',
    g.touch === 1 ? srow('TOUCH', 'align the touch screen', sChip('ALIGN', 'touch=align', false)) : '',
  ].join('');
}

// MAP UP 15 degrees a step, as the board's SET steps it (core/ui_pages.c), and NORTH for 0
function upStep(up) {
  const word = (d) => (d ? `${d}` : 'north');
  return sChip('-', `map_up=${word((up + 345) % 360)}`, false) + `<span class="sval">${up ? `${String(up).padStart(3, '0')}°` : 'NORTH'}</span>`
    + sChip('+', `map_up=${word((up + 15) % 360)}`, false);
}

function secUnits(u, el) {
  const c = u.screen.cfg();
  const g = u.cfg ?? {};
  el.innerHTML = [
    srow('DISTANCE', 'km, nautical miles or miles', DISTANCES.map((w, i) => sChip(w.toUpperCase(), `distance=${w}`, c.dist_unit === i)).join('')),
    srow('ALTITUDE', 'feet or metres', ALTITUDES.map((w, i) => sChip(w.toUpperCase(), `altitude=${w}`, c.alt_unit === i)).join('')),
    u.screen.opts.speed_unit !== undefined ? srow('SPEED', 'knots, km/h or mph', SPEEDS.map((w, i) => sChip(SPEEDS_SHOWN[i], `speed=${w}`, u.screen.opts.speed_unit === i)).join('')) : '',
    ...Object.entries(UNITS).filter(([, n]) => g[n.key] !== undefined).map(([name, n]) => srow(n.title.toUpperCase(),
      name === 'temp' && g.cc ? `${UNIT_WORDS.temp} (${g.cc.toUpperCase()})` : UNIT_WORDS[name],
      n.words.map((w, i) => sChip(n.shown[i], `${name}=${w}`, g[n.key] === i)).join(''), n.words.length > 3)),
  ].join('');
}

/* LOWEST and HIGHEST a step down or up, as the board's own SET steps them (core/ui_pages.c fl_step): 0 is ALL,
 * HIGHEST comes down from ALL to the top, and the lowest never goes over the highest */
function flNext(o, high, dir) {
  const fl = high ? o.fl_hi : o.fl_lo;
  let v = (fl || (high ? FL_MAX + 10 : 0)) + dir * 10;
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
  return v;
}

// a flight level as the board writes it (core/ui.c fmt_height): metres, FL from 10000 feet, feet under
function flWords(fl, altUnit) {
  if (!fl) {
    return 'ALL';
  }
  if (altUnit === 1) {
    return `${Math.round(fl * 30.48)} M`;
  }
  return fl >= 100 ? `FL${String(fl).padStart(3, '0')}` : `${fl * 100} FT`;
}

function flStep(s, high) {
  const word = high ? 'highest' : 'lowest';
  const down = flNext(s.opts, high, -1);
  const up = flNext(s.opts, high, 1);
  return sChip('-', `${word}=${down || 'all'}`, false) + `<span class="sval">${flWords(high ? s.opts.fl_hi : s.opts.fl_lo, s.cfg().alt_unit)}</span>`
    + sChip('+', `${word}=${up || 'all'}`, false);
}

function secRadar(u, el) {
  const s = u ? u.screen : hero;
  const sw = (k) => (s.opts[k] !== undefined ? sToggle(k, !!s.opts[k]) : '');   // undefined: a board without that switch
  const paper = u && BOARDS[u.build].keys;
  el.innerHTML = [
    srow('LOWEST', 'planes under this are hidden', flStep(s, false)),
    srow('HIGHEST', 'planes over this are hidden', flStep(s, true)),
    s.opts.type !== undefined ? srow('TYPE', 'labels: the type, not the height', sw('type')) : '',
    srow('DATA BLOCK', 'labels: climbing and speed', sw('block')),
    srow('AUTOPILOT', 'labels: the height it is set to', sw('autopilot')),
    srow('VECTORS', 'a line ahead of each plane', sw('vectors')),
    !paper && s.opts.sweep !== undefined ? srow('SWEEP', bigFace(u) ? 'the beam: off, soft, medium or classic' : 'the beam: full, dim or off', sweepChips(u, s)) : '',
    srow('BEAM STEPS', 'planes move as the beam passes', sw('beam_step')),
    srow('CLOCK', 'the time in UTC', sw('clock')),
    srow('LOST PLANES', 'dim when no fresh position', sw('lost')),
    srow('CONFLICT', 'two planes closing turn red', sw('conflict')),
  ].join('');
}

// ON SCREEN as the board says it (core/ui_pages.c): its rim, the desktop's house, or the look's button
function onScreenWords(u) {
  if (BOARDS[u.build].round) {
    return 'the rim lights in its colour';
  }
  if (hasShips(u)) {
    return 'the house lights too, or the owl';
  }
  return BOARDS[u.build].led ? 'the look\'s button lights too' : 'the look\'s button lights in its colour';
}

function secLed(u, el) {
  const g = u.cfg ?? {};
  const bits = g.led ?? 0;
  const unit = DISTANCES[u.screen.cfg().dist_unit ?? 0].toUpperCase();
  const event = ([name, desc], i) => srow(name, desc, sChip(bits & (1 << i) ? 'ON' : 'OFF', `led=${maskWords(bits ^ (1 << i), LED_EVENTS)}`, !!(bits & (1 << i))));
  el.innerHTML = [
    ...LED_ROWS.slice(0, 5).map(event),
    g.led_near !== undefined ? srow('HOW NEAR', 'from home, for ANY NEAR', LED_NEAR.map((n) => sChip(`${n} ${unit}`, `led_near=${n}`, g.led_near === n)).join('')) : '',
    ...LED_ROWS.slice(5).map((row, i) => event(row, i + 5)),
    g.led_screen !== undefined ? srow('ON SCREEN', onScreenWords(u), sToggle('led_screen', !!g.led_screen)) : '',
    owns(u, OWN.led_level) ? srow('BRIGHTNESS', 'low for the night', LED_LEVELS.map((w, i) => sChip(w.toUpperCase(), `led_level=${w}`, g.led_level === i)).join('')) : '',
    g.led_hold !== undefined ? srow('HOW LONG', 'till touched, 10 s, while it lasts', LED_HOLDS.map((w, i) => sChip(w === '10s' ? '10 S' : w.toUpperCase(), `led_hold=${w}`, g.led_hold === i)).join('')) : '',
    BOARDS[u.build].led ? srow('TEST', 'red, green, blue in turn', sChip('TEST', 'led_test=on', false)) : '',
    owns(u, OWN.led_red) ? srow('RED ON', 'no red in TEST: the other', OWN.led_red.values.map((p) => sChip(`GPIO ${p}`, `led_red=${p}`, g.led_red === p)).join('')) : '',
  ].join('');
}

/* the WiFi, the home and where SHIPS looks to a board, what was typed of them. told: the words under the fields. true:
 * the board took it, or there was nothing to send */
async function sendData(u, { ssid, pass, town, ships }, told) {
  const set = {};
  if (ssid) {
    const wrong = wifiWrong(ssid, pass);
    if (wrong) {
      told(`Not sent: ${wrong}.`);
      return false;
    }
    Object.assign(set, { ssid, pass });
    say(`wifi add ${ssid}`, 'cmd');
  }
  /* the places are looked up first and all of it goes at once. OpenStreetMap away, slow or saying "no more for
   * now" threw out of here: nothing said, and the WiFi held back with them (a review of 2026-12-16) */
  try {
    for (const [text, word, find] of [[town, 'home', findHome], [ships, 'ships', shipsSet]]) {
      if (text) {
        const found = await find(text);
        if (!found) {
          told(`OpenStreetMap does not know "${text}".`);
          return false;
        }
        Object.assign(set, found);
        say(`${word} ${text}`, 'cmd');
      }
    }
  } catch (e) {
    told(`Nothing sent: ${e.message}. Try again in a minute${ssid ? ', or with no place to send the WiFi alone' : ''}.`);
    return false;
  }
  if (!Object.keys(set).length) {
    return true;
  }
  if (!u.link) {
    told('Not sent: the board is not on its cable.');
    return false;
  }
  let said;
  try {
    said = await u.link.sendSet(set);
    await u.link.send('OWLOS GET');
  } catch (e) {
    told(`Not sent: ${e.message}.`);                   // the cable out meanwhile
    return false;
  }
  if (said === 'OWLOS OK') {
    told('The board took it. The console says how it goes: log on.');
    return true;
  }
  told(said ? `The board did not take it: ${said.slice(10)}.` : 'Sent, but the board said nothing back. The console says what it does: log on.');
  return false;
}

/* the list of planes to follow as typed, commas or spaces between, in capitals, as the board reads it (core/watch.h).
 * null: a letter it would not take, or too many */
function watchList(text) {
  const ids = text.toUpperCase().split(/[\s,]+/).filter(Boolean);
  return /^[A-Z0-9,-]*$/.test(ids.join(',')) && ids.length <= WATCH_MAX && ids.every((id) => id.length <= 10) ? ids.join(',') : null;
}

function secData(u, el) {
    if (!u) {
      el.innerHTML = '<small>The WiFi and your home go to a board. Connect one to set them.</small>';
      return;
    }
    const nets = (u.nets ?? []).map((n) => `<div class="net"><span>${esc(n)}</span><button class="plain" data-forget="${esc(n)}">Forget</button></div>`).join('');
    el.innerHTML = `<label>WiFi network<input type="text" class="ssid" autocomplete="off"></label>
      <small class="wifinote">${band(u) ? 'This board sees only 2.4 GHz WiFi. ' : ''}The name exactly as your phone shows it.</small>
      <label>Password<input type="password" class="pass" autocomplete="off"></label>
      ${nets ? `<div class="nets"><span>Kept on the board</span>${nets}</div>` : ''}
      <label>Your town<input type="text" class="home" autocomplete="off" placeholder="a town, a postcode or a point"></label>
      ${hasShips(u) ? `<label>SHIPS round: <b>${esc(shipsNow(u))}</b><input type="text" class="ships" autocomplete="off" placeholder="home, a port, a town or a point"></label>` : ''}
      <button class="btn quiet save">SEND TO THE BOARD</button>
      <small class="saved">They go to the board over the cable, never to a server of ours. A town is looked up on OpenStreetMap.</small>`;
    el.querySelectorAll('[data-forget]').forEach((el) => {
      /* the name in single quotes, its own ' as '\'': pasted bare, "Name's iPhone" was a quote not closed and a
       * network named x;flash ran flash (the 2026-11-27 review) */
      const quoted = `'${el.dataset.forget.replaceAll("'", "'\\''")}'`;
      // and after --: a name that starts with "-" was taken for options, and forget got none
      el.addEventListener('click', () => term.run(`wifi forget --board ${short(u)} -- ${quoted}`));
    });
    el.querySelector('.save').addEventListener('click', async () => {
      const saved = el.querySelector('.saved');
      const typed = (name) => el.querySelector(name)?.value.trim() ?? '';
      await sendData(u, { ssid: typed('.ssid'), pass: el.querySelector('.pass').value, town: typed('.home'), ships: typed('.ships') }, (text) => { saved.textContent = text; });
    });
  if (!u) {
    return;
  }
  const form = document.createElement('div');   // the WiFi, home and SHIPS form, kept in one piece
  form.className = 'sform';
  while (el.firstChild) {
    form.append(el.firstChild);
  }
  el.append(form);
  const g = u.cfg ?? {};
  el.insertAdjacentHTML('beforeend', [
    g.src !== undefined ? srow('DATA', 'free, or FR24 with a key', sChip('FREE', 'source=free', g.src !== 'fr24') + (g.key ? sChip('FR24', 'source=fr24', g.src === 'fr24') : '')) : '',
    g.server !== undefined ? srow('FREE SERVER', 'tried first, others back up', OWN.server.words.map((w, i) => sChip(w.toUpperCase(), `server=${w}`, g.server === i)).join('')) : '',
    srow('ON GROUND', 'planes parked or taxiing', sToggle('ground', !!u.screen.cfg().ground)),
    g.watch !== undefined ? `<label class="srow wide"><div class="sname"><b>WATCH</b><small>up to ${WATCH_MAX} planes, by commas: a callsign, a registration or the hex address. Enter sends it</small></div><input type="text" class="watch" autocomplete="off" spellcheck="false" placeholder="EZY12AB, G-EUPT, 4CA7B4" value="${esc(g.watch)}"></label>` : '',
    g.help !== undefined ? srow('COUNT ME', 'country, board: the site\'s map', sToggle('count_me', g.help === 1)) : '',
    g.alerts !== undefined ? ALERTS.map((a, i) => srow(`${a.toUpperCase()} ALERT`, ['gusts from 75 km/h, thunder', '6 hPa up or down in 12 hours', 'the air poor or worse', 'over 0.3 uSv/h near home'][i],
      sChip(g.alerts & (1 << i) ? 'ON' : 'OFF', `alerts=${maskWords(g.alerts ^ (1 << i), ALERTS)}`, !!(g.alerts & (1 << i))))).join('') : '',
  ].join(''));
  /* the list as typed, commas or spaces between, in capitals, as the board reads it (core/watch.h). a letter the
   * board would not take is said here: the line goes through the console, where > or | mean something else */
  el.querySelector('.watch')?.addEventListener('change', (e) => {
    const list = e.target.value.toUpperCase().split(/[\s,]+/).filter(Boolean).join(',');
    e.target.setCustomValidity(/^[A-Z0-9,-]*$/.test(list) ? '' : 'Letters, digits and the dash only, commas between');
    if (!e.target.reportValidity()) {
      return;
    }
    e.target.value = list.replaceAll(',', ', ');         // as the board will keep it
    term.run(`set watch=${list || 'none'} --board ${short(u)}`);
  });
}

/* the version, where the site has a beta for this board: the stable or the beta, the one it runs pressed. the other
 * picked, a button flashes it, settings kept. the bar's UPDATE goes on following what it runs. null: no choice */
function choiceOf(u) {
  if (!(u?.online && u.version && beta && betaBoards.includes(u.build) && inStable(u.build))) {
    return null;
  }
  const runs = follows(u);
  return { runs, ver: u.pick === 'beta' ? beta : u.pick === 'stable' ? newest : runs };
}

async function forgetBoard(u) {
  if (u.link) {
    await u.link.close();
  }
  app.units = app.units.filter((v) => v !== u);
  forgetDesk(u.mac).catch((e) => console.warn(e));     // and the desk picture this browser kept for it
  remember();
  boards.remove(u.mac);
  desk.remove(portId(u));
  say(`board forget "${u.name}"`, 'cmd');
  app.cur = null;
  renderBar();
}

function rename(u, name) {
  u.name = name.trim() || u.name;
  winOf(u)?.setTitle(u.name);
  desk.get(portId(u))?.setTitle(`${u.name}: messages`);
  remember();
  renderBar();
}

// another board of its chip it may really be: flashed with this one's firmware by mistake, its screen dark
const maybeAnother = (u) => Boolean(u?.link && Object.keys(BOARDS).some((id) => id !== u.build && BOARDS[id].chip === BOARDS[u.build].chip));

/* the two things of the BOARD tab the panel has no switch for, in the line over the panel while its BOARD is out */
function boardWords(u, w) {
  w.q('.bfw')?.remove();
  if (!u?.online || !w.kind) {
    return;
  }
  const box = document.createElement('span');
  box.className = 'bfw';
  box.innerHTML = `${maybeAnother(u) ? `<span>Current firmware on board: ${esc(BOARDS[u.build].name)}</span><button class="changeit">CHANGE IT</button>` : ''}<button class="brename">RENAME</button>`;
  box.querySelector('.changeit')?.addEventListener('click', () => pickAnother(u));
  box.querySelector('.brename').addEventListener('click', () => renameHere(u, w));
  w.q('.bstate').after(box);
}

/* its name typed where it stands. Enter or a click elsewhere keeps it, Esc does not */
function renameHere(u, w) {
  const field = document.createElement('input');
  field.type = 'text';
  field.value = u.name;
  field.autocomplete = 'off';
  field.setAttribute('aria-label', 'The board\'s name');
  let over = false;
  const end = (keep) => {
    if (over) {
      return;
    }
    over = true;
    if (keep) {
      rename(u, field.value);
    } else {
      w.setTitle(u.name);
    }
  };
  field.addEventListener('keydown', (e) => {
    e.stopPropagation();
    if (e.key === 'Enter' || e.key === 'Escape') {
      end(e.key === 'Enter');
    }
  });
  field.addEventListener('blur', () => end(true));
  w.q('.bname').replaceChildren(field);
  field.select();
}

function secBoard(u, el, w, tab) {
    const canPick = !!choiceOf(u);
    const { runs = '', ver = '' } = choiceOf(u) ?? {};
    const toBeta = ver === beta && runs !== beta;
    const next = ver !== runs ? `FLASH ${ver}` : 'FLASH AGAIN';   // what it runs once more, or the other version picked
    const channel = canPick ? `<div class="field channel"><span>Version</span><div class="chips">
        <button class="chip" data-channel="stable" aria-pressed="${ver === newest}">STABLE ${newest}</button>
        <button class="chip" data-channel="beta" aria-pressed="${ver === beta}">BETA ${beta}</button></div>
        ${ver !== runs ? `<p class="note">${toBeta ? `A beta brings the new things first, and it may still go wrong. ${newest} is one flash away. The board keeps its WiFi, home and settings.`
          : `Back to ${newest}: an older version may not read all the settings a newer one saved. The WiFi and the home stay.`}</p>` : `<p class="note">${CHANNELS}</p>`}</div>` : '';
    const flash = u?.link ? `<div class="row"><button class="btn${ver !== runs ? '' : ' quiet'} flashto">${next}</button></div>` : '';
    el.innerHTML = `${u ? `<label>Name<input type="text" class="rename" autocomplete="off" value="${esc(u.name)}"></label>` : ''}
      <dl class="facts">${facts(u).map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}</dl>
      ${maybeAnother(u) ? `<div class="field channel"><span>Current firmware on board: ${esc(BOARDS[u.build].name)}</span><div class="chips"><button class="chip changeit">CHANGE IT</button></div></div>` : ''}${channel}${flash}
      ${u ? '<button class="plain forget">Forget this board</button><small class="forgetnote" hidden>Only this page forgets it: the firmware and its settings stay on the board, and + ADD A BOARD brings it back. Click again to forget it.</small>' : ''}`;
    el.querySelectorAll('[data-channel]').forEach((el) => {
      el.addEventListener('click', () => {
        u.pick = el.dataset.channel;
        panePart(u, tab);
      });
    });
    const flashTo = el.querySelector('.flashto');
    flashTo?.addEventListener('click', () => {         // not a click to make by accident: the first one only asks
      if (flashTo.classList.contains('armed')) {
        clearTimeout(flashTo.calm);
        updateThen(u, ver || follows(u));
        return;
      }
      flashTo.classList.add('armed');
      flashTo.textContent = 'SURE? CLICK AGAIN';
      flashTo.calm = setTimeout(() => {
        flashTo.classList.remove('armed');
        flashTo.textContent = next;
      }, 4000);
    });
    el.querySelector('.changeit')?.addEventListener('click', () => pickAnother(u));
    el.querySelector('.rename')?.addEventListener('change', (e) => rename(u, e.target.value));
    el.querySelector('.forget')?.addEventListener('click', async (e) => {
      const note = el.querySelector('.forgetnote');
      if (note.hidden) {                               // the first click only says what it means
        note.hidden = false;
        e.target.textContent = 'Yes, forget this board';
        return;
      }
      await forgetBoard(u);
    });
}

/* finding a setting: by its name, by what it does under the name, or by its tab's name ("led", "units": the whole
 * tab). every word typed must be there, inside a word or as a longer form of one: "bright" finds BACKLIGHT, and so
 * does "brightness". what is found stays a working row: a click there changes the board */
function hasWords(text, words) {
  const low = text.toLowerCase();
  const own = low.split(/[^a-z0-9]+/).filter((t) => t.length >= 4);
  return words.every((q) => low.includes(q) || own.some((t) => q.startsWith(t)));
}

function markWords(el, words) {
  const walk = document.createTreeWalker(el, NodeFilter.SHOW_TEXT);
  const nodes = [];
  while (walk.nextNode()) {
    nodes.push(walk.currentNode);
  }
  for (const node of nodes) {
    if (node.parentElement.closest('button')) {
      continue;                                        // a chip says a value, not what the setting is
    }
    const text = node.nodeValue;
    const low = text.toLowerCase();
    const frag = document.createDocumentFragment();
    let at = 0;
    for (;;) {
      let best = -1;
      let size = 0;
      for (const q of words) {
        const i = low.indexOf(q, at);
        if (i >= 0 && (best < 0 || i < best)) {
          best = i;
          size = q.length;
        }
      }
      if (best < 0) {
        break;
      }
      frag.append(text.slice(at, best));
      const m = document.createElement('mark');
      m.textContent = text.slice(best, best + size);
      frag.append(m);
      at = best + size;
    }
    if (at > 0) {
      frag.append(text.slice(at));
      node.replaceWith(frag);
    }
  }
}

function findIn(pane, query) {
  const words = query.split(/\s+/).filter(Boolean);
  let found = 0;
  pane.querySelectorAll('.sect').forEach((sect) => {
    const whole = hasWords(sect.querySelector('h3').textContent, words);
    let shown = 0;
    let last = false;
    for (const item of sect.querySelector('.sbody').children) {
      if (item.matches('small')) {
        if (!last) {
          item.hidden = true;                          // a note goes with what it is under
        }
        continue;
      }
      const where = item.matches('.srow') ? [...item.querySelectorAll('.sname, .note')] : [item];   // not the chips: they say values
      last = whole || hasWords(where.map((el) => el.textContent).join(' '), words);
      item.hidden = !last;
      if (last) {
        shown += 1;
        where.forEach((el) => markWords(el, words));
      }
    }
    sect.hidden = shown === 0;
    found += shown;
  });
  if (found === 0) {
    pane.insertAdjacentHTML('afterbegin', '<p class="nofind">No setting has these words. Try what it does: bright, miles, night, labels.</p>');
  }
}

function panePart(u, tab) {
  const w = winOf(u);
  const pane = w.q('.pane');
  const typing = document.activeElement?.closest?.('.pane') === pane && document.activeElement.matches('input[type=text], input[type=password]');
  if (typing) {
    return;                                            // a board's answer must not wipe what is being typed
  }
  const query = (w.query ?? '').trim().toLowerCase();
  const all = w.maxed || query !== '';             // a search looks in every tab
  const names = SECTIONS.filter((n) => hasSection(u, n));
  if (!names.includes(tab)) {
    tab = names[0];
  }
  w.body.querySelectorAll('.tabs button').forEach((t) => {
    t.hidden = !names.includes(t.dataset.tab);
    t.setAttribute('aria-selected', String(t.dataset.tab === tab));
  });
  w.q('.tabs').hidden = all;
  pane.classList.toggle('all', w.maxed);
  pane.innerHTML = '';
  for (const name of all ? names : [tab]) {
    const sect = document.createElement('section');
    sect.className = `sect sect-${name}`;
    const body = document.createElement('div');
    body.className = 'sbody';
    if (all) {
      sect.insertAdjacentHTML('beforeend', `<h3>${sectionName(u, name)}</h3>`);
    }
    sect.append(body);
    pane.append(sect);
    ({ view: secView, data: secData, units: secUnits, radar: secRadar, led: secLed, board: secBoard })[name](u, body, w, tab);
  }
  const apply = (name, value) => {
    if (u) {
      term.run(`set ${name}=${value} --board ${short(u)}`);
    } else {
      setOne(null, name, value);
    }
  };
  pane.querySelectorAll('[data-set]').forEach((el) => {
    el.addEventListener('click', () => {
      const [name, value] = el.dataset.set.split('=');
      apply(name, value);
    });
  });
  const slider = pane.querySelector('.range');
  slider?.addEventListener('input', () => {
    pane.querySelector('.rangeword').textContent = RANGES[slider.value];
  });
  slider?.addEventListener('change', () => apply('range', RANGES[slider.value]));
  if (query) {
    findIn(pane, query);
  }
}

/* the settings beside a board's picture again: what it said changed them. a panel round it does that itself */
function drawPane(u = app.cur) {
  const w = winOf(u);
  if (w?.q('.pane') && !w.q('.side').hidden) {
    panePart(u, w.tab ?? 'view');
  }
}

/* what the panel round a board's picture asks of the page (cockpit/live.js) */
const panelHost = {
  say: (u, text) => say(`${u.name}: ${text}`, 'dim'),

  // a change it sends, as the console's own command: by the words of set, and what set has no word for as it goes
  echo(u, change) {
    const words = [];
    const { bare, ...said } = change;                  // the look's own doing, not a hand's
    const rest = {};
    for (const [key, v] of Object.entries(said)) {
      const word = consoleWord(u, key, v);
      if (word) {
        words.push(word);
      } else {
        rest[key] = v;
      }
    }
    if ('screen' in rest) {
      say(`screen ${SCREENS[BOARDS[u.build].screens]?.names[rest.screen]} --board ${short(u)}`, 'cmd');
      delete rest.screen;
    }
    if (words.length) {
      say(`set ${words.join(' ')} --board ${short(u)}`, 'cmd');
    }
    if (Object.keys(rest).length) {
      say(`send OWLOS SET ${JSON.stringify(rest)}`, 'cmd');
    }
  },

  // the board has it: the map on top and the settings here go along
  took(u, got) {
    if (u === skyUnit && ('range' in got || 'dist_unit' in got)) {
      mapLink.board(u.cfg);
    }
    drawPane(u);
  },

  three: (u) => SCREENS[BOARDS[u.build].screens]?.names.length === 3,
  led: (u) => !!BOARDS[u.build].led,

  versions(u) {
    const c = choiceOf(u);
    return c && { beta: c.ver === beta };
  },

  pick(u, toBeta) {
    u.pick = toBeta ? 'beta' : 'stable';
  },

  flash(u) {
    updateThen(u, choiceOf(u)?.ver ?? follows(u));
  },

  forget: (u) => forgetBoard(u).catch((e) => console.warn(e)),
  watch: watchList,
  data: sendData,

  drop(u, ssid) {
    if (!u.link || !u.nets.includes(ssid)) {
      return false;
    }
    term.run(`wifi forget --board ${short(u)} -- '${ssid.replaceAll("'", "'\\''")}'`);
    return true;
  },

  // a key of the e-paper's by its number (core/ui.h). '' it went, else why not
  keyed(u, code) {
    if (u.keyBusy) {
      return 'it is printing';
    }
    const hold = Object.values(KEY_HELD).includes(code);
    const [name] = Object.entries(hold ? KEY_HELD : KEY_CODES).find(([, k]) => k === code);
    say(`key ${name}${hold ? ' --hold' : ''} --board ${short(u)}`, 'cmd');
    pressKey(u, name, hold).then((why) => why && say(why, 'dim')).catch((e) => console.warn(e));
    return '';
  },
};

/* one of a board's settings by its own name, as the console's set says it, or '' */
function consoleWord(u, key, v) {
  const on = v ? 'on' : 'off';
  const own = Object.entries(OWN).find(([, n]) => n.key === key);
  const unit = Object.entries(UNITS).find(([, n]) => n.key === key);
  if (own) {
    return `${own[0]}=${own[1].words[own[1].values ? own[1].values.indexOf(v) : v] ?? own[1].words[0]}`;
  }
  if (unit) {
    return `${unit[0]}=${unit[1].words[v]}`;
  }
  if (key in SWITCHES || ['map', 'ground', 'flip', 'led_screen', 'led_test'].includes(key)) {
    return `${key}=${on}`;
  }
  if (key in TURNS) {
    return `${key}=${v || 'off'}`;
  }
  const named = {
    up: () => `map_up=${v || 'north'}`,
    range: () => `range=${Math.round(v)}`,
    theme: () => `theme=${u.screen.themes[v]}`,
    look: () => `look=${LOOKS[v]}`,
    labels: () => `labels=${LABELS[v]}`,
    names: () => `names=${NAMES[v]}`,
    sweep: () => `sweep=${SWEEPS[v]}`,
    frames: () => `frames=${FRAMES[v]}`,
    dist_unit: () => `distance=${DISTANCES[v]}`,
    alt_unit: () => `altitude=${ALTITUDES[v]}`,
    speed_unit: () => `speed=${SPEEDS[v]}`,
    fl_lo: () => `lowest=${v || 'all'}`,
    fl_hi: () => `highest=${v || 'all'}`,
    backlight: () => `backlight=${lights(u)[v]}`,
    night: () => `night=${v ? lights(u)[v] : 'off'}`,
    led: () => `led=${maskWords(v, LED_EVENTS)}`,
    alerts: () => `alerts=${maskWords(v, ALERTS)}`,
    watch: () => `watch=${v || 'none'}`,
    touch: () => 'touch=align',
  };
  return named[key]?.() ?? '';
}

/* a board in the list under the map: its picture, live, and little more. SETTINGS brings its panel out round it, or for
 * a board with none its settings beside it (tiles.js) */
function fillBoard(u) {
  const w = winOf(u);
  const air = w.q('.bair');
  const { screen } = w;
  w.kind = u ? kindOf(u.build) : 'wave7';
  w.frame = !u ? 'bezel' : BOARDS[u.build].round ? 'round' : BOARDS[u.build].yellow ? 'yellow' : BOARDS[u.build].keys ? 'paper' : 'bezel';
  w.lens ??= document.createElement('div');            // the picture's case: the same one as long as the tile is there
  w.lens.remove();
  if (u && !u.online) {
    w.glass = null;
    air.innerHTML = '';
    w.body.innerHTML = `<div class="gone"><p>Not connected. Plug it in and it comes back by itself.</p>
      <p>Plugged in already? The browser does not always give this page its cable back: take the cable out
      and put it back, or pick its port.</p><p class="row"><button class="btn again find">FIND ITS PORT</button><button class="btn quiet again port">MESSAGES</button></p>
      <dl class="facts">${facts(u).map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}</dl></div>`;
    w.q('.find').addEventListener('click', () => addBoard(u));
    w.q('.port').addEventListener('click', () => portWin(u));
    boards.arrange();
    return;
  }
  // people took the screen here for a picture of one: at its head, that it is the board's own, now, and under it that a
  // touch here reaches the board. the e-paper has keys, not a touch: its picture here does not take one (web/twin.c)
  const paper = u && BOARDS[u.build].keys;
  // its version's radar, or the nearest the site keeps: then said
  const other = u?.version && screen.twinOf && screen.twinOf !== u.version ? `<small>The picture is ${esc(screen.twinOf)}'s, the site has no radar of ${esc(u.version)}</small>` : '';
  w.root.classList.toggle('isdemo', !u);
  air.classList.toggle('demo', !u);
  air.innerHTML = u ? '<i></i><b>LIVE</b>' : '<b>DEMO</b>';
  air.title = u ? 'your board\'s own screen, right now' : 'a radar in this page, no board on it';
  w.body.innerHTML = `<div class="bw"><div class="main"><div class="glbox"><div class="glrow">${paper ? paperKeys() : ''}</div></div>
    <div class="bbuttons"><button class="again set">SETTINGS</button>${u ? '<button class="again port">MESSAGES</button>' : ''}</div>
    ${u ? `<small class="bhint">${paper ? KEYS_WORDS : TOUCH_WORDS}</small>${other}` : ''}
    <div class="livenote">${liveNote(u)}</div>${u ? screenWords(u) : ''}</div>
    <div class="side" hidden><input type="search" class="sfind" placeholder="Find a setting: its name or what it does" aria-label="Find a setting" autocomplete="off"><div class="tabs" role="tablist">${SECTIONS.map((n) => `<button role="tab" data-tab="${n}">${sectionName(u, n)}</button>`).join('')}</div><div class="pane"></div></div></div>`;
  const gl = w.lens;
  gl.className = `gl glass ${w.frame}`;
  if (screen.canvas.parentElement !== gl) {
    gl.replaceChildren(screen.canvas);
  }
  w.glass = gl;
  w.q('.glrow').prepend(gl);
  boardWords(u, w);
  w.body.querySelectorAll('[data-screen]').forEach((el) => {
    el.addEventListener('click', () => term.run(`screen ${el.dataset.screen} --board ${short(u)}`));
  });
  air.querySelector('i')?.addEventListener('animationend', (e) => {
    e.target.classList.remove('beat');                // back to its steady blink
  });
  w.q('.port')?.addEventListener('click', () => portWin(u));
  /* the e-paper's keys: a click a key, as a line in the console. OK and MENU held a second are held there too */
  w.body.querySelectorAll('.pk').forEach((b) => {
    const long = KEY_HELD[b.dataset.key] !== undefined;
    const lift = () => {
      clearTimeout(b.heldShow);
      b.classList.remove('held');
    };
    b.addEventListener('pointerdown', () => {
      b.downAt = performance.now();
      if (long) {
        b.heldShow = setTimeout(() => b.classList.add('held'), KEY_HOLD_MS);
      }
    });
    for (const name of ['pointerleave', 'pointercancel']) {
      b.addEventListener(name, () => {
        lift();
        b.downAt = 0;
      });
    }
    b.addEventListener('click', () => {
      const held = long && b.downAt > 0 && performance.now() - b.downAt >= KEY_HOLD_MS;
      lift();
      b.downAt = 0;
      term.run(`key ${b.dataset.key}${held ? ' --hold' : ''} --board ${short(u)}`);
    });
  });
  if (paper) {
    keysShow(u);
  }
  w.q('.set').addEventListener('click', () => boards.turn(w, !w.open));
  w.body.querySelectorAll('.tabs button').forEach((t) => {
    t.addEventListener('click', () => {
      w.tab = t.dataset.tab;
      drawPane(u);
    });
  });
  const find = w.q('.sfind');                         // the search: every key typed looks again
  find.value = w.query ?? '';
  find.addEventListener('input', () => {
    w.query = find.value;
    drawPane(u);
  });
  find.addEventListener('keydown', (e) => {
    if (e.key === 'Escape' && find.value) {
      find.value = '';
      w.query = '';
      drawPane(u);
    }
  });
  boards.arrange();
  drawPane(u);
  if (w.open && w.kind && !w.panel) {                  // it was open, and its twin is another now: its panel is made anew
    boards.prepare(w).then(() => boards.arrange()).catch((e) => console.warn(e));
  } else {
    boards.early(w).catch((e) => console.warn(e));
  }
}

/* the e-paper's keys beside its picture, where they are on the board: MENU, the dial (up, pressed, down) and EXIT,
 * a third of the glass each, as the strip printed at its edge (core/ui_paper.c). a key takes the board a second or
 * more to print, a new screen six and the map it waits for, and a key said meanwhile would take the place of the one
 * before it (firmware/main/main.c s_key_said): so one at a time, the next when the board says its picture is out
 * (OWLOS KEY READY). a board that never says it, one from before these keys, gets KEY_WAIT_OLD_MS a key */
const KEY_CODES = { up: 1, down: 2, ok: 3, menu: 5, exit: 7 };   // core/ui.h KEY_*
const KEY_HELD = { ok: 4, menu: 6 };                   // held: the watch list, the version
const KEY_HOLD_MS = 700;                               // firmware/main/keys.c LONG_MS
const KEY_WAIT_MS = 30000;                             // a READY the cable lost: the keys come back anyway
const KEY_WAIT_OLD_MS = 8000;
const KEYS_WORDS = 'Its keys are on the board and beside it here, SETTINGS changes it too';
const TOUCH_WORDS = 'Touch it here and the board moves too';
const KEYS_BUSY_WORDS = 'The board is printing: the keys wait for it';

function paperKeys() {
  const key = (name, title) => `<button class="pk" data-key="${name}" title="${title}">${name.toUpperCase()}</button>`;
  return `<div class="pkeys" role="group" aria-label="the board's keys"><div class="third">${key('menu', 'MENU: back to the desktop, on it ABOUT. Held: ABOUT')}</div>
    <div class="third dial">${key('up', 'The dial turned up')}${key('ok', 'The dial pressed: opens, picks. Held: the watch list')}${key('down', 'The dial turned down')}</div>
    <div class="third">${key('exit', 'EXIT: lets go what is picked, then back to the desktop')}</div></div>`;
}

/* a key to the board, from its window or the console: '' sent, else why not */
async function pressKey(u, name, hold) {
  if (!BOARDS[u.build]?.keys) {
    return `${short(u)} has no keys: its screen takes a finger`;
  }
  const k = hold ? KEY_HELD[name] : KEY_CODES[name];
  if (!k) {
    return hold ? 'only ok and menu are held' : 'key takes menu, up, ok, down or exit';
  }
  if (!u.link) {
    return `${short(u)} is not connected`;
  }
  if (u.keyBusy) {
    return `${short(u)} is still printing the key before: wait for it`;
  }
  u.keyBusy = name;
  u.keyCalm = setTimeout(() => keyDone(u), u.keysTell ? KEY_WAIT_MS : KEY_WAIT_OLD_MS);
  keysShow(u);
  try {
    await u.link.send(`OWLOS KEY ${k}`);
  } catch (e) {
    keyDone(u);
    return e.message;
  }
  return '';
}

function keyDone(u) {
  clearTimeout(u.keyCalm);
  u.keyBusy = null;
  keysShow(u);
  u.cable?.press();                                    // the panel's keys that wait: the next
}

/* the keys while the board prints: all of them off, the one sent lit */
function keysShow(u) {
  const w = winOf(u);
  if (!w || !BOARDS[u.build]?.keys) {
    return;
  }
  w.body.querySelectorAll('.pk').forEach((b) => {
    b.disabled = !!u.keyBusy;
    b.classList.toggle('sent', u.keyBusy === b.dataset.key);
  });
  const reach = w.q('.bhint');
  if (reach) {
    reach.textContent = u.keyBusy ? KEYS_BUSY_WORDS : KEYS_WORDS;
  }
}

function boardWin(u) {
  const id = u ? u.mac : 'demo';
  return boards.get(id) ?? boards.make(id, u ? u.name : '7" DEMO', {
    onFront() {
      if (app.cur !== (u ?? null)) {
        app.cur = u ?? null;
        app.view = u ? 'unit' : 'demo';
        renderBar();
      }
    },
    onClose: () => renderBar(),
    // its screen, and what stands behind its panel; which of its panels comes out first; its settings beside it opened
    source: () => ({
      ...(u ? { screen: u.screen, unit: u, host: panelHost } : { screen: hero, demo: heroSky }),
      first: () => (u && !u.wifi ? 'data' : null),
      turned(open, rigged) {
        const w = winOf(u);
        if (open && !rigged) {
          w.tab = w.tab ?? (u && !u.wifi ? 'data' : 'view');
          drawPane(u);
        }
      },
    }),
  });
}

/* top: a board just found or flashed. the page goes up to the map, which shows that board's home now.
 * background: it came by itself, its cable back in. the connect window, open about something else (a
 * board being picked or flashed, a word about another port), is then left as it is, and the page does
 * not move. one about this board or its port goes */
async function showLive(u, { top = false, background = false } = {}) {
  if (u) {
    await u.ready;
  } else if (!(await heroUp())) {
    trouble('The radar did not load', 'Is the internet still there?', { again: () => showLive(null) });
    return;
  }
  if (u && demoCame) {                                 // a board of their own: the demo that came by itself goes
    demoCame = false;
    winOf(null)?.hide();
  }
  const wiz = desk.get('connect');
  const midway = background && !!wiz && !wiz.root.hidden && app.troubleFor !== u && app.port !== u?.port;
  if (!midway) {
    wiz?.hide();
  }
  app.cur = u ?? null;
  app.view = u ? 'unit' : 'demo';
  const w = boardWin(u);
  w.show();
  fillBoard(u);
  w.front();
  if (u?.online && !BOARDS[u.build].keys) {         // the e-paper's picture takes no touch
    offerTip(w, u);
  }
  renderBar();
  desk.layout();
  if (midway) {
    return;
  }
  if (top && !w.open) {                                // its panel out: a hand is there, the page stays
    scrollTo({ top: 0, behavior: 'smooth' });
  } else {
    w.root.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  }
}

/* the demo with its panel out: the link's press */
async function tryDemo() {
  demoCame = false;
  await showLive(null);
  const w = winOf(null);
  if (!w || w.root.hidden || !boards.roomy) {          // a narrow page: its picture alone, SETTINGS is under it
    return;
  }
  w.quiet = false;
  if (w.open) {
    boards.sight(w);
  } else {
    await boards.turn(w, true);
  }
}

/* and by itself, for a visitor with no board: behind a link nobody found it. after the map, and the page stays where it
 * is. not while a board is being connected */
async function demoComes() {
  const wanted = () => !app.units.length && !app.busy && (desk.get('connect')?.root.hidden ?? true) && (winOf(null)?.root.hidden ?? true);
  if (!wanted() || !(await heroUp()) || !wanted()) {
    return;
  }
  demoCame = true;
  const w = boardWin(null);
  w.quiet = true;
  app.view = 'demo';
  w.show();
  fillBoard(null);
  renderBar();
  desk.layout();
  if (boards.roomy) {
    await boards.turn(w, true);
  }
}

/* the first board in this browser: a word that the screen here is the board's, for a little while */
function offerTip(w, u) {
  try {
    if (localStorage.getItem('owlos.tip')) {
      return;
    }
    localStorage.setItem('owlos.tip', '1');
  } catch (e) {
    console.warn(e);
  }
  const tip = document.createElement('div');
  tip.className = 'tip';
  tip.textContent = 'Control your board from here: touch this screen';
  w.q('.main').prepend(tip);
  const gone = () => tip.remove();
  setTimeout(gone, 20000);
  u.screen.canvas.addEventListener('pointerdown', gone, { once: true });
}

/* --- all your boards at once: every window open, and what goes for all of them --- */

async function showAll() {
  for (const u of app.units) {
    const w = winOf(u);
    if (!w || w.root.hidden) {
      await showLive(u);
    }
  }
  app.view = 'all';
  app.cur = null;
  const olds = here().filter((u) => older(u.version, follows(u)));
  const old = olds.length;
  const targets = [...new Set(olds.map(follows))];     // the stable, a beta, or both on one cable
  const to = targets.length === 1 ? ` TO ${targets[0]}` : '';
  const colours = here().length ? [...new Set(here().flatMap((u) => u.screen.themes))] : THEMES;   // each board's own: a tube board has three
  const w = desk.get('all') ?? desk.make('all', 'On every board', { onClose: () => renderBar() });
  w.body.innerHTML = `<div class="pane common"><div class="field"><span>Look</span><div class="chips">${LOOKS.map((l) => `<button class="chip" data-every="look=${l}">${l.toUpperCase()}</button>`).join('')}</div></div>
    <div class="field"><span>Colours</span><div class="chips">${colours.map((t) => `<button class="chip" data-every="theme=${t}">${t.toUpperCase()}</button>`).join('')}</div></div>
    ${old ? `<button class="btn quiet updateall">UPDATE ${old === 1 ? 'THE OLD ONE' : `ALL ${old}`}${to}</button>` : ''}</div>`;
  w.body.querySelectorAll('[data-every]').forEach((el) => {
    el.addEventListener('click', () => term.run(`set ${el.dataset.every} --all`));
  });
  w.q('.updateall')?.addEventListener('click', updateAll);
  w.show();
  renderBar();
}

/* --- start --- */

/* a board's screen on the page's view now: told by an observer, so one scrolled away is not drawn. drawn till told.
 * every board's twin was drawn at 15 frames a second while its window was open, off the view too, a 1280x800 one
 * 4 MB a frame (the 2026-11-27 review) */
const inSight = new WeakMap();
const sightWatch = 'IntersectionObserver' in window
  ? new IntersectionObserver((seen) => {
    for (const e of seen) {
      inSight.set(e.target, e.isIntersecting);
    }
  })
  : null;

function inView(canvas) {
  if (!sightWatch) {
    return true;
  }
  if (!inSight.has(canvas)) {
    inSight.set(canvas, true);
    sightWatch.observe(canvas);
  }
  return inSight.get(canvas);
}

/* --- how it works: the chain from a plane to the board (scene.js), the demo's sky over the demo's ground, in a window
 * over the map. Its link is beside Previous page; the picture is made when the window first opens, and draws only
 * while it is seen. A click on anything in it says what it is --- */

let scene = null, sceneComing = null;              // scene.js and relief.js come when the window first opens

function howWin() {
  heroUp();                                            // it is on the board in the picture
  let w = desk.get('how');
  if (!w) {
    w = desk.make('how', 'How it works', { className: 'wide how', onClose: () => closeInfo() });   // a window of the page: dragged anywhere
    w.body.innerHTML = `<div class="sky"><canvas id="scene" role="img" aria-label="Planes and a helicopter send their position by radio. Volunteers' antennas catch it and pass it to the network's servers. The planes around your home come through your router and over WiFi to your board's screen."></canvas>
      <p id="hint">Click anything in the picture</p><aside id="info" hidden></aside></div>
      <ol class="legend">
        <li><b>The plane</b> says where it is: ADS-B, 1090 MHz</li>
        <li><b>A volunteer's antenna</b> catches the signal</li>
        <li><b>The network</b>: adsb.lol, adsb.fi or Flightradar24</li>
        <li><b>Your router</b>: the planes come home over WiFi</li>
        <li><b>Your board</b> draws them on its own screen</li>
      </ol>`;
  }
  w.show($('howopen'));
  if (!w.at && !desk.flat()) {                         // first over the map, where the picture stood; dragged from there
    const box = $('skymapbox').getBoundingClientRect(), d = desk.el.getBoundingClientRect();
    w.at = { x: Math.max(0, (desk.el.clientWidth - w.root.offsetWidth) / 2), y: box.top - d.top + 12 };
    w.place();
    desk.layout();
  }
  w.front();
  w.root.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
  if (!sceneComing) {
    sceneComing = Promise.all([import('./scene.js'), import('./relief.js')]).then(([{ startScene }, { loadRelief }]) => {
      scene = startScene($('scene'), () => (hero.drawn ? hero.raw : null), showInfo);
      loadRelief().then((fn) => scene.setRelief(fn)).catch((e) => console.warn(e));
    }).catch((e) => {
      console.warn(e);
      sceneComing = null;                               // not come: the next open asks again
    });
  }
  return w;
}

function describe(id) {
  const { kind, thing, count } = scene.about(id);
  if (kind === 'plane' && !thing) {
    return { title: 'Gone', what: 'It has left the sky here', facts: [], text: 'Planes come and go: this one flew out of range.' };
  }
  if (kind === 'plane' || kind === 'heli') {
    return {
      title: thing.name, what: thing.live ? `${thing.type}, in the air right now` : `${thing.type}, in the demo sky`,
      facts: [['Height', thing.feet], ['Speed', `${thing.knots} kt`], ['Course', thing.course], ['Squawk', thing.squawk]],
      text: kind === 'heli'
        ? 'A helicopter with ADS-B sends the same signal as a plane.'
        : 'It sends this by itself, about twice a second, on 1090 MHz. Nobody asks it, and anyone with an antenna can hear it.',
    };
  }
  if (kind === 'receiver') {
    return {
      title: 'A volunteer\'s antenna', what: 'On a roof, somewhere near you',
      facts: [['Heard here', `${fmt(thing.heard)} messages`], ['Reach', 'line of sight, often hundreds of km'], ['Made of', 'an antenna, a USB receiver, a small computer']],
      text: 'It passes on what it hears, and the network puts it together with all the other antennas. You can build one too.',
    };
  }
  if (id === 'server') {
    return {
      title: 'The network', what: 'adsb.lol, adsb.fi, or Flightradar24 with a key',
      facts: [['In', `${fmt(count.into)} from the antennas`], ['Out', `${fmt(count.out)} answers`]],
      text: 'IN: what every antenna heard. The network makes one picture of the sky out of it. OUT: only what someone asked for, the planes around one point.',
    };
  }
  if (id === 'router') {
    return {
      title: 'Your router', what: 'The one you already have',
      facts: [['Asks', 'every few seconds'], ['For', 'the planes around your home']],
      text: 'Nothing to set up on it. The board joins your WiFi the way a phone does.',
    };
  }
  if (id === 'home') {
    return {
      title: 'Your home', what: 'The middle of your radar',
      facts: [['Set on', 'the touch screen, or from this page']],
      text: 'Tell the board where you live, by a town, a postcode or a point, and it shows the planes around it.',
    };
  }
  if (id === 'board') {
    return {
      title: 'Your board', what: 'A small ESP32 with a touch screen',
      facts: [['Boards', `${Object.keys(BOARDS).length} to pick from`], ['Screens', '1.28" round to 5"'], ['Needs', 'a USB cable, once']],
      text: 'It draws the planes itself, on its own screen. Your computer can go to sleep.',
      action: 'serial' in navigator,
    };
  }
  return {
    title: 'Another board', what: 'At a neighbour\'s, or in your kitchen',
    facts: [],
    text: 'Every board asks for itself, so you can have as many as you like.',
  };
}

function infoBody(i) {
  return `<h3>${esc(i.title)}</h3><p class="what">${esc(i.what)}</p>
    ${i.facts.length ? `<dl class="facts" id="infofacts">${i.facts.map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('')}</dl>` : ''}
    <p>${esc(i.text)}</p>`;
}

let infoId = null;

function closeInfo() {
  infoId = null;
  if ($('info')) {
    $('info').hidden = true;
  }
  scene?.clear();
}

function showInfo(id, at) {
  $('hint').hidden = true;
  if (!id) {
    closeInfo();
    return;
  }
  infoId = id;
  const box = $('info');
  const i = describe(id);
  box.innerHTML = `<button class="x" aria-label="close">x</button>${infoBody(i)}${i.action ? '<button class="btn" id="infogo">CONNECT A DEVICE</button>' : ''}`;
  box.hidden = false;
  box.querySelector('.x').addEventListener('click', closeInfo);
  box.querySelector('#infogo')?.addEventListener('click', () => {
    closeInfo();
    desk.get('how')?.hide();                           // the connect window comes where this one was
    addBoard();
  });
  const wrap = box.parentElement;
  const left = at.x + 330 > wrap.clientWidth ? at.x - 326 : at.x + 16;
  box.style.left = `${Math.max(8, left)}px`;
  box.style.top = `${Math.max(8, Math.min(at.y - 30, wrap.clientHeight - box.offsetHeight - 8))}px`;
}

setInterval(() => {
  const list = $('infofacts');
  if (infoId && list) {
    list.innerHTML = describe(infoId).facts.map(([k, v]) => `<dt>${k}</dt><dd>${esc(v)}</dd>`).join('');
  }
}, 500);

addEventListener('keydown', (e) => {
  if (e.key === 'Escape' && infoId) {
    closeInfo();
  }
});

$('howopen').addEventListener('click', (e) => {
  e.preventDefault();
  howWin();
});

function tickAll(now) {
  requestAnimationFrame(tickAll);
  // the demo's screen: in its own window, or on the board in the picture of how it works
  const inHow = !!scene && scene.isShown();
  if (hero.m && (inHow || (hero.canvas.isConnected && !winOf(null)?.root.hidden && inView(hero.canvas)))) {
    hero.frame(now);
  }
  for (const u of app.units) {
    const shown = u.screen.canvas.isConnected && !winOf(u)?.root.hidden && inView(u.screen.canvas);
    if (u.screen.m && shown) {
      u.screen.frame(now);
    }
  }
}

/* a board back on its cable. the browser's connect event mostly tells, but once, a CH340 on a bad cable,
 * it did not come: the port was there, connected and closed. so the page looks for itself too. a board
 * that does not answer is left alone for a while: each try is 7 seconds of asking */
async function lookForReturns() {
  if (app.busy || app.settling) {
    return;
  }
  for (const u of app.units) {
    if (!u.online && u.port?.connected && !u.port.readable && Date.now() > (u.nextLook ?? 0)) {
      u.nextLook = Date.now() + 30000;
      try {
        const { unit } = await tryPort(u.port);
        if (unit) {
          say(`${unit.name} is back`, 'dim');
          showLive(unit, { top: true, background: true });
        }
      } catch (e) {
        console.warn(e);
        say(`${u.name}: ${e.message}`, 'page', u.port);
      }
    }
  }
}

/* the boards this browser knows come back as they were, and those on a cable it may use connect by
 * themselves, with no window: the browser remembers the ports it was allowed */
async function comeBack() {
  let kept = [];
  try {
    kept = JSON.parse(localStorage.getItem(KEPT) ?? '[]');
  } catch (e) {
    console.warn(e);
  }
  for (const k of kept) {
    if (BOARDS[k.build] && /^[0-9a-f]{12}$/i.test(k.mac ?? '')) {   // one kept by a page before the READY check: its MAC in shape
      addUnit(k);
    }
  }
  renderBar();
  if (!('serial' in navigator)) {
    return;
  }
  // first of all: a board plugged in while the others are being asked comes too
  navigator.serial.addEventListener('connect', async (e) => {
    await wait(800);
    try {
      const { unit } = await tryPort(e.target);
      if (unit) {
        showLive(unit, { top: true, background: true });
      }
    } catch (err) {
      console.warn(err);
    }
  });
  // all at once: one board that does not answer must not keep the others waiting 7 seconds each
  const ports = await navigator.serial.getPorts();
  await Promise.all(ports.map(async (port) => {
    try {
      await tryPort(port);
    } catch (e) {
      console.warn('a remembered port', e);
      if (e.message === LOW_POWER) {
        trouble('A board does not start', `${LOW_POWER}.`);
      } else if (e.notOpened) {
        trouble('A port of your boards did not open', `${e.message}.`);
      }
    }
  }));
  for (const u of here()) {
    await showLive(u, { top: true, background: true });
  }
  setInterval(lookForReturns, 3000);
}

$('try').addEventListener('click', tryDemo);
if ('serial' in navigator) {
  $('connect').addEventListener('click', () => addBoard());
} else {
  $('connect').hidden = true;
  $('cablenote').textContent = 'Connecting a board needs Chrome or Edge on a computer. Here you can look around.';
}

fetch('version.json').then((r) => r.json()).then(async (v) => {
  newest = v.version;
  renderBar();
  const b = typeof v.beta === 'string' && /^[0-9]+(\.[0-9]+)*$/.test(v.beta) ? v.beta : '';
  if (b) {                                             // a beta: the boards it was built for are in fw/versions.json
    const j = await (await fetch('fw/versions.json', { cache: 'no-cache' })).json();
    if (j?.beta?.version === b && Array.isArray(j.beta.boards)) {
      betaBoards = j.beta.boards;
      const st = Array.isArray(j.versions) ? j.versions.find((x) => x.version === newest) : null;
      stableBoards = Array.isArray(st?.boards) ? st.boards : null;
      beta = b;
      renderBar();
    }
  }
}).catch((e) => console.warn(e));
setInterval(showStates, 10000);                        // an answer that stopped coming shows by itself
startStats(BOARDS, desk);                              // the boards out there, when our server answers: a window of its own
/* how it grew: a window at the bottom, from CHANGES.md, fw/versions.json, history.txt. after all the rest has come */
const grown = () => import('./history.js').then((m) => m.startHistory(BOARDS, CHIP_NAME, desk)).catch((e) => console.warn(e));
const loaded = new Promise((done) => {
  if (document.readyState === 'complete') {
    done();
  } else {
    addEventListener('load', done, { once: true });
  }
});
async function settled() {
  await loaded;
  await new Promise((go) => {
    if ('requestIdleCallback' in window) {
      requestIdleCallback(go, { timeout: 4000 });
    } else {
      setTimeout(go, 1500);
    }
  });
}
settled().then(grown);
setInterval(() => reportCable(here().length), 5 * 60000);   // how many are on this page's cable, when allowed
requestAnimationFrame(tickAll);
twinsAsked.then(comeBack).then(settled).then(demoComes).catch((e) => console.warn(e));   // which versions' radars there are, then the boards, or the demo
