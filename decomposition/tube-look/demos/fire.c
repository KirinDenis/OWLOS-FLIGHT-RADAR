/* FIRE: the old demos' fire. the window's glow is the heat. the floor is noise, a new heat in every pixel every step;
 * each pixel above takes the mean of the three under it and the one under those, a hair cooler. so heat rises,
 * spreads and dies out going up, and the noise of the floor becomes tongues that lick. HEAT is how little it cools
 * a row: the higher, the taller the flames. a finger throws sparks where it touches */
#include "demo.h"
#include "screen.h"

#define FIRE_TICK_MS 15                /* 66 steps a second: the heat rises 66 rows a second */

static uint32_t s_seed;
static uint8_t s_fuel[DEMO_W];        /* where the floor burns: patches that drift, grow and go out */
static int s_fx, s_fy, s_finger;
static uint32_t s_at;
static int s_begun;

static void start(glow_t *g)
{
    glow_clear(g);
    s_seed = 0xF14EF14Eu;
    for (int x = 0; x < DEMO_W; x++) {
        s_fuel[x] = (uint8_t)(glow_rand(&s_seed) >> 24);
    }
    s_finger = 0;
    s_begun = 0;
}

static void step(glow_t *g, int knob)
{
    const int w = g->w, h = g->h;
    uint8_t *v = g->v;
    /* the floor: its fuel wanders, each patch blurred with its neighbours and stirred, so the hot places are wide
     * and move slowly; where there is fuel the floor burns white, flickering, and between them it is dark */
    uint8_t was[DEMO_W];
    for (int x = 0; x < w; x++) {
        was[x] = s_fuel[x];
    }
    for (int x = 0; x < w; x++) {
        const int l = was[x > 0 ? x - 1 : 0], r = was[x < w - 1 ? x + 1 : w - 1];
        const int f = (l + 2 * was[x] + r) / 4 + (int)(glow_rand(&s_seed) % 61) - 30;
        s_fuel[x] = (uint8_t)(f < 0 ? 0 : f > 255 ? 255 : f);
        const uint32_t n = glow_rand(&s_seed);
        v[(h - 1) * w + x] = s_fuel[x] > 96 ? (uint8_t)(200 + (n & 55)) : (uint8_t)(n & 31);
    }
    if (s_finger) {                                    /* sparks: hot specks where the finger is */
        for (int k = 0; k < 12; k++) {
            const uint32_t r = glow_rand(&s_seed);
            const int x = s_fx + (int)(r & 15) - 8, y = s_fy + (int)(r >> 4 & 15) - 8;
            if (x >= 0 && x < w && y >= 0 && y < h - 1) {
                v[y * w + x] = 255;
            }
        }
    }
    /* the sum of four times this, of 65536: 16384 would keep it all. HEAT 3 keeps 99.6% a row, HEAT 1 99.3%, HEAT 5
     * 99.9%. the mean spreads it sideways too, so a tongue dies sooner than that alone says */
    const uint32_t keep = 16320u + (uint32_t)(knob - 3) * 24u;
    for (int y = 0; y < h - 1; y++) {                  /* from the top down: the rows under are still last step's */
        uint8_t *row = v + y * w;
        const uint8_t *b1 = row + w, *b2 = y + 2 < h ? row + 2 * w : b1;
        for (int x = 0; x < w; x++) {
            const int xl = x > 0 ? x - 1 : 0, xr = x < w - 1 ? x + 1 : w - 1;
            const uint32_t sum = (uint32_t)b1[xl] + b1[x] + b1[xr] + b2[x];
            row[x] = (uint8_t)(sum * keep >> 16);
        }
    }
}

static void frame(glow_t *g, uint32_t now, int knob)
{
    if (!s_begun) {
        s_at = now;
        s_begun = 1;
    }
    for (; s_at + FIRE_TICK_MS <= now; s_at += FIRE_TICK_MS) {
        step(g, knob);
    }
}

/* heat into light: steeply, so the body of the fire is bright and only its edges go through the colours */
static void draw(const glow_t *g, light_t *lt, int knob)
{
    (void)knob;
    for (int y = 0; y < lt->h; y++) {
        const int sy = lt->y0 + y;
        const uint8_t *v = g->v + sy * g->w + lt->x0;
        uint16_t *l = lt->l + y * lt->w;
        for (int x = 0; x < lt->w; x++) {
            const int heat = v[x] > 24 ? (v[x] - 24) * 6 : 0;
            const int k = glow_ground(lt->x0 + x, sy) + heat;
            l[x] = (uint16_t)(k > LIGHT_MAX ? LIGHT_MAX : k);
        }
    }
}

static void touch(int x, int y, int down)
{
    s_fx = x;
    s_fy = y;
    s_finger = down;
}

const demo_t DEMO_FIRE = { "FIRE", "HEAT", 3, start, frame, draw, touch };
