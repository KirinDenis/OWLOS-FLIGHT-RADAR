// The controls' sounds: recordings of real mechanisms, cut and mixed (sounds/CREDITS.txt), chosen by ear.
let ctx = null;
const got = {};

export const sound = { on: true };
// each a file, and how loud it is
const LOUD = { 'toggle-up': 0.9, 'toggle-down': 0.95, knob: 0.7, 'button-in': 0.62, 'button-out': 0.34, 'cover-lift': 0.3, 'cover-stop': 0.6, 'cover-shut': 1, slide: 0.36 };

// all of them read and unpacked before the first click, so that the click itself waits for nothing
export async function ready() {
  ctx ??= new AudioContext({ latencyHint: 'interactive' });
  await Promise.all(Object.keys(LOUD).map(async (kind) => {
    const r = await fetch(new URL(`sounds/${kind}.wav`, import.meta.url));
    got[kind] = await ctx.decodeAudioData(await r.arrayBuffer());
  }));
}

// side: where on the panel, -1 the left end, 1 the right one
export function play(kind, side = 0) {
  if (!sound.on || !ctx) {
    return;
  }
  if (ctx.state === 'suspended') {
    ctx.resume();
  }
  const b = got[kind];
  if (!b) {
    return;
  }
  const s = ctx.createBufferSource();
  s.buffer = b;
  s.playbackRate.value = 0.975 + Math.random() * 0.05;   // no two throws of a switch are the same
  const g = ctx.createGain();
  g.gain.value = LOUD[kind] * (0.9 + Math.random() * 0.2);
  const p = ctx.createStereoPanner();
  p.pan.value = side * 0.45;
  s.connect(g).connect(p).connect(ctx.destination);
  s.start();
}
