// The glass the plane card's instruments sit behind (panel.js), shared by all of them: the site's colours, a place in
// the panel held by four screws, and a convex dome over each dial that bends what lies deep under it, magnifying its
// middle and squeezing its edge, and by day mirrors a window high on the left. The face just under the glass shows
// pixel for pixel, as it was painted: its figures as sharp as the screen draws letters. At night (night 1) the cockpit
// is dark and the instrument's own lamps light its marks from behind the dial: the bright paints glow, the rest falls
// dark.
// An instrument brings its deepest layer as GLSL, vec3 deep(vec2 q) (the attitude's ball, a counter's drums, the
// compass card), and paints its face on the canvas fg. One WebGL context draws them all: each instrument its own
// program and its own square of the panel's canvas. Shared too: the white pointer and the red failure flags.

export const PAL = { night: '#050e22', wire: '#5ce1ff', radio: '#ffb848', high: '#eaf7ff', dim: '#7f95ad', sos: '#ff3b3b', close: '#ffe14a', good: '#7dffa8' };
// the instruments' own letters: a face made to be read small, as instruments' figures are (DIN on Windows, its
// cousins on the Mac, on Android and elsewhere). Its 0 is plain and its 3, 6 and 8 open: the site's mono writes its 0
// with a dot inside, which at 10 px fills in and reads as an 8 (400 as 488)
export const FIGURES = 'Bahnschrift, "DIN Alternate", Roboto, "Segoe UI", "Helvetica Neue", Arial, sans-serif';
export const DEG = Math.PI / 180;

// the least a word or a figure is drawn at: 9 px of the page, in the screen's own pixels. Smaller, the letters smear
// into one another at the screen's scale (a card 440 px wide shows its instruments some 136 px each)
export const LEAST = 9;
export function leastPx() {
  return LEAST * (window.devicePixelRatio || 1);
}

// a size in glass radii (letters) made no smaller than that
export function atLeast(size, Rg) {
  return Math.max(size, leastPx() / Rg);
}

// whether a size in glass radii is that big already: a word with no room to grow goes where it is not
export function readable(size, Rg) {
  return size * Rg >= leastPx() - 0.5;
}

// letters upright at x, y in glass radii (an instrument's own transform has y up). On a face, at the screen's own
// scale, they stand on whole pixels, their middle at x, y: the screen draws them sharp. Turned (a flag's), as they come
export function letters(g, s, x, y, Rg, size, color) {
  g.save();
  g.translate(x, y);
  g.scale(1 / Rg, -1 / Rg);
  g.font = `600 ${Math.round(size * Rg)}px ${FIGURES}`;
  g.fillStyle = color;
  const m = g.getTransform();
  if (m.b === 0 && m.c === 0 && Math.abs(m.a - 1) < 1e-6 && Math.abs(m.d - 1) < 1e-6) {
    g.setTransform(1, 0, 0, 1, 0, 0);
    g.textAlign = 'left';
    g.textBaseline = 'alphabetic';
    const k = g.measureText(s);
    g.fillText(s, Math.round(m.e - k.width / 2), Math.round(m.f + (k.actualBoundingBoxAscent - k.actualBoundingBoxDescent) / 2));
  } else {
    g.textAlign = 'center';
    g.textBaseline = 'middle';
    g.fillText(s, 0, 0);
  }
  g.restore();
}

function screw(g, x, y, r) {
  const head = g.createRadialGradient(x - r * 0.35, y - r * 0.35, r * 0.1, x, y, r);
  head.addColorStop(0, '#9fb3cc');
  head.addColorStop(0.6, '#4a5d78');
  head.addColorStop(1, '#1b2638');
  g.fillStyle = head;
  g.beginPath();
  g.arc(x, y, r, 0, Math.PI * 2);
  g.fill();
  g.strokeStyle = 'rgba(0, 0, 0, 0.6)';
  g.lineWidth = 1;
  g.stroke();
  g.save();
  g.translate(x, y);
  g.rotate(0.5);
  g.fillStyle = '#0b1220';
  g.fillRect(-r * 0.75, -r * 0.13, r * 1.5, r * 0.26);
  g.restore();
}

// a screw in the panel: it stands a little off the plate and throws a small shadow
export function panelScrew(g, x, y, r) {
  g.save();
  g.fillStyle = 'rgba(0, 2, 8, 0.55)';
  g.beginPath();
  g.arc(x + r * 0.25, y + r * 0.35, r * 1.1, 0, Math.PI * 2);
  g.fill();
  g.restore();
  screw(g, x, y, r);
}

// a place in the panel: the panel's own plate shows round it; the bezel throws its shadow on the plate, a screw in
// each corner holds the instrument; the glass's hole cut through all of it
function paintPanelCase(g, S, Rg) {
  const c = S / 2;
  const sh = g.createRadialGradient(c + 0.02 * S, c + 0.03 * S, Rg * 1.02, c + 0.02 * S, c + 0.03 * S, Rg * 1.24);
  sh.addColorStop(0, 'rgba(0, 2, 8, 0.6)');
  sh.addColorStop(1, 'rgba(0, 2, 8, 0)');
  g.fillStyle = sh;
  g.beginPath();
  g.arc(c + 0.02 * S, c + 0.03 * S, Rg * 1.24, 0, Math.PI * 2);
  g.fill();
  const k = S * 0.075;
  for (const [x, y] of [[k, k], [S - k, k], [k, S - k], [S - k, S - k]]) {
    panelScrew(g, x, y, S * 0.026);
  }
  const ring = g.createLinearGradient(c - Rg, c - Rg, c + Rg, c + Rg);
  ring.addColorStop(0, '#4a5f80');
  ring.addColorStop(0.5, '#17233a');
  ring.addColorStop(1, '#0a1222');
  g.fillStyle = ring;
  g.beginPath();
  g.arc(c, c, Rg * 1.11, 0, Math.PI * 2);
  g.fill();
  g.strokeStyle = 'rgba(92, 225, 255, 0.35)';
  g.lineWidth = 1;
  g.stroke();
  const bevel = g.createLinearGradient(c - Rg, c - Rg, c + Rg, c + Rg);
  bevel.addColorStop(0, '#04070e');
  bevel.addColorStop(1, '#3f5576');
  g.strokeStyle = bevel;
  g.lineWidth = Rg * 0.035;
  g.beginPath();
  g.arc(c, c, Rg * 1.018, 0, Math.PI * 2);
  g.stroke();
  g.globalCompositeOperation = 'destination-out';
  g.beginPath();
  g.arc(c, c, Rg, 0, Math.PI * 2);
  g.fill();
  g.globalCompositeOperation = 'source-over';
}

const GLASS_VS = `
attribute vec2 aPos;
varying vec2 vUv;
void main() {
  vUv = aPos * 0.5 + 0.5;
  gl_Position = vec4(aPos, 0.0, 1.0);
}`;

const GLASS_HEAD = `
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
varying vec2 vUv;
uniform vec2 uRes;
uniform float uRg;
uniform vec2 uDeepK;          // how the dome bends the deepest layer: the scale in the middle, its growth to the edge
uniform sampler2D uFace;
uniform sampler2D uCase;
uniform float uNight;         // 0 by day .. 1 at night: the cockpit dark, the instrument's own lamps lighting its marks
uniform float uLarge;         // 0 on a small dial .. 1 on a big one: how much the glow and the mirrored window may cost
const float PI = 3.14159265;
`;

const GLASS_MAIN = `
// at night only the bright paints are lit, from behind the dial by the instrument's own lamps: white, amber, red and cyan
// glow in their own colours, the plate round them falls dark
// The plate is darker than 0.25 and a paint brighter than 0.6, so the step lies just above the plate: a letter's soft
// edge, half paint half plate, stays lit and the letter keeps its shape (a step in the middle cut its edges off)
float litFace(vec4 f) {
  vec3 c = f.rgb / max(f.a, 0.001);
  return smoothstep(0.2, 0.45, max(c.r, max(c.g, c.b)));
}

// the deep layer (a ball, drums, a card) is lit inside the case: its white marks stand out, its colours fall dim.
// White by how grey it is, not how bright: a digit's soft edge or a digit seen small is a darker grey, still white
// paint, and stays lit; the sky's blue and the earth's brown are coloured, and fall dim
vec3 nightDeep(vec3 d) {
  float hi = max(d.r, max(d.g, d.b));
  float w = smoothstep(0.55, 0.8, min(d.r, min(d.g, d.b)) / max(hi, 0.02));
  return d * mix(1.0, 0.3 + 0.7 * w, uNight);
}

// what lies under the glass at p: the face's paint pixel for pixel, its figures sharp, over the deepest layer, which
// the dome magnifies in the middle and squeezes at the edge, with a faint colour fringe where it bends the most
vec3 under(vec2 p) {
  float rr = dot(p, p);
  vec2 pd = p * (uDeepK.x + uDeepK.y * rr);
  float e = 0.004 * smoothstep(0.6, 1.0, sqrt(rr));
  vec3 d = vec3(nightDeep(deep(pd * (1.0 - e))).r, nightDeep(deep(pd)).g, nightDeep(deep(pd * (1.0 + e))).b);
  vec4 f = texture2D(uFace, vUv);
  f.rgb *= mix(1.0, 0.14 + 0.86 * litFace(f), uNight);
  return d * (1.0 - f.a) + f.rgb;
}

// the glow round the lit marks at night: the lit paint near here, gathered on two rings round it
vec3 glowAt() {
  vec3 sum = vec3(0.0);
  for (int i = 0; i < 8; i++) {
    float a = float(i) * 0.7853982 + 0.39;
    vec2 d = vec2(cos(a), sin(a)) * uRg / uRes;
    vec4 s1 = texture2D(uFace, vUv + d * 0.016);
    vec4 s2 = texture2D(uFace, vUv + d * 0.034);
    sum += s1.rgb * litFace(s1) * 0.6 + s2.rgb * litFace(s2) * 0.4;
  }
  return sum / 8.0;
}

void main() {
  vec2 p = (vUv * uRes - 0.5 * uRes) / uRg;
  float r = length(p);
  vec4 cs = texture2D(uCase, vUv);
  float caseK = mix(1.0, 0.28, uNight);         // the case and the panel round it: only what light is left in the cockpit
  if (r > 1.04) {
    gl_FragColor = vec4(cs.rgb * caseK, cs.a);
    return;
  }
  vec3 col = under(p);
  // the glow spreads a figure by one or two pixels: on a big dial a halo round it, on a small one it fills the holes
  // of its 0, 6 and 8 and the figures blur. So only where the figures are big
  if (uNight * uLarge > 0.0) {
    col += glowAt() * vec3(0.8, 0.95, 1.0) * 0.6 * uNight * uLarge;
  }
  // the bezel's lip shades the edge, most on the side the light comes from
  vec2 dir = r > 0.0001 ? p / r : vec2(0.0, 1.0);
  float side = 0.5 + 0.5 * dot(dir, normalize(vec2(-0.6, 0.8)));
  col *= 1.0 - smoothstep(0.78, 1.0, r) * (0.25 + 0.40 * side);
  // where the dome turns down at its edge it bends the light hardest: a darker ring
  col *= 1.0 - 0.45 * smoothstep(0.90, 0.995, r);
  col *= vec3(0.95, 0.985, 1.0);
  // the dome's surface: flat in the middle, turning down towards the rim
  float tilt = 1.2 * r * r * r;
  vec3 n = vec3(dir * sin(tilt), cos(tilt));
  vec3 R = reflect(vec3(0.0, 0.0, -1.0), n);
  float fres = 0.05 + 0.6 * pow(1.0 - n.z, 3.0);
  vec3 env = mix(vec3(0.02, 0.05, 0.10), vec3(0.12, 0.22, 0.34), smoothstep(-0.3, 0.8, R.y));
  env += vec3(0.08, 0.30, 0.40) * smoothstep(0.3, 0.95, dot(R, normalize(vec3(0.7, -0.6, 0.4))));
  col = col * (1.0 - fres * mix(1.0, 0.4, uNight)) + env * fres * mix(1.0, 0.12, uNight);   // at night the dome mirrors the dark
  // a window high on the left, mirrored in the dome: a curved band of light
  vec3 L = normalize(vec3(-0.55, 0.62, 0.56));
  vec3 tx = normalize(vec3(L.y, -L.x, 0.0));
  vec3 ty = cross(tx, L);
  float rl = dot(R, L);
  vec2 lp = vec2(dot(R, tx), dot(R, ty)) / max(rl, 0.05);
  float win = step(0.0, rl) * (1.0 - smoothstep(0.22, 0.46, abs(lp.x))) * (1.0 - smoothstep(0.08, 0.26, abs(lp.y)));
  float spark = pow(max(dot(R, normalize(vec3(0.5, 0.68, 0.53))), 0.0), 900.0);
  float sheen = 0.06 * (1.0 - smoothstep(0.0, 1.1, length(p - vec2(-0.3, 0.42))));
  float broad = 0.11 * smoothstep(0.80, 0.985, dot(R, normalize(vec3(-0.42, 0.72, 0.55))));
  // the window and the sun in it: only by day. On a small dial fainter: the light it lays over the dark plate round the
  // figures takes their contrast, and small figures have the least to give
  float day = (1.0 - uNight) * mix(0.55, 1.0, uLarge);
  col += (vec3(0.80, 0.93, 1.0) * (win * 0.38 + sheen + broad) + vec3(1.0) * spark * 0.7) * day;
  // a thin rim of light where the glass meets the bezel
  float rim = smoothstep(0.95, 0.985, r) * (1.0 - smoothstep(0.985, 1.0, r));
  col += vec3(0.45, 0.85, 1.0) * rim * (0.06 + 0.32 * side) * mix(1.0, 0.5, uNight);
  gl_FragColor = vec4(col * (1.0 - cs.a) + cs.rgb * caseK, 1.0);
}`;

function shader(gl, type, src) {
  const s = gl.createShader(type);
  gl.shaderSource(s, src);
  gl.compileShader(s);
  if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) {
    throw new Error(gl.getShaderInfoLog(s));
  }
  return s;
}

// the one triangle that covers an instrument's square, one for the context
const TRIANGLES = new WeakMap();
function triangle(gl) {
  if (!TRIANGLES.has(gl)) {
    const b = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, b);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]), gl.STATIC_DRAW);
    TRIANGLES.set(gl, b);
  }
  return TRIANGLES.get(gl);
}

// one instrument in the panel's context: S its side in the canvas's pixels; its case (the bezel and four screws), its
// face (painted on fg), the glass over them and the deep layer it brings. deepK says how hard the dome bends that
// layer. x, y: where its square's lower left corner is in the canvas
export class Glass {
  constructor(gl, S, deepCode, deepK) {
    this.gl = gl;
    this.S = S;
    this.Rg = S * 0.4;
    this.deepK = deepK;
    this.x = 0;
    this.y = 0;
    this.face = document.createElement('canvas');
    this.face.width = S;
    this.face.height = S;
    this.fg = this.face.getContext('2d');
    const box = document.createElement('canvas');
    box.width = S;
    box.height = S;
    paintPanelCase(box.getContext('2d'), S, this.Rg);
    const prog = gl.createProgram();
    this.shaders = [shader(gl, gl.VERTEX_SHADER, GLASS_VS), shader(gl, gl.FRAGMENT_SHADER, GLASS_HEAD + deepCode + GLASS_MAIN)];
    for (const s of this.shaders) {
      gl.attachShader(prog, s);
    }
    gl.linkProgram(prog);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
      throw new Error(gl.getProgramInfoLog(prog));
    }
    this.prog = prog;
    this.locs = {};
    this.tex = [];
    this.at = gl.getAttribLocation(prog, 'aPos');
    gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
    gl.pixelStorei(gl.UNPACK_PREMULTIPLY_ALPHA_WEBGL, true);
    this.texture(1, 'uFace', this.face, false);
    this.texture(2, 'uCase', box, false);
    gl.uniform2f(this.loc('uRes'), S, S);
    gl.uniform1f(this.loc('uRg'), this.Rg);
    gl.uniform2f(this.loc('uDeepK'), deepK[0], deepK[1]);
    gl.uniform1f(this.loc('uNight'), 0);
    // big: its figures some 16 px of the page or more (0.18 of a glass radius 90 px). The page's pixels, not the
    // screen's: the glow's reach and a figure's strokes grow together with the screen's density
    const page = this.Rg / (window.devicePixelRatio || 1);
    const t = Math.min(1, Math.max(0, (page - 80) / 40));
    gl.uniform1f(this.loc('uLarge'), t * t * (3 - 2 * t));
    this.night = 0;                             // 0 by day .. 1 at night, set before draw
    this.nightSent = 0;
  }

  use() {
    this.gl.useProgram(this.prog);
  }

  loc(name) {
    if (!(name in this.locs)) {
      this.locs[name] = this.gl.getUniformLocation(this.prog, name);
    }
    return this.locs[name];
  }

  // a texture on its own unit, tied to the sampler of that name; mip for one seen smaller than it was painted
  texture(unit, name, src, mip) {
    const gl = this.gl;
    this.use();
    const t = gl.createTexture();
    gl.activeTexture(gl.TEXTURE0 + unit);
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, src);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    if (mip) {
      gl.generateMipmap(gl.TEXTURE_2D);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR);
      const an = gl.getExtension('EXT_texture_filter_anisotropic');
      if (an) {
        gl.texParameterf(gl.TEXTURE_2D, an.TEXTURE_MAX_ANISOTROPY_EXT, Math.min(8, gl.getParameter(an.MAX_TEXTURE_MAX_ANISOTROPY_EXT)));
      }
    } else {
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
    }
    gl.uniform1i(this.loc(name), unit);
    this.tex[unit] = t;
    return t;
  }

  // the face painted on fg: sent, and the glass drawn over it in this instrument's square
  draw() {
    const gl = this.gl;
    this.use();
    if (this.night !== this.nightSent) {
      this.nightSent = this.night;
      gl.uniform1f(this.loc('uNight'), this.night);
    }
    for (let u = 0; u < this.tex.length; u++) {
      if (this.tex[u]) {
        gl.activeTexture(gl.TEXTURE0 + u);
        gl.bindTexture(gl.TEXTURE_2D, this.tex[u]);
      }
    }
    gl.activeTexture(gl.TEXTURE1);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, this.face);
    gl.bindBuffer(gl.ARRAY_BUFFER, triangle(gl));
    gl.enableVertexAttribArray(this.at);
    gl.vertexAttribPointer(this.at, 2, gl.FLOAT, false, 0, 0);
    gl.viewport(this.x, this.y, this.S, this.S);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
  }

  // its program, shaders and textures given back to the context
  free() {
    const gl = this.gl;
    for (const t of this.tex) {
      if (t) {
        gl.deleteTexture(t);
      }
    }
    for (const s of this.shaders) {
      gl.deleteShader(s);
    }
    gl.deleteProgram(this.prog);
  }
}

// the white pointer, drawn upright to tip (glass radii) and turned a radians to the right: a blade with a fold down
// its middle, a dark counterweight for a tail, a hub; it stands off the dial and throws its shadow on it
function bladePath(g, B, tip) {
  g.beginPath();
  g.moveTo(-0.024 * B, 0);
  g.lineTo(-0.016 * B, tip * 0.72);
  g.lineTo(0, tip);
  g.lineTo(0.016 * B, tip * 0.72);
  g.lineTo(0.024 * B, 0);
  g.closePath();
}

function tailPath(g, B) {
  g.beginPath();
  g.moveTo(0.024 * B, 0);
  g.lineTo(-0.024 * B, 0);
  g.lineTo(-0.032 * B, -0.17);
  g.arc(0, -0.17, 0.032 * B, Math.PI, 2 * Math.PI);
  g.closePath();
}

export function drawPointer(g, a, px, Rg, B, tip) {
  g.save();
  g.rotate(-a);                               // the face's y is up: a turn to the right is a negative angle
  g.save();
  g.shadowColor = 'rgba(0, 3, 12, 0.6)';
  g.shadowBlur = 0.03 * Rg;
  g.shadowOffsetX = 0.016 * Rg;
  g.shadowOffsetY = 0.03 * Rg;               // device pixels: down and right, away from the light
  g.fillStyle = '#1b2c48';
  tailPath(g, B);
  g.fill();
  g.fillStyle = PAL.high;
  bladePath(g, B, tip);
  g.fill();
  g.restore();
  g.fillStyle = 'rgba(70, 100, 140, 0.28)';
  g.beginPath();
  g.moveTo(0, 0);
  g.lineTo(0.024 * B, 0);
  g.lineTo(0.016 * B, tip * 0.72);
  g.lineTo(0, tip);
  g.closePath();
  g.fill();
  g.strokeStyle = 'rgba(2, 8, 22, 0.9)';
  g.lineWidth = px;
  tailPath(g, B);
  g.stroke();
  bladePath(g, B, tip);
  g.stroke();
  g.restore();
  drawHub(g, px, Rg, 0.062 * B);
}

function drawHub(g, px, Rg, r) {
  const hub = g.createRadialGradient(-r * 0.35, r * 0.35, r * 0.1, 0, 0, r);
  hub.addColorStop(0, '#6a82a6');
  hub.addColorStop(0.55, '#223350');
  hub.addColorStop(1, '#0b1426');
  g.save();
  g.shadowColor = 'rgba(0, 3, 12, 0.6)';
  g.shadowBlur = 0.025 * Rg;
  g.shadowOffsetX = 0.01 * Rg;
  g.shadowOffsetY = 0.018 * Rg;
  g.fillStyle = hub;
  g.beginPath();
  g.arc(0, 0, r, 0, Math.PI * 2);
  g.fill();
  g.restore();
  g.strokeStyle = 'rgba(92, 225, 255, 0.45)';
  g.lineWidth = px;
  g.stroke();
}

// the failure flag of a gyro instrument: red, spring-loaded, it swings out from behind the dial on its pivot when the
// data cannot be trusted. Shown it points to the left, so its letters are turned to read
export function drawPennant(g, a, pivot, px, Rg, text, size) {
  const big = atLeast(size, Rg);
  const half = Math.max(0.085, big * 0.71);   // as wide as its letters want: at a small size they grow (LEAST)
  g.save();
  g.translate(pivot[0], pivot[1]);
  g.rotate(a);
  g.shadowColor = 'rgba(0, 0, 0, 0.55)';
  g.shadowBlur = 0.03 * Rg;
  g.shadowOffsetX = 0.012 * Rg;
  g.shadowOffsetY = 0.02 * Rg;
  g.beginPath();
  g.moveTo(0, -half);
  g.lineTo(0.6, -half);
  g.lineTo(0.72, 0);
  g.lineTo(0.6, half);
  g.lineTo(0, half);
  g.closePath();
  const paint = g.createLinearGradient(0, half, 0, -half);
  paint.addColorStop(0, '#ff6b5e');
  paint.addColorStop(1, '#c41e28');
  g.fillStyle = paint;
  g.fill();
  g.shadowColor = 'transparent';
  g.strokeStyle = 'rgba(60, 0, 0, 0.85)';
  g.lineWidth = 1.2 * px;
  g.stroke();
  g.translate(0.5, 0);
  g.rotate(Math.PI);
  letters(g, text, 0, 0, Rg, big, PAL.high);
  g.restore();
}

// a spring that carries a flag between two angles: it overshoots and settles, as a real one does. worked in steps of
// 1/120 s: one step of a slow frame (0.1 s, and two of them on a still map) swung it wider each time, till it was no
// number at all and the flag stuck down; one that went wrong all the same is put back where it is going
export function springFlag(flag, aim, dt) {
  if (!Number.isFinite(flag.a) || !Number.isFinite(flag.v)) {
    flag.a = aim;
    flag.v = 0;
  }
  const span = Math.min(0.5, dt);
  const n = Math.ceil(span * 120);
  for (let i = 0; i < n; i++) {
    const h = span / n;
    flag.v += (aim - flag.a) * 320 * h - flag.v * 16 * h;
    flag.a += flag.v * h;
  }
}
