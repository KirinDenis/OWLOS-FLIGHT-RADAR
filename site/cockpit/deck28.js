// The cockpit of the 2.8" CYD and of the boards like it. The 3.5" (deck35.js) and the round (deckround.js) take most of it.
import { ONE, PANELS, says, stand, LINKS as TIES, SETTINGS as ALL, toggle, rocker, title } from './deck.js';
import { moved, gauge, chooser, keys, range, mapUp, shown, heights, nearest, ships, fleet, time, ship, measures, inTurn, heavens, stars, channels, tiles, LINKS as SAME, PICKS } from './deckwin.js';

export const WINDOWS = ['RADAR', 'MAP', 'SHIPS', 'WEATHER', 'SKY', 'SCAN', 'DESK'];
// each window's own panel; MAP has two: the dark map has names of its own, the light one is printed with them
export const HOME = { RADAR: 'radar', MAP: 'map', CLASSIC: 'maplight', SHIPS: 'ships', WEATHER: 'meteo', SKY: 'sky', SCAN: 'scan', DESK: 'desk' };

const hands = [
  ...chooser(WINDOWS, 'what is on the board\'s screen: one of its windows, or the desk they stand on. The panel under it goes along'),
  title('BRIGHTNESS', 5, 83, 82),
  moved(ONE.backlight, 21),
  moved(ONE.night, 58),
];

/* --- the windows with planes and ships on them: a block has its place, on every panel that has it --- */

export const far = range(8, 'how far it looks. One for all the windows that have it');
export const up = mapUp(73);
export const mapIs = (x) => [
  title('MAP IS', x, x + 50),
  rocker('map_light', x + 25, 62, '', ['DARK', 'LIGHT'], 'map_look', 'at night, or in OpenStreetMap\'s own colours'),
];
const under = shown(140.5);
const theMap = [
  title('THE MAP', 128, 216),
  under('map', 0, 0, 'MAP', 'map', 'OpenStreetMap under it'),
  { ...under('labels', 0, 1, 'LABELS', 'labels', 'the names beside them. Out: only of the one that is picked'), words: ['ALL', 'PICKED'] },
  moved(ONE.cards, 170),
];
const theirNames = moved(ONE.names, 197);
export const mapped = [...theMap, theirNames];
const about = shown(233.5);
export const planes = [
  title('THE PLANES', 221, 292),
  about('ground', 0, 0, 'ON GROUND', 'ground', 'planes parked or taxiing'),
  about('block', 0, 1, 'DATA BLOCK', 'block', 'climbing and speed too'),
  about('autopilot', 1, 1, 'AUTOPILOT', 'autopilot', 'the height it is set to'),
  moved(ONE.type, 281),
];
const vectors = about('vectors', 1, 0, 'VECTORS', 'vectors', 'a line ahead of each plane: the longer, the faster');
const beside = shown(345);
const beam = [moved(ONE.sweep, 311), beside('clock', 0, 0, 'CLOCK', 'clock', 'the time on the board\'s screen')];
const scope = [
  title('THE SCOPE', 297, 397),
  ...beam,
  beside('beam_step', 0, 1, 'STEPS', 'beam_step', 'planes move as the beam passes'),
  { ...beside('conflict', 0, 0, 'CONFLICT', 'conflict', 'two planes closing turn red'), x: 378 },
  { ...beside('lost', 0, 1, 'LOST', 'lost', 'dim when there is no fresh position'), x: 378 },
];

/* --- how it looks: the whole board's, on SCREEN; and beside the windows that have nothing else to turn --- */

export const dress = [title('COLOURS', 325, 415), moved(ONE.theme, 370), title('FRAMES', 421, 453), moved(ONE.frames, 437, { name: '' })];

export const radar = [...far, ...up, ...mapped, ...planes, vectors, ...scope, ...heights];
export const maplight = (...more) => [...far, ...theMap, ...planes, ...more];

const bays = {
  /* --- a window's: all of what works in it, and nothing else --- */
  radar,
  map: [...maplight(...mapIs(73), ...nearest(297, 453)), theirNames],
  maplight: maplight(...mapIs(73), ...nearest(297, 453)),
  ships: [...far, ...up, ...mapped, ...fleet(221, 292), title('THE SCOPE', 297, 360), ...beam, ...ships(365, 453)],
  meteo: PANELS.meteo,
  sky: [...heavens(8), ...stars(233), ...dress],
  scan: [...channels(8), ...dress],
  desk: [...tiles(8, WINDOWS.filter((w) => w !== 'DESK')), ...nearest(110, 268), ...time(274, 319, 21), ...dress],

  /* --- what is picked in it --- */
  flight: PANELS.flight,
  ship,

  /* --- the whole board's --- */
  screen: [
    ...inTurn(8),
    title('THE GLASS', 216, 319),
    moved(ONE.flip, 234),
    moved(ONE.screen, 268),
    moved(ONE.touch, 301),
    ...dress,
  ],
  units: measures,
  alarm: [
    title('LIGHT UP FOR', 8, 190),
    ...[0, 1, 2, 3, 4, 5, 6].map((i) => ONE[`arm${i}`]),
    title('WEATHER WARNS OF', 8, 190, 60.5),
    ...[0, 1, 2, 3].map((i) => ONE[`warn${i}`]),
    title('NEAR IS', 198, 252),
    moved(ONE.led_near, 225),
    moved(ONE.near_unit, 225),
    title('THE LIGHT', 260, 404),
    moved(ONE.led_hold, 281),
    moved(ONE.led_level, 318),
    moved(ONE.led_screen, 353),
    moved(ONE.led_red, 388),
    title('TEST', 410, 453),
    moved(ONE.test, 431.5),
  ],
  data: PANELS.data,
  board: [
    title('THIS BOARD', 8, 72),
    moved(ONE.hours, 40),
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

export const DECK = { says, stand: [stand], hands, pick: keys, ...bays };
export const BAYS = Object.keys(bays);

export const LINKS = [
  ...TIES,
  ...SAME,
  PICKS,
  ['range', ['to_here'], 'one for all of RADAR, MAP and SHIPS'],
  ['names', ['map'], 'turned, it puts MAP in: the names are the map\'s'],
  ['cards', ['map'], 'turned, it puts MAP in: a card is seen over a map'],
  ['beam_step', ['sweep'], 'put in, it lights the beam if that was OFF'],
  ['sun', ['night'], 'it goes under: the board goes by NIGHT'],
];

export const SETTINGS = [...ALL, 'theme', 'map_look', 'names', 'labels', 'cards', 'frames', 'backlight', 'night', 'type', 'block', 'autopilot', 'vectors', 'sweep', 'beam_step', 'clock', 'lost', 'conflict',
  'led', 'led_near', 'led_screen', 'led_hold', 'led_level', 'led_red', 'led_test', 'screen', 'touch', 'ships'];
