/* the big face's pages (0.19, config.h RADAR_BIG): what they draw with, in the glass's own pixels. the mocks'
 * (radar-big-mock) units, their words and their marks: the desk (ui_bigdesk.c) and the radar (ui_bigradar.c) share
 * them, so the two look one, and the radar's instruments (ui_bigsix.c) with them. each its own copy of what it uses:
 * static inline, only the big face's files include this */
#ifndef UI_BIG_H
#define UI_BIG_H
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui_int.h"
#include "font.h"

#if RADAR_BIG

#define BW GFX_PW
#define BH GFX_PH
#define BS ((float)GFX_PH / 480.0f)                     /* the 7"'s 1, the 7B's 1.25 */

static inline int uu(float n) { return (int)lroundf(n * BS); }
static inline float lw(float n)                               /* a line's width: half pixels, one at least */
{
    const float w = roundf(n * BS * 2.0f) / 2.0f;
    return w < 1.0f ? 1.0f : w;
}
static inline int imx(int a, int b) { return a > b ? a : b; }
static inline int imn(int a, int b) { return a < b ? a : b; }
static inline float smooth(float a, float b, float x)
{
    const float t = clampf((x - a) / (b - a), 0, 1);
    return t * t * (3.0f - 2.0f * t);
}
static inline int al(float a) { return (int)(clampf(a, 0, 1) * 255.0f + 0.5f); }   /* an alpha of 0..1 as the calls take it */
/* SET's SWEEP on the big face (0.19): the beam's light, 0 as up to 0.18 (its SOFT), 1 MEDIUM, 2 CLASSIC. ovl.c's beam
 * (ui_top_t.bright) and the sweeps drawn here alike */
static inline int sweep_bright(int sweep) { return sweep == SWEEP_CLASSIC ? 2 : sweep == SWEEP_MEDIUM ? 1 : 0; }
/* CLASSIC: a plane glows as the beam passes it and fades as a radar's screen did, gone three quarters round, dark till
 * the beam comes again. since: the degrees the beam has gone on past it. 1 as it passes, 0 from 270 on */
static inline float sweep_glow(int sweep, float since)
{
    if (sweep != SWEEP_CLASSIC) return 1.0f;
    const float t = 1.0f - since / 270.0f;
    return t <= 0.0f ? 0.0f : t * sqrtf(t);
}

static inline int chn(uint32_t c, int s) { return (int)((c >> s) & 255u); }
/* a colour between a and b, t of the way: what colours are worked out with, the top byte left 0 */
static inline uint32_t mixc(uint32_t a, uint32_t b, float t)
{
    const int k = (int)(clampf(t, 0, 1) * 256.0f);
    const int r = (chn(a, 16) * (256 - k) + chn(b, 16) * k) >> 8, g = (chn(a, 8) * (256 - k) + chn(b, 8) * k) >> 8,
              bl = (chn(a, 0) * (256 - k) + chn(b, 0) * k) >> 8;
    return RGB(r, g, bl);
}
/* the night's light added: c, and as much more of to over the ground bg as k says (the site's lit roads) */
static inline uint32_t lit(uint32_t c, uint32_t to, uint32_t bg, float k)
{
    int v[3];
    for (int j = 0; j < 3; j++) {
        const int s = 16 - 8 * j;
        const int x = (int)lroundf((float)chn(c, s) + (float)(chn(to, s) - chn(bg, s)) * k);
        v[j] = x < 0 ? 0 : x > 255 ? 255 : x;
    }
    return RGB(v[0], v[1], v[2]);
}
/* a pixel's colour d with s over it, a of 256: the ground's own sums, no coverage byte */
static inline uint32_t blend(uint32_t d, uint32_t s, uint32_t a)
{
    const uint32_t ia = 256u - a;
    const uint32_t rb = (((s & 0xFF00FFu) * a + (d & 0xFF00FFu) * ia) >> 8) & 0xFF00FFu;
    const uint32_t g = (((s & 0x00FF00u) * a + (d & 0x00FF00u) * ia) >> 8) & 0x00FF00u;
    return rb | g;
}

#define CREDIT "\xC2\xA9 OpenStreetMap"
#define DEG    "\xC2\xB0"

/* --- words --- */
enum { T_LEFT, T_CENTRE, T_RIGHT };
#define T_BOLD   1
#define T_SPACED 2
#define T_SHADOW 4

static inline int glyphs(const char *s)
{
    int n = 0;
    while (*s) {
        utf8_next(&s);
        n++;
    }
    return n;
}

static inline int tw(const font_t *f, const char *s, int fl)  /* how wide, as txt draws it */
{
    int w = font_gwidth(f, s);
    if (fl & T_SPACED) w += glyphs(s) * uu(1.5f);
    if (fl & T_BOLD) w += 1;
    return w;
}

static inline void pen(canvas_t *cv, const font_t *f, const char *s, int x, int y, uint32_t c, int a, int fl)
{
    if (!(fl & T_SPACED)) {
        font_text(cv, f, x, y, s, c, a);
        return;
    }
    while (*s) {                                       // a letter at a time, a little apart (the site's letter-spacing)
        const char *p = s;
        utf8_next(&s);
        char one[5];
        const int n = imn((int)(s - p), 4);
        memcpy(one, p, (size_t)n);
        one[n] = 0;
        font_text(cv, f, x, y, one, c, a);
        x += font_gwidth(f, one) + uu(1.5f);
    }
}

/* s with its baseline at y, from x, round it or to it. back: how wide */
static inline int txt(canvas_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c, int a, int align, int fl)
{
    const int w = tw(f, s, fl);
    const int x0 = (int)lroundf(align == T_CENTRE ? x - (float)w / 2.0f : align == T_RIGHT ? x - (float)w : x);
    const int y0 = (int)lroundf(y) - f->ascent;
    if (!gfx_touches(cv, y0 - 2, y0 + f->line_h + 2)) return w;
    if (fl & T_SHADOW) {                               // words straight on the map: a dark rim keeps them readable
        static const int8_t D[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } };
        for (int k = 0; k < 8; k++) pen(cv, f, s, x0 + D[k][0], y0 + D[k][1], C_BG0, 200, fl);
    }
    pen(cv, f, s, x0, y0, c, a, fl);
    if (fl & T_BOLD) pen(cv, f, s, x0 + 1, y0, c, a, fl);
    return w;
}

/* home's town in capitals: the Latin letters with their marks too (TRENCIN's carons), the rest as it is */
static inline void caps(const char *s, char *out, int cap)
{
    int n = 0;
    while (*s && n < cap - 3) {
        const unsigned char c = (unsigned char)s[0];
        if (c >= 'a' && c <= 'z') {
            out[n++] = (char)(c - 32);
            s++;
            continue;
        }
        if ((c & 0xE0) == 0xC0 && s[1]) {
            int cp = ((c & 0x1F) << 6) | ((unsigned char)s[1] & 0x3F);
            if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 0x20;
            else if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E)) cp -= (cp & 1) ? 0 : 1;
            else if ((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177)) cp -= cp & 1;
            out[n++] = (char)(0xC0 | (cp >> 6));
            out[n++] = (char)(0x80 | (cp & 0x3F));
            s += 2;
            continue;
        }
        out[n++] = *s++;
    }
    out[n] = 0;
}

/* --- shapes --- */
static inline void fill(canvas_t *cv, int x, int y, int w, int h, uint32_t c, int a)
{
    if (w > 0 && h > 0) gfx_fill(cv, x, y, w, h, c, a);
}

static inline void rect_line(canvas_t *cv, const box_t *b, uint32_t c, int a)   /* a pixel's line round it, inside */
{
    fill(cv, b->x, b->y, b->w, 1, c, a);
    fill(cv, b->x, b->y + b->h - 1, b->w, 1, c, a);
    fill(cv, b->x, b->y + 1, 1, b->h - 2, c, a);
    fill(cv, b->x + b->w - 1, b->y + 1, 1, b->h - 2, c, a);
}

/* a dashed line, on pixels drawn and off left, from (x0, y0) to (x1, y1) */
static inline void dash(canvas_t *cv, float x0, float y0, float x1, float y1, float on, float off, float w, uint32_t c, int a)
{
    const float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.5f) return;
    const float ux = dx / l, uy = dy / l;
    for (float t = 0; t < l; t += on + off) {
        const float e = fminf(t + on, l);
        gfx_seg(cv, x0 + ux * t, y0 + uy * t, x0 + ux * e, y0 + uy * e, w, c, a);
    }
}

static inline void dash_box(canvas_t *cv, const box_t *b, int on, int off, uint32_t c, int a)
{
    for (int x = b->x; x < b->x + b->w; x += on + off) {
        const int n = imn(on, b->x + b->w - x);
        fill(cv, x, b->y, n, 1, c, a);
        fill(cv, x, b->y + b->h - 1, n, 1, c, a);
    }
    for (int y = b->y; y < b->y + b->h; y += on + off) {
        const int n = imn(on, b->y + b->h - y);
        fill(cv, b->x, y, 1, n, c, a);
        fill(cv, b->x + b->w - 1, y, 1, n, c, a);
    }
}

static inline void dash_ring(canvas_t *cv, float cx, float cy, float r, float on, float off, uint32_t c, int a)
{
    if (!gfx_touches(cv, (int)(cy - r - 2), (int)(cy + r + 2)) || r < 2) return;
    const float step = (on + off) / r / D2R, len = on / r / D2R;
    for (float d = 0; d < 360.0f; d += step) gfx_arc(cv, cx, cy, r, d, d + len, 1.0f, c, a);
}

static inline void hhmm(uint32_t utc, int off, char *b, int sz)
{
    const uint32_t s = (uint32_t)(((int64_t)utc + off) % 86400);
    snprintf(b, (size_t)sz, "%02u:%02u", (unsigned)(s / 3600u), (unsigned)(s / 60u % 60u));
}

static inline void date_of(uint32_t utc, int off, char *b, int sz)   /* home's date: 18 DEC 2026 */
{
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    const int64_t z = ((int64_t)utc + off) / 86400 + 719468;   // days to the civil date (H. Hinnant's days_from_civil, back)
    const int64_t era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    const int day = (int)(doy - (153 * mp + 2) / 5 + 1), mon = (int)(mp < 10 ? mp + 3 : mp - 9);
    const int year = (int)(yoe + era * 400 + (mon <= 2));
    snprintf(b, (size_t)sz, "%d %s %d", day, MON[mon - 1], year);
}

static inline void dist_text(const ui_t *u, float km, char *b, int sz)
{
    const float d = km / unit_km(u->cfg.dist_unit);
    if (d < 10.0f) snprintf(b, (size_t)sz, "%.1f %s", (double)d, unit_name(u->cfg.dist_unit));
    else snprintf(b, (size_t)sz, "%d %s", (int)lroundf(d), unit_name(u->cfg.dist_unit));
}

static inline void deg_text(const ui_t *u, int t10, char *b, int sz)
{
    const float t = wx_unit(u, WXU_TEMP) == TEMP_F ? (float)t10 * 0.18f + 32.0f : (float)t10 * 0.1f;
    snprintf(b, (size_t)sz, "%d" DEG, (int)lroundf(t));
}

/* --- the pages' own marks, the radar's first (ui_bigradar.c): a box of glass with its corners cut, the way home, the
 * gear, the weather's warning in a chip --- */

/* a box with its corners cut, the glass in it. lit: the glass brighter, its line the colour read first */
static inline void big_glass(canvas_t *cv, int x, int y, int w, int h, int c, int lit_up)
{
    if (!gfx_touches(cv, y - 1, y + h + 1)) return;
    const uint32_t fc = lit_up ? C_GLASS : C_PANEL;
    const int fa = lit_up ? al(0.85f) : al(0.6f);
    for (int i = 0; i < c; i++) {
        fill(cv, x + c - i, y + i, w - 2 * (c - i), 1, fc, fa);
        fill(cv, x + c - i, y + h - 1 - i, w - 2 * (c - i), 1, fc, fa);
    }
    fill(cv, x, y + c, w, h - 2 * c, fc, fa);
    const uint32_t lc = lit_up ? C_FOCUS : C_QUIET;
    const int la = lit_up ? al(0.9f) : al(0.55f);
    fill(cv, x + c, y, w - 2 * c, 1, lc, la);
    fill(cv, x + c, y + h - 1, w - 2 * c, 1, lc, la);
    fill(cv, x, y + c, 1, h - 2 * c, lc, la);
    fill(cv, x + w - 1, y + c, 1, h - 2 * c, lc, la);
    if (c > 1) {                                       // the cut corners, between the straight lines' ends
        const float X0 = (float)x, Y0 = (float)y, X1 = (float)(x + w - 1), Y1 = (float)(y + h - 1), C = (float)c;
        gfx_line(cv, X0 + C - 1, Y0 + 1, X0 + 1, Y0 + C - 1, 1.0f, lc, la);
        gfx_line(cv, X1 - C + 1, Y0 + 1, X1 - 1, Y0 + C - 1, 1.0f, lc, la);
        gfx_line(cv, X1 - 1, Y1 - C + 1, X1 - C + 1, Y1 - 1, 1.0f, lc, la);
        gfx_line(cv, X0 + 1, Y1 - C + 1, X0 + C - 1, Y1 - 1, 1.0f, lc, la);
    }
}

/* the same, lit with two corners marked: the radar's picked strip and its buttons */
static inline void big_panel(canvas_t *cv, int x, int y, int w, int h, int c, int lit_up)
{
    big_glass(cv, x, y, w, h, c, lit_up);
    if (lit_up && gfx_touches(cv, y - 1, y + h + 1)) {   // the picked one's corners, as the radar's buttons have them
        const float k = (float)uu(9), X0 = (float)x + 0.5f, Y0 = (float)y + 0.5f, X1 = (float)(x + w) - 1.5f, Y1 = (float)(y + h) - 1.5f,
                    C = (float)c;
        gfx_line(cv, X0, Y0 + C + k, X0, Y0 + C, 2.0f, C_PRIM, 255);
        gfx_line(cv, X0, Y0 + C, X0 + C, Y0, 2.0f, C_PRIM, 255);
        gfx_line(cv, X0 + C, Y0, X0 + C + k, Y0, 2.0f, C_PRIM, 255);
        gfx_line(cv, X1, Y1 - C - k, X1, Y1 - C, 2.0f, C_PRIM, 255);
        gfx_line(cv, X1, Y1 - C, X1 - C, Y1, 2.0f, C_PRIM, 255);
        gfx_line(cv, X1 - C, Y1, X1 - C - k, Y1, 2.0f, C_PRIM, 255);
    }
}

/* a box with its corners cut k, all of one colour: its glass fa of it, its line la. the warning's chip and its box */
static inline void big_frame(canvas_t *cv, const box_t *b, int k, uint32_t c, int fa, int la)
{
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    for (int i = 0; i < k; i++) {
        fill(cv, b->x + k - i, b->y + i, b->w - 2 * (k - i), 1, c, fa);
        fill(cv, b->x + k - i, b->y + b->h - 1 - i, b->w - 2 * (k - i), 1, c, fa);
    }
    fill(cv, b->x, b->y + k, b->w, b->h - 2 * k, c, fa);
    fill(cv, b->x + k, b->y, b->w - 2 * k, 1, c, la);
    fill(cv, b->x + k, b->y + b->h - 1, b->w - 2 * k, 1, c, la);
    fill(cv, b->x, b->y + k, 1, b->h - 2 * k, c, la);
    fill(cv, b->x + b->w - 1, b->y + k, 1, b->h - 2 * k, c, la);
    const float X0 = (float)b->x, Y0 = (float)b->y, X1 = (float)(b->x + b->w - 1), Y1 = (float)(b->y + b->h - 1), K = (float)k;
    gfx_line(cv, X0 + K - 1, Y0 + 1, X0 + 1, Y0 + K - 1, 1.0f, c, la);
    gfx_line(cv, X1 - K + 1, Y0 + 1, X1 - 1, Y0 + K - 1, 1.0f, c, la);
    gfx_line(cv, X1 - 1, Y1 - K + 1, X1 - K + 1, Y1 - 1, 1.0f, c, la);
    gfx_line(cv, X0 + 1, Y1 - K + 1, X0 + K - 1, Y1 - 1, 1.0f, c, la);
}

/* the weather's warning in a chip, beside the clock where the eye starts: the sign, then its word */
static inline void big_chip(canvas_t *cv, const box_t *b, const char *t, uint32_t c, int pressed)
{
    big_frame(cv, b, uu(5), c, pressed ? 90 : 36, 242);
    const float X0 = (float)b->x, Y0 = (float)b->y;
    gfx_tri(cv, X0 + uu(12), Y0 + uu(5), X0 + uu(19), Y0 + uu(18), X0 + uu(5), Y0 + uu(18), c, 255);
    txt(cv, &FONT_TINY, "!", X0 + uu(12), Y0 + uu(17), C_BG0, 255, T_CENTRE, 0);
    txt(cv, &FONT_SMALL, t, X0 + uu(24), Y0 + uu(17), c, 255, T_LEFT, 0);
}

static inline void big_home(canvas_t *cv, const box_t *b, int pressed)
{
    big_panel(cv, b->x, b->y, b->w, b->h, uu(7), pressed);
    const float x = (float)b->x, y = (float)b->y, w = lw(1.6f);
    const uint32_t c = pressed ? C_FOCUS : C_PRIM;
    gfx_line(cv, x + uu(12), y + uu(20), x + uu(23), y + uu(9), w, c, 255);
    gfx_line(cv, x + uu(23), y + uu(9), x + uu(34), y + uu(20), w, c, 255);
    gfx_line(cv, x + uu(15), y + uu(17), x + uu(15), y + uu(29), w, c, 255);
    gfx_line(cv, x + uu(15), y + uu(29), x + uu(31), y + uu(29), w, c, 255);
    gfx_line(cv, x + uu(31), y + uu(29), x + uu(31), y + uu(17), w, c, 255);
}

/* the inks, the second round's: white for what matters most (the planes, the picked one), a light ink for the values that
 * are read, the mid one (C_DIM) for the second lines, the quiet one for names and units. the buttons' pictures in the
 * radar's colour greyed to sit with them; a window's name between the quiet ink and the mid one */
static inline uint32_t ink2(void) { return mixc(C_FOCUS, C_DIM, 0.6f); }
static inline uint32_t icon_ink(void) { return mixc(C_DIM, C_PRIM, 0.35f); }
static inline uint32_t title_ink(void) { return mixc(C_QUIET, C_DIM, 0.5f); }

/* the frames: the instruments' plate (ui_bigsix.c's, the mock's platePanel), the radar's and the desk's. a plate's corners are cut by these, each
 * where it meets the round scope or the open */
enum { K_TL = 1, K_TR = 2, K_BR = 4, K_BL = 8 };

/* a light of three steps across a box, its top left to its bottom right: the colours and their alphas at 0, mid and 1 */
typedef struct {
    float    x, y, dx, dy, k, mid;
    uint32_t c[3];
    float    a[3];
} shade_t;

static inline shade_t shade(int x, int y, int w, int h, float mid, uint32_t c0, float a0, uint32_t c1, float a1, uint32_t c2, float a2)
{
    const shade_t s = { (float)x, (float)y, (float)w, (float)h, 1.0f / fmaxf((float)(w * w + h * h), 1.0f), mid,
                        { c0, c1, c2 }, { a0, a1, a2 } };
    return s;
}

static inline void shade_at(const shade_t *s, float px, float py, uint32_t *c, float *a)
{
    const float t = clampf(((px - s->x) * s->dx + (py - s->y) * s->dy) * s->k, 0, 1);
    if (t <= s->mid) {
        const float f = t / s->mid;
        *c = mixc(s->c[0], s->c[1], f);
        *a = s->a[0] + (s->a[1] - s->a[0]) * f;
        return;
    }
    const float f = (t - s->mid) / (1.0f - s->mid);
    *c = mixc(s->c[1], s->c[2], f);
    *a = s->a[1] + (s->a[2] - s->a[1]) * f;
}

/* a pixel of a plate's edge in its light, where its row is in this band */
static inline void edge_px(canvas_t *cv, int px, int py, const shade_t *s)
{
    uint32_t *row = gfx_row(cv, py);
    if (!row || px < 0 || px >= GFX_PW) return;
    uint32_t c;
    float a;
    shade_at(s, (float)px, (float)py, &c, &a);
    row[px] = blend(row[px], c, (uint32_t)(a * 256.0f)) | GFX_OPAQUE;
}

/* a line of it, lit as its middle is */
static inline void edge_seg(canvas_t *cv, float x0, float y0, float x1, float y1, float w, const shade_t *s)
{
    uint32_t c;
    float a;
    shade_at(s, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, &c, &a);
    gfx_seg(cv, x0, y0, x1, y1, w, c, al(a));         // its ends cut square: the next piece goes on from there, none over another
}

/* a cut's facet: along the cut and a little way on along both edges, p the four points */
static inline void facet(canvas_t *cv, const float *p, float w, const shade_t *s)
{
    for (int i = 0; i < 3; i++) edge_seg(cv, p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3], w, s);
}

/* the paint at a point, the light from the top left on it, no grain */
static inline uint32_t paint_at(const shade_t *p, float px, float py, float lx, float ly, float ilr, float lk)
{
    uint32_t c;
    float a;
    shade_at(p, px, py, &c, &a);
    const float d = sqrtf((px - lx) * (px - lx) + (py - ly) * (py - ly)) * ilr;
    return d < 1.0f ? blend(c, 0x78AAE6u, (uint32_t)(lk * (1.0f - d) * 256.0f)) : c;
}

/* a button or a window as the instruments' plate: its paint light at the top left going dark to the bottom right, a grain
 * in it (on the panel's 16 bits the grain is what keeps that from banding), a light on it from the top left; its edge in
 * the same light, each cut a lit facet. lit: pressed, or the picked one's, a step brighter. back: the paint at (hx, hy),
 * for a hole cut in a picture on it (the gear's) */
static inline uint32_t big_plate(canvas_t *cv, int x, int y, int w, int h, int c, int lit_up, int cuts, float hx, float hy)
{
    const int cut = (int)lroundf(fminf((float)imx(c, uu(7)), (float)h / 3.0f));
    const shade_t paint = lit_up
        ? shade(x, y, w, h, 0.55f, mixc(C_GLASS, C_PRIM, 0.22f), 1, mixc(C_PANEL, C_GLASS, 0.7f), 1, mixc(C_BG0, C_PANEL, 0.6f), 1)
        : shade(x, y, w, h, 0.55f, mixc(C_PANEL, C_GLASS, 0.8f), 1, mixc(C_BG0, C_PANEL, 0.8f), 1, mixc(C_BG0, C_PANEL, 0.25f), 1);
    const float lx = (float)x + (float)w * 0.25f, ly = (float)y + (float)h * 0.1f, ilr = 1.0f / ((float)imx(w, h) * 0.8f);
    const float lk = lit_up ? 0.14f : 0.08f;
    const uint32_t back = paint_at(&paint, hx, hy, lx, ly, ilr, lk);
    if (!gfx_touches(cv, y - 1, y + h + 1)) return back;
    const int tl = cuts & K_TL ? cut : 0, tr = cuts & K_TR ? cut : 0, br = cuts & K_BR ? cut : 0, bl = cuts & K_BL ? cut : 0;
    for (int py = imx(y, cv->y0); py < imn(y + h, cv->y0 + cv->h); py++) {
        uint32_t *row = cv->px + (py - cv->y0) * GFX_PW;
        const int ry = py - y, ty = h - 1 - ry;
        int a = 0, b = w - 1;                          // the row's first pixel and its last, the corners cut
        if (ry < tl) a = imx(a, tl - ry);
        if (ty < bl) a = imx(a, bl - ty);
        if (ry < tr) b = imn(b, w - 1 - (tr - ry));
        if (ty < br) b = imn(b, w - 1 - (br - ty));
        for (int px = imx(x + a, 0); px <= imn(x + b, GFX_PW - 1); px++) {
            uint32_t col = paint_at(&paint, (float)px, (float)py, lx, ly, ilr, lk);
            uint32_t hsh = (uint32_t)px * 73856093u ^ (uint32_t)py * 19349663u;   // the grain, ui_bigsix.c's
            hsh ^= hsh >> 13;
            hsh *= 0x5BD1E995u;
            hsh ^= hsh >> 15;
            if (hsh % 6u == 0u) col = (hsh & 64u) ? blend(col, 0xFFFFFFu, 9) : blend(col, 0x000000u, 20);
            row[px] = col | GFX_OPAQUE;
        }
    }
    // its edge in the paint's light: bright at the top left, quiet at the bottom right
    const shade_t edge = lit_up ? shade(x, y, w, h, 0.6f, C_FOCUS, 0.9f, C_PRIM, 0.5f, C_QUIET, 0.45f)
                                : shade(x, y, w, h, 0.6f, C_PRIM, 0.55f, C_PRIM, 0.28f, C_QUIET, 0.25f);
    const int X1 = x + w - 1, Y1 = y + h - 1;
    if (gfx_row(cv, y)) for (int px = x + tl; px <= X1 - tr; px++) edge_px(cv, px, y, &edge);
    if (gfx_row(cv, Y1)) for (int px = x + bl; px <= X1 - br; px++) edge_px(cv, px, Y1, &edge);
    for (int py = imx(y + (tl ? tl : 1), cv->y0); py <= imn(Y1 - (bl ? bl : 1), cv->y0 + cv->h - 1); py++) edge_px(cv, x, py, &edge);
    for (int py = imx(y + (tr ? tr : 1), cv->y0); py <= imn(Y1 - (br ? br : 1), cv->y0 + cv->h - 1); py++) edge_px(cv, X1, py, &edge);
    const float fx = (float)x, fy = (float)y, fx1 = (float)X1, fy1 = (float)Y1;
    if (tl) edge_seg(cv, fx + (float)tl - 1, fy + 1, fx + 1, fy + (float)tl - 1, 1.0f, &edge);
    if (tr) edge_seg(cv, fx1 - (float)tr + 1, fy + 1, fx1 - 1, fy + (float)tr - 1, 1.0f, &edge);
    if (br) edge_seg(cv, fx1 - 1, fy1 - (float)br + 1, fx1 - (float)br + 1, fy1 - 1, 1.0f, &edge);
    if (bl) edge_seg(cv, fx + 1, fy1 - (float)bl + 1, fx + (float)bl - 1, fy1 - 1, 1.0f, &edge);
    // each cut a lit facet, in the same light
    const shade_t fc = lit_up ? shade(x, y, w, h, 0.6f, C_FOCUS, 1, C_PRIM, 0.6f, C_QUIET, 0.5f)
                              : shade(x, y, w, h, 0.6f, C_PRIM, 0.62f, C_PRIM, 0.32f, C_QUIET, 0.3f);
    /* on the edge's own pixels: a pixel's middle is on the whole number here (the mock's canvas has it at a half, and its
     * numbers taken as they were laid the lit pieces between two rows, as if a second edge sat on the first) */
    const float e = (float)uu(5), fw = lw(1.5f), C = (float)cut, l0 = fx, t0 = fy, r0 = fx1, b0 = fy1;
    if (tl) {
        const float p[8] = { l0, t0 + C + e, l0, t0 + C, l0 + C, t0, l0 + C + e, t0 };
        facet(cv, p, fw, &fc);
    }
    if (tr) {
        const float p[8] = { r0 - C - e, t0, r0 - C, t0, r0, t0 + C, r0, t0 + C + e };
        facet(cv, p, fw, &fc);
    }
    if (br) {
        const float p[8] = { r0, b0 - C - e, r0, b0 - C, r0 - C, b0, r0 - C - e, b0 };
        facet(cv, p, fw, &fc);
    }
    if (bl) {
        const float p[8] = { l0 + C + e, b0, l0 + C, b0, l0, b0 - C, l0, b0 - C - e };
        facet(cv, p, fw, &fc);
    }
    return back;
}

/* the gear's picture at x, y: a round body, eight flat-topped teeth on it (a trapezoid each), the hole in its middle
 * in back, the paint under it. the pointed teeth it had read as a star */
static inline void big_gear_pic(canvas_t *cv, float x, float y, uint32_t c, uint32_t back)
{
    gfx_disc(cv, x, y, 7.0f * BS, c, 255);
    for (int k = 0; k < 8; k++) {
        const float a = (float)k / 8.0f * 6.2831853f, ca = cosf(a) * BS, sa = sinf(a) * BS;
        const float r0 = 6.0f, r1 = 9.8f, w0 = 2.6f, w1 = 1.7f;   // the tooth's foot and top: how far out, half how wide
        const float q[8] = { x + ca * r0 - sa * w0, y + sa * r0 + ca * w0, x + ca * r1 - sa * w1, y + sa * r1 + ca * w1,
                             x + ca * r1 + sa * w1, y + sa * r1 - ca * w1, x + ca * r0 + sa * w0, y + sa * r0 - ca * w0 };
        gfx_poly(cv, q, 4, c, 255);
    }
    gfx_disc(cv, x, y, 3.2f * BS, back, 255);
}

static inline void big_gear(canvas_t *cv, const box_t *b, int pressed)
{
    big_panel(cv, b->x, b->y, b->w, b->h, uu(7), pressed);
    const float x = (float)(b->x + uu(23)), y = (float)(b->y + uu(17));
    const uint32_t c = pressed ? C_FOCUS : C_PRIM;
    big_gear_pic(cv, x, y, c, pressed ? mixc(C_BG1, C_GLASS, 0.85f) : mixc(C_BG1, C_PANEL, 0.6f));
}

/* the WiFi's four bars from x, their foot at y */
static inline void big_bars(canvas_t *cv, int x, int y, int bars)
{
    for (int k = 0; k < 4; k++) {
        const int on = k < bars;
        fill(cv, x + k * uu(6), y - (k + 1) * uu(4), uu(4), (k + 1) * uu(4), on ? C_PRIM : C_QUIET, on ? 255 : al(0.5f));
    }
}

/* a finger in a box, glass pixels, pad more round it */
static inline int big_in(const box_t *b, int x, int y, int pad)
{
    return x >= b->x - pad && x < b->x + b->w + pad && y >= b->y - pad && y < b->y + b->h + pad;
}

/* the glass under all: the theme's two darks top to bottom, the grid the radar's pages stand on */
static inline void big_ground(canvas_t *cv)
{
    const int g = uu(24);
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r;
        uint32_t *row = cv->px + r * GFX_PW;
        const uint32_t bg = mixc(C_BG0, C_BG1, (float)y / (float)(BH - 1)), line = blend(bg, C_PRIM, 12);   // the grid: .045
        if (y % g == 0) {
            for (int x = 0; x < BW; x++) row[x] = line | GFX_OPAQUE;
        } else {
            for (int x = 0; x < BW; x++) row[x] = (x % g == 0 ? line : bg) | GFX_OPAQUE;
        }
    }
}

#endif
#endif
