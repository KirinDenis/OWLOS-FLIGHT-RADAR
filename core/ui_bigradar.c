/* the big face's radar (0.19): the S3 boards with an RGB panel of 800x480 and more (config.h RADAR_BIG), the radar's
 * look. the mock's (radar-big-mock, big.js): the scope as tall as the glass on the left, home in its middle and the map
 * of home under it in the theme's colours; on the right a column, the clock and the WiFi at its top, the side view (the
 * planes by distance and height, and the wind as they measure it up there), and a strip for each of the nearest, the
 * picked one's grown by what the plane says of itself. drawn in the glass's own pixels, uu() the mock's u().
 * on the boards with the moving layer (RADAR_OVERLAY) the background is drawn on the other core from a copy of ui_t: it
 * has the glass, the map, the rings, the compass round the scope, the corners and the column, all of it from the planes
 * as the copy has them. the planes on the scope and their labels are the moving layer's, placed once a frame here
 * (bigradar_frame, ui.h bigradar_t), and the compass while a finger turns it; the panel adds the sweep itself.
 * elsewhere it is all drawn in one. a picked plane's instruments, where the side view is, come next (the mock's six.js) */
#include "ui_big.h"

#if RADAR_BIG

#define LUT_N (BIGR_R * BIGR_R / 64 + 2)

static CORE_BIG struct {                              /* (all of this file's own in PSRAM where the UI is: the internal RAM is short) */
    int     ready;
    int     sc, r, sq;                                 /* the scope's middle (x and y), its range ring, its square */
    box_t   col, prof, home, gear;                     /* the column right of it, the side view, the way home, the gear */
    int     px, pw, ptop, pbot, pgnd;                  /* the side view's plot: its left and width, its top, bottom, ground */
    int     strip_y, strip_h, strip_gap, strip_more, strip_end;
    uint8_t lut[LUT_N];                                /* how far out on the scope, 255 the ring, by the distance squared / 64 */
} L;

static void lay(void)
{
    if (L.ready) return;
    L.sc = BH / 2;
    L.r = BIGR_R;
    L.sq = BH;
    const int cx = L.sq + uu(16);
    L.col = (box_t){ cx, 0, BW - cx - uu(8), BH };
    L.prof = (box_t){ cx, uu(40), L.col.w, uu(150) };
    bigsix_lay(cx, uu(40), L.col.w);                  // a picked plane's instruments take the side view's place
    L.px = cx + uu(46);
    L.pw = L.col.w - uu(46) - uu(50);
    L.ptop = L.prof.y + uu(24);
    L.pbot = L.prof.y + L.prof.h - uu(30);
    L.pgnd = L.prof.y + L.prof.h - uu(24);
    L.strip_y = L.prof.y + L.prof.h + uu(8);
    L.strip_h = uu(37);
    L.strip_gap = uu(3);
    L.strip_more = uu(34);
    L.strip_end = BH - uu(42);
    L.home = (box_t){ BW - uu(52), uu(4), uu(46), uu(38) };
    L.gear = (box_t){ BW - uu(52), BH - uu(38), uu(46), uu(34) };
    for (int i = 0; i < LUT_N; i++) {
        const float d = sqrtf((float)i * 64.0f + 32.0f) / (float)L.r;
        L.lut[i] = (uint8_t)(clampf(d, 0, 1) * 255.0f);
    }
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

/* a box with its corners cut, the glass in it (ui_big.h, the weather's too) */
static void panel(canvas_t *cv, int x, int y, int w, int h, int c, int lit_up) { big_panel(cv, x, y, w, h, c, lit_up); }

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
typedef struct {
    float    o[2 * MK_PTS];                            /* the outline, turned and in place: a see-through one's dark rim */
    float    q[MK_POLYS][16];                          /* the convex pieces the fill takes */
    float    r[MK_POLYS][24];                          /* the same pushed out by half the rim's width: the dark rim, under them */
    float    qy0[MK_POLYS], qy1[MK_POLYS];             /* the rows each piece is in */
    uint8_t  no, np, pn[MK_POLYS], rn[MK_POLYS];       /* the outline's points, the pieces, each one's points, pushed out. no 0: plane_mark */
    uint8_t  lines;                                    /* the rim drawn along the outline: a lost one's pieces see through, the map under them */
    uint8_t  a, tn, glow;                              /* its light (less when lost); the trail's dots on the glass; the light
                                                        * SWEEP CLASSIC leaves it as the beam goes on, its label's too. 0: unseen */
    uint32_t col;                                      /* its height's colour */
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

static void shape_prep(mark_t *m, const shape_t *sh, float x, float y, float head, float s)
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

/* the rim, then the pieces: those in the band alone, with room for the rim's width and an edge's pixel */
static void shape_draw(canvas_t *cv, const mark_t *m)
{
    const int ra = (m->lines ? al(0.85f) : al(0.95f)) * m->a / 255;
    if (m->lines) {                                    // the dark rim under it, so it reads on the map: along the outline
        const float w = lw(2.0f);
        for (int k = 0; k < m->no; k++) {
            const int j = (k + 1) % m->no;
            const float ya = m->o[2 * k + 1], yb = m->o[2 * j + 1];
            if (!gfx_touches(cv, (int)(ya < yb ? ya : yb) - 4, (int)(ya < yb ? yb : ya) + 4)) continue;
            gfx_line(cv, m->o[2 * k], ya, m->o[2 * j], yb, w, C_BG0, ra);
        }
    } else {                                           // or the pieces pushed out, the same outside them
        for (int i = 0; i < m->np; i++) {
            if (gfx_touches(cv, (int)m->qy0[i] - 3, (int)m->qy1[i] + 3)) gfx_poly(cv, m->r[i], m->rn[i], C_BG0, ra);
        }
    }
    for (int i = 0; i < m->np; i++) {
        if (gfx_touches(cv, (int)m->qy0[i] - 3, (int)m->qy1[i] + 3)) gfx_poly(cv, m->q[i], m->pn[i], m->col, m->a);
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

static int chip_box(const ui_t *u, box_t *b, char *t, int sz)
{
    const int k = alert_text(u, t, sz, 1);
    if (k < 0) return 0;
    const int x = L.col.x + uu(2) + tw(&FONT_MEDIUM, u->big.clock, 0) + uu(8) + uu(34), room = L.home.x - uu(6) - x;
    if (tw(&FONT_SMALL, t, 0) + uu(30) > room) alert_text(u, t, sz, 0);   // too long beside the clock: the worst alone
    *b = (box_t){ x, uu(9), imn(tw(&FONT_SMALL, t, 0) + uu(30), room), uu(22) };
    return 1;
}

static int note_box(const ui_t *u, box_t *b, char *t, int sz)
{
    if (!ui_update(u)) return 0;
    update_text(u, t, sz, 0);
    *b = (box_t){ uu(8), uu(54), tw(&FONT_SMALL, t, 0) + uu(20), uu(22) };
    return 1;
}

static int demo_on(const ui_t *u) { return u->net.demo && !(ui_screen_name && !u->started); }

static box_t demo_card_box(void)
{
    const int w = uu(250), h = uu(UI_WIFI_PAGE ? 122 : 92);
    return (box_t){ L.sc - w / 2, L.sc + uu(18), w, h };
}

static box_t demo_button(void)
{
    const box_t d = demo_card_box();
    return (box_t){ L.sc - uu(90), d.y + d.h - uu(44), uu(180), uu(32) };
}

/* --- once a frame, on the UI's own task: the planes on the scope and their labels, the strips' order --- */
void bigradar_frame(ui_t *u)
{
    lay();
    bigradar_t *b = &u->bigr;
    const sky_t *s = &u->snap;
    const float rk = range_km(&u->cfg), k = (float)L.r / rk, C = (float)L.sc;
    const float cu = cosf((float)u->cfg.up * D2R), su = sinf((float)u->cfg.up * D2R), rr = (float)(L.r + 1);
    if (turning(u)) b->turned_at = u->now | 1u;
    const plane_t *picked = sel_plane(u);
    if (picked) bigsix_step(u, picked);                // its instruments follow it
    else b->six.icao = 0;
    static CORE_BIG uint8_t idx[SKY_MAX];              // the UI task's alone
    static CORE_BIG float dd[SKY_MAX], ex[SKY_MAX], ny[SKY_MAX];
    int n = 0;
    for (int i = 0; i < s->n; i++) {                   // the planes in range, the nearest first
        const plane_t *p = &s->p[i];
        if (!p->icao || !in_band(u, p)) continue;
        const float d = now_at(u, p, &ex[i], &ny[i]);
        if (d > rk + 2.0f) continue;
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
        for (int j = 0; j < n; j++) if (dd[j] <= rk) b->keep[b->nkeep++] = s->p[idx[j]].icao;
    }
    // on the scope: the nearest that fit, the picked one always
    int m = imn(n, BIGR_SPOTS);
    for (int j = BIGR_SPOTS; j < n; j++) {
        if (s->p[idx[j]].icao == u->sel) idx[m - 1] = idx[j];
    }
    b->n = (uint8_t)m;
    for (int j = 0; j < m; j++) {
        const int i = idx[j];
        const plane_t *p = &s->p[i];
        bigspot_t *sp = &b->s[j];
        sp->i = (uint8_t)i;
        sp->icao = p->icao;
        sp->x = C + (ex[i] * cu - ny[i] * su) * k;
        sp->y = C - (ex[i] * su + ny[i] * cu) * k;
        sp->head = wrap360(plane_track(s, p, u->now) - (float)u->cfg.up);
        sp->lw = 0;
        mark_t *mk = &s_mk[j];                         // what the moving layer draws of it, a band its share
        mk->col = alt_colour(u, p);
        // SWEEP CLASSIC: lit as the beam passed it, fading (ui_big.h sweep_glow). the picked one is always seen
        const float glow = p->icao == u->sel ? 1.0f : sweep_glow(u->opt.sweep, wrap360(u->beam - atan2f(sp->x - C, C - sp->y) / D2R));
        mk->glow = (uint8_t)lroundf(glow * 255.0f);
        mk->lines = (uint8_t)plane_lost(u, p);
        mk->a = (uint8_t)lroundf((mk->lines ? 140.0f : 255.0f) * glow);
        mk->no = mk->np = 0;
        float size;
        const shape_t *sh = shape_of(p->kind, &size);
        if (sh) shape_prep(mk, sh, sp->x, sp->y, sp->head, size);
        mk->tn = 0;
        mk->ty0 = 1e9f;
        mk->ty1 = -1e9f;
        for (int t = 0; t < p->tn; t++) {              // the trail, older is fainter
            const float tex = p->tx[t] * 0.01f, tny = p->ty[t] * 0.01f;
            const float x = C + (tex * cu - tny * su) * k, y = C - (tex * su + tny * cu) * k;
            if ((x - C) * (x - C) + (y - C) * (y - C) > rr * rr) continue;
            mk->tx[mk->tn] = x;
            mk->ty[mk->tn] = y;
            mk->ta[mk->tn] = (uint8_t)lroundf((float)al(0.12f + 0.5f * (float)t / (float)p->tn) * glow);
            mk->tn++;
            if (y < mk->ty0) mk->ty0 = y;
            if (y > mk->ty1) mk->ty1 = y;
        }
    }
    // each label where it covers no plane and no other label, the picked one's first; none where there is no room: the
    // strips name it
    static CORE_BIG box_t box[2 * BIGR_SPOTS];
    int nb = 0;
    for (int j = 0; j < m; j++) box[nb++] = (box_t){ (int)b->s[j].x - uu(9), (int)b->s[j].y - uu(9), uu(18), uu(18) };
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < m; j++) {
            bigspot_t *sp = &b->s[j];
            const plane_t *p = &s->p[sp->i];
            const int me = p->icao == u->sel;
            if (me != (pass == 0)) continue;
            char *l2 = s_mk[j].l2, t[16];                  // kept for the layer
            fmt_label(u, p, t, sizeof t);
            if (me && p->has_spd) snprintf(l2, sizeof s_mk[j].l2, "%s  %d KT", t, (int)lroundf(p->gs));
            else snprintf(l2, sizeof s_mk[j].l2, "%s", t);
            const int bw = imx(tw(&FONT_SMALL, plane_name(p), 0), tw(&FONT_SMALL, l2, 0)) + uu(8), bh = uu(36), o = uu(16);
            const int TRY[6][2] = { { o, -bh - uu(4) }, { o, uu(4) }, { -o - bw, -bh - uu(4) }, { -o - bw, uu(4) },
                                    { -bw / 2, -bh - uu(18) }, { -bw / 2, uu(18) } };
            int at = -1;
            for (int q = 0; q < 6 && at < 0; q++) {
                const box_t c = { (int)sp->x + TRY[q][0], (int)sp->y + TRY[q][1], bw, bh };
                if (c.x < 0 || c.y < 0 || c.y + bh > BH || c.x + bw > L.col.x - uu(4)) continue;   // on the glass, short of the column
                const float mx = (float)c.x + (float)bw / 2.0f - C, my = (float)c.y + (float)bh / 2.0f - C;
                if (mx * mx + my * my > (float)((L.r - uu(8)) * (L.r - uu(8)))) continue;
                int hit = 0;
                for (int e = 0; e < nb && !hit; e++) {
                    hit = c.x < box[e].x + box[e].w && box[e].x < c.x + c.w && c.y < box[e].y + box[e].h && box[e].y < c.y + c.h;
                }
                if (!hit) at = q;
            }
            if (at < 0) {
                if (!me) continue;
                at = 0;
            }
            sp->lx = (int16_t)((int)sp->x + TRY[at][0]);
            sp->ly = (int16_t)((int)sp->y + TRY[at][1]);
            sp->lw = (int16_t)bw;
            if (nb < 2 * BIGR_SPOTS) box[nb++] = (box_t){ sp->lx, sp->ly, bw, bh };
        }
    }
}

/* --- the background: the glass, the grid, the scope with the map under it --- */

/* the map's kinds in the theme's colours over the glass, as the mock's mapInTheme: its words and lines the brightest,
 * the water, the roads by their rank, a whisper of the woods. the land, the towns and the halo round a name: the glass */
static void map_paint(const ui_t *u, uint32_t *col, uint16_t *a)
{
    for (int k = 0; k < 16; k++) {
        col[k] = 0;
        a[k] = 0;
    }
    const float soft = u->names == NAMES_THIN ? 0.16f : u->names == NAMES_BOLD ? 0.55f : 0.3f;
#define SET(K, C, A) do { col[K] = (C); a[K] = (uint16_t)((A) * 256.0f); } while (0)
    SET(M_WATER, C_PRIM, 0.3f);
    SET(M_WOOD, C_PRIM, 0.045f);
    SET(M_GREEN, C_PRIM, 0.045f);
    SET(M_ROAD, C_PRIM, 0.14f);
    SET(M_MAJOR, C_LOW, 0.26f);
    SET(M_MOTOR, C_LOW, 0.4f);
    SET(M_RAIL, C_FOCUS, 0.24f);
    SET(M_BORDER, C_DIM, 0.45f);
    SET(M_TEXT, C_FOCUS, 0.62f);
    SET(M_AERO, C_FOCUS, 0.3f);
    SET(M_SOFT, C_FOCUS, soft);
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

static void ground(const ui_t *u, canvas_t *cv)
{
    const int g = uu(24), R = L.r, sc = L.sc;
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
    const uint32_t gl = C_GLASS, pn = C_PANEL;
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r;
        uint32_t *row = cv->px + r * GFX_PW;
        const uint32_t bg = mixc(C_BG0, C_BG1, (float)y / (float)(BH - 1)), line = blend(bg, C_PRIM, 12);   // the grid: .045
        if (y % g == 0) {
            for (int x = 0; x < BW; x++) row[x] = line | GFX_OPAQUE;
        } else {
            for (int x = 0; x < BW; x++) row[x] = (x % g == 0 ? line : bg) | GFX_OPAQUE;
        }
        const int dy = y - sc;
        if (dy <= -R || dy >= R) continue;
        const int half = (int)sqrtf((float)(R * R - dy * dy)), xa = sc - half, xb = sc + half;
        int32_t gu = 0, gv = 0;
        if (m) {
            const float right = (float)(xa - sc), up = (float)-dy;
            gu = mu + (int32_t)lroundf((right * cu + up * su) * gk * 65536.0f);
            gv = mv - (int32_t)lroundf((up * cu - right * su) * gk * 65536.0f);
        }
        for (int x = xa; x <= xb; x++, gu += du, gv += dv) {
            const int dx = x - sc;
            const uint32_t t = L.lut[(uint32_t)(dx * dx + dy * dy) >> 6];
            uint32_t c = blend(row[x], blend(gl, pn, t), 192u + (t * 26u >> 8));   // the glass: .75 in the middle, .85 at the ring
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

/* the rings, the range ring, home, whose map it is, the words in the scope's corners */
static void scope_still(const ui_t *u, canvas_t *cv, int has_map)
{
    const float C = (float)L.sc, R = (float)L.r, rk = range_unit(u);
    char t[32], v[16];
    for (int j = 1; j < 5; j++) dash_ring(cv, C, C, R * (float)j / 5.0f, (float)uu(3), (float)uu(5), C_QUIET, al(0.65f));
    for (int j = 1; j < 5; j++) {                      // the rings' distances, down the 120 degree line
        const float x = C + sinf(120.0f * D2R) * R * (float)j / 5.0f, y = C - cosf(120.0f * D2R) * R * (float)j / 5.0f;
        range_value(rk * (float)j / 5.0f, v, sizeof v);
        const int w = imx(uu(20), tw(&FONT_SMALL, v, 0) + uu(6));
        fill(cv, (int)lroundf(x) - w / 2, (int)lroundf(y) - uu(8), w, uu(15), C_BG0, al(0.7f));
        txt(cv, &FONT_SMALL, v, x, y + (float)uu(5), C_DIM, 255, T_CENTRE, 0);
    }
    gfx_ring(cv, C, C, R, lw(1.5f), C_PRIM, al(0.85f));
    gfx_ring(cv, C, C, (float)uu(5), lw(1.5f), C_FOCUS, al(0.95f));
    gfx_disc(cv, C, C, 1.6f * BS, C_FOCUS, 255);
    if (has_map) {                                     // whose map it is: its licence asks for that, and for the name to be read
        const int cw = tw(&FONT_SMALL, CREDIT, 0), cy = L.sc + L.r - uu(24);
        fill(cv, (int)lroundf(C - (float)cw / 2.0f) - uu(4), cy, cw + uu(8), uu(18), C_BG0, al(0.45f));
        txt(cv, &FONT_SMALL, CREDIT, C, (float)(cy + uu(14)), C_DIM, al(0.95f), T_CENTRE, 0);
    }
    // the corners: home and where the planes come from, which way is up, how the fingers work it, the range
    const char *name = home_name(u);
    const font_t *nf = tw(&FONT_MEDIUM, name, 0) > uu(150) ? &FONT_SMALL : &FONT_MEDIUM;
    if (gfx_touches(cv, 0, uu(60))) font_text_clip(cv, nf, uu(8), uu(24) - nf->ascent, name, C_FOCUS, 255, uu(150));
    int bad;
    char st[48];
    sky_status(u, st, sizeof st, &bad);
    const char *last = strrchr(st, ' ');
    if (bad || !last) {
        txt(cv, &FONT_SMALL, st, (float)uu(8), (float)uu(46), bad ? C_ALARM : C_QUIET, 255, T_LEFT, 0);
    } else {
        snprintf(t, sizeof t, "%.*s", (int)(last - st + 1), st);
        const int w = txt(cv, &FONT_SMALL, t, (float)uu(8), (float)uu(46), C_QUIET, 255, T_LEFT, 0);
        txt(cv, &FONT_SMALL, last + 1, (float)(uu(8) + w), (float)uu(46), C_FOCUS, 255, T_LEFT, 0);
    }
    if (u->cfg.up) snprintf(t, sizeof t, "UP %03d" DEG, u->cfg.up);
    txt(cv, &FONT_SMALL, u->cfg.up ? t : "NORTH UP", (float)(L.sq - uu(4)), (float)uu(22), u->cfg.up ? C_FOCUS : C_QUIET, 255, T_RIGHT, 0);
    txt(cv, &FONT_SMALL, "RIM: TURN", (float)uu(8), (float)(BH - uu(28)), C_DIM, al(0.8f), T_LEFT, 0);
    txt(cv, &FONT_SMALL, "DRAG: ZOOM", (float)uu(8), (float)(BH - uu(10)), C_DIM, al(0.8f), T_LEFT, 0);
    txt(cv, &FONT_SMALL, "RANGE", (float)(L.sq - uu(4)), (float)(BH - uu(34)), C_QUIET, 255, T_RIGHT, 0);
    range_value(rk, v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_MEDIUM, t, (float)(L.sq - uu(4)), (float)(BH - uu(10)), C_FOCUS, 255, T_RIGHT, 0);
}

/* --- the column --- */

static void home_button(const ui_t *u, canvas_t *cv) { big_home(cv, &L.home, ui_pressing(u) && u->t_hit == HIT_DESK_HOME); }

static void gear_button(const ui_t *u, canvas_t *cv) { big_gear(cv, &L.gear, ui_pressing(u) && u->t_hit == HIT_GEAR); }

static void column_top(const ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, 0, uu(36))) return;
    const int cw = txt(cv, &FONT_MEDIUM, u->big.clock, (float)(L.col.x + uu(2)), (float)uu(29), C_FOCUS, 255, T_LEFT, 0);
    const int wx = L.col.x + uu(2) + cw + uu(8);
    big_bars(cv, wx, uu(27), u->big.bars);            // the WiFi's bars
    box_t b;
    char t[24];
    if (chip_box(u, &b, t, sizeof t)) {               // the weather's warning: beside the clock, where the eye starts
        const int lv = u->alert.level[wx_alert_worst(&u->alert)];
        const uint32_t c = alert_colour(lv);
        big_chip(cv, &b, t, c, ui_pressing(u) && u->t_hit == HIT_ALERT);
    }
}

/* the side view: the planes by distance and height, in the three bands of height that are the legend, and the wind */
static void side_view(const ui_t *u, canvas_t *cv)
{
    const box_t *P = &L.prof;
    if (!gfx_touches(cv, P->y - 1, P->y + P->h + 1)) return;
    panel(cv, P->x, P->y, P->w, P->h, uu(8), 0);
    static const char *const FT[4] = { "GND", "<10K", "<25K", "HIGH" };
    static const char *const MT[4] = { "GND", "<3KM", "<7.6KM", "HIGH" };
    const char *const *name = u->cfg.alt_unit == ALT_M ? MT : FT;
    const struct { int from, to, n; uint32_t c; } B[3] = { { 25000, 45000, 3, C_FOCUS }, { 10000, 25000, 2, C_PRIM }, { 0, 10000, 1, C_LOW } };
    const int room = uu(46) - uu(5) - uu(4);
    for (int k = 0; k < 3; k++) {
        const int y0 = (int)lroundf(prof_y(B[k].to)), y1 = (int)lroundf(prof_y(B[k].from));
        fill(cv, L.px, y0, L.pw + uu(44), y1 - y0, B[k].c, 13);
        const font_t *f = tw(&FONT_SMALL, name[B[k].n], 0) > room ? &FONT_TINY : &FONT_SMALL;
        txt(cv, f, name[B[k].n], (float)(L.px - uu(5)), (float)(y0 + y1) / 2.0f + (float)uu(5), B[k].c, al(0.95f), T_RIGHT, 0);
        dash(cv, (float)L.px, (float)y1, (float)(L.px + L.pw + uu(44)), (float)y1, (float)uu(2), (float)uu(4), 1.0f, B[k].c, al(0.3f));
    }
    txt(cv, &FONT_SMALL, name[0], (float)(L.px - uu(5)), (float)(L.pgnd + uu(5)), C_DIM, al(0.95f), T_RIGHT, 0);
    fill(cv, L.px, L.pgnd + uu(4), L.pw, 1, C_DIM, al(0.55f));
    txt(cv, &FONT_SMALL, "SIDE VIEW", (float)(L.px + uu(4)), (float)(P->y + uu(16)), C_QUIET, 255, T_LEFT, 0);
    const float rk = range_km(&u->cfg), ru = range_unit(u);
    char v[16], t[24];
    const float ay = (float)(P->y + P->h - uu(5));
    txt(cv, &FONT_SMALL, "0", (float)L.px, ay, C_DIM, al(0.8f), T_LEFT, 0);
    range_value(ru / 2.0f, v, sizeof v);
    txt(cv, &FONT_SMALL, v, (float)L.px + (float)L.pw / 2.0f, ay, C_DIM, al(0.8f), T_CENTRE, 0);
    range_value(ru, v, sizeof v);
    snprintf(t, sizeof t, "%s %s", v, unit_name(u->cfg.dist_unit));
    txt(cv, &FONT_SMALL, t, (float)(L.px + L.pw), ay, C_DIM, al(0.8f), T_RIGHT, 0);
    fill(cv, L.px + L.pw + uu(4), P->y + uu(6), 1, P->h - uu(12), C_QUIET, al(0.5f));
    txt(cv, &FONT_SMALL, "WIND", (float)(L.px + L.pw + uu(25)), (float)(P->y + uu(16)), C_QUIET, 255, T_CENTRE, 0);
    txt(cv, &FONT_SMALL, "KT", (float)(L.px + L.pw + uu(25)), ay, C_DIM, al(0.8f), T_CENTRE, 0);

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
                txt(cv, &FONT_SMALL, t, x + (float)uu(8), ys + (float)uu(5), C_FOCUS, 255, T_LEFT, 0);
            }
        }
        if (!p->ground && p->vrate > 100) triangle(cv, x, y, 1, 4.5f * BS, col, 255);
        else if (!p->ground && p->vrate < -100) triangle(cv, x, y, 0, 4.5f * BS, col, 255);
        else diamond(cv, x, y, 4.0f * BS, col, 255);
        if (me) {
            const int k = uu(7), xi = (int)lroundf(x), yi = (int)lroundf(y);
            const box_t sq = { xi - k, yi - k, 2 * k + 1, 2 * k + 1 };
            rect_line(cv, &sq, C_FOCUS, 255);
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
    const float wx = (float)(L.px + L.pw + uu(15));
    for (int j = 0; j < wn; j++) {
        if (wy[j] - last < (float)uu(13)) continue;
        last = wy[j];
        const float to = ((float)wdir[j] + 180.0f) * D2R, dx = sinf(to) * 7.0f * BS, dy = -cosf(to) * 7.0f * BS, hd = 5.0f * BS;
        gfx_line(cv, wx - dx, wy[j] - dy, wx + dx, wy[j] + dy, lw(1.5f), C_FOCUS, al(0.9f));
        const float hx = wx + dx, hy = wy[j] + dy;
        gfx_tri(cv, hx, hy, hx - sinf(to - 0.5f) * hd, hy + cosf(to - 0.5f) * hd, hx - sinf(to + 0.5f) * hd, hy + cosf(to + 0.5f) * hd,
                C_FOCUS, al(0.9f));
        snprintf(v, sizeof v, "%d", wkt[j]);
        txt(cv, &FONT_SMALL, v, wx + (float)uu(11), wy[j] + (float)uu(5), C_FOCUS, al(0.9f), T_LEFT, 0);
    }
}

static void pair(canvas_t *cv, const char *n, const char *v, float x, float y)
{
    const int w = txt(cv, &FONT_SMALL, n, x, y, C_QUIET, 255, T_LEFT, 0);
    txt(cv, &FONT_SMALL, v, x + (float)w, y, C_FOCUS, 255, T_LEFT, 0);
}

static void pair_right(canvas_t *cv, const char *n, const char *v, float right, float y)
{
    const int w = txt(cv, &FONT_SMALL, v, right, y, C_FOCUS, 255, T_RIGHT, 0);
    txt(cv, &FONT_SMALL, n, right - (float)w, y, C_QUIET, 255, T_RIGHT, 0);
}

/* a plane's strip: its callsign, height and distance, what it is and where it goes; picked, what it says of itself */
static void strip(const ui_t *u, canvas_t *cv, const plane_t *p, const row_t *r)
{
    const int x = L.col.x, w = L.col.w, y = r->y, h = r->h;
    if (!gfx_touches(cv, y - 1, y + h + 1)) return;
    const uint32_t col = alt_colour(u, p);
    panel(cv, x, y, w, h, uu(6), r->me);
    fill(cv, x + uu(4), y + uu(5), uu(3), h - uu(10), col, 255);
    const float c1 = (float)(x + uu(14)), c2 = (float)(x + uu(118)), right = (float)(x + w - uu(10));
    const float l1 = (float)(y + uu(20)), l2 = (float)(y + uu(33));
    char t[32], v[24];
    txt(cv, &FONT_MEDIUM, plane_name(p), c1, l1, C_FOCUS, 255, T_LEFT, 0);
    fmt_alt(u, p, t, sizeof t, 1);
    const int hw = txt(cv, &FONT_MEDIUM, t, c2, l1, col, 255, T_LEFT, 0);
    if (!p->ground && p->vrate > 100) triangle(cv, c2 + (float)(hw + uu(9)), (float)(y + uu(13)), 1, 4.5f * BS, col, 255);
    else if (!p->ground && p->vrate < -100) triangle(cv, c2 + (float)(hw + uu(9)), (float)(y + uu(13)), 0, 4.5f * BS, col, 255);
    float ex, ny;
    const float d = now_at(u, p, &ex, &ny) / unit_km(u->cfg.dist_unit);
    if (d < 10.0f) snprintf(v, sizeof v, "%.1f", (double)d);
    else snprintf(v, sizeof v, "%d", (int)lroundf(d));
    snprintf(t, sizeof t, " %s", unit_name(u->cfg.dist_unit));
    const int uw = txt(cv, &FONT_SMALL, t, right, l1, C_DIM, 255, T_RIGHT, 0);
    txt(cv, &FONT_MEDIUM, v, right - (float)uw, l1, C_FOCUS, 255, T_RIGHT, 0);
    snprintf(t, sizeof t, "%s%s%s", p->type, p->type[0] && p->reg[0] ? " " : "", p->reg);
    txt(cv, &FONT_SMALL, t, c1, l2, C_DIM, 255, T_LEFT, 0);
    if (!p->ground && p->sel_fl && p->has_alt && abs(p->sel_fl * 100 - (int)p->alt) > 250) {
        const int tw0 = txt(cv, &FONT_SMALL, "TO ", c2, l2, C_DIM, 255, T_LEFT, 0);
        fmt_height(u, p->sel_fl * 100, v, sizeof v);
        txt(cv, &FONT_SMALL, v, c2 + (float)tw0, l2, C_FOCUS, 255, T_LEFT, 0);
    } else if (p->has_spd) {
        snprintf(v, sizeof v, "%d KT", (int)lroundf(p->gs));
        txt(cv, &FONT_SMALL, v, c2, l2, C_DIM, 255, T_LEFT, 0);
    }
    const float brg = wrap360(atan2f(ex, ny) / D2R);
    snprintf(t, sizeof t, "%s %03d", compass8(brg), (int)lroundf(brg) % 360);
    txt(cv, &FONT_SMALL, t, right, l2, C_DIM, 255, T_RIGHT, 0);
    if (!r->me) return;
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
    txt(cv, &FONT_SMALL, t, (float)(L.col.x + uu(2) + w), (float)(BH - uu(14)), C_FOCUS, 255, T_LEFT, 0);
}

/* the note that the site has a newer version, and with no WiFi the demo's card under home */
static void cards(const ui_t *u, canvas_t *cv)
{
    box_t b;
    char t[32];
    if (note_box(u, &b, t, sizeof t)) {
        const int pressed = ui_pressing(u) && u->t_hit == HIT_NEWS;
        panel(cv, b.x, b.y, b.w, b.h, uu(5), pressed);
        txt(cv, &FONT_SMALL, t, (float)b.x + (float)b.w / 2.0f, (float)(b.y + uu(16)), C_FOCUS, 255, T_CENTRE, 0);
    }
    if (!demo_on(u)) return;
    const box_t d = demo_card_box();
    if (!gfx_touches(cv, d.y - 1, d.y + d.h + 1)) return;
    panel(cv, d.x, d.y, d.w, d.h, uu(8), 0);
    fill(cv, d.x + uu(2), d.y + uu(8), d.w - uu(4), d.h - uu(16), C_BG0, al(0.5f));
    const float cx = (float)L.sc;
    txt(cv, &FONT_LARGE, "DEMO", cx, (float)(d.y + uu(42)), C_FOCUS, 255, T_CENTRE, T_SPACED);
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
    panel(cv, bt.x, bt.y, bt.w, bt.h, uu(6), pressed);
    txt(cv, &FONT_SMALL, "SET UP WIFI", cx, (float)(bt.y + uu(21)), pressed ? C_FOCUS : C_PRIM, 255, T_CENTRE, T_SPACED);
#else
    txt(cv, &FONT_SMALL, "SEND WIFI FROM THE SITE", cx, (float)(d.y + d.h - uu(18)), C_PRIM, 255, T_CENTRE, 0);
#endif
}

/* --- what moves: the compass round the scope (it turns with a finger), the planes, their labels --- */

static void compass(const ui_t *u, canvas_t *cv)
{
    const float C = (float)L.sc, R = (float)L.r, up = (float)u->cfg.up;
    gfx_ring(cv, C, C, R + (float)uu(17), 1.0f, C_QUIET, al(0.7f));
    for (int d = 0; d < 360; d += 5) {
        const float a = ((float)d - up) * D2R, s = sinf(a), c = cosf(a);
        const float r0 = R + (float)uu(2), r1 = R + (float)uu((float)(d % 30 == 0 ? 9 : d % 10 == 0 ? 6 : 4));
        gfx_line(cv, C + s * r0, C - c * r0, C + s * r1, C - c * r1, 1.0f, d % 30 == 0 ? C_PRIM : C_QUIET, d % 30 == 0 ? al(0.95f) : al(0.8f));
    }
    static const char *const NESW[4] = { "N", "E", "S", "W" };
    for (int d = 0; d < 360; d += 30) {
        const float a = ((float)d - up) * D2R;
        if (d % 90 == 0) {
            const float x = C + sinf(a) * (R + (float)uu(12)), y = C - cosf(a) * (R + (float)uu(12));
            fill(cv, (int)lroundf(x) - uu(9), (int)lroundf(y) - uu(10), uu(18), uu(20), C_BG0, 255);
            txt(cv, &FONT_MEDIUM, NESW[d / 90], x, y + (float)uu(7), C_FOCUS, 255, T_CENTRE, 0);
        } else {
            char t[8];
            snprintf(t, sizeof t, "%d", d);
            const float x = C + sinf(a) * (R - (float)uu(13)), y = C - cosf(a) * (R - (float)uu(13));
            txt(cv, &FONT_SMALL, t, x, y + (float)uu(5), C_DIM, al(0.95f), T_CENTRE, 0);
        }
    }
}

static void sweep(const ui_t *u, canvas_t *cv)       /* where the panel does not add it itself */
{
    if (u->opt.sweep == SWEEP_OFF) return;
    const float C = (float)L.sc, r = (float)L.r - 1.0f, edge = u->beam;
    const int dim = u->opt.sweep == SWEEP_DIM, lv = sweep_bright(u->opt.sweep);
    const float ta = dim ? 30.0f : lv == 2 ? 192.0f : lv == 1 ? 144.0f : 77.0f;   // MEDIUM and CLASSIC brighter, as ovl.c's
    for (int i = 0; i < 11; i++) {                     // its trail, 55 degrees, fading behind it
        const float a0 = (edge - 55.0f + (float)i * 5.0f) * D2R, a1 = (edge - 50.0f + (float)i * 5.0f) * D2R;
        gfx_tri(cv, C, C, C + sinf(a0) * r, C - cosf(a0) * r, C + sinf(a1) * r, C - cosf(a1) * r, C_PRIM, (int)((float)(i + 1) / 11.0f * ta));
    }
    gfx_line(cv, C, C, C + sinf(edge * D2R) * r, C - cosf(edge * D2R) * r, lw(1.5f), C_FOCUS, dim ? 90 : lv == 2 ? 255 : lv == 1 ? 235 : 191);
}

/* a finger on the scope: on the rim the compass ring lit, it turns; inside a ring under it and the range it zooms to */
static void gesture(const ui_t *u, canvas_t *cv)
{
    if (!u->t_down || !u->t_moved || (u->t_turn != 1 && u->t_turn != 2)) return;
    const float C = (float)L.sc;
    if (u->t_turn == 1) {
        gfx_ring(cv, C, C, (float)(L.r + uu(17)), lw(2.0f), C_FOCUS, 220);
        return;
    }
    const float fx = GFX_PX((float)u->t_x), fy = GFX_PX((float)u->t_y), r = sqrtf((fx - C) * (fx - C) + (fy - C) * (fy - C));
    dash_ring(cv, C, C, r, (float)uu(4), (float)uu(4), C_FOCUS, 220);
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
        if (s->p[sp->i].icao != sp->icao || !mk->tn || !mk->glow || !gfx_touches(cv, (int)mk->ty0 - 4, (int)mk->ty1 + 4)) continue;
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
            dash(cv, pk->x, pk->y, pk->x + sx * v * 2.0f, pk->y + cy * v * 2.0f, (float)uu(4), (float)uu(4), 1.0f, C_FOCUS, al(0.8f));
            const float nx = cosf(a) * 4.0f * BS, nyy = sinf(a) * 4.0f * BS;
            for (int m = 1; m <= 2; m++) {
                const float qx = pk->x + sx * v * (float)m, qy = pk->y + cy * v * (float)m;
                gfx_line(cv, qx - nx, qy - nyy, qx + nx, qy + nyy, 1.0f, C_FOCUS, al(0.8f));
                if (m == 1)                            // the second tick needs no words: it is as far again
                    txt(cv, &FONT_SMALL, "1 MIN", qx + nx * 2.5f, qy + nyy * 2.5f + (float)uu(5), C_FOCUS, al(0.85f), nx >= 0 ? T_LEFT : T_RIGHT, 0);
            }
        }
    }
    for (int j = b->n - 1; j >= 0; j--) {              // the farthest first, the nearest over them
        const bigspot_t *sp = &b->s[j];
        const plane_t *p = &s->p[sp->i];
        const mark_t *mk = &s_mk[j];
        if (p->icao != sp->icao || !mk->glow) continue;
        if (!mk->no) plane_mark(cv, p, sp->x, sp->y, sp->head, mk->col, mk->a);
        else if (gfx_touches(cv, (int)(sp->y - 14.0f * BS), (int)(sp->y + 14.0f * BS))) shape_draw(cv, mk);
    }
    for (int j = 0; j < b->n; j++) {                   // the labels over every plane
        const bigspot_t *sp = &b->s[j];
        const plane_t *p = &s->p[sp->i];
        const int gl = s_mk[j].glow;                   // SWEEP CLASSIC's light on it
        if (!sp->lw || p->icao != sp->icao || !gl) continue;
        const int bh = uu(36);
        if (!gfx_touches(cv, imn(sp->ly, (int)sp->y) - 2, imx(sp->ly + bh, (int)sp->y) + 2)) continue;
        const int me = p->icao == u->sel;
        const uint32_t col = s_mk[j].col;
        fill(cv, sp->lx, sp->ly, sp->lw, bh, C_BG0, (me ? al(0.88f) : al(0.66f)) * gl / 255);
        fill(cv, sp->lx, sp->ly, uu(2), bh, me ? C_FOCUS : col, (me ? 255 : al(0.85f)) * gl / 255);
        const float nx = clampf(sp->x, (float)sp->lx, (float)(sp->lx + sp->lw)), nyy = clampf(sp->y, (float)sp->ly, (float)(sp->ly + bh));
        const float dx = nx - sp->x, dy = nyy - sp->y, dl = fmaxf(sqrtf(dx * dx + dy * dy), 1.0f);
        if (dl > (float)uu(11)) gfx_line(cv, sp->x + dx / dl * (float)uu(10), sp->y + dy / dl * (float)uu(10), nx, nyy, 1.0f, col, al(0.5f) * gl / 255);
        const int r1 = sp->ly + uu(15) - FONT_SMALL.ascent, r2 = sp->ly + uu(31) - FONT_SMALL.ascent;   // the words: measured in their bands alone
        if (gfx_touches(cv, r1 - 3, r1 + FONT_SMALL.line_h + 3))
            txt(cv, &FONT_SMALL, plane_name(p), (float)(sp->lx + uu(6)), (float)(sp->ly + uu(15)), me ? C_FOCUS : col, gl, T_LEFT, 0);
        if (gfx_touches(cv, r2 - 3, r2 + FONT_SMALL.line_h + 3))
            txt(cv, &FONT_SMALL, s_mk[j].l2, (float)(sp->lx + uu(6)), (float)(sp->ly + uu(31)), C_DIM, gl, T_LEFT, 0);
    }
    if (pk) {                                          // the picked one's corners
        const float e = (float)uu(5), kk = (float)uu(15), w = lw(1.5f);
        for (int sx = -1; sx <= 1; sx += 2) {
            for (int sy = -1; sy <= 1; sy += 2) {
                const float x = pk->x + (float)sx * kk, y = pk->y + (float)sy * kk;
                gfx_line(cv, x, pk->y + (float)sy * (kk - e), x, y, w, C_FOCUS, 255);
                gfx_line(cv, x, y, pk->x + (float)sx * (kk - e), y, w, C_FOCUS, 255);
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
    t->cx = L.sc;
    t->cy = L.sc;
    t->r = L.r;
    t->prim = u->opt.sweep == SWEEP_DIM ? gfx_scale(C_PRIM, SWEEP_DIM_K) : C_PRIM;
    t->focus = u->opt.sweep == SWEEP_DIM ? gfx_scale(C_FOCUS, SWEEP_DIM_K) : C_FOCUS;
    t->bright = sweep_bright(u->opt.sweep);
    t->turn_ms = BEAM_TURN_MS;
    t->clip_x = GFX_PW;
    t->any = 1;
    t->ring_only = turning(u);
    // what stands over the scope, drawn on the background: nothing moving shows in it
#define HOLE(X, Y, W, H) do { if (t->holes < 4) { const int k_ = t->holes++; t->hx0[k_] = (X); t->hy0[k_] = (Y); \
                                                  t->hx1[k_] = (X) + (W); t->hy1[k_] = (Y) + (H); } } while (0)
    if (ui_until(u->toast_until, u->now)) {
        const int w = font_width(&FONT_MEDIUM, u->toast) + 20;
        HOLE(GFX_Z((GFX_W - w) / 2), GFX_Z(GFX_H / 2 - 16), GFX_Z(w), GFX_Z(26));
    }
    box_t b;
    char s[32];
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
    const int dx = gx - L.sc, dy = gy - L.sc, rr = L.r + uu(24);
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
