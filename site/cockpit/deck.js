// The whole cockpit of a board: every control and every read-out, which plate it is on and where, in millimetres from
// the plate's upper left corner.
//
// It opens round the board's own picture, which stays the width it has without it: 285 of 461, so the board has the golden
// 0.618 of the row and the plates at its sides share the rest, as high as the board is. Under them the row of keys, 461 / phi^6 = 25.7, and the bay,
// 461 / phi^3 = 109, which slides out from under the keys when one is pressed and back when it is pressed again.

export { W, PLATES, FIND } from './plates.js';
import { W, PLATES } from './plates.js';
export const ON = (i) => (i ? 0 : 1);                         // a switch's upper word is ON

// kinds a hand works: toggle (2 or 3 words from the top down), rocker (a lit seesaw, 2 words), breaker (a pull-out
// button, in is on), wheels (figures in a window, a ribbed wheel beside them), knob, dual (a knob on a knob), hues (a knob
// round lamps), gyro (a turning ring), key (a lit push button), slider, push, guard, typing
// kinds that only show: gauge (a needle, or two), rose (the wind), strip (a column in coloured zones), clock, flag (a
// striped shutter), horizon, heading, drums, caption (a lit legend), lamp
const toggle = (id, x, y, name, words, set, says) => ({ kind: 'toggle', id, x, y, name, words, set, says });
const rocker = (id, x, y, name, words, set, says) => ({ kind: 'rocker', id, x, y, name, words, set, says });
const breaker = (id, x, y, name, set, says, on = true) => ({ kind: 'breaker', id, x, y, name, set, says, on });
const key = (id, x, y, name, set, says, more) => ({ kind: 'key', id, x, y, name, set, says, ...more });
const lamp = (id, x, y, name, color, says) => ({ kind: 'lamp', id, x, y, name, color, says, out: true });
const caption = (id, x, y, lines, color, says, w = 37) => ({ kind: 'caption', id, x, y, w, h: 11.6, lines, color, says, out: true });
const strip = (id, x, name, at, zones, marks, says) => ({ kind: 'strip', id, x, y: 63, h: 66, name, at, zones, marks, says, out: true });
const title = (text, x0, x1, y = 9) => ({ kind: 'title', id: '', text, x0, x1, y });

// a unit in a window: its letters roll over like figures, by the ribbed wheel or a click; only shown where it is out
const units = (id, x, y, words, set, says, more) => ({ kind: 'units', id, x, y, words, set, says, ...more });
const KM = ['KM', 'NM', 'MI'];

const says = [
  title('ALERTS', 6, 82),
  { kind: 'master', id: 'master', x: 44, y: 23, w: 40, h: 14, lines: ['MASTER', 'CAUTION'], color: '#ffa726', says: 'blinks with any alert under it; press it: I have seen it' },
  caption('sos', 24.5, 38.5, ['SOS 7700'], '#ff4a36', 'a plane round home says 7500, 7600 or 7700'),
  caption('nodata', 63.5, 38.5, ['NO DATA'], '#ffa726', 'no WiFi or no answer'),
  caption('storm', 24.5, 51.5, ['STORM'], '#ffd23a', 'gusts from 75 km/h, or thunder'),
  caption('press', 63.5, 51.5, ['PRESSURE'], '#ffd23a', '6 hPa up or down in 12 hours'),
  caption('air_bad', 24.5, 64.5, ['AIR'], '#ffd23a', 'the air is poor or worse'),
  caption('gamma', 63.5, 64.5, ['RADIATION'], '#ffd23a', 'over 0.3 uSv/h near home'),
  lamp('inrange', 13.4, 82, 'IN RANGE', '#35e35a', 'a watched plane comes'),
  lamp('takeoff', 33.8, 82, 'TAKE-OFF', '#4a90ff', 'a watched plane takes off'),
  lamp('landing', 54.2, 82, 'LANDING', '#37d6e6', 'a watched plane lands'),
  lamp('near', 74.6, 82, 'NEAR', '#e6efff', 'any plane in the air near'),
  { kind: 'gauge', id: 'wifi', x: 44, y: 129.5, r: 29, name: 'WIFI', unit: '- dBm', at: 0.62, marks: ['90', '80', '70', '60', '50', '40', '30'], out: true, says: 'how strong the board hears the network' },
];

const stand = [
  { kind: 'twin', id: 'twin', x: 142.5, y: 82.5, out: true, says: 'the live twin of the 2.8" CYD, the same as without the settings: its touch works too' },
];

const hands = [
  title('LOOK', 5, 83),
  key('radar', 13.1, 29, 'RADAR', 'look', 'the planes round home on a radar scope', { on: true }),
  key('map_look', 33.7, 29, 'MAP', 'look', 'a dark map, north up, home in the middle'),
  key('classic', 54.3, 29, 'CLASSIC', 'look', 'the same map in OpenStreetMap\'s colours'),
  key('wx', 74.9, 29, 'WEATHER', 'look', 'the forecast and the weather now'),
  { ...title('RANGE', 5, 83, 42.5), at: 33, to: 65 },
  units('distance', 48.5, 42.5, KM, 'distance', 'what every distance is measured in, on the board too: kilometres, nautical miles or miles'),
  { kind: 'knob', id: 'range', x: 44, y: 84.5, r: 17, far: 32, steps: ['2', '5', '10', '25', '50', '100', '250'], at: 4, step: 32, cap: 4.4, set: 'range', says: 'how far it looks' },
  toggle('map', 17, 134, 'MAP', ['ON', 'OFF'], 'map', 'OpenStreetMap under the scope'),
  toggle('labels', 45, 134, 'LABELS', ['ALL', 'PICKED'], 'labels', 'names beside the planes'),
  { kind: 'slider', id: 'backlight', x: 69, y: 135, h: 44, name: 'BACKLIGHT', steps: ['100', '50', '25', '10', '5', '2'], at: 0, set: 'backlight', says: 'how bright the board\'s screen is' },
];

const PANELS = [
  ['view', 'VIEW', 'the picture: which way is up, its colours, the night'],
  ['planes', 'PLANES', 'which planes and what is said of them, the beam'],
  ['flight', 'FLIGHT', 'the picked plane\'s own instruments; it slides out by itself when a plane is picked'],
  ['meteo', 'METEO', 'the weather at home on its instruments, each with its units beside it'],
  ['led', 'LED', 'what the alerts light up for'],
  ['data', 'DATA', 'WiFi, home, the planes to watch, the servers'],
  ['board', 'BOARD', 'its health, its firmware'],
];
const pick = [
  ...PANELS.map(([to, name, says], i) => key(`to_${to}`, 26 + 41 * i, 16.2, name, '', says, { to })),
  key('close', 440, 16.2, 'CLOSE', '', 'the settings go away, the board stays', { shut: true }),
];

const bays = {
  view: [
    title('MAP UP', 8, 104),
    { kind: 'gyro', id: 'up', x: 42, y: 63, r: 30, kx: 90, ky: 80, set: 'map_up', says: 'which way is up, 15 degrees a step: the knob turns the ring itself; press it for NORTH' },
    title('PICTURE', 114, 204),
    toggle('names', 128, 62, 'MAP NAMES', ['SOFT', 'THIN', 'BOLD'], 'names', 'town names on the dark maps'),
    rocker('cards', 161, 62, 'CARDS', ['CLEAR', 'SOLID'], 'cards', 'what is under the labels'),
    rocker('frames', 189, 62, 'FRAMES', ['GLOW', 'PLAIN'], 'frames', 'the buttons and the corners on the screen'),
    title('COLOURS', 214, 304),
    { kind: 'hues', id: 'theme', x: 259, y: 70, r: 14, far: 25, steps: ['ARCTIC', 'PHOSPHOR', 'AMBER', 'CRIMSON', 'SYNTH'], colors: ['#8fe3ff', '#5dff7a', '#ffb53a', '#ff5a5a', '#d07bff'], at: 0, step: 45, set: 'theme', says: 'one of the screen\'s five colour themes: its lamp lights' },
    title('LOOK AND WEATHER IN TURN', 314, 392),
    { kind: 'dual', id: 'turns', x: 353, y: 66, steps: ['OFF', '1', '2', '3', '5', '10'], inner: ['1', '2', '3', '5', '10', '15', '30', '60'], at: 0, names: ['OUTER: WEATHER FOR, MIN', 'INNER: LOOK FOR, MIN'], set: 'wx_for look_for', says: 'the weather comes by itself for so long, then the look for so long; the outer at OFF, the inner is dark' },
    title('NIGHT', 402, 453),
    { kind: 'slider', id: 'night', x: 422, y: 63, h: 66, name: '', steps: ['OFF', '50', '25', '10', '5', '2'], at: 0, set: 'night', says: 'from dusk till dawn, never brighter than BACKLIGHT. OFF: as bright as by day' },
  ],
  planes: [
    title('HEIGHTS', 8, 104),
    { kind: 'wheels', id: 'highest', x: 38, y: 42, name: 'HIGHEST', value: 'ALL', unit: 'FL', set: 'highest', says: 'planes over this are hidden: the wheel rolls the figures, as an autopilot\'s height window' },
    { kind: 'wheels', id: 'lowest', x: 38, y: 80, name: 'LOWEST', value: '050', unit: 'FL', set: 'lowest', says: 'planes under this are hidden' },
    toggle('altitude', 87, 63, 'ALTITUDE', ['FT', 'M'], 'altitude', 'feet or metres, on the board\'s screen and on the instruments of FLIGHT'),
    title('IN THE LABELS', 114, 216),
    rocker('type', 132, 62, 'SAY', ['TYPE', 'HEIGHT'], 'type', 'the type of the plane in place of its height'),
    rocker('block', 165, 62, 'DATA BLOCK', ['ON', 'OFF'], 'block', 'climbing and speed too'),
    rocker('autopilot', 198, 62, 'AUTOPILOT', ['ON', 'OFF'], 'autopilot', 'the height it is set to'),
    title('PLANES', 226, 362),
    toggle('vectors', 243, 62, 'VECTORS', ['ON', 'OFF'], 'vectors', 'a line ahead of each plane'),
    toggle('conflict', 277, 62, 'CONFLICT', ['ON', 'OFF'], 'conflict', 'two planes closing turn red'),
    toggle('lost', 311, 62, 'LOST', ['ON', 'OFF'], 'lost', 'dim when there is no fresh position'),
    toggle('ground', 345, 62, 'ON GROUND', ['ON', 'OFF'], 'ground', 'planes parked or taxiing'),
    title('BEAM', 372, 453),
    toggle('sweep', 393, 62, 'SWEEP', ['FULL', 'DIM', 'OFF'], 'sweep', 'the radar\'s beam'),
    rocker('beam_step', 432, 62, 'STEPS', ['ON', 'OFF'], 'beam_step', 'planes move as the beam passes'),
  ],
  flight: [
    title('SPEED', 8, 113),
    toggle('f_speed_unit', 92, 63, 'SCALE', ['KNOTS', 'KM/H', 'MPH'], 'speed', 'knots, kilometres an hour or miles an hour, on the board\'s screen too'),
    { kind: 'gauge', id: 'f_speed', x: 42, y: 62, r: 34, name: 'KNOTS', unit: '', at: 0.58, marks: ['60', '100', '150', '200', '250', '300', '350', '400'], out: true, says: 'the speed it feels in the air, from its speed and the wind when it does not say' },
    title('HORIZON', 119, 191),
    { kind: 'horizon', id: 'f_horizon', x: 155, y: 62, r: 34, out: true, says: 'nose and wings: the bank is worked out from how fast it turns, no plane sends it to the board' },
    title('ALTITUDE', 197, 292),
    toggle('f_alt_unit', 279, 63, 'SCALE', ['FEET', 'METRES'], '', 'feet or metres, on the board\'s screen too: the same as ALTITUDE in PLANES'),
    { kind: 'gauge', id: 'f_alt', x: 231, y: 62, r: 34, name: 'FEET', unit: '', at: 0.3, second: 0.72, bug: 0.3, full: true, marks: ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9'], out: true, says: 'the long needle hundreds, the short one thousands, the mark at the edge tens of thousands' },
    title('HEADING', 298, 372),
    { kind: 'heading', id: 'f_heading', x: 335, y: 62, r: 34, out: true, says: 'where it flies, and the heading its autopilot is set to' },
    title('CLIMB', 378, 453),
    { kind: 'gauge', id: 'f_climb', x: 415.5, y: 62, r: 34, name: '1000 FT', unit: 'A MINUTE', at: 0.58, marks: ['-6', '-4', '-2', '0', '2', '4', '6'], out: true, says: 'up or down, how fast' },
  ],
  meteo: [
    title('TEMPERATURE', 8, 86),
    { kind: 'gauge', id: 't_dial', x: 35, y: 63, r: 25, name: 'HOME', unit: 'thin: FEELS', at: 0.6, second: 0.54, marks: ['-30', '-20', '-10', '0', '10', '20', '30', '40'], out: true, says: 'two needles: what it is, and what it feels like' },
    toggle('temp', 72, 63, 'SCALE', ['AUTO', 'C', 'F'], 'temp', 'AUTO is home\'s own country'),
    title('PRESSURE', 92, 178),
    { kind: 'gauge', id: 'baro', x: 118, y: 63, r: 25, name: 'HPA', unit: 'mark: 12 H AGO', at: 0.52, bug: 0.68, marks: ['970', '990', '1010', '1030', '1050'], out: true, says: 'the needle now, the mark where it was 12 hours ago: falling or rising at a glance' },
    { kind: 'knob', id: 'pressure', x: 163, y: 66, r: 7, far: 14.5, steps: ['AUTO', 'HPA', 'MMHG', 'INHG'], at: 0, step: 52, cap: 2.7, name: 'SCALE', set: 'pressure', says: 'hPa, mmHg at home\'s height, or inHg: the scale of the dial changes with it' },
    title('WIND', 184, 270),
    { kind: 'rose', id: 'rose', x: 210.5, y: 63, r: 25, from: 305, speed: '14', out: true, says: 'where it blows from; the figure its speed, the outer mark the gusts' },
    { kind: 'knob', id: 'wind', x: 255, y: 66, r: 7, far: 14.5, steps: ['AUTO', 'KM/H', 'M/S', 'MPH', 'KT'], at: 0, step: 50, cap: 2.7, name: 'SPEED IN', set: 'wind', says: 'kilometres an hour, metres a second, miles an hour or knots; AUTO is home\'s own country' },
    title('HUMIDITY', 276, 324),
    { kind: 'gauge', id: 'humid', x: 300, y: 63, r: 22, name: '%', unit: '', at: 0.62, marks: ['0', '20', '40', '60', '80', '100'], out: true, says: 'how damp the air is' },
    title('RAIN', 330, 372),
    toggle('rain', 340, 63, 'SCALE', ['AUTO', 'MM', 'IN'], 'rain', 'millimetres or inches'),
    { kind: 'strip', id: 'rain_tube', x: 364, y: 63, h: 66, name: '', at: 0.24, zones: [['#4a90ff', 1]], marks: [], out: true, says: 'a glass tube: this hour\'s rain' },
    title('THE AIR', 378, 424),
    strip('aqi', 384.5, 'AIR', 0.3, [['#35e35a', 0.4], ['#ffc21a', 0.75], ['#ff4a36', 1]], [], 'the European air quality index'),
    strip('uv', 399.5, 'UV', 0.18, [['#35e35a', 0.27], ['#ffc21a', 0.64], ['#ff4a36', 1]], [], 'the sun\'s UV index'),
    strip('gamma_now', 415.5, 'GAMMA', 0.2, [['#35e35a', 0.6], ['#ffc21a', 0.8], ['#ff4a36', 1]], [], 'the background radiation at the nearest station'),
    title('PAGE', 429, 454),
    ...['DIAL', 'PRESS', 'TEMP'].map((n, i) => key(`page${i}`, 441.5, 32 + 26 * i, n, 'wxpage', 'what the board\'s WEATHER look shows: the dial, or a graph', { on: i === 0, small: true })),
  ],
  led: [
    title('LIGHT UP FOR', 8, 190),
    ...['SOS', 'IN RANGE', 'TAKE-OFF', 'LANDING', 'NEAR', 'NO DATA', 'WEATHER']
      .map((n, i) => breaker(`arm${i}`, 24 + 25 * i, 35.5, n, 'led', 'the alert of that name lights, and the board\'s own LED with it', i !== 4)),
    title('WEATHER WARNS OF', 8, 190, 60.5),
    ...['STORM', 'PRESSURE', 'AIR', 'RADIATION'].map((n, i) => breaker(`warn${i}`, 61.5 + 25 * i, 87, n, 'alerts', 'its lit word in ALERTS, upper left')),
    title('NEAR IS', 202, 262),
    { kind: 'knob', id: 'led_near', x: 232, y: 66, r: 12, far: 23, steps: ['1', '2', '5', '10'], at: 2, step: 42, cap: 3.6, set: 'led_near', says: 'how near is near' },
    units('near_unit', 232, 90, KM, '', 'as the window beside RANGE says', { out: true }),
    title('THE LIGHT', 274, 384),
    toggle('led_hold', 293, 62, 'HOW LONG', ['TILL TOUCHED', '10 S', 'WHILE IT LASTS'], 'led_hold', 'how long an alert stays lit'),
    toggle('led_level', 331, 62, 'BRIGHT', ['HIGH', 'MID', 'LOW'], 'led_level', 'the board\'s LED, low for the night'),
    rocker('led_screen', 366, 62, 'ON SCREEN', ['ON', 'OFF'], 'led_screen', 'the look\'s button on the screen lights too'),
    title('TEST', 396, 453),
    { kind: 'push', id: 'test', x: 424.5, y: 62, name: 'HOLD', set: 'led_test', says: 'red, green, blue on the board, and every alert of this panel' },
  ],
  data: [
    title('TYPE HERE', 8, 152),
    { kind: 'typing', id: 'typing', x: 80, y: 62, w: 130, h: 82, lines: [['WIFI', 'choose a line, type, SEND'], ['PASSWORD', '********'], ['HOME', 'Trenčín'], ['SHIPS AT', 'HOME'], ['WATCH', 'OWL101, OWL412, OW-HVY']], set: 'ssid pass home ships watch forget', says: 'the five things that take letters: on your own keyboard, seen in the window' },
    title('PLANES FROM', 162, 232),
    toggle('source', 179, 62, 'SOURCE', ['FREE', 'FR24'], 'source', 'the free network, or Flightradar24 with your key'),
    toggle('server', 214, 62, 'SERVER', ['ADSB.LOL', 'ADSB.FI'], 'server', 'tried first, the other backs it up'),
    title('ANSWER', 242, 306),
    { kind: 'gauge', id: 'answer', x: 274, y: 62, r: 29, name: 'SECONDS', unit: 'thick LOL, thin FI', at: 0.2, second: 0.34, marks: ['0', '2', '4', '6', '8', '10'], out: true, says: 'two needles: how long each of the two servers takes to answer' },
    title('ASKING', 316, 352),
    ...['PLANES', 'WEATHER', 'MAP'].map((n, i) => ({ kind: 'flag', id: `ask${i}`, x: 334, y: 34 + 25 * i, name: n, at: i === 0 ? 1 : 0, out: true, says: 'a striped shutter falls while the board waits for an answer' })),
    title('TRAFFIC', 362, 418),
    { kind: 'drums', id: 'traffic', x: 388, y: 62, rows: [['IN', '0482', 'MB'], ['OUT', '0031', 'MB'], ['SEEN', '0037', '']], out: true, says: 'what came and went since it was switched on, and the planes it sees' },
    title('MAP', 428, 453),
    rocker('count_me', 440.5, 62, 'COUNT ME', ['ON', 'OFF'], 'count_me', 'country and board, for the site\'s map'),
  ],
  board: [
    title('THIS BOARD', 8, 66),
    { kind: 'drums', id: 'hours', x: 37, y: 62, rows: [['NAME', 'CYD', ''], ['VERSION', '0.19', ''], ['HOURS', '00312', '']], set: 'name', out: true, says: 'its name (click it to change), its version, how long it has run' },
    title('MEMORY', 74, 130),
    { kind: 'gauge', id: 'memory', x: 102, y: 62, r: 26, name: 'KB FREE', unit: '', at: 0.5, marks: ['0', '40', '80', '120', '160'], out: true, says: 'the board\'s free memory' },
    title('FRAMES', 136, 192),
    { kind: 'gauge', id: 'fps', x: 164, y: 62, r: 26, name: 'A SECOND', unit: '', at: 0.45, marks: ['0', '10', '20', '30', '40'], out: true, says: 'how fast it draws' },
    title('TIME, UTC', 200, 284),
    { kind: 'clock', id: 'utc', x: 228, y: 62, r: 26, out: true, says: 'the board\'s own clock, from the network' },
    rocker('clock', 270, 62, 'ON SCREEN', ['ON', 'OFF'], 'clock', 'the time on the board\'s screen too'),
    title('FIRMWARE', 292, 371),
    toggle('version', 301, 62, 'VERSION', ['BETA', 'STABLE'], 'version', 'which one FLASH writes'),
    { kind: 'guard', id: 'flash', x: 328, y: 62, name: 'FLASH', set: 'flash', says: 'write the firmware again: lift the cover, throw the switch' },
    { kind: 'guard', id: 'forget', x: 358, y: 62, name: 'FORGET', set: 'forget_board', says: 'this page forgets the board, the board keeps everything' },
    title('SCREEN', 378, 454),
    toggle('flip', 387, 62, 'MOUNTED', ['NORMAL', 'FLIPPED'], 'flip', 'mounted upside down?'),
    toggle('screen', 408, 62, 'KIND', ['V1', 'V2', 'V3'], 'screen', 'this board is sold with three screens: mirrored or like a negative, try the others'),
    toggle('led_red', 432, 62, 'RED ON', ['4', '22'], 'led_red', 'the LED\'s red on GPIO 4 or 22: no red in TEST, the other'),
    { kind: 'push', id: 'touch', x: 448, y: 62, name: 'ALIGN', small: true, set: 'touch', says: 'align the touch screen' },
  ],
};

export { toggle, rocker, breaker, key, title, units, strip, caption, KM };   // the 7"'s deck is made of the same (deck7.js)
export const DECK = { says, stand, hands, pick, ...bays };
export const BAYS = Object.keys(bays);

// what depends on what: from, to, and what happens
export const LINKS = [
  ['wx', ['to_meteo'], 'they go together: WEATHER on the screen brings METEO out, and METEO brings the weather to the screen'],
  ['radar', ['to_planes', 'to_flight'], 'PLANES and FLIGHT bring the planes back to the screen'],
  ['distance', ['range', 'near_unit'], 'RANGE and NEAR IS are counted in it'],
  ['altitude', ['f_alt_unit', 'f_alt', 'f_climb'], 'the two switches are one: ALTITUDE and CLIMB change their scales with them'],
  ['f_speed_unit', ['f_speed'], 'the dial\'s scale and the plane\'s card on the board change together'],
  ['wx', ['range', 'map', 'labels'], 'on WEATHER the scope\'s controls do nothing: their letters go dark'],
  ['wx', ['page0', 'page1', 'page2'], 'and the weather\'s pages light up'],
  ['twin', ['to_flight'], 'a plane picked on the screen: FLIGHT slides out by itself, and goes when it is let go'],
  ['map', ['names'], 'MAP off: its names have nothing to stand on, dark'],
  ['night', ['backlight'], 'BACKLIGHT is the most NIGHT can be: turned down, it takes NIGHT down with it'],
  ['arm4', ['led_near', 'near'], 'NEAR is pulled out: how near is dark, its lamp never lights'],
  ['warn0', ['storm'], 'pulled out: STORM never lights'],
  ['warn1', ['press'], 'pulled out: PRESSURE never lights'],
  ['warn2', ['air_bad'], 'pulled out: AIR never lights'],
  ['warn3', ['gamma'], 'pulled out: RADIATION never lights'],
  ['master', ['sos', 'nodata', 'storm', 'press', 'air_bad', 'gamma'], 'any of these six lights MASTER CAUTION too; pressed, it goes out and they stay lit'],
  ['nodata', ['to_data'], 'NO DATA lights, and the key of the panel to look at blinks amber'],
  ['storm', ['to_meteo'], 'a weather alert: METEO blinks, there the dial says how bad'],
  ['version', ['flash'], 'FLASH writes the version this switch is at'],
  ['flash', ['to_board'], 'a new version is out: this key blinks'],
  ['test', ['master', 'sos', 'nodata', 'storm', 'press', 'air_bad', 'gamma', 'inrange', 'takeoff', 'landing', 'near'], 'every alert lights while it is held'],
  ['temp', ['t_dial'], 'the dial\'s scale rolls over to the new unit'],
  ['pressure', ['baro'], 'the dial\'s scale rolls over to the new unit'],
  ['wind', ['rose'], 'the figure rolls over to the new unit'],
  ['rain', ['rain_tube'], 'the tube\'s scale changes'],
  ['server', ['answer'], 'the needle of the one that is asked first moves, the other rests till it is needed'],
];

// every setting a 2.8" CYD on 0.19 has on the site today; the check asks that each has a place here
export const SETTINGS = ['look', 'wxpage', 'wx_for', 'look_for', 'theme', 'range', 'map_up', 'map', 'names', 'labels', 'cards', 'frames', 'flip', 'backlight', 'night', 'touch',
  'distance', 'altitude', 'speed', 'temp', 'pressure', 'wind', 'rain', 'lowest', 'highest', 'type', 'block', 'autopilot', 'vectors', 'sweep', 'beam_step', 'clock', 'lost', 'conflict',
  'led', 'led_near', 'led_screen', 'led_level', 'led_hold', 'led_test', 'led_red', 'ssid', 'pass', 'forget', 'home', 'ships', 'source', 'server', 'ground', 'watch', 'count_me', 'alerts',
  'screen', 'name', 'version', 'flash', 'forget_board'];
