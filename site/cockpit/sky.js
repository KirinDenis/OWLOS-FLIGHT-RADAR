// The sky with no board: twelve made-up planes round home, flying and turning, told to the twin line by line as a board tells
// them. The panels read the same planes, so what the twin's screen shows and what the needles show is one thing.
const RAD = Math.PI / 180;
export const HOME = { lat: 40.67, lon: -74.05, place: 'DEMO SKY', country: '' };   // New York's harbour, the radar's own demo
const FLEET = [
  ['OWL101', 'OW-AAL', 'A320', 'A3', 36000, 0, 452], ['OWL205', 'OW-ABM', 'B738', 'A3', 6500, 1900, 285], ['OWL310', 'OW-ACN', 'A21N', 'A3', 8200, -900, 240],
  ['OWL77H', 'OW-HVY', 'B77W', 'A5', 39000, 0, 492], ['OWL412', 'OW-ADE', 'E190', 'A3', 24000, 0, 402], ['OWLC17', 'OW-LGT', 'C172', 'A1', 3500, 0, 105],
  ['OWLR44', 'OW-HEL', 'R44', 'A7', 1200, 0, 90], ['OWLG21', 'OW-GLD', 'GLID', 'B1', 4600, 0, 55], ['OWL9J', 'OW-BIZ', 'C56X', 'A2', 28000, 0, 425],
  ['OWL501', 'OW-AFG', 'A319', 'A3', 0, 0, 14], ['OWL620', 'OW-AGH', 'B38M', 'A3', 34000, 0, 461], ['OWL733', 'OW-AHI', 'A333', 'A5', 37000, 0, 478],
];
const WIND = { from: 240, kt: 35 };             // what they meet up there

let seed = 82;
const rnd = () => {
  seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
  return (seed >>> 8) / 16777216;
};

export class Sky {
  constructor() {
    this.range = 25;
    this.wind = WIND;
    this.planes = FLEET.map(([flight, reg, type, category, alt, vs, gs], i) => ({ icao: 0xA0B000 + i, flight, reg, type, category, alt, vs, gs, vs0: vs, alt0: alt, squawk: String(1000 + i * 111), turn: 0, left: 5 + rnd() * 25, ground: alt === 0 }));
    for (const p of this.planes) {
      this.place(p, false);
    }
  }

  // anywhere inside the range at the start, at its edge and heading in later
  place(p, edge) {
    const a = rnd() * 360;
    const r = this.range * (edge ? 1.25 : 0.15 + 0.8 * rnd());
    p.x = r * Math.sin(a * RAD);
    p.y = r * Math.cos(a * RAD);
    p.track = edge ? (a + 180 + (rnd() - 0.5) * 70 + 360) % 360 : rnd() * 360;
    if (p.ground) {
      p.x = 9 + rnd();
      p.y = -8 + rnd();
    }
    p.alt = p.alt0;
    p.vs = p.vs0;
  }

  step(dt) {
    for (const p of this.planes) {
      p.left -= dt;
      if (p.left < 0) {                                // straight for a while, then a turn, as in the pattern round a field
        p.turn = p.ground || p.turn ? 0 : (rnd() < 0.5 ? -1 : 1) * (p.gs > 300 ? 0.6 + rnd() * 0.7 : 1.6 + rnd() * 1.4);
        p.left = p.turn ? 14 + rnd() * 30 : 18 + rnd() * 40;
      }
      p.track = (p.track + p.turn * dt + 360) % 360;
      const km = p.gs * 1.852 / 3600 * dt;
      p.x += km * Math.sin(p.track * RAD);
      p.y += km * Math.cos(p.track * RAD);
      if (!p.ground) {
        p.alt += p.vs * dt / 60;
        if (p.vs > 0 && p.alt > 33000) { p.vs = 0; }
        if (p.vs < 0 && p.alt < 2500) { p.vs = 0; }
      } else if (Math.abs(p.x - 9.5) > 2 || Math.abs(p.y + 7.5) > 2) {
        p.track = (p.track + 180) % 360;
      }
      if (Math.hypot(p.x, p.y) > this.range * 1.5 && !p.ground) {
        this.place(p, true);
      }
    }
  }

  // as OWLOS PLANE says one
  line(p) {
    const lat = HOME.lat + p.y / 110.574;
    const lon = HOME.lon + p.x / (111.32 * Math.cos(HOME.lat * RAD));
    const say = { hex: p.icao.toString(16), flight: p.flight, r: p.reg, t: p.type, category: p.category, lat, lon, alt_baro: p.ground ? 'ground' : Math.round(p.alt), gs: p.gs, track: Math.round(p.track * 10) / 10,
      baro_rate: Math.round(p.vs), squawk: p.squawk, seen_pos: 0.4 };
    if (!p.ground) {
      Object.assign(say, { nav_altitude_mcp: Math.max(1000, Math.round((p.alt + Math.sign(p.vs) * 4000) / 1000) * 1000), nav_heading: Math.round(p.track), ias: Math.round(p.gs * 0.62), mach: p.gs / 620, wd: WIND.from, ws: WIND.kt });
    }
    return JSON.stringify(say);
  }

  far(p) {
    return Math.hypot(p.x, p.y);
  }
}
