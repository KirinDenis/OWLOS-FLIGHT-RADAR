// where things stand in the film's 1920x1080 picture. the stage (in the browser) and the director (in node) read the
// same numbers from here: the pointer must land on what the camera shows
const LAYOUT = {
  frame: { w: 1920, h: 1080 },
  window: { x: 712, y: 78, w: 1168, h: 924, bar: 42 },   // the browser window that is drawn, and its bar with the address
  device: { x: 80, y: 542, w: 560 },                     // the device's screen beside it: left edge, middle, width
};

// how big the whole page is when it just fits the window
function fitZoom(page) {
  const view = LAYOUT.window;
  return Math.max(view.w / page.w, (view.h - view.bar) / page.h);
}

// the camera (cx, cy: the page's pixel in the middle, z: how big) as a shift of the page, never past the page's edge
function cameraShift(page, cam) {
  const w = LAYOUT.window.w;
  const h = LAYOUT.window.h - LAYOUT.window.bar;
  const x = Math.min(0, Math.max(w - page.w * cam.z, w / 2 - cam.cx * cam.z));
  const y = Math.min(0, Math.max(h - page.h * cam.z, h / 2 - cam.cy * cam.z));
  return [x, y];
}

// a pixel of the page as the film shows it now
function toFrame(page, cam, x, y) {
  const [shiftX, shiftY] = cameraShift(page, cam);
  return [LAYOUT.window.x + shiftX + x * cam.z, LAYOUT.window.y + LAYOUT.window.bar + shiftY + y * cam.z];
}

if (typeof module !== 'undefined') {
  module.exports = { LAYOUT, fitZoom, cameraShift, toFrame };
}
