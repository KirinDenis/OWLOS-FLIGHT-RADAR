// The console's command for the map on top (map/, through map-link.js): what its buttons do, typed. One command,
// map, a word after it for what to do; the map answers with its lines.

export const MAP_GROUPS = [['map', 'The map on top']];

const WORDS = ['status', 'show', 'hide', 'day', 'night', 'auto', 'view', 'go', 'weather', 'tracks', 'passes', 'lock', 'units', 'full',
  'list', 'pick', 'quality'];
const NEXT = {
  show: ['planes', 'ships', 'weather', 'clouds', 'stars', 'relief', 'all'],
  hide: ['planes', 'ships', 'weather', 'clouds', 'stars', 'relief', 'all'],
  view: ['home', 'side'],
  go: ['home', 'ny', 'trencin'],
  weather: ['open', 'min', 'close'],
  tracks: ['on', 'off'],
  passes: ['on', 'off'],
  lock: ['on', 'off'],
  full: ['on', 'off'],
  units: ['aviation', 'metric', 'imperial'],
  quality: ['auto', '0', '1', '2', '3'],
};
const ALL = [...new Set([...WORDS, ...Object.values(NEXT).flat()])].sort();

export function mapCommands(link) {
  return [
    {
      name: 'map', group: 'map', where: 'here', effect: 'shows', bare: 'reads',
      summary: 'the map on top: what it shows, where, by day or night, its weather, its planes and ships',
      usage: 'map [status | list | show LAYER... | hide LAYER... | day | night | auto | view home|side | go home|ny|trencin|PLACE | '
        + 'weather open|min|close | tracks on|off | passes on|off | lock on|off | units aviation|metric|imperial | full on|off | '
        + 'pick NAME | quality auto|0..3]',
      data: 'status: { place, board, real, planes, ships, look, day, layers, tracks, passes, lock, units, weather, quality, held, full }; '
        + 'list: { [hex or mmsi]: { kind, call or name, alt, gs, km } }',
      // Tab: the words map knows, its own and those that follow them (the shell gives only the word being typed)
      complete: (word) => ALL.filter((w) => w.startsWith(word)),
      async run(ctx) {
        const r = await link.cmd(ctx.args);
        for (const [text, kind] of r.lines ?? []) {
          if (kind === 'err') {
            ctx.err(text);
          } else {
            ctx.out(text, kind || 'text');
          }
        }
        if (r.data && Object.keys(r.data).length) {
          ctx.data(r.data);
        }
        return r.code ?? 0;
      },
    },
  ];
}
