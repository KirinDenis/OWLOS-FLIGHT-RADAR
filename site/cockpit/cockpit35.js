// The 3.5" CYD's settings: a CYD's, with a window to choose and the ships.
import { Cockpit } from './cockpit.js';
import { CockpitW } from './windows.js';
import { WINDOWS } from './deck35.js';

const SCOPES = ['RADAR', 'MAP', 'CLASSIC', 'SHIPS'];

export class Cockpit35 extends CockpitW {
  onset(o) {
    if (o.c.id === 'window') {
      this.twin.open(WINDOWS[o.at]);
      this.heard(this.twin.cfg());
      this.on.over?.(o);
    } else {
      super.onset(o);
    }
  }

  // where the knob points: the app's two maps apart
  place(cfg = this.cfg) {
    const { app, light } = cfg.win;
    return app === 'MAP' && light ? 'CLASSIC' : app;
  }

  read(cfg) {
    const { planes } = this;
    super.read(cfg);
    this.planes = this.about(cfg) === 'PLANES' ? cfg.win.app : planes ?? 'RADAR';   // the one to come back to
    const at = WINDOWS.indexOf(this.place(cfg));
    if (at >= 0) {                                     // over a window there may be SET or the keyboard: the knob stays
      this.control('window').go(at);
    }
  }

  dark() {
    const out = Cockpit.prototype.dark.call(this);
    const put = (when, ...ids) => ids.forEach((id) => (when ? out.add(id) : out.delete(id)));
    const now = this.place();
    put(!SCOPES.includes(now), 'range', 'map');
    put(!SCOPES.includes(now) || now === 'SHIPS', 'labels');
    put(now !== 'WEATHER', 'page0', 'page1', 'page2');
    return out;
  }
}
