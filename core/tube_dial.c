/* what the radar's instruments are made of, see tube_dial.h. the shapes, the colours and the scales are the site's gauges' */
#include "tube_dial.h"
#if RADAR_TUBE
#include "tube_ink.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BAND  8                        // what moves is drawn so many rows at a time: all of it stays in the cache, and a cell of the side is as high

CORE_BIG struct dial6 dial6;

void fill6(const piece_t *cv, int x, int y, int w, int h, uint32_t c, float k)
{
    for (int j = y; j < y + h; j++) {
        uint32_t *row = row_of(cv, j);
        for (int i = x; row && i < x + w; i++) {
            put6(cv, row, i, c, k);
        }
    }
}

/* a convex shape: a pixel's part of it is how far it is inside the nearest edge */
void poly6(const piece_t *cv, const float *p, int n, uint32_t c, float k)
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

void line6(const piece_t *cv, float x0, float y0, float x1, float y1, float w, uint32_t c, float k)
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
void ring6(const piece_t *cv, float cx, float cy, float ri, float ro, const grad_t *g, uint32_t one, float k1)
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

void disc6(const piece_t *cv, float x, float y, float r, uint32_t c, float k) { ring6(cv, x, y, 0, r, NULL, c, k); }
void loop6(const piece_t *cv, float x, float y, float r, float w, uint32_t c, float k) { ring6(cv, x, y, r - w / 2, r + w / 2, NULL, c, k); }

/* the glass over a dial: a soft light from the top left, how much of it at a pixel */
float glare6(const dial_t *c, float x, float y)
{
    const float R6 = (float)c->rad, gx = (float)c->cx - R6 * 0.45f, gy = (float)c->cy - R6 * 0.55f;
    const float t = sqrtf((x - gx) * (x - gx) + (y - gy) * (y - gy)) / (R6 * 1.1f);
    return t < 0.5f ? 0.13f - 0.2f * t : t < 1.0f ? 0.06f * (1.0f - t) : 0.0f;
}

/* --- the instruments' own small figures --- */

const font_t *fig6_font(float px) { return px >= 9.0f ? &FONT_FIG : &FONT_FIG_S; }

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

int fig6_w(const font_t *f, const char *s)
{
    int w = 0;
    for (; *s; s++) {
        const glyph_t *g = glyph_of(f, *s);
        w += g ? g->adv : 0;
    }
    return w;
}

/* a figure, its ink's middle at y; ya..yb: the rows it may show in */
void fig6_in(const piece_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c, int left, int ya, int yb)
{
    int px = (int)lroundf(left ? x : x - (float)fig6_w(f, s) / 2.0f);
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

void fig6(const piece_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c) { fig6_in(cv, f, s, x, y, c, 0, -999, 999); }

/* how much ink a figure has at (u, v) from its middle, each letter read between its pixels */
float fig6_ink(const font_t *f, const char *s, float u, float v)
{
    float gx = u + (float)fig6_w(f, s) * 0.5f - 0.5f, sum = 0;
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

void tick6(const piece_t *cv, const dial_t *c, float a, float r0, float r1, float w, uint32_t col)
{
    const float s = sinf(a), k = cosf(a);
    line6(cv, (float)c->cx + s * r0, (float)c->cy - k * r0, (float)c->cx + s * r1, (float)c->cy - k * r1, w, col, 1);
}

/* --- what moves --- */

void turned6(const piece_t *cv, float cx, float cy, float a, const float *q, int n, float k, float ox, float oy, uint32_t col, float al)
{
    float p[12];                                       // q in radii
    const float c = cosf(a), s = sinf(a);
    for (int i = 0; i < n; i++) {
        p[2 * i] = cx + (q[2 * i] * c - q[2 * i + 1] * s) * k + ox;
        p[2 * i + 1] = cy + (q[2 * i] * s + q[2 * i + 1] * c) * k + oy;
    }
    poly6(cv, p, n, col, al);
}

void pointer6(const piece_t *cv, const dial_t *c, float a, float tip)
{
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    const float tail[8] = { -0.045f, 0, 0.045f, 0, 0.045f, 0.24f, -0.045f, 0.24f };
    const float blade[10] = { -0.04f, 0, -0.025f, -tip * 0.75f, 0, -tip, 0.025f, -tip * 0.75f, 0.04f, 0 };
    turned6(cv, X, Y, a, tail, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);        // its shadow on the face
    turned6(cv, X, Y, a, blade, 5, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);
    turned6(cv, X, Y, a, tail, 4, R6, 0, 0, m(0x1B2C48u), 1);
    turned6(cv, X, Y, a, blade, 5, R6, 0, 0, m(HIGH), 1);
    const float hr = fmaxf(2.0f, R6 * 0.08f);          // the hub
    disc6(cv, X, Y, hr, m(0x0B1424u), 1);
    loop6(cv, X, Y, hr, 1.0f, m(0x4A5F80u), 1);
}

/* --- the still part --- */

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

void screws6(const piece_t *cv, const dial_t *c)
{
    const float k = (float)CELL * 0.425f, r = fmaxf(1.6f, (float)CELL * 0.026f);
    for (int j = 0; j < 4; j++) {
        screw(cv, (float)c->cx + (j & 1 ? k : -k), (float)c->cy + (j & 2 ? k : -k), r);
    }
}

/* an instrument's place: the bezel's shadow on the plate, a screw in each corner, the bezel, and the face inside */
void case6(const piece_t *cv, const dial_t *c)
{
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy, sx = X + 0.02f * CELL, sy = Y + 0.03f * CELL;
    const grad_t sh = { 1, sx, sy, R6 * 1.02f, sx, sy, R6 * 1.24f, 2, { 0, 1 }, { 0, 0 }, { 0.6f, 0 } };
    ring6(cv, sx, sy, 0, R6 * 1.24f, &sh, 0, 1);
    screws6(cv, c);
    const grad_t rim = { 0, X - R6, Y - R6, 0, X + R6, Y + R6, 0, 3, { 0, 0.5f, 1 }, { m(0x4A5F80u), m(0x17233Au), m(0x0A1222u) }, { 1, 1, 1 } };
    ring6(cv, X, Y, 0, R6 * 1.11f, &rim, 0, 1);
    loop6(cv, X, Y, R6 * 1.11f, 1.0f, m(0x5CA8D8u), 0.35f);
    const grad_t in = { 1, X - 0.3f * R6, Y - 0.35f * R6, 0.05f * R6, X, Y, 1.05f * R6, 2, { 0, 1 }, { m(0x11233Fu), m(0x050B19u) }, { 1, 1 } };
    ring6(cv, X, Y, 0, R6, &in, 0, 1);
    const grad_t bevel = { 0, X - R6, Y - R6, 0, X + R6, Y + R6, 0, 2, { 0, 1 }, { m(0x04070Eu), m(0x3F5576u) }, { 1, 1 } };
    const float bw = fmaxf(1.0f, R6 * 0.035f);
    ring6(cv, X, Y, R6 * 1.018f - bw * 0.5f, R6 * 1.018f + bw * 0.5f, &bevel, 0, 1);
}

win_t drum6(const dial_t *c, int n, float mx, float my)   // n drums, their middle at (mx, my) radii out
{
    const float R6 = (float)c->rad, px = least6(0.24f, R6);
    const int h = (int)lroundf(px + 3.0f), w = (int)lroundf((float)n * (px * 0.58f + 2.0f));
    return (win_t){ (int)lroundf((float)c->cx + mx * R6 - (float)w / 2.0f), (int)lroundf((float)c->cy + my * R6 - (float)h / 2.0f), w, h, px };
}

void cut6(const piece_t *cv, const win_t *w)              // dark, its lower edge lit, its upper in shade
{
    fill6(cv, w->x - 1, w->y - 1, w->w + 2, w->h + 2, m(0x101B2Cu), 1);
    fill6(cv, w->x - 1, w->y + w->h, w->w + 2, 1, m(0x4A6286u), 1);
    fill6(cv, w->x + w->w, w->y - 1, 1, w->h + 2, m(0x2A3A55u), 1);
    fill6(cv, w->x, w->y, w->w, w->h, m(0x01040Cu), 1);
}

/* the lights: the two master ones across the top, the six in two columns */
void lamps6(const piece_t *cv, const dial_t *c, const lamp6_t *lamp, int lit, const char *name)
{
    const float cell = CELL, x0 = (float)c->cx - cell / 2.0f, y0 = (float)c->cy - cell / 2.0f;
    screws6(cv, c);
    for (int i = 0; i < LAMPS6; i++) {
        const int on = lit >> i & 1, j = i - 2;
        const float fx = 0.035f + (float)(i & 1) * 0.475f, fy = i < 2 ? 0.12f : 0.31f + (float)(j / 2) * 0.185f, fh = i < 2 ? 0.15f : 0.155f;
        const int x = (int)lroundf(x0 + fx * cell), y = (int)lroundf(y0 + fy * cell), w = (int)lroundf(0.455f * cell), h = (int)lroundf(fh * cell);
        const uint32_t ink = o(lamp[i].c), edge = on ? ink : m(0x25344Fu);
        for (int k = 0; k < h; k++) {
            fill6(cv, x, y + k, w, 1, mixc(m(0x0D1320u), m(0x03060Cu), (float)k / (float)(h - 1)), 1);
        }
        if (on) {
            fill6(cv, x, y, w, h, ink, 0.28f);
        }
        fill6(cv, x, y, w, 1, edge, 1);
        fill6(cv, x, y + h - 1, w, 1, edge, 1);
        fill6(cv, x, y, 1, h, edge, 1);
        fill6(cv, x + w - 1, y, 1, h, edge, 1);
        const font_t *f = !lamp[i].small && fig6_w(&FONT_FIG, lamp[i].say) <= w - 2 ? &FONT_FIG : &FONT_FIG_S;
        fig6(cv, f, lamp[i].say, (float)x + (float)w / 2, (float)y + (float)h / 2, on ? mixc(ink, m(0xFFFFFFu), 0.45f) : m(0x4D5D78u));
    }
    fig6(cv, &FONT_FIG_S, name, (float)c->cx, (float)c->cy + cell * 0.43f, m(DIMF));
}

void card6_face(const piece_t *cv, const dial_t *c)
{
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

/* what is written on the card, drawn once: a tick every 10, longer every 30, the figures, their tops to its edge */
static void card_once(float R6)
{
    const float cr = R6 * CARD6;
    for (int j = 0; j < CARDM; j++) {
        for (int i = 0; i < CARDM; i++) {
            const float x = ((float)i - CARDM / 2) * 0.5f, y = ((float)j - CARDM / 2) * 0.5f, r = sqrtf(x * x + y * y);
            if (r > cr || r < cr * 0.8f) {
                continue;
            }
            const float a = atan2f(x, -y) / D2R, k = roundf(a / 10.0f);
            const int lg = abs((int)k) % 3 == 0;
            const float off = fabsf(r * sinf((a - k * 10.0f) * D2R));
            dial6.card[j * CARDM + i] = (uint8_t)(255.0f * cover((lg ? 1.15f : 1.0f) / 2 + 0.5f - off) * cover(r - cr * (lg ? 0.85f : 0.91f) + 0.5f) * cover(cr * 0.98f - r + 0.5f));
        }
    }
    for (int d = 0; d < 360; d += 30) {
        const float a = (float)d * D2R, cs = cosf(a), sn = sinf(a), cx = sn * cr * 0.71f, cy = -cs * cr * 0.71f;
        const font_t *f = fig6_font(least6(d % 90 ? 0.18f : 0.2f, R6));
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
                const int v = (int)(fig6_ink(f, t, dx * cs + dy * sn, -dx * sn + dy * cs) * 255.0f);
                if (px >= 0 && py >= 0 && px < CARDM && py < CARDM && v > dial6.card[py * CARDM + px]) {
                    dial6.card[py * CARDM + px] = (uint8_t)v;
                }
            }
        }
    }
}

dial_t dial6_at(int k)
{
    return (dial_t){ SIX_X + (int)lroundf((PAD6 + (float)(k % 3) + 0.5f) * CELL), SIX_Y + (int)lroundf((PAD6 + (float)(k / 3) + 0.5f) * CELL),
                     (int)lroundf(CELL * 0.42f) };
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

_Static_assert(SIDE_SIX_ROOM == SIX_W * (SIX_H * 2 + ROWS6 * 4), "the room it is given");
void six_room(void *room)
{
    dial6.kept = room;
    dial6.px = room ? (uint32_t *)((uint8_t *)room + SIX_W * SIX_H * 2) : NULL;
    dial6.whose = NULL;                                // nothing of the still part is there
}

int still6(const side_env_t *e, const six_t *s, int lit, int rows)
{
    if (!dial6.px) {
        return 0;
    }
    if (!dial6.ready) {
        dial6.ready = 1;
        card_once((float)dial6_at(0).rad);
    }
    const uint16_t mark = e->col[0][700];
    const int look = dial6.whose != s || dial6.hue != e->hue || dial6.mark != mark || dial6.k != (uint32_t)e->k;
    if (look || dial6.lit != lit) {
        dial6.whose = s;
        dial6.hue = e->hue;
        dial6.mark = mark;
        dial6.k = (uint32_t)e->k;
        dial6.lit = lit;
        dial6.rows = 0;
        dial6.own = e->hue != NULL;
        for (int k = 0; k < 256; k++) {
            dial6.ramp[k] = lamp_colour(e, k * 4 + 2);
        }
        if (s->looks) {
            s->looks();
        }
    }
    for (int end = dial6.rows + rows; dial6.rows < SIX_H && dial6.rows < end; dial6.rows += ROWS6) {
        const piece_t cv = { SIX_X, SIX_Y + dial6.rows, SIX_W, SIX_H - dial6.rows < ROWS6 ? SIX_H - dial6.rows : ROWS6 };
        const uint32_t ground = m((uint32_t)(SIDE_GROUND / 4) * 0x010101u);
        for (int i = 0; i < cv.w * cv.h; i++) {
            dial6.px[i] = ground;
        }
        plate(&cv);
        for (int k = 0; k < 6 && s->glass[k]; k++) {
            if (cv.y0 < s->glass[k]->cy + CELL * 2 / 3 && cv.y0 + cv.h > s->glass[k]->cy - CELL * 2 / 3) {
                case6(&cv, s->glass[k]);
            }
        }
        s->draw(&cv);
        for (int y = cv.y0; y < cv.y0 + cv.h; y++) {
            uint32_t *row = row_of(&cv, y);
            uint16_t *to = dial6.kept + (y - SIX_Y) * SIX_W;
            for (int x = 0; x < SIX_W; x++) {
                for (int k = 0; k < 6 && s->glass[k]; k++) {           // the glass over each
                    const dial_t *c = s->glass[k];
                    const int dx = x + SIX_X - c->cx, dy = y - c->cy;
                    if (dx * dx + dy * dy <= c->rad * c->rad) {
                        row[x] = blend(row[x], m(0xC8E1FFu), (uint32_t)(glare6(c, (float)(x + SIX_X), (float)y) * 256.0f));
                    }
                }
                to[x] = glass565(row[x], x + SIX_X, y);
            }
        }
    }
    return dial6.rows >= SIX_H;
}

void still6_lay(void)
{
    for (int y = SIX_Y; y < SIX_Y + SIX_H; y++) {
        memcpy(part_glass(y) + SIX_X - SIDE_X, dial6.kept + (y - SIX_Y) * SIX_W, SIX_W * 2);
    }
}

void paint6(const side_env_t *e, const int box[4], void (*draw)(int d, const piece_t *cv), int d, int all)
{
    for (int y0 = box[1]; y0 < box[3]; ) {             // a band at a time, as the side's cells lie
        const int y1 = (y0 / BAND + 1) * BAND < box[3] ? (y0 / BAND + 1) * BAND : box[3];
        const piece_t cv = { box[0], y0, box[2] - box[0], y1 - y0 };
        for (int y = y0; y < y1; y++) {
            uint32_t *row = row_of(&cv, y);
            const uint16_t *kept = dial6.kept + (y - SIX_Y) * SIX_W + cv.x0 - SIX_X;
            for (int x = 0; x < cv.w; x++) {
                row[x] = wide888(kept[x]);
            }
        }
        draw(d, &cv);
        for (int y = y0; y < y1; y++) {                // what was not drawn over stays as it was, to the pixel
            const uint32_t *row = row_of(&cv, y);
            const uint16_t *kept = dial6.kept + (y - SIX_Y) * SIX_W + cv.x0 - SIX_X;
            uint16_t *to = part_glass(y) + cv.x0 - SIDE_X;
            for (int x = 0; x < cv.w; x++) {
                to[x] = row[x] & DRAWN ? glass565(row[x], cv.x0 + x, y) : kept[x];
            }
        }
        y0 = y1;
    }
    if (!all) {                                        // the dial whole
        for (int y = box[1]; y < box[3]; y++) {
            glass_row(e, y, box[0], box[2] - box[0], part_glass(y) + box[0] - SIDE_X);
        }
        glass_done(e, box[1], box[3]);
    }
}

/* --- what moves --- */

/* a square's value between its pixels, u and v in 256ths */
uint32_t between6(const uint8_t *t, int w, int32_t u, int32_t v)
{
    const uint8_t *p = t + (v >> 8) * w + (u >> 8);
    const uint32_t fx = (uint32_t)u & 255, fy = (uint32_t)v & 255;
    if (!(p[0] | p[1] | p[w] | p[w + 1])) {
        return 0;
    }
    const uint32_t k = ((p[0] * (256 - fx) + p[1] * fx) * (256 - fy) + (p[w] * (256 - fx) + p[w + 1] * fx) * fy) >> 16;
    return k + (k >> 7);
}

/* the card turned to a heading; what lies over it is the caller's */
void card6(const piece_t *cv, const dial_t *c, float head)
{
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
            const uint32_t k = between6(dial6.card, CARDM, x * ch - y * sh + CARDM / 2 * 256, x * sh + y * ch + CARDM / 2 * 256);
            if (k) {
                row[x] = blend(row[x], hi, k) | DRAWN;
            }
        }
    }
}

/* drums in a window, the lowest turning smoothly, the others as it rolls over; stripes: under 10,000 feet the first has them */
void drums6(const piece_t *cv, const win_t *w, float value, int n, int stripes)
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
    const font_t *f = fig6_font(w->px);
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
        fig6_in(cv, f, t, x, mid - fr * (float)w->h, m(HIGH), 0, w->y, w->y + w->h);
        t[0] = (char)('0' + ((int)d + 1) % 10);
        fig6_in(cv, f, t, x, mid + (1.0f - fr) * (float)w->h, m(HIGH), 0, w->y, w->y + w->h);
    }
    for (int y = 0; y < w->h; y++) {                   // the drums are round: darker at the top and the foot
        const float t = (float)y / (float)(w->h - 1);
        fill6(cv, w->x, w->y + y, w->w, 1, 0, t < 0.3f ? 0.7f * (1.0f - t / 0.3f) : t > 0.7f ? 0.6f * (t - 0.7f) / 0.3f : 0.0f);
    }
}
#endif
