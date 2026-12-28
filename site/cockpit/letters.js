// The engraver's alphabet: each letter is the line a round cutter follows, one stroke, round at its ends, as the
// legends of a cockpit panel are cut. A capital is 10 high, y goes down from its top. [width, line]
const GLYPHS = {
  A: [6.8, 'M0 10L3.4 0L6.8 10M1.1 6.7H5.7'],
  B: [6.2, 'M0 4.8H3.6A2.6 2.6 0 0 1 3.6 10H0V0H3.2A2.4 2.4 0 0 1 3.2 4.8'],
  C: [6.4, 'M6.4 2.9A3.2 3.2 0 0 0 0 3.2V6.8A3.2 3.2 0 0 0 6.4 7.1'],
  D: [6.4, 'M0 0V10H2.8A3.6 3.6 0 0 0 6.4 6.4V3.6A3.6 3.6 0 0 0 2.8 0Z'],
  E: [5.6, 'M5.6 0H0V10H5.6M0 4.8H4.6'],
  F: [5.4, 'M5.4 0H0V10M0 4.8H4.4'],
  G: [6.4, 'M6.4 2.9A3.2 3.2 0 0 0 0 3.2V6.8A3.2 3.2 0 0 0 6.4 6.8V5.3H3.9'],
  H: [6.4, 'M0 0V10M6.4 0V10M0 4.8H6.4'],
  I: [0, 'M0 0V10'],
  J: [4.4, 'M4.4 0V7.6A2.2 2.4 0 0 1 0 7.6'],
  K: [6.3, 'M0 0V10M6.1 0L0 6.2M2.3 4.1L6.3 10'],
  L: [5.2, 'M0 0V10H5.2'],
  M: [7.8, 'M0 10V0L3.9 6.8L7.8 0V10'],
  N: [6.4, 'M0 10V0L6.4 10V0'],
  O: [6.4, 'M0 3.2A3.2 3.2 0 0 1 6.4 3.2V6.8A3.2 3.2 0 0 1 0 6.8Z'],
  P: [6.1, 'M0 10V0H3.4A2.7 2.7 0 0 1 3.4 5.4H0'],
  Q: [6.6, 'M0 3.2A3.2 3.2 0 0 1 6.4 3.2V6.8A3.2 3.2 0 0 1 0 6.8ZM4 7.4L6.6 10.3'],
  R: [6.3, 'M0 10V0H3.4A2.7 2.7 0 0 1 3.4 5.4H0M3.3 5.4L6.3 10'],
  S: [6.2, 'M6 2.4A3 2.4 0 0 0 3 0A2.9 2.4 0 0 0 .1 2.4C.1 4.2 1.6 4.6 3.1 4.95C4.8 5.35 6.2 5.8 6.2 7.5A3.1 2.5 0 0 1 3.1 10A3.1 2.5 0 0 1 0 7.5'],
  T: [6.4, 'M0 0H6.4M3.2 0V10'],
  U: [6.4, 'M0 0V6.8A3.2 3.2 0 0 0 6.4 6.8V0'],
  V: [6.6, 'M0 0L3.3 10L6.6 0'],
  W: [9.4, 'M0 0L2.2 10L4.7 2.2L7.2 10L9.4 0'],
  X: [6.4, 'M0 0L6.4 10M6.4 0L0 10'],
  Y: [6.4, 'M0 0L3.2 5L6.4 0M3.2 5V10'],
  Z: [6.2, 'M0 0H6.2L0 10H6.2'],
  0: [5.8, 'M0 3A2.9 3 0 0 1 5.8 3V7A2.9 3 0 0 1 0 7Z'],
  1: [2.4, 'M0 2.2L2.4 0V10'],
  2: [5.8, 'M.1 2.7A2.8 2.7 0 0 1 5.7 2.8C5.7 4.6 4 5.6 0 10H5.8'],
  3: [5.7, 'M.2 1.9A2.7 2.4 0 0 1 2.9 0A2.5 2.4 0 0 1 2.9 4.8H2.1M2.9 4.8A2.8 2.6 0 0 1 2.9 10A2.8 2.6 0 0 1 0 7.8'],
  4: [6, 'M4.4 10V0L0 7H6'],
  5: [5.8, 'M5.4 0H.9L.5 4.6C1.2 4 2 3.7 2.9 3.7A2.9 3.15 0 0 1 2.9 10A2.9 2.6 0 0 1 0 7.9'],
  6: [5.8, 'M5.3 1.6C4.7 .6 3.9 0 2.9 0A2.9 4 0 0 0 0 4V6.9A2.9 3.1 0 0 0 5.8 6.9A2.9 2.9 0 0 0 0 6.7'],
  7: [5.8, 'M0 0H5.8L2 10'],
  8: [5.8, 'M2.9 4.7A2.4 2.35 0 0 1 2.9 0A2.4 2.35 0 0 1 2.9 4.7A2.9 2.65 0 0 1 2.9 10A2.9 2.65 0 0 1 2.9 4.7'],
  9: [5.8, 'M.5 8.4C1.1 9.4 1.9 10 2.9 10A2.9 4 0 0 0 5.8 6V3.1A2.9 3.1 0 0 0 0 3.1A2.9 2.9 0 0 0 5.8 3.3'],
  '-': [3.4, 'M0 5.1H3.4'],
  '/': [4.4, 'M0 10L4.4 0'],
  '.': [0, 'M0 9.9V10'],
  ':': [0, 'M0 3.4V3.5M0 9.4V9.5'],
  ',': [0.8, 'M.8 9.6L0 11.6'],
  '"': [2, 'M0 0V2.6M2 0V2.6'],
  '%': [7.4, 'M0 2A1.5 2 0 0 1 3 2A1.5 2 0 0 1 0 2M4.4 8A1.5 2 0 0 1 7.4 8A1.5 2 0 0 1 4.4 8M1 10L6.4 0'],
};
const GAP = 2.5;                    // between two letters
const SPACE = 3.6;                  // a word's gap, over a letter's

// narrow: how much of its width a letter keeps where there is little room
export function textWidth(text, cap, gap = GAP, narrow = 1) {
  let w = 0;
  for (const ch of text) {
    w += (ch === ' ' ? SPACE : GLYPHS[ch][0]) + gap;
  }
  return (w - gap) * narrow * cap / 10;
}

// the whole line as one path: x its middle (or its left, its right), y the middle of the capitals
export function textPath(text, x, y, cap, align = 'center', gap = GAP, narrow = 1) {
  const s = cap / 10;
  const w = textWidth(text, cap, gap, narrow);
  let at = align === 'left' ? x : align === 'right' ? x - w : x - w / 2;
  const path = new Path2D();
  for (const ch of text) {
    if (ch === ' ') {
      at += (SPACE + gap) * narrow * s;
      continue;
    }
    const [wide, line] = GLYPHS[ch];
    path.addPath(new Path2D(line), new DOMMatrix([s * narrow, 0, 0, s, at, y - cap / 2]));
    at += (wide + gap) * narrow * s;
  }
  return path;
}
