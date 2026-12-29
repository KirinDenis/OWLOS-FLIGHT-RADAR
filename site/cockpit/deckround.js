// The cockpit of the 1.28" round: its screen is a round instrument, so it stands in the panel as one, the picked plane's own
// six round it, as a pilot has them, all the time: nothing has to slide out for it. No light to dim and no LED on this board:
// what a CYD's light says, here the rim of the glass says.
import { ONE, PANELS, says, stand as board, LINKS as TIES, SETTINGS as ALL, toggle, rocker, title } from './deck.js';
import { moved, chooser, fewer, nearest, time, measures, inTurn, heavens, stars, tiles, LINKS as SAME } from './deckwin.js';
import { far, up, mapIs, mapped, planes, dress, radar, maplight } from './deck28.js';
import { PLATES } from './plates.js';

export const WINDOWS = ['RADAR', 'MAP', 'WEATHER', 'SKY', 'DESK'];
export const HOME = { RADAR: 'radar', MAP: 'map', CLASSIC: 'maplight', WEATHER: 'meteo', SKY: 'sky', DESK: 'desk' };

const by = (id) => PANELS.flight.find((c) => c.id === id);

// two plates in the stand, each with a bite where the round glass is
const WIDE = 92;
const { stand } = PLATES;
const bite = (x) => ({ x, y: 82.5, r: 85.2 });
export const BESIDE = {
  left: { x: stand.x, y: 0, w: WIDE, h: 165, bite: bite(stand.w / 2) },
  right: { x: stand.x + stand.w - WIDE, y: 0, w: WIDE, h: 165, bite: bite(WIDE - stand.w / 2) },
};
const LETTERS = { kind: 'letters', out: true };
// six in two columns, a name over each
const COL = 27;
const ROW = [32, 83, 134];
const at = (id, x, i, name, more) => [title(name, x - 22, x + 22, ROW[i] - 25), { ...by(id), x, y: ROW[i], r: 21.5, ...more }];
const left = [
  { ...LETTERS, id: 'f_name', x: 68, y: 10, n: 7, name: 'FLIGHT', under: true, dx: -1, says: 'whose instruments these are: the plane picked on the glass, or if none is, the nearest in the air' },
  ...at('f_speed', COL, 0, 'SPEED'),
  ...at('f_horizon', COL, 1, 'HORIZON'),
  ...at('f_alt', COL, 2, 'ALTITUDE'),
  { ...LETTERS, id: 'f_squawk', x: 68, y: 155, n: 4, name: 'SQUAWK', dx: -1, says: 'the four figures it was told to send: 7500, 7600 and 7700 are cries for help' },
];
const right = [
  { ...LETTERS, id: 'f_type', x: 24, y: 10, n: 4, name: 'TYPE', under: true, dx: 1, says: 'what kind of plane it is, as the towers write it' },
  ...at('f_heading', WIDE - COL, 0, 'HEADING'),
  ...at('f_from', WIDE - COL, 1, 'FROM HOME', { kind: 'rose', id: 'f_from', from: 90, speed: '07', out: true, says: 'which way to look for it from home, and how far, in the unit of RANGE' }),
  ...at('f_climb', WIDE - COL, 2, 'CLIMB'),
  { ...LETTERS, id: 'f_reg', x: 24, y: 155, n: 6, name: 'REGISTRATION', dx: 3, says: 'its own number, painted on its tail' },
];

// beside them all, what they are measured in
const hands = [
  ...chooser(WINDOWS, 'what is on the glass: one of its windows, or the desk they stand on. The panel under it goes along'),
  title('MEASURED IN', 5, 83, 82),
  toggle('distance', 17, 124, 'DISTANCE', ['KM', 'NM', 'MI'], 'distance', 'kilometres, nautical miles or miles'),
  rocker('altitude', 42, 124, 'ALTITUDE', ['FEET', 'METRES'], 'altitude', 'feet or metres'),
  toggle('f_speed_unit', 66, 124, 'SPEED', ['KNOTS', 'KM/H', 'MPH'], 'speed', 'knots, kilometres an hour or miles an hour'),
];

// its map turns as its scope does, so MAP IS stands behind the planes
const map = [...mapIs(297), ...nearest(352, 453, { FLIGHT: 7, HEIGHT: 5, AWAY: 4 })];
const bays = {
  /* --- a window's: all of what works in it, and nothing else --- */
  radar,
  map: [...far, ...up, ...mapped, ...planes, ...map],
  maplight: maplight(...up, ...map),
  meteo: PANELS.meteo,
  sky: [...heavens(8), ...stars(233), ...dress],
  desk: [...tiles(8, WINDOWS.filter((w) => w !== 'DESK')), ...nearest(110, 268), ...time(274, 319, 21), ...dress],

  /* --- the whole board's --- */
  screen: [
    ...inTurn(8, 'RADAR or MAP'),
    title('THE GLASS', 216, 319),
    moved(ONE.flip, 245),
    moved(ONE.touch, 292, { says: 'align the touch' }),
    ...dress,
  ],
  units: measures,
  alarm: [
    title('LIGHT UP FOR', 8, 190),
    ...[0, 1, 2, 3, 4, 5, 6].map((i) => ({ ...ONE[`arm${i}`], says: 'the alert of that name lights, here and round the rim of the glass' })),
    title('WEATHER WARNS OF', 8, 190, 60.5),
    ...[0, 1, 2, 3].map((i) => ONE[`warn${i}`]),
    title('NEAR IS', 202, 262),
    ONE.led_near,
    ONE.near_unit,
    title('ON THE GLASS', 274, 384),
    rocker('led_screen', 298, 62, 'THE RIM', ['ON', 'OFF'], 'led_screen', 'the rim of the glass lights in the alert\'s own colour'),
    moved(ONE.led_hold, 343),
    title('TEST', 396, 453),
    { ...ONE.test, set: '', says: 'every alert of this cockpit lights while it is held: a dead lamp is seen at once' },
  ],
  data: PANELS.data.map((c) => (c.id === 'typing' ? { ...c, h: 66, lines: c.lines.filter(([n]) => n !== 'SHIPS AT'), set: 'ssid pass home watch forget', says: 'the four things that take letters: on your own keyboard, seen in the window' } : c)),
  board: [
    title('THIS BOARD', 8, 72),
    { ...ONE.hours, x: 40, rows: [['NAME', 'ROUND', ''], ['VERSION', '0.19', ''], ['HOURS', '00088', '']] },
    title('MEMORY', 82, 150),
    moved(ONE.memory, 116, { r: 31 }),
    title('FRAMES', 160, 228),
    moved(ONE.fps, 194, { r: 31 }),
    ...time(238, 306, 31),
    title('FIRMWARE', 316, 453),
    moved(ONE.version, 338),
    moved(ONE.flash, 380),
    moved(ONE.forget, 424),
  ],
};

export const DECK = { says, stand: [{ ...board, says: 'the live twin of the 1.28" round, the same as without the settings: its touch works too' }], left, right, hands, pick: fewer(), ...bays };
export const BAYS = Object.keys(bays);
export const FREE = 74;                                // KB, about what a C3 has left with the radar on it

export const LINKS = [
  ...TIES.filter(([from]) => !['night', 'altitude', 'distance', 'f_speed_unit'].includes(from)),
  ...SAME,
  ['range', ['to_here'], 'one for RADAR and MAP'],
  ['names', ['map'], 'turned, it puts MAP in: the names are the map\'s'],
  ['cards', ['map'], 'turned, it puts MAP in: a card is seen over a map'],
  ['beam_step', ['sweep'], 'put in, it lights the beam if that was OFF'],
  ['distance', ['range', 'near_unit', 'f_from'], 'RANGE, NEAR IS and how far the plane is are counted in it'],
  ['altitude', ['f_alt', 'f_climb'], 'ALTITUDE and CLIMB change their scales with it'],
  ['f_speed_unit', ['f_speed'], 'the dial\'s scale and the plane\'s card on the glass change together'],
  ['twin', ['f_name', 'f_type', 'f_reg', 'f_squawk', 'f_speed', 'f_horizon', 'f_alt', 'f_heading', 'f_from', 'f_climb'], 'a plane picked on the glass: the instruments round it are that plane\'s'],
  ['led_screen', ['twin'], 'the rim lights with an alert, only while this is ON'],
];

export const SETTINGS = [...ALL, 'theme', 'map_look', 'names', 'labels', 'cards', 'frames', 'type', 'block', 'autopilot', 'vectors', 'sweep', 'beam_step', 'clock', 'lost', 'conflict',
  'led', 'led_near', 'led_screen', 'led_hold', 'touch'];
