// The radar with no board on it: a made-up sky, ships and network, told to the twin as a board tells its own. The panel's
// needles read the same planes.
import { Sky, HOME } from './sky.js';
import { Sea } from './sea.js';

const WATCH = 'OWL101, OWL412, OW-HVY, OWL9J';
const LIGHTS = 0b1101111;                              // all but NEAR, as the panel's breakers stand

export class Demo {
  constructor(screen) {
    this.screen = screen;
    this.sky = new Sky();
    this.sea = new Sea();
    this.state = { dbm: -57, lost: false, asking: false, answer: 1.4, in: 0, storm: false, inrange: false, takeoff: false, landing: false };
    this.beat = 0;
    this.left = 0;
    this.panel = null;
    const { m } = screen;
    screen.home = HOME;
    m._twin_board(1);
    m._twin_sea_at?.(0, HOME.lat, HOME.lon, 0, 0);
    screen.apply({ range: 25, map: 1, ground: 1 });
    this.held(WATCH, (at) => m._twin_watch?.(at));
    m._twin_light?.(LIGHTS, 2, 0);
    this.held('us', (at) => m._twin_units?.(0, 0, 0, 0, at));
    this.held('RADAR', (at) => m._twin_app?.(at));
    this.planes();
    this.rest();
  }

  held(text, fn) {
    const at = this.screen.m.stringToNewUTF8(text);
    fn(at);
    this.screen.m._free(at);
  }

  planes() {
    const { sky, screen } = this;
    const list = screen.cfg().ground ? sky.planes : sky.planes.filter((p) => !p.ground);
    screen.take('OWLOS SKY BEGIN DEMO');
    list.forEach((p) => screen.take(`OWLOS PLANE ${sky.line(p)}`));
    screen.take(`OWLOS SKY END ${list.length}`);
  }

  rest() {
    const { sea, screen, state } = this;
    screen.take(`OWLOS SEA BEGIN 0 ${HOME.lat} ${HOME.lon}`);
    sea.ships.forEach((s) => screen.take(`OWLOS SHIP ${sea.line(s)}`));
    screen.take('OWLOS SEA END');
    screen.take(`OWLOS NET 1 1 0 ${Math.round(state.dbm)} 482000000 31000000`);
  }

  step(dt) {
    const { sky, sea, state } = this;
    sky.range = Math.max(10, this.panel?.km ?? this.screen.cfg().range);
    sky.step(dt);
    sea.step(dt);
    this.left += dt;
    if (this.left < 0.25) {
      return;
    }
    this.left = 0;
    this.beat++;
    state.dbm = -57 + 4 * Math.sin(this.beat / 23) + 2 * Math.sin(this.beat / 7);
    const [, up, down, far] = sky.planes;
    state.takeoff = up.vs > 0 && up.alt < 12000;
    state.landing = down.vs < 0 && down.alt < 6000;
    state.inrange = sky.far(far) < sky.range;
    if (this.beat % 8 === 1) {
      state.asking = true;
      setTimeout(() => {
        state.asking = false;
        state.answer = 0.6 + Math.random() * 1.6;
        state.in += 0.02;
        this.planes();
      }, 450);
    }
    if (this.beat % 32 === 1) {
      this.rest();
    }
  }
}
