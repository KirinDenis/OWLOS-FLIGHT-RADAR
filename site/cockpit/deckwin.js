// What the panels of all the boards have alike. Every board has windows: under its picture is always the panel of the one on
// its screen, with all that does anything in it and nothing that does not. What several windows have in common is on each of
// their panels, at the same place, and all of them stand alike. What is the whole board's is at the sides and on the panels
// of its own keys.
import { ONE, title, units, key, breaker, caption, strip, KM } from './deck.js';

export const moved = (c, x, more) => ({ ...c, x, ...more });
export const gauge = (id, x, r, name, unit, marks, says, more) => ({ kind: 'gauge', id, x, y: 62, r, name, unit, at: 0.5, marks, out: true, says, ...more });

/* --- the plate at the right --- */

export const chooser = (windows, says) => [
  title('WINDOW', 5, 83),
  { kind: 'knob', id: 'window', x: 44, y: 46, r: 13.5, far: 24.5, steps: windows, at: 0, step: 42, cap: 3, set: 'window', says },
];

/* --- the row of keys: the window's panel and whose window it is, who is picked in it, the whole board's --- */

const PANELS = [
  ['screen', 'SCREEN', 'its colour, what takes turns on it, which way it is mounted'],
  ['units', 'UNITS', 'kilometres or miles, feet or metres, degrees: all of them in one place'],
  ['alarm', 'ALARM', 'what the alerts light up for, the flights to watch'],
  ['data', 'DATA', 'WiFi, home, the ships\' place, the flights to watch, the servers'],
  ['board', 'BOARD', 'its health, its firmware'],
];
const HERE = [
  { kind: 'key', id: 'to_here', x: 14, y: 16.2, name: '', set: '', says: 'the panel of the window on the screen', to: 'here' },
  { kind: 'letters', id: 'here', x: 41, y: 16.2, n: 7, name: 'ON THE SCREEN', out: true, says: 'the window on the board\'s screen, and whose panel is under it' },
];
const PICKED = [
  { kind: 'key', id: 'to_picked', x: 76, y: 16.2, name: '', set: '', says: 'the instruments of the plane or the ship that is picked', to: 'picked' },
  { kind: 'letters', id: 'picked', x: 103, y: 16.2, n: 7, name: 'PICKED', out: true, says: 'the plane or the ship picked on the screen' },
];
const row = (from, step, says) => [
  ...PANELS.map(([to, name, what], i) => key(`to_${to}`, from + step * i, 16.2, name, '', says?.[to] ?? what, { to })),
  key('close', 440, 16.2, 'CLOSE', '', 'the settings go away, the board stays', { shut: true }),
];
export const keys = [...HERE, ...PICKED, ...row(152, 31)];
// for a board whose picked plane has its instruments beside the picture all the time
export const fewer = (says) => [...HERE, ...row(90, 46, says)];

/* --- blocks of the windows' panels, from x on --- */

export const range = (x, says) => [
  { ...title('RANGE', x, x + 60), at: x + 17, to: x + 50 },
  units('distance', x + 35, 9, KM, 'distance', 'what every distance is measured in, on the board too: kilometres, nautical miles or miles'),
  { kind: 'knob', id: 'range', x: x + 30, y: 66, r: 13.5, far: 25.5, steps: ['2', '5', '10', '25', '50', '100', '250'], at: 4, step: 34, cap: 3.6, set: 'range', says },
];
export const mapUp = (x) => [title('MAP UP', x, x + 52), { ...ONE.up, x: x + 26, y: 43, r: 24, kx: x + 26, ky: 83, under: true }];
// a board's flat map does not turn, and says so at the same place
export const northUp = (x) => [title('MAP UP', x, x + 52), caption('north', x + 26, 62, ['NORTH', 'IS UP'], '#35e35a', 'this map does not turn, as a printed one: RADAR and SHIPS do', 34)];
// breakers in two rows, 25 mm apart
export const shown = (x) => (id, col, line, name, set, says) => ({ ...breaker(id, x + 25 * col, 36 + 48.5 * line, name, set, says), words: ['ON', 'OFF'], at: 0 });
export const heights = [title('HEIGHTS', 402, 453), moved(ONE.highest, 431.5), moved(ONE.lowest, 431.5)];
// boards of falling letters: a column's head, and how many letters it has
const flaps = (id, x0, x1, name, has, says, more) => [
  title(name, x0, x1),
  { kind: 'flaps', id, x: (x0 + x1) / 2, y: 62, rows: 5, cells: Object.values(has), heads: Object.keys(has), out: true, says, ...more },
];
export const nearest = (x0, x1, has = { FLIGHT: 7, TYPE: 4, HEIGHT: 5, AWAY: 4 }) => flaps('nearest', x0, x1, 'THE NEAREST', has, 'the planes in the air, the nearest first');
export const ships = (x0, x1) => flaps('near_ships', x0, x1, 'THE NEAREST', { NAME: 9, KNOTS: 4, AWAY: 4 }, 'the ships, the nearest first');
export const watched = (x0, x1) => flaps('watched', x0, x1, 'THE ONES YOU WATCH', { FLIGHT: 8, IS: 8 }, 'the flights you follow and where each is; press it to type them', { out: false, set: 'watch' });
export const fleet = (x0, x1) => [
  title('IN SIGHT', x0, x1),
  { kind: 'drums', id: 'fleet', x: (x0 + x1) / 2 + 7, y: 62, rows: [['SHIPS', '000', ''], ['UNDER WAY', '000', ''], ['STOPPED', '000', '']], out: true, says: 'how many ships the board has now, and how many of them move' },
];
export const time = (x0, x1, r) => [title('TIME, UTC', x0, x1), { ...ONE.utc, x: (x0 + x1) / 2, r }];

/* --- whole panels --- */

export const ship = [
  title('SPEED', 8, 80),
  gauge('s_speed', 44, 34, 'KNOTS', '', ['0', '5', '10', '15', '20', '25', '30'], 'how fast she goes over the ground'),
  title('HEADING', 86, 158),
  { kind: 'heading', id: 's_heading', x: 122, y: 62, r: 34, ship: true, out: true, says: 'where her bow points; the mark at the edge, where she really goes' },
  title('FROM HOME', 164, 236),
  { kind: 'rose', id: 's_from', x: 200, y: 62, r: 34, from: 90, speed: '07', out: true, says: 'which way to look for her from home, and how far, in the unit of RANGE' },
  title('DRAUGHT', 242, 280),
  { kind: 'strip', id: 's_draught', x: 255, y: 62, h: 66, name: '', at: 0.5, zones: [['#4a90ff', 1]], marks: ['0', '5', '10', '15'], out: true, says: 'how deep she sits in the water, metres' },
  title('SIZE', 288, 346),
  { kind: 'drums', id: 's_size', x: 319, y: 62, rows: [['LENGTH', '0000', 'M'], ['BEAM', '0000', 'M'], ['DRAUGHT', '00.0', 'M']], out: true, says: 'how long, how wide and how deep' },
  title('SHE IS', 354, 453),
  ...[['s_nav0', 'UNDER WAY', '#35e35a', 'moving by her engine'], ['s_nav1', 'AT ANCHOR', '#ffa726', 'waiting on her chain'], ['s_nav5', 'MOORED', '#ffa726', 'tied up at a quay'], ['s_nav7', 'FISHING', '#4a90ff', 'with her nets out'], ['s_nav8', 'SAILING', '#e6efff', 'by the wind alone'], ['s_nav6', 'AGROUND', '#ff4a36', 'on the bottom, and not by plan']]
    .map(([id, name, color, says], i) => caption(id, 382 + 43 * (i % 2), 38 + 24 * Math.floor(i / 2), [name], color, says)),
];

const unit = (id, i, text, steps, set, says) => [
  title(text, 8 + 64 * i, 66 + 64 * i),
  { kind: 'knob', id, x: 37 + 64 * i, y: 66, r: 12, far: 22.5, steps, at: 0, step: steps.length > 4 ? 48 : 52, cap: 3, set, says },
];
export const measures = [
  ...unit('distance', 0, 'DISTANCE', KM, 'distance', 'kilometres, nautical miles or miles'),
  ...unit('altitude', 1, 'ALTITUDE', ['FEET', 'METRES'], 'altitude', 'feet or metres'),
  ...unit('f_speed_unit', 2, 'SPEED', ['KNOTS', 'KM/H', 'MPH'], 'speed', 'knots, kilometres an hour or miles an hour'),
  ...unit('temp', 3, 'TEMPERATURE', ['AUTO', 'C', 'F'], 'temp', 'AUTO is home\'s own country'),
  ...unit('pressure', 4, 'PRESSURE', ['AUTO', 'HPA', 'MMHG', 'INHG'], 'pressure', 'hPa, mmHg at home\'s height, or inHg: the scale of the dial changes with it'),
  ...unit('wind', 5, 'WIND', ['AUTO', 'KM/H', 'M/S', 'MPH', 'KT'], 'wind', 'kilometres an hour, metres a second, miles an hour or knots; AUTO is home\'s own country'),
  ...unit('rain', 6, 'RAIN', ['AUTO', 'MM', 'IN'], 'rain', 'millimetres or inches'),
];

// what a half of the double knob is at, in words: a lamp, the minutes, and which half it is
const stays = (id, x, name, half, says) => [
  { kind: 'lamp', id: `now_${id}`, x, y: 36, name: '', color: '#35e35a', out: true, says },
  { kind: 'letters', id: `stay_${id}`, x, y: 64, n: 6, name, out: true, says },
  { kind: 'title', id: '', text: half, x0: x, x1: x, y: 77 },
];
export const inTurn = (x, windows = 'RADAR, MAP or SHIPS') => [
  title('WINDOW AND WEATHER IN TURN', x, x + 202),
  moved(ONE.turns, x + 101, { names: ['', 'MINUTES'], says: `${windows} and the weather by turns: the big ring is how long the weather stays, the small knob how long your window does. The ring at OFF: the weather does not come by itself` }),
  ...stays('wx', x + 31, 'WEATHER STAYS', 'BIG RING', 'how long the weather stays each time, minutes. Its lamp is lit while the weather is on the screen'),
  ...stays('win', x + 171, 'WINDOW STAYS', 'SMALL KNOB', 'how long your window stays till the weather comes, minutes. Its lamp is lit while it is on the screen'),
];

/* --- the sky over home, by the board's own astronomy --- */

export const heavens = (x) => [
  title('THE SUN', x, x + 56),
  gauge('sun', x + 28, 26, 'DEGREES', 'UP', ['-60', '-40', '-20', '0', '20', '40', '60'], 'how high it stands: under nothing it is night, under 18 below the sky is quite dark'),
  title('THE MOON', x + 62, x + 118),
  { kind: 'moon', id: 'moon', x: x + 90, y: 62, r: 26, out: true, says: 'as it looks tonight: how much of it is lit, and from which side' },
  title('UP AND DOWN', x + 124, x + 186),
  { kind: 'drums', id: 'rises', x: x + 157, y: 62, rows: [['SUN UP', '00:00', ''], ['DOWN', '00:00', ''], ['MOON UP', '00:00', ''], ['DOWN', '00:00', '']], out: true, says: 'when each comes up and goes down next, by the clock at home' },
  title('CLOUDS', x + 192, x + 217),
  { kind: 'strip', id: 'clouds', x: x + 200, y: 62, h: 66, name: '', at: 0.4, zones: [['#35e35a', 0.3], ['#ffc21a', 0.7], ['#ff4a36', 1]], marks: ['0', '50', '100'], out: true, says: 'how much of the sky is covered, per cent: green, a night to look at it' },
];
export const stars = (x) => [
  title('A NIGHT FOR STARS', x, x + 80),
  ...[['st_dark', 'DARK', 'the sun is 12 degrees under the horizon or more'], ['st_clear', 'CLEAR', 'less than a third of the sky is covered'], ['st_moon', 'NO MOON', 'she is down, or too thin to matter']]
    .map(([id, name, says], i) => caption(id, x + 40, 36 + 24 * i, [name], '#35e35a', says, 44)),
];

/* --- the WiFi round the board: what WIFI SCAN hears --- */

const FREE = [['#35e35a', 0.35], ['#ffc21a', 0.7], ['#ff4a36', 1]];
export const channels = (x) => [
  title('HOW BUSY EACH CHANNEL IS', x, x + 212),
  ...Array.from({ length: 13 }, (_, i) => ({ ...strip(`ch${i + 1}`, x + 10 + 16 * i, String(i + 1), 0, FREE, [], `channel ${i + 1} of the WiFi: how much of its time is taken, as WIFI SCAN hears it`), y: 60, h: 62 })),
  title('WHAT IT HEARS', x + 218, x + 312),
  { kind: 'drums', id: 'heard', x: x + 280, y: 62, rows: [['NETWORKS', '000', ''], ['ITS CHANNEL', '00', ''], ['THE QUIETEST', '00', '']], out: true, says: 'how many networks are round the board, the channel its own is on, and the one with the most room' },
];

/* --- the desk: its windows, to be opened --- */

const TILES = { RADAR: 'the planes round home', MAP: 'the planes on a map', SHIPS: 'the ships round home', WEATHER: 'the forecast and the weather now', SKY: 'the stars over home', SCAN: 'the WiFi round the board' };
export const tiles = (x, words) => [
  title('OPEN', x, x + 96),
  ...words.map((w, i) => key(`open_${w}`, x + (words.length > 4 ? 18 + 30 * (i % 3) : 30 + 36 * (i % 2)), 45 + 35 * Math.floor(i / (words.length > 4 ? 3 : 2)), w, 'window', `${TILES[w]}: the same as a finger on its tile`, { small: true, opens: w })),
];

export const LINKS = [
  ['window', ['to_here', 'here'], 'the window and the panel under it go together, whoever turns it: this knob or a finger on the board'],
  ['led_near', ['arm4', 'near'], 'turned, it puts NEAR in'],
  ['turns', ['stay_wx', 'stay_win', 'now_wx', 'now_win'], 'what it is at, in words, and which of the two is on the screen'],
];
export const PICKS = ['twin', ['to_picked', 'picked'], 'a plane or a ship picked on the screen: its instruments slide out by themselves, and go when it is let go'];
