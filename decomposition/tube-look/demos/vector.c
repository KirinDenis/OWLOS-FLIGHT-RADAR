/* VECTOR: a four-dimensional cube, the tesseract, turning in two planes at once and seen in perspective twice, from
 * four dimensions into three and from three onto the glass. its 32 edges are drawn as a vector screen's beam draws
 * them: a bright core in a halo, the joints brighter where the beam meets itself, and a phosphor that keeps a moment
 * of where they were. SPIN is how fast it turns; a finger turns it by hand */
#include "demo.h"
#include "screen.h"
#include <math.h>

#define AFTERGLOW_MS 260

static float s_xw, s_yz, s_xz;         /* its angles in three planes, radians */
static float s_hand_x, s_hand_y;       /* where the finger is, while it turns it */
static int s_held;
static uint32_t s_at, s_last;          /* the world's time, and the last frame's */
static int s_begun;

static void start(glow_t *g)
{
    glow_clear(g);
    s_xw = 0.3f;
    s_yz = 0.5f;
    s_xz = 0.0f;
    s_held = 0;
    s_begun = 0;
}

static void turn(float *a, float *b, float ang)
{
    const float c = cosf(ang), s = sinf(ang), x = *a, y = *b;
    *a = x * c - y * s;
    *b = x * s + y * c;
}

static void frame(glow_t *g, uint32_t now, int knob)
{
    if (!s_begun) {
        s_at = s_last = now;
        s_begun = 1;
    }
    const float speed = 0.22f * (float)knob;           /* radians a second in the four-dimensional plane */
    for (; s_at + DEMO_TICK_MS <= now; s_at += DEMO_TICK_MS) {
        s_xw += speed * 0.010f;
        s_yz += speed * 0.006f;
    }
    glow_fade(g, now - s_last, AFTERGLOW_MS);
    s_last = now;

    /* the 16 corners: every way of four signs. projected: w first, then z */
    const float size = (float)(DEMO_W < SCREEN_H ? DEMO_W : SCREEN_H) * 0.30f;
    float px[16], py[16], depth[16];
    for (int i = 0; i < 16; i++) {
        float x = i & 1 ? 1.0f : -1.0f, y = i & 2 ? 1.0f : -1.0f, z = i & 4 ? 1.0f : -1.0f, w = i & 8 ? 1.0f : -1.0f;
        turn(&x, &w, s_xw);
        turn(&y, &z, s_yz);
        turn(&x, &z, s_xz);
        const float k4 = 2.4f / (3.0f - w);            /* the far cube in four dimensions is the small one inside */
        x *= k4;
        y *= k4;
        z *= k4;
        const float k3 = 3.6f / (4.6f - z);
        px[i] = (float)DEMO_W / 2.0f + x * k3 * size * 0.62f;
        py[i] = (float)SCREEN_H / 2.0f + y * k3 * size * 0.62f;
        depth[i] = (z + 2.4f) / 4.8f;                  /* 0 far, 1 near */
    }
    /* an edge joins two corners that differ in one sign */
    for (int i = 0; i < 16; i++) {
        for (int bit = 1; bit < 16; bit <<= 1) {
            const int j = i | bit;
            if (j == i) {
                continue;
            }
            const float near = (depth[i] + depth[j]) / 2.0f;
            const int amp = 90 + (int)(150.0f * near);
            glow_line(g, px[i], py[i], px[j], py[j], 1.1f, amp / 3, 4.0f, amp / 5);
        }
    }
}

static void draw(const glow_t *g, light_t *lt, int knob)
{
    (void)knob;
    glow_draw(g, lt);
}

static void touch(int x, int y, int down)
{
    if (down && s_held) {
        s_xz += (float)(x - s_hand_x) * 0.012f;        /* across turns it about the upright */
        s_yz += (float)(y - s_hand_y) * 0.012f;
    }
    s_hand_x = (float)x;
    s_hand_y = (float)y;
    s_held = down;
}

const demo_t DEMO_VECTOR = { "VECTOR", "SPIN", 2, start, frame, draw, touch };
