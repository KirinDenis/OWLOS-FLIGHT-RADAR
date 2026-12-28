// The cockpit of the 7" Waveshare: the same plates and the same hardware as the CYD's (deck.js), its own panels. Its windows
// are apps and not looks, so a panel is a window's: under the picture is always the one of the window on the screen, with all
// that does anything in it and nothing that does not. What several windows have in common is on each of their panels, at the
// same place, and all of them stand alike. What is the whole board's is at the sides and on the panels of its own keys.
import { DECK as CYD, LINKS as TIES, toggle, rocker, breaker, key, title, units, strip, caption, KM } from './deck.js';

const of = (bay, ...ids) => CYD[bay].filter((c) => ids.includes(c.id));   // the very same as the CYD's
const moved = (c, x, more) => ({ ...c, x, ...more });
const [turns] = of('view', 'turns');
const [night] = of('view', 'night');

export const WINDOWS = ['RADAR', 'MAP', 'SHIPS', 'WEATHER', 'SKY', 'SCAN', 'DESK'];

const DESK = ['AUTO', 'DAY', 'DUSK', 'NIGHT'];
const DESK_SAYS = ['the light on the desk\'s own map goes by the sun over home', ...['as by day', 'as at sunset', 'as by night'].map((s) => `the light on the desk's own map: always ${s}`)];

// what is the whole board's, and always works: the window on the screen, how bright it is
const hands = [
  title('WINDOW', 5, 83),
  { kind: 'knob', id: 'window', x: 44, y: 46, r: 13.5, far: 24.5, steps: WINDOWS, at: 0, step: 42, cap: 3, set: 'window', says: 'what is on the board\'s screen: one of its windows, or the desk they stand on. The panel under it goes along' },
  title('BRIGHTNESS', 5, 83, 82),
  { kind: 'slider', id: 'backlight', x: 13, y: 121, h: 48, name: 'BACKLIGHT', steps: ['100', '50', '25', '10', '5', '2'], at: 0, lamp: 'green', set: 'backlight', says: 'how bright the board\'s screen is, and the most NIGHT can be' },
  moved(night, 41, { y: 121, h: 48, name: 'NIGHT', lamp: 'green' }),
  rocker('dimming', 73, 117, 'DIMS BY', ['GPIO 6', 'PICTURE'], 'dimming', 'PICTURE: all of the screen is drawn darker, on any board. GPIO 6: the light itself, only with a wire soldered there'),
  caption('check', 72, 147, ['CHECK', 'GPIO 6'], '#ffa726', 'the light is turned down on GPIO 6. Nothing changes on the board? No wire is soldered there: put DIMS BY at PICTURE', 23),
];

const PANELS = [
  ['screen', 'SCREEN', 'its colour, what takes turns on it, which way it is mounted'],
  ['units', 'UNITS', 'kilometres or miles, feet or metres, degrees: all of them in one place'],
  ['alarm', 'ALARM', 'what the alerts light up for, the flights to watch'],
  ['data', 'DATA', 'WiFi, home, the ships\' place, the flights to watch, the servers'],
  ['board', 'BOARD', 'its health, its firmware'],
];
const pick = [
  { kind: 'key', id: 'to_here', x: 14, y: 16.2, name: '', set: '', says: 'the panel of the window on the screen', to: 'here' },
  { kind: 'letters', id: 'here', x: 41, y: 16.2, n: 7, name: 'ON THE SCREEN', out: true, says: 'the window on the board\'s screen, and whose panel is under it' },
  { kind: 'key', id: 'to_picked', x: 76, y: 16.2, name: '', set: '', says: 'the instruments of the plane or the ship that is picked', to: 'picked' },
  { kind: 'letters', id: 'picked', x: 103, y: 16.2, n: 7, name: 'PICKED', out: true, says: 'the plane or the ship picked on the screen' },
  ...PANELS.map(([to, name, says], i) => key(`to_${to}`, 152 + 31 * i, 16.2, name, '', says, { to })),
  key('close', 440, 16.2, 'CLOSE', '', 'the settings go away, the board stays', { shut: true }),
];

const gauge = (id, x, r, name, unit, marks, says, more) => ({ kind: 'gauge', id, x, y: 62, r, name, unit, at: 0.5, marks, out: true, says, ...more });

const [gyro] = of('view', 'up');
const beside = (id) => CYD.meteo.find((o) => o.id === id);

// a thing that is on several panels stands on all of them at the same place
const HOW = title('THE PICTURE', 8, 84);
const look = { ...toggle('look', 25, 62, 'LOOK', ['CLASSIC', 'DIGITAL', 'SOFT'], 'tube_look', 'how it is drawn: as a tube of old, in blocks, or soft. One for all the windows that have it'), lamps: '#35e35a' };
const side = rocker('side', 72, 62, 'SIDE', ['OUT', 'AWAY'], 'side', 'the instruments at the right of this window, or the picture all the way across');
const range = [
  { ...title('RANGE', 90, 150), at: 107, to: 140 },
  units('distance', 125, 9, KM, 'distance', 'what every distance is measured in, on the board too: kilometres, nautical miles or miles'),
  { kind: 'knob', id: 'range', x: 120, y: 66, r: 13.5, far: 25.5, steps: ['2', '5', '10', '25', '50', '100', '250'], at: 4, step: 34, cap: 3.6, set: 'range', says: 'how far it looks. One for RADAR, MAP, SHIPS and the desk' },
];
const up = [title('MAP UP', 156, 208), { ...gyro, x: 182, y: 43, r: 24, kx: 182, ky: 83, under: true }];
const shown = (id, col, row, name, set, says) => ({ ...breaker(id, 226 + 25 * col, 36 + 48.5 * row, name, set, says), words: ['ON', 'OFF'], at: 0 });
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
const [highest, lowest] = CYD.planes.filter((o) => ['highest', 'lowest'].includes(o.id));
const scale = (id, x, steps, step, says) => ({ kind: 'knob', id, x, y: 90, r: 7, far: 14.5, steps, at: 0, step, cap: 2.7, name: '', set: id, says });
const unit = (id, i, text, steps, set, says) => [
  title(text, 8 + 64 * i, 66 + 64 * i),
  { kind: 'knob', id, x: 37 + 64 * i, y: 66, r: 12, far: 22.5, steps, at: 0, step: steps.length > 4 ? 48 : 52, cap: 3, set, says },
];

const bays = {
  /* --- a window's: all of what works in it, and nothing else --- */
  radar: [
    HOW, look, side, ...range, ...up, ...drawn(parked), ...behind('SHIPS BEHIND', 'the ships behind the planes'), ...beam,
    title('HEIGHTS', 402, 453),
    { ...highest, x: 431.5 },
    { ...lowest, x: 431.5 },
  ],
  map: [
    HOW,
    rocker('map_light', 25, 62, 'MAP IS', ['DARK', 'LIGHT'], 'map_look', 'at night, or in OpenStreetMap\'s own colours'),
    side, ...range, ...up, ...drawn(parked), ...behind('THE OTHERS', 'the ships behind the planes, or the planes behind the ships'),
    title('WHAT IS ON IT', 346, 396),
    rocker('map_ships', 371, 62, '', ['PLANES', 'SHIPS'], 'map_ships', 'the planes or the ships'),
  ],
  ships: [HOW, look, side, ...range, ...up, ...drawn(), ...behind('PLANES BEHIND', 'the planes behind the ships'), ...beam],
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
    { ...gyro, id: 'face', star: true, set: 'dome_up', x: 120, y: 43, r: 24, kx: 120, ky: 83, under: true, says: 'turn it and the stars on the screen turn with it, as a star chart in the hand: what is before you stands at the bottom; press the knob for NORTH' },
    title('SHOWN', 156, 230),
    ...[['sky_names', 'NAMES', 'what the stars and the planets are called'], ['sky_figures', 'FIGURES', 'the lines of the constellations'], ['sky_rings', 'RINGS', 'how high over the horizon']]
      .map(([id, name, says], i) => ({ ...breaker(id, 168 + 25 * i, 60, name, id, says), words: ['ON', 'OFF'], at: 0 })),
    title('THE SUN', 236, 292),
    gauge('sun', 264, 26, 'DEGREES', 'UP', ['-60', '-40', '-20', '0', '20', '40', '60'], 'how high it stands: under nothing it is night, under 18 below the sky is quite dark'),
    title('THE MOON', 298, 354),
    { kind: 'moon', id: 'moon', x: 326, y: 62, r: 26, out: true, says: 'as it looks tonight: how much of it is lit, and from which side' },
    title('UP AND DOWN', 360, 422),
    { kind: 'drums', id: 'rises', x: 393, y: 62, rows: [['SUN UP', '00:00', ''], ['DOWN', '00:00', ''], ['MOON UP', '00:00', ''], ['DOWN', '00:00', '']], out: true, says: 'when each comes up and goes down next, by the clock at home' },
    title('CLOUDS', 428, 453),
    { kind: 'strip', id: 'clouds', x: 436, y: 62, h: 66, name: '', at: 0.4, zones: [['#35e35a', 0.3], ['#ffc21a', 0.7], ['#ff4a36', 1]], marks: ['0', '50', '100'], out: true, says: 'how much of the sky is covered, per cent: green, a night to look at it' },
  ],
  scan: [HOW, look, side],
  desk: [
    HOW,
    ...DESK.map((n, i) => key(`desk${i}`, 19 + 24 * (i % 2), 46 + 34 * Math.floor(i / 2), n, 'desk_light', DESK_SAYS[i], { on: i === 0, small: true })),
    rocker('desk_bare', 72, 62, 'WINDOWS', ['SHOWN', 'AWAY'], 'desk_bare', 'the little windows on the desk, or the map alone. The same as a tap on the map'),
    ...range,
  ],
  desk3d: [
    HOW,
    caption('is3d', 30, 62, ['3D MAP', 'IS ON IT'], '#35e35a', 'the picture sent from this site: it has its own light', 34),
    rocker('desk_bare', 72, 62, 'WINDOWS', ['SHOWN', 'AWAY'], 'desk_bare', 'the little windows on the desk, or the map alone. The same as a tap on the map'),
    ...range,
  ],

  /* --- what is picked in it --- */
  flight: CYD.flight,
  ship: [
    title('SPEED', 8, 80),
    gauge('s_speed', 44, 34, 'KNOTS', '', ['0', '5', '10', '15', '20', '25', '30'], 'how fast she goes over the ground'),
    title('HEADING', 86, 158),
    { kind: 'heading', id: 's_heading', x: 122, y: 62, r: 34, ship: true, out: true, says: 'where her bow points; the mark at the edge, where she really goes' },
    title('FROM HOME', 164, 236),
    { kind: 'rose', id: 's_from', x: 200, y: 62, r: 34, from: 90, speed: '07', out: true, says: 'which way to look for her from home, and how far, in nautical miles as the window SHIPS has it' },
    title('DRAUGHT', 242, 280),
    { kind: 'strip', id: 's_draught', x: 255, y: 62, h: 66, name: '', at: 0.5, zones: [['#4a90ff', 1]], marks: ['0', '5', '10', '15'], out: true, says: 'how deep she sits in the water, metres' },
    title('SIZE', 288, 346),
    { kind: 'drums', id: 's_size', x: 319, y: 62, rows: [['LENGTH', '0000', 'M'], ['BEAM', '0000', 'M'], ['DRAUGHT', '00.0', 'M']], out: true, says: 'how long, how wide and how deep' },
    title('SHE IS', 354, 453),
    ...[['s_nav0', 'UNDER WAY', '#35e35a', 'moving by her engine'], ['s_nav1', 'AT ANCHOR', '#ffa726', 'waiting on her chain'], ['s_nav5', 'MOORED', '#ffa726', 'tied up at a quay'], ['s_nav7', 'FISHING', '#4a90ff', 'with her nets out'], ['s_nav8', 'SAILING', '#e6efff', 'by the wind alone'], ['s_nav6', 'AGROUND', '#ff4a36', 'on the bottom, and not by plan']]
      .map(([id, name, color, says], i) => caption(id, 382 + 43 * (i % 2), 38 + 24 * Math.floor(i / 2), [name], color, says)),
  ],

  /* --- the whole board's --- */
  screen: [
    title('COLOUR', 8, 120),
    { kind: 'hues', id: 'theme', x: 64, y: 70, r: 14, far: 25, steps: ['SCI-FI', 'EMERALD', 'AMBER'], colors: ['#8fe3ff', '#5dff7a', '#ffb53a'], at: 0, step: 45, set: 'theme', says: 'one of the board\'s three colours: its lamp lights' },
    title('WINDOW AND WEATHER IN TURN', 130, 332),
    moved(turns, 231, { names: ['OUTER: WEATHER FOR, MIN', 'INNER: THE WINDOW FOR, MIN'], says: 'the weather comes by itself for so long, then the window for so long; the outer at OFF, the inner is dark' }),
    title('MOUNTED', 342, 453),
    rocker('flip', 397.5, 62, '', ['NORMAL', 'FLIPPED'], 'flip', 'mounted upside down?'),
  ],
  units: [
    ...unit('distance', 0, 'DISTANCE', KM, 'distance', 'kilometres, nautical miles or miles'),
    ...unit('altitude', 1, 'ALTITUDE', ['FEET', 'METRES'], 'altitude', 'feet or metres'),
    ...unit('f_speed_unit', 2, 'SPEED', ['KNOTS', 'KM/H', 'MPH'], 'speed', 'knots, kilometres an hour or miles an hour'),
    ...unit('temp', 3, 'TEMPERATURE', ['AUTO', 'C', 'F'], 'temp', 'AUTO is home\'s own country'),
    ...unit('pressure', 4, 'PRESSURE', ['AUTO', 'HPA', 'MMHG', 'INHG'], 'pressure', beside('pressure').says),
    ...unit('wind', 5, 'WIND', ['AUTO', 'KM/H', 'M/S', 'MPH', 'KT'], 'wind', beside('wind').says),
    ...unit('rain', 6, 'RAIN', ['AUTO', 'MM', 'IN'], 'rain', 'millimetres or inches'),
  ],
  alarm: [
    title('LIGHT UP FOR', 8, 218),
    ...of('led', 'arm0', 'arm1', 'arm2', 'arm3', 'arm4', 'arm5', 'arm6').map((c, i) => moved(c, 27 + 28.6 * i, { set: 'light', says: 'the alert of that name lights here, and the lamp at the side of the board\'s windows' })),
    title('WEATHER WARNS OF', 8, 218, 60.5),
    ...of('led', 'warn0', 'warn1', 'warn2', 'warn3').map((c, i) => moved(c, 70 + 28.6 * i)),
    title('NEAR IS', 226, 280),
    moved(of('led', 'led_near')[0], 253),
    moved(of('led', 'near_unit')[0], 253),
    title('THE LAMP', 286, 332),
    toggle('led_hold', 303, 62, 'STAYS TILL', ['TOUCHED', '10 SECONDS', 'IT ENDS'], 'led_hold', 'how long an alert stays lit'),
    title('TEST', 338, 364),
    { kind: 'push', id: 'test', x: 351, y: 62, name: 'HOLD', small: true, set: '', says: 'every alert of this cockpit lights while it is held: a dead lamp is seen at once' },
    title('WATCHED', 370, 453),
    { kind: 'flaps', id: 'watched', x: 412, y: 62, rows: 4, cells: [8, 8], heads: ['FLIGHT', 'IS'], set: 'watch', says: 'the flights you follow and where each is; press it to type them' },
  ],
  data: [
    ...CYD.data.filter((c) => c.id !== 'typing' && !c.id.startsWith('ask')),
    ...of('data', 'typing'),
    ...['PLANES', 'SHIPS', 'WEATHER', 'MAP'].map((n, i) => ({ ...of('data', 'ask0')[0], id: `ask${i}`, y: 27 + 21.5 * i, name: n, at: 0 })),
  ],
  board: [
    title('THIS BOARD', 8, 66),
    { ...of('board', 'hours')[0], rows: [['NAME', 'WAVE7', ''], ['VERSION', '0.19', ''], ['HOURS', '00312', '']] },
    title('MEMORY', 74, 190),
    gauge('memory', 103, 27, 'KB FREE', 'INSIDE', ['0', '40', '80', '120', '160'], 'the chip\'s own memory, the fast one'),
    gauge('psram', 161, 27, 'MB FREE', 'BESIDE IT', ['0', '2', '4', '6', '8'], 'the memory beside the chip, for the maps and the pictures'),
    title('FRAMES', 198, 254),
    gauge('fps', 226, 26, 'A SECOND', '', ['0', '10', '20', '30', '40', '50'], 'how fast it draws', { at: 0.6 }),
    title('TIME, UTC', 262, 318),
    { ...of('board', 'utc')[0], x: 290 },
    title('FIRMWARE', 340, 453),
    moved(of('board', 'version')[0], 360),
    moved(of('board', 'flash')[0], 394),
    moved(of('board', 'forget')[0], 428),
  ],
};

export const DECK = { says: CYD.says, stand: [{ ...CYD.stand[0], says: 'the live twin of the 7" Waveshare, the same as without the settings: its touch works too' }], hands, pick, ...bays };
export const BAYS = Object.keys(bays);

const gone = new Set(['radar', 'wx', 'map', 'twin', 'arm4', 'storm']);
export const LINKS = [
  ...TIES.filter(([from]) => !gone.has(from)),
  ['window', ['to_here', 'here'], 'the window and the panel under it go together, whoever turns it: this knob or a finger on the board'],
  ['twin', ['to_picked', 'picked'], 'a plane or a ship picked on the screen: its instruments slide out by themselves, and go when it is let go'],
  ['look', ['to_here'], 'one for all of RADAR, SHIPS, WEATHER, SKY and SCAN'],
  ['range', ['to_here'], 'one for all of RADAR, MAP, SHIPS and the desk'],
  ['led_near', ['arm4', 'near'], 'turned, it puts NEAR in'],
  ['dimming', ['backlight', 'night'], 'at GPIO 6 without the wire neither slider works'],
  ['sun', ['night'], 'it goes under: the board goes by NIGHT'],
];

// every setting this board has on 0.19, on the site, in its own SETUP and in its windows' SET; the check asks that each has
// a place here
export const SETTINGS = ['window', 'wxpage', 'wx_for', 'look_for', 'theme', 'range', 'map_up', 'map', 'map_ships', 'map_look', 'side', 'flip', 'backlight', 'night', 'dimming', 'desk_light', 'desk_bare',
  'distance', 'altitude', 'speed', 'temp', 'pressure', 'wind', 'rain', 'lowest', 'highest', 'ground', 'watch', 'tube_look', 'tube_labels', 'tube_lines', 'tube_rings', 'tube_speed', 'tube_behind',
  'dome_up', 'sky_names', 'sky_figures', 'sky_rings', 'light', 'led_near', 'led_hold', 'alerts', 'ssid', 'pass', 'forget', 'home', 'ships', 'source', 'server', 'count_me', 'name', 'version', 'flash', 'forget_board'];
