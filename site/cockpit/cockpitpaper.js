// The e-paper's settings: its own keys beside its glass, what its printer is at, and boards of falling letters.
import { CockpitW } from './windows.js';
import { KEYS, MENU, EXIT } from './twin.js';

export class CockpitPaper extends CockpitW {
  onact(o, v) {
    const { twin } = this;
    const { id } = o.c;
    if (id === 'k_menu') {
      twin.key(MENU[v]);
    } else if (id === 'k_exit') {
      twin.key(EXIT);
    } else if (id === 'k_dial') {
      twin.key(KEYS[v]);
    } else {
      super.onact(o, v);
    }
  }

  // its MAP is printed north up whatever MAP UP is
  read(cfg) {
    super.read(cfg);
    this.each('north').forEach((o) => o.go(1));
  }

  // no light in this glass
  dim() {}

  tell(now) {
    super.tell(now);
    const { twin } = this;
    if (!twin.m) {
      return;
    }
    const s = twin.state();
    const [print] = this.beside;
    this.strip = s.keys;
    print.by.printing.go(s.printing ? 1 : 0);
    print.by.keywait.go(s.waits ? 1 : 0);
    print.by.nextlook.show({ v: s.look / 5 });
    this.hands.by.p_next.read({ v: s.whole });
    if (this.bay === 'screen') {
      const { by } = this.bays.screen;
      by.p_ms.read({ v: twin.took });
      const [top, whole] = by.p_count.rows;
      top(String(twin.prints[1]));
      whole(String(twin.prints[2]));
    }
  }

  needles(every, plane) {
    super.needles(every, plane);
    if (this.bay === 'alarm' && every(4) && this.wx) {
      const { by } = this.bays.alarm;
      const { ahead } = this.wx;
      by.gust_far.read({ v: ahead.gust });
      by.press_far.read({ v: ahead.press });
      by.air_far.read({ v: ahead.air });
      by.gamma_far.read({ v: 0.11 });
    }
  }

  // the card beside a key says what the glass says beside it
  words(o) {
    const w = super.words(o);
    const s = this.strip;
    if (s && o.c.set === 'key') {
      const [menu, up, ok, down, exit] = s.map((x) => x || 'NOTHING');
      w.word = { k_menu: menu, k_exit: exit, k_dial: `UP ${up}, PRESS ${ok}, DOWN ${down}` }[o.c.id];
    }
    return w;
  }
}
