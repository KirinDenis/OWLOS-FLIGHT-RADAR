/* light: drawing in one number a pixel. see light.h. cut from OWLOS Flight Radar's core/tube_side.c */
#include "light.h"
#include <math.h>
#include <string.h>

static int cover(float v)
{
    return v <= 0 ? 0 : v >= 1 ? 255 : (int)(v * 255.0f);
}

void light_fill(light_t *lt, int ink)
{
    for (int i = 0; i < lt->w * lt->h; i++) {
        lt->l[i] = (uint16_t)ink;
    }
}

void light_bar(light_t *lt, int x, int y, int w, int h, int ink)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            light_put(lt, x + i, y + j, ink, 255);
        }
    }
}

/* the rows and columns of a box that are in the piece: a shape is walked only there */
static int clip(const light_t *lt, int *xa, int *xb, int *ya, int *yb)
{
    if (*xa < lt->x0) {
        *xa = lt->x0;
    }
    if (*ya < lt->y0) {
        *ya = lt->y0;
    }
    if (*xb > lt->x0 + lt->w - 1) {
        *xb = lt->x0 + lt->w - 1;
    }
    if (*yb > lt->y0 + lt->h - 1) {
        *yb = lt->y0 + lt->h - 1;
    }
    return *xa <= *xb && *ya <= *yb;
}

void light_line(light_t *lt, float x0, float y0, float x1, float y1, float w, int ink)
{
    const float dx = x1 - x0, dy = y1 - y0, n2 = dx * dx + dy * dy, h = w / 2 + 0.5f;
    int xa = (int)floorf(fminf(x0, x1) - h), xb = (int)ceilf(fmaxf(x0, x1) + h);
    int ya = (int)floorf(fminf(y0, y1) - h), yb = (int)ceilf(fmaxf(y0, y1) + h);
    if (!clip(lt, &xa, &xb, &ya, &yb)) {
        return;
    }
    for (int y = ya; y <= yb; y++) {
        for (int x = xa; x <= xb; x++) {
            const float px = (float)x - x0, py = (float)y - y0;
            float t = n2 > 0 ? (px * dx + py * dy) / n2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
            if (d2 < h * h) {
                light_put(lt, x, y, ink, cover(h - sqrtf(d2)));
            }
        }
    }
}

void light_ring(light_t *lt, float cx, float cy, float r, float w, int ink)
{
    const int n = (int)ceilf(r + w);
    int xa = (int)cx - n, xb = (int)cx + n, ya = (int)cy - n, yb = (int)cy + n;
    if (!clip(lt, &xa, &xb, &ya, &yb)) {
        return;
    }
    for (int y = ya; y <= yb; y++) {
        for (int x = xa; x <= xb; x++) {
            const float dx = (float)x - cx, dy = (float)y - cy, c = w / 2 + 0.5f - fabsf(sqrtf(dx * dx + dy * dy) - r);
            if (c > 0) {
                light_put(lt, x, y, ink, cover(c));
            }
        }
    }
}

void light_disc(light_t *lt, float cx, float cy, float r, int ink)
{
    const int n = (int)ceilf(r + 1);
    int xa = (int)cx - n, xb = (int)cx + n, ya = (int)cy - n, yb = (int)cy + n;
    if (!clip(lt, &xa, &xb, &ya, &yb)) {
        return;
    }
    for (int y = ya; y <= yb; y++) {
        for (int x = xa; x <= xb; x++) {
            const float dx = (float)x - cx, dy = (float)y - cy, d2 = dx * dx + dy * dy;
            if (d2 < (r + 0.5f) * (r + 0.5f)) {
                light_put(lt, x, y, ink, cover(r + 0.5f - sqrtf(d2)));
            }
        }
    }
}

void light_key(light_t *lt, int x, int y, int w, int h, int on)
{
    const float r = 6.0f;                              /* the corners: the radar's 7 on its 7", a little less here */
    for (int j = 0; j < h; j++) {
        int v = on ? LIT + 40 - 80 * j / h : FACE + 26 - 52 * j / h;   /* lit from above */
        v += j < 1 ? (on ? 200 : 130) : j >= h - 1 ? -40 : 0;          /* the top edge catches it, the foot is in shade */
        for (int i = 0; i < w; i++) {
            float cov = 1.0f;
            const float cx = i < r ? r - (float)i - 0.5f : i >= w - r ? (float)i + 0.5f - ((float)w - r) : 0;
            const float cy = j < r ? r - (float)j - 0.5f : j >= h - r ? (float)j + 0.5f - ((float)h - r) : 0;
            if (cx > 0 && cy > 0) {
                cov = r + 0.5f - sqrtf(cx * cx + cy * cy);
                cov = cov < 0 ? 0 : cov > 1 ? 1 : cov;
            }
            light_put(lt, x + i, y + j, v < 0 ? 0 : v, (int)(cov * 255.0f));
        }
    }
}

static const glyph_t *glyph(const font_t *f, char c)
{
    int lo = 0, hi = f->count - 1;                    /* sorted by code point */
    while (lo <= hi) {
        const int m = (lo + hi) / 2;
        if (f->glyphs[m].cp == (uint8_t)c) {
            return &f->glyphs[m];
        }
        if (f->glyphs[m].cp < (uint8_t)c) {
            lo = m + 1;
        } else {
            hi = m - 1;
        }
    }
    return NULL;
}

void light_text(light_t *lt, int x, int y, const char *t, const font_t *f, int ink)
{
    const int adv = f->glyphs[1].adv;                  /* each letter as wide */
    if (y + f->line_h < lt->y0 || y - f->line_h >= lt->y0 + lt->h) {
        return;                                        /* not in this piece */
    }
    for (; *t; t++, x += adv) {
        const glyph_t *g = glyph(f, *t);
        if (!g) {
            continue;
        }
        const uint8_t *b = f->bitmap + g->off;
        for (int r = 0; r < g->h; r++, b += (g->w + 1) / 2) {
            for (int c = 0; c < g->w; c++) {
                const int v = ((c & 1) ? b[c >> 1] & 15 : b[c >> 1] >> 4) * 17;
                if (v) {
                    light_put(lt, x + g->xo + c, y - f->ascent + g->yo + r, ink, v);
                }
            }
        }
    }
}

int light_wide(const char *t, const font_t *f)
{
    return (int)strlen(t) * f->glyphs[1].adv;
}

void light_text_r(light_t *lt, int x, int y, const char *t, const font_t *f, int ink)
{
    light_text(lt, x - light_wide(t, f), y, t, f, ink);
}

void light_text_c(light_t *lt, int x, int y, const char *t, const font_t *f, int ink)
{
    light_text(lt, x - light_wide(t, f) / 2, y, t, f, ink);
}
