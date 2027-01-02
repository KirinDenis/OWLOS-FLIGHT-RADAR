// Which boards have a panel, and how one is made. All of it, three.js too, comes when the first is wanted: the page waits
// for none of it. Without WebGL there are none, and a board has its settings beside its picture.
const OF = {
  cyd28: ['ili9341', 'esp2432s032', 'es3c28p', 'nmcydc5', 'zlx2', 'crowadv28', 'wt32s3', 'cores3'],
  cyd35: ['st7796', 'ili9486', 'ili9488s3', 'fnk0104n'],
  wave7: ['wave7'],
  round: ['gc9a01', '2424s012c', 'wave128'],
  paper: ['epd400'],
};
const MADE = { cyd28: ['deck28', 'cockpitcyd', 'CockpitCyd'], cyd35: ['deck35', 'cockpitcyd', 'CockpitCyd'], wave7: ['deck7', 'cockpit7', 'Cockpit7'], round: ['deckround', 'cockpitround', 'CockpitRound'], paper: ['deckpaper', 'cockpitpaper', 'CockpitPaper'] };

export const kindOf = (build) => Object.keys(OF).find((kind) => OF[kind].includes(build)) ?? null;

// the page gets its breath between two pieces of work
const pause = () => new Promise((go) => { setTimeout(go, 0); });

export let P = null;                                   // panels.js, once it is there
let coming = null;
// choice: the colours and the night as the visitor left them; k: the page's pixels to a millimetre
export function load(choice, k) {
  coming ??= Promise.all([import('../map/vendor/three/three.module.min.js'), import('./styles.js')]).then(async ([, { look, STYLES }]) => {
    if (STYLES[choice.style]) {
      look.style = choice.style;
    }
    look.night = !!choice.night;
    await pause();
    const m = await import('./panels.js');
    m.scale(k());
    P = m;
    return true;
  }).catch((e) => {
    console.warn('no panels', e);
    return false;
  });
  return coming;
}

export const idle = () => new Promise((go) => { P.idle(go); });

// on: what the page hears of it. unit and host: a real board and what the page does for its panel; demo: the made-up sky
export async function make(kind, stage, { screen, unit, host, demo, on }) {
  const [deckFile, file, name] = MADE[kind];
  const [deck, { [name]: Made }, { Twin }, { Cable }] = await Promise.all([import(`./${deckFile}.js`), import(`./${file}.js`), import('./twin.js'), import('./live.js')]);
  await pause();
  const twin = new Twin(screen);
  const from = unit ? new Cable(unit, twin, host) : demo;
  const panel = new Made(stage, { deck, twin, cable: unit ? from : null, sky: from.sky, sea: from.sea, state: from.state, on });
  panel.from = from;
  if (unit) {
    from.start(panel);
  } else {
    demo.panel = panel;
  }
  return panel;
}
