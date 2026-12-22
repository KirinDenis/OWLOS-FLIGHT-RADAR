/* the big face's instruments (0.19): a picked plane's six, as the site's plane card has them (site/map/js/gauges,
 * panel.js), drawn flat as the mock's six.js: the airspeed, the attitude and the altitude on top; under them the
 * warning lights where the turn coordinator would be, the heading and the vertical speed. they stand where the radar's
 * side view was (ui_bigradar.c) while a plane is picked, in the glass's own pixels.
 * the plate, the faces and the lights are the background's, and so are the ball and the card, made aside as they turn
 * and put on it (and on the moving layer while they turn); the needles and the drums move, on the moving layer where the
 * board has one (config.h RADAR_OVERLAY), all eased once a frame as instruments follow (bigsix_step, ui.h bigsix_t).
 * what drives them is what the board knows of the plane: its height, its climb, its track and how fast it turns, its
 * speeds. no source sends its bank or its pitch: as on the site, the bank is worked out from how fast its track turns,
 * the pitch from its climb and the angle a wing flies at at that speed. the figures in their own small font of
 * digits and capitals (font_fig.c, font_fig_s.c), as the site's instrument face reads small */
#include "ui_big.h"
#include <stdlib.h>
#include <string.h>

#if RADAR_BIG

#define PAD6    0.07f                                  /* the plate round the six, in instrument widths */
#define WINDOW6 0.74f                                  /* the attitude's round window, in glass radii */
#define CARD6   0.86f                                  /* the heading card's radius in glass radii */
#define KT_MS   0.514444f
#define FPM_MS  0.00508f
#define PI2     6.2831853f

/* the site's instrument colours (gauges/glass.js PAL): an instrument's face is its own, whatever the theme */
#define HIGH  0xEAF7FFu
#define DIMF  0x7F95ADu
#define RADIO 0xFFB848u
#define WIRE  0x5CE1FFu
#define SOS   0xFF3B3Bu
#define CLOSE 0xFFE14Au
#define GOOD  0x7DFFA8u

typedef struct { int cx, cy, R; } dial_t;

/* the ball and the card made aside (ball_make, card_make): a square of glass pixels each, the colour and, in the top
 * byte, how much of the pixel it covers (0: nothing there). made again only when what they show moved visibly, put
 * on the layer as they are each time it is made. in the PSRAM on the board (CORE_BIG), as large as the largest glass
 * needs */
typedef struct {
    int       x, y, side;                              /* its top left on the glass, its width and height (0: none) */
    uint32_t *px;
    int       ok;                                      /* made, showing a and b */
    float     a, b;
} spr_t;

#define SIX_RMAX ((GFX_PW - GFX_PH) * 42 / 314 + 2)   /* the largest instrument radius bigsix_lay can make, see below */
#define BALL_MAX (2 * (SIX_RMAX * 74 / 100 + 1) + 6)
#define CARD_MAX (2 * (SIX_RMAX * 86 / 100 + 1) + 6)
typedef struct {
    uint32_t ball_px[BALL_MAX * BALL_MAX], card_px[CARD_MAX * CARD_MAX];
    uint32_t card_lit[CARD_MAX * CARD_MAX];            /* the card's disc as the light falls on it: that does not turn */
    uint8_t  ball_k[BALL_MAX * BALL_MAX];              /* the ball's window: how much of each pixel is in it, */
    uint8_t  ball_g[BALL_MAX * BALL_MAX];              /* and how much of the glass's light falls there (of 256) */
} pics_t;
#if RADAR_TUBE                                         /* the tube is the radar there, this one its stand-in: 85 KB when it first shows */
static pics_t *s_pics;
static int pics_take(void) { return s_pics || (s_pics = malloc(sizeof *s_pics)); }
#else
static CORE_BIG pics_t PICS;
static pics_t *const s_pics = &PICS;
static int pics_take(void) { return 1; }
#endif

static CORE_BIG struct {
    int    x, y, w, h, cell;
    dial_t asi, adi, alt, lamps, hdg, vsi;
    spr_t  ball, card;
    int    lit, maps;                                  /* card_lit made; ball_k and ball_g made */
} S6;

static dial_t at6(int i, int j)
{
    const float c = (float)S6.cell;
    return (dial_t){ S6.x + (int)lroundf((PAD6 + (float)i + 0.5f) * c), S6.y + (int)lroundf((PAD6 + (float)j + 0.5f) * c),
                     (int)lroundf(c * 0.42f) };
}

/* the panel in the column: x, y its top left, w the room it has. the same every time on a board, and the ball and the
 * card made aside stay as they are */
void bigsix_lay(int x, int y, int w)
{
    const int cell = (int)floorf((float)w / (3.0f + 2.0f * PAD6));
    const int pw = (int)lroundf((float)cell * (3.0f + 2.0f * PAD6));
    if (cell == S6.cell && x + (w - pw) / 2 == S6.x && y == S6.y) return;
    S6.cell = cell;
    S6.w = pw;
    S6.h = (int)lroundf((float)cell * (2.0f + 2.0f * PAD6));
    S6.x = x + (w - pw) / 2;
    S6.y = y;
    S6.asi = at6(0, 0);
    S6.adi = at6(1, 0);
    S6.alt = at6(2, 0);
    S6.lamps = at6(0, 1);
    S6.hdg = at6(1, 1);
    S6.vsi = at6(2, 1);
    const int br = (int)ceilf((float)S6.adi.R * WINDOW6) + 2, cr = (int)ceilf((float)S6.hdg.R * CARD6) + 2;
    const int have = pics_take();
    S6.ball = (spr_t){ S6.adi.cx - br, S6.adi.cy - br, have && 2 * br + 1 <= BALL_MAX ? 2 * br + 1 : 0, have ? s_pics->ball_px : NULL, 0, 0, 0 };
    S6.card = (spr_t){ S6.hdg.cx - cr, S6.hdg.cy - cr, have && 2 * cr + 1 <= CARD_MAX ? 2 * cr + 1 : 0, have ? s_pics->card_px : NULL, 0, 0, 0 };
    S6.lit = 0;
    S6.maps = 0;
}

void bigsix_box(int *x, int *y, int *w, int *h)
{
    *x = S6.x;
    *y = S6.y;
    *w = S6.w;
    *h = S6.h;
}

/* --- pixels: a colour put with a coverage of 256, gradients as a canvas has them --- */

static inline void put(uint32_t *row, int x, uint32_t c, uint32_t a)
{
    if (a >= 256u) row[x] = c | GFX_OPAQUE;
    else if (a) row[x] = gfx_mix(row[x], c, a);        // on the moving layer the coverage builds up with it (gfx.h)
}

static inline float cover(float v) { return v <= 0.0f ? 0.0f : v >= 1.0f ? 1.0f : v; }

/* the board's compiler (Xtensa) makes a call of a float divide, of fmaxf, fminf and floorf: in what runs a pixel at a
 * time they are written out here, and a divide is a multiply by what was worked out before */
static inline float fmx(float a, float b) { return a > b ? a : b; }
static inline float fmn(float a, float b) { return a < b ? a : b; }
static inline int ifloor(float v)
{
    const int i = (int)v;
    return (float)i > v ? i - 1 : i;
}

typedef struct {
    int      radial;                                   /* 0: from (x0, y0) to (x1, y1); 1: the circles (x0 y0 r0) to (x1 y1 r1) */
    float    x0, y0, r0, x1, y1, r1;
    int      n;
    float    at[4];
    uint32_t c[4];
    float    a[4];                                     /* each stop's own alpha, 0..1 */
    float    q, k, span[4];                            /* grad_prep's: the length squared (the circles' a), 1 over it, 1 over each step */
} grad_t;

static void grad_prep(grad_t *g)
{
    const float dx = g->x1 - g->x0, dy = g->y1 - g->y0, dr = g->r1 - g->r0;
    g->q = g->radial ? dx * dx + dy * dy - dr * dr : dx * dx + dy * dy;
    g->k = fabsf(g->q) < 1e-4f ? 0.0f : 1.0f / g->q;
    for (int i = 1; i < g->n; i++) g->span[i] = g->at[i] > g->at[i - 1] ? 1.0f / (g->at[i] - g->at[i - 1]) : 0.0f;
}

static float grad_t_at(const grad_t *g, float x, float y)
{
    const float cdx = g->x1 - g->x0, cdy = g->y1 - g->y0, px = x - g->x0, py = y - g->y0;
    if (!g->radial) return (px * cdx + py * cdy) * g->k;
    // the circle through (x, y) of those between the two: |p - c0 - t dc| = r0 + t dr, the larger t whose r is >= 0
    const float dr = g->r1 - g->r0, b = px * cdx + py * cdy + g->r0 * dr, c = px * px + py * py - g->r0 * g->r0;
    if (g->k == 0.0f) return b != 0.0f ? c / (2.0f * b) : 0.0f;
    const float disc = b * b - g->q * c;
    if (disc < 0.0f) return 0.0f;
    const float s = sqrtf(disc), t1 = (b + s) * g->k, t2 = (b - s) * g->k;
    const float hi = fmx(t1, t2), lo = fmn(t1, t2);
    return g->r0 + hi * dr >= 0.0f ? hi : lo;
}

static void grad_at(const grad_t *g, float x, float y, uint32_t *c, float *a)
{
    const float t = grad_t_at(g, x, y);
    if (t <= g->at[0]) {
        *c = g->c[0];
        *a = g->a[0];
        return;
    }
    for (int k = 1; k < g->n; k++) {
        if (t <= g->at[k]) {
            const float f = (t - g->at[k - 1]) * g->span[k];
            *c = mixc(g->c[k - 1], g->c[k], f);
            *a = g->a[k - 1] + (g->a[k] - g->a[k - 1]) * f;
            return;
        }
    }
    *c = g->c[g->n - 1];
    *a = g->a[g->n - 1];
}

static grad_t linear2(float x0, float y0, float x1, float y1, uint32_t c0, uint32_t c1)
{
    grad_t g = { 0, x0, y0, 0, x1, y1, 0, 2, { 0, 1 }, { c0, c1 }, { 1, 1 }, 0, 0, { 0 } };
    grad_prep(&g);
    return g;
}

/* a ring from ri to ro (ri 0: a disc) round (cx, cy), its edges smooth, painted with g */
static void paint_ring(canvas_t *cv, float cx, float cy, float ri, float ro, const grad_t *g)
{
    const int ya = ifloor(cy - ro - 1.0f), yb = (int)(cy + ro + 2.0f);
    if (!gfx_touches(cv, ya, yb)) return;
    const int xa = imx(ifloor(cx - ro - 1.0f), 0), xb = imn((int)(cx + ro + 2.0f), GFX_PW - 1);
    // all of the pixel in it between in2 and out2 (no root to take), none of it past far2 or short of near2
    const float far2 = (ro + 0.5f) * (ro + 0.5f), out2 = ro > 0.5f ? (ro - 0.5f) * (ro - 0.5f) : 0.0f;
    const float in2 = ri > 0.0f ? (ri + 0.5f) * (ri + 0.5f) : 0.0f, near2 = ri > 0.5f ? (ri - 0.5f) * (ri - 0.5f) : -1.0f;
    for (int y = ya; y <= yb; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        const float dy = (float)y - cy;
        for (int x = xa; x <= xb; x++) {
            const float dx = (float)x - cx, d2 = dx * dx + dy * dy;
            if (d2 >= far2 || d2 <= near2) continue;
            float k = 1.0f;
            if (d2 > out2 || d2 < in2) {
                const float d = sqrtf(d2);
                k = cover(ro + 0.5f - d);
                if (ri > 0.0f) k *= cover(d - ri + 0.5f);
                if (k <= 0.0f) continue;
            }
            uint32_t c;
            float a;
            grad_at(g, (float)x, (float)y, &c, &a);
            put(row, x, c, (uint32_t)(k * a * 256.0f));
        }
    }
}

/* the glass over a dial: a soft light from the top left (gauges/glass.js), how much of it at a pixel */
static float glare_a(const dial_t *c, float x, float y)
{
    const float R = (float)c->R, gx = (float)c->cx - R * 0.45f, gy = (float)c->cy - R * 0.55f;
    const float t = sqrtf((x - gx) * (x - gx) + (y - gy) * (y - gy)) / (R * 1.1f);
    return t < 0.5f ? 0.13f - 0.2f * t : t < 1.0f ? 0.06f * (1.0f - t) : 0.0f;
}

static void glare_at(const dial_t *c, float x, float y, uint32_t *col, uint32_t base)
{
    const float a = glare_a(c, x, y);
    *col = a > 0.0f ? blend(base, 0xC8E1FFu, (uint32_t)(a * 256.0f)) : base;
}

static void glare(canvas_t *cv, const dial_t *c)
{
    const float R = (float)c->R;
    const int ya = c->cy - c->R - 1, yb = c->cy + c->R + 1;
    if (!gfx_touches(cv, ya, yb)) return;
    for (int y = ya; y <= yb; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        const float dy = (float)(y - c->cy);
        for (int x = c->cx - c->R - 1; x <= c->cx + c->R + 1; x++) {
            const float dx = (float)(x - c->cx), k = cover(R + 0.5f - sqrtf(dx * dx + dy * dy));
            if (k <= 0.0f) continue;
            uint32_t g;
            glare_at(c, (float)x, (float)y, &g, row[x] & 0xFFFFFFu);
            row[x] = blend(row[x], g, (uint32_t)(k * 256.0f)) | (row[x] & 0xFF000000u);
        }
    }
}

/* --- figures: the instrument face's own small font --- */

/* a figure's ink, its middle at y */
static int fig(canvas_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c, int a, int align)
{
    return txt(cv, f, s, x, y + (float)(f->ascent - 1) * 0.5f, c, a, align, 0);
}

static const font_t *fig_font(float px) { return px >= 9.0f ? &FONT_FIG : &FONT_FIG_S; }

static float least6(float k, float R) { return fmaxf(k * R, 9.5f * BS); }

static const glyph_t *glyph_of(const font_t *f, uint32_t cp)
{
    int lo = 0, hi = (int)f->count - 1;
    while (lo <= hi) {
        const int m = (lo + hi) / 2;
        if (f->glyphs[m].cp == cp) return &f->glyphs[m];
        if (f->glyphs[m].cp < cp) lo = m + 1;
        else hi = m - 1;
    }
    return NULL;
}

static inline int ink_at(const font_t *f, const glyph_t *g, int gx, int gy)
{
    if (gx < 0 || gy < 0 || gx >= g->w || gy >= g->h) return 0;
    const uint8_t b = f->bitmap[g->off + (uint32_t)(gy * ((g->w + 1) / 2) + gx / 2)];
    return (gx & 1) ? (b & 15) : (b >> 4);
}

/* --- the scales, the site's --- */

static float speed_angle(float kt)                     /* asi.js: spread wide at the low speeds, pressed together above 250 */
{
    const float v = clampf(kt, 0, 420);
    const float d = v <= 40.0f ? 15.0f * v / 40.0f : v <= 250.0f ? 15.0f + (v - 40.0f) * 235.0f / 210.0f : 250.0f + (v - 250.0f) * 95.0f / 150.0f;
    return d * D2R;
}

static float rate_angle(float fpm)                     /* vsi.js: 0 at nine o'clock, a climb turns it up */
{
    static const float P[6][2] = { { 0, 0 }, { 500, 40 }, { 1000, 75 }, { 2000, 115 }, { 4000, 150 }, { 6000, 170 } };
    const float a = fminf(fabsf(fpm), 6400.0f);
    float d = 0;
    for (int i = 1; i < 6; i++) {
        if (a <= P[i][0] || i == 5) {
            d = P[i - 1][1] + (a - P[i - 1][0]) * (P[i][1] - P[i - 1][1]) / (P[i][0] - P[i - 1][0]);
            break;
        }
    }
    return (270.0f + (fpm > 0 ? d : fpm < 0 ? -d : 0.0f)) * D2R;
}

static void tick6(canvas_t *cv, const dial_t *c, float a, float r0, float r1, float w, uint32_t col)
{
    const float s = sinf(a), k = cosf(a);
    gfx_line(cv, (float)c->cx + s * r0, (float)c->cy - k * r0, (float)c->cx + s * r1, (float)c->cy - k * r1, w, col, 255);
}

/* --- the plate and the faces: the background --- */

static void plate(canvas_t *cv)
{
    const int x = S6.x, y = S6.y, w = S6.w, h = S6.h, cut = uu(10);
    if (!gfx_touches(cv, y, y + h)) return;
    grad_t paint = { 0, (float)x, (float)y, 0, (float)(x + w), (float)(y + h), 0, 3, { 0, 0.55f, 1 },
                     { 0x13284Au, 0x0A1730u, 0x050C1Cu }, { 1, 1, 1 }, 0, 0, { 0 } };
    grad_prep(&paint);
    const float lx = (float)x + (float)w * 0.25f, ly = (float)y + (float)h * 0.1f, ilr = 1.0f / ((float)w * 0.8f);
    for (int py = y; py < y + h; py++) {
        uint32_t *row = gfx_row(cv, py);
        if (!row) continue;
        for (int px = x; px < x + w; px++) {
            const int rx = px - x, ry = py - y;
            if (rx + ry < cut || (w - 1 - rx) + (h - 1 - ry) < cut) continue;   // the two corners cut
            uint32_t c;
            float a;
            grad_at(&paint, (float)px, (float)py, &c, &a);
            const float d = sqrtf(((float)px - lx) * ((float)px - lx) + ((float)py - ly) * ((float)py - ly)) * ilr;
            if (d < 1.0f) c = blend(c, 0x78AAE6u, (uint32_t)(0.08f * (1.0f - d) * 256.0f));   // a light on it from the top left
            uint32_t hsh = (uint32_t)px * 73856093u ^ (uint32_t)py * 19349663u;   // a little grain in the paint
            hsh ^= hsh >> 13;
            hsh *= 0x5BD1E995u;
            hsh ^= hsh >> 15;
            if (hsh % 6u == 0u) c = (hsh & 64u) ? blend(c, 0xFFFFFFu, 9) : blend(c, 0x000000u, 20);
            row[px] = c | GFX_OPAQUE;
        }
    }
    const float X0 = (float)x, Y0 = (float)y, X1 = (float)(x + w - 1), Y1 = (float)(y + h - 1), C = (float)cut;
    const int la = al(0.5f);
    gfx_line(cv, X0 + C, Y0, X1, Y0, 1.0f, C_PRIM, la);
    gfx_line(cv, X1, Y0, X1, Y1 - C, 1.0f, C_PRIM, la);
    gfx_line(cv, X1, Y1 - C, X1 - C, Y1, 1.0f, C_PRIM, la);
    gfx_line(cv, X1 - C, Y1, X0, Y1, 1.0f, C_PRIM, la);
    gfx_line(cv, X0, Y1, X0, Y0 + C, 1.0f, C_PRIM, la);
    gfx_line(cv, X0, Y0 + C, X0 + C, Y0, 1.0f, C_PRIM, la);
}

static void screw(canvas_t *cv, float x, float y, float r)
{
    gfx_disc(cv, x + r * 0.25f, y + r * 0.35f, r * 1.1f, 0x000208u, al(0.55f));
    grad_t head = { 1, x - r * 0.35f, y - r * 0.35f, r * 0.1f, x, y, r, 3, { 0, 0.6f, 1 },
                    { 0x9FB3CCu, 0x4A5D78u, 0x1B2638u }, { 1, 1, 1 }, 0, 0, { 0 } };
    grad_prep(&head);
    paint_ring(cv, x, y, 0, r, &head);
    const float c = cosf(0.5f) * r * 0.75f, s = sinf(0.5f) * r * 0.75f;
    gfx_line(cv, x - c, y - s, x + c, y + s, 1.0f, 0x0B1220u, al(0.8f));
}

static void screws(canvas_t *cv, const dial_t *c)
{
    const float k = (float)S6.cell * 0.425f, r = fmaxf(1.6f, (float)S6.cell * 0.026f);
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) screw(cv, (float)c->cx + (float)sx * k, (float)c->cy + (float)sy * k, r);
    }
}

/* an instrument's place: the bezel's shadow on the plate, a screw in each corner, the bezel, and the face inside */
static void case6(canvas_t *cv, const dial_t *c)
{
    const float R = (float)c->R, cell = (float)S6.cell, X = (float)c->cx, Y = (float)c->cy;
    if (!gfx_touches(cv, c->cy - c->R * 5 / 4 - 2, c->cy + c->R * 5 / 4 + 2)) return;
    const float sx = X + 0.02f * cell, sy = Y + 0.03f * cell;
    grad_t sh = { 1, sx, sy, R * 1.02f, sx, sy, R * 1.24f, 2, { 0, 1 }, { 0x000208u, 0x000208u }, { 0.6f, 0 }, 0, 0, { 0 } };
    grad_prep(&sh);
    paint_ring(cv, sx, sy, 0, R * 1.24f, &sh);
    screws(cv, c);
    grad_t ring = { 0, X - R, Y - R, 0, X + R, Y + R, 0, 3, { 0, 0.5f, 1 }, { 0x4A5F80u, 0x17233Au, 0x0A1222u }, { 1, 1, 1 }, 0, 0, { 0 } };
    grad_prep(&ring);
    paint_ring(cv, X, Y, 0, R * 1.11f, &ring);
    gfx_ring(cv, X, Y, R * 1.11f, 1.0f, C_PRIM, al(0.35f));
    grad_t face = { 1, X - 0.3f * R, Y - 0.35f * R, 0.05f * R, X, Y, 1.05f * R, 2, { 0, 1 }, { 0x11233Fu, 0x050B19u }, { 1, 1 }, 0, 0, { 0 } };
    grad_prep(&face);
    paint_ring(cv, X, Y, 0, R, &face);
    const grad_t bevel = linear2(X - R, Y - R, X + R, Y + R, 0x04070Eu, 0x3F5576u);
    const float bw = fmaxf(1.0f, R * 0.035f);
    paint_ring(cv, X, Y, R * 1.018f - bw * 0.5f, R * 1.018f + bw * 0.5f, &bevel);
}

typedef struct { int x, y, w, h; float px; } win_t;

static win_t drum_window(const dial_t *c, int n, float mx, float my)   /* n drums, their middle at (mx, my) radii out */
{
    const float R = (float)c->R, px = least6(0.24f, R);
    const int h = (int)lroundf(px + 3.0f), w = (int)lroundf((float)n * (px * 0.58f + 2.0f));
    return (win_t){ (int)lroundf((float)c->cx + mx * R - (float)w / 2.0f), (int)lroundf((float)c->cy + my * R - (float)h / 2.0f), w, h, px };
}

static win_t mach_window(void) { return drum_window(&S6.asi, 2, -0.02f, 0.3f); }

static win_t alt_window(void)                          /* the three drums and the fixed 00 after them, the pair centred */
{
    win_t w = drum_window(&S6.alt, 3, 0, 0.27f);
    const float tail = least6(0.2f, (float)S6.alt.R) * 1.15f + (float)uu(2);
    w.x = (int)lroundf((float)w.x - tail / 2.0f);
    return w;
}

/* a window in a face for the drums: dark, its lower edge lit, its upper in shade */
static void cut_window(canvas_t *cv, const win_t *w)
{
    fill(cv, w->x, w->y, w->w, w->h, 0x01040Cu, 255);
    const grad_t bevel = linear2((float)w->x, (float)(w->y + w->h), (float)(w->x + w->w), (float)w->y, 0x4A6286u, 0x000208u);
    for (int y = w->y - 1; y <= w->y + w->h; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        for (int x = w->x - 1; x <= w->x + w->w; x++) {
            if (y != w->y - 1 && y != w->y + w->h && x != w->x - 1 && x != w->x + w->w) continue;
            uint32_t c;
            float a;
            grad_at(&bevel, (float)x, (float)y, &c, &a);
            row[x] = c | GFX_OPAQUE;
        }
    }
}

static void asi_face(canvas_t *cv)
{
    const dial_t *c = &S6.asi;
    const float R = (float)c->R;
    static const int LABELS[7] = { 40, 100, 150, 200, 250, 300, 350 };   // the site's 80, 120, 160, 240, 400: no room this small
    for (int v = 40; v <= 400; v += 10) {
        int major = v % 50 == 0;
        for (int k = 0; k < 7; k++) major |= LABELS[k] == v;
        tick6(cv, c, speed_angle((float)v), R * (major ? 0.8f : 0.875f), R * 0.935f, fmaxf(1.0f, (major ? 0.029f : 0.012f) * R), HIGH);
    }
    char t[12];
    for (int k = 0; k < 7; k++) {
        const float a = speed_angle((float)LABELS[k]);
        snprintf(t, sizeof t, "%d", LABELS[k]);
        fig(cv, fig_font(least6(0.2f, R)), t, (float)c->cx + sinf(a) * R * 0.64f, (float)c->cy - cosf(a) * R * 0.64f, HIGH, 255, T_CENTRE);
    }
    fig(cv, &FONT_FIG_S, "KNOTS", (float)c->cx, (float)c->cy - R * 0.25f, DIMF, 255, T_CENTRE);
    const win_t w = mach_window();
    cut_window(cv, &w);
    gfx_disc(cv, (float)w.x - (float)uu(2.5f), (float)(w.y + w.h) - (float)uu(2), fmaxf(1.0f, 1.2f * BS), HIGH, 255);
}

static void alt_face(canvas_t *cv)
{
    const dial_t *c = &S6.alt;
    const float R = (float)c->R;
    for (int i = 0; i < 50; i++) {
        const int major = i % 5 == 0;
        tick6(cv, c, (float)i * 7.2f * D2R, R * (major ? 0.79f : 0.875f), R * 0.935f, fmaxf(1.0f, (major ? 0.029f : 0.012f) * R), HIGH);
    }
    char t[12];
    for (int k = 0; k < 10; k++) {
        const float a = (float)k * 36.0f * D2R;
        snprintf(t, sizeof t, "%d", k);
        fig(cv, fig_font(least6(0.22f, R)), t, (float)c->cx + sinf(a) * R * 0.67f, (float)c->cy - cosf(a) * R * 0.67f, HIGH, 255, T_CENTRE);
    }
    const win_t w = alt_window();
    cut_window(cv, &w);
    fig(cv, fig_font(least6(0.2f, R)), "00", (float)(w.x + w.w + uu(2)), (float)w.y + (float)w.h / 2.0f, HIGH, 255, T_LEFT);
    fig(cv, &FONT_FIG_S, "FT", (float)c->cx, (float)c->cy - R * 0.32f, DIMF, 255, T_CENTRE);
}

static void vsi_face(canvas_t *cv)
{
    const dial_t *c = &S6.vsi;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy;
    static const int RUNS[3][3] = { { 100, 1000, 100 }, { 1500, 2000, 500 }, { 3000, 6000, 1000 } };
    static const int LV[4] = { 500, 1000, 2000, 4000 };
    static const char *const LS[4] = { ".5", "1", "2", "4" };
    tick6(cv, c, rate_angle(0), R * 0.8f, R * 0.935f, fmaxf(1.0f, 0.029f * R), HIGH);
    for (int r = 0; r < 3; r++) {
        for (int v = RUNS[r][0]; v <= RUNS[r][1]; v += RUNS[r][2]) {
            const int major = v == 500 || v == 1000 || v == 2000 || v == 4000;
            for (int s = -1; s <= 1; s += 2) {
                tick6(cv, c, rate_angle((float)(s * v)), R * (major ? 0.8f : 0.875f), R * 0.935f, fmaxf(1.0f, (major ? 0.029f : 0.012f) * R), HIGH);
            }
        }
    }
    const font_t *f = fig_font(least6(0.2f, R));
    for (int k = 0; k < 4; k++) {
        for (int s = -1; s <= 1; s += 2) {
            const float a = rate_angle((float)(s * LV[k]));
            fig(cv, f, LS[k], X + sinf(a) * R * 0.62f, Y - cosf(a) * R * 0.62f, HIGH, 255, T_CENTRE);
        }
    }
    fig(cv, f, "0", X - R * 0.62f, Y, HIGH, 255, T_CENTRE);
    fig(cv, &FONT_FIG_S, "UP", X + R * 0.05f, Y - R * 0.3f, DIMF, 255, T_CENTRE);
    fig(cv, &FONT_FIG_S, "DN", X + R * 0.05f, Y + R * 0.3f, DIMF, 255, T_CENTRE);
    fig(cv, &FONT_FIG_S, "V/S", X + R * 0.36f, Y, DIMF, 255, T_CENTRE);
}

static void adi_face(canvas_t *cv)
{
    const dial_t *c = &S6.adi;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy;
    const grad_t mask = linear2(X - R, Y - R, X + R, Y + R, 0x0D1B35u, 0x050B19u);   // round the ball's window
    paint_ring(cv, X, Y, R * WINDOW6, R, &mask);
    static const int BANK[5] = { 10, 20, 30, 45, 60 };    // the bank scale, zero at the foot: long at 30 and 60
    for (int k = 0; k < 5; k++) {
        const int big = BANK[k] == 30 || BANK[k] == 60;
        for (int s = -1; s <= 1; s += 2) {
            tick6(cv, c, (180.0f + (float)(s * BANK[k])) * D2R, R * 0.77f, R * (big ? 0.9f : 0.85f), fmaxf(1.0f, (big ? 0.045f : 0.03f) * R), HIGH);
        }
    }
    const float lw6 = fmaxf(1.0f, 0.035f * R);            // the zero index and the wings-level marks: the aeroplane's own
    gfx_line(cv, X, Y + R * 0.78f, X - R * 0.05f, Y + R * 0.89f, lw6, RADIO, 255);
    gfx_line(cv, X - R * 0.05f, Y + R * 0.89f, X + R * 0.05f, Y + R * 0.89f, lw6, RADIO, 255);
    gfx_line(cv, X + R * 0.05f, Y + R * 0.89f, X, Y + R * 0.78f, lw6, RADIO, 255);
    const int t = imx(2, (int)lroundf(R * 0.05f));
    fill(cv, (int)lroundf(X + R * 0.76f), (int)lroundf(Y) - t / 2, (int)lroundf(R * 0.12f), t, RADIO, 255);
    fill(cv, (int)lroundf(X - R * 0.88f), (int)lroundf(Y) - t / 2, (int)lroundf(R * 0.12f), t, RADIO, 255);
}

static void hdg_face(canvas_t *cv)
{
    const dial_t *c = &S6.hdg;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy;
    for (int d = 45; d < 360; d += 90) {                 // the fixed ring over the card's edge, the index at the top amber
        const float a = (float)d * D2R;
        gfx_disc(cv, X + sinf(a) * R * 0.93f, Y - cosf(a) * R * 0.93f, fmaxf(1.0f, R * 0.035f), HIGH, 255);
    }
    gfx_tri(cv, X, Y - R * 0.84f, X - R * 0.07f, Y - R * 0.98f, X + R * 0.07f, Y - R * 0.98f, RADIO, 255);
}

/* --- the warning lights, as lamps.js: the two master lights across the top, the six in two columns --- */

enum { L_WARNING, L_CAUTION, L_7700, L_7500, L_7600, L_CLOSE, L_LOST, L_GROUND, LAMPS };
static const char *const LAMP_SAY[LAMPS] = { "WARNING", "CAUTION", "7700", "7500", "7600", "CLOSE", "LOST", "GROUND" };
static const uint32_t LAMP_COL[LAMPS] = { SOS, RADIO, SOS, SOS, RADIO, CLOSE, RADIO, GOOD };

static box_t lens_box(int i)
{
    const float cell = (float)S6.cell, x0 = (float)S6.lamps.cx - cell / 2.0f, y0 = (float)S6.lamps.cy - cell / 2.0f;
    float fx, fy, fw = 0.425f, fh;
    if (i < 2) {
        fx = i ? 0.51f : 0.065f;
        fy = 0.12f;
        fh = 0.15f;
    } else {
        fx = 0.065f + (float)((i - 2) % 2) * 0.445f;
        fy = 0.31f + (float)((i - 2) / 2) * 0.185f;
        fh = 0.155f;
    }
    return (box_t){ (int)lroundf(x0 + fx * cell), (int)lroundf(y0 + fy * cell), (int)lroundf(fw * cell), (int)lroundf(fh * cell) };
}

static uint32_t hot(uint32_t c) { return mixc(c, 0xFFFFFFu, 0.45f); }   /* a lit legend: its colour gone a little towards white */

static void lens(canvas_t *cv, int i, int on)
{
    const box_t b = lens_box(i);
    if (!gfx_touches(cv, b.y - 2, b.y + b.h + 2)) return;
    for (int y = b.y; y < b.y + b.h; y++) fill(cv, b.x, y, b.w, 1, mixc(0x0D1320u, 0x03060Cu, (float)(y - b.y) / (float)imx(1, b.h - 1)), 255);
    if (on) fill(cv, b.x, b.y, b.w, b.h, LAMP_COL[i], al(0.28f));
    rect_line(cv, &b, on ? LAMP_COL[i] : 0x25344Fu, 255);
    const font_t *f = tw(&FONT_FIG, LAMP_SAY[i], 0) <= b.w - 2 ? &FONT_FIG : &FONT_FIG_S;
    const float x = (float)b.x + (float)b.w / 2.0f, y = (float)b.y + (float)b.h / 2.0f;
    if (on) {                                          // its light round the words
        static const int8_t D[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
        for (int k = 0; k < 4; k++) fig(cv, f, LAMP_SAY[i], x + (float)D[k][0], y + (float)D[k][1], LAMP_COL[i], al(0.35f), T_CENTRE);
        fig(cv, f, LAMP_SAY[i], x, y, hot(LAMP_COL[i]), 255, T_CENTRE);
    } else {
        fig(cv, f, LAMP_SAY[i], x, y, 0x4D5D78u, 255, T_CENTRE);
    }
}

static int lamps_on(const ui_t *u, const plane_t *p)  /* which are lit, a bit each */
{
    int on = 0;
    if (p->squawk == 7700) on |= 1 << L_7700;
    if (p->squawk == 7500) on |= 1 << L_7500;
    if (p->squawk == 7600) on |= 1 << L_7600;
    if (plane_lost(u, p)) on |= 1 << L_LOST;
    if (p->ground) on |= 1 << L_GROUND;
    if (on & (1 << L_7700 | 1 << L_7500)) on |= 1 << L_WARNING;
    if (on & (1 << L_7600 | 1 << L_LOST)) on |= 1 << L_CAUTION;
    return on;
}

static void lamps(canvas_t *cv, int on)
{
    const dial_t *c = &S6.lamps;
    screws(cv, c);
    for (int i = 0; i < LAMPS; i++) lens(cv, i, (on >> i) & 1);
    fig(cv, &FONT_FIG_S, "ALERTS", (float)c->cx, (float)c->cy + (float)S6.cell * 0.43f, DIMF, 255, T_CENTRE);
}

static int six_sprites(const bigsix_t *s);
static void ball_make(float pitch, float roll);
static void card_make(float hdg);
static void spr_put(canvas_t *cv, const spr_t *s);
static void adi_marks(canvas_t *cv, float roll);
static void card_plane(canvas_t *cv);

/* the still panel as it came out, kept: the background takes the better part of a second to draw it, and it changes
 * only with the theme and the lights. kept a strip's rows at a time as the strips are drawn, so where two cores draw
 * the strips (the boards without a layer) each keeps its own rows; put back as it is after that */
#define STILL_ROWS ((GFX_PW - GFX_PH) * 214 / 314 + 4)
static CORE_BIG struct {
    uint32_t *px;                                      /* S6.w by S6.h, from the heap the first time a plane is picked */
    uint32_t  key[4];                                  /* what it was made with: the theme's three colours, the lights */
    uint8_t   row[STILL_ROWS];                         /* each row kept */
} s_still;

/* the plate, the five faces and the lights, and the ball and the card as bigsix_step made them last: the background's.
 * the ball and the card are on the moving layer too while they turn, and a while after (bigsix_moving): in level flight
 * the layer has only the needles and the drums over the panel, some milliseconds less a pass on the 7" */
void bigsix_still(const ui_t *u, canvas_t *cv, const plane_t *p)
{
    if (!gfx_touches(cv, S6.y, S6.y + S6.h)) return;
    const int on = lamps_on(u, p);
    const uint32_t key[4] = { C_BG0, C_BG1, C_PRIM, (uint32_t)on };
    if (s_still.px && memcmp(key, s_still.key, sizeof key)) {
        memset(s_still.row, 0, sizeof s_still.row);
        memcpy(s_still.key, key, sizeof key);
    }
    int kept = s_still.px != NULL;
    for (int y = S6.y; y < S6.y + S6.h && kept; y++) {
        if (gfx_row(cv, y)) kept = s_still.row[y - S6.y];
    }
    if (kept) {
        for (int y = S6.y; y < S6.y + S6.h; y++) {
            uint32_t *row = gfx_row(cv, y);
            if (row) memcpy(row + S6.x, s_still.px + (size_t)(y - S6.y) * (size_t)S6.w, (size_t)S6.w * sizeof(uint32_t));
        }
    } else {
        plate(cv);
        const dial_t *D[5] = { &S6.asi, &S6.adi, &S6.alt, &S6.hdg, &S6.vsi };
        for (int k = 0; k < 5; k++) case6(cv, D[k]);
        asi_face(cv);
        adi_face(cv);
        alt_face(cv);
        hdg_face(cv);
        vsi_face(cv);
        for (int k = 0; k < 5; k++) glare(cv, D[k]);     // the glass over each, the needles go over it
        lamps(cv, on);
        for (int y = S6.y; y < S6.y + S6.h && s_still.px; y++) {
            const uint32_t *row = gfx_row(cv, y);
            if (!row) continue;
            memcpy(s_still.px + (size_t)(y - S6.y) * (size_t)S6.w, row + S6.x, (size_t)S6.w * sizeof(uint32_t));
            s_still.row[y - S6.y] = 1;
        }
    }
    spr_put(cv, &S6.ball);
    adi_marks(cv, u->bigr.six.roll);
    spr_put(cv, &S6.card);
    card_plane(cv);
}

/* --- what the needles show, eased as instruments follow: panel.js's time constants --- */

static float ease6(float v, float aim, float tau, float dt) { return v + (aim - v) * (1.0f - expf(-dt / tau)); }
static float turn_of(float a, float b) { return fmodf(fmodf(b - a, 360.0f) + 540.0f, 360.0f) - 180.0f; }

/* the standard atmosphere (gauges/air.js): what ADS-B says turned into what a crew's own instruments show */
#define A0 661.4786f
static float pressure_at(float ft)
{
    return ft <= 36089.24f ? 1013.25f * powf(1.0f - 6.8755856e-6f * ft, 5.2558797f) : 226.3206f * expf(-4.80634e-5f * (ft - 36089.24f));
}
static float sound_at(float ft) { return A0 * sqrtf((ft <= 36089.24f ? 288.15f - 0.0019812f * ft : 216.65f) / 288.15f); }
static float cas_from_mach(float m, float ft)
{
    const float qc = pressure_at(ft) * (powf(1.0f + 0.2f * m * m, 3.5f) - 1.0f);
    return A0 * sqrtf(5.0f * (powf(qc / 1013.25f + 1.0f, 2.0f / 7.0f) - 1.0f));
}
static float mach_from_cas(float kt, float ft)
{
    const float qc = 1013.25f * (powf(1.0f + 0.2f * (kt / A0) * (kt / A0), 3.5f) - 1.0f);
    return sqrtf(5.0f * (powf(qc / pressure_at(ft) + 1.0f, 2.0f / 7.0f) - 1.0f));
}

/* its speed through the air: what it said, else its ground speed with the wind it met taken off (panel.js airOf) */
static void air_of(const plane_t *p, float ft, float *ias, float *mach)
{
    if (p->ias) {
        *ias = (float)p->ias;
        *mach = p->mach ? (float)p->mach / 1000.0f : mach_from_cas(*ias, ft);
        return;
    }
    if (p->mach) {
        *mach = (float)p->mach / 1000.0f;
        *ias = cas_from_mach(*mach, ft);
        return;
    }
    const float tas = p->wind_kt ? fmaxf(0, p->gs + (float)p->wind_kt * cosf(((float)p->wind_dir - p->track) * D2R)) : p->gs;
    *mach = tas / sound_at(ft);
    *ias = cas_from_mach(*mach, ft);
}

/* once a frame while a plane is picked, on the UI's task: the needles eased, and the ball and the card made again if
 * they moved enough to see. made here, not as the layer is drawn: two cores draw the strips of the boards without one */
void bigsix_step(ui_t *u, const plane_t *p)
{
    bigsix_t *s = &u->bigr.six;
    const float dt = s->at ? fminf(0.2f, (float)(u->now - s->at) / 1000.0f) : 0.0f;
    s->at = u->now | 1u;
    const float track = plane_track(&u->snap, p, u->now), ft = p->has_alt ? (float)p->alt : 0.0f;
    if (p->icao != s->icao) {                          // another plane: the needles swing to it, the counter is there at once
        s->icao = p->icao;
        s->alt = ft;
        s->hdg = track;
        s->turn = 0;
        s->ball_at = s->card_at = u->now | 1u;         // on the layer till the background has the panel
    }
    if (dt > 0.0f && plane_lost(u, p)) {               // the gyro runs down: the ball comes to rest, the rest stop
        s->turn = ease6(s->turn, (float)p->turn / 10.0f, 1.2f, dt);
        s->pitch = ease6(s->pitch, -7.0f, 1.8f, dt);
        s->roll = ease6(s->roll, 21.0f, 1.8f, dt);
    } else if (dt > 0.0f) {
        s->turn = ease6(s->turn, (float)p->turn / 10.0f, 1.2f, dt);
        float ias, mach;
        air_of(p, ft, &ias, &mach);
        float bank = 0, pitch = 0;
        if (!p->ground) {
            const float tas = mach * sound_at(ft);
            bank = clampf(atanf(s->turn * D2R * tas * KT_MS / 9.81f) / D2R, -45, 45);
            const float path = atan2f((float)p->vrate * FPM_MS, fmaxf(tas * KT_MS, 20.0f)) / D2R;
            const float cruise = p->kind == KIND_HEAVY ? 300.0f : p->kind == KIND_JET || p->kind == KIND_FAST ? 290.0f :
                                 p->kind == KIND_BIZJET ? 240.0f : p->kind == KIND_LIGHT || p->kind == KIND_GLIDER ? 110.0f : 0.0f;
            if (cruise > 0.0f) {                       // the angle a wing flies at: more as it goes slower
                const float k = cruise / fmaxf(ias, 0.45f * cruise);
                pitch = path + fminf(12.0f, 2.5f * k * k / cosf(bank * D2R));
            } else if (p->kind == KIND_HELI || p->kind == KIND_DRONE) {
                pitch = path - fminf(5.0f, ias / 25.0f);   // a rotor leant forward to go: the nose a little down
            } else {
                pitch = path;
            }
        }
        s->ias = ease6(s->ias, ias, 0.3f, dt);
        s->mach = ease6(s->mach, p->ground ? 0.0f : mach, 0.3f, dt);
        s->alt = fabsf(ft - s->alt) > 1500.0f ? ft : ease6(s->alt, ft, 0.15f, dt);
        s->vs = ease6(s->vs, (float)p->vrate, 0.8f, dt);   // a vertical speed indicator is the slowest of them
        s->pitch = ease6(s->pitch, pitch, 0.6f, dt);
        s->roll = ease6(s->roll, bank, 0.8f, dt);
        s->hdg = wrap360(s->hdg + turn_of(s->hdg, track) * (1.0f - expf(-dt / 0.3f)));
    }
    if (!s_still.px && S6.h <= STILL_ROWS) s_still.px = malloc((size_t)S6.w * (size_t)S6.h * sizeof(uint32_t));   // on one task
    const int made = six_sprites(s);
    if (made & 1) s->ball_at = u->now | 1u;
    if (made & 2) s->card_at = u->now | 1u;
}

/* --- the needles, the ball, the card, the drums: the moving layer --- */

/* a point at (px, py) of something turned by a (radians, clockwise) round (cx, cy) */
static void turned(float cx, float cy, float a, float px, float py, float *x, float *y)
{
    const float c = cosf(a), s = sinf(a);
    *x = cx + px * c - py * s;
    *y = cy + px * s + py * c;
}

static void quad(canvas_t *cv, float cx, float cy, float a, const float *q, int n, float ox, float oy, uint32_t col, int al_)
{
    float p[16];
    const float c = a != 0.0f ? cosf(a) : 1.0f, s = a != 0.0f ? sinf(a) : 0.0f;
    for (int k = 0; k < n; k++) {
        p[2 * k] = cx + q[2 * k] * c - q[2 * k + 1] * s + ox;
        p[2 * k + 1] = cy + q[2 * k] * s + q[2 * k + 1] * c + oy;
    }
    float ya = p[1], yb = p[1];                         // the band it is drawn in may not have it: no edges set up then
    for (int k = 1; k < n; k++) {
        ya = fmn(ya, p[2 * k + 1]);
        yb = fmx(yb, p[2 * k + 1]);
    }
    if (gfx_touches(cv, ifloor(ya) - 1, (int)yb + 2)) gfx_poly(cv, p, n, col, al_);
}

static void pointer(canvas_t *cv, const dial_t *c, float a, float tip)
{
    if (!gfx_touches(cv, c->cy - c->R, c->cy + c->R)) return;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy;
    const float tail[8] = { -R * 0.045f, 0, R * 0.045f, 0, R * 0.045f, R * 0.24f, -R * 0.045f, R * 0.24f };
    const float blade[10] = { -R * 0.04f, 0, -R * 0.025f, -R * tip * 0.75f, 0, -R * tip, R * 0.025f, -R * tip * 0.75f, R * 0.04f, 0 };
    const float ox = R * 0.02f, oy = R * 0.035f;       // its shadow on the face
    quad(cv, X, Y, a, tail, 4, ox, oy, 0x00030Cu, al(0.45f));
    quad(cv, X, Y, a, blade, 5, ox, oy, 0x00030Cu, al(0.45f));
    quad(cv, X, Y, a, tail, 4, 0, 0, 0x1B2C48u, 255);
    quad(cv, X, Y, a, blade, 5, 0, 0, HIGH, 255);
    const float hr = fmx(2.0f, R * 0.08f);             // the hub
    if (!gfx_touches(cv, c->cy - (int)hr - 2, c->cy + (int)hr + 2)) return;
    gfx_disc(cv, X, Y, hr, 0x0B1424u, 255);
    gfx_ring(cv, X, Y, hr, 1.0f, 0x4A5F80u, 255);
}

/* a colour over what is made aside, only where something is: the disc's edge cuts whatever goes past it */
static inline void spr_mix(const spr_t *s, int x, int y, uint32_t c, uint32_t a)
{
    x -= s->x;
    y -= s->y;
    if (!a || x < 0 || y < 0 || x >= s->side || y >= s->side) return;
    uint32_t *p = &s->px[y * s->side + x];
    if (*p >> 24) *p = blend(*p, c, a > 256u ? 256u : a) | (*p & 0xFF000000u);
}

static void spr_line(const spr_t *s, float x0, float y0, float x1, float y1, float w, uint32_t c)
{
    const float dx = x1 - x0, dy = y1 - y0, il2 = 1.0f / fmx(dx * dx + dy * dy, 1e-6f), h = w * 0.5f + 0.5f, far2 = h * h;
    const int xa = ifloor(fmn(x0, x1) - h - 0.5f), xb = (int)(fmx(x0, x1) + h + 1.5f);
    const int ya = ifloor(fmn(y0, y1) - h - 0.5f), yb = (int)(fmx(y0, y1) + h + 1.5f);
    for (int y = ya; y <= yb; y++) {
        for (int x = xa; x <= xb; x++) {
            const float px = (float)x - x0, py = (float)y - y0, t = clampf((px * dx + py * dy) * il2, 0, 1);
            const float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
            if (d2 >= far2) continue;
            const float k = cover(h - sqrtf(d2));
            if (k > 0.0f) spr_mix(s, x, y, c, (uint32_t)(k * 256.0f));
        }
    }
}

/* a figure turned by ang (radians, clockwise), its ink's middle at (cx, cy): the card's numerals turn with it, their
 * tops to its edge, and the ball's with the ball. each letter read between its pixels */
static void spr_fig(const spr_t *sp, const font_t *f, const char *s, float cx, float cy, float ang, uint32_t c)
{
    const glyph_t *gl[6];
    int pen[6], n = 0, w = 0;
    for (const char *p = s; *p && n < 6; p++) {
        const glyph_t *g = glyph_of(f, (uint8_t)*p);
        if (!g) continue;
        gl[n] = g;
        pen[n] = w;
        w += g->adv;
        n++;
    }
    const float mx = (float)w * 0.5f, my = (float)(f->ascent + 1) * 0.5f, cs = cosf(ang), sn = sinf(ang);
    const float ry = fmx(my, (float)f->line_h - my), half = sqrtf(mx * mx + ry * ry) + 1.5f;
    for (int y = ifloor(cy - half); y <= (int)(cy + half) + 1; y++) {
        for (int x = ifloor(cx - half); x <= (int)(cx + half) + 1; x++) {
            const float dx = (float)x - cx, dy = (float)y - cy;
            const float u = dx * cs + dy * sn + mx, v = -dx * sn + dy * cs + my;
            int sum = 0;
            for (int k = 0; k < n; k++) {
                const float gx = u - (float)(pen[k] + gl[k]->xo) - 0.5f, gy = v - (float)gl[k]->yo - 0.5f;
                if (gx < -1.0f || gy < -1.0f || gx > (float)gl[k]->w || gy > (float)gl[k]->h) continue;
                const int ix = ifloor(gx), iy = ifloor(gy);
                const float fx = gx - (float)ix, fy = gy - (float)iy;
                const float q = (float)ink_at(f, gl[k], ix, iy) * (1.0f - fx) * (1.0f - fy) + (float)ink_at(f, gl[k], ix + 1, iy) * fx * (1.0f - fy) +
                                (float)ink_at(f, gl[k], ix, iy + 1) * (1.0f - fx) * fy + (float)ink_at(f, gl[k], ix + 1, iy + 1) * fx * fy;
                sum += (int)(q * 16.0f);
            }
            if (sum > 0) spr_mix(sp, x, y, c, sum >= 240 ? 256u : (uint32_t)sum * 256u / 240u);
        }
    }
}

/* what is made aside, on the layer as it is */
static void spr_put(canvas_t *cv, const spr_t *s)
{
    if (!s->ok || !s->side || !gfx_touches(cv, s->y, s->y + s->side)) return;
    const int ia = imx(0, -s->x), ib = imn(s->side, GFX_PW - s->x);
    for (int j = 0; j < s->side; j++) {
        uint32_t *row = gfx_row(cv, s->y + j);
        if (!row) continue;
        const uint32_t *p = s->px + j * s->side;
        for (int i = ia; i < ib; i++) {
            const uint32_t a = p[i] >> 24;
            if (a) put(row, s->x + i, p[i] & 0xFFFFFFu, a == 255u ? 256u : a);
        }
    }
}

/* the ball's window, made once: how much of each pixel is in it, and how much of the glass's light falls there */
static void ball_maps(void)
{
    const spr_t *sp = &S6.ball;
    const dial_t *c = &S6.adi;
    const float rw = (float)c->R * WINDOW6, X = (float)c->cx, Y = (float)c->cy;
    for (int j = 0; j < sp->side; j++) {
        const float y = (float)(sp->y + j), dy = y - Y;
        for (int i = 0; i < sp->side; i++) {
            const float x = (float)(sp->x + i), dx = x - X;
            s_pics->ball_k[j * sp->side + i] = (uint8_t)(cover(rw + 0.5f - sqrtf(dx * dx + dy * dy)) * 255.0f + 0.5f);
            s_pics->ball_g[j * sp->side + i] = (uint8_t)(glare_a(c, x, y) * 256.0f);
        }
    }
    S6.maps = 1;
}

/* the attitude's ball for a pitch and a bank, degrees: the sky, the earth, the horizon, the ladder and its numbers,
 * under the glass */
static void ball_make(float pitch, float roll)
{
    const spr_t *sp = &S6.ball;
    if (!S6.maps) ball_maps();
    const dial_t *c = &S6.adi;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy, ppd = R * 0.045f, sh = pitch * ppd;
    const float cr = cosf(roll * D2R), sr = sinf(roll * D2R), hl = fmx(1.0f, R * 0.03f) * 0.5f + 0.5f;
    const float span = 1.4f * R, isp = 1.0f / span;
    static const int LAT[6] = { -20, -10, -5, 5, 10, 20 };
    float lat[6], len[6];
    for (int l = 0; l < 6; l++) {                      // the pitch ladder: 5 short, 10 and 20 long
        lat[l] = (float)LAT[l] * ppd;
        len[l] = (abs(LAT[l]) == 5 ? R * 0.1f : R * 0.3f) + 0.5f;
    }
    for (int j = 0; j < sp->side; j++) {
        uint32_t *row = sp->px + j * sp->side;
        const uint8_t *kk = s_pics->ball_k + j * sp->side, *gg = s_pics->ball_g + j * sp->side;
        const float dy = (float)(sp->y + j) - Y;
        for (int i = 0; i < sp->side; i++) {
            if (!kk[i]) {
                row[i] = 0;
                continue;
            }
            // the ball's own place under this pixel: turned back by the bank, the pitch taken off
            const float dx = (float)(sp->x + i) - X, bx = dx * cr - dy * sr, by = dx * sr + dy * cr - sh;
            uint32_t col;
            if (by < 0.0f) {
                const float t = clampf((by + span) * isp, 0, 1);
                col = t < 0.62f ? mixc(0x0A2548u, 0x1B5E98u, t * (1.0f / 0.62f)) : mixc(0x1B5E98u, 0x3AA6DAu, (t - 0.62f) * (1.0f / 0.38f));
            } else {
                const float t = clampf(by * isp, 0, 1);
                col = t < 0.4f ? mixc(0x6B4420u, 0x462A10u, t * 2.5f) : mixc(0x462A10u, 0x1D1006u, (t - 0.4f) * (1.0f / 0.6f));
            }
            float k = cover(hl - fabsf(by));           // the horizon
            const float ax = fabsf(bx);
            for (int l = 0; l < 6; l++) {
                const float d = fabsf(by + lat[l]);
                if (d < hl) k = fmx(k, cover(hl - d) * cover(len[l] - ax));
            }
            if (k > 0.0f) col = mixc(col, HIGH, k);
            if (gg[i]) col = blend(col, 0xC8E1FFu, gg[i]);
            row[i] = col | (uint32_t)kk[i] << 24;
        }
    }
    char t[12];
    const font_t *f = fig_font(least6(0.17f, R) * 0.9f);
    for (int l = 0; l < 6; l++) {                      // the ladder's numbers turn with it
        if (abs(LAT[l]) == 5) continue;
        snprintf(t, sizeof t, "%d", abs(LAT[l]));
        for (int s = -1; s <= 1; s += 2) {
            float x, y;
            turned(X, Y, -roll * D2R, (float)s * R * 0.45f, -(float)LAT[l] * ppd + sh, &x, &y);
            spr_fig(sp, f, t, x, y, -roll * D2R, HIGH);
        }
    }
    S6.ball.a = pitch;
    S6.ball.b = roll;
    S6.ball.ok = 1;
}

/* over the ball: the bank pointer turning with it, and the aeroplane, fixed, amber, its shadow on the ball */
static void adi_marks(canvas_t *cv, float roll)
{
    const dial_t *c = &S6.adi;
    if (!gfx_touches(cv, c->cy - c->R, c->cy + c->R)) return;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy;
    const float bp[6] = { 0, R * 0.775f, -R * 0.05f, R * 0.68f, R * 0.05f, R * 0.68f };
    quad(cv, X, Y, -roll * D2R, bp, 3, 0, 0, WIRE, 255);
    const float th = fmaxf(1.5f, R * 0.04f), ox = R * 0.015f, oy = R * 0.03f;
    for (int pass = 0; pass < 2; pass++) {
        const uint32_t col = pass ? RADIO : 0x000000u;
        const int a = pass ? 255 : al(0.5f);
        const float sx = pass ? 0.0f : ox, sy = pass ? 0.0f : oy;
        for (int s = -1; s <= 1; s += 2) {
            const float x0 = s > 0 ? R * 0.17f : -R * 0.58f, x1 = s > 0 ? R * 0.17f : -R * 0.205f;
            const float w1[8] = { x0, -th / 2, x0 + R * 0.41f, -th / 2, x0 + R * 0.41f, th / 2, x0, th / 2 };
            const float w2[8] = { x1, -th / 2, x1 + R * 0.035f, -th / 2, x1 + R * 0.035f, R * 0.09f, x1, R * 0.09f };
            quad(cv, X, Y, 0, w1, 4, sx, sy, col, a);
            quad(cv, X, Y, 0, w2, 4, sx, sy, col, a);
        }
        gfx_disc(cv, X + sx, Y + sy, fmaxf(1.5f, R * 0.035f), col, a);
    }
}

/* the heading card's disc as the light falls on it: made once, the ticks and the numerals go over a copy of it */
static void card_light(void)
{
    const spr_t *sp = &S6.card;
    const dial_t *c = &S6.hdg;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy, cr = R * CARD6;
    grad_t disc = { 1, X - 0.25f * cr, Y - 0.3f * cr, 0.05f * cr, X, Y, cr, 2, { 0, 1 }, { 0x13284Au, 0x081329u }, { 1, 1 }, 0, 0, { 0 } };
    grad_prep(&disc);
    for (int j = 0; j < sp->side; j++) {
        uint32_t *row = s_pics->card_lit + j * sp->side;
        const float y = (float)(sp->y + j), dy = y - Y;
        for (int i = 0; i < sp->side; i++) {
            const float x = (float)(sp->x + i), dx = x - X, edge = cover(cr + 0.5f - sqrtf(dx * dx + dy * dy));
            if (edge <= 0.0f) {
                row[i] = 0;
                continue;
            }
            uint32_t col;
            float a;
            grad_at(&disc, x, y, &col, &a);
            glare_at(c, x, y, &col, col);
            row[i] = col | (uint32_t)(edge * 255.0f + 0.5f) << 24;
        }
    }
    S6.lit = 1;
}

/* the heading card turned to hdg, degrees: a tick every 10, longer every 30, the numerals with their tops to its edge */
static void card_make(float hdg)
{
    const spr_t *sp = &S6.card;
    if (!sp->side) return;                             // no memory for it
    if (!S6.lit) card_light();
    memcpy(sp->px, s_pics->card_lit, (size_t)sp->side * (size_t)sp->side * sizeof(uint32_t));
    const dial_t *c = &S6.hdg;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy, cr = R * CARD6;
    for (int d = 0; d < 360; d += 10) {
        const int lg = d % 30 == 0;
        const float a = ((float)d - hdg) * D2R, r0 = cr * (lg ? 0.85f : 0.91f), r1 = cr * 0.98f;
        spr_line(sp, X + sinf(a) * r0, Y - cosf(a) * r0, X + sinf(a) * r1, Y - cosf(a) * r1, fmaxf(1.0f, (lg ? 0.03f : 0.015f) * R), HIGH);
    }
    char t[12];
    for (int d = 0; d < 360; d += 30) {
        const float a = ((float)d - hdg) * D2R;
        const char *s = d == 0 ? "N" : d == 90 ? "E" : d == 180 ? "S" : d == 270 ? "W" : NULL;
        if (!s) {
            snprintf(t, sizeof t, "%d", d / 10);
            s = t;
        }
        spr_fig(sp, fig_font(least6(d % 90 ? 0.18f : 0.2f, R)), s, X + sinf(a) * cr * 0.71f, Y - cosf(a) * cr * 0.71f, a, HIGH);
    }
    S6.card.a = hdg;
    S6.card.ok = 1;
}

/* over the card: the aeroplane, fixed in the middle, amber, nose up, its shadow on the card */
static void card_plane(canvas_t *cv)
{
    const dial_t *c = &S6.hdg;
    if (!gfx_touches(cv, c->cy - c->R, c->cy + c->R)) return;
    const float R = (float)c->R, X = (float)c->cx, Y = (float)c->cy;
    const float body[12] = { 0, -0.34f, 0.03f, -0.27f, 0.025f, 0.22f, 0, 0.3f, -0.025f, 0.22f, -0.03f, -0.27f };
    const float wing[8] = { 0.03f, -0.08f, 0.3f, 0.02f, 0.3f, 0.07f, 0.03f, 0.04f };
    const float tail[8] = { 0.025f, 0.22f, 0.11f, 0.28f, 0.11f, 0.32f, 0, 0.3f };
    for (int pass = 0; pass < 2; pass++) {
        const uint32_t col = pass ? RADIO : 0x000000u;
        const int a = pass ? 255 : al(0.5f);
        const float sx = pass ? 0.0f : R * 0.015f, sy = pass ? 0.0f : R * 0.03f;
        float q[12];
        for (int k = 0; k < 12; k++) q[k] = body[k] * R;
        quad(cv, X, Y, 0, q, 6, sx, sy, col, a);
        for (int m = -1; m <= 1; m += 2) {
            float w[8], tl[8];
            for (int k = 0; k < 4; k++) {
                w[2 * k] = wing[2 * k] * R * (float)m;
                w[2 * k + 1] = wing[2 * k + 1] * R;
                tl[2 * k] = tail[2 * k] * R * (float)m;
                tl[2 * k + 1] = tail[2 * k + 1] * R;
            }
            quad(cv, X, Y, 0, w, 4, sx, sy, col, a);
            quad(cv, X, Y, 0, tl, 4, sx, sy, col, a);
        }
    }
}

/* drums.js: the lowest turns smoothly, the others when it rolls over */
static void odometer(float value, int n, float *out)
{
    const float v = fmaxf(0, value), low = fmodf(v, 10.0f), roll = fmaxf(0, low - 9.0f);
    out[n - 1] = low;
    int carry = 1;
    float p = 1.0f;
    for (int j = 1; j < n; j++) {
        carry = carry && (int)floorf(v / p) % 10 == 9;
        p *= 10.0f;
        out[n - 1 - j] = (float)((int)floorf(v / p) % 10) + (carry ? roll : 0.0f);
    }
}

/* drums in a window, each turning to the next as its fraction grows; under 10,000 ft the first shows stripes */
static void drums(canvas_t *cv, const win_t *w, const float *v, int n, int stripes)
{
    if (!gfx_touches(cv, w->y, w->y + w->h)) return;
    canvas_t k = *cv;                                  // the window's rows alone: the digits rolling out of it are cut
    const int y0 = imx(w->y, cv->y0), y1 = imn(w->y + w->h, cv->y0 + cv->h);
    if (y1 <= y0) return;
    k.px = cv->px + (y0 - cv->y0) * GFX_PW;
    k.y0 = y0;
    k.h = y1 - y0;
    fill(&k, w->x, w->y, w->w, w->h, 0x01040Cu, 255);
    const float sw = (float)w->w / (float)n;
    const font_t *f = fig_font(w->px);
    for (int j = 0; j < n; j++) {
        const float d = floorf(v[j]), fr = v[j] - d, x = (float)w->x + sw * ((float)j + 0.5f);
        if (j == 0 && stripes && v[j] < 1.0f) {
            const int xa = (int)lroundf((float)w->x + sw * (float)j) + 1, xb = (int)lroundf((float)w->x + sw * (float)(j + 1)) - 1;
            const int u4 = uu(4), u2 = uu(2);
            for (int y = y0; y < y1; y++) {
                uint32_t *row = gfx_row(&k, y);
                for (int px = xa; px < xb; px++) {
                    const int s = ((px - xa) - (w->y + w->h - y)) % u4;
                    row[px] = ((s + u4) % u4 < u2 ? 0x111111u : 0xFFD23Au) | GFX_OPAQUE;
                }
            }
            continue;
        }
        char t[2] = { (char)('0' + (int)d % 10), 0 };
        fig(&k, f, t, x, (float)w->y + (float)w->h / 2.0f - fr * (float)w->h, HIGH, 255, T_CENTRE);
        t[0] = (char)('0' + ((int)d + 1) % 10);
        fig(&k, f, t, x, (float)w->y + (float)w->h / 2.0f + (1.0f - fr) * (float)w->h, HIGH, 255, T_CENTRE);
    }
    for (int y = y0; y < y1; y++) {                      // the drums round: darker at the top and the foot
        const float t = (float)(y - w->y) / (float)imx(1, w->h - 1);
        const float a = t < 0.3f ? 0.7f * (1.0f - t / 0.3f) : t > 0.7f ? 0.6f * (t - 0.7f) / 0.3f : 0.0f;
        if (a <= 0.0f) continue;
        uint32_t *row = gfx_row(&k, y);
        for (int x = w->x; x < w->x + w->w; x++) row[x] = gfx_mix(row[x], 0x00030Au, (uint32_t)(a * 256.0f)) | GFX_OPAQUE;
    }
}

/* the ball and the card made again if what they show moved enough to see: a tenth of a degree of pitch moves the ball
 * a sixth of a pixel, a quarter of a degree turns the card's edge as much. 1: the ball made, 2: the card */
static int six_sprites(const bigsix_t *s)
{
    int made = 0;
    if (S6.ball.side && (!S6.ball.ok || fabsf(s->pitch - S6.ball.a) >= 0.1f || fabsf(s->roll - S6.ball.b) >= 0.2f)) {
        ball_make(s->pitch, s->roll);
        made |= 1;
    }
    if (S6.card.side && (!S6.card.ok || fabsf(turn_of(S6.card.a, s->hdg)) >= 0.25f)) {
        card_make(s->hdg);
        made |= 2;
    }
    return made;
}

/* the needles and the drums, and the ball and the card while they turn: the moving layer's */
void bigsix_moving(const ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, S6.y, S6.y + S6.h)) return;
    const bigsix_t *s = &u->bigr.six;
#if RADAR_OVERLAY
    // and a while after they stop: till the background drawn since has them, as the radar's compass
    if (s->ball_at && u->now - s->ball_at < 2500u) {
        spr_put(cv, &S6.ball);
        adi_marks(cv, s->roll);
    }
    if (s->card_at && u->now - s->card_at < 2500u) {
        spr_put(cv, &S6.card);
        card_plane(cv);
    }
#endif
    float v[3];
    const win_t mw = mach_window();
    odometer(clampf(s->mach * 100.0f, 0, 99), 2, v);
    drums(cv, &mw, v, 2, 0);
    pointer(cv, &S6.asi, speed_angle(s->ias), 0.9f);
    const win_t aw = alt_window();
    const float alt = fmaxf(0, s->alt);
    odometer(alt / 100.0f, 3, v);
    drums(cv, &aw, v, 3, 1);
    pointer(cv, &S6.alt, fmodf(alt, 1000.0f) / 1000.0f * PI2, 0.92f);
    pointer(cv, &S6.vsi, rate_angle(s->vs), 0.9f);
}

#endif
