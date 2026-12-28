// The cockpit of the 3.5" CYD: the 2.8"'s panels, for it is the same board with a bigger screen, but chosen by the window
// and not by the look, so what stands on its desk is a turn of the hand away too: the sky, the ships, the WiFi. The ships
// have their instruments here as on the 7".
import { DECK as CYD, LINKS as TIES, SETTINGS as ALL, toggle, title, units, key, KM } from './deck.js';
import { DECK as WAVE } from './deck7.js';

const of = (bay, ...ids) => CYD[bay].filter((c) => ids.includes(c.id));
export const WINDOWS = ['RADAR', 'MAP', 'CLASSIC', 'WEATHER', 'SKY', 'SHIPS', 'SCAN', 'DESK'];

const hands = [
  title('WINDOW', 5, 61),
  { kind: 'knob', id: 'window', x: 33.5, y: 44, r: 12, far: 22.5, steps: WINDOWS, at: 0, step: 38, cap: 3, set: 'look', says: 'what is on the board\'s screen: one of its four looks, one of the other windows of its desk, or the desk itself' },
  { ...title('RANGE', 5, 61, 71.5), at: 20, to: 53 },
  units('distance', 38, 71.5, KM, 'distance', 'what every distance is measured in, on the board too: kilometres, nautical miles or miles'),
  { kind: 'knob', id: 'range', x: 33.5, y: 104, r: 12, far: 22.5, steps: ['2', '5', '10', '25', '50', '100', '250'], at: 4, step: 34, cap: 3.6, set: 'range', says: 'how far it looks' },
  toggle('map', 17, 143.5, 'MAP', ['ON', 'OFF'], 'map', 'OpenStreetMap under the scope'),
  toggle('labels', 47, 143.5, 'LABELS', ['ALL', 'PICKED'], 'labels', 'names beside the planes'),
  { kind: 'slider', id: 'backlight', x: 71, y: 92, h: 128, name: 'BACKLIGHT', steps: ['100', '50', '25', '10', '5', '2'], at: 0, set: 'backlight', says: 'how bright the board\'s screen is' },
];

const PANELS = [
  ['view', 'VIEW', 'the picture: which way is up, its colours, the night'],
  ['planes', 'PLANES', 'which planes and what is said of them, the beam'],
  ['flight', 'FLIGHT', 'the picked plane\'s own instruments; it slides out by itself when a plane is picked'],
  ['ship', 'SHIP', 'the picked ship\'s own instruments; it slides out by itself when a ship is picked'],
  ['meteo', 'METEO', 'the weather at home on its instruments, each with its units beside it'],
  ['led', 'LED', 'what the alerts light up for'],
  ['data', 'DATA', 'WiFi, home, the ships\' place, the planes to watch, the servers'],
  ['board', 'BOARD', 'its health, its firmware'],
];
const pick = [
  ...PANELS.map(([to, name, says], i) => key(`to_${to}`, 24 + 36.4 * i, 16.2, name, '', says, { to })),
  key('close', 440, 16.2, 'CLOSE', '', 'the settings go away, the board stays', { shut: true }),
];

const bays = {
  view: CYD.view,
  planes: CYD.planes,
  flight: CYD.flight,
  ship: WAVE.ship,
  meteo: CYD.meteo,
  led: CYD.led,
  data: CYD.data,
  board: [
    ...CYD.board.filter((c) => !['hours', 'flip', 'screen', 'led_red', 'touch'].includes(c.id)),
    { ...of('board', 'hours')[0], rows: [['NAME', 'CYD35', ''], ['VERSION', '0.19', ''], ['HOURS', '00127', '']] },
    { ...of('board', 'flip')[0], x: 390 },
    { ...of('board', 'led_red')[0], x: 417 },
    { ...of('board', 'touch')[0], x: 442 },
  ],
};

export const DECK = { says: CYD.says, stand: [{ ...CYD.stand[0], says: 'the live twin of the 3.5" CYD, the same as without the settings: its touch works too' }], hands, pick, ...bays };
export const BAYS = Object.keys(bays);

const looks = new Set(['wx', 'radar']);
export const LINKS = [
  ...TIES.filter(([from]) => !looks.has(from)),
  ['window', ['to_planes', 'to_flight', 'to_ship', 'to_meteo'], 'the window and the panel go together: WEATHER brings METEO out, SHIPS the ship\'s; and each of these keys brings its window to the screen'],
  ['window', ['range', 'map', 'labels'], 'on WEATHER, SKY, SCAN and the desk the scope\'s controls do nothing: their letters go dark'],
  ['window', ['page0', 'page1', 'page2'], 'on WEATHER its pages light up'],
  ['twin', ['to_ship'], 'a ship picked on the screen: SHIP slides out by itself, and goes when she is let go'],
];

// this board is sold with one screen: the KIND of the 2.8" is not among its settings
export const SETTINGS = ALL.filter((s) => s !== 'screen');
