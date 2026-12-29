// The instrument's glass: a real dome. What it mirrors is worked out for every point from the curve: the light sky
// over the coaming, a soft band bent by the glass, the same again and faint from the inner side, the light it gathers on
// the side away from it. It only adds light, the figures stay under it.
import * as THREE from '../map/vendor/three/three.module.min.js';

export const DOME = 47;             // the dome's radius for a dial of 30

export function dome(r, z) {
  const R = DOME * r / 30;
  const pts = [];
  for (let i = 40; i >= 0; i--) {
    const x = r * i / 40;
    pts.push(new THREE.Vector2(x, z + Math.sqrt(R * R - x * x) - Math.sqrt(R * R - r * r)));
  }
  const geo = new THREE.LatheGeometry(pts, 96).rotateX(Math.PI / 2);
  const at = geo.attributes.position;
  const nor = geo.attributes.normal;
  const mid = z - Math.sqrt(R * R - r * r);
  for (let i = 0; i < at.count; i++) {                 // the dome's own normals, not the facets'
    nor.setXYZ(i, at.getX(i) / R, at.getY(i) / R, (at.getZ(i) - mid) / R);
  }
  const mat = new THREE.ShaderMaterial({
    transparent: true, depthWrite: false, blending: THREE.CustomBlending,
    blendSrc: THREE.OneFactor, blendDst: THREE.OneFactor, blendSrcAlpha: THREE.ZeroFactor, blendDstAlpha: THREE.OneFactor,
    uniforms: { day: { value: 1 }, aim: { value: new THREE.Vector2() }, warm: { value: new THREE.Color('#ffd2a4') }, r: { value: r } },
    vertexShader: `varying vec3 at; varying vec3 n; varying vec2 p; uniform float r;
      void main() {
        vec4 w = modelMatrix * vec4(position, 1.0);
        at = w.xyz;
        n = normalize(mat3(modelMatrix) * normal);
        p = position.xy / r;
        gl_Position = projectionMatrix * viewMatrix * w;
      }`,
    fragmentShader: `varying vec3 at; varying vec3 n; varying vec2 p;
      uniform float day; uniform vec2 aim; uniform vec3 warm;
      // where a mirrored ray goes in the plane of a window that hangs at L: its place there, or far outside
      vec2 onto(vec3 R, vec3 L) {
        float d = dot(R, L);
        if (d < 0.08) { return vec2(9.0); }
        vec3 X = normalize(cross(vec3(0.0, 1.0, 0.0), L));
        return vec2(dot(R, X), dot(R, cross(L, X))) / d;
      }
      float box(vec2 q, vec2 half_, float round_, float soft) {
        vec2 a = abs(q) - half_ + round_;
        float s = length(max(a, 0.0)) + min(max(a.x, a.y), 0.0) - round_;
        return 1.0 - smoothstep(-soft, soft, s);
      }
      // the sky over the coaming: how high a mirrored ray goes and how far to the side, both as angles from the eye,
      // measured along the way the light comes from
      float sky_(vec3 R, float low, float edge, float side) {
        vec2 A = normalize(vec2(-0.42 + aim.x * 0.30, 0.90));
        float up = atan(dot(R.xy, A), R.z);
        float off = atan(dot(R.xy, vec2(A.y, -A.x)), R.z);
        float a = smoothstep(low, low + edge, up);
        a *= mix(1.0, 0.34, smoothstep(low, low + 0.70, up));      // paler higher up
        return a * exp(-pow(abs(off) / side, 2.6));
      }
      void main() {
        vec3 N = normalize(n);
        vec3 V = normalize(cameraPosition - at);
        vec3 R = reflect(-V, N);
        float l = length(p);
        vec2 u = p / max(l, 0.001);
        vec3 sky = vec3(0.90, 0.96, 1.0);
        float low = 0.62 - aim.y * 0.12;
        vec3 c = sky * sky_(R, low, 0.07, 0.72) * 0.74 * day;
        // the inner side is hollow: the same again, faint, upside down, on the far side
        vec3 N2 = normalize(vec3(-N.xy * 1.12, N.z));
        c += sky * sky_(reflect(-V, N2), low + 0.16, 0.18, 0.50) * 0.10 * day;
        // the sky over it all, to a curved edge
        c += sky * smoothstep(0.10, 0.95, R.y) * 0.05 * day;
        // the rim: thick glass seen along itself
        float rim = smoothstep(0.90, 0.985, l) * smoothstep(1.0, 0.985, l);
        c += sky * rim * (0.16 + 0.5 * pow(max(dot(u, normalize(vec2(-0.55, 0.83))), 0.0), 2.0)) * day;
        // and the light it gathers, away from the window
        float far_ = pow(max(dot(u, normalize(vec2(0.55, -0.83))), 0.0), 4.0);
        c += vec3(1.0, 0.95, 0.86) * far_ * smoothstep(0.66, 0.93, l) * smoothstep(1.0, 0.95, l) * 0.34 * day;
        // by night only the flood lamp is there to be seen, and a trace of warmth round the rim
        float night = 1.0 - day;
        vec3 F = normalize(vec3(-0.50 + aim.x * 0.10, 0.84 + aim.y * 0.08, 0.62));
        c += warm * box(onto(R, F), vec2(0.17, 0.045), 0.04, 0.02) * 0.75 * night;
        c += warm * box(onto(reflect(-V, N2), F), vec2(0.17, 0.045), 0.04, 0.05) * 0.16 * night;
        c += warm * rim * (0.05 + 0.22 * pow(max(dot(u, normalize(vec2(-0.45, 0.89))), 0.0), 3.0)) * night;
        gl_FragColor = vec4(c, 0.0);
      }`,
  });
  const m = new THREE.Mesh(geo, mat);
  m.renderOrder = 6;
  return m;
}

// thick glass brings the middle nearer and presses the edge together: where a place of the dial is seen, 0 the middle,
// 1 the edge
const under = (seen) => seen * (0.87 + 0.13 * seen * seen);
export function seenAt(t) {
  let [a, b] = [0, 1];
  for (let i = 0; i < 24; i++) {
    const m = (a + b) / 2;
    if (under(m) < t) {
      a = m;
    } else {
      b = m;
    }
  }
  return (a + b) / 2;
}

export function bentDial(r) {
  const geo = new THREE.RingGeometry(0.01, r, 96, 28);
  const at = geo.attributes.position;
  const uv = geo.attributes.uv;
  for (let i = 0; i < at.count; i++) {
    const [x, y] = [at.getX(i) / r, at.getY(i) / r];
    const l = Math.hypot(x, y);
    const k = under(l) / l / 2;
    uv.setXY(i, 0.5 + x * k, 0.5 + y * k);
  }
  return geo;
}
