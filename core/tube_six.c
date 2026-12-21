/* the six instruments: the ones the radar's big face has (OWLOS-FLIGHT-RADAR core/ui_bigsix.c, after the site's gauges),
 * the same scales, faces and needles, in the side's page: the airspeed with its Mach drums, the attitude, the altitude
 * with its drums; the warning lights, the heading's card, the vertical speed. screwed to a plate, a bezel and a glass on
 * each.
 *
 * by a tube they are lit by the one lamp, as the scope is. by the digital look what they are made of, the plate, the
 * bezels, the faces, is in the lamp's colour, and what has a colour of its own keeps it: the sky and the ground, the
 * amber marks, the lights.
 *
 * the still part, all but the needles, the ball, the card's figures and the drums, takes the better part of a second to
 * draw: it is kept, and made ahead a few rows at a time while another page is shown (six_still) */
#include "tube_six.h"
#if RADAR_TUBE
#include "tube_ink.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI2     6.2831853f
#define D2R     0.01745329f
#define PAD6    0.045f                 // the plate round the six, in instrument widths
#define WINDOW6 0.74f                  // the attitude's round window, in glass radii
#define CARD6   0.86f                  // the heading's card
#define A0      661.4786f              // the speed of sound at the sea, knots

// the site's instrument colours
#define HIGH  0xEAF7FFu
#define DIMF  0x7F95ADu
#define RADIO 0xFFB848u
#define WIRE  0x5CE1FFu
#define SOS   0xFF3B3Bu
#define CLOSE 0xFFE14Au
#define GOOD  0x7DFFA8u

typedef struct { int cx, cy, rad; } dial_t;

#define CELL  ((int)(SIX_W / (3.0f + 2.0f * PAD6)))
#define ROWS  16                       // the still part is made so many rows at a time
#define BAND  8                        // what moves, so many: all of it stays in the cache, and a cell of the side is as high
#define BALLM 61                       // the ball's window, its middle pixel in the middle
#define BY_Q  8                        // the ball's colours, so many steps a pixel up and down from the horizon
#define BY_N  (80 * BY_Q)              // and so many each way
#define NUMW  40                       // the ladder's numbers
#define NUMH  28
#define CARDM 140                      // the heading's card, two of its pixels a pixel of the glass's

static CORE_BIG struct {
    dial_t   asi, adi, alt, lamps, hdg, vsi;
    int       once;                    // its places and its pictures are made
    uint16_t *kept;                    // the still part, SIX_W x SIX_H, as it is on the glass
    uint32_t *px;                      // what is being drawn, 0xRRGGBB
    const void *hue;                   // what kept was made for
    uint16_t mark;
    int      lit, rows;                // the lights lit in it; how far it is made
    int      own;                      // the digital look
    uint32_t ramp[256];                // the lamp's colours, by the light
    float    ias, mach, alt_ft, vs, head, pitch, roll;                 // where the needles are
    float    drawn[5][2];              // where they were drawn
    int      box[5][4];                // and the box each lies in
    char     flight[12];               // whose
    uint32_t by[2 * BY_N];             // the ball's colours by the height over the horizon, the horizon in them
    uint8_t  lat[2 * BY_N][2];         // the ladder's lines: how much of one is there, half its length in quarters
    uint8_t  ball_k[BALLM * BALLM], ball_g[BALLM * BALLM];     // how much of a pixel is in the window; the glass's light on it
    uint8_t  card[CARDM * CARDM];      // what is written on the card, north up
    uint8_t  num[2][NUMH * NUMW];      // 10 and 20 of the ladder, two of its pixels a pixel
    uint8_t  over[2][2][BALLM * BALLM];        // the plane over the ball, the one over the card: its shadow, itself
} S;

/* --- a canvas: a box of the page, its rows and columns the screen's --- */

typedef struct { int x0, y0, w, h; } piece_t;

static uint32_t *row_of(const piece_t *c, int y) { return y < c->y0 || y >= c->y0 + c->h ? NULL : S.px + (y - c->y0) * c->w; }

#define DRAWN 0x01000000u              // in the top byte: something was drawn over the still part here

static uint32_t blend(uint32_t d, uint32_t s, uint32_t a)               // a of 256
{
    const uint32_t ia = 256u - a;
    const uint32_t rb = (((s & 0xFF00FFu) * a + (d & 0xFF00FFu) * ia) >> 8) & 0xFF00FFu;
    const uint32_t g = (((s & 0x00FF00u) * a + (d & 0x00FF00u) * ia) >> 8) & 0x00FF00u;
    return rb | g;
}

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float cover(float v) { return v <= 0.0f ? 0.0f : v >= 1.0f ? 1.0f : v; }
static uint32_t mixc(uint32_t a, uint32_t b, float t) { return blend(a, b, (uint32_t)(clampf(t, 0, 1) * 256.0f)); }

static int light_of(uint32_t c) { return (int)((c >> 16 & 255) * 77 + (c >> 8 & 255) * 151 + (c & 255) * 28) >> 8; }

/* a colour as the page's look has it. m: what an instrument is made of; o: with a colour of its own, a tube has but one */
static uint32_t m(uint32_t c) { return S.ramp[light_of(c)]; }
static uint32_t o(uint32_t c) { return S.own ? c : m(c); }

static void put6(const piece_t *cv, uint32_t *row, int x, uint32_t c, float k)
{
    x -= cv->x0;
    if (x >= 0 && x < cv->w && k > 0.0f) {
        row[x] = blend(row[x], c, k >= 1.0f ? 256u : (uint32_t)(k * 256.0f)) | DRAWN;
    }
}

static void fill6(const piece_t *cv, int x, int y, int w, int h, uint32_t c, float k)
{
    for (int j = y; j < y + h; j++) {
        uint32_t *row = row_of(cv, j);
        for (int i = x; row && i < x + w; i++) {
            put6(cv, row, i, c, k);
        }
    }
}

/* a convex shape: a pixel's part of it is how far it is inside the nearest edge */
static void poly6(const piece_t *cv, const float *p, int n, uint32_t c, float k)
{
    float nx[6], ny[6], d[6], x0 = p[0], x1 = p[0], y0 = p[1], y1 = p[1], area = 0;
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        area += p[2 * i] * p[2 * j + 1] - p[2 * j] * p[2 * i + 1];
        x0 = p[2 * i] < x0 ? p[2 * i] : x0;
        x1 = p[2 * i] > x1 ? p[2 * i] : x1;
        y0 = p[2 * i + 1] < y0 ? p[2 * i + 1] : y0;
        y1 = p[2 * i + 1] > y1 ? p[2 * i + 1] : y1;
    }
    if (y1 + 1.5f < (float)cv->y0 || y0 - 1.5f > (float)(cv->y0 + cv->h - 1)) {
        return;
    }
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        const float ex = p[2 * j] - p[2 * i], ey = p[2 * j + 1] - p[2 * i + 1], q = (area > 0 ? 1.0f : -1.0f) / sqrtf(ex * ex + ey * ey + 1e-6f);
        nx[i] = -ey * q;
        ny[i] = ex * q;
        d[i] = nx[i] * p[2 * i] + ny[i] * p[2 * i + 1];
    }
    for (int y = (int)floorf(y0 - 0.5f); y <= (int)ceilf(y1 + 0.5f); y++) {
        uint32_t *row = row_of(cv, y);
        if (!row) {
            continue;
        }
        float xa = x0 - 0.5f, xb = x1 + 0.5f, c0[6];   // where in this row it can be: inside every edge
        for (int i = 0; i < n; i++) {
            c0[i] = ny[i] * (float)y - d[i] + 0.5f;
            if (nx[i] > 1e-3f) {
                xa = fmaxf(xa, -c0[i] / nx[i]);
            } else if (nx[i] < -1e-3f) {
                xb = fminf(xb, -c0[i] / nx[i]);
            } else if (c0[i] <= 0.0f) {
                xb = xa - 1.0f;
            }
        }
        for (int x = (int)ceilf(xa); (float)x <= xb; x++) {
            float in = 1.0f;
            for (int i = 0; i < n; i++) {
                const float v = nx[i] * (float)x + c0[i];
                in = v < in ? v : in;
            }
            put6(cv, row, x, c, in * k);
        }
    }
}

static void line6(const piece_t *cv, float x0, float y0, float x1, float y1, float w, uint32_t c, float k)
{
    const float dx = x1 - x0, dy = y1 - y0, n2 = 1.0f / (dx * dx + dy * dy + 1e-6f), h = w * 0.5f + 0.5f;
    for (int y = (int)floorf(fminf(y0, y1) - h); y <= (int)ceilf(fmaxf(y0, y1) + h); y++) {
        uint32_t *row = row_of(cv, y);
        for (int x = (int)floorf(fminf(x0, x1) - h); row && x <= (int)ceilf(fmaxf(x0, x1) + h); x++) {
            const float px = (float)x - x0, py = (float)y - y0, t = clampf((px * dx + py * dy) * n2, 0, 1);
            const float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
            if (d2 < h * h) {
                put6(cv, row, x, c, cover(h - sqrtf(d2)) * k);
            }
        }
    }
}

/* --- gradients, as a canvas has them --- */

typedef struct {
    int      radial;                   // 0: from (x0, y0) to (x1, y1); 1: the circles (x0 y0 r0) to (x1 y1 r1)
    float    x0, y0, r0, x1, y1, r1;
    int      n;
    float    at[3];
    uint32_t c[3];
    float    a[3];
} grad_t;

static float grad_t_at(const grad_t *g, float x, float y)
{
    const float cdx = g->x1 - g->x0, cdy = g->y1 - g->y0, px = x - g->x0, py = y - g->y0;
    if (!g->radial) {
        return (px * cdx + py * cdy) / (cdx * cdx + cdy * cdy);
    }
    const float dr = g->r1 - g->r0, q = cdx * cdx + cdy * cdy - dr * dr, b = px * cdx + py * cdy + g->r0 * dr, c = px * px + py * py - g->r0 * g->r0;
    const float disc = b * b - q * c;
    if (fabsf(q) < 1e-4f || disc < 0.0f) {
        return 0.0f;
    }
    const float s = sqrtf(disc), t1 = (b + s) / q, t2 = (b - s) / q, hi = fmaxf(t1, t2);
    return g->r0 + hi * dr >= 0.0f ? hi : fminf(t1, t2);
}

static void grad_at(const grad_t *g, float x, float y, uint32_t *c, float *a)
{
    const float t = grad_t_at(g, x, y);
    int k = 1;
    while (k < g->n - 1 && t > g->at[k]) {
        k++;
    }
    const float f = cover((t - g->at[k - 1]) / (g->at[k] - g->at[k - 1]));
    *c = mixc(g->c[k - 1], g->c[k], f);
    *a = g->a[k - 1] + (g->a[k] - g->a[k - 1]) * f;
}

/* a ring from ri to ro (ri 0: a disc) painted with g, or with one colour */
static void ring6(const piece_t *cv, float cx, float cy, float ri, float ro, const grad_t *g, uint32_t one, float k1)
{
    for (int y = (int)floorf(cy - ro - 1.0f); y <= (int)ceilf(cy + ro + 1.0f); y++) {
        uint32_t *row = row_of(cv, y);
        const float dy = (float)y - cy;
        for (int x = (int)floorf(cx - ro - 1.0f); row && x <= (int)ceilf(cx + ro + 1.0f); x++) {
            const float dx = (float)x - cx, d2 = dx * dx + dy * dy;
            if (d2 >= (ro + 0.5f) * (ro + 0.5f) || (ri > 0.5f && d2 <= (ri - 0.5f) * (ri - 0.5f))) {
                continue;
            }
            const float d = sqrtf(d2), k = cover(ro + 0.5f - d) * (ri > 0.0f ? cover(d - ri + 0.5f) : 1.0f);
            uint32_t c = one;
            float a = k1;
            if (g) {
                grad_at(g, (float)x, (float)y, &c, &a);
            }
            put6(cv, row, x, c, k * a);
        }
    }
}

static void disc6(const piece_t *cv, float x, float y, float r, uint32_t c, float k) { ring6(cv, x, y, 0, r, NULL, c, k); }
static void loop6(const piece_t *cv, float x, float y, float r, float w, uint32_t c, float k) { ring6(cv, x, y, r - w / 2, r + w / 2, NULL, c, k); }

/* the glass over a dial: a soft light from the top left, how much of it at a pixel */
static float glare_a(const dial_t *c, float x, float y)
{
    const float R6 = (float)c->rad, gx = (float)c->cx - R6 * 0.45f, gy = (float)c->cy - R6 * 0.55f;
    const float t = sqrtf((x - gx) * (x - gx) + (y - gy) * (y - gy)) / (R6 * 1.1f);
    return t < 0.5f ? 0.13f - 0.2f * t : t < 1.0f ? 0.06f * (1.0f - t) : 0.0f;
}

/* --- the instruments' own small figures --- */

static const font_t *fig_font(float px) { return px >= 9.0f ? &FONT_FIG : &FONT_FIG_S; }
static float least6(float k, float R6) { return fmaxf(k * R6, 9.5f); }

static const glyph_t *glyph_of(const font_t *f, char c)
{
    int lo = 0, hi = (int)f->count - 1;
    while (lo <= hi) {
        const int q = (lo + hi) / 2;
        if (f->glyphs[q].cp == (uint8_t)c) {
            return &f->glyphs[q];
        }
        if (f->glyphs[q].cp < (uint8_t)c) {
            lo = q + 1;
        } else {
            hi = q - 1;
        }
    }
    return NULL;
}

static int ink_at(const font_t *f, const glyph_t *g, int gx, int gy)
{
    if (gx < 0 || gy < 0 || gx >= g->w || gy >= g->h) {
        return 0;
    }
    const uint8_t b = f->bitmap[g->off + (uint32_t)(gy * ((g->w + 1) / 2) + gx / 2)];
    return (gx & 1) ? (b & 15) : (b >> 4);
}

static int fig_w(const font_t *f, const char *s)
{
    int w = 0;
    for (; *s; s++) {
        const glyph_t *g = glyph_of(f, *s);
        w += g ? g->adv : 0;
    }
    return w;
}

/* a figure, its ink's middle at y; ya..yb: the rows it may show in */
static void fig_in(const piece_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c, int left, int ya, int yb)
{
    int px = (int)lroundf(left ? x : x - (float)fig_w(f, s) / 2.0f);
    const int top = (int)lroundf(y + (float)(f->ascent - 1) * 0.5f) - f->ascent;
    for (; *s; s++) {
        const glyph_t *g = glyph_of(f, *s);
        for (int j = 0; g && j < g->h; j++) {
            const int py = top + g->yo + j;
            uint32_t *row = py >= ya && py < yb ? row_of(cv, py) : NULL;
            for (int i = 0; row && i < g->w; i++) {
                put6(cv, row, px + g->xo + i, c, (float)ink_at(f, g, i, j) / 15.0f);
            }
        }
        px += g ? g->adv : 0;
    }
}

static void fig(const piece_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c) { fig_in(cv, f, s, x, y, c, 0, -999, 999); }

/* how much ink a figure has at (u, v) from its middle, each letter read between its pixels */
static float fig_ink(const font_t *f, const char *s, float u, float v)
{
    float gx = u + (float)fig_w(f, s) * 0.5f - 0.5f, sum = 0;
    const float y = v + (float)(f->ascent + 1) * 0.5f - 0.5f;
    for (; *s; s++) {
        const glyph_t *g = glyph_of(f, *s);
        if (!g) {
            continue;
        }
        const float px = gx - (float)g->xo, py = y - (float)g->yo;
        if (px > -1.0f && py > -1.0f && px < (float)g->w && py < (float)g->h) {
            const int ix = (int)floorf(px), iy = (int)floorf(py);
            const float fx = px - (float)ix, fy = py - (float)iy;
            sum += (float)ink_at(f, g, ix, iy) * (1.0f - fx) * (1.0f - fy) + (float)ink_at(f, g, ix + 1, iy) * fx * (1.0f - fy) +
                   (float)ink_at(f, g, ix, iy + 1) * (1.0f - fx) * fy + (float)ink_at(f, g, ix + 1, iy + 1) * fx * fy;
        }
        gx -= (float)g->adv;
    }
    return cover(sum / 15.0f);
}

/* --- the scales, the site's --- */

static float speed_angle(float kt)                     // spread wide at the low speeds, pressed together above 250
{
    const float v = clampf(kt, 0, 420);
    return (v <= 40.0f ? 15.0f * v / 40.0f : v <= 250.0f ? 15.0f + (v - 40.0f) * 235.0f / 210.0f : 250.0f + (v - 250.0f) * 95.0f / 150.0f) * D2R;
}

static float rate_angle(float fpm)                     // 0 at nine o'clock, a climb turns it up
{
    static const float P[6][2] = { { 0, 0 }, { 500, 40 }, { 1000, 75 }, { 2000, 115 }, { 4000, 150 }, { 6000, 170 } };
    const float a = fminf(fabsf(fpm), 6400.0f);
    int i = 1;
    while (i < 5 && a > P[i][0]) {
        i++;
    }
    const float d = P[i - 1][1] + (a - P[i - 1][0]) * (P[i][1] - P[i - 1][1]) / (P[i][0] - P[i - 1][0]);
    return (270.0f + (fpm > 0 ? d : -d)) * D2R;
}

static void tick6(const piece_t *cv, const dial_t *c, float a, float r0, float r1, float w, uint32_t col)
{
    const float s = sinf(a), k = cosf(a);
    line6(cv, (float)c->cx + s * r0, (float)c->cy - k * r0, (float)c->cx + s * r1, (float)c->cy - k * r1, w, col, 1);
}

/* --- the still part: the plate and the faces --- */

static void plate(const piece_t *cv)
{
    const int x = SIX_X, y = SIX_Y, w = SIX_W, h = SIX_H;
    const grad_t paint = { 0, (float)x, (float)y, 0, (float)(x + w), (float)(y + h), 0, 3, { 0, 0.55f, 1 },
                           { m(0x13284Au), m(0x0A1730u), m(0x050C1Cu) }, { 1, 1, 1 } };
    const float lx = (float)x + (float)w * 0.25f, ly = (float)y + (float)h * 0.1f, r = 7.0f;
    for (int py = cv->y0; py < cv->y0 + cv->h; py++) {
        uint32_t *row = row_of(cv, py);
        for (int px = x; px < x + w; px++) {
            uint32_t c;
            float a;
            grad_at(&paint, (float)px, (float)py, &c, &a);
            const float d = sqrtf(((float)px - lx) * ((float)px - lx) + ((float)py - ly) * ((float)py - ly)) / ((float)w * 0.8f);
            if (d < 1.0f) {                            // a light on it from the top left
                c = blend(c, m(0x78AAE6u), (uint32_t)(0.08f * (1.0f - d) * 256.0f));
            }
            uint32_t hsh = (uint32_t)px * 73856093u ^ (uint32_t)py * 19349663u;        // a little grain in the paint
            hsh ^= hsh >> 13;
            hsh *= 0x5BD1E995u;
            hsh ^= hsh >> 15;
            if (hsh % 6u == 0u) {
                c = (hsh & 64u) ? blend(c, m(0xFFFFFFu), 9) : blend(c, 0, 20);
            }
            // its corners as soft as the keys', its edge catching the light at the top
            const float ex = fmaxf(fabsf((float)(px - x) - (float)(w - 1) / 2) - ((float)w / 2 - r), 0);
            const float ey = fmaxf(fabsf((float)(py - y) - (float)(h - 1) / 2) - ((float)h / 2 - r), 0);
            const float in = r - sqrtf(ex * ex + ey * ey);
            c = in < 1.2f ? blend(c, m(0x5CA8D8u), (uint32_t)(clampf(1.2f - in, 0, 1) * (py < y + h / 2 ? 90.0f : 44.0f))) : c;
            put6(cv, row, px, c, cover(in + 0.5f));
        }
    }
}

static void screw(const piece_t *cv, float x, float y, float r)
{
    disc6(cv, x + r * 0.25f, y + r * 0.35f, r * 1.1f, 0, 0.55f);
    const grad_t head = { 1, x - r * 0.35f, y - r * 0.35f, r * 0.1f, x, y, r, 3, { 0, 0.6f, 1 }, { m(0x9FB3CCu), m(0x4A5D78u), m(0x1B2638u) }, { 1, 1, 1 } };
    ring6(cv, x, y, 0, r, &head, 0, 1);
    const float c = cosf(0.5f) * r * 0.75f, s = sinf(0.5f) * r * 0.75f;
    line6(cv, x - c, y - s, x + c, y + s, 1.0f, m(0x0B1220u), 0.8f);
}

static void screws(const piece_t *cv, const dial_t *c)
{
    const float k = (float)CELL * 0.425f, r = fmaxf(1.6f, (float)CELL * 0.026f);
    for (int j = 0; j < 4; j++) {
        screw(cv, (float)c->cx + (j & 1 ? k : -k), (float)c->cy + (j & 2 ? k : -k), r);
    }
}

/* an instrument's place: the bezel's shadow on the plate, a screw in each corner, the bezel, and the face inside */
static void case6(const piece_t *cv, const dial_t *c)
{
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy, sx = X + 0.02f * CELL, sy = Y + 0.03f * CELL;
    const grad_t sh = { 1, sx, sy, R6 * 1.02f, sx, sy, R6 * 1.24f, 2, { 0, 1 }, { 0, 0 }, { 0.6f, 0 } };
    ring6(cv, sx, sy, 0, R6 * 1.24f, &sh, 0, 1);
    screws(cv, c);
    const grad_t rim = { 0, X - R6, Y - R6, 0, X + R6, Y + R6, 0, 3, { 0, 0.5f, 1 }, { m(0x4A5F80u), m(0x17233Au), m(0x0A1222u) }, { 1, 1, 1 } };
    ring6(cv, X, Y, 0, R6 * 1.11f, &rim, 0, 1);
    loop6(cv, X, Y, R6 * 1.11f, 1.0f, m(0x5CA8D8u), 0.35f);
    const grad_t in = { 1, X - 0.3f * R6, Y - 0.35f * R6, 0.05f * R6, X, Y, 1.05f * R6, 2, { 0, 1 }, { m(0x11233Fu), m(0x050B19u) }, { 1, 1 } };
    ring6(cv, X, Y, 0, R6, &in, 0, 1);
    const grad_t bevel = { 0, X - R6, Y - R6, 0, X + R6, Y + R6, 0, 2, { 0, 1 }, { m(0x04070Eu), m(0x3F5576u) }, { 1, 1 } };
    const float bw = fmaxf(1.0f, R6 * 0.035f);
    ring6(cv, X, Y, R6 * 1.018f - bw * 0.5f, R6 * 1.018f + bw * 0.5f, &bevel, 0, 1);
}

typedef struct { int x, y, w, h; float px; } win_t;

static win_t drum_window(const dial_t *c, int n, float mx, float my)   // n drums, their middle at (mx, my) radii out
{
    const float R6 = (float)c->rad, px = least6(0.24f, R6);
    const int h = (int)lroundf(px + 3.0f), w = (int)lroundf((float)n * (px * 0.58f + 2.0f));
    return (win_t){ (int)lroundf((float)c->cx + mx * R6 - (float)w / 2.0f), (int)lroundf((float)c->cy + my * R6 - (float)h / 2.0f), w, h, px };
}

static win_t mach_window(void) { return drum_window(&S.asi, 2, -0.02f, 0.3f); }

static win_t alt_window(void)                          // the three drums and the fixed 00 after them, the pair centred
{
    win_t w = drum_window(&S.alt, 3, 0, 0.27f);
    w.x = (int)lroundf((float)w.x - (least6(0.2f, (float)S.alt.rad) * 1.15f + 2.0f) / 2.0f);
    return w;
}

static void cut_window(const piece_t *cv, const win_t *w)              // dark, its lower edge lit, its upper in shade
{
    fill6(cv, w->x - 1, w->y - 1, w->w + 2, w->h + 2, m(0x101B2Cu), 1);
    fill6(cv, w->x - 1, w->y + w->h, w->w + 2, 1, m(0x4A6286u), 1);
    fill6(cv, w->x + w->w, w->y - 1, 1, w->h + 2, m(0x2A3A55u), 1);
    fill6(cv, w->x, w->y, w->w, w->h, m(0x01040Cu), 1);
}

static void faces(const piece_t *cv)
{
    char t[12];
    const uint32_t hi = m(HIGH), dim = m(DIMF);
    const dial_t *c = &S.asi;                          // the airspeed
    const float R6 = (float)c->rad;
    static const int LABELS[7] = { 40, 100, 150, 200, 250, 300, 350 };
    for (int v = 40; v <= 400; v += 10) {
        const int major = v % 50 == 0 || v == 40;
        tick6(cv, c, speed_angle((float)v), R6 * (major ? 0.8f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, hi);
    }
    for (int k = 0; k < 7; k++) {
        const float a = speed_angle((float)LABELS[k]);
        snprintf(t, sizeof t, "%d", LABELS[k]);
        fig(cv, fig_font(least6(0.2f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.64f, (float)c->cy - cosf(a) * R6 * 0.64f, hi);
    }
    fig(cv, &FONT_FIG_S, "KNOTS", (float)c->cx, (float)c->cy - R6 * 0.25f, dim);
    const win_t mw = mach_window();
    cut_window(cv, &mw);
    disc6(cv, (float)mw.x - 2.5f, (float)(mw.y + mw.h) - 2.0f, 1.2f, hi, 1);

    c = &S.alt;                                        // the altitude
    for (int i = 0; i < 50; i++) {
        const int major = i % 5 == 0;
        tick6(cv, c, (float)i * 7.2f * D2R, R6 * (major ? 0.79f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, hi);
    }
    for (int k = 0; k < 10; k++) {
        const float a = (float)k * 36.0f * D2R;
        snprintf(t, sizeof t, "%d", k);
        fig(cv, fig_font(least6(0.22f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.67f, (float)c->cy - cosf(a) * R6 * 0.67f, hi);
    }
    const win_t aw = alt_window();
    cut_window(cv, &aw);
    fig_in(cv, fig_font(least6(0.2f, R6)), "00", (float)(aw.x + aw.w + 2), (float)aw.y + (float)aw.h / 2.0f, hi, 1, -999, 999);
    fig(cv, &FONT_FIG_S, "FT", (float)c->cx, (float)c->cy - R6 * 0.32f, dim);

    c = &S.vsi;                                        // the vertical speed
    static const int RUNS[3][3] = { { 100, 1000, 100 }, { 1500, 2000, 500 }, { 3000, 6000, 1000 } };
    static const int LV[4] = { 500, 1000, 2000, 4000 };
    static const char *const LS[4] = { ".5", "1", "2", "4" };
    const float X = (float)c->cx, Y = (float)c->cy;
    tick6(cv, c, rate_angle(0), R6 * 0.8f, R6 * 0.935f, 1.15f, hi);
    for (int r = 0; r < 3; r++) {
        for (int v = RUNS[r][0]; v <= RUNS[r][1]; v += RUNS[r][2]) {
            const int major = v == 500 || v == 1000 || v == 2000 || v == 4000;
            for (int s = -1; s <= 1; s += 2) {
                tick6(cv, c, rate_angle((float)(s * v)), R6 * (major ? 0.8f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, hi);
            }
        }
    }
    const font_t *f = fig_font(least6(0.2f, R6));
    for (int k = 0; k < 8; k++) {
        const float a = rate_angle((float)(k & 1 ? LV[k / 2] : -LV[k / 2]));
        fig(cv, f, LS[k / 2], X + sinf(a) * R6 * 0.62f, Y - cosf(a) * R6 * 0.62f, hi);
    }
    fig(cv, f, "0", X - R6 * 0.62f, Y, hi);
    fig(cv, &FONT_FIG_S, "UP", X + R6 * 0.05f, Y - R6 * 0.3f, dim);
    fig(cv, &FONT_FIG_S, "DN", X + R6 * 0.05f, Y + R6 * 0.3f, dim);
    fig(cv, &FONT_FIG_S, "V/S", X + R6 * 0.36f, Y, dim);
}

static void adi_face(const piece_t *cv)
{
    const dial_t *c = &S.adi;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    const grad_t mask = { 0, X - R6, Y - R6, 0, X + R6, Y + R6, 0, 2, { 0, 1 }, { m(0x0D1B35u), m(0x050B19u) }, { 1, 1 } };
    ring6(cv, X, Y, R6 * WINDOW6, R6, &mask, 0, 1);
    static const int BANK[5] = { 10, 20, 30, 45, 60 };    // the bank's scale, zero at the foot: long at 30 and 60
    for (int k = 0; k < 10; k++) {
        const int b = BANK[k / 2], big = b == 30 || b == 60;
        tick6(cv, c, (180.0f + (float)(k & 1 ? b : -b)) * D2R, R6 * 0.77f, R6 * (big ? 0.9f : 0.85f), fmaxf(1.0f, (big ? 0.045f : 0.03f) * R6), m(HIGH));
    }
    const uint32_t amber = o(RADIO);                      // the zero mark and the wings-level ones: the plane's own
    const float lw6 = fmaxf(1.0f, 0.035f * R6);
    line6(cv, X, Y + R6 * 0.78f, X - R6 * 0.05f, Y + R6 * 0.89f, lw6, amber, 1);
    line6(cv, X - R6 * 0.05f, Y + R6 * 0.89f, X + R6 * 0.05f, Y + R6 * 0.89f, lw6, amber, 1);
    line6(cv, X + R6 * 0.05f, Y + R6 * 0.89f, X, Y + R6 * 0.78f, lw6, amber, 1);
    fill6(cv, (int)lroundf(X + R6 * 0.76f), c->cy - 1, (int)lroundf(R6 * 0.12f), 2, amber, 1);
    fill6(cv, (int)lroundf(X - R6 * 0.88f), c->cy - 1, (int)lroundf(R6 * 0.12f), 2, amber, 1);
}

static void hdg_face(const piece_t *cv)
{
    const dial_t *c = &S.hdg;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy, cr = R6 * CARD6;
    const grad_t lit = { 1, X - 0.25f * cr, Y - 0.3f * cr, 0.05f * cr, X, Y, cr, 2, { 0, 1 }, { m(0x13284Au), m(0x081329u) }, { 1, 1 } };
    ring6(cv, X, Y, 0, cr, &lit, 0, 1);                // the card, without what is written on it
    for (int d = 45; d < 360; d += 90) {               // the fixed ring over its edge, the mark at the top amber
        const float a = (float)d * D2R;
        disc6(cv, X + sinf(a) * R6 * 0.93f, Y - cosf(a) * R6 * 0.93f, fmaxf(1.0f, R6 * 0.035f), m(HIGH), 1);
    }
    const float tri[6] = { X, Y - R6 * 0.84f, X - R6 * 0.07f, Y - R6 * 0.98f, X + R6 * 0.07f, Y - R6 * 0.98f };
    poly6(cv, tri, 3, o(RADIO), 1);
}

/* the warning lights: the two master ones across the top, the six in two columns */
static const struct { const char *say; uint32_t c; } LAMP[SIX_LAMPS] = {
    { "WARNING", SOS }, { "CAUTION", RADIO }, { "7700", SOS }, { "7500", SOS }, { "7600", RADIO }, { "CLOSE", CLOSE }, { "LOST", RADIO }, { "GROUND", GOOD },
};

static void lamps(const piece_t *cv)
{
    const float cell = CELL, x0 = (float)S.lamps.cx - cell / 2.0f, y0 = (float)S.lamps.cy - cell / 2.0f;
    screws(cv, &S.lamps);
    for (int i = 0; i < SIX_LAMPS; i++) {
        const int on = S.lit >> i & 1, j = i - 2;
        const float fx = 0.035f + (float)(i & 1) * 0.475f, fy = i < 2 ? 0.12f : 0.31f + (float)(j / 2) * 0.185f, fh = i < 2 ? 0.15f : 0.155f;
        const int x = (int)lroundf(x0 + fx * cell), y = (int)lroundf(y0 + fy * cell), w = (int)lroundf(0.455f * cell), h = (int)lroundf(fh * cell);
        const uint32_t c = o(LAMP[i].c), edge = on ? c : m(0x25344Fu);
        for (int k = 0; k < h; k++) {
            fill6(cv, x, y + k, w, 1, mixc(m(0x0D1320u), m(0x03060Cu), (float)k / (float)(h - 1)), 1);
        }
        if (on) {
            fill6(cv, x, y, w, h, c, 0.28f);
        }
        fill6(cv, x, y, w, 1, edge, 1);
        fill6(cv, x, y + h - 1, w, 1, edge, 1);
        fill6(cv, x, y, 1, h, edge, 1);
        fill6(cv, x + w - 1, y, 1, h, edge, 1);
        const font_t *f = fig_w(&FONT_FIG, LAMP[i].say) <= w - 2 ? &FONT_FIG : &FONT_FIG_S;
        fig(cv, f, LAMP[i].say, (float)x + (float)w / 2, (float)y + (float)h / 2, on ? mixc(c, m(0xFFFFFFu), 0.45f) : m(0x4D5D78u));
    }
    fig(cv, &FONT_FIG_S, "ALERTS", (float)S.lamps.cx, (float)S.lamps.cy + cell * 0.43f, m(DIMF));
}

/* --- between the canvas and the glass --- */

static uint32_t wide888(uint16_t c)                    // the glass's colour in full
{
    const uint32_t r = c >> 11, g = c >> 5 & 63, b = c & 31;
    return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}

static uint16_t glass565(uint32_t c, int x, int y)     // its steps are coarse in the dark: scattered in a 4 x 4 square
{
    static const uint8_t B[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    const int d = B[(y & 3) << 2 | (x & 3)];
    int r = (int)(c >> 16 & 255) + d / 2, g = (int)(c >> 8 & 255) + d / 4, b = (int)(c & 255) + d / 2;
    r = r > 255 ? 255 : r;
    g = g > 255 ? 255 : g;
    b = b > 255 ? 255 : b;
    return (uint16_t)(r >> 3 << 11 | g >> 2 << 5 | b >> 3);
}

/* what is written on the heading's card, drawn once: a tick every 10, longer every 30, the figures, their tops to its edge */
static void card_once(void)
{
    const float R6 = (float)S.hdg.rad, cr = R6 * CARD6;
    for (int j = 0; j < CARDM; j++) {
        for (int i = 0; i < CARDM; i++) {
            const float x = ((float)i - CARDM / 2) * 0.5f, y = ((float)j - CARDM / 2) * 0.5f, r = sqrtf(x * x + y * y);
            if (r > cr || r < cr * 0.8f) {
                continue;
            }
            const float a = atan2f(x, -y) / D2R, k = roundf(a / 10.0f);
            const int lg = abs((int)k) % 3 == 0;
            const float off = fabsf(r * sinf((a - k * 10.0f) * D2R));
            S.card[j * CARDM + i] = (uint8_t)(255.0f * cover((lg ? 1.15f : 1.0f) / 2 + 0.5f - off) * cover(r - cr * (lg ? 0.85f : 0.91f) + 0.5f) * cover(cr * 0.98f - r + 0.5f));
        }
    }
    for (int d = 0; d < 360; d += 30) {
        const float a = (float)d * D2R, cs = cosf(a), sn = sinf(a), cx = sn * cr * 0.71f, cy = -cs * cr * 0.71f;
        const font_t *f = fig_font(least6(d % 90 ? 0.18f : 0.2f, R6));
        char t[12];
        if (d % 90) {
            snprintf(t, sizeof t, "%d", d / 10);
        } else {
            snprintf(t, sizeof t, "%c", "NESW"[d / 90]);
        }
        for (int j = -20; j <= 20; j++) {
            for (int i = -20; i <= 20; i++) {
                const int px = CARDM / 2 + (int)lroundf(cx * 2) + i, py = CARDM / 2 + (int)lroundf(cy * 2) + j;
                const float dx = (float)(px - CARDM / 2) * 0.5f - cx, dy = (float)(py - CARDM / 2) * 0.5f - cy;
                const int v = (int)(fig_ink(f, t, dx * cs + dy * sn, -dx * sn + dy * cs) * 255.0f);
                if (px >= 0 && py >= 0 && px < CARDM && py < CARDM && v > S.card[py * CARDM + px]) {
                    S.card[py * CARDM + px] = (uint8_t)v;
                }
            }
        }
    }
}

/* the ball by tables: its colours for this look; its window and the glass over it are the same for all */
static void ball_tables(void)
{
    // by one lamp the sky and the ground are told apart by their light alone: the sky lit, the ground near dark
    static const uint32_t OWN[6] = { 0x0A2548u, 0x1B5E98u, 0x3AA6DAu, 0x6B4420u, 0x462A10u, 0x1D1006u }, LAMPS[6] = { 0x1A1A1Au, 0x323232u, 0x525252u, 0x141414u, 0x0E0E0Eu, 0x080808u };
    static const int LAT[6] = { -20, -10, -5, 5, 10, 20 };
    const uint32_t *const sky = S.own ? OWN : LAMPS, *const earth = sky + 3;
    const float R6 = (float)S.adi.rad, ppd = R6 * 0.045f, span = 1.4f * R6, hl = fmaxf(1.0f, R6 * 0.03f) * 0.5f + 0.5f, rw = R6 * WINDOW6;
    for (int i = 0; i < 2 * BY_N; i++) {
        const float by = ((float)(i - BY_N) + 0.5f) / BY_Q;
        const float t = by < 0 ? clampf((by + span) / span, 0, 1) : clampf(by / span, 0, 1);
        const uint32_t c = by < 0 ? (t < 0.62f ? mixc(sky[0], sky[1], t / 0.62f) : mixc(sky[1], sky[2], (t - 0.62f) / 0.38f))
                                  : (t < 0.4f ? mixc(earth[0], earth[1], t * 2.5f) : mixc(earth[1], earth[2], (t - 0.4f) / 0.6f));
        S.by[i] = mixc(c, m(HIGH), cover(hl - fabsf(by)));
        S.lat[i][0] = S.lat[i][1] = 0;
        for (int l = 0; l < 6; l++) {                  // the pitch ladder: 5 short, 10 and 20 long
            const float k = cover(hl - fabsf(by + (float)LAT[l] * ppd));
            if (k > 0.0f) {
                S.lat[i][0] = (uint8_t)(k * 255.0f);
                S.lat[i][1] = (uint8_t)(((abs(LAT[l]) == 5 ? R6 * 0.1f : R6 * 0.3f) + 0.5f) * 4.0f);
            }
        }
    }
    for (int j = 0; j < BALLM; j++) {
        for (int i = 0; i < BALLM; i++) {
            const float dx = (float)(i - BALLM / 2), dy = (float)(j - BALLM / 2);
            S.ball_k[j * BALLM + i] = (uint8_t)(cover(rw + 0.5f - sqrtf(dx * dx + dy * dy)) * 255.0f + 0.5f);
            S.ball_g[j * BALLM + i] = (uint8_t)(glare_a(&S.adi, (float)S.adi.cx + dx, (float)S.adi.cy + dy) * 256.0f);
        }
    }
}

static void planes_once(void);

_Static_assert(SIDE_SIX_ROOM == SIX_W * (SIX_H * 2 + ROWS * 4), "the room it is given");
void six_room(void *room)
{
    S.kept = room;
    S.px = room ? (uint32_t *)((uint8_t *)room + SIX_W * SIX_H * 2) : NULL;
    S.lit = -1;                                        // nothing of the still part is there
}

static int six_begin(void)
{
    if (S.px && !S.once) {
        S.once = 1;
        dial_t *const D[6] = { &S.asi, &S.adi, &S.alt, &S.lamps, &S.hdg, &S.vsi };
        for (int k = 0; k < 6; k++) {
            D[k]->cx = SIX_X + (int)lroundf((PAD6 + (float)(k % 3) + 0.5f) * CELL);
            D[k]->cy = SIX_Y + (int)lroundf((PAD6 + (float)(k / 3) + 0.5f) * CELL);
            D[k]->rad = (int)lroundf(CELL * 0.42f);
        }
        card_once();
        planes_once();
    }
    return S.px != NULL;
}

/* the still part, rows of it a call; 1: all of it is there */
int six_still(const side_env_t *e, int lit, int rows)
{
    if (!six_begin()) {
        return 0;
    }
    const uint16_t mark = e->col[0][700];
    if (S.hue != e->hue || S.mark != mark || S.lit != lit) {
        S.hue = e->hue;
        S.mark = mark;
        S.lit = lit;
        S.rows = 0;
        S.own = e->hue != NULL;
        for (int k = 0; k < 256; k++) {
            S.ramp[k] = lamp_colour(e, k * 4 + 2);
        }
        ball_tables();
    }
    const dial_t *const D[5] = { &S.asi, &S.adi, &S.alt, &S.hdg, &S.vsi };
    for (int end = S.rows + rows; S.rows < SIX_H && S.rows < end; S.rows += ROWS) {
        const piece_t cv = { SIX_X, SIX_Y + S.rows, SIX_W, SIX_H - S.rows < ROWS ? SIX_H - S.rows : ROWS };
        const uint32_t ground = m((uint32_t)(SIDE_GROUND / 4) * 0x010101u);
        for (int i = 0; i < cv.w * cv.h; i++) {
            S.px[i] = ground;
        }
        plate(&cv);
        for (int k = 0; k < 5; k++) {
            if (cv.y0 < D[k]->cy + CELL * 2 / 3 && cv.y0 + cv.h > D[k]->cy - CELL * 2 / 3) {
                case6(&cv, D[k]);
            }
        }
        faces(&cv);
        adi_face(&cv);
        hdg_face(&cv);
        lamps(&cv);
        for (int y = cv.y0; y < cv.y0 + cv.h; y++) {
            uint32_t *row = row_of(&cv, y);
            uint16_t *to = S.kept + (y - SIX_Y) * SIX_W;
            for (int x = 0; x < SIX_W; x++) {
                for (int k = 0; k < 5; k++) {          // the glass over each
                    const int dx = x + SIX_X - D[k]->cx, dy = y - D[k]->cy;
                    if (dx * dx + dy * dy <= D[k]->rad * D[k]->rad) {
                        row[x] = blend(row[x], m(0xC8E1FFu), (uint32_t)(glare_a(D[k], (float)(x + SIX_X), (float)y) * 256.0f));
                    }
                }
                to[x] = glass565(row[x], x + SIX_X, y);
            }
        }
    }
    return S.rows >= SIX_H;
}

/* --- what moves --- */

static void turned(const piece_t *cv, float cx, float cy, float a, const float *q, int n, float k, float ox, float oy, uint32_t col, float al)
{
    float p[12];                                       // q in radii
    const float c = cosf(a), s = sinf(a);
    for (int i = 0; i < n; i++) {
        p[2 * i] = cx + (q[2 * i] * c - q[2 * i + 1] * s) * k + ox;
        p[2 * i + 1] = cy + (q[2 * i] * s + q[2 * i + 1] * c) * k + oy;
    }
    poly6(cv, p, n, col, al);
}

static void pointer(const piece_t *cv, const dial_t *c, float a, float tip)
{
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    const float tail[8] = { -0.045f, 0, 0.045f, 0, 0.045f, 0.24f, -0.045f, 0.24f };
    const float blade[10] = { -0.04f, 0, -0.025f, -tip * 0.75f, 0, -tip, 0.025f, -tip * 0.75f, 0.04f, 0 };
    turned(cv, X, Y, a, tail, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);        // its shadow on the face
    turned(cv, X, Y, a, blade, 5, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);
    turned(cv, X, Y, a, tail, 4, R6, 0, 0, m(0x1B2C48u), 1);
    turned(cv, X, Y, a, blade, 5, R6, 0, 0, m(HIGH), 1);
    const float hr = fmaxf(2.0f, R6 * 0.08f);          // the hub
    disc6(cv, X, Y, hr, m(0x0B1424u), 1);
    loop6(cv, X, Y, hr, 1.0f, m(0x4A5F80u), 1);
}

/* the planes fixed over the ball and the card, and the ladder's numbers: drawn once, how much of each pixel they have */
static void planes_once(void)
{
    static const float body[12] = { 0, -0.34f, 0.03f, -0.27f, 0.025f, 0.22f, 0, 0.3f, -0.025f, 0.22f, -0.03f, -0.27f };
    static const float wing[2][8] = { { 0.03f, -0.08f, 0.3f, 0.02f, 0.3f, 0.07f, 0.03f, 0.04f }, { 0.025f, 0.22f, 0.11f, 0.28f, 0.11f, 0.32f, 0, 0.3f } };
    const piece_t cv = { 0, 0, BALLM, BALLM };
    const float R6 = (float)S.adi.rad, X = BALLM / 2, Y = BALLM / 2, th = fmaxf(1.5f, R6 * 0.04f) / R6 / 2;
    for (int q = 0; q < 4; q++) {
        const int pass = q & 1;
        const float a = pass ? 1.0f : 0.5f, sx = pass ? 0 : R6 * 0.015f, sy = pass ? 0 : R6 * 0.03f;
        const uint32_t w = 0xFFFFFFu;
        memset(S.px, 0, BALLM * BALLM * 4);
        if (q < 2) {
            for (int s = -1; s <= 1; s += 2) {
                const float x0 = s > 0 ? 0.17f : -0.58f, x1 = s > 0 ? 0.17f : -0.205f;
                const float w1[8] = { x0, -th, x0 + 0.41f, -th, x0 + 0.41f, th, x0, th }, w2[8] = { x1, -th, x1 + 0.035f, -th, x1 + 0.035f, 0.09f, x1, 0.09f };
                turned(&cv, X, Y, 0, w1, 4, R6, sx, sy, w, a);
                turned(&cv, X, Y, 0, w2, 4, R6, sx, sy, w, a);
            }
            disc6(&cv, X + sx, Y + sy, fmaxf(1.5f, R6 * 0.035f), w, a);
        } else {
            turned(&cv, X, Y, 0, body, 6, R6, sx, sy, w, a);
            for (int k = 0; k < 4; k++) {
                float p[8];
                for (int i = 0; i < 8; i++) {
                    p[i] = wing[k / 2][i] * (i & 1 || k & 1 ? 1.0f : -1.0f);
                }
                turned(&cv, X, Y, 0, p, 4, R6, sx, sy, w, a);
            }
        }
        for (int i = 0; i < BALLM * BALLM; i++) {
            S.over[q / 2][pass][i] = (uint8_t)(S.px[i] & 255);
        }
    }
    const font_t *f = fig_font(least6(0.17f, R6) * 0.9f);
    for (int i = 0; i < 2 * NUMW * NUMH; i++) {
        const int n = i / (NUMW * NUMH), y = i / NUMW % NUMH, x = i % NUMW;
        S.num[n][y * NUMW + x] = (uint8_t)(255.0f * fig_ink(f, n ? "20" : "10", (float)(x - NUMW / 2) * 0.5f, (float)(y - NUMH / 2) * 0.5f));
    }
}

static void lay_plane(const piece_t *cv, const dial_t *c, int which)
{
    const uint32_t col = o(RADIO);
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        const int j = y - c->cy + BALLM / 2;
        if (j < 0 || j >= BALLM) {
            continue;
        }
        uint32_t *row = row_of(cv, y) + c->cx - BALLM / 2 - cv->x0;
        const uint8_t *dark = S.over[which][0] + j * BALLM, *self = S.over[which][1] + j * BALLM;
        for (int i = 0; i < BALLM; i++) {
            if (dark[i] | self[i]) {
                row[i] = blend(dark[i] ? blend(row[i], 0, dark[i]) : row[i], col, self[i] + (self[i] >> 7)) | DRAWN;
            }
        }
    }
}

/* a square's value between its pixels, u and v in 256ths */
static uint32_t between(const uint8_t *t, int w, int32_t u, int32_t v)
{
    const uint8_t *p = t + (v >> 8) * w + (u >> 8);
    const uint32_t fx = (uint32_t)u & 255, fy = (uint32_t)v & 255;
    if (!(p[0] | p[1] | p[w] | p[w + 1])) {
        return 0;
    }
    const uint32_t k = ((p[0] * (256 - fx) + p[1] * fx) * (256 - fy) + (p[w] * (256 - fx) + p[w + 1] * fx) * fy) >> 16;
    return k + (k >> 7);
}

/* the attitude's ball: the sky, the earth, the horizon, the ladder and its numbers, under the glass; over it the bank's
 * mark turning with it, and the plane, fixed, its shadow on the ball */
static void ball(const piece_t *cv, float pitch, float roll)
{
    const dial_t *c = &S.adi;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy, ppd = R6 * 0.045f, rw = R6 * WINDOW6;
    const float cr = cosf(roll * D2R), sr = sinf(roll * D2R), sh = clampf(pitch, -25, 25) * ppd;
    const int32_t icr = (int32_t)(cr * 65536.0f), isr = (int32_t)(sr * 65536.0f), ish = (int32_t)(sh * 65536.0f);
    const uint32_t hi = m(HIGH), glass = m(0xC8E1FFu);
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        const int dy = y - c->cy, j = dy + BALLM / 2;
        if (j < 0 || j >= BALLM) {
            continue;
        }
        uint32_t *row = row_of(cv, y) + c->cx - BALLM / 2 - cv->x0;
        const uint8_t *k = S.ball_k + j * BALLM, *g = S.ball_g + j * BALLM;
        // the ball's own place under a pixel: turned back by the bank, the pitch taken off
        int32_t bx = -(BALLM / 2) * icr - dy * isr, by = -(BALLM / 2) * isr + dy * icr - ish;
        for (int i = 0; i < BALLM; i++, bx += icr, by += isr) {
            if (!k[i]) {
                continue;
            }
            int at = (by >> 13) + BY_N;                // an eighth of a pixel
            at = at < 0 ? 0 : at >= 2 * BY_N ? 2 * BY_N - 1 : at;
            uint32_t col = S.by[at];
            if (S.lat[at][0]) {
                const int in = S.lat[at][1] * 64 - ((bx < 0 ? -bx : bx) >> 8);         // of a pixel's 256
                col = in <= 0 ? col : blend(col, hi, (uint32_t)(S.lat[at][0] * (in > 256 ? 256 : in) >> 8));
            }
            col = blend(col, glass, g[i]);
            row[i] = (k[i] == 255 ? col : blend(row[i], col, k[i])) | DRAWN;
        }
    }
    for (int q = 0; q < 8; q++) {                      // the ladder's numbers turn with it
        static const int AT[4] = { -20, -10, 10, 20 };
        const float px = (q & 1 ? 1.0f : -1.0f) * R6 * 0.45f, py = -(float)AT[q / 2] * ppd + sh;
        const float x0 = px * cr + py * sr, y0 = -px * sr + py * cr;
        if (x0 * x0 + y0 * y0 > (rw + 5) * (rw + 5)) {
            continue;
        }
        const uint8_t *t = S.num[abs(AT[q / 2]) == 20];
        const int xa = (int)floorf(x0) - 8, ya = (int)floorf(y0) - 8, in2 = (int)((rw - 1) * (rw - 1));
        for (int y = ya; y <= ya + 17; y++) {
            uint32_t *row = row_of(cv, c->cy + y);
            for (int x = xa; row && x <= xa + 17; x++) {
                const float dx = (float)x - x0, dy = (float)y - y0;
                const int32_t u = (int32_t)((dx * cr - dy * sr) * 512.0f) + NUMW / 2 * 256, v = (int32_t)((dx * sr + dy * cr) * 512.0f) + NUMH / 2 * 256;
                if (u >= 0 && v >= 0 && u < (NUMW - 1) * 256 && v < (NUMH - 1) * 256 && x * x + y * y < in2) {
                    const uint32_t k = between(t, NUMW, u, v);
                    uint32_t *to = row + c->cx + x - cv->x0;
                    *to = k ? blend(*to, hi, k) | DRAWN : *to;
                }
            }
        }
    }
    const float bp[6] = { 0, 0.775f, -0.05f, 0.68f, 0.05f, 0.68f };
    turned(cv, X, Y, -roll * D2R, bp, 3, R6, 0, 0, o(WIRE), 1);
    lay_plane(cv, c, 0);
}

/* the heading's card turned to it; over it the plane, fixed */
static void card(const piece_t *cv, float head)
{
    const dial_t *c = &S.hdg;
    const float R6 = (float)c->rad;
    const uint32_t hi = m(HIGH);
    const int32_t ch = (int32_t)(cosf(head * D2R) * 512.0f), sh = (int32_t)(sinf(head * D2R) * 512.0f);        // 256 a pixel of its own
    const int n = (int)(R6 * CARD6) + 1, near2 = (int)((R6 * CARD6 * 0.71f - 9) * (R6 * CARD6 * 0.71f - 9));
    for (int q = cv->y0; q < cv->y0 + cv->h; q++) {
        const int y = q - c->cy;
        uint32_t *row = row_of(cv, q) + c->cx - cv->x0;
        for (int x = -n; x <= n; x++) {
            if (x * x + y * y >= n * n || x * x + y * y < near2) {     // nothing is written near the middle
                continue;
            }
            const uint32_t k = between(S.card, CARDM, x * ch - y * sh + CARDM / 2 * 256, x * sh + y * ch + CARDM / 2 * 256);
            if (k) {
                row[x] = blend(row[x], hi, k) | DRAWN;
            }
        }
    }
    lay_plane(cv, c, 1);
}

/* drums in a window, the lowest turning smoothly, the others as it rolls over; stripes: under 10,000 feet the first has them */
static void drums(const piece_t *cv, const win_t *w, float value, int n, int stripes)
{
    float v[3];
    const float all = fmaxf(0, value), low = fmodf(all, 10.0f), roll = fmaxf(0, low - 9.0f);
    v[n - 1] = low;
    int carry = 1;
    float p = 1.0f;
    for (int j = 1; j < n; j++) {
        carry = carry && (int)floorf(all / p) % 10 == 9;
        p *= 10.0f;
        v[n - 1 - j] = (float)((int)floorf(all / p) % 10) + (carry ? roll : 0.0f);
    }
    const font_t *f = fig_font(w->px);
    const float sw = (float)w->w / (float)n, mid = (float)w->y + (float)w->h / 2.0f;
    for (int j = 0; j < n; j++) {
        const float d = floorf(v[j]), fr = v[j] - d, x = (float)w->x + sw * ((float)j + 0.5f);
        if (j == 0 && stripes && v[j] < 1.0f) {
            const int xb = (int)lroundf((float)w->x + sw) - 1;
            for (int y = w->y; y < w->y + w->h; y++) {
                uint32_t *row = row_of(cv, y);
                for (int px = w->x + 1; row && px < xb; px++) {
                    put6(cv, row, px, ((px - w->x + y) & 3) < 2 ? m(0x111111u) : o(0xFFD23Au), 1);
                }
            }
            continue;
        }
        char t[2] = { (char)('0' + (int)d % 10), 0 };
        fig_in(cv, f, t, x, mid - fr * (float)w->h, m(HIGH), 0, w->y, w->y + w->h);
        t[0] = (char)('0' + ((int)d + 1) % 10);
        fig_in(cv, f, t, x, mid + (1.0f - fr) * (float)w->h, m(HIGH), 0, w->y, w->y + w->h);
    }
    for (int y = 0; y < w->h; y++) {                   // the drums are round: darker at the top and the foot
        const float t = (float)y / (float)(w->h - 1);
        fill6(cv, w->x, w->y + y, w->w, 1, 0, t < 0.3f ? 0.7f * (1.0f - t / 0.3f) : t > 0.7f ? 0.6f * (t - 0.7f) / 0.3f : 0.0f);
    }
}

/* --- what the needles show --- */

/* the standard atmosphere: a speed through the air turned into what a crew's own instruments show */
static float pressure_at(float ft)
{
    return ft <= 36089.24f ? 1013.25f * powf(1.0f - 6.8755856e-6f * ft, 5.2558797f) : 226.3206f * expf(-4.80634e-5f * (ft - 36089.24f));
}

static void six_air(float kt, float ft, float *ias, float *mach)
{
    *mach = kt / (A0 * sqrtf((ft <= 36089.24f ? 288.15f - 0.0019812f * ft : 216.65f) / 288.15f));
    const float qc = pressure_at(ft) * (powf(1.0f + 0.2f * *mach * *mach, 3.5f) - 1.0f);
    *ias = A0 * sqrtf(5.0f * (powf(qc / 1013.25f + 1.0f, 2.0f / 7.0f) - 1.0f));
}

void six_said(side_gauges_t *g)
{
    float ias, mach;
    six_air(g->kt, g->alt, &ias, &mach);
    if (g->ias > 0 && g->mach <= 0) {
        const float qc = 1013.25f * (powf(1.0f + 0.2f * (g->ias / A0) * (g->ias / A0), 3.5f) - 1.0f);
        g->mach = sqrtf(5.0f * (powf(qc / pressure_at(g->alt) + 1.0f, 2.0f / 7.0f) - 1.0f));
    } else if (g->ias <= 0 && g->mach > 0) {
        const float qc = pressure_at(g->alt) * (powf(1.0f + 0.2f * g->mach * g->mach, 3.5f) - 1.0f);
        g->ias = A0 * sqrtf(5.0f * (powf(qc / 1013.25f + 1.0f, 2.0f / 7.0f) - 1.0f));
    } else if (g->ias <= 0) {
        g->ias = ias;
        g->mach = mach;
    }
}

static int s_lamps = -1;
int six_lamps(void) { return s_lamps; }

static float ease6(float v, float aim, float tau, float dt) { return v + (aim - v) * (1.0f - expf(-dt / tau)); }

/* the needles a part of their way, each instrument at its own pace, and those that moved drawn over the still part, a
 * dial to the glass at once. all: every one of them and the still part round them, into the piece the page has begun */
void six_move(const side_env_t *e, const side_gauges_t *g, float dt, int all)
{
    const float is = g->have ? 1.0f : 0.0f;
    float ias, mach;
    six_air(g->kt * is, g->alt * is, &ias, &mach);
    if (g->have && g->ias > 0) {                       // it said it itself
        ias = g->ias;
        mach = g->mach;
    }
    if (strcmp(S.flight, g->flight) || fabsf(g->alt * is - S.alt_ft) > 1500.0f) {
        strcpy(S.flight, g->flight);
        S.alt_ft = g->alt * is;
        S.head = g->head * is;
    }
    S.ias = ease6(S.ias, ias, 0.3f, dt);
    S.mach = ease6(S.mach, mach, 0.3f, dt);
    S.alt_ft = ease6(S.alt_ft, g->alt * is, 0.45f, dt);
    S.vs = ease6(S.vs, g->vs * is, 0.8f, dt);
    S.pitch = ease6(S.pitch, g->pitch * is, 0.6f, dt);
    S.roll = ease6(S.roll, g->roll * is, 0.8f, dt);
    S.head = fmodf(S.head + remainderf(g->head * is - S.head, 360.0f) * (1.0f - expf(-dt / 0.3f)) + 360.0f, 360.0f);

    if (!all) {
        part_on(MID_Y, MID_H);
    } else {
        s_lamps = S.lit;
        for (int y = SIX_Y; y < SIX_Y + SIX_H; y++) {
            memcpy(part_glass(y) + SIX_X - SIDE_X, S.kept + (y - SIX_Y) * SIX_W, SIX_W * 2);
        }
    }
    const dial_t *const D[5] = { &S.asi, &S.adi, &S.alt, &S.hdg, &S.vsi };
    const float want[5][2] = {
        { speed_angle(S.ias) / D2R, S.mach * 100.0f }, { S.pitch, S.roll }, { S.alt_ft * 0.36f, 0 }, { S.head, 0 }, { rate_angle(S.vs) / D2R, 0 },
    };
    static const float LEAST[5][2] = { { 0.7f, 0.05f }, { 0.12f, 0.25f }, { 0.7f, 1 }, { 0.3f, 1 }, { 0.7f, 1 } };      // a move that can be seen
    for (int d = 0; d < 5; d++) {
        if (!all && fabsf(want[d][0] - S.drawn[d][0]) < LEAST[d][0] && fabsf(want[d][1] - S.drawn[d][1]) < LEAST[d][1]) {
            continue;
        }
        const dial_t *c = D[d];
        const win_t mw = mach_window(), aw = alt_window();
        const float deg = want[d][0], tip = d == 2 ? 0.92f : 0.9f;
        int box[4] = { c->cx - c->rad, c->cy - c->rad, c->cx + c->rad + 1, c->cy + c->rad + 1 }, at[4];
        if (d == 1 || d == 3) {                        // the ball and the bank's mark; the card
            const int n = (int)((float)c->rad * (d == 1 ? 0.78f : CARD6)) + 2;
            box[0] = c->cx - n;
            box[1] = c->cy - n;
            box[2] = c->cx + n + 1;
            box[3] = c->cy + n + 1;
        }
        memcpy(at, box, sizeof at);
        if (d != 1 && d != 3) {                                         // a needle: the box it lies in, its shadow and its hub too
            const float s = sinf(deg * D2R) * (float)c->rad, k = -cosf(deg * D2R) * (float)c->rad;
            at[0] = c->cx + (int)floorf(fminf(s * tip, -s * 0.25f)) - 4;
            at[1] = c->cy + (int)floorf(fminf(k * tip, -k * 0.25f)) - 4;
            at[2] = c->cx + (int)ceilf(fmaxf(s * tip, -s * 0.25f)) + 6;
            at[3] = c->cy + (int)ceilf(fmaxf(k * tip, -k * 0.25f)) + 6;
        }
        if (!all && d != 1 && d != 3) {                // where it was, and where it is now
            const win_t *w = d == 0 ? &mw : d == 2 ? &aw : NULL;
            for (int k = 0; k < 4; k++) {
                const int edge = !w ? at[k] : k == 0 ? w->x : k == 1 ? w->y : k == 2 ? w->x + w->w : w->y + w->h;     // the drums turn too
                int v = S.box[d][k];
                v = k < 2 ? (at[k] < v ? at[k] : v) : (at[k] > v ? at[k] : v);
                v = k < 2 ? (edge < v ? edge : v) : (edge > v ? edge : v);
                box[k] = k < 2 ? (v > box[k] ? v : box[k]) : (v < box[k] ? v : box[k]);
            }
        }
        memcpy(S.box[d], at, sizeof at);
        memcpy(S.drawn[d], want[d], sizeof S.drawn[d]);
        for (int y0 = box[1]; y0 < box[3]; ) {         // a band at a time, as the side's cells lie
            const int y1 = (y0 / BAND + 1) * BAND < box[3] ? (y0 / BAND + 1) * BAND : box[3];
            const piece_t cv = { box[0], y0, box[2] - box[0], y1 - y0 };
            for (int y = y0; y < y1; y++) {
                uint32_t *row = row_of(&cv, y);
                const uint16_t *kept = S.kept + (y - SIX_Y) * SIX_W + cv.x0 - SIX_X;
                for (int x = 0; x < cv.w; x++) {
                    row[x] = wide888(kept[x]);
                }
            }
            if (d == 0) {
                drums(&cv, &mw, clampf(S.mach * 100.0f, 0, 99), 2, 0);
            } else if (d == 1) {
                ball(&cv, S.pitch, S.roll);
            } else if (d == 2) {
                drums(&cv, &aw, fmaxf(0, S.alt_ft) / 100.0f, 3, 1);
            } else if (d == 3) {
                card(&cv, S.head);
            }
            if (d != 1 && d != 3) {
                pointer(&cv, c, deg * D2R, tip);
            }
            for (int y = y0; y < y1; y++) {            // what was not drawn over stays as it was, to the pixel
                const uint32_t *row = row_of(&cv, y);
                const uint16_t *kept = S.kept + (y - SIX_Y) * SIX_W + cv.x0 - SIX_X;
                uint16_t *to = part_glass(y) + cv.x0 - SIDE_X;
                for (int x = 0; x < cv.w; x++) {
                    to[x] = row[x] & DRAWN ? glass565(row[x], cv.x0 + x, y) : kept[x];
                }
            }
            y0 = y1;
        }
        if (!all) {                                    // the dial whole
            for (int y = box[1]; y < box[3]; y++) {
                glass_row(e, y, box[0], box[2] - box[0], part_glass(y) + box[0] - SIDE_X);
            }
            glass_done(e, box[1], box[3]);
        }
    }
}
#endif
