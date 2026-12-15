// From our chess game Shah Mat (its cast/post.js), as it is there but for `scales`: the map's glow at both sizes (2),
// the quarter only (1), and the map's own quality steps choose (main.js); and `steps`: how far FXAA follows an edge,
// Shah Mat's seven steps or FXAA 3.11's fastest three (its preset 10: 1.5, 3, 12), the map's (0.4 ms of a GT 710's
// frame at 1171x676, measured). Its words below are Shah Mat's.
//
// The picture's last step (game.js): the scene is drawn into a picture of its own (half floats: the light as it is,
// over 1 where it is bright) and from there onto the screen, tone-mapped once there - not in every material, where it
// cost a GT 710 1.5 ms a frame - and turned into the screen's colours.
// Every frame is drawn alike - moving or still - at the full resolution. (The frames drawn while something moved were
// once cheaper - 80% of the resolution - and the still one 4x multisampled: the picture went soft each time a piece
// moved and sharp again when it stopped, and players found that worse than anything: like their eyes failing.)
// The edges are smoothed one of two ways, the same in every frame:
//   'fxaa' (the default) - FXAA after the scene, our own after Timothy Lottes' FXAA 3.11: where the brightness changes
//          sharply, the edge is followed along both ways to its ends and the pixel blended across it by how far along
//          it lies; the fine painting on the figures is left alone (little sub-pixel blending). A GT 710 at 1080p: the
//          empty frame 6 ms;
//   'msaa' - 4x multisampling: cleaner on thin things (a spear, a bowstring), but its buffers alone cost the GT 710
//          8.8 ms a frame at 1080p (the empty frame 14.6 ms, the game's frame some 45) - too slow for a battle of
//          many duels. (?aa=msaa)
// And a glow round what is brighter than white - the fires, the lit glass, the lanterns' flames, a glint on gold: what is
// over the threshold, taken at a quarter of the size and blurred, and again at an eighth for a wider halo, added back
// before the tone mapping (small pictures: some 1.7 ms on a GT 710).
import * as THREE from 'three';

const VERT = 'varying vec2 vUv; void main() { vUv = position.xy * 0.5 + 0.5; gl_Position = vec4(position.xy, 0.0, 1.0); }';
const FRAG = `uniform sampler2D tex; uniform sampler2D glowA; uniform sampler2D glowB; uniform float glow; uniform vec2 px; varying vec2 vUv;
// brightness as the eye has it (squeezed: the light over white does not hide the edges in it)
float L(vec2 uv) { vec3 c = texture2D(tex, uv).rgb; float l = dot(c, vec3(0.299, 0.587, 0.114)); return sqrt(l / (1.0 + l)); }
#ifdef FXAA
// where to read the pixel from, its edge smoothed (FXAA 3.11's way, quality steps 1, 1.5, 2, 2, 2, 2, 4, 8)
vec2 fxaa(vec2 uv) {
  float m = L(uv), n = L(uv + vec2(0.0, px.y)), s = L(uv - vec2(0.0, px.y)), e = L(uv + vec2(px.x, 0.0)), w = L(uv - vec2(px.x, 0.0));
  float hi = max(max(n, s), max(max(e, w), m)), lo = min(min(n, s), min(min(e, w), m)), range = hi - lo;
  if (range < max(0.0312, hi * 0.166)) { return uv; } // no edge here: as it is
  float nw = L(uv + vec2(-px.x, px.y)), ne = L(uv + px), sw = L(uv - px), se = L(uv + vec2(px.x, -px.y));
  // which way the edge runs: across the larger change
  float horz = abs(-2.0 * w + nw + sw) + 2.0 * abs(-2.0 * m + n + s) + abs(-2.0 * e + ne + se);
  float vert = abs(-2.0 * s + sw + se) + 2.0 * abs(-2.0 * m + e + w) + abs(-2.0 * n + nw + ne);
  bool isH = horz >= vert;
  float a = isH ? n : w, b = isH ? s : e, step = isH ? px.y : px.x;
  float ga = abs(a - m), gb = abs(b - m); bool toA = ga >= gb; float grad = max(ga, gb) * 0.25;
  float edgeL = toA ? 0.5 * (a + m) : 0.5 * (b + m); if (!toA) { step = -step; } // (a: up or left; the edge between m and the side that differs more)
  vec2 along = isH ? vec2(px.x, 0.0) : vec2(0.0, px.y), at = uv + (isH ? vec2(0.0, step * 0.5) : vec2(step * 0.5, 0.0));
  // follow the edge both ways to where it ends
  vec2 p1 = at - along, p2 = at + along; float l1 = L(p1) - edgeL, l2 = L(p2) - edgeL; bool d1 = abs(l1) >= grad, d2 = abs(l2) >= grad;
  #if FXAA_STEPS == 3
  float Q[3]; Q[0] = 1.5; Q[1] = 3.0; Q[2] = 12.0;
  #else
  float Q[7]; Q[0] = 1.5; Q[1] = 2.0; Q[2] = 2.0; Q[3] = 2.0; Q[4] = 2.0; Q[5] = 4.0; Q[6] = 8.0;
  #endif
  for (int i = 0; i < FXAA_STEPS; i++) {
    if (d1 && d2) { break; }
    if (!d1) { p1 -= along * Q[i]; l1 = L(p1) - edgeL; d1 = abs(l1) >= grad; }
    if (!d2) { p2 += along * Q[i]; l2 = L(p2) - edgeL; d2 = abs(l2) >= grad; }
  }
  float t1 = isH ? uv.x - p1.x : uv.y - p1.y, t2 = isH ? p2.x - uv.x : p2.y - uv.y;
  bool near1 = t1 < t2; float dist = min(t1, t2), span = t1 + t2;
  // blended only from the end the edge really leaves from (its brightness on the other side of the middle)
  bool good = ((near1 ? l1 : l2) < 0.0) != (m - edgeL < 0.0);
  float off = good ? 0.5 - dist / span : 0.0;
  // and a little for what is smaller than a pixel (kept low: the painting on the figures stays sharp)
  float sub = clamp(abs((2.0 * (n + s + e + w) + nw + ne + sw + se) / 12.0 - m) / range, 0.0, 1.0); sub = (-2.0 * sub + 3.0) * sub * sub; sub = sub * sub * 0.35;
  off = max(off, sub);
  return uv + (isH ? vec2(0.0, off * step) : vec2(off * step, 0.0));
}
#endif
void main() {
  vec2 uv = vUv;
  #ifdef FXAA
  uv = fxaa(vUv);
  #endif
  vec3 m = texture2D(tex, uv).rgb + (texture2D(glowA, vUv).rgb * 0.6 + texture2D(glowB, vUv).rgb * 0.4) * glow;
  gl_FragColor = vec4(m, 1.0);
  #include <tonemapping_fragment>
  #include <colorspace_fragment>
}`;
// what is over the threshold `cut`, four samples round each pixel of the smaller picture (each a blend of four: a block
// of the larger one); cut 0 just makes it smaller
const BRIGHT = `uniform sampler2D tex; uniform vec2 px; uniform float cut; varying vec2 vUv;
void main() {
  vec3 c = 0.25 * (texture2D(tex, vUv - px).rgb + texture2D(tex, vUv + px).rgb + texture2D(tex, vUv + vec2(px.x, -px.y)).rgb + texture2D(tex, vUv + vec2(-px.x, px.y)).rgb);
  float l = max(c.r, max(c.g, c.b)); gl_FragColor = vec4(c * max(l - cut, 0.0) / max(l, 1e-4), 1.0);
}`;
// a blur one way (nine texels in five samples, the weights of a bell)
const BLUR = `uniform sampler2D tex; uniform vec2 dir; varying vec2 vUv;
void main() {
  vec3 c = texture2D(tex, vUv).rgb * 0.227 + (texture2D(tex, vUv + dir * 1.385).rgb + texture2D(tex, vUv - dir * 1.385).rgb) * 0.316 + (texture2D(tex, vUv + dir * 3.231).rgb + texture2D(tex, vUv - dir * 3.231).rgb) * 0.07;
  gl_FragColor = vec4(c, 1.0);
}`;

export class Post {
  // aa: 'fxaa' or 'msaa' (above); glow: how much of the glow is added (0: none), cut: from how bright it glows
  constructor(renderer, { aa = 'fxaa', glow = 0.5, cut = 1.0, scales = 2, steps = 7 } = {}) {
    this.r = renderer; this.glow = glow; this.scales = scales; this.aa = aa === 'msaa' ? 'msaa' : 'fxaa';
    this.frame = new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType, samples: this.aa === 'msaa' ? 4 : 0 });
    const small = () => new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType, depthBuffer: false });
    this.a = [small(), small()]; this.b = [small(), small()]; // (a quarter and an eighth of the size; two each, to blur back and forth)
    const black = this.black = new THREE.DataTexture(new Uint8Array([0, 0, 0, 255]), 1, 1); black.needsUpdate = true;
    this.mat = new THREE.ShaderMaterial({
      uniforms: { tex: { value: null }, glowA: { value: black }, glowB: { value: black }, glow: { value: 0 }, px: { value: new THREE.Vector2() } },
      defines: this.aa === 'fxaa' ? { FXAA: '', FXAA_STEPS: steps === 3 ? 3 : 7 } : {}, vertexShader: VERT, fragmentShader: FRAG, depthTest: false, depthWrite: false,
    });
    this.bright = new THREE.ShaderMaterial({ uniforms: { tex: { value: null }, px: { value: new THREE.Vector2() }, cut: { value: cut } }, vertexShader: VERT, fragmentShader: BRIGHT, depthTest: false, depthWrite: false });
    this.blur = new THREE.ShaderMaterial({ uniforms: { tex: { value: null }, dir: { value: new THREE.Vector2() } }, vertexShader: VERT, fragmentShader: BLUR, depthTest: false, depthWrite: false });
    this.cut = cut;
    // one triangle over the whole screen
    const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute([-1, -1, 0, 3, -1, 0, -1, 3, 0], 3));
    this.quad = new THREE.Mesh(g, this.mat); this.quad.frustumCulled = false; this.scene = new THREE.Scene(); this.scene.add(this.quad);
    this.cam = new THREE.OrthographicCamera(-1, 1, 1, -1, 0, 1); this.calls = 0; this.triangles = 0; this.size = new THREE.Vector2();
  }
  // the screen's size in pixels (the drawing buffer's)
  resize() {
    this.r.getDrawingBufferSize(this.size); const w = this.size.x, h = this.size.y;
    this.frame.setSize(w, h);
    for (const t of this.a) { t.setSize(Math.max(1, Math.round(w / 4)), Math.max(1, Math.round(h / 4))); }
    for (const t of this.b) { t.setSize(Math.max(1, Math.round(w / 8)), Math.max(1, Math.round(h / 8))); }
  }
  // the target the scene is drawn into (shaders are compiled for it: drawing into a target makes other shaders than
  // drawing onto the screen)
  get target() { return this.frame; }
  // one pass of the quad with a material into a target
  pass(mat, target) { this.quad.material = mat; this.r.setRenderTarget(target); this.r.render(this.scene, this.cam); }
  // the glow of a picture: its bright part at a quarter, blurred both ways; that at an eighth, blurred again
  glowOf(src) {
    const b = this.bright.uniforms, l = this.blur.uniforms, [a0, a1] = this.a, [b0, b1] = this.b;
    b.tex.value = src.texture; b.px.value.set(1 / src.width, 1 / src.height); b.cut.value = this.cut; this.pass(this.bright, a0);
    l.tex.value = a0.texture; l.dir.value.set(1 / a0.width, 0); this.pass(this.blur, a1);
    l.tex.value = a1.texture; l.dir.value.set(0, 1 / a0.height); this.pass(this.blur, a0);
    if (this.scales < 2) { return; }
    b.tex.value = a0.texture; b.px.value.set(0.5 / a0.width, 0.5 / a0.height); b.cut.value = 0; this.pass(this.bright, b0);
    l.tex.value = b0.texture; l.dir.value.set(1 / b0.width, 0); this.pass(this.blur, b1);
    l.tex.value = b1.texture; l.dir.value.set(0, 1 / b0.height); this.pass(this.blur, b0);
  }
  render(scene, camera) {
    const rt = this.frame;
    this.r.setRenderTarget(rt); this.r.render(scene, camera); this.calls = this.r.info.render.calls; this.triangles = this.r.info.render.triangles;
    const u = this.mat.uniforms; u.glow.value = this.glow;
    if (this.glow > 0) { this.glowOf(rt); u.glowA.value = this.a[0].texture; u.glowB.value = this.scales < 2 ? this.a[0].texture : this.b[0].texture; }
    this.r.setRenderTarget(null);
    u.tex.value = rt.texture; u.px.value.set(1 / rt.width, 1 / rt.height);
    this.quad.material = this.mat; this.r.render(this.scene, this.cam);
  }
}
