// The cockpit of the 1.28" round: its screen is a round instrument, so it stands in the panel as one, the picked plane's
// own six round it, as a pilot has them. So there is no FLIGHT to slide out: it is always there. No light to dim and no LED on this board: what a
// CYD's light says, here the rim of the glass says.
import { DECK as CYD, LINKS as TIES, PLATES, toggle, rocker, title, key } from './deck.js';

const of = (bay, ...ids) => CYD[bay].filter((c) => ids.includes(c.id));
const moved = (c, x, more) => ({ ...c, x, ...more });
const by = (id) => CYD.flight.find((c) => c.id === id);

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

const hands = [
  ...CYD.hands.filter((c) => !['map', 'labels', 'backlight'].includes(c.id)),
  toggle('sweep', 15, 134, 'SWEEP', ['FULL', 'DIM', 'OFF'], 'sweep', 'the radar\'s beam'),
  moved(of('hands', 'map')[0], 45),
  moved(of('hands', 'labels')[0], 71),
];

const PANELS = [
  ['view', 'VIEW', 'the picture: which way is up, its colours, how it is mounted'],
  ['planes', 'PLANES', 'which planes and what is said of them'],
  ['meteo', 'METEO', 'the weather at home on its instruments, each with its units beside it'],
  ['alarm', 'ALARM', 'what the alerts light up for'],
  ['data', 'DATA', 'WiFi, home, the planes to watch, the servers'],
  ['board', 'BOARD', 'its health, its firmware'],
];
const pick = [
  ...PANELS.map(([to, name, says], i) => key(`to_${to}`, 28 + 48 * i, 16.2, name, '', says, { to })),
  key('close', 440, 16.2, 'CLOSE', '', 'the settings go away, the board stays', { shut: true }),
];

const gauge = (c, x, r) => ({ ...c, x, r });
const bays = {
  view: [
    ...CYD.view.filter((c) => c.id !== 'night' && c.text !== 'NIGHT'),
    title('GLASS', 402, 453),
    moved(of('board', 'flip')[0], 416),
    moved(of('board', 'touch')[0], 442, { says: 'align the touch' }),
  ],
  planes: [
    ...CYD.planes.filter((c) => !['sweep', 'beam_step'].includes(c.id) && c.text !== 'BEAM'),
    title('SPEED', 372, 412),
    moved(by('f_speed_unit'), 388, { name: 'IN', words: ['KNOTS', 'KM/H', 'MPH'], says: 'knots, kilometres an hour or miles an hour, on the board\'s glass and on the dial beside it' }),
    title('BEAM', 420, 453),
    moved(of('planes', 'beam_step')[0], 436.5),
  ],
  meteo: CYD.meteo,
  alarm: [
    title('LIGHT UP FOR', 8, 190),
    ...of('led', 'arm0', 'arm1', 'arm2', 'arm3', 'arm4', 'arm5', 'arm6').map((c) => ({ ...c, says: 'the alert of that name lights, here and round the rim of the glass' })),
    title('WEATHER WARNS OF', 8, 190, 60.5),
    ...of('led', 'warn0', 'warn1', 'warn2', 'warn3'),
    title('NEAR IS', 202, 262),
    ...of('led', 'led_near', 'near_unit'),
    title('ON THE GLASS', 274, 384),
    rocker('led_screen', 298, 62, 'THE RIM', ['ON', 'OFF'], 'led_screen', 'the rim of the glass lights in the alert\'s own colour'),
    toggle('led_hold', 343, 62, 'HOW LONG', ['TILL TOUCHED', '10 S', 'WHILE IT LASTS'], 'led_hold', 'how long an alert stays lit'),
    title('TEST', 396, 453),
    { kind: 'push', id: 'test', x: 424.5, y: 62, name: 'HOLD', set: '', says: 'every alert of this cockpit lights while it is held: a dead lamp is seen at once' },
  ],
  data: CYD.data.map((c) => (c.id === 'typing' ? { ...c, h: 66, lines: c.lines.filter(([n]) => n !== 'SHIPS AT'), set: 'ssid pass home watch forget', says: 'the four things that take letters: on your own keyboard, seen in the window' } : c)),
  board: [
    title('THIS BOARD', 8, 72),
    { ...of('board', 'hours')[0], x: 40, rows: [['NAME', 'ROUND', ''], ['VERSION', '0.19', ''], ['HOURS', '00088', '']] },
    title('MEMORY', 82, 150),
    gauge(of('board', 'memory')[0], 116, 31),
    title('FRAMES', 160, 228),
    gauge(of('board', 'fps')[0], 194, 31),
    title('TIME, UTC', 238, 342),
    gauge(of('board', 'utc')[0], 272, 31),
    moved(of('board', 'clock')[0], 324),
    title('FIRMWARE', 352, 453),
    moved(of('board', 'version')[0], 368),
    moved(of('board', 'flash')[0], 401),
    moved(of('board', 'forget')[0], 436),
  ],
};

export const DECK = { says: CYD.says, stand: [{ ...CYD.stand[0], says: 'the live twin of the 1.28" round, the same as without the settings: its touch works too' }], left, right, hands, pick, ...bays };
export const BAYS = Object.keys(bays);
export const FREE = 74;                                // KB, about what a C3 has left with the radar on it

const gone = new Set(['night', 'f_speed_unit', 'altitude', 'version']);
export const LINKS = [
  ...TIES.filter(([from, to]) => !gone.has(from) && !to.includes('to_flight')),
  ['radar', ['to_planes'], 'PLANES brings the planes back to the glass'],
  ['altitude', ['f_alt', 'f_climb'], 'ALTITUDE and CLIMB change their scales with it'],
  ['f_speed_unit', ['f_speed'], 'the dial\'s scale and the plane\'s card on the glass change together'],
  ['distance', ['f_from'], 'how far the plane is, is counted in it'],
  ['twin', ['f_name', 'f_type', 'f_reg', 'f_squawk', 'f_speed', 'f_horizon', 'f_alt', 'f_heading', 'f_from', 'f_climb'], 'a plane picked on the glass: the instruments round it are that plane\'s'],
  ['led_screen', ['twin'], 'the rim lights with an alert, only while this is ON'],
  ['version', ['flash'], 'FLASH writes the version this switch is at'],
];

export const SETTINGS = ['look', 'wxpage', 'wx_for', 'look_for', 'theme', 'range', 'map_up', 'map', 'names', 'labels', 'cards', 'frames', 'flip', 'touch',
  'distance', 'altitude', 'speed', 'temp', 'pressure', 'wind', 'rain', 'lowest', 'highest', 'type', 'block', 'autopilot', 'vectors', 'sweep', 'beam_step', 'clock', 'lost', 'conflict',
  'led', 'led_near', 'led_screen', 'led_hold', 'ssid', 'pass', 'forget', 'home', 'source', 'server', 'ground', 'watch', 'count_me', 'alerts', 'name', 'version', 'flash', 'forget_board'];
