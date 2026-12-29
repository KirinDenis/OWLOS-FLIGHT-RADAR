// The cockpit of the 7" Waveshare: its windows have a side of their own and three looks, its desk a map, day and night.
import { ONE, PANELS, says, stand, LINKS as TIES, SETTINGS as ALL, toggle, rocker, breaker, key, title, caption } from './deck.js';
import { moved, gauge, chooser, keys, range, mapUp, shown as breakers, heights, ship, measures, inTurn, heavens, LINKS as SAME, PICKS } from './deckwin.js';

export const WINDOWS = ['RADAR', 'MAP', 'SHIPS', 'WEATHER', 'SKY', 'SCAN', 'DESK'];
// each window's own panel; the desk has two, as there is a 3D map on it or not
export const HOME = { RADAR: 'radar', MAP: 'map', SHIPS: 'ships', WEATHER: 'meteo', SKY: 'sky', SCAN: 'scan', DESK: 'desk', DESK3D: 'desk3d' };

const DESK = ['AUTO', 'DAY', 'DUSK', 'NIGHT'];
const DESK_SAYS = ['the light on the desk\'s own map goes by the sun over home', ...['as by day', 'as at sunset', 'as by night'].map((s) => `the light on the desk's own map: always ${s}`)];

// what is the whole board's, and always works: the window on the screen, how bright it is
const hands = [
  ...chooser(WINDOWS, 'what is on the board\'s screen: one of its windows, or the desk they stand on. The panel under it goes along'),
  title('BRIGHTNESS', 5, 83, 82),
  moved(ONE.backlight, 13),
  moved(ONE.night, 41),
  rocker('dimming', 73, 117, 'DIMS BY', ['GPIO 6', 'PICTURE'], 'dimming', 'PICTURE: all of the screen is drawn darker, on any board. GPIO 6: the light itself, only with a wire soldered there'),
  caption('check', 72, 147, ['CHECK', 'GPIO 6'], '#ffa726', 'the light is turned down on GPIO 6. Nothing changes on the board? No wire is soldered there: put DIMS BY at PICTURE', 23),
];

const beside = (id) => PANELS.meteo.find((o) => o.id === id);

// a thing that is on several panels stands on all of them at the same place
const HOW = title('THE PICTURE', 8, 84);
const look = { ...toggle('look', 25, 62, 'LOOK', ['CLASSIC', 'DIGITAL', 'SOFT'], 'tube_look', 'how it is drawn: as a tube of old, in blocks, or soft. One for all the windows that have it'), lamps: '#35e35a' };
const side = rocker('side', 72, 62, 'SIDE', ['OUT', 'AWAY'], 'side', 'the instruments at the right of this window, or the picture all the way across');
const far = range(90, 'how far it looks. One for RADAR, MAP, SHIPS and the desk');
const up = mapUp(156);
const shown = breakers(226);
const drawn = (...more) => [
  title('SHOWN', 214, 288),
  shown('map', 0, 0, 'MAP', 'map', 'OpenStreetMap under it'),
  shown('labels', 1, 0, 'LABELS', 'tube_labels', 'the names beside them'),
  shown('lines', 2, 0, 'LINES', 'tube_lines', 'a line ahead of each: where it will be'),
  shown('rings', 0, 1, 'RINGS', 'tube_rings', 'the circles that say how far'),
  ...more,
];
const parked = shown('ground', 1, 1, 'ON GROUND', 'ground', 'planes parked or taxiing');
const behind = (what, says) => [
  title(what, 294, 340),
  { kind: 'slider', id: 'behind', x: 310, y: 62, h: 66, name: '', steps: ['CLEAR', 'FAINT', 'NONE'], at: 1, set: 'tube_behind', says },
];
const beam = [
  title('BEAM', 346, 396),
  { kind: 'knob', id: 'beam', x: 371, y: 66, r: 11, far: 20.5, steps: ['SLOW', 'MEDIUM', 'FAST'], at: 1, step: 60, cap: 2.8, set: 'tube_speed', says: 'how fast it goes round' },
];
const scale = (id, x, steps, step, says) => ({ kind: 'knob', id, x, y: 90, r: 7, far: 14.5, steps, at: 0, step, cap: 2.7, name: '', set: id, says });
const bays = {
  /* --- a window's: all of what works in it, and nothing else --- */
  radar: [
    HOW, look, side, ...far, ...up, ...drawn(parked), ...behind('SHIPS BEHIND', 'the ships behind the planes'), ...beam,
    ...heights,
  ],
  map: [
    HOW,
    rocker('map_light', 25, 62, 'MAP IS', ['DARK', 'LIGHT'], 'map_look', 'at night, or in OpenStreetMap\'s own colours'),
    side, ...far, ...up, ...drawn(parked), ...behind('THE OTHERS', 'the ships behind the planes, or the planes behind the ships'),
    title('WHAT IS ON IT', 346, 396),
    rocker('map_ships', 371, 62, '', ['PLANES', 'SHIPS'], 'map_ships', 'the planes or the ships'),
  ],
  ships: [HOW, look, side, ...far, ...up, ...drawn(), ...behind('PLANES BEHIND', 'the planes behind the ships'), ...beam],
  meteo: [
    HOW, look, side,
    title('TEMPERATURE', 90, 140), { ...beside('t_dial'), x: 115, y: 40, r: 22 }, scale('temp', 115, ['AUTO', 'C', 'F'], 52, 'AUTO is home\'s own country'),
    title('PRESSURE', 146, 196), { ...beside('baro'), x: 171, y: 40, r: 22 }, scale('pressure', 171, ['AUTO', 'HPA', 'MMHG', 'INHG'], 52, beside('pressure').says),
    title('WIND', 202, 252), { ...beside('rose'), x: 227, y: 40, r: 22 }, scale('wind', 227, ['AUTO', 'KM/H', 'M/S', 'MPH', 'KT'], 50, beside('wind').says),
    title('RAIN', 258, 308), { ...beside('rain_tube'), x: 283, y: 41, h: 46 }, scale('rain', 283, ['AUTO', 'MM', 'IN'], 52, 'millimetres or inches'),
    title('HUMIDITY', 314, 360), { ...beside('humid'), x: 337, y: 62, r: 21 },
    title('THE AIR', 366, 418), ...['aqi', 'uv', 'gamma_now'].map((id, i) => ({ ...beside(id), x: 373.5 + 15.5 * i })),
    title('SHOW', 424, 453),
    ...['DIAL', 'PRESS'].map((n, i) => key(`page${i}`, 438.5, 45 + 32 * i, n, 'wxpage', 'what the window WEATHER shows: the dial, or the pressure\'s graph', { on: i === 0, small: true })),
  ],
  sky: [
    HOW, look, side,
    title('YOU FACE', 90, 150),
    { ...ONE.up, id: 'face', star: true, set: 'dome_up', x: 120, y: 43, r: 24, kx: 120, ky: 83, under: true, says: 'turn it and the stars on the screen turn with it, as a star chart in the hand: what is before you stands at the bottom; press the knob for NORTH' },
    title('SHOWN', 156, 230),
    ...[['sky_names', 'NAMES', 'what the stars and the planets are called'], ['sky_figures', 'FIGURES', 'the lines of the constellations'], ['sky_rings', 'RINGS', 'how high over the horizon']]
      .map(([id, name, says], i) => ({ ...breaker(id, 168 + 25 * i, 60, name, id, says), words: ['ON', 'OFF'], at: 0 })),
    ...heavens(236),
  ],
  scan: [HOW, look, side],
  desk: [
    HOW,
    ...DESK.map((n, i) => key(`desk${i}`, 19 + 24 * (i % 2), 46 + 34 * Math.floor(i / 2), n, 'desk_light', DESK_SAYS[i], { on: i === 0, small: true })),
    rocker('desk_bare', 72, 62, 'WINDOWS', ['SHOWN', 'AWAY'], 'desk_bare', 'the little windows on the desk, or the map alone. The same as a tap on the map'),
    ...far,
  ],
  desk3d: [
    HOW,
    caption('is3d', 30, 62, ['3D MAP', 'IS ON IT'], '#35e35a', 'the picture sent from this site: it has its own light', 34),
    rocker('desk_bare', 72, 62, 'WINDOWS', ['SHOWN', 'AWAY'], 'desk_bare', 'the little windows on the desk, or the map alone. The same as a tap on the map'),
    ...far,
  ],

  /* --- what is picked in it --- */
  flight: PANELS.flight,
  ship,

  /* --- the whole board's --- */
  screen: [
    title('COLOUR', 8, 120),
    { kind: 'hues', id: 'theme', x: 64, y: 70, r: 14, far: 25, steps: ['SCI-FI', 'EMERALD', 'AMBER'], colors: ['#8fe3ff', '#5dff7a', '#ffb53a'], at: 0, step: 45, set: 'theme', says: 'one of the board\'s three colours: its lamp lights' },
    ...inTurn(130),
    title('MOUNTED', 342, 453),
    rocker('flip', 397.5, 62, '', ['NORMAL', 'FLIPPED'], 'flip', 'mounted upside down?'),
  ],
  units: measures,
  alarm: [
    title('LIGHT UP FOR', 8, 218),
    ...['arm0', 'arm1', 'arm2', 'arm3', 'arm4', 'arm5', 'arm6'].map((id) => ONE[id]).map((c, i) => moved(c, 27 + 28.6 * i, { set: 'light', says: 'the alert of that name lights here, and the lamp at the side of the board\'s windows' })),
    title('WEATHER WARNS OF', 8, 218, 60.5),
    ...['warn0', 'warn1', 'warn2', 'warn3'].map((id) => ONE[id]).map((c, i) => moved(c, 70 + 28.6 * i)),
    title('NEAR IS', 226, 280),
    moved(ONE.led_near, 253),
    moved(ONE.near_unit, 253),
    title('THE LAMP', 286, 332),
    toggle('led_hold', 303, 62, 'STAYS TILL', ['TOUCHED', '10 SECONDS', 'IT ENDS'], 'led_hold', 'how long an alert stays lit'),
    title('TEST', 338, 364),
    { kind: 'push', id: 'test', x: 351, y: 62, name: 'HOLD', small: true, set: '', says: 'every alert of this cockpit lights while it is held: a dead lamp is seen at once' },
    title('WATCHED', 370, 453),
    { kind: 'flaps', id: 'watched', x: 412, y: 62, rows: 4, cells: [8, 8], heads: ['FLIGHT', 'IS'], set: 'watch', says: 'the flights you follow and where each is; press it to type them' },
  ],
  data: [
    ...PANELS.data.filter((c) => !c.id.startsWith('ask')),
    ...['PLANES', 'SHIPS', 'WEATHER', 'MAP'].map((n, i) => ({ ...PANELS.data.find((c) => c.id === 'ask0'), id: `ask${i}`, y: 27 + 21.5 * i, name: n, at: 0 })),
  ],
  board: [
    title('THIS BOARD', 8, 66),
    { ...ONE.hours, rows: [['NAME', 'WAVE7', ''], ['VERSION', '0.19', ''], ['HOURS', '00312', '']] },
    title('MEMORY', 74, 190),
    gauge('memory', 103, 27, 'KB FREE', 'INSIDE', ['0', '40', '80', '120', '160'], 'the chip\'s own memory, the fast one'),
    gauge('psram', 161, 27, 'MB FREE', 'BESIDE IT', ['0', '2', '4', '6', '8'], 'the memory beside the chip, for the maps and the pictures'),
    title('FRAMES', 198, 254),
    gauge('fps', 226, 26, 'A SECOND', '', ['0', '10', '20', '30', '40', '50'], 'how fast it draws', { at: 0.6 }),
    title('TIME, UTC', 262, 318),
    { ...ONE.utc, x: 290 },
    title('FIRMWARE', 340, 453),
    moved(ONE.version, 360),
    moved(ONE.flash, 394),
    moved(ONE.forget, 428),
  ],
};

export const DECK = { says, stand: [{ ...stand, says: 'the live twin of the 7" Waveshare, the same as without the settings: its touch works too' }], hands, pick: keys, ...bays };
export const BAYS = Object.keys(bays);

export const LINKS = [
  ...TIES,
  ...SAME,
  PICKS,
  ['look', ['to_here'], 'one for all of RADAR, SHIPS, WEATHER, SKY and SCAN'],
  ['range', ['to_here'], 'one for all of RADAR, MAP, SHIPS and the desk'],
  ['dimming', ['backlight', 'night'], 'at GPIO 6 without the wire neither slider works'],
  ['sun', ['night'], 'it goes under: the board goes by NIGHT'],
];

export const SETTINGS = [...ALL, 'theme', 'map_ships', 'map_look', 'side', 'backlight', 'night', 'dimming', 'desk_light', 'desk_bare', 'tube_look', 'tube_labels', 'tube_lines', 'tube_rings', 'tube_speed', 'tube_behind',
  'dome_up', 'sky_names', 'sky_figures', 'sky_rings', 'light', 'led_near', 'led_hold', 'ships'];
