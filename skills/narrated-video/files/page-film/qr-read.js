// reads a QR code back off a frame of the finished film, so nobody gets a code that does not scan:
//   node qr-read.js FILM.mp4 SECONDS [X Y W H]       X Y W H: where to look, when other bright things are in the frame
// for the short codes films carry: versions 1 to 4 (up to 33 points a side), upright, dark on light, text as bytes.
// it corrects no errors: when the words come out right, every point that matters is right
const { execFileSync } = require('child_process');

const [file, seconds, ...area] = process.argv.slice(2);
const FFMPEG = process.env.FFMPEG || 'ffmpeg';
const FFPROBE = process.env.FFPROBE || 'ffprobe';

function fail(why) {
  console.error(`no code read: ${why}`);
  process.exit(1);
}

const size = execFileSync(FFPROBE, ['-v', 'error', '-select_streams', 'v', '-show_entries', 'stream=width,height', '-of', 'csv=p=0', file], { encoding: 'utf8' });
const [W, H] = size.trim().split(',').map(Number);
const grey = execFileSync(FFMPEG, ['-v', 'error', '-ss', seconds, '-i', file, '-frames:v', '1', '-f', 'rawvideo', '-pix_fmt', 'gray', '-'], { maxBuffer: 1 << 28 });
const [X, Y, AW, AH] = area.length === 4 ? area.map(Number) : [0, 0, W, H];
const dark = (x, y) => grey[y * W + x] < 128;

// a corner mark is dark, light, dark, light, dark in the lengths 1 1 3 1 1, across and down
function markAt(x, y, dx, dy) {
  const runs = [];
  let was = dark(x, y);
  if (!was) {
    return null;
  }
  let n = 0;
  for (let i = 0; runs.length < 5; i++) {
    const px = x + dx * i;
    const py = y + dy * i;
    if (px >= X + AW || py >= Y + AH) {
      return null;
    }
    if (dark(px, py) === was) {
      n++;
    } else {
      runs.push(n);
      n = 1;
      was = !was;
    }
  }
  const one = (runs[0] + runs[1] + runs[2] + runs[3] + runs[4]) / 7;
  const fits = one >= 2 && [1, 1, 3, 1, 1].every((k, i) => Math.abs(runs[i] - k * one) < Math.max(1.5, 0.4 * one));
  return fits ? { one, long: 7 * one } : null;
}

const marks = [];
for (let y = Y; y < Y + AH; y++) {
  for (let x = X + 1; x < X + AW; x++) {
    if (!dark(x, y) || dark(x - 1, y)) {
      continue;
    }
    const across = markAt(x, y, 1, 0);
    if (!across) {
      continue;
    }
    const cx = Math.round(x + across.long / 2);
    let top = y;
    while (top > Y && dark(cx, top - 1)) {
      top--;
    }
    top = Math.round(top - 2 * across.one);                    // from the mark's middle square to its upper edge
    while (top > Y && dark(cx, top - 1)) {
      top--;
    }
    while (top < Y + AH - 1 && !dark(cx, top)) {
      top++;
    }
    const down = markAt(cx, top, 0, 1);
    if (down && Math.abs(down.long - across.long) < across.long * 0.2 && !marks.some((m) => Math.abs(m.x - x) < across.long && Math.abs(m.y - top) < across.long)) {
      marks.push({ x, y: top, long: across.long });
    }
  }
}
if (marks.length < 3) {
  fail(`${marks.length} of the 3 corner marks are seen`);
}

// the three that stand as a code's: one upper left, one to its right, one below it at the same distance
let code = null;
for (const a of marks) {
  for (const b of marks) {
    for (const c of marks) {
      const wide = b.x - a.x;
      const near = a.long * 0.3;
      if (wide > a.long && Math.abs(b.y - a.y) < near && Math.abs(c.x - a.x) < near && Math.abs(c.y - a.y - wide) < near) {
        code = { x: a.x, y: a.y, side: wide + b.long, one: (a.long + b.long + c.long) / 21 };
      }
    }
  }
}
if (!code) {
  fail('the corner marks do not make a square');
}
const N = 17 + 4 * Math.round((code.side / code.one - 17) / 4);
const version = (N - 17) / 4;
if (version < 1 || version > 4) {
  fail(`it has ${N} points a side, this reads 21 to 33`);
}

const points = [];
for (let r = 0; r < N; r++) {
  points.push([]);
  for (let c = 0; c < N; c++) {
    points[r].push(dark(Math.floor(code.x + (c + 0.5) * code.side / N), Math.floor(code.y + (r + 0.5) * code.side / N)) ? 1 : 0);
  }
}

// how it was made is written round the first corner: the level of correction and the mask
let format = 0;
for (const [r, c] of [[8, 0], [8, 1], [8, 2], [8, 3], [8, 4], [8, 5], [8, 7], [8, 8], [7, 8], [5, 8], [4, 8], [3, 8], [2, 8], [1, 8], [0, 8]]) {
  format = format * 2 + points[r][c];
}
format ^= 0x5412;
const level = ['M', 'L', 'H', 'Q'][format >> 13];
const mask = [
  (r, c) => (r + c) % 2,
  (r) => r % 2,
  (r, c) => c % 3,
  (r, c) => (r + c) % 3,
  (r, c) => (Math.floor(r / 2) + Math.floor(c / 3)) % 2,
  (r, c) => (r * c) % 2 + (r * c) % 3,
  (r, c) => ((r * c) % 2 + (r * c) % 3) % 2,
  (r, c) => ((r + c) % 2 + (r * c) % 3) % 2,
][(format >> 10) & 7];

// the points that carry no words: the corners, the two dotted lines, the small mark of versions 2 and up
function fixed(r, c) {
  const corner = (r < 9 && c < 9) || (r < 9 && c >= N - 8) || (r >= N - 8 && c < 9);
  const small = version > 1 && Math.abs(r - (N - 7)) <= 2 && Math.abs(c - (N - 7)) <= 2;
  return corner || small || r === 6 || c === 6;
}
const bits = [];
let up = true;
for (let right = N - 1; right > 0; right -= 2) {
  if (right === 6) {
    right--;
  }
  for (let k = 0; k < N; k++) {
    const r = up ? N - 1 - k : k;
    for (const c of [right, right - 1]) {
      if (!fixed(r, c)) {
        bits.push(points[r][c] ^ (mask(r, c) === 0 ? 1 : 0));
      }
    }
  }
  up = !up;
}
const bytes = [];
for (let i = 0; i + 8 <= bits.length; i += 8) {
  bytes.push(parseInt(bits.slice(i, i + 8).join(''), 2));
}

// the words lie in blocks, a byte of each in turn: how many blocks, and how many bytes of words in each
const BLOCKS = {
  1: { L: [1, 19], M: [1, 16], Q: [1, 13], H: [1, 9] },
  2: { L: [1, 34], M: [1, 28], Q: [1, 22], H: [1, 16] },
  3: { L: [1, 55], M: [1, 44], Q: [2, 17], H: [2, 13] },
  4: { L: [1, 80], M: [2, 32], Q: [2, 24], H: [4, 9] },
};
const [blocks, each] = BLOCKS[version][level];
let line = '';
for (let b = 0; b < blocks; b++) {
  for (let i = 0; i < each; i++) {
    line += bytes[i * blocks + b].toString(2).padStart(8, '0');
  }
}
if (parseInt(line.slice(0, 4), 2) !== 4) {
  fail('its words are not written as bytes, or a point is read wrong');
}
const length = parseInt(line.slice(4, 12), 2);
const words = Buffer.alloc(length);
for (let i = 0; i < length; i++) {
  words[i] = parseInt(line.slice(12 + i * 8, 20 + i * 8), 2);
}
console.log(words.toString('utf8'));
console.log(`version ${version}, level ${level}, a point is ${(code.side / N).toFixed(1)} pixels, at ${Math.round(code.x)} ${Math.round(code.y)}`);
