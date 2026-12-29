// The controls under a keyboard. A plate is one stop of the Tab key; there the left and the right arrow go from control to
// control, up and down turn or switch it, Enter presses it. Over each control lies a button with no look of its own: it has
// the focus, its frame, and the name a screen reader says. The mouse goes through it to the plate.
export function reach(cockpit, p) {
  const list = p.controls.filter((o) => o.kind.hand && !o.c.out);
  if (!list.length) {
    return;
  }
  const layer = p.reach = document.createElement('div');
  layer.className = 'reach';
  layer.setAttribute('role', 'toolbar');
  layer.setAttribute('aria-label', p.name);
  let down = null;                                     // the press that Enter holds
  const name = (o) => {
    const w = cockpit.words(o);
    o.key.setAttribute('aria-label', [w.name, w.word].filter(Boolean).join(', '));
  };
  const to = (i) => {
    const o = list[(i + list.length) % list.length];
    list.forEach((q) => { q.key.tabIndex = q === o ? 0 : -1; });
    o.key.focus({ preventScroll: true });
  };
  const turn = (o, d, inner) => {
    if (o.kind.wheel) {
      o.kind.wheel(o, d, inner ? 0 : 30, 0);
    } else if (o.c.words?.length > 1) {
      const at = Math.max(0, Math.min(o.c.words.length - 1, o.at - d));
      o.set(at, at < o.at ? 'toggle-up' : 'toggle-down');
    }
  };
  const up = () => {
    down?.up?.();
    down = null;
  };
  list.forEach((o, i) => {
    const key = o.key = document.createElement('button');
    const [x0, y0, x1, y1] = o.kind.hit(o.c);
    key.tabIndex = i ? -1 : 0;
    cockpit.over(key, p.x + o.c.x + x0, p.y + o.c.y + y0, x1 - x0, y1 - y0);
    name(o);
    key.addEventListener('focus', () => { name(o); cockpit.on.over?.(o); });
    key.addEventListener('blur', () => { up(); cockpit.on.over?.(null); });
    key.addEventListener('keydown', (e) => {
      const { key: k } = e;
      if (k === 'ArrowRight' || k === 'ArrowLeft') {
        to(i + (k === 'ArrowRight' ? 1 : -1));
      } else if (k === 'ArrowUp' || k === 'ArrowDown') {
        turn(o, k === 'ArrowUp' ? 1 : -1, e.shiftKey);
      } else if (k === 'Enter' || k === ' ') {
        if (!e.repeat && !down) {
          down = o.kind.hand(o, 0, 0) ?? {};
          if (!key.isConnected) {
            up();
          }
        }
      } else {
        return;
      }
      e.preventDefault();
      o.wake();
      if (key.isConnected && document.activeElement === key) {
        name(o);
        cockpit.on.over?.(o);
      }
    });
    key.addEventListener('keyup', (e) => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); up(); o.wake(); } });
    layer.append(key);
  });
  p.canvas.after(layer);
}
