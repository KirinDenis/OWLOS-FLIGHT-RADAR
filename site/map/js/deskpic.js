// The board's wallpaper (firmware/main/deskpic.c): the map's picture packed as ViewOwl packs a frame, its format 0x03.
// A palette of at most 255 colours, made by an octree from the colours as the board's glass shows them (RGB565, as
// ViewOwl's grabber does with ImageSharp's OctreeQuantizer); then each pixel's number, in LZ4 blocks of 4096, the
// plain greedy way. No dithering: it made the frame half as big again (165 KB to 246 KB for Hong Kong by night) and
// the picture no truer. The board unpacks it with ViewOwl's own decoder (firmware/main/lz4_block.c).
//   [0x03] [colours n] [n x RGB565, high byte first] [blocks, low byte first] then each block: its size, low byte first
//   (bit 15: stored as it is, LZ4 made it no smaller), then its bytes

const BLOCK = 4096;                                     // ViewOwl's LZ4_BLOCK_SIZE: the pixels' numbers a block

const wide5 = (v) => (v << 3) | (v >> 2);               // a 5 or 6 bit channel back to 8, as the glass shows it
const wide6 = (v) => (v << 2) | (v >> 4);

// the palette of rgba's colours: at most `most`, each an RGB565 word
function paletteOf(rgba, n, most) {
  const levels = [[], [], [], [], [], [], [], []];     // the nodes of each level that can still be folded, the newest last
  let leaves = 0;
  const make = (level) => {
    const t = { kid: null, n: 0, r: 0, g: 0, b: 0, leaf: level === 8 };
    if (t.leaf) {
      leaves++;
    } else {
      t.kid = [null, null, null, null, null, null, null, null];
      levels[level].push(t);
    }
    return t;
  };
  const root = make(0);
  for (let i = 0; i < n; i++) {
    const r = wide5(rgba[i * 4] >> 3), g = wide6(rgba[i * 4 + 1] >> 2), b = wide5(rgba[i * 4 + 2] >> 3);
    let t = root;
    for (let level = 0; !t.leaf; level++) {
      const bit = 7 - level;
      const k = (((r >> bit) & 1) << 2) | (((g >> bit) & 1) << 1) | ((b >> bit) & 1);
      if (!t.kid[k]) {
        t.kid[k] = make(level + 1);
      }
      t = t.kid[k];
    }
    t.n++;
    t.r += r;
    t.g += g;
    t.b += b;
  }
  // too many: the deepest node made last takes its children's pixels, and so on up
  while (leaves > most) {
    let level = 7;
    while (level > 0 && !levels[level].length) {
      level--;
    }
    const t = levels[level].pop();
    if (!t) {
      break;
    }
    let kids = 0;
    for (let k = 0; k < 8; k++) {
      const c = t.kid[k];
      if (c) {
        t.n += c.n;
        t.r += c.r;
        t.g += c.g;
        t.b += c.b;
        t.kid[k] = null;
        kids++;
      }
    }
    t.leaf = true;
    leaves -= kids - 1;
  }
  const pal = [];
  const walk = (t) => {
    if (t.leaf) {
      if (t.n && pal.length < most) {
        const r = Math.floor(t.r / t.n), g = Math.floor(t.g / t.n), b = Math.floor(t.b / t.n);
        pal.push(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
      }
      return;
    }
    for (const c of t.kid) {
      if (c) {
        walk(c);
      }
    }
  };
  walk(root);
  return pal;
}

// one block of LZ4: matches of 4 bytes and more found by a hash of the next 4 (4096 of them), the first that fits taken.
// LZ4's rules: no match starts in the last 12 bytes, the last 5 are literals. Its length, its bytes in out
function lz4Block(src, at, n, out) {
  const hash = new Int32Array(4096).fill(-1);
  const rd = (i) => src[at + i] | (src[at + i + 1] << 8) | (src[at + i + 2] << 16) | (src[at + i + 3] << 24);
  let o = 0;
  const len = (v) => {
    while (v >= 255) {
      out[o++] = 255;
      v -= 255;
    }
    out[o++] = v;
  };
  const literals = (from, ln, ml) => {
    out[o++] = (Math.min(ln, 15) << 4) | Math.min(ml, 15);
    if (ln >= 15) {
      len(ln - 15);
    }
    for (let k = 0; k < ln; k++) {
      out[o++] = src[at + from + k];
    }
  };
  let anchor = 0, i = 0;
  const mflimit = n - 12, last = n - 5;
  while (i < mflimit) {
    const seq = rd(i);
    const h = Math.imul(seq, 2654435761 | 0) >>> 20;
    const ref = hash[h];
    hash[h] = i;
    if (ref >= 0 && rd(ref) === seq) {
      let m = 4;
      while (i + m < last && src[at + ref + m] === src[at + i + m]) {
        m++;
      }
      literals(anchor, i - anchor, m - 4);
      out[o++] = (i - ref) & 255;
      out[o++] = (i - ref) >> 8;
      if (m - 4 >= 15) {
        len(m - 4 - 15);
      }
      i += m;
      anchor = i;
    } else {
      i++;
    }
  }
  out[o++] = Math.min(n - anchor, 15) << 4;
  if (n - anchor >= 15) {
    len(n - anchor - 15);
  }
  for (let k = anchor; k < n; k++) {
    out[o++] = src[at + k];
  }
  return o;
}

// rgba (w x h, as the canvas reads it, from the top row) into the frame: { bytes, colours, error }, error the mean
// difference a channel, of 255, from the picture as it was
export function packFrame(rgba, w, h, most = 255) {
  const n = w * h;
  const pal = paletteOf(rgba, n, Math.min(255, most));
  const px = pal.map((c) => [wide5(c >> 11), wide6((c >> 5) & 63), wide5(c & 31)]);
  const near = new Int16Array(65536).fill(-1);          // the nearest colour, kept for each RGB565 colour asked
  const idx = new Uint8Array(n);
  let diff = 0;
  for (let i = 0; i < n; i++) {
    const r = rgba[i * 4], g = rgba[i * 4 + 1], b = rgba[i * 4 + 2];
    const key = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
    let k = near[key];
    if (k < 0) {
      const rr = wide5(key >> 11), gg = wide6((key >> 5) & 63), bb = wide5(key & 31);
      let bd = 1 << 30;
      k = 0;
      for (let j = 0; j < px.length; j++) {
        const dr = rr - px[j][0], dg = gg - px[j][1], db = bb - px[j][2];
        const d = dr * dr + dg * dg + db * db;
        if (d < bd) {
          bd = d;
          k = j;
        }
      }
      near[key] = k;
    }
    idx[i] = k;
    diff += Math.abs(r - px[k][0]) + Math.abs(g - px[k][1]) + Math.abs(b - px[k][2]);
  }
  const blocks = Math.ceil(n / BLOCK);
  const out = new Uint8Array(4 + pal.length * 2 + blocks * (BLOCK + 2));
  const tmp = new Uint8Array(BLOCK + Math.ceil(BLOCK / 255) + 64);
  let o = 0;
  out[o++] = 0x03;
  out[o++] = pal.length;
  for (const c of pal) {
    out[o++] = c >> 8;
    out[o++] = c & 255;
  }
  out[o++] = blocks & 255;
  out[o++] = blocks >> 8;
  for (let b = 0; b < blocks; b++) {
    const at = b * BLOCK, len = Math.min(BLOCK, n - at);
    const cl = lz4Block(idx, at, len, tmp);
    if (cl >= len) {
      out[o++] = len & 255;
      out[o++] = (len >> 8) | 0x80;
      out.set(idx.subarray(at, at + len), o);
      o += len;
    } else {
      out[o++] = cl & 255;
      out[o++] = cl >> 8;
      out.set(tmp.subarray(0, cl), o);
      o += cl;
    }
  }
  return { bytes: out.slice(0, o), colours: pal.length, error: diff / (n * 3) };
}

// one block of LZ4 back, as the board's lz4_block.c undoes it: into out from at, want bytes. How many it made, -1 if
// it is not LZ4 or would make more
function unlz4(src, from, size, out, at, want) {
  const end = from + size, stop = at + want;
  let i = from, o = at;
  while (i < end) {
    const token = src[i++];
    let ln = token >> 4;
    if (ln === 15) {
      let b = 255;
      while (b === 255 && i < end) {
        b = src[i++];
        ln += b;
      }
    }
    if (i + ln > end || o + ln > stop) {
      return -1;
    }
    for (let k = 0; k < ln; k++) {
      out[o++] = src[i++];
    }
    if (i === end) {
      break;                                            // the last literals: no match after them
    }
    if (i + 2 > end) {
      return -1;
    }
    const back = src[i] | (src[i + 1] << 8);
    i += 2;
    let m = token & 15;
    if (m === 15) {
      let b = 255;
      while (b === 255 && i < end) {
        b = src[i++];
        m += b;
      }
    }
    m += 4;
    if (back === 0 || o - back < at || o + m > stop) {
      return -1;
    }
    for (let k = 0; k < m; k++, o++) {
      out[o] = out[o - back];                           // byte by byte: a match may run on into itself
    }
  }
  return o - at;
}

// the frame back into the picture, as the board unpacks it (deskpic.c unpack): its 256 colours, 4 bytes each, 0x00RRGGBB
// low byte first, then the w * h pixels' numbers into them. What the board's twin is handed (flow.js Screen.desk);
// null: not a frame 0x03 of this size
export function unpackFrame(f, w, h) {
  const n = w * h;
  if (f.length < 4 || f[0] !== 0x03 || f[1] === 0 || 2 + f[1] * 2 + 2 > f.length) {
    return null;
  }
  const np = f[1];
  const out = new Uint8Array(1024 + n);
  const pal = new DataView(out.buffer);
  let o = 2;
  for (let k = 0; k < np; k++) {
    const c = (f[o] << 8) | f[o + 1];
    pal.setUint32(k * 4, (wide5(c >> 11) << 16) | (wide6((c >> 5) & 63) << 8) | wide5(c & 31), true);
    o += 2;
  }
  const blocks = f[o] | (f[o + 1] << 8);
  o += 2;
  if (blocks !== Math.ceil(n / BLOCK)) {
    return null;
  }
  for (let b = 0; b < blocks; b++) {
    if (o + 2 > f.length) {
      return null;
    }
    const s = f[o] | (f[o + 1] << 8), size = s & 0x7fff, want = Math.min(BLOCK, n - b * BLOCK), at = 1024 + b * BLOCK;
    o += 2;
    if (o + size > f.length) {
      return null;
    }
    if (s & 0x8000) {                                   // kept as it was: LZ4 made it no smaller
      if (size !== want) {
        return null;
      }
      out.set(f.subarray(o, o + size), at);
    } else if (unlz4(f, o, size, out, at, want) !== want) {
      return null;
    }
    o += size;
  }
  for (let i = 1024; i < out.length; i++) {
    if (out[i] >= np) {
      return null;                                      // a pixel past the palette
    }
  }
  return out;
}
