// The cockpit of the 4.2" e-paper. No light, no colours, no beam and no finger on its glass: what it has instead is its own
// three keys and a printer. So the keys stand beside the picture, each at the third of it that says what the key does now,
// and on the other side what the printer is at; its planes come up on boards of falling letters, as in the stations it looks like.
import { DECK as CYD, LINKS as TIES, PLATES, toggle, breaker, title, key, KM, units } from './deck.js';
import { DECK as WAVE } from './deck7.js';

const of = (bay, ...ids) => CYD[bay].filter((c) => ids.includes(c.id));
const moved = (c, x, more) => ({ ...c, x, ...more });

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
  title('ON THE GLASS', 5, 83),
  key('radar', 15.5, 28, 'RADAR', 'look', 'the planes round home on a scope, the nearest in a column', { on: true }),
  key('classic', 44, 28, 'CLASSIC', 'look', 'a printed map, the planes on it'),
  key('wx', 72.5, 28, 'WEATHER', 'look', 'the forecast and the weather now'),
  ...['SKY', 'SHIPS', 'SCAN', 'DESK'].map((n, i) => key(`app_${n}`, 13.1 + 20.6 * i, 52, n, 'app', { SKY: 'the stars over home', SHIPS: 'the ships round home, or round the place you type', SCAN: 'the WiFi round the board', DESK: 'the desk they all stand on' }[n], { small: true })),
  { ...title('RANGE', 5, 83, 66.5), at: 33, to: 65 },
  units('distance', 48.5, 66.5, KM, 'distance', 'what every distance is measured in, on the board too: kilometres, nautical miles or miles'),
  { ...of('hands', 'range')[0], y: 101.5, r: 14, far: 25.5, cap: 3.8 },
  toggle('map', 17, 142, 'MAP', ['ON', 'OFF'], 'map', 'OpenStreetMap under the scope'),
  moved(of('planes', 'type')[0], 44, { y: 142 }),
  moved(of('planes', 'ground')[0], 71, { y: 142 }),
];

const PANELS = [
  ['view', 'VIEW', 'the picture: which way is up, the looks in turn, the printer'],
  ['planes', 'PLANES', 'which planes, the nearest of them, the ones you watch'],
  ['flight', 'FLIGHT', 'the picked plane\'s own instruments; it slides out by itself when a plane is picked'],
  ['ship', 'SHIP', 'the picked ship\'s own instruments; it slides out by itself when a ship is picked'],
  ['meteo', 'METEO', 'the weather at home on its instruments, each with its units beside it'],
  ['alarm', 'ALARM', 'what the weather may warn of, and how far it is from it'],
  ['data', 'DATA', 'WiFi, home, the ships\' place, the planes to watch, the servers'],
  ['board', 'BOARD', 'its health, its firmware'],
];
const pick = [
  ...PANELS.map(([to, name, says], i) => key(`to_${to}`, 24 + 36.4 * i, 16.2, name, '', says, { to })),
  key('close', 440, 16.2, 'CLOSE', '', 'the settings go away, the board stays', { shut: true }),
];

const gauge = (id, x, r, name, unit, marks, says, more) => ({ kind: 'gauge', id, x, y: 62, r, name, unit, at: 0.3, marks, out: true, says, ...more });
// a warning: how strong it is now, the mark where it begins, and its breaker
const WARN = [
  ['STORM', 'KM/H', 'THE WORST GUST', ['0', '20', '40', '60', '80', '100'], 0.75, 'the strongest gust of the next 12 hours; the mark at 75 km/h, there STORM lights'],
  ['PRESSURE', 'HPA', 'IN 12 HOURS', ['0', '2', '4', '6', '8', '10'], 0.6, 'how much the pressure goes up or down in the next 12 hours; the mark at 6 hPa'],
  ['AIR', 'AQI', 'THE WORST', ['0', '20', '40', '60', '80', '100'], 0.6, 'the worst air of the next 12 hours; the mark at 60, there it is poor'],
  ['RADIATION', 'uSV/H', 'NEAR HOME', ['0', '.1', '.2', '.3', '.4', '.5'], 0.6, 'the background at the nearest station; the mark at 0.3'],
];
const FAR = ['gust_far', 'press_far', 'air_far', 'gamma_far'];

const bays = {
  view: [
    title('MAP UP', 8, 104),
    ...of('view', 'up'),
    title('LOOK AND WEATHER IN TURN', 114, 200),
    moved(of('view', 'turns')[0], 157),
    title('GLASS', 210, 250),
    moved(of('board', 'flip')[0], 230),
    title('THE PRINTER', 260, 453),
    gauge('p_ms', 294, 29, 'SECONDS', 'THE LAST PRINT', ['0', '1', '2', '3', '4'], 'how long the printer took for its last print'),
    gauge('p_next', 361, 29, 'MINUTES', 'TO A WHOLE ONE', ['0', '2', '4', '6', '8', '10'], 'every ten minutes the printer does the whole sheet anew, so that no old ink stays'),
    { kind: 'drums', id: 'p_count', x: 422, y: 62, rows: [['ON TOP', '0000', ''], ['WHOLE', '0000', '']], out: true, says: 'how many times the printer ran since this page was opened: on top only what moved, whole with a flash' },
  ],
  planes: [
    title('HEIGHTS', 8, 104),
    ...of('planes', 'highest', 'lowest', 'altitude'),
    title('THE NEAREST', 114, 270),
    { kind: 'flaps', id: 'nearest', x: 192, y: 62, rows: 5, cells: [7, 4, 5, 4], heads: ['FLIGHT', 'TYPE', 'HEIGHT', 'AWAY'], out: true, says: 'the planes in the air, the nearest first, as the column on the glass has them' },
    title('THE ONES YOU WATCH', 280, 453),
    { kind: 'flaps', id: 'watched', x: 340, y: 62, rows: 5, cells: [8, 8], heads: ['FLIGHT', 'IS'], set: 'watch', says: 'the flights you follow and where each is; the dial held adds the plane picked on the glass; press it to type them' },
    toggle('f_speed_in', 424, 62, 'SPEED IN', ['KNOTS', 'KM/H', 'MPH'], 'speed', 'knots, kilometres an hour or miles an hour, on the plane\'s card on the glass and on FLIGHT\'s dial'),
  ],
  flight: CYD.flight,
  ship: WAVE.ship,
  meteo: CYD.meteo,
  alarm: [
    ...WARN.flatMap(([name, unit, what, marks, from, says], i) => [
      title(name === 'RADIATION' ? 'RADIATION' : name, 8 + 95 * i, 95 + 95 * i),
      gauge(FAR[i], 41 + 95 * i, 30, unit, what, marks, says, { bug: from }),
      breaker(`warn${i}`, 83 + 95 * i, 62, 'WARN', 'alerts', 'its lit word in ALERTS, upper left, and the words on the glass'),
    ]),
    title('TEST', 398, 453),
    { kind: 'push', id: 'test', x: 425.5, y: 62, name: 'HOLD', set: '', says: 'every alert of this cockpit lights while it is held: a dead lamp is seen at once' },
  ],
  data: CYD.data,
  board: [
    title('THIS BOARD', 8, 72),
    { ...of('board', 'hours')[0], x: 40, rows: [['NAME', 'PAPER', ''], ['VERSION', '0.19', ''], ['HOURS', '01204', '']] },
    title('MEMORY', 82, 218),
    gauge('memory', 116, 31, 'KB FREE', 'INSIDE', ['0', '40', '80', '120', '160'], 'the chip\'s own memory, the fast one'),
    gauge('psram', 184, 31, 'MB FREE', 'BESIDE IT', ['0', '2', '4', '6', '8'], 'the memory beside the chip, for the maps and the sheet'),
    title('TIME, UTC', 228, 296),
    { ...of('board', 'utc')[0], x: 262, r: 31 },
    title('FIRMWARE', 306, 453),
    moved(of('board', 'version')[0], 328),
    moved(of('board', 'flash')[0], 374),
    moved(of('board', 'forget')[0], 420),
  ],
};

const says = CYD.says.filter((c) => !['near', 'inrange', 'takeoff', 'landing'].includes(c.id)).concat(['inrange', 'takeoff', 'landing'].map((id, i) => moved(CYD.says.find((c) => c.id === id), 18 + 26 * i)));
export const DECK = { says, stand: [{ ...CYD.stand[0], says: 'the live twin of the 4.2" e-paper: it prints when the board would print, and so long. It has no touch, its keys are at the right' }], print, own, hands, pick, ...bays };
export const BAYS = Object.keys(bays);
export const FREE = 104;

export const LINKS = [
  ...TIES.filter(([from]) => !['wx', 'radar', 'map', 'night', 'arm4', 'test', 'f_speed_unit', 'altitude', 'distance', 'warn0', 'warn1', 'warn2', 'warn3'].includes(from)),
  ['wx', ['to_meteo'], 'they go together: WEATHER on the glass brings METEO out, and METEO brings the weather to the glass'],
  ['radar', ['to_planes', 'to_flight'], 'PLANES and FLIGHT bring the planes back to the glass'],
  ['app_SHIPS', ['to_ship'], 'SHIPS on the glass brings SHIP out, and SHIP brings the ships to the glass'],
  ['distance', ['range', 'nearest'], 'RANGE and AWAY are counted in it'],
  ['altitude', ['f_alt_unit', 'f_alt', 'f_climb', 'nearest'], 'the two switches are one: ALTITUDE, CLIMB and THE NEAREST change with them'],
  ['f_speed_in', ['f_speed_unit', 'f_speed'], 'the two switches are one, and the dial\'s scale changes with them'],
  ['radar', ['up'], 'only RADAR turns: CLASSIC has north up, as a printed map'],
  ['wx', ['range', 'map'], 'on WEATHER, SKY, SCAN and the desk the scope\'s controls do nothing: their letters go dark'],
  ['wx', ['page0', 'page1', 'page2'], 'and the weather\'s pages light up; the dial turns them too'],
  ['printing', ['keywait', 'k_menu', 'k_dial', 'k_exit'], 'while it prints the keys wait for it'],
  ['k_dial', ['range'], 'turned on RADAR or CLASSIC it is the same RANGE, two seconds after the last click'],
  ['k_dial', ['watched'], 'held, it puts the picked plane on this list'],
  ['k_dial', ['to_flight'], 'a plane picked with it: FLIGHT slides out by itself, and goes when it is let go'],
  ...['storm', 'press', 'air_bad', 'gamma'].map((id, i) => [`warn${i}`, [id, FAR[i]], 'pulled out: its word never lights, however far the needle goes']),
  ['test', ['master', 'sos', 'nodata', 'storm', 'press', 'air_bad', 'gamma', 'inrange', 'takeoff', 'landing'], 'every alert lights while it is held'],
];

// what this board's own screen does something with. The site offers nine more for it that change nothing on the paper: its
// labels are its own, and it has no beam, no themes and no light
export const SETTINGS = ['look', 'wxpage', 'wx_for', 'look_for', 'range', 'map_up', 'map', 'flip', 'distance', 'altitude', 'speed', 'temp', 'pressure', 'wind', 'rain', 'lowest', 'highest', 'type', 'ground',
  'alerts', 'ssid', 'pass', 'forget', 'home', 'ships', 'watch', 'source', 'server', 'count_me', 'name', 'version', 'flash', 'forget_board'];
