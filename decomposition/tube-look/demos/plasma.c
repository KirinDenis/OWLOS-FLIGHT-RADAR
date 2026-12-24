/* PLASMA: four waves added up, each its own way across the glass and its own speed, the last one rings out from a
 * point. where they meet in step the light is bright, where they cancel it is dark, and the bright ridges flow. it
 * keeps no glow: every pixel is worked out again every frame, from the time alone. FLOW is how fast it moves; the
 * rings' point wanders by itself, and follows a finger.
 * the waves come from a table of 256 sines and whole numbers, so the PC, the page and the board draw it the same */
#include "demo.h"
#include "screen.h"
#include <math.h>

static int16_t SIN[256];               /* one turn, -4096..4096 */
static uint32_t s_t;                   /* the plasma's own time, ms: FLOW makes it run faster */
static float s_px, s_py;               /* where the rings come from */
static int s_fx, s_fy, s_finger;
static uint32_t s_at;
static int s_begun;

static void start(glow_t *g)
{
    (void)g;
    for (int i = 0; i < 256; i++) {
        SIN[i] = (int16_t)lroundf(4096.0f * sinf((float)i * 6.2831853f / 256.0f));
    }
    s_t = 0;
    s_px = (float)DEMO_W / 2.0f;
    s_py = (float)SCREEN_H / 2.0f;
    s_finger = 0;
    s_begun = 0;
}

static void frame(glow_t *g, uint32_t now, int knob)
{
    (void)g;
    if (!s_begun) {
        s_at = now;
        s_begun = 1;
    }
    for (; s_at + DEMO_TICK_MS <= now; s_at += DEMO_TICK_MS) {
        s_t += (uint32_t)(4 + 4 * knob);               /* FLOW 1: 0.8 of real time, 5: 2.4 */
        const float a = (float)s_t / 1000.0f;
        const float tx = s_finger ? (float)s_fx : (float)DEMO_W * (0.5f + 0.32f * sinf(a * 0.31f));
        const float ty = s_finger ? (float)s_fy : (float)SCREEN_H * (0.5f + 0.30f * sinf(a * 0.23f + 1.0f));
        s_px += (tx - s_px) * 0.05f;
        s_py += (ty - s_py) * 0.05f;
    }
}

static void draw(const glow_t *g, light_t *lt, int knob)
{
    (void)g;
    (void)knob;
    const uint32_t t = s_t;
    const int t1 = (int)(t * 41 / 1000), t2 = (int)(t * 53 / 1000), t3 = (int)(t * 29 / 1000), t4 = (int)(t * 67 / 1000);
    const float px = s_px, py = s_py;
    for (int j = 0; j < lt->h; j++) {
        const int y = lt->y0 + j;
        uint16_t *l = lt->l + j * lt->w;
        const int wy = SIN[(y * 3 / 2 - t2) & 255];
        for (int i = 0; i < lt->w; i++) {
            const int x = lt->x0 + i;
            const float dx = (float)x - px, dy = (float)y - py;
            const int r = (int)sqrtf(dx * dx + dy * dy);
            const int v = SIN[(x * 6 / 5 + t1) & 255] + wy + SIN[((x + y) * 4 / 5 + t3) & 255] + SIN[(r * 2 - t4) & 255];
            /* -16384..16384. a soft light that rises with it, and bright lines where it crosses a level: the field
             * drawn as a scope would, its contours burning, as in a map of heights */
            const int u = (v + 16384) >> 5;            /* 0..1024 */
            const int s = SIN[(v >> 5) & 255];         /* five levels across the whole of it */
            int ridge = s > 0 ? s * s >> 12 : 0;       /* 0..4096, the top of each wave */
            ridge = ridge * ridge >> 12;
            ridge = ridge * ridge >> 12;               /* to the eighth: a thin line */
            const int k = glow_ground(x, y) + (u * u >> 12) + (ridge * (300 + u * 7 / 10) >> 12);
            l[i] = (uint16_t)(k > LIGHT_MAX ? LIGHT_MAX : k);
        }
    }
}

static void touch(int x, int y, int down)
{
    s_fx = x;
    s_fy = y;
    s_finger = down;
}

const demo_t DEMO_PLASMA = { "PLASMA", "FLOW", 2, start, frame, draw, touch };
