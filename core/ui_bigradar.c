/* the big face's radar (0.19): the S3 boards with an RGB panel of 800x480 and more (config.h RADAR_BIG), the radar's
 * look. the second round's mock (radar-big-mock, radar2.html, big2.js): the scope in the middle of its room left of the
 * column, in a bezel ring of the theme's metal with a tick a degree, four screws and the heading card's figures; the map
 * of home under it in the theme's inks, a step quieter; on the right a column, the clock and the WiFi at its top, the
 * side view and the wind in one window (the planes by distance and height, the wind as they measure it up there), and a
 * strip for each of the nearest, the picked one's grown by what the plane says of itself. the frames are the instruments'
 * plate, each corner cut where it meets the round scope or the open; white is for the planes and the picked one, the
 * rest in quieter inks by how much it is read; under the scope two corners of keys, the beam's and the range's - and +.
 * drawn in the glass's own pixels, uu() the mock's u().
 * on the boards with the moving layer (RADAR_OVERLAY) the background is drawn on the other core from a copy of ui_t: it
 * has the glass, the map, the rings, the bezel and its compass, the corners and the column, all of it from the planes as
 * the copy has them. the planes on the scope and their labels are the moving layer's, placed once a frame here
 * (bigradar_frame, ui.h bigradar_t), and the compass while a finger turns it; the panel adds the sweep itself.
 * elsewhere it is all drawn in one. a picked plane's instruments are where the side view is (ui_bigsix.c) */
#include "ui_big.h"

#if RADAR_BIG

static CORE_BIG struct {                              /* (all of this file's own in PSRAM where the UI is: the internal RAM is short) */
    int     ready;
    int     cx, cy, r, bz;                             /* the scope's middle, its range ring, the bezel's width round it */
    int     sq, sw;                                    /* its square, and its room across: the screen's edge to the column */
    box_t   col, prof, home, gear;                     /* the column right of it, the side view, the way home, the gear */
    box_t   beam, less, more;                          /* the keys in the scope's corners: the beam's, the range's - and + */
    int     px, pw, ptop, pbot, pgnd;                  /* the side view's plot: its left and width, its top, bottom, ground */
    int     strip_y, strip_h, strip_gap, strip_more, strip_end;
} L;

static void lay(void)
{
    if (L.ready) return;
    L.cx = BIGR_CX;                                    // in the middle of its room, as far from the screen's edge as from the column
    L.cy = BH / 2;
    L.r = BIGR_R;
    L.bz = uu(26);
    L.sq = BH;
    L.sw = 2 * L.cx;
    const int cx = L.sq + uu(16);
    L.col = (box_t){ cx, 0, BW - cx - uu(8), BH };
    L.prof = (box_t){ cx, uu(40), L.col.w, uu(136) };
    bigsix_lay(cx, uu(40), L.col.w);                  // a picked plane's instruments take the side view's place
    L.px = cx + uu(46);
    L.pw = L.col.w - uu(116);
    L.ptop = L.prof.y + uu(28);
    L.pbot = L.prof.y + L.prof.h - uu(30);
    L.pgnd = L.prof.y + L.prof.h - uu(24);
    L.strip_y = L.prof.y + L.prof.h + uu(8);
    L.strip_h = uu(38);
    L.strip_gap = uu(5);
    L.strip_more = uu(34);
    L.strip_end = BH - uu(42);
    L.home = (box_t){ BW - uu(52), uu(2), uu(46), uu(34) };
    L.gear = (box_t){ BW - uu(52), BH - uu(38), uu(46), uu(34) };
    const int kh = uu(32), kw = uu(40), ky = BH - uu(10) - kh, kx = L.sw - uu(10) - 2 * kw - uu(6);
    L.beam = (box_t){ uu(10), ky, kw, kh };
    L.less = (box_t){ kx, ky, kw, kh };
    L.more = (box_t){ kx + kw + uu(6), ky, kw, kh };
    L.ready = 1;
}

static int inb(const box_t *b, int x, int y, int pad)
{
    return x >= b->x - pad && x < b->x + b->w + pad && y >= b->y - pad && y < b->y + b->h + pad;
}

/* a finger turning the compass: on the boards with the moving layer the compass is on it alone then, built every pass so it
 * follows the finger (main.c); else it stands still and is the background's, the layer kept light (a layer too heavy
 * comes too late for the panel and its rows are skipped: on the 7", 2026-12-18, the compass on it made it so) */
static int turning(const ui_t *u) { return u->t_down && u->t_turn == 1 && u->t_moved; }

static const char *plane_name(const plane_t *p) { return p->flight[0] ? p->flight : p->reg[0] ? p->reg : "------"; }

static const char *home_name(const ui_t *u) { return u->net.demo ? "DEMO SKY" : mid_place(u)[0] ? mid_place(u) : "HOME"; }

/* the range, or a part of it, in the person's unit and as short as it can be written */
static void range_value(float v, char *b, int sz)
{
    if (fabsf(v - roundf(v)) < 0.05f) snprintf(b, (size_t)sz, "%d", (int)lroundf(v));
    else snprintf(b, (size_t)sz, v < 100 ? "%.1f" : "%.0f", (double)v);
}

static float range_unit(const ui_t *u) { return range_km(&u->cfg) / unit_km(u->cfg.dist_unit); }

/* a plane where it is now: km east and north of home, and how far */
static float now_at(const ui_t *u, const plane_t *p, float *x, float *y)
{
    plane_now(&u->snap, p, u->now, x, y);
    return sqrtf(*x * *x + *y * *y);
}

/* --- the mock's marks --- */

/* the inks, the second round's: white for what matters most (the planes, the picked one), a light ink for the values that
 * are read, the mid one (C_DIM) for the second lines, the quiet one for names and units. the buttons' pictures in the
 * radar's colour greyed to sit with them; a window's name between the quiet ink and the mid one */
static uint32_t ink2(void) { return mixc(C_FOCUS, C_DIM, 0.6f); }
/* the glass where the beam has long gone (the panel's fade, ovl.c): what a plane and its words go dimmer towards */
static uint32_t faded_glass(void) { return blend(mixc(C_BG0, C_BG1, 0.35f), mixc(C_PANEL, C_GLASS, 0.35f), 236) & 0xFFFFFFu; }
static uint32_t icon_ink(void) { return mixc(C_DIM, C_PRIM, 0.35f); }
static uint32_t title_ink(void) { return mixc(C_QUIET, C_DIM, 0.5f); }
#define C_SEL RGB(255, 214, 90)                        /* the picked one's marks: a yellow, apart from the low band's amber */

/* the frames: the instruments' plate (ui_bigsix.c's, the mock's platePanel). a plate's corners are cut by these, each
 * where it meets the round scope or the open */
enum { K_TL = 1, K_TR = 2, K_BR = 4, K_BL = 8 };

/* a light of three steps across a box, its top left to its bottom right: the colours and their alphas at 0, mid and 1 */
typedef struct {
    float    x, y, dx, dy, k, mid;
    uint32_t c[3];
    float    a[3];
} shade_t;

static shade_t shade(int x, int y, int w, int h, float mid, uint32_t c0, float a0, uint32_t c1, float a1, uint32_t c2, float a2)
{
    const shade_t s = { (float)x, (float)y, (float)w, (float)h, 1.0f / fmaxf((float)(w * w + h * h), 1.0f), mid,
                        { c0, c1, c2 }, { a0, a1, a2 } };
    return s;
}

static void shade_at(const shade_t *s, float px, float py, uint32_t *c, float *a)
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
static void edge_px(canvas_t *cv, int px, int py, const shade_t *s)
{
    uint32_t *row = gfx_row(cv, py);
    if (!row || px < 0 || px >= GFX_PW) return;
    uint32_t c;
    float a;
    shade_at(s, (float)px, (float)py, &c, &a);
    row[px] = blend(row[px], c, (uint32_t)(a * 256.0f)) | GFX_OPAQUE;
}

/* a line of it, lit as its middle is */
static void edge_seg(canvas_t *cv, float x0, float y0, float x1, float y1, float w, const shade_t *s)
{
    uint32_t c;
    float a;
    shade_at(s, (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, &c, &a);
    gfx_seg(cv, x0, y0, x1, y1, w, c, al(a));         // its ends cut square: the next piece goes on from there, none over another
}

/* a cut's facet: along the cut and a little way on along both edges, p the four points */
static void facet(canvas_t *cv, const float *p, float w, const shade_t *s)
{
    for (int i = 0; i < 3; i++) edge_seg(cv, p[2 * i], p[2 * i + 1], p[2 * i + 2], p[2 * i + 3], w, s);
}

/* the paint at a point, the light from the top left on it, no grain */
static uint32_t paint_at(const shade_t *p, float px, float py, float lx, float ly, float ilr, float lk)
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
static uint32_t plate(canvas_t *cv, int x, int y, int w, int h, int c, int lit_up, int cuts, float hx, float hy)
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

/* the picked one: a yellow corner at each of its box's four, a cut one along its cut c. k: how far each goes along */
static void sel_corners(canvas_t *cv, float x, float y, float w, float h, float k, float c)
{
    const float t = lw(1.5f);
    gfx_line(cv, x, y + c + k, x, y + c, t, C_SEL, 255);
    if (c > 0.0f) gfx_line(cv, x, y + c, x + c, y, t, C_SEL, 255);
    gfx_line(cv, x + c, y, x + c + k, y, t, C_SEL, 255);
    gfx_line(cv, x + w - k, y, x + w, y, t, C_SEL, 255);
    gfx_line(cv, x + w, y, x + w, y + k, t, C_SEL, 255);
    gfx_line(cv, x + w, y + h - k, x + w, y + h, t, C_SEL, 255);
    gfx_line(cv, x + w, y + h, x + w - k, y + h, t, C_SEL, 255);
    gfx_line(cv, x + k, y + h, x, y + h, t, C_SEL, 255);
    gfx_line(cv, x, y + h, x, y + h - k, t, C_SEL, 255);
}

/* words with a dark rim and no box (the mock's rimText): they read on the map and in the beam. its baseline at y */
static int rim_txt(canvas_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c, int a, int align)
{
    const int w = tw(f, s, 0);
    const int x0 = (int)lroundf(align == T_CENTRE ? x - (float)w / 2.0f : align == T_RIGHT ? x - (float)w : x);
    const int y0 = (int)lroundf(y) - f->ascent;
    if (!gfx_touches(cv, y0 - 2, y0 + f->line_h + 2)) return w;
    static const int8_t D[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } };
    const int ra = al(0.88f) * a / 255;
#if RADAR_OVERLAY
    if (cv->layer == UI_LAYER_TOP) {                   // the moving layer's: in one pass (one task makes the layer)
        static uint8_t m[4096];
        font_text_rim(cv, f, x0, y0, s, c, a, C_BG0, ra, m, (int)sizeof m);
        return w;
    }
#endif
    for (int k = 0; k < 8; k++) font_text(cv, f, x0 + D[k][0], y0 + D[k][1], s, C_BG0, ra);
    font_text(cv, f, x0, y0, s, c, a);
    return w;
}

static void triangle(canvas_t *cv, float x, float y, int up, float s, uint32_t c, int a)
{
    if (up) gfx_tri(cv, x, y - s, x + s, y + s * 0.7f, x - s, y + s * 0.7f, c, a);
    else gfx_tri(cv, x, y + s, x + s, y - s * 0.7f, x - s, y - s * 0.7f, c, a);
}

static void diamond(canvas_t *cv, float x, float y, float k, uint32_t c, int a)
{
    const float q[8] = { x, y - k, x + k, y, x, y + k, x - k, y };
    gfx_poly(cv, q, 4, c, a);
}

/* the silhouettes, nose up, a unit each side: the outline's right half from the nose round to the tail (the mock's), and
 * the convex pieces the fill takes, each mirrored too where it says so */
typedef struct { uint8_t n, mirror; float xy[16]; } piece_t;
typedef struct { const float *half; uint8_t nh, np; const piece_t *p; } shape_t;
static const float JET_H[] = { 0, -1, .11f, -.78f, .11f, -.22f, .95f, .18f, .95f, .32f, .11f, .14f, .09f, .66f, .36f, .86f, .36f, .98f, 0, .9f };
static const piece_t JET_P[] = {
    { 8, 0, { 0, -1, .11f, -.78f, .11f, .14f, .09f, .66f, 0, .9f, -.09f, .66f, -.11f, .14f, -.11f, -.78f } },
    { 4, 1, { .11f, -.22f, .95f, .18f, .95f, .32f, .11f, .14f } },
    { 4, 1, { .09f, .66f, .36f, .86f, .36f, .98f, 0, .9f } },
};
static const float PROP_H[] = { 0, -1, .1f, -.9f, .1f, -.42f, 1, -.42f, 1, -.16f, .1f, -.16f, .07f, .62f, .4f, .66f, .4f, .86f, 0, .82f };
static const piece_t PROP_P[] = {
    { 8, 0, { 0, -1, .1f, -.9f, .1f, -.16f, .07f, .62f, 0, .82f, -.07f, .62f, -.1f, -.16f, -.1f, -.9f } },
    { 4, 0, { -1, -.42f, 1, -.42f, 1, -.16f, -1, -.16f } },
    { 4, 1, { .07f, .62f, .4f, .66f, .4f, .86f, 0, .82f } },
};
static const float GLIDER_H[] = { 0, -.72f, .06f, -.62f, .06f, -.26f, 1, -.18f, 1, -.08f, .06f, -.06f, .035f, .82f, .24f, .86f, .24f, .96f, 0, .94f };
static const piece_t GLIDER_P[] = {
    { 8, 0, { 0, -.72f, .06f, -.62f, .06f, -.06f, .035f, .82f, 0, .94f, -.035f, .82f, -.06f, -.06f, -.06f, -.62f } },
    { 4, 1, { .06f, -.26f, 1, -.18f, 1, -.08f, .06f, -.06f } },
    { 4, 1, { .035f, .82f, .24f, .86f, .24f, .96f, 0, .94f } },
};
static const shape_t JET = { JET_H, 10, 3, JET_P }, PROP = { PROP_H, 10, 3, PROP_P }, GLIDER = { GLIDER_H, 10, 3, GLIDER_P };

/* a plane's mark on the scope, worked out once a frame (bigradar_frame): the moving layer is made in bands of a few rows,
 * and each band a plane crossed turned its outline and pieces again and drew them all to keep its own rows. now a band
 * draws the pieces in it, and the trail's dots and the label's words likewise */
#define MK_PTS   20
#define MK_POLYS 6
#define MK_PIECE 12                                    /* a piece's points at most, cut by the glass's edge too: gfx_poly's twelve */
typedef struct {
    float    o[2 * MK_PTS];                            /* the outline, turned and in place: a see-through one's dark rim */
    float    q[MK_POLYS][2 * MK_PIECE];                /* the convex pieces the fill takes */
    float    r[MK_POLYS][2 * MK_PIECE];                /* the same pushed out by half the rim's width: the dark rim, under them */
    float    qy0[MK_POLYS], qy1[MK_POLYS];             /* the rows each piece is in */
    float    ex, ey, el;                               /* cut: what of it is inside (p - the middle).(ex, ey) <= el, the glass */
    uint8_t  no, np, pn[MK_POLYS], rn[MK_POLYS];       /* the outline's points, the pieces, each one's points, pushed out. no 0: plane_mark */
    uint8_t  lines;                                    /* the rim drawn along the outline: a lost one's pieces see through, the map under them */
    uint8_t  cut;                                      /* at the glass's edge: cut there, as the mock clips at R - 1 */
    uint8_t  a, tn;                                    /* its light (less when lost); the trail's dots on the glass */
    uint32_t col;                                      /* its height's colour (SWEEP MEDIUM and CLASSIC: as long ago as the beam was over it) */
    uint32_t ln, lc;                                   /* its label's two lines' colours, the beam's light on them too */
    int16_t  sx, sy;                                   /* its picture's corner, whole pixels */
    uint8_t  spr;                                      /* its picture in s_spr; NO_SPR: its pieces drawn as they are */
    float    tx[TRAIL_N], ty[TRAIL_N], ty0, ty1;       /* the trail, oldest first, and the rows it is in */
    uint8_t  ta[TRAIL_N];                              /* each dot's light, the older fainter */
    char     l2[24];                                   /* its label's second line */
} mark_t;
static CORE_BIG mark_t s_mk[BIGR_SPOTS];               /* by bigradar_t.s: the UI task makes it, the layer made after reads it */

/* a piece pushed out by d all round, its corners rounded: a point on a mild corner, two on a sharp one. the pieces
 * pushed out together are the outline drawn d wide outside it, as the rim's lines drew it, and a piece is one fill a
 * band where its outline was a line for each edge */
static int grow(const float *q, int n, float d, float *out)
{
    float area = 0, nx[8], ny[8], dot[8];
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        area += q[2 * i] * q[2 * j + 1] - q[2 * j] * q[2 * i + 1];
    }
    const float sg = area > 0 ? 1.0f : -1.0f;
    for (int i = 0; i < n; i++) {                      // each edge's normal, outwards (a mirrored piece goes round the other way)
        const int j = (i + 1) % n;
        const float vx = q[2 * j] - q[2 * i], vy = q[2 * j + 1] - q[2 * i + 1], l = fmaxf(sqrtf(vx * vx + vy * vy), 1e-6f);
        nx[i] = vy / l * sg;
        ny[i] = -vx / l * sg;
    }
    int pts = n;
    for (int i = 0; i < n; i++) {                      // at point i: the edge before it and the edge after
        const int h = (i + n - 1) % n;
        dot[i] = nx[h] * nx[i] + ny[h] * ny[i];
        if (dot[i] < 0.574f) pts++;                    // turned more than 55 degrees: two points
    }
    while (pts > 12) {                                 // gfx_poly takes twelve: the mildest sharp corner gets one
        int w = -1;
        for (int i = 0; i < n; i++) if (dot[i] < 0.574f && (w < 0 || dot[i] > dot[w])) w = i;
        dot[w] = 1.0f;
        pts--;
    }
    int o = 0;
    for (int i = 0; i < n; i++) {
        const int h = (i + n - 1) % n;
        const float px = q[2 * i], py = q[2 * i + 1];
        float sx = nx[h] + nx[i], sy = ny[h] + ny[i];
        if (dot[i] >= 0.574f) {                        // where the two edges pushed out meet: d over cos(half the turn) out
            const float f = 2.0f * d / fmaxf(sx * sx + sy * sy, 1e-6f);
            out[2 * o] = px + sx * f;
            out[2 * o + 1] = py + sy * f;
            o++;
            continue;
        }
        const float sl = fmaxf(sqrtf(sx * sx + sy * sy), 1e-3f);
        sx /= sl;                                      // halfway round the corner, and the two halves' own corners
        sy /= sl;
        float ax = nx[h] + sx, ay = ny[h] + sy, f = 2.0f * d / (ax * ax + ay * ay);
        out[2 * o] = px + ax * f;
        out[2 * o + 1] = py + ay * f;
        o++;
        ax = sx + nx[i];
        ay = sy + ny[i];
        f = 2.0f * d / (ax * ax + ay * ay);
        out[2 * o] = px + ax * f;
        out[2 * o + 1] = py + ay * f;
        o++;
    }
    return o;
}

/* a convex piece cut by the glass's edge, near enough a straight line across a plane's few pixels (the circle bends a third
 * of a pixel over them): what is inside (p - the middle).(nx, ny) <= lim. back: its points, 0 when none is left */
static int clip_in(const float *q, int n, float nx, float ny, float lim, float *out)
{
    const float cx = (float)L.cx, cy = (float)L.cy;
    int o = 0;
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        const float ax = q[2 * i], ay = q[2 * i + 1], bx = q[2 * j], by = q[2 * j + 1];
        const float da = (ax - cx) * nx + (ay - cy) * ny - lim, db = (bx - cx) * nx + (by - cy) * ny - lim;
        if (da <= 0.0f && o < MK_PIECE) {
            out[2 * o] = ax;
            out[2 * o + 1] = ay;
            o++;
        }
        if ((da <= 0.0f) != (db <= 0.0f) && o < MK_PIECE) {
            const float t = da / (da - db);
            out[2 * o] = ax + (bx - ax) * t;
            out[2 * o + 1] = ay + (by - ay) * t;
            o++;
        }
    }
    return o >= 3 ? o : 0;
}

/* a line of the outline likewise: 0 when all of it is outside */
static int seg_in(const mark_t *m, float *ax, float *ay, float *bx, float *by)
{
    if (!m->cut) return 1;
    const float cx = (float)L.cx, cy = (float)L.cy;
    const float da = (*ax - cx) * m->ex + (*ay - cy) * m->ey - m->el, db = (*bx - cx) * m->ex + (*by - cy) * m->ey - m->el;
    if (da > 0.0f && db > 0.0f) return 0;
    if (da > 0.0f) {
        const float t = da / (da - db);
        *ax += (*bx - *ax) * t;
        *ay += (*by - *ay) * t;
    } else if (db > 0.0f) {
        const float t = db / (db - da);
        *bx += (*ax - *bx) * t;
        *by += (*ay - *by) * t;
    }
    return 1;
}

/* its outline and pieces turned to head and put at x, y */
static void shape_turn(mark_t *m, const shape_t *sh, float x, float y, float head, float s)
{
    const float c = cosf(head * D2R), n = sinf(head * D2R);
    int no = 0;
    for (int k = 0; k < sh->nh; k++, no++) {
        m->o[2 * no] = sh->half[2 * k];
        m->o[2 * no + 1] = sh->half[2 * k + 1];
    }
    for (int k = sh->nh - 1; k >= 0; k--) {
        if (sh->half[2 * k] == 0) continue;
        m->o[2 * no] = -sh->half[2 * k];
        m->o[2 * no + 1] = sh->half[2 * k + 1];
        no++;
    }
    for (int k = 0; k < no; k++) {
        const float px = m->o[2 * k] * s, py = m->o[2 * k + 1] * s;
        m->o[2 * k] = x + px * c - py * n;
        m->o[2 * k + 1] = y + px * n + py * c;
    }
    m->no = (uint8_t)no;
    int np = 0;
    for (int i = 0; i < sh->np; i++) {
        const piece_t *pc = &sh->p[i];
        for (int mi = 0; mi <= pc->mirror && np < MK_POLYS; mi++, np++) {
            float lo = 1e9f, hi = -1e9f;
            for (int k = 0; k < pc->n; k++) {
                const float px = (mi ? -pc->xy[2 * k] : pc->xy[2 * k]) * s, py = pc->xy[2 * k + 1] * s;
                const float qy = y + px * n + py * c;
                m->q[np][2 * k] = x + px * c - py * n;
                m->q[np][2 * k + 1] = qy;
                if (qy < lo) lo = qy;
                if (qy > hi) hi = qy;
            }
            m->pn[np] = pc->n;
            m->qy0[np] = lo;
            m->qy1[np] = hi;
            /* a little more than half the lines' width, and darker: the lines lay over each other at every corner,
             * and the rim they made was that (measured against them in the preview) */
            m->rn[np] = (uint8_t)grow(m->q[np], pc->n, lw(2.0f) * 0.625f, m->r[np]);
        }
    }
    m->np = (uint8_t)np;
}

static void shape_prep(mark_t *m, const shape_t *sh, float x, float y, float head, float s)
{
    shape_turn(m, sh, x, y, head, s);
    const int np = m->np;
    // at the glass's edge: cut there, nothing of it on the bezel (the mock clips the planes at R - 1)
    const float dx = x - (float)L.cx, dy = y - (float)L.cy, d = sqrtf(dx * dx + dy * dy), lim = (float)L.r - 1.0f;
    m->cut = 0;
    if (d > 0.5f && d + s * 1.05f + 2.0f > lim) {
        m->cut = 1;
        m->ex = dx / d;
        m->ey = dy / d;
        m->el = lim;
        for (int i = 0; i < np; i++) {
            float t[2 * MK_PIECE];
            int k = clip_in(m->q[i], m->pn[i], m->ex, m->ey, lim, t);
            memcpy(m->q[i], t, sizeof t);
            m->pn[i] = (uint8_t)k;
            k = clip_in(m->r[i], m->rn[i], m->ex, m->ey, lim, t);
            memcpy(m->r[i], t, sizeof t);
            m->rn[i] = (uint8_t)k;
        }
    }
}

/* a plane's picture, for one not lost and not at the glass's edge: its pieces turned once for its heading to the degree,
 * each pixel's share of them and of their dark rim measured (SPR_SUB heights in a pixel, exactly across), then put down
 * on whole pixels as it moves. drawn as they were each frame, a few pixels across, a wing's tip and the nose came and
 * went as the plane moved a fraction of a pixel (seen on the 7"), and each band a plane crossed drew its ten pieces again */
#define SPR_R   (GFX_PH * 16 / 480)                    /* its reach from the middle, the rim's too: a heavy is 11 * BS */
#define SPR_W   (2 * SPR_R + 1)
#define SPR_N   (BIGR_SPOTS + 8)
#define SPR_SUB 8
#define NO_SPR  255
typedef struct {
    uint32_t icao;                                     /* whose, 0: free */
    const shape_t *sh;
    float    s;                                        /* its size */
    int16_t  head;                                     /* the heading it is drawn at, whole degrees */
    int16_t  x, y;                                     /* where its middle goes, whole pixels: moved on past 0.6 of one */
    uint32_t seen;                                     /* the last frame it was wanted in */
    int8_t   l[SPR_W], r[SPR_W];                       /* each row's first and last pixel with anything, l > r: none */
    uint8_t  rim[SPR_W * SPR_W], ink[SPR_W * SPR_W];   /* each pixel's share of the rim and of the plane, 0..255 */
} sprite_t;
static CORE_BIG sprite_t s_spr[SPR_N];                 /* the UI task makes them, the moving layer reads them */
static uint32_t s_spr_frame;

/* how much of each pixel the pieces cover together: at SPR_SUB heights in a row, where each piece crosses it, the spans
 * joined where they overlap (the pieces do, at the wings' roots), then shared out over the pixels they pass */
static void spr_cover(float (*q)[2 * MK_PIECE], const uint8_t *pn, int np, uint8_t *out)
{
    static float acc[SPR_W];
    for (int j = 0; j < SPR_W; j++) {
        memset(acc, 0, sizeof acc);
        for (int k = 0; k < SPR_SUB; k++) {
            const float y = (float)j - 0.5f + ((float)k + 0.5f) / (float)SPR_SUB;
            float a[MK_POLYS], b[MK_POLYS];
            int ns = 0;
            for (int i = 0; i < np; i++) {
                float lo = 1e9f, hi = -1e9f;
                const int n = pn[i];
                for (int e = 0; e < n; e++) {
                    const int f = (e + 1) % n;
                    const float y0 = q[i][2 * e + 1], y1 = q[i][2 * f + 1];
                    if ((y0 <= y) == (y1 <= y)) continue;
                    const float x = q[i][2 * e] + (y - y0) * (q[i][2 * f] - q[i][2 * e]) / (y1 - y0);
                    if (x < lo) lo = x;
                    if (x > hi) hi = x;
                }
                if (hi > lo) {                         // kept in order of where they start
                    int at = ns++;
                    while (at > 0 && a[at - 1] > lo) {
                        a[at] = a[at - 1];
                        b[at] = b[at - 1];
                        at--;
                    }
                    a[at] = lo;
                    b[at] = hi;
                }
            }
            for (int i = 0; i < ns; i++) {
                float lo = a[i], hi = b[i];
                while (i + 1 < ns && a[i + 1] <= hi) {
                    i++;
                    if (b[i] > hi) hi = b[i];
                }
                lo = fmaxf(lo, -0.5f);
                hi = fminf(hi, (float)SPR_W - 0.5f);
                for (int x = (int)floorf(lo + 0.5f); x < SPR_W && (float)x - 0.5f < hi; x++) {
                    const float c = fminf(hi, (float)x + 0.5f) - fmaxf(lo, (float)x - 0.5f);
                    if (c > 0.0f) acc[x] += c;
                }
            }
        }
        for (int x = 0; x < SPR_W; x++) out[j * SPR_W + x] = (uint8_t)fminf(255.0f, acc[x] * (255.0f / (float)SPR_SUB) + 0.5f);
    }
}

static void spr_make(sprite_t *S, const shape_t *sh, float s, int head)
{
    static CORE_BIG mark_t t;                          // the UI task's alone
    shape_turn(&t, sh, (float)SPR_R, (float)SPR_R, (float)head, s);
    spr_cover(t.r, t.rn, t.np, S->rim);
    spr_cover(t.q, t.pn, t.np, S->ink);
    for (int j = 0; j < SPR_W; j++) {
        int l = SPR_W, r = -1;
        for (int x = 0; x < SPR_W; x++) {
            if (S->rim[j * SPR_W + x] | S->ink[j * SPR_W + x]) {
                if (l == SPR_W) l = x;
                r = x;
            }
        }
        S->l[j] = (int8_t)l;
        S->r[j] = (int8_t)r;
    }
    S->sh = sh;
    S->s = s;
    S->head = (int16_t)head;
}

/* the plane's picture: its own kept from the last frame, made again when it has turned past three quarters of a degree
 * (at a whole degree it went back and forth); a new one in a free place, or in the longest unwanted */
static int spr_for(uint32_t icao, const shape_t *sh, float s, float head, float x, float y)
{
    int k = -1, old = -1;
    for (int i = 0; i < SPR_N && k < 0; i++) {
        if (s_spr[i].icao == icao) k = i;
        else if (s_spr[i].seen != s_spr_frame && (old < 0 || s_spr[i].seen < s_spr[old].seen || !s_spr[i].icao)) old = i;
    }
    sprite_t *S;
    if (k >= 0) {
        S = &s_spr[k];
        if (fabsf(x - (float)S->x) > 0.6f) S->x = (int16_t)lroundf(x);
        if (fabsf(y - (float)S->y) > 0.6f) S->y = (int16_t)lroundf(y);
        const float d = fabsf(wrap360(head - (float)S->head + 180.0f) - 180.0f);
        if (S->sh != sh || S->s != s || d > 0.75f) spr_make(S, sh, s, (int)lroundf(head) % 360);
    } else {
        k = old >= 0 ? old : 0;                       // (never none: there are more than the spots)
        S = &s_spr[k];
        S->icao = icao;
        S->x = (int16_t)lroundf(x);
        S->y = (int16_t)lroundf(y);
        spr_make(S, sh, s, (int)lroundf(head) % 360);
    }
    S->seen = s_spr_frame;
    return k;
}

/* the picture in the band: the rim, then the plane over it, pixel by pixel */
static void spr_draw(canvas_t *cv, const sprite_t *S, int x0, int y0, uint32_t c, int a)
{
    const uint32_t ka = (uint32_t)(a + (a >> 7)), kr = (uint32_t)((al(0.95f) * a / 255) + ((al(0.95f) * a / 255) >> 7));
    for (int j = 0; j < SPR_W; j++) {
        if (S->l[j] > S->r[j]) continue;
        uint32_t *row = gfx_row(cv, y0 + j);
        if (!row) continue;
        const uint8_t *rr = S->rim + j * SPR_W, *ii = S->ink + j * SPR_W;
        const int i0 = imx(S->l[j], -x0), i1 = imn(S->r[j], GFX_PW - 1 - x0);
        for (int i = i0; i <= i1; i++) {
            uint32_t p = row[x0 + i];
            if (rr[i]) p = gfx_mix(p, C_BG0, ((uint32_t)(rr[i] + (rr[i] >> 7)) * kr) >> 8);
            if (ii[i]) p = gfx_mix(p, c, ((uint32_t)(ii[i] + (ii[i] >> 7)) * ka) >> 8);
            row[x0 + i] = p;
        }
    }
}

/* the rim, then the pieces: those in the band alone, with room for the rim's width and an edge's pixel */
static void shape_draw(canvas_t *cv, const mark_t *m)
{
    if (m->spr != NO_SPR) {
        spr_draw(cv, &s_spr[m->spr], m->sx, m->sy, m->col, m->a);
        return;
    }
    const int ra = (m->lines ? al(0.85f) : al(0.95f)) * m->a / 255;
    if (m->lines) {                                    // the dark rim under it, so it reads on the map: along the outline
        const float w = lw(2.0f);
        for (int k = 0; k < m->no; k++) {
            const int j = (k + 1) % m->no;
            float ax = m->o[2 * k], ay = m->o[2 * k + 1], bx = m->o[2 * j], by = m->o[2 * j + 1];
            if (!gfx_touches(cv, (int)(ay < by ? ay : by) - 4, (int)(ay < by ? by : ay) + 4)) continue;
            if (seg_in(m, &ax, &ay, &bx, &by)) gfx_line(cv, ax, ay, bx, by, w, C_BG0, ra);
        }
    } else {                                           // or the pieces pushed out, the same outside them
        for (int i = 0; i < m->np; i++) {
            if (m->rn[i] >= 3 && gfx_touches(cv, (int)m->qy0[i] - 3, (int)m->qy1[i] + 3)) gfx_poly(cv, m->r[i], m->rn[i], C_BG0, ra);
        }
    }
    for (int i = 0; i < m->np; i++) {
        if (m->pn[i] >= 3 && gfx_touches(cv, (int)m->qy0[i] - 3, (int)m->qy1[i] + 3)) gfx_poly(cv, m->q[i], m->pn[i], m->col, m->a);
    }
}

/* the kinds drawn from those pieces, and how big */
static const shape_t *shape_of(int kind, float *s)
{
    switch (kind) {
    case KIND_LIGHT:  *s = 7.0f * BS;  return &PROP;
    case KIND_GLIDER: *s = 10.0f * BS; return &GLIDER;
    case KIND_HEAVY:  *s = 11.0f * BS; return &JET;
    case KIND_BIZJET: *s = 7.5f * BS;  return &JET;
    case KIND_JET:
    case KIND_FAST:   *s = 9.0f * BS;  return &JET;
    default:          return NULL;
    }
}

/* the rest, drawn whole each band they are in: a helicopter, and the radar's own silhouettes */
static void plane_mark(canvas_t *cv, const plane_t *p, float x, float y, float head, uint32_t col, int a)
{
    if (!gfx_touches(cv, (int)(y - 14.0f * BS), (int)(y + 14.0f * BS))) return;
    const float S = BS;
    switch (p->kind) {
    case KIND_HELI: {                                  // its body and the rotor's two blades
        const float c = cosf(head * D2R), n = sinf(head * D2R);
        float e[24];
        for (int k = 0; k < 12; k++) {
            const float t = (float)k * 6.2831853f / 12.0f, px = cosf(t) * 3.0f * S, py = sinf(t) * 5.5f * S;
            e[2 * k] = x + px * c - py * n;
            e[2 * k + 1] = y + px * n + py * c;
        }
        for (int k = 0; k < 12; k++) {
            const int j = (k + 1) % 12;
            gfx_line(cv, e[2 * k], e[2 * k + 1], e[2 * j], e[2 * j + 1], 1.5f, C_BG0, al(0.9f) * a / 255);
        }
        gfx_poly(cv, e, 12, col, a);
        const float b[8] = { -.75f, 4, .75f, 4, .75f, 11, -.75f, 11 };
        float q[8];
        for (int k = 0; k < 4; k++) {
            q[2 * k] = x + (b[2 * k] * c - b[2 * k + 1] * n) * S;
            q[2 * k + 1] = y + (b[2 * k] * n + b[2 * k + 1] * c) * S;
        }
        gfx_poly(cv, q, 4, col, a);
        for (int s = -1; s <= 1; s += 2) {
            const float ax = -8.0f * S, ay = -6.0f * S * (float)s, bx = 8.0f * S, by = 6.0f * S * (float)s;
            gfx_line(cv, x + ax * c - ay * n, y + ax * n + ay * c, x + bx * c - by * n, y + bx * n + by * c, lw(1.5f), col, al(0.9f) * a / 255);
        }
        return;
    }
    default:                                           // a balloon, a drone, a car on the ground: the radar's own
        silhouette(cv, p->kind, x, y, head, 1.35f * S, C_BG0, al(0.85f) * a / 255);
        silhouette(cv, p->kind, x, y, head, S, col, a);
        return;
    }
}

/* --- where things are: the strips, the side view's marks --- */

typedef struct { int i, y, h, me; } row_t;

static int find(const ui_t *u, uint32_t icao)
{
    for (int i = 0; i < u->snap.n; i++) if (u->snap.p[i].icao == icao) return i;
    return -1;
}

/* the strips that fit: the picked plane on top, then the nearest as they were three seconds ago */
static int strip_rows(const ui_t *u, row_t *r)
{
    const plane_t *sel = sel_plane(u);
    int n = 0, y = L.strip_y;
    if (sel) {                                         // under the picked plane's instruments
        int sx, sy, sw, sh;
        bigsix_box(&sx, &sy, &sw, &sh);
        y = sy + sh + uu(8);
    }
    int ids[BIGR_STRIPS + 1], ni = 0;
    if (sel) ids[ni++] = (int)(sel - u->snap.p);
    for (int k = 0; k < u->bigr.nkeep && ni < BIGR_STRIPS; k++) {
        if (sel && u->bigr.keep[k] == sel->icao) continue;
        const int i = find(u, u->bigr.keep[k]);
        if (i >= 0) ids[ni++] = i;
    }
    for (int k = 0; k < ni && n < BIGR_STRIPS; k++) {
        const int me = sel && ids[k] == (int)(sel - u->snap.p);
        const int h = L.strip_h + (me ? L.strip_more : 0);
        if (y + h > L.strip_end) break;
        r[n++] = (row_t){ ids[k], y, h, me };
        y += h + L.strip_gap;
    }
    return n;
}

static float prof_y(int alt)
{
    const float third = (float)(L.pbot - L.ptop) / 3.0f;
    if (alt <= 10000) return (float)L.pbot - (float)imx(alt, 0) / 10000.0f * third;
    if (alt <= 25000) return (float)L.pbot - third - (float)(alt - 10000) / 15000.0f * third;
    return (float)L.pbot - 2.0f * third - (float)imn(alt - 25000, 20000) / 20000.0f * third;
}

static float prof_x(float d, float rk) { return (float)L.px + fminf(d, rk) / rk * (float)L.pw; }

/* a plane's mark on the side view. 0: none, it is past the range or has not said its height */
static int prof_at(const ui_t *u, const plane_t *p, float rk, float *x, float *y)
{
    if (!p->icao || !in_band(u, p) || (!p->ground && !p->has_alt)) return 0;
    float ex, ny;
    const float d = now_at(u, p, &ex, &ny);
    if (d > rk * 1.02f) return 0;
    *x = prof_x(d, rk);
    *y = p->ground ? (float)L.pgnd : prof_y((int)p->alt);
    return 1;
}

/* --- the weather's warning, the note of a newer version, the demo's card: where each is --- */

static int alert_text(const ui_t *u, char *t, int sz, int with_more)
{
    const int k = wx_alert_worst(&u->alert);
    if (k < 0) return -1;
    int more = 0;
    for (int i = 0; i < WXA_KINDS; i++) more += i != k && u->alert.level[i];
    if (more && with_more) snprintf(t, (size_t)sz, "%s +%d", alert_word(&u->alert, k), more);
    else snprintf(t, (size_t)sz, "%s", alert_word(&u->alert, k));
    return k;
}

/* the weather's warning on the top line, after the clock and the WiFi: its sign and its words, no box (the colour says it).
 * the box is where a finger takes it */
static int chip_box(const ui_t *u, box_t *b, char *t, int sz)
{
    const int k = alert_text(u, t, sz, 1);
    if (k < 0) return 0;
    const int x = L.col.x + uu(2) + tw(&FONT_MEDIUM, u->big.clock, 0) + uu(8) + uu(34), room = L.home.x - uu(6) - x;
    if (tw(&FONT_SMALL, t, 0) + uu(20) > room) alert_text(u, t, sz, 0);   // too long beside the clock: the worst alone
    *b = (box_t){ x, uu(8), imn(tw(&FONT_SMALL, t, 0) + uu(20), room), uu(24) };
    return 1;
}

static int note_box(const ui_t *u, box_t *b, char *t, int sz)
{
    if (!ui_update(u)) return 0;
    update_text(u, t, sz, 0);
    *b = (box_t){ uu(10), uu(72), tw(&FONT_SMALL, t, 0) + uu(20), uu(24) };   // under home's name and the source's lines
    return 1;
}

/* what a key or a turn just did, a while on the scope: a window lit (the mock's toast), right of home and up a little */
static int toast_box(const ui_t *u, box_t *b)
{
    if (!ui_until(u->toast_until, u->now) || !u->toast[0]) return 0;
    const int w = tw(&FONT_MEDIUM, u->toast, 0) + uu(36), h = uu(42);
    const int x = imn((int)lroundf((float)L.cx + (float)L.r * 0.16f), L.sw - uu(10) - w);
    *b = (box_t){ imx(x, uu(10)), (int)lroundf((float)L.cy - (float)L.r * 0.3f - (float)h / 2.0f), w, h };
    return 1;
}

static int demo_on(const ui_t *u) { return u->net.demo && !(ui_screen_name && !u->started); }

static box_t demo_card_box(void)
{
    const int w = uu(250), h = uu(UI_WIFI_PAGE ? 122 : 92);
    return (box_t){ L.cx - w / 2, L.cy + uu(18), w, h };
}

static box_t demo_button(void)
{
    const box_t d = demo_card_box();
    return (box_t){ L.cx - uu(90), d.y + d.h - uu(44), uu(180), uu(32) };
}

/* a corner key under a finger: a little more round it than the key, more above it than below (the mock's) */
static int key_in(const box_t *b, int x, int y)
{
    return x >= b->x - uu(4) && x < b->x + b->w + uu(4) && y >= b->y - uu(6) && y < b->y + b->h + uu(4);
}

/* the beam's looks, as SET's SWEEP has them on the big face (ui.h SWEEP_*): its name, and the key's small scope as it is,
 * its trail's degrees and light and its edge's (the mock's SWEEPS). DIM, set before 0.19, as SOFT dimmed */
typedef struct { const char *name; float tail, a, edge; } beam_look_t;

static const beam_look_t *beam_look(int sweep)
{
    static const beam_look_t B[SWEEPS] = { { "SOFT", 55, 0.3f, 0.75f }, { "DIM", 55, 0.15f, 0.4f }, { "OFF", 0, 0, 0 },
                                           { "MEDIUM", 45, 0.38f, 0.9f }, { "CLASSIC", 40, 0.42f, 1.0f } };
    return &B[sweep >= 0 && sweep < SWEEPS ? sweep : 0];
}

/* all four corners of a box in the glass, m from its edge */
static int box_in_glass(const box_t *b, int m)
{
    const float r = (float)(L.r - m), r2 = r * r;
    for (int i = 0; i < 4; i++) {
        const float dx = (float)(i & 1 ? b->x + b->w : b->x) - (float)L.cx, dy = (float)(i & 2 ? b->y + b->h : b->y) - (float)L.cy;
        if (dx * dx + dy * dy > r2) return 0;
    }
    return 1;
}

/* how much of the line from (x, y) by (dx, dy) is in the glass, R - 1 from its middle: 1 all of it */
static float in_glass(float x, float y, float dx, float dy)
{
    const float px = x - (float)L.cx, py = y - (float)L.cy, lim = (float)L.r - 1.0f;
    const float a = dx * dx + dy * dy, b = px * dx + py * dy, c = px * px + py * py - lim * lim;
    if (a < 1e-6f) return 1.0f;
    const float disc = b * b - a * c;
    if (disc < 0.0f) return 0.0f;
    return clampf((-b + sqrtf(disc)) / a, 0, 1);
}

/* --- once a frame, on the UI's own task: the planes on the scope and their labels, the strips' order --- */
void bigradar_frame(ui_t *u)
{
    lay();
    bigradar_t *b = &u->bigr;
    const sky_t *s = &u->snap;
    const float rk = range_km(&u->cfg), k = (float)L.r / rk, CX = (float)L.cx, CY = (float)L.cy;
    const float cu = cosf((float)u->cfg.up * D2R), su = sinf((float)u->cfg.up * D2R);
    const float rd = (float)L.r - 1.0f - 1.4f * BS;     // a trail's dots wholly in the glass
    if (turning(u)) b->turned_at = u->now | 1u;
    if (u->sel != b->sel_icao) {                       // a plane picked: the brackets close in on it from now
        b->sel_icao = u->sel;
        b->sel_at = u->now;
    }
    const plane_t *picked = sel_plane(u);
    if (picked) bigsix_step(u, picked);                // its instruments follow it
    else b->six.icao = 0;
    static CORE_BIG uint8_t idx[SKY_MAX];              // the UI task's alone
    static CORE_BIG float dd[SKY_MAX], ex[SKY_MAX], ny[SKY_MAX];
    int n = 0;
    for (int i = 0; i < s->n; i++) {                   // the planes in the glass, the nearest first: none on the ring
        const plane_t *p = &s->p[i];
        if (!p->icao || !in_band(u, p)) continue;
        const float d = now_at(u, p, &ex[i], &ny[i]);
        if (d > rk) continue;
        int j = n++;
        while (j > 0 && dd[j - 1] > d) {
            dd[j] = dd[j - 1];
            idx[j] = idx[j - 1];
            j--;
        }
        dd[j] = d;
        idx[j] = (uint8_t)i;
    }
    // the strips keep their places a while: rows that jump cannot be read
    if (!b->nkeep || u->now - b->kept_at >= 3000u) {
        b->kept_at = u->now;
        b->nkeep = 0;
        for (int j = 0; j < n; j++) b->keep[b->nkeep++] = s->p[idx[j]].icao;
    }
    // on the scope: the nearest that fit, the picked one always
    int m = imn(n, BIGR_SPOTS);
    for (int j = BIGR_SPOTS; j < n; j++) {
        if (s->p[idx[j]].icao == u->sel) idx[m - 1] = idx[j];
    }
    b->n = (uint8_t)m;
    const int glows = u->opt.sweep == SWEEP_MEDIUM || u->opt.sweep == SWEEP_CLASSIC;
    const uint32_t dim = faded_glass();
    s_spr_frame++;
    for (int j = 0; j < m; j++) {
        const int i = idx[j];
        const plane_t *p = &s->p[i];
        bigspot_t *sp = &b->s[j];
        sp->i = (uint8_t)i;
        sp->icao = p->icao;
        sp->x = CX + (ex[i] * cu - ny[i] * su) * k;
        sp->y = CY - (ex[i] * su + ny[i] * cu) * k;
        sp->head = wrap360(plane_track(s, p, u->now) - (float)u->cfg.up);
        sp->lw = 0;
        mark_t *mk = &s_mk[j];                         // what the moving layer draws of it, a band its share
        const uint32_t col = alt_colour(u, p);
        mk->lines = (uint8_t)plane_lost(u, p);
        float lit = 1.0f;
        if (glows && p->icao != u->sel) {
            /* MEDIUM and CLASSIC: a plane is a blip, as bright as the beam has just been over it, fading till the beam comes
             * round again: its bearing from the middle against the beam's. a fifteenth of a second ahead: the layer is on the
             * glass a little after it is made. (the mock's halo round it read on the 7" as a lens over each plane: gone) */
            const float ahead = 24000.0f / (float)beam_turn_ms(u);   // degrees: 4 at 6 s a turn
            const float since = wrap360(u->beam + ahead - atan2f(sp->x - CX, CY - sp->y) / D2R) / 360.0f;
            const float f = (1.0f - since) * (1.0f - since), lo = u->opt.sweep == SWEEP_CLASSIC ? 0.3f : 0.6f;
            lit = lo + (1.0f - lo) * f;
        }
        /* the light by its colour, towards the faded glass, not by seeing through it: its pieces overlap, and at less
         * than full light the overlaps showed, and the map through its wings */
        mk->col = lit < 1.0f ? mixc(dim, col, lit) : col;
        mk->a = (uint8_t)(mk->lines ? 140 : 255);
        const float ll = 0.5f + 0.5f * lit;           // its words fade half as far: they are what is read
        mk->ln = p->icao == u->sel ? C_FOCUS : mixc(dim, ink2(), ll);
        mk->lc = mixc(dim, col, ll);
        mk->no = mk->np = 0;
        mk->cut = 0;
        float size;
        const shape_t *sh = shape_of(p->kind, &size);
        mk->spr = NO_SPR;
        if (sh) {
            shape_prep(mk, sh, sp->x, sp->y, sp->head, size);
            if (!mk->cut && !mk->lines) {
                const int e = spr_for(p->icao, sh, size, sp->head, sp->x, sp->y);
                mk->spr = (uint8_t)e;
                mk->sx = (int16_t)(s_spr[e].x - SPR_R);
                mk->sy = (int16_t)(s_spr[e].y - SPR_R);
            }
        }
        mk->tn = 0;
        mk->ty0 = 1e9f;
        mk->ty1 = -1e9f;
        for (int t = 0; t < p->tn; t++) {              // the trail, older is fainter
            const float tex = p->tx[t] * 0.01f, tny = p->ty[t] * 0.01f;
            const float x = CX + (tex * cu - tny * su) * k, y = CY - (tex * su + tny * cu) * k;
            if ((x - CX) * (x - CX) + (y - CY) * (y - CY) > rd * rd) continue;
            mk->tx[mk->tn] = x;
            mk->ty[mk->tn] = y;
            mk->ta[mk->tn] = (uint8_t)al(0.12f + 0.5f * (float)t / (float)p->tn);
            mk->tn++;
            if (y < mk->ty0) mk->ty0 = y;
            if (y > mk->ty1) mk->ty1 = y;
        }
    }
    // each label beside its plane, in the glass and over no plane and no other label: right of it first, then left of it,
    // then over or under it. the picked one's first, and it has one always; none where there is no room: the strips name it
    static CORE_BIG box_t box[2 * BIGR_SPOTS];
    int nb = 0;
    for (int j = 0; j < m; j++) box[nb++] = (box_t){ (int)b->s[j].x - uu(9), (int)b->s[j].y - uu(9), uu(18), uu(18) };
    const int pad = uu(2), bh = 2 * FONT_LABEL.line_h + 2 * pad, o = uu(12);
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < m; j++) {
            bigspot_t *sp = &b->s[j];
            const plane_t *p = &s->p[sp->i];
            const int me = p->icao == u->sel;
            if (me != (pass == 0)) continue;
            char *l2 = s_mk[j].l2, t[16];                  // kept for the layer
            fmt_label(u, p, t, sizeof t);
            if (me && p->has_spd) snprintf(l2, sizeof s_mk[j].l2, "%s %dKT", t, (int)lroundf(p->gs));
            else snprintf(l2, sizeof s_mk[j].l2, "%s", t);
            const int bw = imx(tw(&FONT_LABEL, plane_name(p), 0), tw(&FONT_LABEL, l2, 0)) + 2 * pad;
            const int TRY[6][2] = { { o, -bh - uu(1) }, { o, uu(1) }, { -o - bw, -bh - uu(1) }, { -o - bw, uu(1) },
                                    { -bw / 2, -bh - uu(13) }, { -bw / 2, uu(13) } };
            int at = -1, inside = -1;
            for (int q = 0; q < 6 && at < 0; q++) {
                const box_t c = { (int)lroundf(sp->x) + TRY[q][0], (int)lroundf(sp->y) + TRY[q][1], bw, bh };
                if (!box_in_glass(&c, uu(5))) continue;
                if (inside < 0) inside = q;
                int hit = 0;
                for (int e = 0; e < nb && !hit; e++) {
                    hit = c.x < box[e].x + box[e].w && box[e].x < c.x + c.w && c.y < box[e].y + box[e].h && box[e].y < c.y + c.h;
                }
                if (!hit) at = q;
            }
            if (at < 0) {
                if (!me || inside < 0) continue;       // the picked one over another if it must
                at = inside;
            }
            sp->lx = (int16_t)((int)lroundf(sp->x) + TRY[at][0]);
            sp->ly = (int16_t)((int)lroundf(sp->y) + TRY[at][1]);
            sp->lw = (int16_t)bw;
            if (nb < 2 * BIGR_SPOTS) box[nb++] = (box_t){ sp->lx, sp->ly, bw, bh };
        }
    }
}

/* --- the background: the ground, the scope's glass with the map under it, the bezel round it --- */

/* the map's kinds in the theme's inks over the glass, as the mock's mapInTheme: the letters and the roads the mid ink (the
 * planes' words are the white ones, the low planes' the amber), the water, the small roads, a whisper of the woods; all a
 * step quieter (its MAP_VOICE), the planes and their words being what is read. the land, the towns and a name's halo:
 * the glass */
static void map_paint(const ui_t *u, uint32_t *col, uint16_t *a)
{
    for (int k = 0; k < 16; k++) {
        col[k] = 0;
        a[k] = 0;
    }
    const float soft = u->names == NAMES_THIN ? 0.21f : u->names == NAMES_BOLD ? 0.71f : 0.39f;
    /* SWEEP MEDIUM and CLASSIC: each kind as loud as its echo, and the panel's floor (ovl.c) puts out what is faint
     * first: the roads and the railways loud (metal, concrete, the cars), the water a mirror that sends little back.
     * the names as they are: they are read */
    const int echo = u->opt.sweep == SWEEP_MEDIUM || u->opt.sweep == SWEEP_CLASSIC;
#define SET(K, C, A) do { col[K] = (C); a[K] = (uint16_t)((A) * 0.8f * 256.0f); } while (0)
    SET(M_WATER, C_PRIM, echo ? 0.12f : 0.3f);
    SET(M_WOOD, C_PRIM, echo ? 0.06f : 0.045f);
    SET(M_GREEN, C_PRIM, echo ? 0.06f : 0.045f);
    SET(M_ROAD, C_PRIM, 0.14f);
    SET(M_MAJOR, C_DIM, echo ? 0.4f : 0.2f);
    SET(M_MOTOR, C_DIM, echo ? 0.6f : 0.34f);
    SET(M_RAIL, C_DIM, echo ? 0.55f : 0.3f);
    SET(M_BORDER, C_DIM, 0.45f);
    SET(M_TEXT, C_DIM, 0.8f);
    SET(M_AERO, C_DIM, 0.45f);
    SET(M_SOFT, C_DIM, soft);
#undef SET
}

static const map_t *scope_map(const ui_t *u)
{
    const map_t *m = u->map;
    if (!m || !m->ready || !m->tiles || !u->cfg.map || m->lat != mid_lat(u) || m->lon != mid_lon(u)) return NULL;
    int w, h, disc;
    ui_ground_size(&u->cfg, &w, &h, &disc);
    return m->w == w && m->h == h ? m : NULL;          // the look just changed: its map is still being made
}

/* the ground flat with a dot every 24 where the grid's lines crossed (a gradient bands on the panel's 16 bits); the scope's
 * glass flat too, the map on it; round it the bezel, a ring of the theme's own metal lit from the top left */
static void ground(const ui_t *u, canvas_t *cv)
{
    const int g = uu(24), g0 = uu(12), R = L.r, ro = L.r + L.bz, cx = L.cx, cy = L.cy;
    const map_t *m = scope_map(u);
    uint32_t mcol[16];
    uint16_t ma[16];
    float gk = 0, cu = 1, su = 0;
    int32_t du = 0, dv = 0, mu = 0, mv = 0;
    if (m) {                                           // which texel under a pixel: north up, a texel a pixel at its range
        map_paint(u, mcol, ma);
        gk = m->kpx / ((float)R / range_km(&u->cfg));
        cu = cosf((float)u->cfg.up * D2R);
        su = sinf((float)u->cfg.up * D2R);
        du = (int32_t)lroundf(cu * gk * 65536.0f);
        dv = (int32_t)lroundf(su * gk * 65536.0f);
        mu = m->w * 32768;
        mv = m->h * 32768;
    }
    const uint32_t bg = mixc(C_BG0, C_BG1, 0.35f), dot = blend(bg, C_PRIM, 41), glass = blend(bg, mixc(C_PANEL, C_GLASS, 0.35f), 236);
    const uint32_t m0 = mixc(C_PANEL, C_DIM, 0.33f), m1 = mixc(C_BG0, C_PANEL, 0.85f), m2 = mixc(C_BG0, C_PANEL, 0.35f);
    const float mk = 1.0f / (4.0f * (float)R);
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r;
        uint32_t *row = cv->px + r * GFX_PW;
        for (int x = 0; x < BW; x++) row[x] = bg | GFX_OPAQUE;
        if (y >= g0 && (y - g0) % g == 0) {
            for (int x = g0; x < BW; x += g) row[x] = dot | GFX_OPAQUE;
        }
        const int dy = y - cy;
        if (dy <= -ro || dy >= ro) continue;
        const int ho = (int)sqrtf((float)(ro * ro - dy * dy)), hi = dy > -R && dy < R ? (int)sqrtf((float)(R * R - dy * dy)) : -1;
        for (int side = 0; side < 2; side++) {          // the bezel's metal, left of the glass and right of it
            const int xa = imx(side ? cx + hi + 1 : cx - ho, 0), xb = imn(side ? cx + ho : cx - hi - 1, BW - 1);
            for (int x = xa; x <= xb; x++) {
                const float t = (float)(x - cx + dy + 2 * R) * mk;
                row[x] = (t <= 0.5f ? mixc(m0, m1, clampf(t * 2.0f, 0, 1)) : mixc(m1, m2, clampf(t * 2.0f - 1.0f, 0, 1))) | GFX_OPAQUE;
            }
        }
        if (hi < 0) continue;
        const int xa = cx - hi, xb = cx + hi;
        int32_t gu = 0, gv = 0;
        if (m) {
            const float right = (float)(xa - cx), up = (float)-dy;
            gu = mu + (int32_t)lroundf((right * cu + up * su) * gk * 65536.0f);
            gv = mv - (int32_t)lroundf((up * cu - right * su) * gk * 65536.0f);
        }
        for (int x = xa; x <= xb; x++, gu += du, gv += dv) {
            uint32_t c = glass;
            if (m) {
                const uint32_t iu = (uint32_t)(gu >> 16), iv = (uint32_t)(gv >> 16);
                if (iu < (uint32_t)m->w && iv < (uint32_t)m->h) {
                    const int kd = map_at(m, (int)iu, (int)iv);
                    if (ma[kd]) c = blend(c, mcol[kd], ma[kd]);
                }
            }
            row[x] = c | GFX_OPAQUE;
        }
    }
}

/* the rings' step: five to seven of them at round distances, in the person's unit */
static int ring_step(float ru)
{
    return ru <= 6.5f ? 1 : ru <= 12.5f ? 2 : ru <= 35.5f ? 5 : ru <= 70.5f ? 10 : ru <= 140.5f ? 20 : ru <= 175.5f ? 25 : ru <= 350.5f ? 50 : 100;
}

/* a screw that holds the bezel, as the instruments' cases have them (ui_bigsix.c): its shadow, its head lit from the top
 * left, its slot */
static void bezel_screw(canvas_t *cv, float x, float y, float r)
{
    if (!gfx_touches(cv, (int)(y - r) - 3, (int)(y + r) + 3)) return;
    gfx_disc(cv, x + r * 0.25f, y + r * 0.35f, r * 1.1f, 0x000208u, al(0.55f));
    // the head: the circles from (x0, y0, r0) to (x, y, r), the larger t whose circle goes through the pixel
    const float x0 = x - r * 0.35f, y0 = y - r * 0.35f, r0 = r * 0.1f, cdx = x - x0, cdy = y - y0, dr = r - r0;
    const float qa = cdx * cdx + cdy * cdy - dr * dr;
    for (int py = (int)floorf(y - r - 1.0f); py <= (int)ceilf(y + r + 1.0f); py++) {
        uint32_t *row = gfx_row(cv, py);
        if (!row) continue;
        for (int px = imx((int)floorf(x - r - 1.0f), 0); px <= imn((int)ceilf(x + r + 1.0f), GFX_PW - 1); px++) {
            const float dx = (float)px - x, dy = (float)py - y, cov = clampf(r + 0.5f - sqrtf(dx * dx + dy * dy), 0, 1);
            if (cov <= 0.0f) continue;
            const float ex = (float)px - x0, ey = (float)py - y0, b = ex * cdx + ey * cdy + r0 * dr, c = ex * ex + ey * ey - r0 * r0;
            const float disc = b * b - qa * c;
            float t = 1.0f;
            if (disc >= 0.0f && fabsf(qa) > 1e-4f) {     // the larger t whose circle's radius is not below 0 (ui_bigsix.c's)
                const float sq = sqrtf(disc), t1 = (b + sq) / qa, t2 = (b - sq) / qa, hi = fmaxf(t1, t2);
                t = clampf(r0 + hi * dr >= 0.0f ? hi : fminf(t1, t2), 0, 1);
            }
            const uint32_t col = t <= 0.6f ? mixc(0x9FB3CCu, 0x4A5D78u, t / 0.6f) : mixc(0x4A5D78u, 0x1B2638u, (t - 0.6f) / 0.4f);
            row[px] = gfx_mix(row[px], col, (uint32_t)(cov * 256.0f));   // (on the moving layer too: its coverage kept)
        }
    }
    const float c = cosf(0.5f) * r * 0.75f, s = sinf(0.5f) * r * 0.75f;
    gfx_line(cv, x - c, y - s, x + c, y + s, fmaxf(1.0f, r * 0.26f), 0x0B1220u, 255);
}

/* the rings at round distances and theirs down the 120 degree line, the bezel's edges and its screws, home, whose map
 * it is, the words in the scope's corners */
static void scope_still(const ui_t *u, canvas_t *cv, int has_map)
{
    const float C = (float)L.cx, Y = (float)L.cy, R = (float)L.r, ru = range_unit(u);
    char t[48], v[48];
    if (has_map) {                                     // whose map it is: its licence asks for that, and for the name to be read
        const int cw = tw(&FONT_SMALL, CREDIT, 0), cy = L.cy + L.r - uu(24);
        fill(cv, (int)lroundf(C - (float)cw / 2.0f) - uu(4), cy, cw + uu(8), uu(18), C_BG0, al(0.45f));
        txt(cv, &FONT_SMALL, CREDIT, C, (float)(cy + uu(14)), C_DIM, al(0.95f), T_CENTRE, 0);
    }
    const int step = ring_step(ru);
    for (int d = step; (float)d < ru - 0.01f; d += step) dash_ring(cv, C, Y, R * (float)d / ru, (float)uu(3), (float)uu(5), C_QUIET, al(0.65f));
    for (int d = step; (float)d < ru - 0.01f; d += step) {   // their distances, with a dark rim and no box
        const float r = R * (float)d / ru, x = C + sinf(120.0f * D2R) * r, y = Y - cosf(120.0f * D2R) * r;
        snprintf(v, sizeof v, "%d", d);
        rim_txt(cv, &FONT_SMALL, v, x, y + (float)uu(5), C_DIM, al(0.9f), T_CENTRE);
    }
    // the bezel (its metal is the ground's): the glass sits in it, the inner edge in shade at the top left
    if (gfx_touches(cv, L.cy - L.r - L.bz - 2, L.cy + L.r + L.bz + 2)) {
        const uint32_t e0 = C_BG0, e1 = mixc(C_PANEL, C_DIM, 0.4f);
        const float rb = R + (float)uu(1.5f);
        for (int d = 0; d < 360; d += 10) {
            const float a = ((float)d + 5.0f) * D2R, f = clampf((sinf(a) * rb - cosf(a) * rb + 2.0f * R) / (4.0f * R), 0, 1);
            gfx_arc(cv, C, Y, rb, (float)d, (float)(d + 10), lw(2.0f), mixc(e0, e1, f), 255);
        }
        gfx_ring(cv, C, Y, R, lw(1.5f), C_PRIM, al(0.9f));                       // the glass's edge: the range ring
        gfx_ring(cv, C, Y, R + (float)L.bz, 1.0f, C_PRIM, al(0.45f));             // the bezel's outer edge
    }
    gfx_ring(cv, C, Y, (float)uu(5), lw(1.5f), C_FOCUS, al(0.95f));               // home
    gfx_disc(cv, C, Y, 1.6f * BS, C_FOCUS, 255);
    if (!gfx_touches(cv, 0, uu(70))) return;
    // the top left: home, where the planes come from and how long ago, a line each. NORTH UP at the right, under the top line
    caps(home_name(u), t, sizeof t);
    const int room = uu(132);
    const font_t *nf = tw(&FONT_MEDIUM, t, 0) > room ? &FONT_SMALL : &FONT_MEDIUM;
    font_text_clip(cv, nf, uu(10), uu(26) - nf->ascent, t, ink2(), 255, room);
    int bad;
    char st[48];
    sky_status(u, st, sizeof st, &bad);
    const char *last = strrchr(st, ' ');
    if (bad || u->net.demo || !u->net.wifi || u->snap.status != SKY_OK || !last) {
        txt(cv, &FONT_SMALL, st, (float)uu(10), (float)uu(46), bad ? C_ALARM : C_QUIET, 255, T_LEFT, 0);
    } else {
        snprintf(v, sizeof v, "%.*s", (int)(last - st), st);
        txt(cv, &FONT_SMALL, v, (float)uu(10), (float)uu(46), C_QUIET, 255, T_LEFT, 0);
        snprintf(v, sizeof v, "%s AGO", last + 1);
        txt(cv, &FONT_SMALL, v, (float)uu(10), (float)uu(63), C_DIM, al(0.7f), T_LEFT, 0);
    }
    if (u->cfg.up) snprintf(v, sizeof v, "UP %03d" DEG, u->cfg.up);
    txt(cv, &FONT_SMALL, u->cfg.up ? v : "NORTH UP", (float)(L.sw - uu(10)), (float)uu(46), u->cfg.up ? ink2() : C_QUIET, 255, T_RIGHT, 0);
}

/* the scope's two corners under it, each clear of the bezel at a finger's size: the beam's key bottom left, its picture
 * the beam as it is; the range's - and + bottom right, each cut where it faces the round scope or the open */
static void corner_keys(const ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, L.less.y - uu(44), BH)) return;
    const int kr = L.more.x + L.more.w;
    char v[16], t[32];
    txt(cv, &FONT_SMALL, "RANGE", (float)kr, (float)(L.less.y - uu(26)), C_QUIET, 255, T_RIGHT, 0);
    range_value(range_unit(u), v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_SMALL, t, (float)kr, (float)(L.less.y - uu(9)), C_DIM, 255, T_RIGHT, 0);
    for (int k = 0; k < 2; k++) {
        const box_t *b = k ? &L.more : &L.less;
        const int on = ui_pressing(u) && u->t_hit == (k ? HIT_BIGR_MORE : HIT_BIGR_LESS);
        const int end = fabsf(range_step(u->cfg.range, k ? 1 : -1) - u->cfg.range) < 0.01f;   // at the end of the ranges: greyed
        plate(cv, b->x, b->y, b->w, b->h, uu(7), on, k ? K_BR : K_TL, 0, 0);
        const float mx = (float)b->x + (float)b->w / 2.0f - 0.5f, my = (float)b->y + (float)b->h / 2.0f - 0.5f;
        const uint32_t c = on ? C_FOCUS : icon_ink();
        const int a = end ? al(0.3f) : 255;
        gfx_line(cv, mx - (float)uu(7), my, mx + (float)uu(7), my, lw(2.0f), c, a);
        if (k) gfx_line(cv, mx, my - (float)uu(7), mx, my + (float)uu(7), lw(2.0f), c, a);
    }
    const box_t *b = &L.beam;
    const beam_look_t *s = beam_look(u->opt.sweep);
    const int on = ui_pressing(u) && u->t_hit == HIT_BIGR_BEAM;
    txt(cv, &FONT_SMALL, "BEAM", (float)b->x, (float)(b->y - uu(26)), C_QUIET, 255, T_LEFT, 0);
    txt(cv, &FONT_SMALL, s->name, (float)b->x, (float)(b->y - uu(9)), C_DIM, 255, T_LEFT, 0);
    plate(cv, b->x, b->y, b->w, b->h, uu(7), on, K_TR, 0, 0);
    const float ix = (float)b->x + (float)b->w / 2.0f - 0.5f, iy = (float)b->y + (float)b->h / 2.0f - 0.5f, ir = (float)uu(10);
    gfx_ring(cv, ix, iy, ir, 1.0f, C_QUIET, al(0.95f));
    if (s->tail <= 0.0f) return;
    float q[24];                                       // its trail to the edge at 45 degrees, a fan of eleven steps
    q[0] = ix;
    q[1] = iy;
    for (int i = 0; i <= 10; i++) {
        const float d = (45.0f - s->tail + s->tail * (float)i / 10.0f) * D2R;
        q[2 + 2 * i] = ix + sinf(d) * ir;
        q[3 + 2 * i] = iy - cosf(d) * ir;
    }
    gfx_poly(cv, q, 12, on ? C_FOCUS : icon_ink(), al(fminf(1.0f, s->a * 1.8f)));
    gfx_line(cv, ix, iy, ix + sinf(45.0f * D2R) * ir, iy - cosf(45.0f * D2R) * ir, lw(1.5f), ink2(), al(s->edge));
}

/* --- the column --- */

/* the way home: a house on a plate, its top right corner cut where it meets the open */
static void home_button(const ui_t *u, canvas_t *cv)
{
    const box_t *b = &L.home;
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    const int on = ui_pressing(u) && u->t_hit == HIT_DESK_HOME;
    plate(cv, b->x, b->y, b->w, b->h, uu(7), on, K_TR, 0, 0);
    /* the house the big face had before (ui_big.h big_home), on whole pixels: the mock's moved half a pixel blurred on
     * the panel. two pixels higher, the plate two shorter; the mock's door under its roof */
    const float x = (float)b->x, y = (float)b->y - (float)uu(2), w = lw(1.6f);
    const uint32_t c = on ? C_FOCUS : icon_ink();
    gfx_line(cv, x + uu(12), y + uu(20), x + uu(23), y + uu(9), w, c, 255);
    gfx_line(cv, x + uu(23), y + uu(9), x + uu(34), y + uu(20), w, c, 255);
    gfx_line(cv, x + uu(15), y + uu(17), x + uu(15), y + uu(29), w, c, 255);
    gfx_line(cv, x + uu(15), y + uu(29), x + uu(31), y + uu(29), w, c, 255);
    gfx_line(cv, x + uu(31), y + uu(29), x + uu(31), y + uu(17), w, c, 255);
    fill(cv, b->x + uu(23) - uu(2), b->y - uu(2) + uu(23), 2 * uu(2) + 1, uu(6), c, 255);
}

/* SET: a gear on a plate, its bottom right corner cut. the hole in its middle the plate's own paint there */
static void gear_button(const ui_t *u, canvas_t *cv)
{
    const box_t *b = &L.gear;
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    const int on = ui_pressing(u) && u->t_hit == HIT_GEAR;
    /* the gear the big face had before (ui_big.h big_gear), on whole pixels: the mock's moved half a pixel blurred */
    const float x = (float)(b->x + uu(23)), y = (float)(b->y + uu(17));
    const uint32_t back = plate(cv, b->x, b->y, b->w, b->h, uu(7), on, K_BR, x, y);
    const uint32_t c = on ? C_FOCUS : icon_ink();
    float o[16];                                       // the sixteen corners' inner eight, the teeth on them
    for (int k = 0; k < 8; k++) {
        const float a = (float)(2 * k + 1) / 16.0f * 6.2831853f;
        o[2 * k] = x + cosf(a) * 8.0f * BS;
        o[2 * k + 1] = y + sinf(a) * 8.0f * BS;
    }
    gfx_poly(cv, o, 8, c, 255);
    for (int k = 0; k < 8; k++) {
        const float a0 = (float)(2 * k - 1) / 16.0f * 6.2831853f, a1 = (float)(2 * k) / 16.0f * 6.2831853f,
                    a2 = (float)(2 * k + 1) / 16.0f * 6.2831853f;
        gfx_tri(cv, x + cosf(a0) * 7.0f * BS, y + sinf(a0) * 7.0f * BS, x + cosf(a1) * 10.0f * BS, y + sinf(a1) * 10.0f * BS,
                x + cosf(a2) * 7.0f * BS, y + sinf(a2) * 7.0f * BS, c, 255);
    }
    gfx_disc(cv, x, y, 3.5f * BS, back, 255);
}

/* the top line: the clock, the WiFi's bars beside it, the weather's warning after them */
static void column_top(const ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, 0, uu(36))) return;
    const int cw = txt(cv, &FONT_MEDIUM, u->big.clock, (float)(L.col.x + uu(2)), (float)uu(26), ink2(), 255, T_LEFT, 0);
    const int wx = L.col.x + uu(2) + cw + uu(8);
    for (int i = 0; i < 4; i++) {                      // the WiFi's bars, the ones it has not quieter
        const int h = (i + 1) * uu(4), on = i < u->big.bars;
        fill(cv, wx + i * uu(6), uu(26) - h, uu(4), h, on ? icon_ink() : C_QUIET, on ? 255 : al(0.5f));
    }
    box_t b;
    char t[24];
    if (!chip_box(u, &b, t, sizeof t)) return;
    const int lv = u->alert.level[wx_alert_worst(&u->alert)];
    const uint32_t c = alert_colour(lv);
    if (ui_pressing(u) && u->t_hit == HIT_ALERT) big_frame(cv, &b, uu(4), c, al(0.12f), al(0.35f));
    const float tx = (float)b.x + (float)uu(7), ty = (float)uu(20);
    gfx_tri(cv, tx, ty - (float)uu(7), tx + (float)uu(7), ty + (float)uu(5), tx - (float)uu(7), ty + (float)uu(5), c, 255);   // its sign
    txt(cv, &FONT_TINY, "!", tx, ty + (float)uu(4), C_BG0, 255, T_CENTRE, 0);
    font_text_clip(cv, &FONT_SMALL, b.x + uu(18), uu(26) - FONT_SMALL.ascent, t, c, 255, b.w - uu(20));
}

/* the side view: the planes by distance and height, in the three bands of height that are the legend, and the wind */
static void side_view(const ui_t *u, canvas_t *cv)
{
    const box_t *P = &L.prof;
    if (!gfx_touches(cv, P->y - 1, P->y + P->h + 1)) return;
    plate(cv, P->x, P->y, P->w, P->h, uu(8), 0, K_TL, 0, 0);
    static const char *const FT[4] = { "GND", "<10K", "<25K", "HIGH" };
    static const char *const MT[4] = { "GND", "<3KM", "<7.6KM", "HIGH" };
    const char *const *name = u->cfg.alt_unit == ALT_M ? MT : FT;
    const struct { int from, to, n; uint32_t c; } B[3] = { { 25000, 45000, 3, C_FOCUS }, { 10000, 25000, 2, C_PRIM }, { 0, 10000, 1, C_LOW } };
    const int room = uu(46) - uu(5) - uu(4), wl = P->x + P->w - uu(54), bands_to = P->x + P->w - uu(6);
    for (int k = 0; k < 3; k++) {
        const int y0 = (int)lroundf(prof_y(B[k].to)), y1 = (int)lroundf(prof_y(B[k].from));
        fill(cv, L.px, y0, bands_to - L.px, y1 - y0, B[k].c, 13);
        const font_t *f = tw(&FONT_SMALL, name[B[k].n], 0) > room ? &FONT_TINY : &FONT_SMALL;
        txt(cv, f, name[B[k].n], (float)(L.px - uu(5)), (float)(y0 + y1) / 2.0f + (float)uu(5), B[k].c, al(0.95f), T_RIGHT, 0);
        dash(cv, (float)L.px, (float)y1, (float)(L.px + L.pw), (float)y1, (float)uu(2), (float)uu(4), 1.0f, B[k].c, al(0.3f));
    }
    txt(cv, &FONT_SMALL, name[0], (float)(L.px - uu(5)), (float)(L.pgnd + uu(5)), C_DIM, al(0.95f), T_RIGHT, 0);
    fill(cv, L.px, L.pgnd + uu(4), L.pw, 1, C_DIM, al(0.55f));
    txt(cv, &FONT_SMALL, "SIDE VIEW", (float)(P->x + uu(10)), (float)(P->y + uu(19)), title_ink(), 255, T_LEFT, T_SPACED);
    const float rk = range_km(&u->cfg), ru = range_unit(u);
    char v[16], t[24];
    const float ay = (float)(P->y + P->h - uu(5));
    txt(cv, &FONT_SMALL, "0", (float)L.px, ay, C_DIM, al(0.8f), T_LEFT, 0);
    range_value(ru / 2.0f, v, sizeof v);
    txt(cv, &FONT_SMALL, v, (float)L.px + (float)L.pw / 2.0f, ay, C_DIM, al(0.8f), T_CENTRE, 0);
    range_value(ru, v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_SMALL, t, (float)(L.px + L.pw), ay, C_DIM, al(0.8f), T_RIGHT, 0);
    fill(cv, wl - uu(3), P->y + uu(8), 1, P->h - uu(16), C_QUIET, al(0.4f));    // the wind's own part
    txt(cv, &FONT_SMALL, "WIND", (float)(wl + uu(4)), (float)(P->y + uu(19)), title_ink(), 255, T_LEFT, T_SPACED);
    txt(cv, &FONT_SMALL, "KT", (float)(P->x + P->w - uu(27)), (float)(P->y + P->h - uu(6)), C_DIM, al(0.8f), T_CENTRE, 0);

    // the planes, the picked one last over the others
    enum { WINDS = 16 };
    float wy[WINDS];
    int walt[WINDS], wn = 0;
    uint16_t wdir[WINDS];
    uint8_t wkt[WINDS];
    const plane_t *sel = sel_plane(u);
    for (int q = 0; q <= u->snap.n; q++) {
        const plane_t *p = q < u->snap.n ? &u->snap.p[q] : sel;
        if (!p || (q < u->snap.n && p == sel)) continue;
        float x, y;
        if (!prof_at(u, p, rk, &x, &y)) continue;
        const int me = p == sel;
        const uint32_t col = alt_colour(u, p);
        if (p->tn > 1) {                               // where it came from: its tail, the height it had then from its climb
            const int k = imx(0, p->tn - 8);
            const float tx = p->tx[k] * 0.01f, ty = p->ty[k] * 0.01f;
            float ex, ny;
            now_at(u, p, &ex, &ny);
            const float path = sqrtf((ex - tx) * (ex - tx) + (ny - ty) * (ny - ty));
            const float mins = p->has_spd && p->gs > 30.0f ? path / (p->gs * 1.852f / 60.0f) : 0.0f;
            const int talt = imx(0, (int)p->alt - (int)((float)p->vrate * mins));
            gfx_line(cv, prof_x(sqrtf(tx * tx + ty * ty), rk), p->ground ? (float)L.pgnd : prof_y(talt), x, y, 1.0f, col, me ? al(0.9f) : al(0.45f));
        }
        if (!p->ground && p->sel_fl && p->has_alt && abs(p->sel_fl * 100 - (int)p->alt) > 250) {   // where it is going
            const float ys = prof_y(p->sel_fl * 100), xr = roundf(x);
            dash(cv, xr, y, xr, ys, (float)uu(2), (float)uu(3), 1.0f, col, me ? al(0.95f) : al(0.6f));
            gfx_line(cv, x - (float)uu(5), roundf(ys), x + (float)uu(5), roundf(ys), lw(1.5f), col, me ? al(0.95f) : al(0.6f));
            if (me) {
                fmt_height(u, p->sel_fl * 100, t, sizeof t);
                txt(cv, &FONT_SMALL, t, x + (float)uu(8), ys + (float)uu(5), ink2(), 255, T_LEFT, 0);
            }
        }
        if (!p->ground && p->vrate > 100) triangle(cv, x, y, 1, 4.5f * BS, col, 255);
        else if (!p->ground && p->vrate < -100) triangle(cv, x, y, 0, 4.5f * BS, col, 255);
        else diamond(cv, x, y, 4.0f * BS, col, 255);
        if (me) {                                      // the picked one in its yellow
            const int k = uu(7), xi = (int)lroundf(x), yi = (int)lroundf(y);
            const box_t sq = { xi - k, yi - k, 2 * k + 1, 2 * k + 1 };
            rect_line(cv, &sq, C_SEL, 255);
            const int right = x < (float)(L.px + L.pw - uu(70));
            txt(cv, &FONT_SMALL, plane_name(p), right ? x + (float)uu(11) : x - (float)uu(11), y - (float)uu(6), C_FOCUS, 255,
                right ? T_LEFT : T_RIGHT, 0);
        }
        if (p->wind_kt && p->has_alt && !p->ground) {  // the highest first; when full, a higher one takes the lowest's place
            int j = wn < WINDS ? wn++ : walt[WINDS - 1] < (int)p->alt ? WINDS - 1 : -1;
            if (j < 0) continue;
            while (j > 0 && walt[j - 1] < (int)p->alt) {
                wy[j] = wy[j - 1];
                walt[j] = walt[j - 1];
                wdir[j] = wdir[j - 1];
                wkt[j] = wkt[j - 1];
                j--;
            }
            wy[j] = prof_y((int)p->alt);
            walt[j] = (int)p->alt;
            wdir[j] = p->wind_dir;
            wkt[j] = p->wind_kt;
        }
    }
    // the wind up there, as the planes measure it: an arrow the way it blows, at each height a plane told it
    float last = -99.0f;
    const float wx = (float)(wl + uu(16));
    for (int j = 0; j < wn; j++) {
        if (wy[j] - last < (float)uu(13)) continue;
        last = wy[j];
        const float to = ((float)wdir[j] + 180.0f) * D2R, dx = sinf(to) * 7.0f * BS, dy = -cosf(to) * 7.0f * BS, hd = 5.0f * BS;
        gfx_line(cv, wx - dx, wy[j] - dy, wx + dx, wy[j] + dy, lw(1.5f), ink2(), al(0.9f));
        const float hx = wx + dx, hy = wy[j] + dy;
        gfx_tri(cv, hx, hy, hx - sinf(to - 0.5f) * hd, hy + cosf(to - 0.5f) * hd, hx - sinf(to + 0.5f) * hd, hy + cosf(to + 0.5f) * hd,
                ink2(), al(0.9f));
        snprintf(v, sizeof v, "%d", wkt[j]);
        txt(cv, &FONT_SMALL, v, wx + (float)uu(11), wy[j] + (float)uu(5), ink2(), al(0.9f), T_LEFT, 0);
    }
}

static void pair(canvas_t *cv, const char *n, const char *v, float x, float y)
{
    const int w = txt(cv, &FONT_SMALL, n, x, y, C_QUIET, 255, T_LEFT, 0);
    txt(cv, &FONT_SMALL, v, x + (float)w, y, ink2(), 255, T_LEFT, 0);
}

static void pair_right(canvas_t *cv, const char *n, const char *v, float right, float y)
{
    const int w = txt(cv, &FONT_SMALL, v, right, y, ink2(), 255, T_RIGHT, 0);
    txt(cv, &FONT_SMALL, n, right - (float)w, y, C_QUIET, 255, T_RIGHT, 0);
}

/* a plane's strip: its callsign, height and distance, what it is and where it goes; picked, what it says of itself */
static void strip(const ui_t *u, canvas_t *cv, const plane_t *p, const row_t *r)
{
    const int x = L.col.x, w = L.col.w, y = r->y, h = r->h;
    if (!gfx_touches(cv, y - 1, y + h + 1)) return;
    const uint32_t col = alt_colour(u, p);
    plate(cv, x, y, w, h, uu(7), r->me, K_TL, 0, 0);
    const float bx = (float)(x + uu(5)) + 1.5f * BS, by0 = (float)(y + uu(6)) + 2.0f * BS, by1 = (float)(y + h - uu(6)) - 2.0f * BS;
    gfx_line(cv, bx, by0, bx, by1, 4.0f * BS, col, 255);   // its height's colour, a bar with round ends
    gfx_disc(cv, bx, by0, 2.0f * BS, col, 255);
    gfx_disc(cv, bx, by1, 2.0f * BS, col, 255);
    const float c1 = (float)(x + uu(16)), c2 = (float)(x + uu(122)), right = (float)(x + w - uu(10));
    const float l1 = (float)(y + uu(21)), l2 = (float)(y + uu(34));
    char t[32], v[24];
    txt(cv, &FONT_MEDIUM, plane_name(p), c1, l1, r->me ? C_FOCUS : ink2(), 255, T_LEFT, 0);
    fmt_alt(u, p, t, sizeof t, 1);
    const int hw = txt(cv, &FONT_MEDIUM, t, c2, l1, col, 255, T_LEFT, 0);
    if (!p->ground && p->vrate > 100) triangle(cv, c2 + (float)(hw + uu(9)), (float)(y + uu(14)), 1, 4.5f * BS, col, 255);
    else if (!p->ground && p->vrate < -100) triangle(cv, c2 + (float)(hw + uu(9)), (float)(y + uu(14)), 0, 4.5f * BS, col, 255);
    float ex, ny;
    const float d = now_at(u, p, &ex, &ny) / unit_km(u->cfg.dist_unit);
    if (d < 10.0f) snprintf(v, sizeof v, "%.1f", (double)d);
    else snprintf(v, sizeof v, "%d", (int)lroundf(d));
    snprintf(t, sizeof t, " %s", unit_name(u->cfg.dist_unit));
    const int uw = txt(cv, &FONT_SMALL, t, right, l1, C_QUIET, 255, T_RIGHT, 0);
    txt(cv, &FONT_MEDIUM, v, right - (float)uw, l1, ink2(), 255, T_RIGHT, 0);
    const int a2 = al(0.75f);                          // the second line quieter: read after the first
    snprintf(t, sizeof t, "%s%s%s", p->type, p->type[0] && p->reg[0] ? " " : "", p->reg);
    txt(cv, &FONT_SMALL, t, c1, l2, C_DIM, a2, T_LEFT, 0);
    if (!p->ground && p->sel_fl && p->has_alt && abs(p->sel_fl * 100 - (int)p->alt) > 250) {
        const int tw0 = txt(cv, &FONT_SMALL, "TO ", c2, l2, C_DIM, a2, T_LEFT, 0);
        fmt_height(u, p->sel_fl * 100, v, sizeof v);
        txt(cv, &FONT_SMALL, v, c2 + (float)tw0, l2, ink2(), 255, T_LEFT, 0);
    } else if (p->has_spd) {
        snprintf(v, sizeof v, "%d KT", (int)lroundf(p->gs));
        txt(cv, &FONT_SMALL, v, c2, l2, C_DIM, a2, T_LEFT, 0);
    }
    const float brg = wrap360(atan2f(ex, ny) / D2R);
    snprintf(t, sizeof t, "%s %03d", compass8(brg), (int)lroundf(brg) % 360);
    txt(cv, &FONT_SMALL, t, right, l2, C_DIM, a2, T_RIGHT, 0);
    if (!r->me) return;
    sel_corners(cv, (float)x, (float)y, (float)(w - 1), (float)(h - 1), (float)uu(8), (float)uu(7));
    // the picked one: what the plane says of itself
    const float l3 = (float)(y + uu(51)), l4 = (float)(y + uu(67));
    if (p->squawk) snprintf(v, sizeof v, "%04u", (unsigned)p->squawk); else snprintf(v, sizeof v, "-");
    pair(cv, "SQUAWK ", v, c1, l3);
    if (p->ias && !p->ground) snprintf(v, sizeof v, "%u", (unsigned)p->ias); else snprintf(v, sizeof v, "-");
    pair(cv, "IAS ", v, c2, l3);
    if (p->has_spd) snprintf(v, sizeof v, "%d", (int)lroundf(p->gs)); else snprintf(v, sizeof v, "-");
    pair_right(cv, "GS ", v, right, l3);
    snprintf(v, sizeof v, "%03d", (int)lroundf(p->track) % 360);
    pair(cv, "TRK ", v, c1, l4);
    if (p->wind_kt) snprintf(v, sizeof v, "%03u/%u", (unsigned)(p->wind_dir % 360), (unsigned)p->wind_kt); else snprintf(v, sizeof v, "-");
    pair(cv, "WIND ", v, c2, l4);
    if (p->mach) snprintf(v, sizeof v, ".%02u", (unsigned)((p->mach + 5) / 10)); else snprintf(v, sizeof v, "-");
    pair_right(cv, p->mach ? "M" : "M ", v, right, l4);
}

static void strips(const ui_t *u, canvas_t *cv)
{
    row_t r[BIGR_STRIPS];
    const int n = strip_rows(u, r);
    for (int k = 0; k < n; k++) strip(u, cv, &u->snap.p[r[k].i], &r[k]);
    if (!gfx_touches(cv, BH - uu(30), BH)) return;
    const float rk = range_km(&u->cfg);
    int total = 0;
    for (int i = 0; i < u->snap.n; i++) {
        const plane_t *p = &u->snap.p[i];
        float ex, ny;
        if (p->icao && in_band(u, p) && now_at(u, p, &ex, &ny) <= rk) total++;
    }
    char t[24];
    const int w = txt(cv, &FONT_SMALL, "NEAREST ", (float)(L.col.x + uu(2)), (float)(BH - uu(14)), C_QUIET, 255, T_LEFT, 0);
    snprintf(t, sizeof t, "%d OF %d", n, total);
    txt(cv, &FONT_SMALL, t, (float)(L.col.x + uu(2) + w), (float)(BH - uu(14)), C_DIM, 255, T_LEFT, 0);
}

/* the note that the site has a newer version, and with no WiFi the demo's card under home */
static void cards(const ui_t *u, canvas_t *cv)
{
    box_t b;
    char t[32];
    if (note_box(u, &b, t, sizeof t) && gfx_touches(cv, b.y - 1, b.y + b.h + 1)) {
        const int pressed = ui_pressing(u) && u->t_hit == HIT_NEWS;
        plate(cv, b.x, b.y, b.w, b.h, uu(5), pressed, K_TL, 0, 0);
        txt(cv, &FONT_SMALL, t, (float)b.x + (float)b.w / 2.0f, (float)(b.y + uu(17)), C_FOCUS, 255, T_CENTRE, 0);
    }
    if (!demo_on(u)) return;
    const box_t d = demo_card_box();
    if (!gfx_touches(cv, d.y - 1, d.y + d.h + 1)) return;
    plate(cv, d.x, d.y, d.w, d.h, uu(8), 0, K_TL | K_BR, 0, 0);
    const float cx = (float)L.cx;
    txt(cv, &FONT_MEDIUM, "DEMO SKY", cx, (float)(d.y + uu(38)), C_FOCUS, 255, T_CENTRE, T_SPACED);   // (FONT_LARGE has figures, B, D, M alone)
    char why[64];
    if (!u->net.configured) snprintf(why, sizeof why, "NO WIFI SET UP");
    else if (u->net.why == WHY_PASSWORD) snprintf(why, sizeof why, "%s: WRONG PASSWORD?", u->net.ssid);
    else snprintf(why, sizeof why, "CAN'T SEE WIFI %s", u->net.ssid);
    if (gfx_touches(cv, d.y + uu(50), d.y + uu(72)))
        font_text_clip(cv, &FONT_SMALL, imx(d.x + uu(10), (int)cx - tw(&FONT_SMALL, why, 0) / 2), d.y + uu(66) - FONT_SMALL.ascent, why,
                       u->net.configured ? C_ALARM : C_DIM, 255, d.w - uu(20));
#if UI_WIFI_PAGE
    const box_t bt = demo_button();
    const int pressed = ui_pressing(u) && u->t_hit == HIT_WIFI;
    plate(cv, bt.x, bt.y, bt.w, bt.h, uu(6), pressed, K_TL, 0, 0);
    txt(cv, &FONT_SMALL, "SET UP WIFI", cx, (float)(bt.y + uu(21)), pressed ? C_FOCUS : ink2(), 255, T_CENTRE, T_SPACED);
#else
    txt(cv, &FONT_SMALL, "SEND WIFI FROM THE SITE", cx, (float)(d.y + d.h - uu(18)), ink2(), 255, T_CENTRE, 0);
#endif
}

/* what a key or a turn just did, a while on the scope: a lit plate, as the mock's toast */
static void radar_toast(const ui_t *u, canvas_t *cv)
{
    box_t b;
    if (!toast_box(u, &b) || !gfx_touches(cv, b.y - 1, b.y + b.h + 1)) return;
    plate(cv, b.x, b.y, b.w, b.h, uu(7), 1, K_TL | K_BR, 0, 0);
    txt(cv, &FONT_MEDIUM, u->toast, (float)(b.x + uu(18)), (float)(b.y + uu(28)), C_FOCUS, 255, T_LEFT, 0);
}

/* --- what moves: the compass on the bezel (it turns with a finger), the planes, their labels --- */

/* the heading card on the bezel: a tick a degree, longer each five and ten, none under the figures or the screws; N, E,
 * S and W and the tens in the middle of the metal, upright. the four screws are the card's: they turn with it, the
 * bezel a piece (screws standing still as the figures went round under them looked wrong on the 7") */
static void compass(const ui_t *u, canvas_t *cv)
{
    const float C = (float)L.cx, Y = (float)L.cy, R = (float)L.r, up = (float)u->cfg.up;
    if (!gfx_touches(cv, L.cy - L.r - L.bz, L.cy + L.r + L.bz)) return;
    const float r0 = R + (float)uu(2), r1 = R + (float)uu(4), r5 = R + (float)uu(5), r10 = R + (float)uu(7);
    const float st = sinf(D2R), ct = cosf(D2R);
    float s = sinf(-up * D2R), c = cosf(-up * D2R);    // a tick's way, turned a degree at a time
    for (int d = 0; d < 360; d++) {
        const float x0 = C + s * r0, y0 = Y - c * r0;
        const int m30 = d % 30, ten = d % 10 == 0, five = d % 5 == 0;
        const int under = five ? m30 == 0 : m30 <= 3 || m30 >= 27, m90 = d % 90;   // the figures, and the screws at 45 on the card
        if (!under && (m90 < 42 || m90 > 48)) {
            const float re = ten ? r10 : five ? r5 : r1, ye = Y - c * re;
            if (gfx_touches(cv, (int)fminf(y0, ye) - 2, (int)fmaxf(y0, ye) + 2))
                gfx_line(cv, x0, y0, C + s * re, ye, 1.0f, C_QUIET, five ? al(0.8f) : al(0.55f));
        }
        const float ns = s * ct + c * st, nc = c * ct - s * st;
        s = ns;
        c = nc;
    }
    const float rs = R + (float)(L.bz / 2 + uu(0.5f));
    for (int d = 45; d < 360; d += 90) {
        const float a = ((float)d - up) * D2R;
        bezel_screw(cv, C + sinf(a) * rs, Y - cosf(a) * rs, (float)uu(4.5f));
    }
    static const char *const NESW[4] = { "N", "E", "S", "W" };
    const float rm = R + (float)L.bz / 2.0f;
    for (int d = 0; d < 360; d += 30) {
        const float a = ((float)d - up) * D2R, x = C + sinf(a) * rm, y = Y - cosf(a) * rm;
        if (d % 90 == 0) {
            txt(cv, &FONT_MEDIUM, NESW[d / 90], x, y + (float)uu(7), C_DIM, al(0.95f), T_CENTRE, 0);
        } else {
            char t[8];
            snprintf(t, sizeof t, "%d", d / 10);
            txt(cv, &FONT_SMALL, t, x, y + (float)uu(5), C_DIM, al(0.72f), T_CENTRE, 0);
        }
    }
}

static void sweep(const ui_t *u, canvas_t *cv)       /* where the panel does not add it itself */
{
    if (u->opt.sweep == SWEEP_OFF) return;
    const float C = (float)L.cx, Y = (float)L.cy, r = (float)L.r - 1.0f, edge = u->beam;
    const int dim = u->opt.sweep == SWEEP_DIM, lv = sweep_bright(u->opt.sweep);
    const float ta = dim ? 30.0f : lv == 2 ? 192.0f : lv == 1 ? 144.0f : 77.0f;   // MEDIUM and CLASSIC brighter, as ovl.c's
    for (int i = 0; i < 11; i++) {                     // its trail, 55 degrees, fading behind it
        const float a0 = (edge - 55.0f + (float)i * 5.0f) * D2R, a1 = (edge - 50.0f + (float)i * 5.0f) * D2R;
        gfx_tri(cv, C, Y, C + sinf(a0) * r, Y - cosf(a0) * r, C + sinf(a1) * r, Y - cosf(a1) * r, C_PRIM, (int)((float)(i + 1) / 11.0f * ta));
    }
    gfx_line(cv, C, Y, C + sinf(edge * D2R) * r, Y - cosf(edge * D2R) * r, lw(1.5f), C_FOCUS, dim ? 90 : lv == 2 ? 255 : lv == 1 ? 235 : 191);
}

/* a finger on the scope: inside a ring under it and the range it zooms to. on the bezel it turns the card, which says so */
static void gesture(const ui_t *u, canvas_t *cv)
{
    if (!u->t_down || !u->t_moved || (u->t_turn != 1 && u->t_turn != 2)) return;
    const float C = (float)L.cx, Y = (float)L.cy;
    if (u->t_turn == 1) return;
    const float fx = GFX_PX((float)u->t_x), fy = GFX_PX((float)u->t_y), r = sqrtf((fx - C) * (fx - C) + (fy - Y) * (fy - Y));
    dash_ring(cv, C, Y, r, (float)uu(4), (float)uu(4), C_FOCUS, 220);
    char v[16], t[24];
    range_value(range_unit(u), v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_MEDIUM, t, fx, fy - (float)uu(26), C_FOCUS, 255, T_CENTRE, T_SHADOW);
}

static void scope_moving(const ui_t *u, canvas_t *cv)
{
    const bigradar_t *b = &u->bigr;
    const sky_t *s = &u->snap;
    const float k = (float)L.r / range_km(&u->cfg);
    for (int j = 0; j < b->n; j++) {                   // the trails (bigradar_frame): the dots in this band
        const bigspot_t *sp = &b->s[j];
        const mark_t *mk = &s_mk[j];
        if (s->p[sp->i].icao != sp->icao || !mk->tn || !gfx_touches(cv, (int)mk->ty0 - 4, (int)mk->ty1 + 4)) continue;
        for (int t = 0; t < mk->tn; t++) {
            if (gfx_touches(cv, (int)mk->ty[t] - 4, (int)mk->ty[t] + 4)) gfx_disc(cv, mk->tx[t], mk->ty[t], 1.4f * BS, mk->col, mk->ta[t]);
        }
    }
    const bigspot_t *pk = NULL;
    for (int j = 0; j < b->n; j++) if (b->s[j].icao == u->sel && s->p[b->s[j].i].icao == u->sel) pk = &b->s[j];
    if (pk) {                                          // the picked one: where it will be in a minute, and in two
        const plane_t *p = &s->p[pk->i];
        if (!p->ground && p->has_spd && p->gs > 1.0f) {
            const float v = p->gs * 1.852f / 60.0f * k, a = pk->head * D2R, sx = sinf(a), cy = -cosf(a);
            const float f = in_glass(pk->x, pk->y, sx * v * 2.0f, cy * v * 2.0f);   // as far as the glass goes
            if (f > 0.0f)
                dash(cv, pk->x, pk->y, pk->x + sx * v * 2.0f * f, pk->y + cy * v * 2.0f * f, (float)uu(4), (float)uu(4), 1.0f, C_FOCUS, al(0.8f));
            const float nx = cosf(a) * 4.0f * BS, nyy = sinf(a) * 4.0f * BS;
            for (int m = 1; m <= 2 && f * 2.0f >= (float)m; m++) {
                const float qx = pk->x + sx * v * (float)m, qy = pk->y + cy * v * (float)m;
                gfx_line(cv, qx - nx, qy - nyy, qx + nx, qy + nyy, 1.0f, C_FOCUS, al(0.8f));
                if (m == 1)                            // the second tick needs no words: it is as far again
                    rim_txt(cv, &FONT_SMALL, "1 MIN", qx + nx * 2.5f, qy + nyy * 2.5f + (float)uu(5), C_FOCUS, al(0.85f), nx >= 0 ? T_LEFT : T_RIGHT);
            }
        }
    }
    for (int j = b->n - 1; j >= 0; j--) {              // the farthest first, the nearest over them
        const bigspot_t *sp = &b->s[j];
        const plane_t *p = &s->p[sp->i];
        const mark_t *mk = &s_mk[j];
        if (p->icao != sp->icao) continue;
        if (!mk->no) plane_mark(cv, p, sp->x, sp->y, sp->head, mk->col, mk->a);
        else if (gfx_touches(cv, (int)sp->y - SPR_R - 1, (int)sp->y + SPR_R + 1)) shape_draw(cv, mk);
    }
    const int pad = uu(2), lh = FONT_LABEL.line_h, bh = 2 * lh + 2 * pad;
    for (int j = 0; j < b->n; j++) {                   // the labels over every plane: rimmed words, no box
        const bigspot_t *sp = &b->s[j];
        const plane_t *p = &s->p[sp->i];
        if (!sp->lw || p->icao != sp->icao) continue;
        if (!gfx_touches(cv, imn(sp->ly - uu(5), (int)sp->y) - 2, imx(sp->ly + bh + uu(5), (int)sp->y) + 2)) continue;
        const int me = p->icao == u->sel;
        const uint32_t col = s_mk[j].col;
        if (me) fill(cv, sp->lx - uu(3), sp->ly - uu(2), sp->lw + uu(6), bh + uu(4), C_BG0, al(0.55f));   // the picked one's shade
        const float nx = clampf(sp->x, (float)sp->lx, (float)(sp->lx + sp->lw)), nyy = clampf(sp->y, (float)sp->ly, (float)(sp->ly + bh));
        const float dx = nx - sp->x, dy = nyy - sp->y, dl = fmaxf(sqrtf(dx * dx + dy * dy), 1.0f);
        if (dl > (float)uu(11)) gfx_line(cv, sp->x + dx / dl * (float)uu(10), sp->y + dy / dl * (float)uu(10), nx, nyy, 1.0f, col, al(0.45f));
        const float x = (float)(sp->lx + pad), y1 = (float)(sp->ly + pad + lh - uu(3)), y2 = (float)(sp->ly + pad + 2 * lh - uu(3));
        rim_txt(cv, &FONT_LABEL, plane_name(p), x, y1, s_mk[j].ln, 255, T_LEFT);
        rim_txt(cv, &FONT_LABEL, s_mk[j].l2, x, y2, s_mk[j].lc, al(0.95f), T_LEFT);
        if (me) sel_corners(cv, (float)(sp->lx - uu(5)), (float)(sp->ly - uu(5)), (float)(sp->lw + uu(10)), (float)(bh + uu(10)), (float)uu(6), 0);
    }
    if (pk) {                                          // the picked one's brackets, closing in on it as it is picked
        const float close = fminf(1.0f, (float)(u->now - b->sel_at) / 260.0f), o = 1.0f - close;
        const float e = (float)uu(6), kk = (float)uu(15) + roundf(o * o * (float)uu(22)), w = lw(1.5f);
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                const float x = pk->x + (float)sx * kk, y = pk->y + (float)sy * kk;
                gfx_line(cv, x, pk->y + (float)sy * (kk - e), x, y, w, C_SEL, 255);
                gfx_line(cv, x, y, pk->x + (float)sx * (kk - e), y, w, C_SEL, 255);
            }
        }
    }
    gesture(u, cv);
}

/* --- the strips --- */
void bigradar_draw(ui_t *u, canvas_t *cv)
{
    lay();
#if RADAR_OVERLAY
    const int bg_only = cv->layer == UI_LAYER_BG;
#else
    const int bg_only = 0;
#endif
    canvas_t g = *cv;
    g.glass = 1;
    ground(u, &g);
    ui_lap(u, cv, 1);
    scope_still(u, &g, scope_map(u) != NULL);
    corner_keys(u, &g);
    if (!bg_only) {
        sweep(u, &g);
        compass(u, &g);
        scope_moving(u, &g);
    } else if (!turning(u)) {
        compass(u, &g);                                // still: the background's, the moving layer light
    }
    ui_lap(u, cv, 3);
    column_top(u, &g);
    home_button(u, &g);
    const plane_t *sel = sel_plane(u);
    if (sel) bigsix_still(u, &g, sel);                 // a plane picked: its instruments where the side view was
    else side_view(u, &g);
    strips(u, &g);
    gear_button(u, &g);
    cards(u, &g);
    radar_toast(u, &g);
    if (sel && !bg_only) bigsix_moving(u, &g);
}

#if RADAR_OVERLAY
void bigradar_top(ui_t *u, canvas_t *cv)
{
    lay();
    canvas_t g = *cv;
    g.glass = 1;
    // the compass while a finger turns it, and a while after: till the background drawn since has it
    if (turning(u) || (u->bigr.turned_at && u->now - u->bigr.turned_at < 2500u)) compass(u, &g);
    if (turning(u)) {                                  // the ring alone, every pass: the planes catch up when it lets go
        gesture(u, &g);
        return;
    }
    scope_moving(u, &g);
    if (sel_plane(u)) bigsix_moving(u, &g);
}

void bigradar_top_info(const ui_t *u, ui_top_t *t)
{
    lay();
    memset(t, 0, sizeof *t);
    t->beam = u->opt.sweep != SWEEP_OFF;               // the panel's own sweep
    t->cx = L.cx;
    t->cy = L.cy;
    t->r = L.r;
    t->prim = u->opt.sweep == SWEEP_DIM ? gfx_scale(C_PRIM, SWEEP_DIM_K) : C_PRIM;
    t->focus = u->opt.sweep == SWEEP_DIM ? gfx_scale(C_FOCUS, SWEEP_DIM_K) : C_FOCUS;
    t->bright = sweep_bright(u->opt.sweep);
    /* SWEEP MEDIUM and CLASSIC: the map faint where the beam has not been for a while and lit as it passes, the mock's
     * (its map at 0.7 and 0.3 away from the beam). the panel's fill does it, every frame: towards the glass the
     * background lays (scope_still's), so the glass stays as it is and what is on it fades */
    t->fade = u->opt.sweep == SWEEP_CLASSIC ? 6 : u->opt.sweep == SWEEP_MEDIUM ? 2 : 0;   // a quarter of it left, three quarters
    t->glass = faded_glass();
    t->floor = u->opt.sweep == SWEEP_CLASSIC ? 2 : u->opt.sweep == SWEEP_MEDIUM ? 1 : 0;   // the map's afterglow by its echo
    t->turn_ms = beam_turn_ms(u);
    t->clip_x = GFX_PW;
    t->any = 1;
    t->ring_only = turning(u);
    // what stands over the scope, drawn on the background: nothing moving shows in it
#define HOLE(X, Y, W, H) do { if (t->holes < 4) { const int k_ = t->holes++; t->hx0[k_] = (X); t->hy0[k_] = (Y); \
                                                  t->hx1[k_] = (X) + (W); t->hy1[k_] = (Y) + (H); } } while (0)
    box_t b;
    char s[32];
    if (toast_box(u, &b)) HOLE(b.x, b.y, b.w, b.h);
    if (note_box(u, &b, s, sizeof s)) HOLE(b.x, b.y, b.w, b.h);
    if (demo_on(u)) {
        const box_t d = demo_card_box();
        HOLE(d.x, d.y, d.w, d.h);
    }
#undef HOLE
    t->x0 = 0;
    t->y0 = 0;
    t->x1 = sel_plane(u) ? GFX_PW : imn(L.col.x, GFX_PW);   // the picked plane's instruments move too
    t->y1 = GFX_PH;
}
#endif

/* --- taps: the layout's pixels as the touch has them, on the glass's --- */
int bigradar_hit(const ui_t *u, int x, int y)
{
    lay();
    const int gx = (int)GFX_PX((float)x), gy = (int)GFX_PX((float)y);
    box_t b;
    char t[32];
    if (inb(&L.home, gx, gy, uu(6))) return HIT_DESK_HOME;
    if (inb(&L.gear, gx, gy, uu(6))) return HIT_GEAR;
    if (key_in(&L.beam, gx, gy)) return HIT_BIGR_BEAM;
    if (key_in(&L.less, gx, gy)) return HIT_BIGR_LESS;
    if (key_in(&L.more, gx, gy)) return HIT_BIGR_MORE;
    if (chip_box(u, &b, t, sizeof t) && inb(&b, gx, gy, uu(4))) return HIT_ALERT;
    if (note_box(u, &b, t, sizeof t) && inb(&b, gx, gy, uu(4))) return HIT_NEWS;
#if UI_WIFI_PAGE
    if (demo_on(u)) {
        b = demo_button();
        if (inb(&b, gx, gy, uu(8))) return HIT_WIFI;
    }
#endif
    row_t r[BIGR_STRIPS];
    const int n = strip_rows(u, r);
    for (int k = 0; k < n; k++)
        if (gx >= L.col.x && gx < L.col.x + L.col.w && gy >= r[k].y && gy < r[k].y + r[k].h) return HIT_ROW + k;
    const int dx = gx - L.cx, dy = gy - L.cy, rr = L.r + L.bz;
    if (dx * dx + dy * dy <= rr * rr) return HIT_SCOPE;
    return HIT_SIDE;
}

int bigradar_act(ui_t *u, int hit, int x, int y)
{
    lay();
    const float gx = GFX_PX((float)x), gy = GFX_PX((float)y);
    uint32_t pick = 0;
    if (hit >= HIT_ROW && hit < HIT_ROW + BIGR_STRIPS) {   // a strip: its plane, or let go again
        row_t r[BIGR_STRIPS];
        const int n = strip_rows(u, r), k = hit - HIT_ROW;
        if (k >= n) return 1;
        const uint32_t icao = u->snap.p[r[k].i].icao;
        pick = icao == u->sel ? 0 : icao;
    } else if (hit == HIT_SCOPE) {                     // the plane nearest the finger on the scope, or none
        float best = (float)(uu(22) * uu(22));
        for (int j = 0; j < u->bigr.n; j++) {
            const bigspot_t *sp = &u->bigr.s[j];
            const float d = (sp->x - gx) * (sp->x - gx) + (sp->y - gy) * (sp->y - gy);
            if (d < best && u->snap.p[sp->i].icao == sp->icao) {
                best = d;
                pick = sp->icao;
            }
        }
    } else if (hit == HIT_SIDE && sel_plane(u)) {     // its instruments, or anything not a plane or a strip: let go
        pick = 0;
    } else if (hit == HIT_SIDE) {                      // on the side view, or none
        const float rk = range_km(&u->cfg);
        float best = (float)(uu(12) * uu(12));
        for (int i = 0; i < u->snap.n; i++) {
            const plane_t *p = &u->snap.p[i];
            float px, py;
            if (!prof_at(u, p, rk, &px, &py)) continue;
            const float d = (px - gx) * (px - gx) + (py - gy) * (py - gy);
            if (d < best) {
                best = d;
                pick = p->icao;
            }
        }
    } else {
        return 0;
    }
    u->sel = pick;
    u->picked++;
    u->bigr.kept_at = u->now - 3000u;                  // the strips sorted again at once, the picked one on top
    return 1;
}

#endif
