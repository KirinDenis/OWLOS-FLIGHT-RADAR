// the film's clock: the first script of every page that is filmed. the stage and the page in its frame read one time:
// performance.now, Date, requestAnimationFrame, setTimeout and setInterval. free, that time follows the PC's; stepped,
// it moves only when the director takes a picture. so each picture is drawn at the film's time, however long the PC
// needs for it: a slow graphics card makes the same film, only later
(() => {
  const W = window;
  const top = W.top;
  let F = top.__film;

  if (!F) {
    const realNow = top.performance.now.bind(top.performance);
    F = {
      realNow,
      realFrame: top.requestAnimationFrame.bind(top),
      t: realNow(),                                    // the film's time, ms, as performance.now tells it
      wall: top.Date.now() - realNow(),                // Date is t + wall
      last: realNow(),
      stepped: false,
      next: 1,
      frames: [],
      timers: [],
      gone: new Set(),
      windows: [],
      log: [],                                         // the sounds the page made, with their times
    };
    top.__film = F;

    F.now = () => (F.stepped ? F.t : F.t + Math.max(0, F.realNow() - F.last));

    F.run = (what, call) => {
      try {
        call();
      } catch (e) {
        console.error(what, e);
      }
    };

    // a frame that went on to another page: nothing of the old page runs any more
    F.alive = (x) => {
      try {
        return !x.win.closed && x.win.document === x.doc;
      } catch (e) {
        return false;
      }
    };

    // the timers that are due, the oldest first (one set by a timer waits for the next tick), then the frames asked for
    F.tick = () => {
      const newest = F.next;
      for (const x of [...F.timers, ...F.frames]) {
        if (!F.alive(x)) {
          F.gone.add(x.id);
        }
      }
      for (;;) {
        let due = null;
        for (const x of F.timers) {
          if (x.id < newest && x.due <= F.t && !F.gone.has(x.id) && (!due || x.due < due.due)) {
            due = x;
          }
        }
        if (!due) {
          break;
        }
        if (due.every) {
          due.due = Math.max(due.due + due.every, F.t + 1);
        } else {
          F.timers.splice(F.timers.indexOf(due), 1);
        }
        F.run('a timer', () => due.fn.apply(due.win, due.args));
      }
      const frames = F.frames;
      F.frames = [];
      for (const x of frames) {
        if (!F.gone.has(x.id)) {
          F.run('a frame', () => x.fn(F.t));
        }
      }
      F.frames = F.frames.filter((x) => !F.gone.has(x.id));
      F.timers = F.timers.filter((x) => !F.gone.has(x.id));
      F.gone.clear();
      F.animations();
    };

    // CSS animations and transitions keep a time of their own: each is stopped where it is and set to the film's time
    F.animations = () => {
      for (const win of F.windows) {
        let list = [];
        try {
          list = win.document.getAnimations();
        } catch (e) {
          continue;
        }
        for (const a of list) {
          if (!F.stepped) {
            if (a.__from !== undefined) {
              a.__from = undefined;
              a.play();
            }
            continue;
          }
          if (a.__from === undefined) {
            a.__from = F.t - (a.currentTime ?? 0);
            a.pause();
          }
          const at = F.t - a.__from;
          const end = a.effect ? a.effect.getComputedTiming().endTime : Infinity;
          if (Number.isFinite(end) && at >= end) {
            a.finish();
          } else {
            a.currentTime = at;
          }
        }
      }
    };

    const pump = () => {
      F.realFrame(pump);
      if (!F.stepped) {
        F.t = F.now();
        F.last = F.realNow();
        F.tick();
      }
    };
    F.realFrame(pump);
  }
  F.windows.push(W);

  // ---- this page's own clock is the film's
  const doc = W.document;
  const RealDate = W.Date;
  function FilmDate(...a) {
    if (!new.target) {
      return new RealDate(Math.floor(F.wall + F.now())).toString();
    }
    return a.length ? new RealDate(...a) : new RealDate(Math.floor(F.wall + F.now()));
  }
  FilmDate.prototype = RealDate.prototype;
  FilmDate.now = () => Math.floor(F.wall + F.now());
  FilmDate.parse = RealDate.parse;
  FilmDate.UTC = RealDate.UTC;
  W.Date = FilmDate;
  W.performance.now = () => F.now();

  W.requestAnimationFrame = (fn) => {
    const id = F.next++;
    F.frames.push({ id, fn, win: W, doc });
    return id;
  };
  const timer = (fn, ms, every, args) => {
    const id = F.next++;
    F.timers.push({ id, fn, args, every, due: F.now() + Math.max(0, Number(ms) || 0), win: W, doc });
    return id;
  };
  W.setTimeout = (fn, ms, ...args) => timer(fn, ms, 0, args);
  W.setInterval = (fn, ms, ...args) => timer(fn, ms, Math.max(1, Number(ms) || 0), args);
  W.cancelAnimationFrame = (id) => {
    F.gone.add(id);
  };
  W.clearTimeout = W.cancelAnimationFrame;
  W.clearInterval = W.cancelAnimationFrame;

  // ---- smooth scrolling, on the film's clock (the browser's own goes by the PC's time)
  const jump = W.scrollTo.bind(W);
  let scrolling = 0;
  const scroll = (y, smooth) => {
    const me = ++scrolling;
    const to = Math.max(0, Math.min(y, doc.documentElement.scrollHeight - W.innerHeight));
    if (!smooth) {
      jump(W.scrollX, to);
      return;
    }
    const from = W.scrollY;
    const begun = F.now();
    const move = () => {
      if (me !== scrolling) {
        return;
      }
      const q = Math.min(1, (F.now() - begun) / 700);
      jump(W.scrollX, from + (to - from) * (q < 0.5 ? 2 * q * q : 1 - 2 * (1 - q) * (1 - q)));
      if (q < 1) {
        W.requestAnimationFrame(move);
      }
    };
    W.requestAnimationFrame(move);
  };
  W.scrollTo = (a, b) => (typeof a === 'object' ? scroll(a.top ?? W.scrollY, a.behavior === 'smooth') : scroll(b, false));
  W.scrollBy = (a, b) => (typeof a === 'object' ? scroll(W.scrollY + (a.top ?? 0), a.behavior === 'smooth') : scroll(W.scrollY + b, false));
  W.Element.prototype.scrollIntoView = function (o) {
    const r = this.getBoundingClientRect();
    const block = typeof o === 'object' ? o.block : 'start';
    let by = r.top;
    if (block === 'center') {
      by = r.top + r.height / 2 - W.innerHeight / 2;
    } else if (block === 'nearest') {
      by = r.top < 0 ? r.top : Math.max(0, r.bottom - W.innerHeight);
    }
    scroll(W.scrollY + by, typeof o === 'object' && o.behavior === 'smooth');
  };

  // ---- a page nobody looks at still draws, and a WebGL picture stays readable after it is shown (the stage copies it)
  Object.defineProperty(W.Document.prototype, 'hidden', { get: () => false, configurable: true });
  Object.defineProperty(W.Document.prototype, 'visibilityState', { get: () => 'visible', configurable: true });
  const getContext = W.HTMLCanvasElement.prototype.getContext;
  W.HTMLCanvasElement.prototype.getContext = function (type, options) {
    if (type === 'webgl' || type === 'webgl2') {
      return getContext.call(this, type, { ...(options || {}), preserveDrawingBuffer: true });
    }
    return getContext.call(this, type, options);
  };

  // ---- a sound the page makes goes into the film's log, not to a loudspeaker: filmSound('click', 0.3), side -1 to 1
  W.filmSound = (sound, side = 0) => {
    F.log.push({ t: F.now(), sound, side });
  };

  W.addEventListener('DOMContentLoaded', () => {
    const style = doc.createElement('style');
    style.textContent = 'html { scrollbar-width: none; scroll-behavior: auto !important; } ::-webkit-scrollbar { display: none; }';
    doc.head.append(style);
  });
})();
