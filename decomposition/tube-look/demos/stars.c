/* STARS: flying through a field of stars. each is a point in a box in front of the glass coming nearer; seen in
 * perspective it runs out from the middle, faster and brighter as it comes, and is drawn as the streak from where it
 * was a frame ago, so a fast star is a long line. the phosphor keeps a short tail of each. SPEED is how fast we fly;
 * a finger steers: the point they fly out of goes to it, and back to the middle once it is lifted */
#include "demo.h"
#include "screen.h"
#include <math.h>

#define N            160
#define AFTERGLOW_MS 90
#define NEAREST      0.06f

typedef struct {
    float x, y, z;             /* x, y -1..1 across the box, z 1 far .. 0 here */
    float sx, sy;              /* where it was on the glass a frame ago */
    int seen;                  /* sx, sy hold something */
} star_t;

static star_t s_star[N];
static uint32_t s_seed;
static float s_cx, s_cy;               /* the point they fly out of */
static int s_fx, s_fy, s_finger;
static uint32_t s_at, s_last;
static int s_begun;

static float rnd(void)                 /* -1..1 */
{
    return (float)(glow_rand(&s_seed) & 0xFFFF) / 32768.0f - 1.0f;
}

static void place(star_t *s, float z)
{
    s->x = rnd();
    s->y = rnd();
    s->z = z;
    s->seen = 0;
}

static void start(glow_t *g)
{
    glow_clear(g);
    s_seed = 0x5EED5EEDu;
    for (int i = 0; i < N; i++) {
        place(&s_star[i], 0.1f + 0.45f * (rnd() + 1.0f));     /* spread through the box at the start */
    }
    s_cx = (float)DEMO_W / 2.0f;
    s_cy = (float)SCREEN_H / 2.0f;
    s_finger = 0;
    s_begun = 0;
}

static void frame(glow_t *g, uint32_t now, int knob)
{
    if (!s_begun) {
        s_at = s_last = now;
        s_begun = 1;
    }
    const float speed = 0.10f + 0.18f * (float)(knob - 1);   /* of the box a second */
    for (; s_at + DEMO_TICK_MS <= now; s_at += DEMO_TICK_MS) {
        const float tx = s_finger ? (float)s_fx : (float)DEMO_W / 2.0f;
        const float ty = s_finger ? (float)s_fy : (float)SCREEN_H / 2.0f;
        s_cx += (tx - s_cx) * 0.02f;                   /* steering eases in: half the way in a third of a second */
        s_cy += (ty - s_cy) * 0.02f;
        for (int i = 0; i < N; i++) {
            s_star[i].z -= speed * 0.010f;
            if (s_star[i].z < NEAREST) {
                place(&s_star[i], 1.0f);
            }
        }
    }
    glow_fade(g, now - s_last, AFTERGLOW_MS);
    s_last = now;

    const float f = (float)DEMO_W * 0.5f;
    for (int i = 0; i < N; i++) {
        star_t *s = &s_star[i];
        const float sx = s_cx + s->x / s->z * f, sy = s_cy + s->y / s->z * f;
        if (sx < -20 || sx > DEMO_W + 20 || sy < -20 || sy > SCREEN_H + 20) {
            place(s, 1.0f);                            /* gone past the edge: a new one far away */
            continue;
        }
        const float near = 1.0f - s->z;                /* 0 far, 1 here */
        const int amp = 30 + (int)(200.0f * near * near);
        if (s->seen) {
            glow_line(g, s->sx, s->sy, sx, sy, 0.8f + 1.4f * near, amp, 2.5f, amp / 4);
        } else {
            glow_dot(g, sx, sy, 0.6f, amp);
        }
        s->sx = sx;
        s->sy = sy;
        s->seen = 1;
    }
}

static void draw(const glow_t *g, light_t *lt, int knob)
{
    (void)knob;
    glow_draw(g, lt);
}

static void touch(int x, int y, int down)
{
    s_fx = x;
    s_fy = y;
    s_finger = down;
}

const demo_t DEMO_STARS = { "STARS", "SPEED", 2, start, frame, draw, touch };
