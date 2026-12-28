// The map's ground: OpenStreetMap's standard tiles round home, stitched into one picture and made a night by map.wasm
// (wasm/map.c: the film's rules, four lights a pixel), laid over the real relief (Terrain Tiles, as the site's wire
// hills), and lit by a shader: the land dark, the water darker and moving, the shores cyan, the roads amber, the
// streets white. A ring from home reveals it. By day one green for all the land, high or low (as New York's harbour
// has it), the sea lighter where it is shallow, the big roads a soft brick, brown contour lines over the hills.
// The world is in km at zoom 13: x east, z south, y up, home at 0; 36 tiles (some 22 km across at New York). A board's
// wider range takes a lower zoom (zoomFor), and its map is as big in the picture: a unit is then 2, 4 ... 32 km
// (perKm), the ground's heights lowered by the root of that, the air's left as they are. 9 tiles of the relief two zooms
// lower, each fetched once a page; nothing fetched before it is needed.
import * as THREE from 'three';

const TILES = 'https://tile.openstreetmap.org';
const RELIEF = 'https://s3.amazonaws.com/elevation-tiles-prod/terrarium';
export const ZOOM = 13;
const SPAN = 6;
const EARTH = 40075.016686;
const SEGS = 192;

// ------------------------------------------------------------------ heights
// one scale for all that has a height, the ground and what flies, so they stand right against each other: a helicopter
// at 1000 ft up a valley is under the hilltop beside it, as it is. up to 500 m twice as high as it is (the relief
// reads), above that squeezed by a root, so FL400 stands some 3 km up over a map 18 km across
export function shown(km) {
  const h = Math.max(0, km);
  return h <= 0.5 ? 2 * h : 1 + 0.75 * (Math.sqrt(h) - Math.SQRT1_2);
}

// ------------------------------------------------------------------ map.wasm, and the same without it
let wx = null;
const wasmReady = (async () => {
  try {
    const res = await fetch(new URL('./map.wasm', import.meta.url));
    const { instance } = await WebAssembly.instantiate(await res.arrayBuffer(), {});
    wx = instance.exports;
    if (wx._initialize) {
      wx._initialize();
    }
  } catch (e) {
    console.warn('map.wasm did not load: the map is lit the plain way', e);
    wx = null;
  }
})();

// without the module: each pixel by its colour alone, the shore where a neighbour differs (no closing, no islands)
function nightPlain(src, w, h) {
  const out = new Uint8Array(w * h * 4), wet = new Uint8Array(w * h);
  for (let i = 0; i < w * h; i++) {
    const r = src[i * 4], g = src[i * 4 + 1], b = src[i * 4 + 2];
    wet[i] = b > r + 22 && b > 170 && g > 140 ? 1 : 0;
    if (r > 205 && r - b > 34 && r - g > 70) {
      out[i * 4] = 255;
    } else if (r > 235 && r - b > 70 && g > 170 && g < 232) {
      out[i * 4] = 158;
    } else if (r > 235 && g > 238 && b < 205) {
      out[i * 4] = 87;
    } else if (r > 250 && g > 250 && b > 250) {
      out[i * 4 + 1] = 77;
    }
  }
  for (let y = 1; y < h - 1; y++) {
    for (let x = 1; x < w - 1; x++) {
      const k = y * w + x;
      out[k * 4 + 2] = wet[k] * 255;
      const other = (wet[k - 1] !== wet[k]) + (wet[k + 1] !== wet[k]) + (wet[k - w] !== wet[k]) + (wet[k + w] !== wet[k]);
      out[k * 4 + 3] = Math.min(255, other * 128);
    }
  }
  return out;
}

async function nightOf(rgba, w, h, step) {
  await wasmReady;
  if (wx) {
    const n = w * h * 4;
    wx.hb_reset();
    const s = wx.hb_alloc(n), d = wx.hb_alloc(n);
    if (s && d) {
      new Uint8Array(wx.memory.buffer, s, n).set(rgba);  // (a view made after the room is taken: the memory may grow)
      const t0 = performance.now();
      if (wx.night(s, w, h, step, d) === 0) {
        const data = new Uint8Array(wx.memory.buffer.slice(d, d + n));
        wx.hb_reset();
        return { data, by: 'wasm', ms: performance.now() - t0 };
      }
    }
  }
  const t0 = performance.now();
  return { data: nightPlain(rgba, w, h), by: 'js', ms: performance.now() - t0 };
}

// ------------------------------------------------------------------ where things are
export function pixelOf(lat, lon, z) {
  const n = 256 * 2 ** z, s = Math.sin(lat * Math.PI / 180);
  return { x: (lon + 180) / 360 * n, y: (0.5 - Math.log((1 + s) / (1 - s)) / (4 * Math.PI)) * n };
}

export function kmPerPixel(lat, z) {
  return EARTH * Math.cos(lat * Math.PI / 180) / (256 * 2 ** z);
}

// the zoom for a board's range (km): the highest whose map has the range whole inside 0.7 of its edge, where things
// are still bright (things.js fades them from 0.62 of it to 0.98): 13 for 5 km, 8 for 200
export function zoomFor(lat, lon, km) {
  if (!Number.isFinite(km) || km <= 0) {
    return ZOOM;
  }
  for (let z = ZOOM; z > 7; z--) {
    const hp = pixelOf(lat, lon, z), kmpx = kmPerPixel(lat, z), size = SPAN * 256 * kmpx;
    const x0 = (Math.round(hp.x / 256 - SPAN / 2) * 256 - hp.x) * kmpx, z0 = (Math.round(hp.y / 256 - SPAN / 2) * 256 - hp.y) * kmpx;
    if (Math.min(-x0, -z0, x0 + size, z0 + size) * 0.7 >= km) {
      return z;
    }
  }
  return 7;
}

// url: a promise of its ImageBitmap (null if it failed). The newest 200 are kept, a few places' worth; one that failed
// is not kept, so the next look at the place asks for it again
const pictures = new Map();
function picture(url) {
  let p = pictures.get(url);
  if (p) {
    pictures.delete(url);                               // used again: the newest
  } else {
    p = fetch(url, { mode: 'cors' })
      .then((r) => (r.ok ? r.blob() : Promise.reject(new Error(`${r.status}`))))
      .then((b) => createImageBitmap(b))
      .catch((e) => {
        console.warn(url, e);
        pictures.delete(url);
        return null;
      });
  }
  pictures.set(url, p);
  if (pictures.size > 200) {
    pictures.delete(pictures.keys().next().value);      // the one longest unused
  }
  return p;
}

function canvasOf(w, h) {
  const c = typeof OffscreenCanvas === 'function' ? new OffscreenCanvas(w, h) : Object.assign(document.createElement('canvas'), { width: w, height: h });
  return [c, c.getContext('2d', { willReadFrequently: true })];
}

// ------------------------------------------------------------------ a place
// all a place needs from the network, then made into the ground: { mesh, water(x, z), ground(x, z), fade, ... }
// zoom: the tiles' (13, lower for a board's wider range); mx, mz: the map's middle in the world's units, home's at
// first, a thing's followed out to the edge after (main.js keepGround)
export async function loadPlace(lat, lon, progress, zoom = ZOOM, mx = 0, mz = 0) {
  const perKm = 2 ** (zoom - ZOOM), lift = Math.sqrt(perKm);   // the world's units a km; the ground's heights times its root
  const hp = pixelOf(lat, lon, zoom), kmpx = kmPerPixel(lat, zoom) * perKm, n = 2 ** zoom;   // (units a pixel: 13's)
  const tx0 = Math.round((hp.x + mx / kmpx) / 256 - SPAN / 2), ty0 = Math.round((hp.y + mz / kmpx) / 256 - SPAN / 2);
  const W = SPAN * 256;
  const [cv, cx] = canvasOf(W, W);
  cx.fillStyle = 'rgb(242,239,233)';                    // a tile that did not come: land
  cx.fillRect(0, 0, W, W);
  let got = 0, failed = 0;
  const jobs = [];
  for (let j = 0; j < SPAN; j++) {
    for (let i = 0; i < SPAN; i++) {
      const tx = ((tx0 + i) % n + n) % n, ty = ty0 + j;
      if (ty < 0 || ty >= n) {
        continue;
      }
      jobs.push(picture(`${TILES}/${zoom}/${tx}/${ty}.png`).then((bm) => {
        if (bm) {
          cx.drawImage(bm, i * 256, j * 256);
        } else {
          failed++;
        }
        got++;
        if (progress) {
          progress(got / (SPAN * SPAN));
        }
      }));
    }
  }
  const relief = reliefOf(tx0 * 256, ty0 * 256, W, zoom);
  await Promise.all(jobs);
  const night = await nightOf(cx.getImageData(0, 0, W, W).data, W, W, 2 ** (14 - zoom));
  const heights = await relief;

  const tex = new THREE.DataTexture(night.data, W, W, THREE.RGBAFormat, THREE.UnsignedByteType);
  tex.generateMipmaps = true;
  tex.minFilter = THREE.LinearMipmapLinearFilter;
  tex.magFilter = THREE.LinearFilter;
  tex.flipY = false;
  tex.needsUpdate = true;

  // the box in the world's units, and the ground under a point
  const x0 = (tx0 * 256 - hp.x) * kmpx, z0 = (ty0 * 256 - hp.y) * kmpx, size = W * kmpx;
  const lights = night.data;
  const water = (x, z) => {
    const px = Math.floor((x - x0) / kmpx), py = Math.floor((z - z0) / kmpx);
    if (px < 0 || py < 0 || px >= W || py >= W) {
      return false;
    }
    return lights[(py * W + px) * 4 + 2] > 127;
  };
  const metres = (x, z) => heights.at((x - x0) / size, (z - z0) / size);
  const ground = (x, z) => shown(metres(x, z) / 1000) * lift;   // as the mesh has it: a river up a valley is up there too
  const edge = Math.min(mx - x0, mz - z0, x0 + size - mx, z0 + size - mz);   // the nearest the map's edge comes to its middle

  const geo = new THREE.PlaneGeometry(size, size, SEGS, SEGS);
  geo.rotateX(-Math.PI / 2);
  geo.translate(x0 + size / 2, 0, z0 + size / 2);
  const pos = geo.attributes.position, elev = new Float32Array(pos.count);
  for (let i = 0; i < pos.count; i++) {
    const x = pos.getX(i), z = pos.getZ(i);
    elev[i] = metres(x, z);                             // the height as it is, the sea's floor too: the day map's colours
    pos.setY(i, shown(elev[i] / 1000) * lift);
  }
  pos.needsUpdate = true;
  geo.setAttribute('elev', new THREE.BufferAttribute(elev, 1));
  geo.computeVertexNormals();
  geo.computeBoundingSphere();

  const mat = nightMaterial(tex, x0, z0, size, edge, mx, mz);
  const mesh = new THREE.Mesh(geo, mat);
  return {
    mesh, mat, tex, water, ground, metres, edge, kmpx, lat, lon, zoom, perKm, cx: mx, cz: mz,
    report: { tiles: SPAN * SPAN - failed, failed, by: night.by, ms: night.ms, relief: heights.tiles },
    dispose() {
      geo.dispose();
      mat.dispose();
      tex.dispose();
    },
  };
}

// the heights round home from Terrain Tiles (terrarium: metres = r * 256 + g + b / 256 - 32768), two zooms under the
// map's, for its box: px0, py0 and w in the map's pixels. .at(u, v) over the box 0..1, bilinear
async function reliefOf(px0, py0, w, zoom) {
  const rz = zoom - 2, k = 2 ** (zoom - rz), n = 2 ** rz;
  const ax = px0 / k, ay = py0 / k, aw = w / k;         // the box in the relief's pixels
  const tx0 = Math.floor(ax / 256), ty0 = Math.floor(ay / 256), tx1 = Math.floor((ax + aw) / 256), ty1 = Math.floor((ay + aw) / 256);
  const cw = (tx1 - tx0 + 1) * 256, ch = (ty1 - ty0 + 1) * 256;
  const [, cx] = canvasOf(cw, ch);
  let tiles = 0;
  const jobs = [];
  for (let ty = ty0; ty <= ty1; ty++) {
    for (let tx = tx0; tx <= tx1; tx++) {
      jobs.push(picture(`${RELIEF}/${rz}/${((tx % n) + n) % n}/${ty}.png`).then((bm) => {
        if (bm) {
          cx.drawImage(bm, (tx - tx0) * 256, (ty - ty0) * 256);
          tiles++;
        }
      }));
    }
  }
  await Promise.all(jobs);
  const px = cx.getImageData(0, 0, cw, ch).data, m = new Float32Array(cw * ch);
  for (let i = 0; i < cw * ch; i++) {
    // where a tile did not come the canvas is empty, and nothing at all would read as 32 km under the sea
    m[i] = px[i * 4 + 3] ? px[i * 4] * 256 + px[i * 4 + 1] + px[i * 4 + 2] / 256 - 32768 : 0;
  }
  despike(m, cw, ch);
  // the sea's floor: zoom 11's tiles have the sea as 0, zoom 10's still have its depths (measured off Monaco: nothing
  // below 0 at 11, down to -2206 m at 10). where the map has sea, zoom 10's depth goes under it, for the day map's blues;
  // the land stays zoom 11's, but for a tile of it that did not come: zoom 10's, coarser. the mesh shows no depths
  // (shown() takes 0 for them), only the colours do
  let sea = false;
  for (let i = 0; i < cw * ch && tiles; i++) {
    if (m[i] <= 0) {
      sea = true;
      break;
    }
  }
  if (sea) {
    const n10 = n / 2, sx0 = Math.floor(tx0 / 2), sy0 = Math.floor(ty0 / 2), sx1 = Math.floor(tx1 / 2), sy1 = Math.floor(ty1 / 2);
    const sw = (sx1 - sx0 + 1) * 256, sh = (sy1 - sy0 + 1) * 256;
    const [, sc] = canvasOf(sw, sh);
    let got = 0;
    const deep = [];
    for (let ty = sy0; ty <= sy1; ty++) {
      for (let tx = sx0; tx <= sx1; tx++) {
        deep.push(picture(`${RELIEF}/${rz - 1}/${((tx % n10) + n10) % n10}/${ty}.png`).then((bm) => {
          if (bm) {
            sc.drawImage(bm, (tx - sx0) * 256, (ty - sy0) * 256);
            got++;
          }
        }));
      }
    }
    await Promise.all(deep);
    if (got) {
      const sp = sc.getImageData(0, 0, sw, sh).data;
      const at = (j) => (sp[j * 4 + 3] ? sp[j * 4] * 256 + sp[j * 4 + 1] + sp[j * 4 + 2] / 256 - 32768 : 0);
      for (let y = 0; y < ch; y++) {
        for (let x = 0; x < cw; x++) {
          const i = y * cw + x;
          if (m[i] > 0) {
            continue;
          }
          // this pixel's place in zoom 10's picture: half as many pixels, from its own first tile
          const u = Math.min(sw - 1.001, Math.max(0, (tx0 * 256 + x + 0.5) / 2 - sx0 * 256 - 0.5));
          const v = Math.min(sh - 1.001, Math.max(0, (ty0 * 256 + y + 0.5) / 2 - sy0 * 256 - 0.5));
          const ui = Math.floor(u), vi = Math.floor(v), fu = u - ui, fv = v - vi, j = vi * sw + ui;
          const d = (at(j) * (1 - fu) + at(j + 1) * fu) * (1 - fv) + (at(j + sw) * (1 - fu) + at(j + sw + 1) * fu) * fv;
          if (d < 0 || !px[i * 4 + 3]) {
            m[i] = d;
          }
        }
      }
    }
  }
  const ox = ax - tx0 * 256, oy = ay - ty0 * 256;
  return {
    tiles,
    at(u, v) {
      const x = Math.min(cw - 1.001, Math.max(0, ox + u * aw - 0.5)), y = Math.min(ch - 1.001, Math.max(0, oy + v * aw - 0.5));
      const xi = Math.floor(x), yi = Math.floor(y), fx = x - xi, fy = y - yi, i = yi * cw + xi;
      return (m[i] * (1 - fx) + m[i + 1] * fx) * (1 - fy) + (m[i + cw] * (1 - fx) + m[i + cw + 1] * fx) * fy;
    },
  };
}

// the relief's needles: Terrain Tiles have a few pixels far off, alone or some together (off Hong Kong's Repulse Bay six
// of them, 231 to 1257 m, in a sea 0 to 20 deep: a spike on the night map). Hampel's way: where a pixel's 3 x 3 spans
// more than 300 m, the middle of its 5 x 5 (the median) and how far its pixels are from it (their median, the MAD);
// a pixel more than 4.45 MADs off the middle, and 150 m at least, is put to it. A real top stays: the slopes round it
// are as far off, so its MAD is as big. (A 3 x 3 median alone left two of the six: 583 and 481 m.)
function despike(m, w, h) {
  const src = Float32Array.from(m), win = new Float32Array(25), dev = new Float32Array(25);
  for (let y = 2; y < h - 2; y++) {
    for (let x = 2; x < w - 2; x++) {
      const i = y * w + x;
      let lo = Infinity, hi = -Infinity;
      for (let dy = -1; dy <= 1; dy++) {
        for (let dx = -1; dx <= 1; dx++) {
          const v = src[i + dy * w + dx];
          lo = Math.min(lo, v);
          hi = Math.max(hi, v);
        }
      }
      if (hi - lo <= 300) {
        continue;
      }
      let k = 0;
      for (let dy = -2; dy <= 2; dy++) {
        for (let dx = -2; dx <= 2; dx++) {
          win[k++] = src[i + dy * w + dx];
        }
      }
      win.sort();
      const mid = win[12];
      for (let j = 0; j < 25; j++) {
        dev[j] = Math.abs(win[j] - mid);
      }
      dev.sort();
      if (Math.abs(src[i] - mid) > Math.max(150, 4.45 * dev[12])) {
        m[i] = mid;
      }
    }
  }
}

// ------------------------------------------------------------------ the night
const C = (hex, k = 1) => new THREE.Color(hex).multiplyScalar(k);   // the site's colours, made linear by three

const VERT = `
attribute float elev;
varying vec2 vW; varying vec2 vUv; varying vec3 vN; varying float vE;
uniform vec4 box;
void main() {
  vec4 w = modelMatrix * vec4(position, 1.0);
  vE = elev;
  vW = w.xz; vUv = (w.xz - box.xy) / box.zw; vN = normalize(mat3(modelMatrix) * normal);
  gl_Position = projectionMatrix * viewMatrix * w;
}`;

const FRAG = `
uniform sampler2D light; uniform sampler2D noiseTex; uniform float noisePeriod; uniform float time; uniform float reveal; uniform float revealing; uniform float fadeA; uniform float fadeB;
uniform float shimmer; uniform float grid; uniform float rings; uniform float dim; uniform vec2 moonDir; uniform float moonK; uniform float look; uniform float reliefK;
uniform vec2 mid; uniform float alpha;
uniform vec3 dBack; uniform vec3 dMajor; uniform vec3 dMinor;
uniform vec3 cBack; uniform vec3 cLand; uniform vec3 cWater; uniform vec3 cShore; uniform vec3 cWarm; uniform vec3 cWhite; uniform vec3 cRing;
uniform vec3 dLand; uniform vec3 hSea[4]; uniform vec3 cIso;
varying vec2 vW; varying vec2 vUv; varying vec3 vN; varying float vE;
// the noise, read from the clouds' picture of it (wxscene.js, made once by clouds.wasm) at p in its cells: one read
// where the sums of eight hashes were (a GT 710: the water's gleam 1.1 ms a frame by the sums, 0.14 by the picture)
float noise(vec2 p) { return texture2D(noiseTex, p / noisePeriod).r; }
// a thin line where f crosses a whole number, as wide as a pixel whatever the distance (fw: f's fwidth)
float wire(float f, float fw) { float d = abs(fract(f - 0.5) - 0.5) / max(fw, 1e-4); return 1.0 - min(d, 1.0); }
// and of the water: a full blue, deeper and darker as the sea goes down (lakes and rivers as the shallow sea)
vec3 sea(float e) {
  float dep = max(0.0, -e);
  vec3 c = mix(hSea[0], hSea[1], smoothstep(0.0, 50.0, dep));
  c = mix(c, hSea[2], smoothstep(50.0, 200.0, dep));
  return mix(c, hSea[3], smoothstep(200.0, 2000.0, dep));
}
void main() {
  vec4 L = texture2D(light, vUv);
  float d = length(vW);
  // the water moves: two noises, one slow and wide, one fine
  float shim = shimmer > 0.5 ? noise(vW * 7.0 + vec2(time * 0.35, -time * 0.25)) * noise(vW * 23.0 + vec2(-time * 0.2, time * 0.6) + 5.9) : 0.22;
  vec3 c = mix(cLand, cWater * (0.55 + 1.6 * shim), L.b);
  c += cWarm * L.r * 1.25 + cWhite * L.g * 1.1 + cShore * L.a * 1.3;
  // by day (look 1) the same map in the day's own colours: the land one green, the water by its depth, the
  // lights drawn as the roads and the town they are, not shining; the shore's line fainter. look goes between the two
  // at dusk and dawn (by night none of it is worked out)
  if (look > 0.001) {
    vec3 cd = mix(dLand, sea(vE) * (0.8 + 0.7 * shim), L.b);
    // the contour lines of the printed maps, brown: one every 50 m, every fifth (250 m) bolder. where the thin ones would
    // crowd closer than about four pixels they fade out, then the bold ones; RELIEF off takes them away with the shading
    if (vE > 0.0 && reliefK > 0.0) {
      float f = vE / 50.0, fw = fwidth(f), g = vE / 250.0, gw = fwidth(g);
      float iso = max(wire(f, fw) * 0.6 * (1.0 - smoothstep(0.12, 0.3, fw)), wire(g, gw * 1.7) * 0.9 * (1.0 - smoothstep(0.15, 0.35, gw)));
      cd = mix(cd, mix(cIso, cIso * 0.45, smoothstep(1000.0, 2500.0, vE)), iso * (1.0 - L.b) * reliefK);
    }
    cd = mix(cd, dMinor, min(1.0, sqrt(L.g) * 0.85));   // a root: a small town's thin streets show too, a big one's stay as they were
    cd = mix(cd, dMajor, min(1.0, L.r * 0.9));
    cd += cShore * L.a * 0.35;
    c = mix(c, cd, look);
  }
  if (grid > 0.5) {                                     // a faint wire over the land, a unit a square (a km at zoom 13)
    vec2 fw = fwidth(vW);
    c += cShore * max(wire(vW.x, fw.x), wire(vW.y, fw.y)) * 0.035 * (1.0 - L.b);
  }
  // the hills: lit by the moon where it is now (heavens.js), the slopes that face it lighter, the others darker, as
  // strongly as it is full and high; flat ground as it was
  float s = dot(normalize(vN).xz, moonDir) * (1.0 - L.b) * moonK * reliefK;
  c = c * (1.0 + s * mix(2.4, 0.55, look)) + cShore * max(s, 0.0) * 0.16 * (1.0 - look);   // by day softer: the light land stays under the glow
  // the range rings: 2, 5 and 8 units round home (km at zoom 13), still; a pixel draws only the one its distance is in
  // (three were 0.57 ms more)
  float rk = d < 2.5 ? 2.0 : d < 5.5 ? 5.0 : 8.0;
  c += cRing * wire(d / rk, fwidth(d) / rk) * 0.16 * rings;   // none on the board's wallpaper (main.js bare)
  // the reveal: dark ahead of the ring, a bright edge on it, the land just passed brighter for a moment. only while it
  // runs: once the place is up reveal is 1e4 (main.js) and none of it changes a pixel
  if (reveal < 1e3) {
    float front = d - reveal;
    float lit = 1.0 - smoothstep(-0.05, 0.12, front);
    float after = revealing * exp(min(front, 0.0) / 0.7) * lit;
    c *= lit * (1.0 + 1.4 * after);
    c += cRing * revealing * (exp(-front * front / 0.0016) * 2.2 + exp(-front * front / 0.06) * 0.35);
    c += cWater * (1.0 - lit) * L.b * shim * 0.5;        // ahead of the ring: only the water's own gleam
  }
  // far off it goes into the night the sky has: no edge to be seen
  c = mix(mix(cBack, dBack, look), c, (1.0 - smoothstep(fadeA, fadeB, length(vW - mid))) * dim);   // round the map's middle
  gl_FragColor = vec4(c, alpha);                       // (alpha under 1 only while a map left behind fades: main.js)
  #include <colorspace_fragment>
}`;

function nightMaterial(tex, x0, z0, size, edge, cx, cz) {
  return new THREE.ShaderMaterial({
    vertexShader: VERT,
    fragmentShader: FRAG,
    uniforms: {
      light: { value: tex },
      noiseTex: { value: null },                        // main.js: the clouds' noise, when it is made
      noisePeriod: { value: 16 },
      box: { value: new THREE.Vector4(x0, z0, size, size) },
      time: { value: 0 },
      reveal: { value: 0 },
      revealing: { value: 1 },
      fadeA: { value: edge * 0.62 },
      fadeB: { value: edge * 0.98 },
      mid: { value: new THREE.Vector2(cx, cz) },
      alpha: { value: 1 },
      shimmer: { value: 1 },
      grid: { value: 1 },
      rings: { value: 1 },
      dim: { value: 1 },
      moonDir: { value: new THREE.Vector2(-Math.SQRT1_2, -Math.SQRT1_2) },
      moonK: { value: 1 },
      look: { value: 0 },
      reliefK: { value: 1 },
      dBack: { value: C('#17324f') },
      dMajor: { value: C('#b86a50', 0.8) },             // by day the roads as a road map has them: the big ones a soft brick,
      dMinor: { value: C('#cfc6ba', 0.85) },            // the streets a light warm grey, so a town is a grey patch on the green
      dLand: { value: C('#2f8f3a', 0.85) },             // the land by day, all of it: New York's green, Trencin's hills too
      hSea: { value: ['#3fa2e6', '#2a8ad8', '#1b68c0', '#0e3d8a'].map((h) => C(h)) },   // 0, 50, 200, 2000 m down
      cIso: { value: C('#9a4a18', 0.85) },             // the contour lines' brown
      cBack: { value: C('#050e22', 0.5) },
      cLand: { value: C('#050e22', 0.55) },
      cWater: { value: C('#03122e', 0.9) },
      cShore: { value: C('#5ce1ff', 1.0) },
      cWarm: { value: C('#ffb848', 1.0) },
      cWhite: { value: C('#eaf7ff', 1.0) },
      cRing: { value: C('#5ce1ff', 1.0) },
    },
  });
}
