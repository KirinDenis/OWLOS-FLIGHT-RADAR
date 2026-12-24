/* the page: the scene built for WebAssembly with Emscripten. index.html calls web_frame every animation frame and
 * puts the pixels on a canvas; its pointer is the finger. a frame goes as on the board: only the parts that changed
 * are drawn, in 24-row strips, packed to RGB565 with the look's dither, and kept in a picture of the panel's own
 * memory. that picture, turned to RGBA, is what the canvas shows: the board's colours, dither and all */
#include <emscripten.h>
#include <string.h>
#include "scene.h"

#define STRIP 24

static uint8_t      s_glow[SCENE_GLOW_BYTES];
static look_table_t s_col;
static uint16_t     s_light[SCREEN_W * STRIP];
static uint16_t     s_piece[SCREEN_W * STRIP];
static uint8_t      s_rgba[SCREEN_W * SCREEN_H * 4];  /* bytes R G B A, what a canvas takes */

EMSCRIPTEN_KEEPALIVE int web_width(void) { return SCREEN_W; }
EMSCRIPTEN_KEEPALIVE int web_height(void) { return SCREEN_H; }
EMSCRIPTEN_KEEPALIVE uint8_t *web_rgba(void) { return s_rgba; }

/* where part p is, for the page's outline of what was sent: x, y, w, h */
EMSCRIPTEN_KEEPALIVE int web_part(int p, int k)
{
    const rect_t *r = &PART_AT[p];
    return k == 0 ? r->x : k == 1 ? r->y : k == 2 ? r->w : r->h;
}

EMSCRIPTEN_KEEPALIVE void web_init(void)
{
    scene_init(s_glow, s_col);
}

static void send(int p)
{
    const rect_t *r = &PART_AT[p];
    for (int y = r->y; y < r->y + r->h; y += STRIP) {
        light_t lt = { s_light, r->x, y, r->w, y + STRIP <= r->y + r->h ? STRIP : r->y + r->h - y };
        scene_draw(&lt);
        scene_pack(&lt, s_piece, 0);
        for (int j = 0; j < lt.h; j++) {
            uint8_t *o = s_rgba + ((y + j) * SCREEN_W + r->x) * 4;
            for (int i = 0; i < lt.w; i++, o += 4) {
                const uint16_t c = s_piece[j * lt.w + i];
                o[0] = (uint8_t)((c >> 11) * 255 / 31);
                o[1] = (uint8_t)((c >> 5 & 63) * 255 / 63);
                o[2] = (uint8_t)((c & 31) * 255 / 31);
                o[3] = 255;
            }
        }
    }
}

/* a frame: back, the parts sent, bits of 1 << PART_* */
EMSCRIPTEN_KEEPALIVE int web_frame(double now_ms, int took_ms)
{
    scene_frame((uint32_t)now_ms, (uint32_t)took_ms);
    const unsigned changed = scene_changed();
    for (int p = 0; p < PARTS; p++) {
        if (changed & 1u << p) {
            send(p);
        }
    }
    return (int)changed;
}

EMSCRIPTEN_KEEPALIVE void web_touch(int x, int y, int down)
{
    scene_touch(x, y, down);
}
