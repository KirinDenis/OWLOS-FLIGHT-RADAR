// The ships with no board: a dozen made-up ones in New York's harbour, on its real water: up and down the Hudson, through the
// Narrows, at anchor, at the piers. Told to the twin as a board tells its own.
import { HOME } from './sky.js';

const RAD = Math.PI / 180;
const KM_LON = 111.32 * Math.cos(HOME.lat * RAD);
const HUDSON = [[40.47, -73.9], [40.535, -73.985], [40.606, -74.044], [40.65, -74.053], [40.692, -74.031], [40.708, -74.024], [40.765, -74.012], [40.825, -73.972], [40.8515, -73.9525], [40.95, -73.907]];
const KILL = [[40.625, -74.05], [40.649, -74.07], [40.6478, -74.1], [40.6427, -74.142], [40.662, -74.139], [40.684, -74.138]];
const FERRY = [[40.6445, -74.0705], [40.66, -74.052], [40.69, -74.0265], [40.7, -74.0145]];
const EAST = [[40.695, -74.02], [40.7015, -74.009], [40.7055, -73.998], [40.7095, -73.978], [40.722, -73.969], [40.739, -73.968]];
const BAY = [[40.52, -74.09], [40.55, -74.06], [40.565, -74.03], [40.54, -74.02]];
// name, number, flag, type, the way it goes (or where it lies and how it points), knots, status, metres: long, wide, deep
const FLEET = [
  ['OWL ATLANTIC', 338100101, 'US', 71, HUDSON, 11.4, 0, 294, 32, 12.4, 0.12], ['OWL HARMONY', 311100102, 'BS', 60, HUDSON, 9.2, 0, 330, 41, 8.8, 0.55],
  ['OWL TANGO', 538100103, 'MH', 80, KILL, 6.1, 0, 183, 32, 10.2, 0.3], ['OWL FERRY ONE', 338100104, 'US', 60, FERRY, 15.6, 0, 94, 21, 4.1, 0.2],
  ['OWL FERRY TWO', 338100105, 'US', 60, FERRY, 15.1, 0, 94, 21, 4.1, 0.75], ['OWL TUG', 338100106, 'US', 52, EAST, 7.3, 0, 31, 11, 4.6, 0.4],
  ['OWL BREEZE', 338100107, 'US', 36, BAY, 5.2, 8, 14, 4, 2.1, 0.1], ['OWL CATCH', 338100108, 'US', 30, BAY, 2.6, 7, 24, 7, 3.2, 0.6],
  ['OWL PATIENCE', 636100109, 'LR', 70, [40.633, -74.061], 0, 1, 200, 32, 11.1, 340], ['OWL ORIENT', 477100110, 'HK', 70, [40.587, -74.02], 0, 1, 229, 32, 12.9, 350],
  ['OWL CROWN', 311100111, 'BS', 60, [40.7682, -73.9985], 0, 5, 300, 37, 8.5, 118], ['OWL BOX', 353100112, 'PA', 71, [40.6845, -74.0125], 0, 5, 210, 30, 10.5, 45],
];

export class Sea {
  constructor() {
    this.ships = FLEET.map(([name, mmsi, flag, type, way, sog, nav, length, beam, draught, at]) => {
      const s = { name, mmsi, flag, type, sog, nav, length, beam, draught };
      if (Array.isArray(way[0])) {
        s.way = way.map(([lat, lon]) => [(lon - HOME.lon) * KM_LON, (lat - HOME.lat) * 110.574]);
        s.long = s.way.slice(1).reduce((sum, p, i) => sum + Math.hypot(p[0] - s.way[i][0], p[1] - s.way[i][1]), 0);
        s.at = at * s.long;
        s.to = 1;
      } else {
        [s.x, s.y, s.head] = [(way[1] - HOME.lon) * KM_LON, (way[0] - HOME.lat) * 110.574, at];
        s.course = at;
      }
      return s;
    });
    this.step(0);
  }

  step(dt) {
    for (const s of this.ships.filter((o) => o.way)) {
      s.at += s.to * s.sog * 1.852 / 3600 * dt;
      if (s.at < 0 || s.at > s.long) {                 // at the end of its way it turns back
        s.to = -s.to;
        s.at = Math.max(0, Math.min(s.long, s.at));
      }
      let left = s.at;
      for (let i = 1; i < s.way.length; i++) {
        const [a, b] = [s.way[i - 1], s.way[i]];
        const d = Math.hypot(b[0] - a[0], b[1] - a[1]);
        if (left <= d || i === s.way.length - 1) {
          const t = Math.min(1, left / d);
          [s.x, s.y] = [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t];
          const c = (Math.atan2((b[0] - a[0]) * s.to, (b[1] - a[1]) * s.to) / RAD + 360) % 360;
          s.course = s.course === undefined || dt === 0 ? c : (s.course + ((((c - s.course) % 360) + 540) % 360 - 180) * Math.min(1, dt / 20) + 360) % 360;
          s.head = (s.course + 4 * Math.sin(s.mmsi) + 360) % 360;       // the tide sets her a little aside
          break;
        }
        left -= d;
      }
    }
  }

  // as OWLOS SHIP says one: a feature of the ships' network
  line(s) {
    const p = { mmsi: s.mmsi, kind: 'vessel', type: s.type, source: 'other', name: s.name, destination: 'OWL HARBOUR', flag: s.flag, nav_status: s.nav, sog: s.sog, cog: Math.round(s.course * 10) / 10 % 360, heading: Math.round(s.head) % 360,
      length: s.length, beam: s.beam, to_bow: Math.round(s.length / 3), to_port: Math.round(s.beam / 2), draught: s.draught, seen: `${new Date().toISOString().slice(0, 19)}Z` };
    return JSON.stringify({ type: 'Feature', geometry: { type: 'Point', coordinates: [HOME.lon + s.x / KM_LON, HOME.lat + s.y / 110.574] }, properties: p });
  }
}
