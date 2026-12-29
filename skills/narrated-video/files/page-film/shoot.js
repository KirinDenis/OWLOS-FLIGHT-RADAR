// shoots the takes of a film of a live page: node shoot.js FILM-FOLDER [TAKE ...]     (no name: every take, in order)
//   EVERY=6   only each sixth picture, for a quick look
//   BROWSER   the path of Chrome or Edge, when it is not found by itself
// out: FILM-FOLDER/out/TAKE/00001.jpg ... and out/TAKE.json, what is heard when. then: finish.sh FILM-FOLDER
const fs = require('fs');
const path = require('path');
const serve = require('./serve.js');
const shoot = require('./director.js');

const DEFAULTS = {
  site: 'site',                                        // the site's folder, from the film's folder
  page: '/index.html',
  size: { w: 1400, h: 1058 },                          // the page's own size while it is filmed
  sharp: 2,                                            // the devicePixelRatio the page is told: canvases stay sharp close by
  address: 'example.com',                              // what the drawn window's bar says
  name: '',                                            // the small line over the title
  device: '',                                          // a canvas of the page to show beside it, a css selector
  start: '2026-01-15T18:05:00Z',                       // the page's date and time at the film's first picture
  timezone: 'UTC',
  before: [],                                          // scripts of the film's folder that run before the page's own
  replace: {},                                         // "/sound.js": "sound-log.js": the film's file in place of the site's
  allow: [],                                           // hosts the page may ask while it is filmed; no other is reached
};

async function main() {
  const folder = path.resolve(process.argv[2] ?? '.');
  const film = { ...DEFAULTS, ...JSON.parse(fs.readFileSync(path.join(folder, 'film.json'), 'utf8')) };
  const takes = require(path.join(folder, 'takes.js'));
  const names = process.argv.length > 3 ? process.argv.slice(3) : Object.keys(takes);
  const every = Number(process.env.EVERY || 1);
  const server = await serve(folder, film);
  let whole = true;
  for (const name of names) {                          // one after another: two browsers at once choke a weak graphics card
    if (!takes[name]) {
      throw new Error(`takes.js has no ${name}, it has ${Object.keys(takes).join(' ')}`);
    }
    whole = (await shoot({ folder, film, port: server.port, name, take: takes[name], every })) && whole;
  }
  server.close();
  process.exitCode = whole ? 0 : 1;
}

// a step nobody waits for fails with nobody to hear it. the take itself stops too (director.js, broken), and closes
// its browser: node must not end before that
process.on('unhandledRejection', () => {});

main().catch((e) => {
  console.error(e.message);
  process.exit(1);
});
