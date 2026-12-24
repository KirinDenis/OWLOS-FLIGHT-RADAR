/* glow: the phosphor of the demo window. see glow.h */
#include "glow.h"
#include "screen.h"
#include <math.h>
#include <string.h>

void glow_clear(glow_t *g)
{
    memset(g->v, 0, (size_t)g->w * (size_t)g->h);
}

void glow_fade(glow_t *g, uint32_t dt_ms, uint32_t tau_ms)
{
    if (!dt_ms) {
        return;
    }
    const int k = (int)lroundf(256.0f * expf(-(float)dt_ms / (float)tau_ms));   /* of 256 */
    uint8_t fade[256];
    for (int v = 0; v < 256; v++) {
        fade[v] = (uint8_t)((v * k) >> 8);
    }
    uint8_t *p = g->v;
    for (int i = g->w * g->h; i > 0; i--, p++) {
        *p = fade[*p];
    }
}

static inline void add(glow_t *g, int x, int y, int a)
{
    if ((unsigned)x < (unsigned)g->w && (unsigned)y < (unsigned)g->h && a > 0) {
        uint8_t *p = &g->v[y * g->w + x];
        const int s = *p + a;
        *p = (uint8_t)(s > 255 ? 255 : s);
    }
}

/* the light a pixel d from the line's middle gets */
static inline int lit(float d, float w, int amp, float halo, int amp_halo)
{
    float c = w / 2 + 0.5f - d;
    c = c < 0 ? 0 : c > 1 ? 1 : c;
    float e = halo > 0 ? 1.0f - d / halo : 0;
    e = e < 0 ? 0 : e * e;                             /* soft, nothing at its edge */
    return (int)((float)amp * c + (float)amp_halo * e);
}

/* walked along its longer way, a few pixels across at each step: the box round a long slanting line would be
 * thousands of pixels with nothing in them */
void glow_line(glow_t *g, float x0, float y0, float x1, float y1, float w, int amp, float halo, int amp_halo)
{
    const float dx = x1 - x0, dy = y1 - y0, n2 = dx * dx + dy * dy;
    const float reach = fmaxf(w / 2 + 1.0f, halo);
    if (n2 < 0.01f) {
        glow_dot(g, x0, y0, reach, amp);
        return;
    }
    const int steep = fabsf(dy) > fabsf(dx);
    const float a0 = steep ? y0 : x0, a1 = steep ? y1 : x1;      /* along */
    const float b0 = steep ? x0 : y0, b1 = steep ? x1 : y1;      /* across */
    const float slope = (b1 - b0) / (a1 - a0);
    const float span = reach * sqrtf(n2) / fabsf(a1 - a0) + 1.0f;   /* across, at most 1.42 reach */
    const float lo = fminf(a0, a1), hi = fmaxf(a0, a1);
    for (int a = (int)floorf(lo - reach); a <= (int)ceilf(hi + reach); a++) {
        const float ac = (float)a < lo ? lo : (float)a > hi ? hi : (float)a;
        const float bc = b0 + (ac - a0) * slope;               /* the line's middle there */
        for (int b = (int)floorf(bc - span); b <= (int)ceilf(bc + span); b++) {
            const int x = steep ? b : a, y = steep ? a : b;
            const float px = (float)x - x0, py = (float)y - y0;
            float t = (px * dx + py * dy) / n2;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float ex = px - t * dx, ey = py - t * dy;
            const float d = sqrtf(ex * ex + ey * ey);
            if (d < reach) {
                add(g, x, y, lit(d, w, amp, halo, amp_halo));
            }
        }
    }
}

void glow_dot(glow_t *g, float x, float y, float r, int amp)
{
    const int n = (int)ceilf(r + 1);
    for (int j = (int)y - n; j <= (int)y + n; j++) {
        for (int i = (int)x - n; i <= (int)x + n; i++) {
            const float dx = (float)i - x, dy = (float)j - y;
            const float c = r + 0.5f - sqrtf(dx * dx + dy * dy);
            if (c > 0) {
                add(g, i, j, (int)((float)amp * (c > 1 ? 1 : c)));
            }
        }
    }
}

int glow_ground(int x, int y)
{
    const int cx = DEMO_W / 2, cy = SCREEN_H / 2;
    const int dx = x - cx, dy = y - cy, r2 = cx * cx + cy * cy;
    const int lift = 14 - 14 * (dx * dx + dy * dy) / r2;      /* 14 in the middle, nothing in the corners */
    return GROUND + (lift > 0 ? lift : 0);
}

void glow_draw(const glow_t *g, light_t *lt)
{
    for (int y = 0; y < lt->h; y++) {
        const int sy = lt->y0 + y;
        const uint8_t *v = g->v + sy * g->w + lt->x0;
        uint16_t *l = lt->l + y * lt->w;
        for (int x = 0; x < lt->w; x++) {
            const int k = glow_ground(lt->x0 + x, sy) + v[x] * 4;      /* 255 -> 1020 over the ground */
            l[x] = (uint16_t)(k > LIGHT_MAX ? LIGHT_MAX : k);
        }
    }
}
