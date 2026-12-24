// The map's camera: it turns round a point, tilts and comes nearer by the hand alone. Nothing moves it that the hand
// did not, but the flight down to a new place (fly) and the turn to a thing picked (follow), and a hand stops the
// flight at once. (Last Train taught it: a camera that does what the hand did not is what makes people sick.)
//   mouse: the left button turns and tilts; the right button, or Shift and the left, grabs the map: the ground under
//          the hand stays under it, and a throw lets it slide on. Always so, near or far, a thing picked or not (the
//          buttons once swapped nearer than the usual view, and that puzzled; a left drag that moved the map
//          puzzled one who came new more than one that turns it). Ctrl + wheel comes nearer (a
//          plain wheel is the page's: it scrolls on; a touchpad's pinch comes as Ctrl + wheel too)
//   touch: far, one finger across turns (up and down is the page's); near, one finger grabs; two pinch, twist, tilt
// The point it turns round is on the ground, or a thing picked: then it goes with the thing, held to it exactly, not
// eased after it (an easing that chases a moving thing shakes with every uneven frame: Last Train measured it).
// Down to the horizon it tilts, to see the planes' heights side by side; never under the ground.
import * as THREE from 'three';

const DEG = Math.PI / 180;

export const HOME_VIEW = { yaw: 12 * DEG, pitch: 26 * DEG, dist: 13.5, tx: 0, tz: 0 };   // low, as the film looked

export class Orbit {
  constructor(camera, el) {
    this.camera = camera;
    this.el = el;
    this.now = { ...HOME_VIEW, ty: 0 };                // what is shown; ty: the point's height
    this.goal = { ...HOME_VIEW };                       // where the hand has put it
    this.spin = 0;                                      // the turn left after a throw, radians a second
    this.min = { pitch: 3 * DEG, dist: 0.25 };
    this.max = { pitch: 84 * DEG, dist: 19, pan: 11 };
    this.flight = null;
    this.follow = null;                                 // { t: a thing with x, y, z; k: 0..1 the way to it; from }
    this.lift = 0;                                      // the point over the ground, km, when a thing let go of it
    this.handAt = -1e9;                                 // performance.now() of the hand's last move
    this.onTap = null;                                  // (x, y) in the element's pixels
    this.onWheelHint = null;
    this.onLetGo = null;                                // the hand moved the point off a thing
    this.ground = () => 0;                              // the ground's height under a point (map.js)
    this.pointers = new Map();
    this.drag = null;
    this.slide = { x: 0, z: 0 };
    this.lock = false;                                  // ZOOM LOCK: the wheel is the map's
    this.panLock = false;                               // the wallpaper's viewfinder: home in the middle
    this.fixed = null;                                  // and its { pitch, dist }: held, only the turn is the hand's
    this.engaged = false;                               // the hand pressed on the map and has not left it                        // a thrown map sliding on, km a second
    this.ray = new THREE.Vector3();
    this.listen();
  }

  listen() {
    const el = this.el;
    el.addEventListener('contextmenu', (e) => {
      e.preventDefault();
    });
    el.addEventListener('pointerdown', (e) => {
      try {
        el.setPointerCapture(e.pointerId);
      } catch (err) {
        console.warn(err);                              // a pointer the browser no longer has: the press counts all the same
      }
      this.pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      this.flight = null;
      this.spin = 0;
      this.handAt = performance.now();
      this.engaged = true;
      if (this.pointers.size === 2) {
        this.drag = { two: this.twoOf(), moved: true };
        return;
      }
      if (this.pointers.size === 1) {
        // a finger: far, it turns; near, it grabs (up and down far off are the page's scroll). a mouse: as the button says
        const grab = !this.panLock && (e.pointerType === 'touch' ? this.near() : e.button === 2 || e.shiftKey);
        this.slide.x = this.slide.z = 0;
        this.drag = { mode: grab ? 'grab' : 'turn', x: e.clientX, y: e.clientY, x0: e.clientX, y0: e.clientY, moved: false, t: performance.now(), v: 0, touch: e.pointerType === 'touch' };
        if (grab) {
          this.drag.at = this.groundAt(e.clientX, e.clientY, this.now.ty);   // the ground the hand took hold of
          this.drag.vx = this.drag.vz = 0;
          this.drag.lx = e.clientX;                     // where the map last went to: for a hand over the sky
          this.drag.ly = e.clientY;
        }
      }
    });
    el.addEventListener('pointermove', (e) => {
      const p = this.pointers.get(e.pointerId);
      if (!p || !this.drag) {
        return;
      }
      p.x = e.clientX;
      p.y = e.clientY;
      this.handAt = performance.now();
      if (this.pointers.size === 2 && this.drag.two) {
        const now = this.twoOf(), was = this.drag.two;
        this.goal.dist *= was.d / Math.max(now.d, 1);
        this.goal.yaw -= angleBetween(was.a, now.a);
        this.goal.pitch += (now.y - was.y) * 0.004;
        this.drag.two = now;
        return;
      }
      const d = this.drag, dx = e.clientX - d.x, dy = e.clientY - d.y;
      if (Math.hypot(e.clientX - d.x0, e.clientY - d.y0) > 5) {
        d.moved = true;
      }
      d.x = e.clientX;
      d.y = e.clientY;
      if (d.mode === 'grab') {
        if (this.follow) {
          this.letGo();
          if (this.onLetGo) {
            this.onLetGo();
          }
          d.at = this.groundAt(e.clientX, e.clientY, this.now.ty);
        }
        d.want = true;                                  // the next frame moves the map (update), from the camera as drawn
        d.t = performance.now();
        return;
      }
      const t = performance.now(), dyaw = -dx * 0.0055;
      this.goal.yaw += dyaw;
      if (!d.touch || this.panLock) {                   // a finger tilts too where the page does not scroll
        this.goal.pitch += dy * 0.004;
      }
      const dt = Math.max(1, t - d.t) / 1000;
      d.v = d.v * 0.6 + (dyaw / dt) * 0.4;              // how fast it was turning, for the throw
      d.t = t;
    });
    const up = (e) => {
      if (!this.pointers.has(e.pointerId)) {
        return;
      }
      this.pointers.delete(e.pointerId);
      const d = this.drag;
      if (this.pointers.size === 0) {
        this.drag = null;
        if (d && !d.moved && e.type === 'pointerup' && this.onTap) {
          const r = this.el.getBoundingClientRect();
          this.onTap(e.clientX - r.left, e.clientY - r.top);
        } else if (d && d.mode === 'turn' && performance.now() - d.t < 80) {
          this.spin = Math.max(-2.5, Math.min(2.5, d.v));
        } else if (d && d.mode === 'grab' && d.moved && performance.now() - d.t < 80) {
          const v = Math.hypot(d.vx, d.vz), most = this.now.dist * 1.2;
          const k = v > most ? most / v : 1;
          this.slide.x = d.vx * k;
          this.slide.z = d.vz * k;
        }
      } else if (this.pointers.size === 1) {
        const [q] = this.pointers.values();
        this.drag = { mode: 'turn', x: q.x, y: q.y, x0: q.x, y0: q.y, moved: true, t: performance.now(), v: 0, touch: true };
      }
    };
    el.addEventListener('pointerup', up);
    el.addEventListener('pointercancel', up);
    // the wheel is the map's with Ctrl, with the lock on (ZOOM LOCK, kept), on the whole window (no page under it to
    // scroll), or once the hand has pressed on the map, until it leaves it; else the page's: one only passing by
    // scrolls on, the map does not catch them
    el.addEventListener('pointerleave', (e) => {
      if (e.pointerType === 'mouse') {
        this.engaged = false;
      }
    });
    el.addEventListener('wheel', (e) => {
      if (!e.ctrlKey && !e.metaKey && !this.lock && !this.engaged && !this.full) {
        if (this.onWheelHint) {
          this.onWheelHint();
        }
        return;                                         // the page's: it scrolls on
      }
      e.preventDefault();
      const lines = e.deltaMode === 1 ? 33 : e.deltaMode === 2 ? 400 : 1;   // Firefox counts a notch in lines
      const was = this.goal.dist;
      this.goal.dist = Math.max(this.min.dist, Math.min(this.max.dist, was * Math.exp(e.deltaY * lines * 0.0016)));
      const p = this.follow ? null : this.groundAt(e.clientX, e.clientY, this.now.ty);
      if (p) {                                          // nearer to the point under the hand, as a map does
        const k = 1 - this.goal.dist / was;
        this.goal.tx += (p.x - this.goal.tx) * k;
        this.goal.tz += (p.z - this.goal.tz) * k;
      }
      this.flight = null;
      this.handAt = performance.now();
    }, { passive: false });
  }

  // nearer than the usual view, and no thing picked: then a drag grabs the map
  near() {
    return !this.follow && this.now.dist < HOME_VIEW.dist * 0.85;
  }

  // the point on the level y under a place on the screen, as the camera was last drawn; null near the horizon
  groundAt(cx, cy, y) {
    const r = this.el.getBoundingClientRect(), c = this.camera.position;
    const v = this.ray.set((cx - r.left) / r.width * 2 - 1, -((cy - r.top) / r.height) * 2 + 1, 0.5).unproject(this.camera).sub(c).normalize();
    if (v.y > -0.03) {
      return null;
    }
    const s = (y - c.y) / v.y;
    return { x: c.x + v.x * s, z: c.z + v.z * s };
  }

  twoOf() {
    const [a, b] = [...this.pointers.values()];
    return { d: Math.hypot(b.x - a.x, b.y - a.y), a: Math.atan2(b.y - a.y, b.x - a.x), y: (a.y + b.y) / 2 };
  }

  // down to a new place: from high over it to the usual view, `s` seconds; a hand stops it
  fly(s) {
    this.letGo();
    this.lift = 0;
    const to = { ...HOME_VIEW, yaw: this.goal.yaw };
    const from = { ...to, pitch: 78 * DEG, dist: 18.5, yaw: to.yaw - 35 * DEG };
    this.flight = { from, to, t: 0, s };
    Object.assign(this.now, from);
    Object.assign(this.goal, from);
  }

  home() {
    this.flight = null;
    this.spin = 0;
    this.letGo();
    this.lift = 0;
    Object.assign(this.goal, { ...HOME_VIEW, yaw: this.goal.yaw });
  }

  // a thing picked: the point goes to it in `s` seconds and stays with it; nearer if it was far, on the same easing as
  // the point (nearer first, by the quicker easing of the rest, the thing ran off to the screen's edge and came back)
  followThing(t, near, s = 0.9) {
    this.flight = null;
    const n = this.now;
    this.goal.dist = Math.min(this.goal.dist, near);
    this.follow = { t, k: 0, s, from: { x: n.tx, y: n.ty, z: n.tz, dist: n.dist }, dist: this.goal.dist };
  }

  // let go of a thing: the point slides along the line of sight down to the ground, so neither the camera nor where
  // it looks moves (nothing seen moves); looking up, or the ground too far, it stays in the air where it was
  letGo() {
    if (!this.follow) {
      return;
    }
    const n = this.now, c = this.camera.position;
    this.follow = null;
    const dx = n.tx - c.x, dy = n.ty - c.y, dz = n.tz - c.z, len = Math.hypot(dx, dy, dz) || 1;
    let at = len;
    if (dy < -1e-3) {
      for (let i = 0; i < 3; i++) {                     // the ground is not flat: a few steps along the line
        at = (this.ground(c.x + dx / len * at, c.z + dz / len * at) - c.y) / (dy / len);
      }
      at = Math.min(Math.max(at, len), this.max.dist);
    }
    n.tx = this.goal.tx = c.x + dx / len * at;
    n.tz = this.goal.tz = c.z + dz / len * at;
    n.ty = c.y + dy / len * at;
    n.dist = this.goal.dist = at;
    this.lift = Math.max(0, n.ty - this.ground(n.tx, n.tz));
  }

  // whether anything moves it now
  busy() {
    if (this.flight || this.follow || this.spin !== 0 || this.slide.x !== 0 || this.slide.z !== 0) {
      return true;
    }
    for (const k of ['yaw', 'pitch', 'dist', 'tx', 'tz']) {
      if (Math.abs(this.goal[k] - this.now[k]) > 1e-4) {
        return true;
      }
    }
    return false;
  }

  // one frame: dt seconds
  update(dt) {
    const n = this.now, g = this.goal;
    if (this.flight) {
      const f = this.flight;
      f.t += dt;
      const u = Math.min(1, f.t / f.s), e = smoother(u);
      for (const k of ['yaw', 'pitch', 'dist', 'tx', 'tz']) {
        n[k] = g[k] = f.from[k] + (f.to[k] - f.from[k]) * e;
      }
      n.ty = this.ground(n.tx, n.tz);
      if (u >= 1) {
        this.flight = null;
      }
      this.place();
      return;
    }
    if (Math.abs(this.spin) > 0.002) {
      g.yaw += this.spin * dt;
      this.spin *= Math.exp(-dt * 2.6);
    } else {
      this.spin = 0;
    }
    const low = this.follow ? -25 * DEG : this.min.pitch;   // round a plane the camera may look up at it
    g.pitch = Math.max(low, Math.min(this.max.pitch, g.pitch));
    g.dist = Math.max(this.min.dist, Math.min(this.max.dist, g.dist));
    if (this.fixed) {                                   // the viewfinder's: whatever a drag, the wheel or a pinch did to them
      g.pitch = this.fixed.pitch;
      g.dist = this.fixed.dist;
    }
    const k = 1 - Math.exp(-dt * 11);
    for (const key of ['yaw', 'pitch', 'dist']) {
      const d = g[key] - n[key];
      n[key] = Math.abs(d) > 1e-4 ? n[key] + d * k : g[key];
    }
    if (this.follow) {
      const f = this.follow, t = f.t;
      f.k = Math.min(1, f.k + dt / f.s);
      const e = smoother(f.k);
      n.tx = g.tx = f.from.x + (t.x - f.from.x) * e;    // held to the thing: where it is this frame, no lag
      n.tz = g.tz = f.from.z + (t.z - f.from.z) * e;
      n.ty = f.from.y + (t.y - f.from.y) * e;
      if (f.k < 1 && g.dist === f.dist) {               // the wheel turned on the way: then the wheel has it
        n.dist = f.from.dist + (f.dist - f.from.dist) * e;
      }
    } else {
      const d = this.drag;
      if (d && d.mode === 'grab' && d.want) {
        d.want = false;
        const p = d.at ? this.groundAt(d.x, d.y, d.at.y ?? n.ty) : null;
        let mx, mz;
        if (p) {
          mx = d.at.x - p.x;                            // the map follows the hand: the ground it took stays under it
          mz = d.at.z - p.z;
        } else {
          // no ground under the hand (the sky, or the horizon in the side view): the map goes as far as the hand went on
          // the screen, some km a pixel by how far off the camera is; the ground is taken again when the hand is on it
          const s = n.dist * 1.6 / Math.max(1, this.el.clientHeight), hx = (d.x - d.lx) * s, hy = (d.y - d.ly) * s;
          const sy = Math.sin(n.yaw), cy = Math.cos(n.yaw);
          mx = -cy * hx - sy * hy;
          mz = sy * hx - cy * hy;
          d.at = null;
        }
        n.tx = g.tx += mx;
        n.tz = g.tz += mz;
        if (dt > 0) {
          d.vx = d.vx * 0.5 + mx / dt * 0.5;
          d.vz = d.vz * 0.5 + mz / dt * 0.5;
        }
        d.lx = d.x;
        d.ly = d.y;
        if (!d.at) {
          this.place();                                 // the camera where it now is, before the ground is looked for
          d.at = this.groundAt(d.x, d.y, n.ty);
        }
      } else if (this.slide.x !== 0 || this.slide.z !== 0) {
        n.tx = g.tx += this.slide.x * dt;
        n.tz = g.tz += this.slide.z * dt;
        const k = Math.exp(-dt * 3.2);
        this.slide.x *= k;
        this.slide.z *= k;
        if (Math.hypot(this.slide.x, this.slide.z) < 0.02) {
          this.slide.x = this.slide.z = 0;
        }
      }
      if (this.panLock) {
        g.tx = g.tz = 0;                                // back to home, as HOME goes
        this.slide.x = this.slide.z = 0;
      }
      const r = Math.hypot(g.tx, g.tz);
      if (r > this.max.pan) {
        g.tx *= this.max.pan / r;
        g.tz *= this.max.pan / r;
      }
      for (const key of ['tx', 'tz']) {
        const d = g[key] - n[key];
        n[key] = Math.abs(d) > 1e-4 ? n[key] + d * k : g[key];
      }
      n.ty = this.ground(n.tx, n.tz) + this.lift;       // (lift: where a thing left it in the air; HOME or a new place clear it)
    }
    this.place();
  }

  place() {
    const n = this.now, cp = Math.cos(n.pitch);
    const x = n.tx + n.dist * cp * Math.sin(n.yaw), z = n.tz + n.dist * cp * Math.cos(n.yaw);
    const y = Math.max(n.ty + n.dist * Math.sin(n.pitch), this.ground(x, z) + 0.06);   // never under the ground
    this.camera.position.set(x, y, z);
    this.camera.lookAt(n.tx, n.ty, n.tz);
    this.camera.updateMatrixWorld();                    // groundAt reads it before the next draw
    const touch = this.panLock || this.near() ? 'none' : 'pan-y';   // near, one finger grabs the map, not the page
    if (this.el.style.touchAction !== touch) {
      this.el.style.touchAction = touch;
    }
    this.el.classList.toggle('grabbing', !!(this.drag && this.drag.mode === 'grab'));
    this.el.classList.toggle('turning', !!(this.drag && this.drag.mode === 'turn'));
  }
}

function smoother(u) {
  return u * u * u * (u * (u * 6 - 15) + 10);
}

function angleBetween(a, b) {
  let d = b - a;
  while (d > Math.PI) {
    d -= 2 * Math.PI;
  }
  while (d < -Math.PI) {
    d += 2 * Math.PI;
  }
  return d;
}
