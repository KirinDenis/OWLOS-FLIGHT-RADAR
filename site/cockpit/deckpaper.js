// The cockpit of the 4.2" e-paper. No light, no colours, no beam and no finger on its glass: what it has instead is its own
// three keys and a printer. So the keys stand beside the picture, each at the third of it that says what the key does now,
// and on the other side what the printer is at; its planes come up on boards of falling letters, as in the stations it looks like.
import { ONE, PANELS, says as lamps, stand as board, LINKS as TIES, SETTINGS as ALL, breaker, title, key } from './deck.js';
import { moved, gauge, chooser, keys, range, mapUp, northUp, shown, heights, nearest, ships, watched, fleet, time, ship, measures, inTurn, heavens, stars, channels, tiles, LINKS as SAME, PICKS } from './deckwin.js';
import { PLATES } from './plates.js';

export const WINDOWS = ['RADAR', 'MAP', 'SHIPS', 'WEATHER', 'SKY', 'SCAN', 'DESK'];
export const HOME = { RADAR: 'radar', MAP: 'map', SHIPS: 'ships', WEATHER: 'meteo', SKY: 'sky', SCAN: 'scan', DESK: 'desk' };

const { stand } = PLATES;
const SIDE = 32.6;
export const BESIDE = {
  print: { x: stand.x, y: 0, w: SIDE, h: 165 },
  own: { x: stand.x + stand.w - SIDE, y: 0, w: SIDE, h: 165 },
};
const MID = SIDE / 2;
const lit = (id, y, lines, color, says) => ({ kind: 'caption', id, x: MID, y, w: 27, h: 11.6, lines, color, says, out: true });
const print = [
  title('PAPER', 3, SIDE - 3),
  lit('printing', 25, ['PRINTING'], '#ffa726', 'the glass is being printed: about a second for what moved, about three, with a flash, for a whole new sheet'),
  lit('keywait', 40, ['KEYS WAIT'], '#35e35a', 'a key was pressed: the board gathers them, and prints when you stop'),
  { kind: 'strip', id: 'nextlook', x: MID - 4, y: 101, h: 92, name: 'SECONDS', at: 0, zones: [['#4a90ff', 1]], marks: ['0', '1', '2', '3', '4', '5'], out: true, says: 'seconds: every five the board looks whether anything moved, and prints only that' },
];
// thirds of the glass, as its strip has them
const own = [
  key('k_menu', MID, 27.5, 'MENU', 'key', 'the board\'s own key: back to its desk; held, what it is and the site\'s code', { held: 'HOLD: ABOUT' }),
  { kind: 'dial', id: 'k_dial', x: MID, y: 80.5, r: 11, name: 'DIAL', words: ['PRESS: NEXT', 'HOLD: WATCH'], set: 'key', says: 'the board\'s own dial: turned it is the range, the page or the card; pressed it picks the next plane, held it puts that plane on the list' },
  key('k_exit', MID, 137.5, 'EXIT', 'key', 'the board\'s own key: lets the plane go, then back to the desk', { held: 'BACK' }),
];

const hands = [
  ...chooser(WINDOWS, 'what is on the glass: one of its windows, or the desk they stand on. The panel under it goes along'),
  { ...gauge('p_next', 44, 29, 'MINUTES', 'TO A WHOLE ONE', ['0', '2', '4', '6', '8', '10'], 'every ten minutes the printer does the whole sheet anew, so that no old ink stays'), y: 129.5 },
];

/* --- the windows with planes and ships on them: a block has its place, on every panel that has it --- */

const far = range(8, 'how far it looks. One for RADAR, MAP and SHIPS');
const up = mapUp(73);
const under = shown(140.5);
const map = under('map', 0, 0, 'MAP', 'map', 'OpenStreetMap under it');
const planes = [
  title('SHOWN', 128, 153),
  map,
  under('ground', 0, 1, 'ON GROUND', 'ground', 'planes parked or taxiing'),
  title('SAY', 158, 184),
  moved(ONE.type, 171, { name: '' }),
  ...nearest(189, 301),
  ...watched(306, 397),
];

// a warning: how strong it is now, the mark where it begins, and its breaker
const WARN = [
  ['STORM', 'KM/H', 'THE WORST GUST', ['0', '20', '40', '60', '80', '100'], 0.75, 'the strongest gust of the next 12 hours; the mark at 75 km/h, there STORM lights'],
  ['PRESSURE', 'HPA', 'IN 12 HOURS', ['0', '2', '4', '6', '8', '10'], 0.6, 'how much the pressure goes up or down in the next 12 hours; the mark at 6 hPa'],
  ['AIR', 'AQI', 'THE WORST', ['0', '20', '40', '60', '80', '100'], 0.6, 'the worst air of the next 12 hours; the mark at 60, there it is poor'],
  ['RADIATION', 'uSV/H', 'NEAR HOME', ['0', '.1', '.2', '.3', '.4', '.5'], 0.6, 'the background at the nearest station; the mark at 0.3'],
];
const FAR = ['gust_far', 'press_far', 'air_far', 'gamma_far'];

const bays = {
  /* --- a window's: all of what works in it, and nothing else --- */
  radar: [...far, ...up, ...planes, ...heights],
  map: [...far, ...northUp(73), ...planes, ...time(402, 453, 24)],
  ships: [...far, ...up, title('SHOWN', 128, 153), map, ...fleet(158, 240), ...ships(245, 397), ...time(402, 453, 24)],
  meteo: PANELS.meteo,
  sky: [...heavens(8), ...stars(233), ...time(321, 453, 31)],
  scan: [...channels(8), ...PANELS.data.filter((c) => ['answer', 'traffic'].includes(c.id)).flatMap((c) => (c.id === 'answer' ? [title('ANSWER', 326, 390), { ...c, x: 358 }] : [title('TRAFFIC', 396, 453), { ...c, x: 424 }]))],
  desk: [...tiles(8, WINDOWS.filter((w) => w !== 'DESK')), ...nearest(110, 222), ...watched(228, 319), ...time(325, 453, 31)],

  /* --- what is picked in it --- */
  flight: PANELS.flight,
  ship,

  /* --- the whole board's --- */
  screen: [
    ...inTurn(8),
    title('THE GLASS', 216, 256),
    moved(ONE.flip, 236),
    title('THE PRINTER', 262, 453),
    gauge('p_ms', 304, 31, 'SECONDS', 'THE LAST PRINT', ['0', '1', '2', '3', '4'], 'how long the printer took for its last print'),
    { kind: 'drums', id: 'p_count', x: 390, y: 62, rows: [['ON TOP', '0000', ''], ['WHOLE', '0000', '']], out: true, says: 'how many times the printer ran since this page was opened: on top only what moved, whole with a flash' },
  ],
  units: measures,
  alarm: [
    ...WARN.flatMap(([name, unit, what, marks, from, says], i) => [
      title(name === 'RADIATION' ? 'RADIATION' : name, 8 + 95 * i, 95 + 95 * i),
      gauge(FAR[i], 41 + 95 * i, 30, unit, what, marks, says, { at: 0.3, bug: from }),
      breaker(`warn${i}`, 83 + 95 * i, 62, 'WARN', 'alerts', 'its lit word in ALERTS, upper left, and the words on the glass'),
    ]),
    title('TEST', 398, 453),
    { kind: 'push', id: 'test', x: 425.5, y: 62, name: 'HOLD', set: '', says: 'every alert of this cockpit lights while it is held: a dead lamp is seen at once' },
  ],
  data: PANELS.data,
  board: [
    title('THIS BOARD', 8, 72),
    { ...ONE.hours, x: 40, rows: [['NAME', 'PAPER', ''], ['VERSION', '0.19', ''], ['HOURS', '01204', '']] },
    title('MEMORY', 82, 218),
    gauge('memory', 116, 31, 'KB FREE', 'INSIDE', ['0', '40', '80', '120', '160'], 'the chip\'s own memory, the fast one'),
    gauge('psram', 184, 31, 'MB FREE', 'BESIDE IT', ['0', '2', '4', '6', '8'], 'the memory beside the chip, for the maps and the sheet'),
    ...time(228, 296, 31),
    title('FIRMWARE', 306, 453),
    moved(ONE.version, 328),
    moved(ONE.flash, 374),
    moved(ONE.forget, 420),
  ],
};

const says = lamps.filter((c) => !['near', 'inrange', 'takeoff', 'landing'].includes(c.id)).concat(['inrange', 'takeoff', 'landing'].map((id, i) => moved(lamps.find((c) => c.id === id), 18 + 26 * i)));
export const DECK = { says, stand: [{ ...board, says: 'the live twin of the 4.2" e-paper: it prints when the board would print, and so long. It has no touch, its keys are at the right' }], print, own, hands, pick: keys, ...bays };
export const BAYS = Object.keys(bays);
export const FREE = 104;

export const LINKS = [
  ...TIES.filter(([from]) => !['night', 'test', 'distance', 'altitude', 'warn0', 'warn1', 'warn2', 'warn3'].includes(from)),
  ...SAME.filter(([from]) => from !== 'led_near'),
  PICKS,
  ['range', ['to_here'], 'one for all of RADAR, MAP and SHIPS'],
  ['distance', ['range', 'nearest'], 'RANGE and AWAY are counted in it'],
  ['altitude', ['f_alt_unit', 'f_alt', 'f_climb', 'nearest'], 'the two switches are one: ALTITUDE, CLIMB and THE NEAREST change with them'],
  ['printing', ['keywait', 'k_menu', 'k_dial', 'k_exit'], 'while it prints the keys wait for it'],
  ['k_dial', ['range'], 'turned on RADAR or MAP it is the same RANGE, two seconds after the last click'],
  ['k_dial', ['watched'], 'held, it puts the picked plane on this list'],
  ['k_dial', ['to_picked', 'picked'], 'a plane picked with it: its instruments slide out by themselves, and go when it is let go'],
  ...['storm', 'press', 'air_bad', 'gamma'].map((id, i) => [`warn${i}`, [id, FAR[i]], 'pulled out: its word never lights, however far the needle goes']),
  ['test', ['master', 'sos', 'nodata', 'storm', 'press', 'air_bad', 'gamma', 'inrange', 'takeoff', 'landing'], 'every alert lights while it is held'],
];

// what this board's own screen does something with. The site offers nine more for it that change nothing on the paper: its
// labels are its own, and it has no beam, no themes and no light
export const SETTINGS = [...ALL, 'type', 'ships'];
