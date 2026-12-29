// The cockpit of the 3.5" CYD: the 2.8"'s, for it is the same board with a bigger screen. It is sold with one screen, so there
// is no KIND to choose.
import { ONE } from './deck.js';
import { DECK as CYD, SETTINGS as ALL } from './deck28.js';
import { moved } from './deckwin.js';

export { WINDOWS, HOME, BAYS, LINKS } from './deck28.js';

const at = { flip: moved(ONE.flip, 245), touch: moved(ONE.touch, 292), hours: { ...CYD.board.find((c) => c.id === 'hours'), rows: [['NAME', 'CYD35', ''], ['VERSION', '0.19', ''], ['HOURS', '00127', '']] } };
const own = (panel) => panel.filter((c) => c.id !== 'screen').map((c) => at[c.id] ?? c);

export const DECK = {
  ...CYD,
  stand: [{ ...CYD.stand[0], says: 'the live twin of the 3.5" CYD, the same as without the settings: its touch works too' }],
  screen: own(CYD.screen),
  board: own(CYD.board),
};
export const SETTINGS = ALL.filter((s) => s !== 'screen');
