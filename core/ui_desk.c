/* the OWLOS desktop, golden: the owl in the middle, its apps in tiles three a side, an amber spiral out of the owl
 * into an ellipse round everything. golden is three things here you can measure: each tile is a golden rectangle
 * cut at its golden section, the live picture in the smaller part, the words in the larger; the ellipse is phi
 * times as wide as it is tall, as far as the screen lets it; the spiral grows phi times a quarter turn, out of the
 * owl's amber ring, itself phi times the owl's glass. the line from each tile to the owl is a piece of such a spiral
 * too, merging into the owl's cyan ring along its tangent.
 * nothing moves for show: the spiral and the ellipse are drawn once when the desk comes up, each tile lighting as
 * the line passes it; a dash runs out along a tile's line when the board asks its server and back when the answer
 * comes; the owl looks at the tile asked and at the one that got it; each picture lives by its data. desk_frame
 * works the frame out, the strips only read it (the second core draws every other one) */
#include "ui_int.h"
#include "sun.h"
#include "desk_icons.h"
#include "ui_smalldesk.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if UI_DESK

#define PHI        1.61803399f
#define PI_F       3.14159265f
#define GB         0.30634896f        /* ln(phi) / (pi / 2): a golden spiral, phi times wider a quarter turn on */
#define SPIRAL_MS  1400u              /* the spiral drawn out of the owl when the desk comes up */
#define ELLIPSE_MS 1000u              /* then the ellipse round everything; each tile lights as the line passes it */
#define DEAF_MS    250u               /* the desk just back takes no tap: a double tap on the house would open what is under it.
                                         no longer: taps were lost, and the finger tapped again */
#define OUT_MS     700u               /* a question's dash, out from the owl to the tile */
#define BACK_MS    800u               /* the answer's, back */
#define FAIL_MS    1400u              /* no answer: the line's far end goes red and fades */
/* the spiral's pieces, and the ellipse's; a tile's line's. on the round glass half as many: there the curves are short,
 * the pieces were a pixel or two, and each one's setting up (floats, in software on the C3) was a third of the frame.
 * 2 to 8 px a piece there now, a circle's bend in one a tenth of a pixel */
#define NSP        (RADAR_ROUND ? 60 : 120)
#define NGL        (RADAR_ROUND ? 16 : 32)
#define DIAL_STEP  20                 /* the most pieces of a round dial's step (15) and of a corner (5), as gfx_arc */
#define DIAL_CORNER 8
#define NDUST      150                /* the amber's fine dust along the spiral and the ellipse */
#define NFINE      170                /* the drawing's fine specks over the whole sky, cool */
#define SUN_R      2.5f               /* the sun's disc on the owl's compass, k; the moon's a third more */
#define BRAND      RGB(255, 184, 72)  /* the site's yellow bar (site/index.html #bar), the same in every theme */
#define INK        RGB(3, 8, 26)
#define WHITE      RGB(255, 255, 255)
/* the desk's room across and its words: on the e-paper the keys' strip takes the right edge (ui_paper.c), the words are
 * the paper's own, and a tile is narrower than golden so the owl keeps its room between the middle ones */
#if RADAR_EPAPER
#define DESK_W  ((float)(GFX_W - PAPER_KEYS_W))
#define DESK_FS (&FONT_PAPER_S)
#define DESK_FN (&FONT_PAPER_M)
#define PD_TW   130.0f
#define PD_M    3.0f
#else
#define DESK_W  ((float)GFX_W)
#define DESK_FS (&FONT_SMALL)
#define DESK_FN (&FONT_MEDIUM)
#endif

/* the servers: which of net_t's it is (-1 none yet), how often it is asked (0: only while its app is open) */
enum { S_LOL, S_FI, S_OSM, S_METEO, S_AIS, S_SITE, NSRC };
static const struct { const char *name; int8_t net; uint32_t every; } SRC[NSRC] = {
    { "ADSB.LOL", NSRC_LOL, 5000u }, { "ADSB.FI", NSRC_FI, 5000u }, { "OSM TILES", NSRC_OSM, 0u },
    { "OPEN-METEO", NSRC_METEO, 1800000u }, { "OPEN WATERS", NSRC_SEA, 0u }, { "OUR SITE", NSRC_SITE, 43200000u },
};

/* the apps: their side and row, the server each lives on (-1: on the board itself, then what it says instead) */
enum { A_RADAR, A_SKY, A_WEATHER, A_SHIPS, A_SCAN, A_MAP, NAPPS };
static const struct { const char *name; uint8_t left, row; int8_t src; const char *from; } APP[NAPPS] = {
    { "RADAR", 1, 0, S_LOL, NULL }, { "SKY", 0, 1, -1, "ON BOARD" }, { "WEATHER", 0, 0, S_METEO, NULL },
    { "SHIPS", 0, 2, S_AIS, NULL }, { "WIFI SCAN", 1, 2, -1, RADAR_AIR_LISTEN ? "OWN RADIO" : "ITS C6 RADIO" }, { "MAP", 1, 1, S_OSM, NULL },
};

#if RADAR_BIG
_Static_assert((int)DESK_A_RADAR == (int)A_RADAR && (int)DESK_A_SKY == (int)A_SKY && (int)DESK_A_WEATHER == (int)A_WEATHER &&
               (int)DESK_A_SHIPS == (int)A_SHIPS && (int)DESK_A_SCAN == (int)A_SCAN && (int)DESK_A_MAP == (int)A_MAP,
               "ui_int.h DESK_A_* are the apps' A_*");
#endif

/* the round glass has four of them, a chronograph's dials round the owl: SKY at twelve o'clock, RADAR at nine, WEATHER
 * at three, MAP at six (degrees from east, clockwise, as the screen's y runs down). the others are laid out for a square
 * screen */
static inline int app_on(int i) { return !RADAR_ROUND || i == A_RADAR || i == A_WEATHER || i == A_MAP || i == A_SKY; }
#if RADAR_ROUND
static float app_ang(int i) { return i == A_RADAR ? 180.0f : i == A_WEATHER ? 0.0f : i == A_SKY ? 270.0f : 90.0f; }
#endif

enum { ST_OK, ST_SLOW, ST_FAIL, ST_NOWIFI, ST_STANDBY, ST_IDLE, ST_NONE, ST_BOARD };
enum { DC_NONE, DC_HUB, DC_SUN, DC_MOON, DC_UP };
enum { H_APP = 0, H_HUB = 10, H_GEAR = 11, H_HOME = 12, H_SUN = 31, H_MOON = 32, H_GOLD = 33, H_CARD = 40, H_THEME = 41 };   /* H_THEME + the colours' number */
#if RADAR_BIG
_Static_assert(DESK_H_APP == H_APP && DESK_H_GEAR == H_GEAR && DESK_H_HOME == H_HOME,
               "ui_int.h DESK_H_* are the desk's H_*");
_Static_assert(DESK_H_HUB == H_HUB && DESK_H_CARD == H_CARD && DESK_H_THEME == H_THEME && BIG_H_PANELS > H_THEME + 8 &&
               BIG_H_MAP > BIG_H_PANELS && HIT_DESK_MAP < HIT_DESK_HOME, "ui_int.h DESK_H_* are the desk's H_*: the owl's card's too");
#endif
#if RADAR_DESK3D
_Static_assert((int)SMALL_RADAR == (int)A_RADAR && (int)SMALL_SKY == (int)A_SKY && (int)SMALL_WEATHER == (int)A_WEATHER &&
               (int)SMALL_SHIPS == (int)A_SHIPS && (int)SMALL_SCAN == (int)A_SCAN && (int)SMALL_MAP == (int)A_MAP,
               "ui_smalldesk.h SMALL_* are the apps' A_*");
_Static_assert(SMALL_H_APP == H_APP && SMALL_H_HUB == H_HUB && SMALL_H_GEAR == H_GEAR && SMALL_H_HOME == H_HOME && SMALL_H_CARD == H_CARD &&
               SMALL_H_ALL > H_THEME + 8 && SMALL_CARD_ALL > DC_UP, "ui_smalldesk.h SMALL_H_* are the desk's H_*, its own past them");
#endif

/* --- the layout, from the screen's size once: k the screen's short side over 240 --- */
typedef struct { float x, y; } pt_t;
static struct {
    int ready, bar;
    float k, cx, cy, ea, eb, R, Rc, Ra, Ro, tw, th, sum_room;
    float rs;                        /* the round glass: a dial's radius */
    struct { float x, y, cx, cy, pic, lit; } t[NAPPS];
    const font_t *fn;                /* the tiles' names and the owl's: phi times the small words, near enough */
    char board[12];
} L;
/* the desk's picture: the tiles' lines, the spiral and the ellipse, the dust, the specks, the compass's ticks. 9 KB,
 * made when the desk comes up and let go when an app takes the screen (desk_frame). held for good they were 9 KB
 * less for every app, and the 3.5"'s square map then had no room to read a tile in (2026-12-09) */
typedef struct {
    pt_t ln[NAPPS][NGL + 1];
    float lc[NAPPS][NGL + 1];
    pt_t sp[NSP + 1], el[NSP + 1];
    /* what stands still, placed once rather than worked out again on every strip: the dust (where, from when, how
     * bright, its own pace and phase of twinkling), the fine specks, the compass's ticks */
    struct { float x, y; uint16_t at_ms; uint8_t a, pace, ph; } dust[NDUST];
    struct { float x, y; uint8_t a, pace, ph, big; } fine[NFINE];
    float tick[12][4];
#if RADAR_ROUND
    /* a dial's frame from its middle, as gfx_arc draws it: the step's arc and its two ends down to the ring, each
     * dial's own; the corners' arcs and their glows, the same on every dial. two sines a point, on every strip, were
     * a tenth of the C3's frame */
    pt_t step[NAPPS][DIAL_STEP + 1], stem[NAPPS][2][2], corner[4][DIAL_CORNER + 1], cglow[4];
    uint8_t nstep[NAPPS], ncorner[4];
#endif
} desk_pic_t;
static desk_pic_t *P;                /* NULL: the desk is not on the screen, or there was no memory for it */

static float wrapd(float d)
{
    while (d > 180.0f) d -= 360.0f;
    while (d <= -180.0f) d += 360.0f;
    return d;
}
#if RADAR_ROUND
// the gaps between the top dials, where the bar's things stand (d_bar): how far each is from the middle, and how high
static float rgap_x(void) { return 66.5f * L.k; }
static float rgap_y(void) { return L.cy - 65 * L.k; }
#endif
static float hash01(uint32_t i)
{
    uint32_t h = i * 2654435761u;
    h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
    return (float)(h & 0xFFFFu) / 65535.0f;
}
static int in_tile(float x, float y, int i, float mg)
{
#if RADAR_ROUND
    const float dx = x - L.t[i].cx, dy = y - L.t[i].cy, r = L.rs + mg;   // a dial
    return app_on(i) && dx * dx + dy * dy < r * r;
#else
    return x > L.t[i].x - mg && x < L.t[i].x + L.tw + mg && y > L.t[i].y - mg && y < L.t[i].y + L.th + mg;
#endif
}
// the owl's name, low between the bottom tiles where the desk has room for it, over the ellipse: the summary's
// baseline, and the name's over it
#if !RADAR_ROUND                                      /* the round glass has them at twelve */
static float sum_base(void) { return L.cy + L.eb - 5.0f * L.k; }
static float name_base(void) { return sum_base() - 3.0f * L.k - (float)FONT_ASCENT(DESK_FS); }
#endif

// the spiral, phi times further out a quarter turn, narrowed by sx_end at its top so it stays clear of the tiles
static void spiral_with(float turn, float start, float sx_end)
{
    for (int i = 0; i <= NSP; i++) {
        const float th = turn * (float)i / NSP, u = (float)i / NSP;
        const float r = L.Ra * powf(PHI, th / (PI_F / 2)), sx = 1.0f - (1.0f - sx_end) * powf(u, 1.5f);
        P->sp[i].x = L.cx + cosf(start + th) * r * sx;
        P->sp[i].y = L.cy + sinf(start + th) * r;
    }
}

static int spiral_clear(void)
{
    for (int i = 0; i <= NSP; i++)
        for (int t = 0; t < NAPPS; t++)
            if ((!RADAR_ROUND || t != A_SKY) && in_tile(P->sp[i].x, P->sp[i].y, t, 2 * L.k)) return 0;   // round: it runs up into SKY's dial
    return 1;
}

/* --- the golden lines: a piece of a golden spiral from the owl's cyan ring to a tile. its point at th, mirrored
 * or not, from (1, 0); its tangent keeps one angle to its radius, atan(1 / GB), some 73 degrees --- */
static void gq(float th, int mir, float *x, float *y)
{
    const float e = expf(GB * th);
    *x = e * cosf(th);
    *y = (float)mir * e * sinf(th);
}

/* the piece that leaves the ring at angle a (radians) along its tangent, sgn which way round, and turns (mir) till
 * it heads straight into a left tile at (ex, ey): how far its end misses there, in degrees, and how much it turns.
 * with pts, its n + 1 points from the ring to the tile */
static float golden1(float a, int sgn, int mir, float ex, float ey, float *span, pt_t *pts, int n)
{
    const float t0 = atan2f(1.0f, GB), hs = a + (float)sgn * PI_F / 2;
    float sp = fmodf((float)mir * (PI_F - hs), 2 * PI_F);
    if (sp < 0) sp += 2 * PI_F;
    *span = sp;
    const float sx = L.cx + cosf(a) * L.Ro, sy = L.cy + sinf(a) * L.Ro;
    float qx, qy;
    gq(sp, mir, &qx, &qy);
    const float rho = hs - (float)mir * t0, chord = rho + atan2f(qy, qx - 1.0f);
    if (pts) {
        const float s = sqrtf((ex - sx) * (ex - sx) + (ey - sy) * (ey - sy)) / sqrtf((qx - 1.0f) * (qx - 1.0f) + qy * qy);
        const float cr = cosf(rho), sr = sinf(rho);
        for (int i = 0; i <= n; i++) {
            float px, py;
            gq(sp * (float)i / (float)n, mir, &px, &py);
            const float dx = (px - 1.0f) * s, dy = py * s;
            pts[i].x = sx + dx * cr - dy * sr;
            pts[i].y = sy + dx * sr + dy * cr;
        }
    }
    return wrapd((atan2f(ey - sy, ex - sx) - chord) / D2R);
}

typedef struct { float f, a, span; int8_t mir, sgn, ok; } fit_t;
#define FITS 40
static struct { float x0, x1, y0, y1; } s_text;      /* the owl's name and summary: the lines keep out */
#if !RADAR_ROUND
static const float FRAC[9] = { 0.5f, 0.42f, 0.58f, 0.34f, 0.66f, 0.26f, 0.74f, 0.18f, 0.82f };

// what a line may not do: dip into the ring, leave the screen, cross a tile or the owl's name
static int line_clear(const pt_t *p, int n, int own)
{
    const float k = L.k, ro = L.Ro - 0.3f;
    for (int i = 1; i <= n; i++) {
        const float x = p[i].x, y = p[i].y, dx = x - L.cx, dy = y - L.cy;
        if (dx * dx + dy * dy < ro * ro) return 0;
        if (y < (float)L.bar + 2 * k || y > GFX_H - 2 * k || x < 1 || x > DESK_W - 1) return 0;
        for (int t = 0; t < NAPPS; t++) {
            if (t == own && i >= n - 1) continue;
            if (in_tile(x, y, t, t == own ? 0 : 2 * k)) return 0;
        }
        if (x > s_text.x0 && x < s_text.x1 && y > s_text.y0 && y < s_text.y1) return 0;
    }
    return 1;
}

// every piece into a left tile: each height on its inner edge, either turn, either way round, the owl's near side
static int fits_for(int app, fit_t *out)
{
    static pt_t tmp[NGL + 1];
    int n = 0;
    for (int fi = 0; fi < 9; fi++) {
        const float ex = L.t[app].x + L.tw, ey = L.t[app].y + L.th * FRAC[fi];
        for (int mir = -1; mir <= 1; mir += 2)
            for (int sgn = -1; sgn <= 1; sgn += 2) {
                float pa = 0, pv = 0, span;
                int pok = 0;
                for (int d = 84; d <= 276; d++) {
                    const float a = (float)d * D2R, v = golden1(a, sgn, mir, ex, ey, &span, NULL, 0);
                    const int ok = span >= 35.0f * D2R && span <= 170.0f * D2R;
                    if (ok && pok && (v < 0) != (pv < 0) && fabsf(v - pv) < 60.0f && n < FITS) {
                        float lo = pa, hi = a, lv = pv;
                        for (int j = 0; j < 24; j++) {
                            const float mid = (lo + hi) / 2, mv = golden1(mid, sgn, mir, ex, ey, &span, NULL, 0);
                            if ((mv < 0) == (lv < 0)) { lo = mid; lv = mv; } else hi = mid;
                        }
                        fit_t *c = &out[n++];
                        c->f = FRAC[fi];
                        c->a = (lo + hi) / 2;
                        c->mir = (int8_t)mir;
                        c->sgn = (int8_t)sgn;
                        golden1(c->a, sgn, mir, ex, ey, &c->span, tmp, NGL);
                        c->ok = (int8_t)line_clear(tmp, NGL, app);
                    }
                    pa = a;
                    pv = v;
                    pok = ok;
                }
            }
    }
    return n;
}

// nearest a quarter turn into the middle of the edge
static float fit_score(const fit_t *c) { return fabsf(c->span / D2R - 90.0f) * 0.04f + fabsf(c->f - 0.5f) * 5.0f; }

static int best_fit(const fit_t *c, int n, int prefer_high)
{
    int b = -1;
    for (int pass = 0; pass < 2 && b < 0; pass++)      // what is clear of everything; if none is, the best of the rest
        for (int i = 0; i < n; i++) {
            if (!pass && !c[i].ok) continue;
            if (b < 0) { b = i; continue; }
            const float d = fit_score(&c[i]) - fit_score(&c[b]);
            if (d < -1e-3f || (prefer_high && d < 1e-3f && c[i].a > c[b].a)) b = i;
        }
    return b;
}

/* the left side is fitted and the right one is its mirror; the top and the bottom tiles as a pair, one the other's
 * mirror about the owl, so the side stands still to the eye */
static void fit_lines(void)
{
    /* the tries, 2 KB, only while it fits: kept for good they were 2 KB less for every app. none: no lines */
    L.sum_room = DESK_W;
    for (int i = 0; i < NAPPS; i++) P->lc[i][NGL] = 0;
    fit_t *const top = malloc(3 * FITS * sizeof *top);
    if (!top) return;
    fit_t *const mid = top + FITS, *const bot = mid + FITS;
    const float k = L.k;
    const float half = fmaxf((float)font_width(L.fn, "OWLOS"), (float)font_width(DESK_FS, "6 FAILING")) / 2 + 2 * k;
    s_text.x0 = L.cx - half;
    s_text.x1 = L.cx + half;
    s_text.y0 = name_base() - (float)FONT_ASCENT(L.fn);
    s_text.y1 = sum_base() + 2 * k;
    const int nt = fits_for(A_RADAR, top), nm = fits_for(A_MAP, mid), nb = fits_for(A_SCAN, bot);
    int bt = -1, bb = -1;
    for (int i = 0; i < nt; i++) {
        if (!top[i].ok) continue;
        for (int j = 0; j < nb; j++) {
            if (!bot[j].ok || fabsf(bot[j].f - (1.0f - top[i].f)) > 1e-3f || bot[j].mir != -top[i].mir) continue;
            if (fabsf(wrapd((bot[j].a + top[i].a) / D2R)) > 1.0f) continue;
            if (bt < 0 || fit_score(&top[i]) < fit_score(&top[bt])) { bt = i; bb = j; }
        }
    }
    if (bt < 0) { bt = best_fit(top, nt, 0); bb = best_fit(bot, nb, 0); }
    const int bm = best_fit(mid, nm, 1);
    const fit_t *row[3] = { bt >= 0 ? &top[bt] : NULL, bm >= 0 ? &mid[bm] : NULL, bb >= 0 ? &bot[bb] : NULL };
    static const int8_t LEFT[3] = { A_RADAR, A_MAP, A_SCAN };
    for (int i = 0; i < NAPPS; i++) {
        const fit_t *c = row[APP[i].row];
        if (!c) continue;
        const int lt = LEFT[APP[i].row];
        float span;
        golden1(c->a, c->sgn, c->mir, L.t[lt].x + L.tw, L.t[lt].y + L.th * c->f, &span, P->ln[i], NGL);
        P->lc[i][0] = 0;
        for (int j = 0; j <= NGL; j++) {
            if (!APP[i].left) P->ln[i][j].x = 2 * L.cx - P->ln[i][j].x;
            if (j) P->lc[i][j] = P->lc[i][j - 1] + sqrtf((P->ln[i][j].x - P->ln[i][j - 1].x) * (P->ln[i][j].x - P->ln[i][j - 1].x) +
                                                         (P->ln[i][j].y - P->ln[i][j - 1].y) * (P->ln[i][j].y - P->ln[i][j - 1].y));
            const float y = P->ln[i][j].y;
            if (APP[i].row == 2 && y > s_text.y0 && y < s_text.y1)   // the room the summary has between the bottom lines
                L.sum_room = fminf(L.sum_room, 2 * fabsf(P->ln[i][j].x - L.cx) - 4 * k);
        }
    }
    free(top);
}
#else
// the round glass: what a line may not do. dip into the owl's ring, leave the glass, cross another dial or the words at twelve
static int line_clear(const pt_t *p, int n, int own)
{
    const float k = L.k, ro = L.Ro - 0.3f, out = L.cx - 4 * k;
    for (int i = 1; i <= n; i++) {
        const float x = p[i].x, y = p[i].y, d = hypotf(x - L.cx, y - L.cy);
        if (d < ro || d > out) return 0;
        for (int t = 0; t < NAPPS; t++) {
            if (t == own && i >= n - 1) continue;
            if (in_tile(x, y, t, t == own ? 0 : 2 * k)) return 0;
        }
        if (x > s_text.x0 && x < s_text.x1 && y > s_text.y0 && y < s_text.y1) return 0;
    }
    return 1;
}

// a point turned round the owl by deg, clockwise
static pt_t turned(pt_t p, float deg)
{
    const float c = cosf(deg * D2R), s = sinf(deg * D2R), dx = p.x - L.cx, dy = p.y - L.cy;
    return (pt_t){ L.cx + dx * c - dy * s, L.cy + dx * s + dy * c };
}

/* each dial's line: a piece of a golden spiral from the owl's ring into the dial's near side, heading straight in.
 * worked out as if the dial stood at nine o'clock, as a left tile does, then turned back to where it stands: points
 * on its near side up to 30 degrees round from the middle, either turn, either way round, the one clear of everything
 * nearest a quarter turn and the middle. WEATHER's is RADAR's mirror */
static void fit_lines(void)
{
    const float k = L.k;
    for (int i = 0; i < NAPPS; i++) P->lc[i][NGL] = 0;
    s_text.x0 = L.cx - rgap_x() - 30 * k;              // the WiFi's bars and the servers' word at half past ten (d_bar)
    s_text.x1 = L.cx - rgap_x() + 30 * k;
    s_text.y0 = rgap_y() - 12 * k;
    s_text.y1 = rgap_y() + 13 * k;
    static pt_t tmp[NGL + 1], best[NGL + 1];
    static const int8_t FIT[2] = { A_RADAR, A_MAP };
    for (int f = 0; f < 2; f++) {
        const int app = FIT[f];
        const float rot = app_ang(app) - 180.0f, rr = hypotf(L.t[app].cx - L.cx, L.t[app].cy - L.cy);
        float score = 0;
        int got = -1;                                  // -1 none yet, 0 one that crosses something, 1 one clear of all
        for (int fi = -3; fi <= 3; fi++) {
            const float ph = (float)fi * 10.0f * D2R, ex = L.cx - rr + cosf(ph) * L.rs, ey = L.cy + sinf(ph) * L.rs;
            for (int mir = -1; mir <= 1; mir += 2)
                for (int sgn = -1; sgn <= 1; sgn += 2) {
                    float pa = 0, pv = 0, span;
                    int pok = 0;
                    for (int d = 84; d <= 276; d++) {
                        const float a = (float)d * D2R, v = golden1(a, sgn, mir, ex, ey, &span, NULL, 0);
                        const int ok = span >= 35.0f * D2R && span <= 170.0f * D2R;
                        if (ok && pok && (v < 0) != (pv < 0) && fabsf(v - pv) < 60.0f) {
                            float lo = pa, hi = a, lv = pv;
                            for (int j = 0; j < 24; j++) {
                                const float mid = (lo + hi) / 2, mv = golden1(mid, sgn, mir, ex, ey, &span, NULL, 0);
                                if ((mv < 0) == (lv < 0)) { lo = mid; lv = mv; } else hi = mid;
                            }
                            golden1((lo + hi) / 2, sgn, mir, ex, ey, &span, tmp, NGL);
                            for (int j = 0; j <= NGL; j++) tmp[j] = turned(tmp[j], rot);
                            const int clear = line_clear(tmp, NGL, app);
                            const float sc = fabsf(span / D2R - 90.0f) * 0.04f + fabsf((float)fi) * 0.5f;
                            if (clear > got || (clear == got && sc < score)) {
                                memcpy(best, tmp, sizeof best);
                                score = sc;
                                got = clear;
                            }
                        }
                        pa = a;
                        pv = v;
                        pok = ok;
                    }
                }
        }
        if (got < 0) continue;
        memcpy(P->ln[app], best, sizeof best);
        if (app == A_RADAR)
            for (int j = 0; j <= NGL; j++) P->ln[A_WEATHER][j] = (pt_t){ 2 * L.cx - best[j].x, best[j].y };
        if (app == A_MAP)                              // and SKY's MAP's, over the owl
            for (int j = 0; j <= NGL; j++) P->ln[A_SKY][j] = (pt_t){ best[j].x, 2 * L.cy - best[j].y };
    }
    for (int i = 0; i < NAPPS; i++) {
        if (!app_on(i) || !P->ln[i][NGL].x) continue;
        P->lc[i][0] = 0;
        for (int j = 1; j <= NGL; j++)
            P->lc[i][j] = P->lc[i][j - 1] + hypotf(P->ln[i][j].x - P->ln[i][j - 1].x, P->ln[i][j].y - P->ln[i][j - 1].y);
    }
}
#endif

#if RADAR_ROUND
// an arc's points from its middle, as gfx_arc works them out: its pieces, at most max
static int arc_points(float r, float deg0, float deg1, pt_t *p, int max)
{
    const float span = deg1 - deg0, k = 3.14159265f / 180.0f;
    int n = (int)ceilf(fabsf(span) / 4.0f);
    if (n < 1) n = 1;
    if (n > max) n = max;
    p[0] = (pt_t){ r * sinf(deg0 * k), -(r * cosf(deg0 * k)) };
    for (int i = 1; i <= n; i++) {
        const float d = (deg0 + span * (float)i / (float)n) * k;
        p[i] = (pt_t){ r * sinf(d), -(r * cosf(d)) };
    }
    return n;
}

// the dials' frames (dial_step, dial_corners): the step on the outer side 2 k out for 64 degrees, its ends at 45
// degrees; the corners 20 degrees each on the diagonals. gfx_arc's degrees: 0 up
static void dial_points(void)
{
    const float k = L.k, rs = L.rs;
    for (int i = 0; i < NAPPS; i++) {
        if (!app_on(i)) continue;
        const float out = app_ang(i) + 90.0f, d = 2 * k, half = 32.0f, cut = d / rs / D2R;
        P->nstep[i] = (uint8_t)arc_points(rs + d, out - half + cut, out + half - cut, P->step[i], DIAL_STEP);
        for (int s = 0; s < 2; s++) {
            const float sg = s ? 1.0f : -1.0f, a0 = (out + sg * half) * D2R, a1 = (out + sg * (half - cut)) * D2R;
            P->stem[i][s][0] = (pt_t){ sinf(a0) * rs, -(cosf(a0) * rs) };
            P->stem[i][s][1] = (pt_t){ sinf(a1) * (rs + d), -(cosf(a1) * (rs + d)) };
        }
    }
    for (int c = 0; c < 4; c++) {
        const float a = 45.0f + 90.0f * (float)c;
        P->ncorner[c] = (uint8_t)arc_points(rs, a - 10.0f, a + 10.0f, P->corner[c], DIAL_CORNER);
        P->cglow[c] = (pt_t){ sinf(a * D2R) * rs, -(cosf(a * D2R) * rs) };
    }
}
#endif

static void layout(void)
{
    const float k = (float)(GFX_W < GFX_H ? GFX_W : GFX_H) / 240.0f;
    L.k = k;
    L.fn = DESK_FN;
#if RADAR_ROUND
    /* the round glass, a chronograph's face: the owl in the middle, its three dials at nine, three and six o'clock on
     * the golden ring (the ellipse's circle, through their middles, under them), the clock and how the servers are at
     * twelve where the bar would be. the owl as big as leaves its lines 10 k to the dials */
    L.bar = 0;
    L.cx = GFX_W / 2.0f;
    L.cy = GFX_H / 2.0f;
    const float rr = 79 * k;
    L.rs = 36 * k;
    L.ea = L.eb = rr;
    L.tw = L.th = 2 * L.rs;
    L.Ro = rr - L.rs - 10 * k;
    L.Ra = L.Ro / powf(PHI, 0.25f);
    L.R = L.Ra / PHI;
    L.Rc = L.R * sqrtf(PHI);
    for (int i = 0; i < NAPPS; i++) {
        const float a = app_ang(i) * D2R;
        L.t[i].cx = L.cx + cosf(a) * rr;
        L.t[i].cy = L.cy + sinf(a) * rr;
        L.t[i].x = L.t[i].cx - L.rs;
        L.t[i].y = L.t[i].cy - L.rs;
        L.t[i].pic = 24 * k;
    }
#else
    L.bar = (int)lroundf(18.0f * k);
    const float ha = (float)(GFX_H - L.bar);
    L.cx = DESK_W / 2.0f;
    L.cy = (float)L.bar + ha / 2.0f;
    // the golden ellipse: as tall as the room under the bar, phi times as wide where the screen lets it
    L.eb = ha / 2 - 2 * k;
    L.ea = fminf(L.eb * PHI, DESK_W / 2.0f - 2 * k);
    // the tiles: golden rectangles, three a side; the middle ones at the screen's edge, the others drawn in along the ellipse
#if RADAR_EPAPER
    const float m = PD_M, gap = 6 * k;
#else
    const float m = 4 * k, gap = 6 * k;
#endif
    L.th = (ha - 2 * m - 2 * gap) / 3;
    L.tw = L.th * PHI;
#if RADAR_EPAPER
    L.tw = fminf(L.tw, PD_TW);
#endif
    for (int i = 0; i < NAPPS; i++) {
        const float dy = (float)(APP[i].row - 1) * (L.th + gap), q = dy / L.eb;
        const float inset = (L.ea - L.ea * sqrtf(fmaxf(0.0f, 1.0f - q * q))) * 0.3f;
        L.t[i].x = APP[i].left ? m + inset : DESK_W - m - inset - L.tw;
        L.t[i].y = L.cy + dy - L.th / 2;
        L.t[i].cx = L.t[i].x + L.tw / 2;
        L.t[i].cy = L.t[i].y + L.th / 2;
        L.t[i].pic = L.th / PHI;                       // the picture's square: the tile's smaller golden part
    }
    // the owl: its glass as big as the room between the middle tiles lets its rings be. the compass phi to the half
    // out, the amber ring phi, the cyan ring the lines merge into phi to the quarter beyond that
    const float room = DESK_W - 2 * (m + L.tw);
    L.R = fminf(24 * k, (room / 2 - 10 * k) / PHI);
    L.Rc = L.R * sqrtf(PHI);
    L.Ra = L.R * PHI;
    L.Ro = L.Ra * powf(PHI, 0.25f);
#endif
    int n = 0;                                         // the board, short: its size, up to the first space
    for (const char *p = RADAR_BOARD; *p && *p != ' ' && n < (int)sizeof L.board - 1; p++) L.board[n++] = *p;
    L.board[n] = 0;
    L.ready = 1;
    if (!P) return;                                    // an app on the screen: what it needs of the desk is here
    // the spiral: from the amber ring up to the top of the ellipse; it narrows as it rises, just enough to stay clear
    // of the tiles, so all of it is seen
    const float turn = (PI_F / 2) * logf(L.eb / L.Ra) / logf(PHI), start = -PI_F / 2 - turn;
    float sx_end = 1.0f;
    spiral_with(turn, start, sx_end);
    while (sx_end > 0.3f && !spiral_clear()) {
        sx_end -= 0.02f;
        spiral_with(turn, start, sx_end);
    }
    for (int i = 0; i <= NSP; i++) {
        const float a = -PI_F / 2 + 2 * PI_F * (float)i / NSP;
        P->el[i].x = L.cx + cosf(a) * L.ea;
        P->el[i].y = L.cy + sinf(a) * L.eb;
    }
    // each tile lights when the line being drawn first passes it, by its angle from the owl
    for (int t = 0; t < NAPPS; t++) {
        const float ang = atan2f(L.t[t].cy - L.cy, L.t[t].cx - L.cx) / D2R;
        L.t[t].lit = (SPIRAL_MS + ELLIPSE_MS) / 1000.0f;
        for (int p = 0; p <= 2 * NSP + 1; p++) {
            const pt_t *q = p <= NSP ? &P->sp[p] : &P->el[p - NSP - 1];
            const float at = p <= NSP ? SPIRAL_MS / 1000.0f * (float)p / NSP : (SPIRAL_MS + ELLIPSE_MS * (float)(p - NSP - 1) / NSP) / 1000.0f;
            if (fabsf(wrapd(atan2f(q->y - L.cy, q->x - L.cx) / D2R - ang)) < 6.0f) { L.t[t].lit = at; break; }
        }
    }
    fit_lines();
#if RADAR_ROUND
    dial_points();
#endif
    for (int i = 0; i < NDUST; i++) {                  // the dust: each grain near a point of its line, thicker close in
        const int on_sp = i % 3 == 0, j = (int)(hash01((uint32_t)i + 7u) * NSP);
        const float a = hash01((uint32_t)i + 41u) * 2 * PI_F, q = hash01((uint32_t)i + 77u), d = (1 + q * q * 9) * k;
        const pt_t *p = on_sp ? &P->sp[j] : &P->el[j];
        P->dust[i].x = p->x + cosf(a) * d;
        P->dust[i].y = p->y + sinf(a) * d;
        P->dust[i].at_ms = (uint16_t)(on_sp ? SPIRAL_MS * hash01((uint32_t)i + 7u) : SPIRAL_MS + ELLIPSE_MS * hash01((uint32_t)i + 7u));
        P->dust[i].a = (uint8_t)(255 * (0.25f + hash01((uint32_t)i + 93u) * 0.6f));
        P->dust[i].pace = (uint8_t)(255 * hash01((uint32_t)i + 111u));
        P->dust[i].ph = (uint8_t)(255 * hash01((uint32_t)i + 131u));
    }
    for (int i = 0; i < NFINE; i++) {                  // the fine specks, anywhere under the bar; one in eleven a little bigger
        P->fine[i].x = hash01((uint32_t)i * 5u + 1001u) * DESK_W;
        P->fine[i].y = (float)L.bar + 2 + hash01((uint32_t)i * 5u + 1002u) * (float)(GFX_H - L.bar - 4);
        P->fine[i].a = (uint8_t)(255 * (0.22f + hash01((uint32_t)i * 5u + 1003u) * 0.5f));
        P->fine[i].pace = (uint8_t)(255 * hash01((uint32_t)i * 5u + 1004u));
        P->fine[i].ph = (uint8_t)(255 * hash01((uint32_t)i * 5u + 1005u));
        P->fine[i].big = i % 11 == 0;
        if (RADAR_ROUND && hypotf(P->fine[i].x - L.cx, P->fine[i].y - L.cy) > L.cx - 3 * k) P->fine[i].a = 0;   // off the glass
    }
    for (int i = 0; i < 12; i++) {                     // the compass's ticks, every 30 degrees
        const float c = cosf((float)(30 * i) * D2R), s = sinf((float)(30 * i) * D2R);
        P->tick[i][0] = L.cx + c * (L.Rc - 1.5f * k);
        P->tick[i][1] = L.cy + s * (L.Rc - 1.5f * k);
        P->tick[i][2] = L.cx + c * (L.Rc + 1.5f * k);
        P->tick[i][3] = L.cy + s * (L.Rc + 1.5f * k);
    }
}

/* --- the frame, worked out once before the strips --- */
static struct {
    uint32_t now;
    float t, ts;                     /* s since the desk came up, the weather's clock */
    int st[NSRC], tst[NAPPS], tsrc[NAPPS];
    int bars, stale, blink, sleepy;
    int press;                       /* 1 + the tile drawn pressed, 0 none */
    int sky;                         /* the time is known: the sun and the moon */
    float sun_el, sun_az, moon_el, moon_az, moon_ph, moon_seen;
    float live_sp, live_el;          /* the time up, as far along the spiral and round the ellipse, in their pieces */
    float range;
    int np;
    float pkm[SKY_MAX], pang[SKY_MAX];
    int has_wx, wx_kind, wx_night;
    char said[NAPPS][20], sum[28], sum_short[20];
    uint32_t sum_c;
    int home_hint;                   /* the word is SET YOUR HOME: a tap on it opens the home's keyboard */
    uint32_t ramp[128];              /* the drawn pictures' light, 0..127, in this theme */
    char up[16], in[12], out[12], clock[16];
} F;

static float glow_after(float s) { if (s < 0 || s >= 1.2f) return 0; const float q = 1.0f - s / 1.2f; return q * q; }
static float since_s(uint32_t at) { return at ? (float)(F.now - at) / 1000.0f : 99.0f; }
/* the twinkling's and the breathing's sine. on the C3 (no float unit) sinf takes the hour's clock's big angles the long
 * way, thousands of cycles, and the specks, the dust and the stars want a few hundred a frame: there a turn in 1/65536
 * and a parabola's sine, a thousandth off at most. sinf everywhere else */
static float wave(float a)
{
#if GFX_SOFT_FLOAT
    const int32_t z = ((int32_t)(a * 10430.378f) & 0xFFFF) - 32768;   // a less half a turn, 1/32768 of half a turn
    const int32_t az = z < 0 ? -z : z;
    int32_t p = (z * (32768 - az)) >> 13;              // 4 z (1 - |z|): sin(pi z), near enough
    const int32_t ap = p < 0 ? -p : p;
    p += (((p * ap) >> 15) - p) * 7373 >> 15;          // nearer: 0.225 (p |p| - p) more
    return -(float)p * (1.0f / 32768.0f);              // sin(a) = -sin(a - pi)
#else
    return sinf(a);
#endif
}
static float breathe(void) { return 0.5f + 0.5f * wave(F.ts * 2.0f); }
// a grain's light now, each at its own pace, a breath of some 3 to 10 s: between a third of it and all
static float twinkle(uint8_t pace, uint8_t ph)
{
    return 0.3f + 0.7f * (0.5f + 0.5f * wave(F.ts * (0.6f + (float)pace * (1.4f / 255.0f)) + (float)ph * 0.02464f));
}
static float tile_vis(int i) { return clampf((F.t - L.t[i].lit) / 0.35f, 0, 1); }

static int src_state(const ui_t *u, int s, uint32_t now)
{
    if (SRC[s].net < 0) return ST_NONE;
    if (!u->net.wifi) return ST_NOWIFI;
    const nsrc_t *q = &u->net.src[SRC[s].net];
    const int demand = !SRC[s].every;                  // the map's tiles, the ships: a minute after the last, ON DEMAND
    const uint32_t keep = demand ? 60000u : SRC[s].every <= 5000u ? 30000u : 0u;   // 0: once asked, always
    if (!q->asked || (keep && (int32_t)(now - q->asked) > (int32_t)keep)) return demand ? ST_IDLE : ST_STANDBY;   // signed: asked since the frame began
    if (!q->at) return ST_OK;                          // asked, nothing back yet
    if (q->http == 200) return q->ms >= 2000 ? ST_SLOW : ST_OK;
    return q->http == 429 ? ST_SLOW : ST_FAIL;
}

static uint32_t st_colour(int st)
{
    switch (st) {
    case ST_OK:
    case ST_BOARD:  return C_PRIM;
    case ST_SLOW:   return C_LOW;
    case ST_FAIL:
    case ST_NOWIFI: return C_ALARM;
    default:        return C_QUIET;
    }
}
static int st_quiet(int st) { return st == ST_STANDBY || st == ST_IDLE || st == ST_NONE; }

static void src_text(const ui_t *u, int s, char *b, int sz)
{
    const int st = F.st[s];
    const nsrc_t *q = SRC[s].net >= 0 ? &u->net.src[SRC[s].net] : NULL;
    if (st == ST_NONE) snprintf(b, (size_t)sz, "NOT BUILT");
    else if (st == ST_NOWIFI) snprintf(b, (size_t)sz, "NO WIFI");
    else if (st == ST_STANDBY) snprintf(b, (size_t)sz, "STANDBY");
    else if (st == ST_IDLE) snprintf(b, (size_t)sz, "ON DEMAND");
    else if (!q->at) snprintf(b, (size_t)sz, "ASKING");
    else if (q->http == 429) snprintf(b, (size_t)sz, "429 RETRY");
    else if (q->http == 0) snprintf(b, (size_t)sz, "NO ANSWER");
    else if (q->http != 200) snprintf(b, (size_t)sz, "HTTP %d", q->http);
    else snprintf(b, (size_t)sz, "200 \xC2\xB7 %u.%u S", (unsigned)(q->ms / 1000u), (unsigned)(q->ms / 100u % 10u));
}

#if !RADAR_BIG
static void look_at(ui_t *u, float x, float y)
{
    const float dx = x - L.cx, dy = y - L.cy, d = sqrtf(dx * dx + dy * dy);
    if (d < 1.0f) return;
    u->desk.etx = dx / d;
    u->desk.ety = dy / d;
    u->desk.look_until = u->now + 900u;
}
#endif

// at app i's tile, or on the big face its window (ui_bigdesk.c)
static void look_tile(ui_t *u, int i)
{
#if RADAR_BIG
    bigdesk_aim(i, &u->desk.etx, &u->desk.ety);
    u->desk.look_until = u->now + 900u;
#else
    look_at(u, L.t[i].cx, L.t[i].cy);
#endif
}

static uint32_t pulse_ms(int dir) { return dir == 1 ? OUT_MS : dir == -1 ? BACK_MS : FAIL_MS; }

static void pulse_add(ui_t *u, int line, int dir, uint32_t t0)
{
    int k = 0;
    while (k < 8 && u->desk.pulse[k].t0) k++;
    if (k == 8) {                                      // all running: the oldest goes
        k = 0;
        for (int i = 1; i < 8; i++) if ((int32_t)(u->desk.pulse[i].t0 - u->desk.pulse[k].t0) < 0) k = i;
    }
    u->desk.pulse[k].line = (uint8_t)line;
    u->desk.pulse[k].dir = (int8_t)dir;
    u->desk.pulse[k].t0 = t0 ? t0 : 1u;
}

// the tile a server's questions and answers run to: the radar's for both of its, none for our site's
static int src_tile(int s)
{
    if (s == S_LOL || s == S_FI) return A_RADAR;
    for (int i = 0; i < NAPPS; i++) if (APP[i].src == s) return app_on(i) ? i : -1;
    return -1;
}

void bytes_text(uint32_t b, char *out, int sz)
{
    if (b < 1024u) snprintf(out, (size_t)sz, "%uB", (unsigned)b);
    else if (b < 10240u) snprintf(out, (size_t)sz, "%u.%uK", (unsigned)(b / 1024u), (unsigned)(b % 1024u * 10u / 1024u));
    else if (b < 1048576u) snprintf(out, (size_t)sz, "%uK", (unsigned)(b / 1024u));
    else if (b < 104857600u) snprintf(out, (size_t)sz, "%u.%uM", (unsigned)(b / 1048576u), (unsigned)(b % 1048576u * 10u / 1048576u));
    else snprintf(out, (size_t)sz, "%uM", (unsigned)(b / 1048576u));
}

void up_text(uint32_t ms, int long_form, char *out, int sz)
{
    const uint32_t m = ms / 60000u, h = m / 60u, d = h / 24u;
    if (d) snprintf(out, (size_t)sz, long_form ? "%u D %u H" : "%uD%uH", (unsigned)d, (unsigned)(h % 24u));
    else snprintf(out, (size_t)sz, long_form ? "%u H %u MIN" : "%u:%02u", (unsigned)h, (unsigned)(m % 60u));
}

static void card_frame(const ui_t *u);
#if RADAR_BIG
static void card_to_big(ui_t *u);
#endif

void desk_frame(ui_t *u)
{
    static int primed;
    /* a tile answers as a button: pressed under the finger, and after a tap too quick for any frame the desk stays for
     * one more, the tile pressed, then its app. by the frame, not by the clock: a frame here takes up to 260 ms */
    if (u->desk.trans_at && (u->desk.trans_app < 0 ? u->now - u->desk.trans_at >= DEAF_MS
                                                   : F.press == 1 + u->desk.trans_app || u->view == VIEW_DESK)) u->desk.trans_at = 0;
    const int under = u->view == VIEW_DESK && ui_pressing(u) ? u->t_hit - (HIT_DESK + H_APP) : -1;
    F.press = desk_covering(u) ? 1 + u->desk.trans_app : under >= 0 && under < NAPPS ? 1 + under : 0;
    /* the picture while the desk is seen (its last frame, an app opening, too), and only then. the strips of the frame
     * before are all drawn by now, the second core's too: nothing reads it as it goes. not so on the boards whose
     * background the second core draws on its own (RADAR_OVERLAY: the 7", the 7B, the JC8012, the RGB-layer 5"): it
     * draws from a copy of a frame before and takes longer than a frame, so it may still be drawing the desk when an
     * app opens, and the picture freed under it crashed a 7" (2026-12-17, d_golden reading P at 0x1480). their PSRAM
     * keeps it for good */
    const int seen = u->view == VIEW_DESK || desk_covering(u);
#if !RADAR_OVERLAY
    if (!seen && P) {
        free(P);
        P = NULL;
    }
#endif
    if (seen && !RADAR_DESK3D && !P && (P = calloc(1, sizeof *P)) != NULL) L.ready = 0;   // no memory: the desk without it, tried again
    if (!L.ready) layout();
    const uint32_t now = u->now;
    F.now = now;
    if (!u->desk.shown && u->view == VIEW_DESK) u->desk.shown = now + 300u ? now + 300u : 1u;
    if (u->desk.shown && (int32_t)(now - u->desk.shown) > 60000)   // it opened long ago: held there, or after 24.9 days the
        u->desk.shown = now - 60000u ? now - 60000u : 1u;          // difference turns negative and nothing is lit
    F.t = u->desk.shown ? (float)(int32_t)(now - u->desk.shown) / 1000.0f : -1.0f;
    F.ts = (float)(now % 3600000u) / 1000.0f;
    if (u->desk.ret == 2 && u->view == VIEW_MAIN) {   // SET opened from the desk: its BACK comes here, not to the radar
        u->view = VIEW_DESK;
        u->desk.ret = 0;
    }
    if (u->desk.ret == 3 && u->view == VIEW_MAIN) {   // SET opened from the big face's SKY: its BACK goes back there
        u->view = VIEW_SKY;
        u->desk.ret = 0;
    }
#if DESK_SQUARE
    if (u->desk.ret == 4 && u->view == VIEW_MAIN) {   // and from its WIFI SCAN
        u->view = VIEW_AIR;
        u->desk.ret = 0;
    }
#endif

    const int8_t r = u->net.rssi;
    F.bars = !u->net.wifi ? 0 : !r ? 3 : r >= -55 ? 4 : r >= -65 ? 3 : r >= -75 ? 2 : 1;
    F.stale = !u->net.wifi;
    F.sleepy = !u->net.wifi;
    for (int s = 0; s < NSRC; s++) F.st[s] = src_state(u, s, now);
    for (int i = 0; i < NAPPS; i++) {                  // the radar's reserve answers when the first fails
        F.tsrc[i] = APP[i].src == S_LOL && F.st[S_LOL] == ST_FAIL ? S_FI : APP[i].src;
        F.tst[i] = F.tsrc[i] < 0 ? ST_BOARD : F.st[F.tsrc[i]];
    }

    // the dashes: a question went, an answer came. the first frame only learns where things stand
    for (int s = 0; s < NSRC; s++) {
        const int n = SRC[s].net;
        if (n < 0) continue;
        const nsrc_t *q = &u->net.src[n];
        const int i = src_tile(s);
        if (q->asked != u->desk.asked[n]) {
            u->desk.asked[n] = q->asked;
            if (primed && q->asked && i >= 0) {
                pulse_add(u, i, 1, now);
                look_tile(u, i);                       // the owl looks at the one it asks for
            }
        }
        if (q->at != u->desk.at[n]) {
            u->desk.at[n] = q->at;
            if (primed && q->at) {
                if (i < 0) { u->desk.lit_hub = now ? now : 1u; continue; }   // our site answered: the owl's rim lights
                const int dir = q->http == 200 || q->http == 429 ? -1 : 0;
                uint32_t t0 = now;                     // after the question's dash, if it still runs
                for (int k = 0; k < 8; k++) {
                    const uint32_t e = u->desk.pulse[k].t0 + OUT_MS;
                    if (u->desk.pulse[k].t0 && u->desk.pulse[k].line == i && u->desk.pulse[k].dir == 1 && (int32_t)(e - t0) > 0) t0 = e;
                }
                pulse_add(u, i, dir, t0);
            }
        }
    }
    for (int k = 0; k < 8; k++) {                      // the dashes that got there
        const uint32_t t0 = u->desk.pulse[k].t0;
        if (!t0 || (int32_t)(now - t0) < (int32_t)pulse_ms(u->desk.pulse[k].dir)) continue;
        const int i = u->desk.pulse[k].line;
        if (u->desk.pulse[k].dir == -1 && i < NAPPS) { // an answer home: the tile has it and glows, the owl looks at it
            u->desk.lit_app[i] = now ? now : 1u;
            look_tile(u, i);
        }
        u->desk.pulse[k].t0 = 0;
    }
    primed = 1;

    // the owl's eyes: to where it looks, back to the middle after; a blink now and then
    const int look = u->desk.look_until && (int32_t)(u->desk.look_until - now) > 0;
    u->desk.ex += ((look ? u->desk.etx : 0.0f) - u->desk.ex) * 0.18f;
    u->desk.ey += ((look ? u->desk.ety : 0.0f) - u->desk.ey) * 0.18f;
    if ((int32_t)(now - (u->desk.blink_at + 160u)) > 0) u->desk.blink_at = now + 5000u + (uint32_t)(hash01(now) * 7000.0f);
    F.blink = (int32_t)(now - u->desk.blink_at) >= 0 && (int32_t)(now - u->desk.blink_at) < 160;

    // the sky over home now
    static uint32_t sky_utc;
    F.sky = u->net.utc != 0;
    if (F.sky && u->net.utc != sky_utc) {            // once a second: the sums are in doubles
        sky_utc = u->net.utc;
        sun_place(u->cfg.lat, u->cfg.lon, u->net.utc, &F.sun_el, &F.sun_az);
        moon_place(u->cfg.lat, u->cfg.lon, u->net.utc, &F.moon_el, &F.moon_az);
        F.moon_ph = moon_phase(u->net.utc);
        F.moon_seen = moon_side(u, F.moon_ph);
    }

    // the planes the RADAR tile's scope shows: where the last answer put them
    F.range = range_km(&u->cfg);
    F.np = 0;
    for (int i = 0; i < u->snap.n && F.np < SKY_MAX; i++) {
        const plane_t *p = &u->snap.p[i];
        if (!p->icao) continue;
        float px = p->x, py = p->y;                    // km from the sky's middle. round a plane followed: from home, the tile's
        if (u->fol_on) geo_offset(u->cfg.lat, u->cfg.lon, p->lat, p->lon, &px, &py);
        const float km = sqrtf(px * px + py * py);
        if (km > F.range) continue;
        F.pkm[F.np] = km;
        F.pang[F.np] = atan2f(-py, px) / D2R;
        F.np++;
    }

    F.has_wx = u->wx != NULL;
    F.wx_night = F.sky && F.sun_el < -2.0f;
    char temp[8] = "";
    if (F.has_wx) {
        F.wx_kind = u->wx->now_kind < WX_KINDS ? u->wx->now_kind : WX_CLOUDY;
        const int t10 = u->wx->now_t10;
        const float t = wx_unit(u, WXU_TEMP) == TEMP_F ? (float)t10 * 0.18f + 32.0f : (float)t10 * 0.1f;
        snprintf(temp, sizeof temp, "%d\xC2\xB0", (int)lroundf(t));
    }
    // what each tile says, and the owl in a word how its servers are
    static const char *const KIND[WX_KINDS] = { "CLEAR", "PARTLY", "CLOUDS", "FOG", "DRIZZLE", "RAIN", "SNOW", "STORM" };
    int fail = 0, slow = 0;
    for (int i = 0; i < NAPPS; i++) {
        const int s = F.tsrc[i], st = F.tst[i];
        const nsrc_t *q = s >= 0 && SRC[s].net >= 0 ? &u->net.src[SRC[s].net] : NULL;
        const int got = (st == ST_OK || st == ST_SLOW) && q && q->at && q->http == 200;
        if (i == A_SKY) {
            if (F.sky) snprintf(F.said[i], sizeof F.said[i], "MOON %d%%", (int)lroundf((1.0f - cosf(F.moon_ph * 2.0f * PI_F)) * 50.0f));
            else snprintf(F.said[i], sizeof F.said[i], "NO CLOCK");
        } else if (i == A_SCAN) snprintf(F.said[i], sizeof F.said[i], RADAR_AIR_LISTEN ? "OFF TILL OPENED" : "CANNOT LISTEN");
        else if (got && i == A_RADAR) snprintf(F.said[i], sizeof F.said[i], "%d PLANES", F.np);
#if DESK_SQUARE
        else if (got && i == A_SHIPS) snprintf(F.said[i], sizeof F.said[i], "%d SHIPS", sea_count(u));
#endif
        else if (got && i == A_WEATHER && F.has_wx) snprintf(F.said[i], sizeof F.said[i], "%s %s", temp, KIND[F.wx_kind]);
        else src_text(u, s, F.said[i], sizeof F.said[i]);
        if (s >= 0 && st == ST_FAIL && app_on(i)) fail++;
        if (s >= 0 && st == ST_SLOW && app_on(i)) slow++;
    }
    /* still the first home, New York's harbour: an owner who never found where a home is set sees the planes of a town
     * far away (an owner of a 7" CrowPanel, 2026-12-14). so the owl's word says so, over a slow server, and a tap on it
     * opens the home's keyboard. no WiFi or a failing server says that first; the page's demo has no one's home */
    F.home_hint = u->net.wifi && !fail && !u->desk.demo_home && u->cfg.lat == FIRST_LAT && u->cfg.lon == FIRST_LON;
    if (!u->net.wifi) { snprintf(F.sum, sizeof F.sum, "NO WIFI"); snprintf(F.sum_short, sizeof F.sum_short, "NO WIFI"); F.sum_c = C_ALARM; }
    else if (fail) { snprintf(F.sum, sizeof F.sum, "%d NOT ANSWERING", fail); snprintf(F.sum_short, sizeof F.sum_short, "%d FAILING", fail); F.sum_c = C_ALARM; }
    else if (F.home_hint) { snprintf(F.sum, sizeof F.sum, "SET YOUR HOME"); snprintf(F.sum_short, sizeof F.sum_short, "SET HOME"); F.sum_c = C_LOW; }
    else if (slow) { snprintf(F.sum, sizeof F.sum, "%d SLOW", slow); snprintf(F.sum_short, sizeof F.sum_short, "%d SLOW", slow); F.sum_c = C_LOW; }
    else { snprintf(F.sum, sizeof F.sum, "ALL ANSWERING"); snprintf(F.sum_short, sizeof F.sum_short, "ALL OK"); F.sum_c = C_PRIM; }
    // the drawn pictures as light in this theme: cool light in its instrument colour, the hottest towards its white
    for (int v = 0; v < 128; v++) {
        const float l = (float)v / 127.0f, hot = clampf((l - 0.7f) / 0.3f, 0, 1) * 0.8f;
        F.ramp[v] = gfx_scale(gfx_mix(C_PRIM, C_FOCUS, (uint32_t)(256 * hot)), (uint32_t)(256 * l));
    }
    up_text(now, 0, F.up, sizeof F.up);
    // the gold is the board's time up, on the spiral's own scale (phi times wider each quarter turn, so a log one):
    // a minute where it leaves the owl, an hour some half way out, a day where it meets the ellipse, a week round that
    const float up_s = (float)now / 1000.0f;
    F.live_sp = clampf(logf(fmaxf(up_s, 60.0f) / 60.0f) / logf(1440.0f), 0, 1) * NSP;
    F.live_el = clampf(logf(fmaxf(up_s, 86400.0f) / 86400.0f) / logf(7.0f), 0, 1) * NSP;
    bytes_text(u->net.bytes_in, F.in, sizeof F.in);
    bytes_text(u->net.bytes_out, F.out, sizeof F.out);
    if (u->net.utc) {
        const int32_t loc = (int32_t)(u->net.utc % 86400u) + (u->wx ? u->wx->utc_min * 60 : 0);
        const uint32_t s = (uint32_t)((loc % 86400 + 86400) % 86400);
        snprintf(F.clock, sizeof F.clock, u->wx ? "%02u:%02u" : "%02u:%02u UTC", (unsigned)(s / 3600u), (unsigned)(s / 60u % 60u));   // as SKY's
    } else {
        snprintf(F.clock, sizeof F.clock, "--:--");
    }
    card_frame(u);
#if RADAR_BIG
    /* the big face's desk draws what this frame found, its own way: what it needs of it goes into ui_t, which its
     * background is drawn from on the other core (ui.h bigdesk_t) */
    static const uint8_t WIN_APP[4] = { A_RADAR, A_WEATHER, A_SKY, A_SHIPS };
    for (int k = 0; k < 4; k++) {
        const int i = WIN_APP[k];
        snprintf(u->big.state[k], sizeof u->big.state[k], "%s", F.said[i]);
        u->big.state_c[k] = i == A_SKY || F.tst[i] == ST_OK || F.tst[i] == ST_BOARD ? C_FOCUS : st_colour(F.tst[i]);
    }
    u->big.bars = (uint8_t)F.bars;
    u->big.blink = (uint8_t)F.blink;
    u->big.home_hint = (uint8_t)F.home_hint;
    u->big.press = (uint8_t)F.press;
    snprintf(u->big.clock, sizeof u->big.clock, "%s", F.clock);
    snprintf(u->big.words[0], sizeof u->big.words[0], "%s", ui_version ? ui_version : "?");
    card_to_big(u);
    bigdesk_frame(u);
#endif
#if RADAR_DESK3D
    /* the small boards' desk draws what this frame found, its own way (ui_smalldesk.c) */
    small_found_t f = { .clock = F.clock, .press = F.press, .bars = F.bars, .blink = F.blink, .home_hint = F.home_hint, .seen = seen };
    for (int i = 0; i < NAPPS; i++) {
        f.said[i] = F.said[i];
        f.said_c[i] = i == A_SKY || F.tst[i] == ST_OK ? BRAND : st_colour(F.tst[i]);
    }
    smalldesk_frame(u, &f);
#endif
}

/* --- drawing, a strip at a time --- */

// a line, if it is near this strip at all
static void seg(canvas_t *cv, float x0, float y0, float x1, float y1, float w, uint32_t c, int a)
{
    const float lo = y0 < y1 ? y0 : y1, hi = y0 < y1 ? y1 : y0;
    if (a <= 0 || !gfx_touches(cv, (int)(lo - w - 2), (int)(hi + w + 2))) return;
    gfx_line(cv, x0, y0, x1, y1, w, c, a > 255 ? 255 : a);
}

static void text_at(canvas_t *cv, const font_t *f, float x, float base, const char *s, uint32_t c, int a, int align)
{
    const int top = (int)lroundf(base) - FONT_ASCENT(f);
    if (a <= 0 || !gfx_touches(cv, top, top + FONT_LINE_H(f))) return;
    const int w = font_width(f, s);
    const int x0 = align < 0 ? (int)lroundf(x) : align > 0 ? (int)lroundf(x) - w : (int)lroundf(x) - w / 2;
    font_text(cv, f, x0, top, s, c, a > 255 ? 255 : a);
}

// the instrument's box: the top left and bottom right corners cut (the cards, the way home)
static void chamfer(canvas_t *cv, float x, float y, float w, float h, float c, uint32_t fill, int fa, uint32_t line, int la, float lw)
{
    if (!gfx_touches(cv, (int)y - 2, (int)(y + h) + 2)) return;
    const float P[12] = { x + c, y, x + w, y, x + w, y + h - c, x + w - c, y + h, x, y + h, x, y + c };
    if (fa > 0) gfx_poly(cv, P, 6, fill, fa > 255 ? 255 : fa);
    if (la > 0) for (int i = 0; i < 6; i++) seg(cv, P[2 * i], P[2 * i + 1], P[(2 * i + 2) % 12], P[(2 * i + 3) % 12], lw, line, la);
}

static void polar(float cx, float cy, float ang, float r, float *x, float *y)
{
    *x = cx + cosf(ang * D2R) * r;
    *y = cy + sinf(ang * D2R) * r;
}

// a wedge of light behind a beam, from (cx, cy): n slices of step degrees, the brightest next to the beam
static void wedge(canvas_t *cv, float cx, float cy, float b, float r, int n, float step, uint32_t c, float a0)
{
    for (int i = 0; i < n; i++) {
        float x0, y0, x1, y1;
        polar(cx, cy, b - (float)i * step, r, &x0, &y0);
        polar(cx, cy, b - (float)(i + 1) * step, r, &x1, &y1);
        const float lo = fminf(cy, fminf(y0, y1)), hi = fmaxf(cy, fmaxf(y0, y1));
        const int a = (int)(a0 * (1.0f - ((float)i + 0.5f) / (float)n));
        if (a > 0 && gfx_touches(cv, (int)lo - 1, (int)hi + 1)) gfx_tri(cv, cx, cy, x0, y0, x1, y1, c, a);
    }
}

/* the drawing's halftones: a line drawn several times, the widest faintest, the thinnest bright and whiter, so it
 * glows out into the dark in steps. HT the tiles' lines and frames, AMB the amber of the spiral and the rings */
static const float HT[5][2] = { { 8.0f, 0.06f }, { 5.0f, 0.11f }, { 3.0f, 0.2f }, { 1.6f, 0.5f }, { 0.8f, 1.0f } };
static const float FR[4][2] = { { 4.4f, 0.06f }, { 2.6f, 0.14f }, { 1.4f, 0.42f }, { 0.7f, 1.0f } };
static const float AMB[4][2] = { { 5.5f, 0.07f }, { 3.0f, 0.16f }, { 1.6f, 0.5f }, { 0.8f, 0.95f } };

static float pass_w(const float *p, float w) { const float lw = p[0] * w * L.k; return p[0] < 1.0f ? fmaxf(1.0f, lw) : fmaxf(0.6f, lw); }

/* the passes as one halo (gfx_halo): each pass's width and alpha as it was drawn, the thin last one in the hot
 * colour. the line is then walked once, not once a pass: the same picture, a third of the work */
static void halo_of(gfx_halo_t *H, const float (*pass)[2], int np, float w, float a)
{
    float pw[GFX_HALO_PASSES];
    int pa[GFX_HALO_PASSES], hot = np;
    if (np > GFX_HALO_PASSES) np = GFX_HALO_PASSES;
    for (int q = 0; q < np; q++) {
        pw[q] = pass_w(pass[q], w);
        pa[q] = (int)(255 * pass[q][1] * a);
        if (pass[q][0] < 1.0f && hot == np) hot = q;
    }
    gfx_halo(H, np, pw, pa, hot);
}

// how far a halo of these passes reaches from its line, layout pixels: what a strip must be near to be drawn on
static float halo_reach(const float (*pass)[2], float w) { return pass[0][0] * w * L.k / 2 + 2; }

// which way piece i of a polyline of n pieces goes, a unit vector: 0 if there is no such piece or it has no length
static int way(const pt_t *p, int n, int i, pt_t *u)
{
    if (i < 0 || i >= n) return 0;
    const float dx = p[i + 1].x - p[i].x, dy = p[i + 1].y - p[i].y, l = sqrtf(dx * dx + dy * dy);
    if (l < 1e-4f) return 0;
    *u = (pt_t){ dx / l, dy / l };
    return 1;
}

// halfway between two ways: where the joint of their pieces is cut
static pt_t halfway(pt_t a, pt_t b)
{
    const float x = a.x + b.x, y = a.y + b.y, l = sqrtf(x * x + y * y);
    return l < 1e-4f ? b : (pt_t){ x / l, y / l };
}

/* a polyline in halftones, its pieces cut where they meet so the faint ones do not bead there: each joint on the line
 * halfway between its two pieces' ways, so every pixel round it is one piece's, the outside of a bend too */
static void glow_poly(canvas_t *cv, const pt_t *p, int n, float w, uint32_t c, float a, const float (*pass)[2], int np)
{
    if (a <= 0 || n < 1) return;
    const float reach = halo_reach(pass, w);
    const uint32_t hot = gfx_mix(c, WHITE, 90);
    gfx_halo_t H;
    H.n = -1;                                          // worked out at the first piece near this strip
    /* the C3 has no float unit, and the spiral and the ellipse are 120 pieces each, looked at every strip: a piece far
     * from the strip is left on two compares first. a piece's way and a joint's cut take a root each: a piece right
     * after the one drawn before it takes over that one's ways of itself and the next, and the cut between them */
    const float top = (float)gfx_lrow0(cv) - reach - 2, bot = (float)gfx_lrow1(cv) + reach + 2;
    pt_t wy[3], cut_e = { 0, 0 };                      // the ways of pieces i - 1, i, i + 1, and the cut of i and i + 1
    int ok[3] = { 0, 0, 0 }, cut_ok = 0, at = -2;      // at: the piece they were last round
    for (int i = 0; i < n; i++) {
        const float y0 = p[i].y, y1 = p[i + 1].y;
        if ((y0 < top && y1 < top) || (y0 > bot && y1 > bot)) continue;
        if (!gfx_touches(cv, (int)(fminf(y0, y1) - reach), (int)(fmaxf(y0, y1) + reach))) continue;
        if (at == i - 1) {
            wy[0] = wy[1];
            ok[0] = ok[1];
            wy[1] = wy[2];
            ok[1] = ok[2];
        } else {
            ok[0] = way(p, n, i - 1, &wy[0]);
            ok[1] = way(p, n, i, &wy[1]);
            cut_ok = 0;
        }
        ok[2] = way(p, n, i + 1, &wy[2]);
        at = i;
        if (!ok[1]) {
            cut_ok = 0;
            continue;
        }
        if (H.n < 0) halo_of(&H, pass, np, w, a);
        const pt_t s = !ok[0] ? wy[1] : cut_ok ? cut_e : halfway(wy[0], wy[1]);
        cut_ok = ok[2];
        if (ok[2]) cut_e = halfway(wy[1], wy[2]);
        const pt_t e = ok[2] ? cut_e : wy[1];
        const float cut[4] = { s.x, s.y, e.x, e.y };
        gfx_seg_halo(cv, p[i].x, p[i].y, p[i + 1].x, p[i + 1].y, &H, c, hot, 0, 3, cut);   // a piece whole, as its passes were
    }
}

// a closed outline in halftones, its corners round: the tiles' frames, their brackets. the passes went round it one
// after another, the hot one last: so the colour all round first, then the hot over it
static void glow_edges(canvas_t *cv, const float *P, int n, int closed, float w, uint32_t c, float a, const float (*pass)[2], int np)
{
    if (a <= 0) return;
    const float reach = halo_reach(pass, w);
    const uint32_t hot = gfx_mix(c, WHITE, 77);
    gfx_halo_t H;
    H.n = -1;
    for (int part = 1; part <= 2; part++)
        for (int i = 0; i < (closed ? n : n - 1); i++) {
            const int j = (i + 1) % n;
            const float lo = fminf(P[2 * i + 1], P[2 * j + 1]), hi = fmaxf(P[2 * i + 1], P[2 * j + 1]);
            if (!gfx_touches(cv, (int)(lo - reach), (int)(hi + reach))) continue;
            if (H.n < 0) halo_of(&H, pass, np, w, a);
            gfx_seg_halo(cv, P[2 * i], P[2 * i + 1], P[2 * j], P[2 * j + 1], &H, c, hot, 1, part, NULL);
        }
}

static void glow_ring(canvas_t *cv, float x, float y, float r, float w, uint32_t c, float a, const float (*pass)[2], int np)
{
    if (a <= 0 || !gfx_touches(cv, (int)(y - r - halo_reach(pass, w)), (int)(y + r + halo_reach(pass, w)))) return;
    gfx_halo_t H;
    halo_of(&H, pass, np, w, a);
    gfx_ring_halo(cv, x, y, r, &H, c, gfx_mix(c, WHITE, 90));
}

// a star as the drawing draws them: a four-pointed spark in its own glow
static void spark(canvas_t *cv, float x, float y, float s, float a, uint32_t c)
{
    if (a <= 0 || !gfx_touches(cv, (int)(y - 3 * s) - 1, (int)(y + 3 * s) + 1)) return;
    gfx_glow(cv, x, y, 3 * s, c, (int)(150 * fminf(a, 1)));
    const uint32_t hot = gfx_mix(c, WHITE, 141);
    const float V[8] = { x, y - 2.2f * s, x + 0.42f * s, y, x, y + 2.2f * s, x - 0.42f * s, y };
    const float H[8] = { x - 2.2f * s, y, x, y - 0.42f * s, x + 2.2f * s, y, x, y + 0.42f * s };
    gfx_poly(cv, V, 4, hot, (int)(255 * fminf(a, 1)));
    gfx_poly(cv, H, 4, hot, (int)(255 * fminf(a, 1)));
}

// a point d along a tile's line, from the owl
static pt_t line_at(int t, float d)
{
    const float *C = P->lc[t];
    int i = 1;
    while (i < NGL && C[i] < d) i++;
    const float f = clampf((d - C[i - 1]) / fmaxf(1e-4f, C[i] - C[i - 1]), 0, 1);
    const pt_t *q = P->ln[t];
    return (pt_t){ q[i - 1].x + (q[i].x - q[i - 1].x) * f, q[i - 1].y + (q[i].y - q[i - 1].y) * f };
}

// a part of a tile's line, a to b of its length (0 the owl, 1 the tile)
static void line_part(canvas_t *cv, int t, float a, float b, float w, uint32_t c, float al, const float (*pass)[2], int np)
{
    const float len = P->lc[t][NGL];
    a = clampf(a, 0, 1);
    b = clampf(b, 0, 1);
    if (b <= a || len <= 0) return;
    pt_t q[NGL + 3];
    int n = 0;
    q[n++] = line_at(t, a * len);
    for (int i = 1; i < NGL; i++) if (P->lc[t][i] > a * len && P->lc[t][i] < b * len) q[n++] = P->ln[t][i];
    q[n++] = line_at(t, b * len);
    glow_poly(cv, q, n - 1, w, c, al, pass, np);
}

/* --- the sky over home, the grid, the golden spiral and the ellipse --- */
static void d_sky(canvas_t *cv)
{
    // the drawing's faint grid, from the middle out
    const float k = L.k, step = 16 * k;
    for (float x = fmodf(GFX_W / 2.0f, step); x < GFX_W; x += step) gfx_vline(cv, (int)x, L.bar, GFX_H - 1, C_QUIET, 26);
    for (float y = fmodf(L.cy, step); y < GFX_H; y += step) {
        const float t = y < L.bar ? y / (float)L.bar : 1;   // under the bar's words it fades out to the top
        gfx_hline(cv, 0, GFX_W - 1, (int)y, C_QUIET, (int)(26 * t * t));
    }
    for (int y = gfx_lrow0(cv); y <= gfx_lrow1(cv); y++) {   // the layout's rows: the 5" and 7" boards are scaled
        if (y >= L.bar) break;
        const float t = ((float)y + 0.5f) / (float)L.bar;
        for (float x = fmodf(GFX_W / 2.0f, step); x < GFX_W; x += step) gfx_vline(cv, (int)x, y, y, C_QUIET, (int)(26 * t * t));
    }
    if (!F.sky) return;
    const float alt = F.sun_el;
    const float day = alt > 0 ? 0.05f + 0.2f * clampf(alt / 18.0f, 0, 1) : 0.0f;
    const float dusk = clampf(1.0f - fabsf(alt + 2.0f) / 8.0f, 0, 1);
    if (day > 0 || dusk > 0) {                         // by day a light from above, at dusk the sun's colour low down
        const float top = (float)L.bar, d0 = GFX_H * 0.75f - top, d1 = GFX_H * 0.6f;
        for (int r = 0; r < cv->h; r++) {               // the glass's rows, each at its own height on the layout
            if (gfx_lrow(cv, r) < L.bar) continue;
            const float y = gfx_lrowf(cv, r);
            uint32_t add = 0;
            if (day > 0) { const float t = (y - top) / d0; if (t < 1) add = gfx_add(add, gfx_scale(C_QUIET, (uint32_t)(255 * day * (1 - t)))); }
            if (dusk > 0) { const float t = ((float)GFX_H - y) / d1; if (t < 1) add = gfx_add(add, gfx_scale(RGB(255, 205, 80), (uint32_t)(255 * 0.17f * dusk * (1 - t)))); }
            if (!add) continue;
            uint32_t *row = cv->px + r * GFX_PW;
            for (int x = 0; x < GFX_PW; x++) row[x] = gfx_add(row[x], add);
        }
    }
    const float night = clampf((-alt - 4.0f) / 8.0f, 0, 1);
    if (night <= 0) return;
    for (int i = 0; i < 60; i++) {                      // the stars, twinkling each at its own pace, as on the weather's ring
        const float x = hash01((uint32_t)i * 3u + 1u) * GFX_W, y = L.bar + hash01((uint32_t)i * 3u + 2u) * (GFX_H - L.bar);
        if (!gfx_touches(cv, (int)y - 2, (int)y + 2)) continue;
        const float tw = 0.5f + 0.5f * wave(F.ts * (0.8f + hash01((uint32_t)i * 3u + 3u) * 1.6f) + (float)i);
        const int big = i % 7 == 0;
        const float a = night * (big ? 0.3f + 0.45f * tw : 0.16f + 0.3f * tw);
        if (big) gfx_disc(cv, x, y, 0.9f * k, WHITE, (int)(255 * a));
        else gfx_dot(cv, x, y, WHITE, (int)(255 * a));
    }
}

// the drawing's fine specks over the sky, cool and faint, each twinkling at its own pace; a few bigger
static void d_fine(canvas_t *cv)
{
    const float hv = clampf(F.t / 0.6f, 0, 1);
    if (hv <= 0) return;
    const uint32_t c = gfx_mix(C_PRIM, WHITE, 77);
    for (int i = 0; i < NFINE; i++) {
        const float y = P->fine[i].y;
        if (!gfx_touches(cv, (int)y - 2, (int)y + 2)) continue;
        const int a = (int)((float)P->fine[i].a * twinkle(P->fine[i].pace, P->fine[i].ph) * hv);
        if (P->fine[i].big) gfx_disc(cv, P->fine[i].x, y, 0.75f * L.k, c, a);
        else gfx_dot(cv, P->fine[i].x, y, c, a);
    }
}

// where a line's first n pieces end, n a fraction
static pt_t line_end(const pt_t *p, float n)
{
    const int whole = (int)n;
    if (whole >= NSP) return p[NSP];
    const float f = n - (float)whole;
    return (pt_t){ p[whole].x + (p[whole + 1].x - p[whole].x) * f, p[whole].y + (p[whole + 1].y - p[whole].y) * f };
}

// a line from piece `from` to piece `to`, both fractions: cut where they fall
static void glow_span(canvas_t *cv, const pt_t *p, float from, float to, float w, uint32_t c, float a, const float (*pass)[2], int np)
{
    if (to > NSP) to = NSP;
    if (from < 0) from = 0;
    if (to <= from) return;
    pt_t q[NSP + 3];
    int m = 0;
    q[m++] = line_end(p, from);
    for (int i = (int)from + 1; (float)i < to; i++) q[m++] = p[i];
    q[m++] = line_end(p, to);
    glow_poly(cv, q, m - 1, w, c, a, pass, np);
}

/* the gold: the spiral out of the owl and the ellipse round everything, drawn once when the desk comes up, quiet;
 * over that the board's time up burning along them from the owl (F.live_*), a spark where it has got to */
static void d_golden(canvas_t *cv)
{
    const float u = F.t, k = L.k;
    if (u <= 0) return;
    const float sp = clampf(u * 1000.0f / SPIRAL_MS, 0, 1) * NSP, el = clampf((u * 1000.0f - SPIRAL_MS) / ELLIPSE_MS, 0, 1) * NSP;
    const float ls = fminf(F.live_sp, sp), le = fminf(F.live_el, el);
    glow_span(cv, P->el, le, (float)(int)el, 0.85f, BRAND, 0.38f, AMB, 4);   // the quiet track, only where not yet lived
    glow_span(cv, P->sp, ls, (float)(int)sp, 1.0f, BRAND, 0.38f, AMB, 4);
    const uint32_t hot = gfx_mix(BRAND, WHITE, 90);
    glow_span(cv, P->sp, 0, ls, 1.7f, hot, 1, AMB, 4);
    glow_span(cv, P->el, 0, le, 1.5f, hot, 1, AMB, 4);
    for (int i = 0; i < NDUST; i++) {                  // the amber's dust along them, there once its line is, twinkling
        const float y = P->dust[i].y;
        if (u * 1000.0f < (float)P->dust[i].at_ms || !gfx_touches(cv, (int)y - 1, (int)y + 1)) continue;
        gfx_dot(cv, P->dust[i].x, y, BRAND, (int)((float)P->dust[i].a * twinkle(P->dust[i].pace, P->dust[i].ph)));
    }
    const pt_t *head = u * 1000.0f < SPIRAL_MS ? &P->sp[(int)sp] : u * 1000.0f < SPIRAL_MS + ELLIPSE_MS ? &P->el[(int)el] : NULL;
    if (head && gfx_touches(cv, (int)(head->y - 8 * k), (int)(head->y + 8 * k)))   // the drawing point, bright
        gfx_glow(cv, head->x, head->y, 7 * k, gfx_mix(BRAND, WHITE, 154), 230);
}

/* how far the time up has got along the gold: a spark. over the tiles, since the spiral passes close by their edges;
 * but deep in a tile under its glass, as the line itself is, not over its words. over: 1 drawn after the tiles */
static void d_gold_spark(canvas_t *cv, int over)
{
    const float u = F.t, k = L.k;
    if (u <= 0) return;
    const float sp = clampf(u * 1000.0f / SPIRAL_MS, 0, 1) * NSP, el = clampf((u * 1000.0f - SPIRAL_MS) / ELLIPSE_MS, 0, 1) * NSP;
    const float ls = fminf(F.live_sp, sp), le = fminf(F.live_el, el);
    const pt_t at = le > 0 ? line_end(P->el, le) : line_end(P->sp, ls);
    if (!gfx_touches(cv, (int)(at.y - 9 * k), (int)(at.y + 9 * k))) return;
    int deep = 0;
    for (int i = 0; i < NAPPS; i++) deep |= tile_vis(i) > 0 && in_tile(at.x, at.y, i, -6 * k);
    if (deep == over) return;
    gfx_glow(cv, at.x, at.y, 8 * k, gfx_mix(BRAND, WHITE, 120), 235);   // steady: breathing says failing here
    gfx_disc(cv, at.x, at.y, 1.7f * k, gfx_mix(BRAND, WHITE, 210), 255);
}

/* --- the lines: each tile's to the owl's cyan ring, a dash along it on a question and on its answer --- */
static void d_lines(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, hv = clampf(F.t / 0.3f, 0, 1);
    glow_ring(cv, L.cx, L.cy, L.Ro, 0.55f, C_PRIM, hv * (F.bars ? 0.55f : 0.3f), HT, 5);   // the ring they merge into
    for (int i = 0; i < NAPPS; i++) {
        const float vis = tile_vis(i), len = P->lc[i][NGL];
        if (vis <= 0 || len <= 0) continue;
        const int st = F.tst[i], quiet = st_quiet(st) || st == ST_BOARD, dashed = st_quiet(st) || st == ST_NOWIFI;
        const uint32_t c = st_colour(st);
        const float w = quiet ? 0.6f : 0.8f, a = vis * (quiet ? 0.5f : 0.8f);
        if (dashed) {
            const float dl = 3 * k / len;
            for (float d = 0; d < 1; d += 2 * dl) line_part(cv, i, d, d + dl, w, c, a, HT, 5);
        } else {
            line_part(cv, i, 0, 1, w, c, a, HT, 5);
        }
        // where it merges into the ring a spark, as the drawing has; a small one where it meets its tile
        const pt_t *s = &P->ln[i][0], *e = &P->ln[i][NGL];
        spark(cv, s->x, s->y, (quiet ? 0.7f : 1.05f) * k, vis * (quiet ? 0.6f : 1.0f), c);
        spark(cv, e->x, e->y, 0.5f * k, vis * (quiet ? 0.4f : 0.75f), c);
    }
    // the dashes: a short one running along, its tail fading. no rings, nothing that grows
    for (int p = 0; p < 8; p++) {
        const uint32_t t0 = u->desk.pulse[p].t0;
        if (!t0) continue;
        const int32_t el = (int32_t)(F.now - t0);
        const int dir = u->desk.pulse[p].dir, i = u->desk.pulse[p].line;
        if (el < 0 || el >= (int32_t)pulse_ms(dir) || i >= NAPPS || P->lc[i][NGL] <= 0) continue;
        const float uu = (float)el / (float)pulse_ms(dir);
        if (dir == 0) { line_part(cv, i, 0.7f, 1.0f, 1.4f, C_ALARM, 0.95f * (1 - uu), HT, 5); continue; }
        const float pos = dir == 1 ? uu : 1 - uu, len = 0.2f;
        const uint32_t c = dir == 1 ? C_PRIM : st_colour(F.tst[i]);
        for (int j = 0; j < 4; j++) {
            const float a = dir == 1 ? pos - len * (float)(j + 1) / 4 : pos + len * (float)j / 4;
            line_part(cv, i, a, a + len / 4, 1.6f - (float)j * 0.25f, c, 1 - (float)j * 0.24f, HT, 5);
        }
        const float near = dir == 1 ? 1 - uu : uu;    // the spark where it merges flares as the dash goes by
        if (near > 0.75f) spark(cv, P->ln[i][0].x, P->ln[i][0].y, 1.3f * k, (near - 0.75f) * 4, c);
    }
}

/* --- the tiles' pictures: each lives by its own data, the way its app does --- */

// one of the pictures cut from the drawing, as light: z pixels square at (cx, cy), added. drawn in the glass's
// pixels: on the 5" and 7" boards as many more as the layout is scaled
static void icon(canvas_t *cv, const uint8_t *m, float cx, float cy, float z, int A)
{
    cx = GFX_PX(cx); cy = GFX_PX(cy); z = GFX_PL(z);
    const int n = (int)lroundf(z);
    if (n < 4 || A <= 0) return;
    const int x0 = (int)lroundf(cx - (float)n / 2), y0 = (int)lroundf(cy - (float)n / 2);
    const int ya = y0 > cv->y0 ? y0 : cv->y0, yb = y0 + n - 1 < cv->y0 + cv->h - 1 ? y0 + n - 1 : cv->y0 + cv->h - 1;
    if (ya > yb) return;
    const int32_t step = (DESK_ICON_N << 16) / n;     // the picture's pixels a screen pixel, in 1/65536
    for (int y = ya; y <= yb; y++) {
        uint32_t *row = gfx_row(cv, y);
        const int32_t sy = (y - y0) * step + step / 2 - 32768;
        const int iy = sy < 0 ? 0 : sy >> 16, fy = sy < 0 ? 0 : (sy >> 8) & 255;
        const int iy1 = iy + 1 < DESK_ICON_N ? iy + 1 : DESK_ICON_N - 1;
        const uint8_t *r0 = m + iy * DESK_ICON_N, *r1 = m + iy1 * DESK_ICON_N;
        for (int x = 0; x < n; x++) {
            const int px = x0 + x;
            if (px < 0 || px >= GFX_PW) continue;
            const int32_t sx = x * step + step / 2 - 32768;
            const int ix = sx < 0 ? 0 : sx >> 16, fx = sx < 0 ? 0 : (sx >> 8) & 255;
            const int ix1 = ix + 1 < DESK_ICON_N ? ix + 1 : DESK_ICON_N - 1;
            const int32_t a = r0[ix] & 127, b = r0[ix1] & 127, c = r1[ix] & 127, d = r1[ix1] & 127;
            const int32_t v = ((a * (256 - fx) + b * fx) * (256 - fy) + (c * (256 - fx) + d * fx) * fy) >> 16;
            if (v <= 1) continue;
            row[px] = gfx_add(row[px], A >= 255 ? F.ramp[v] : gfx_scale(F.ramp[v], (uint32_t)A));
        }
    }
}

static void pic_radar(const ui_t *u, canvas_t *cv, float cx, float cy, float s, int A)
{
    const float R = s / 2, lw = fmaxf(1.2f, s / 16), fa = (float)A / 255.0f;
    const int on = !F.stale && u->snap.status == SKY_OK;
    const float bd = -90.0f + 360.0f * (float)(F.now % beam_turn_ms(u)) / (float)beam_turn_ms(u);   // the radar's own beam
    wedge(cv, cx, cy, bd, R, 10, 9.0f, C_PRIM, (on ? 128.0f : 38.0f) * fa);
    glow_ring(cv, cx, cy, R, 1.1f, C_PRIM, fa, FR, 4);
    gfx_ring(cv, cx, cy, R * 0.34f, 1.0f, C_PRIM, (int)(77 * fa));
    gfx_ring(cv, cx, cy, R * 0.67f, 1.0f, C_PRIM, (int)(77 * fa));
    seg(cv, cx - R, cy, cx + R, cy, 1.0f, C_PRIM, (int)(51 * fa));
    seg(cv, cx, cy - R, cx, cy + R, 1.0f, C_PRIM, (int)(51 * fa));
    float bx, by;
    polar(cx, cy, bd, R, &bx, &by);
    const float B[4] = { cx, cy, bx, by };
    glow_edges(cv, B, 2, 0, 0.9f, C_PRIM, fa * (on ? 1.0f : 0.4f), FR, 4);
    spark(cv, cx, cy, fmaxf(0.7f, lw * 0.35f), fa * (on ? 1.0f : 0.5f), C_PRIM);
    for (int i = 0; i < F.np; i++) {                   // where the last answer put them, glowing just after the beam
        const float ad = F.pang[i], rr = R * (0.1f + 0.85f * F.pkm[i] / F.range);
        const float since = fmodf(fmodf(bd - ad, 360.0f) + 360.0f, 360.0f) / 360.0f, gl = on ? (1 - since) * (1 - since) : 0;
        float x, y;
        polar(cx, cy, ad, rr, &x, &y);
        gfx_disc(cv, x, y, fmaxf(0.8f, lw * 0.32f) * (1 + 0.6f * gl), on ? C_FOCUS : C_QUIET, (int)((float)A * (0.4f + 0.6f * gl)));
    }
}

// the drawing's constellation: its eleven stars (the bigger flagged) and the lines between them, read off the picture
static const float SKY_STAR[11][3] = {
    { -0.708f, -0.612f, 0 }, { -0.081f, -0.807f, 1 }, { 0.660f, -0.731f, 1 }, { 1.0f, -0.335f, 1 }, { 0.148f, -0.304f, 0 },
    { -1.0f, -0.155f, 1 }, { -0.148f, 0.006f, 0 }, { 0.391f, -0.049f, 0 }, { 0.842f, 0.210f, 1 }, { 0.163f, 0.432f, 0 },
    { 0.522f, 0.807f, 1 } };
static const uint8_t SKY_LINE[15][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 8 }, { 0, 5 }, { 5, 6 }, { 1, 4 }, { 4, 2 },
                                         { 4, 6 }, { 4, 7 }, { 7, 8 }, { 6, 9 }, { 7, 9 }, { 9, 8 }, { 9, 10 } };

static void pic_sky(canvas_t *cv, float cx, float cy, float s, int A)
{
    const float q = s / 2 * 0.9f, fa = (float)A / 255.0f;
    for (int i = 0; i < 15; i++) {
        const float P[4] = { cx + SKY_STAR[SKY_LINE[i][0]][0] * q, cy + SKY_STAR[SKY_LINE[i][0]][1] * q,
                             cx + SKY_STAR[SKY_LINE[i][1]][0] * q, cy + SKY_STAR[SKY_LINE[i][1]][1] * q };
        glow_edges(cv, P, 2, 0, 0.45f, C_PRIM, 0.75f * fa, FR, 4);
    }
    for (int i = 0; i < 11; i++) {                     // tonight's stars, twinkling each at its own pace
        const float tw = 0.5f + 0.5f * wave(F.ts * (0.8f + hash01((uint32_t)i + 99u) * 1.6f) + (float)i);
        spark(cv, cx + SKY_STAR[i][0] * q, cy + SKY_STAR[i][1] * q, fmaxf(0.7f, s * (SKY_STAR[i][2] > 0 ? 0.03f : 0.022f)) * (0.85f + 0.3f * tw),
              (0.6f + 0.4f * tw) * fa, C_PRIM);
    }
}

// the drawing's weather, by the real one: an amber sun drawn as a ring with its rays (turning, a turn in some 45 s),
// or the moon in its phase by night; the cloud as a glowing outline over dark glass, hiding the sun behind it; the
// rain falling out of it, or the snow. t is the time it lives by: 0, a picture that stands still
static void pic_weather(canvas_t *cv, int kind, float cx, float cy, float s, float t, int A)
{
    const float r = s / 2, lw = fmaxf(1.2f, s / 16), a = (float)A / 255.0f;
    const int clear = kind == WX_CLEAR;
    const float bx = clear ? cx : cx - r * 0.3f, by = clear ? cy : cy - r * 0.32f, sr = clear ? r * 0.4f : r * 0.27f;
    if (!gfx_touches(cv, (int)(cy - r * 1.1f), (int)(cy + r * 1.1f))) return;
    if (!F.wx_night) {
        glow_ring(cv, bx, by, sr, 0.9f, BRAND, a, FR, 4);
        const float turn = t * 0.14f;
        for (int i = 0; i < 8; i++) {
            const float q = (float)i * PI_F / 4 + turn, P[4] = { bx + cosf(q) * sr * 1.4f, by + sinf(q) * sr * 1.4f,
                                                                 bx + cosf(q) * sr * 1.9f, by + sinf(q) * sr * 1.9f };
            glow_edges(cv, P, 2, 0, 0.8f, BRAND, a, FR, 4);
        }
    } else {
        moon_pic(cv, bx, by, sr * 1.15f, F.moon_seen, A);
    }
    if (clear) return;
    const float drift = t ? sinf(t * 2 * PI_F / 24) * r * 0.1f : 0.0f;
    const float cw = r * 1.3f, x0 = cx - cw * 0.42f + drift, yb = cy + r * 0.3f;
    // its lobes, circles: (x, y) from the cloud's bottom left in its widths, the radius. each drawn whole as a ring,
    // then the glass laid over them all, so only their outer edge is left: the cloud's outline, smooth, and the sun
    // behind it hidden. its flat bottom last
    static const float LOBE[4][3] = { { 0.14f, 0.13f, 0.13f }, { 0.36f, 0.26f, 0.17f }, { 0.6f, 0.3f, 0.22f }, { 0.86f, 0.14f, 0.14f } };
    const int wet = kind == WX_RAIN || kind == WX_DRIZZLE || kind == WX_STORM || kind == WX_SNOW;
    const uint32_t oc = wet || kind == WX_FOG ? gfx_mix(C_PRIM, C_DIM, 102) : C_PRIM, glass = gfx_mix(C_PANEL, C_BG0, 128);
    for (int j = 0; j < 4; j++) glow_ring(cv, x0 + cw * LOBE[j][0], yb - cw * LOBE[j][1], cw * LOBE[j][2], 0.9f, oc, a, FR, 4);
    for (int j = 0; j < 4; j++) gfx_disc(cv, x0 + cw * LOBE[j][0], yb - cw * LOBE[j][1], fmaxf(0.5f, cw * LOBE[j][2] - 0.7f), glass, A);
    const float base[12] = { x0 + cw * 0.14f, yb, x0 + cw * 0.86f, yb, x0 + cw * 0.86f, yb - cw * 0.14f,
                             x0 + cw * 0.6f, yb - cw * 0.3f, x0 + cw * 0.36f, yb - cw * 0.26f, x0 + cw * 0.14f, yb - cw * 0.13f };
    gfx_poly(cv, base, 6, glass, A);
    const float B[4] = { x0 + cw * 0.14f, yb, x0 + cw * 0.86f, yb };
    glow_edges(cv, B, 2, 0, 0.9f, oc, a, FR, 4);
    if (kind == WX_SNOW) {
        for (int j = 0; j < 4; j++) {
            const float ph = fmodf(t * 0.35f + (float)j * 0.29f, 1.0f);
            const float x = x0 + cw * (0.22f + (float)j * 0.19f) + (t ? sinf(t * 1.3f + (float)j) * r * 0.06f : 0.0f);
            gfx_disc(cv, x, yb + r * 0.15f + ph * r * 0.5f, fmaxf(1.0f, lw * 0.6f), WHITE, (int)((float)A * (1 - ph * 0.6f)));
        }
    } else if (wet) {
        for (int j = 0; j < 4; j++) {
            const float ph = fmodf(t * 1.5f + (float)j * 0.37f, 1.0f), x = x0 + cw * (0.22f + (float)j * 0.19f), y = yb + r * 0.12f + ph * r * 0.42f;
            const float D[4] = { x, y, x - r * 0.08f, y + r * 0.2f };
            glow_edges(cv, D, 2, 0, 0.7f, RGB(77, 166, 255), a * (1 - ph * 0.7f), FR, 4);
        }
    }
    if (kind == WX_STORM) {                                // the lightning, still: amber, the drawing's one warm stroke
        const float x = cx, y = yb + r * 0.05f;
        const float Z[8] = { x + r * 0.1f, y, x - r * 0.1f, y + r * 0.25f, x + r * 0.1f, y + r * 0.25f, x - r * 0.08f, y + r * 0.52f };
        glow_edges(cv, Z, 4, 0, 0.8f, BRAND, a, FR, 4);
    }
}

static void pic(const ui_t *u, canvas_t *cv, int app, float cx, float cy, float s, int A)
{
    const float lw = fmaxf(1.2f, s / 16);
    switch (app) {
    case A_RADAR: pic_radar(u, cv, cx, cy, s, A); break;
    case A_SKY:   pic_sky(cv, cx, cy, s, A); break;
    case A_WEATHER:
        if (F.has_wx) pic_weather(cv, F.wx_kind, cx, cy, s, F.ts, A);
        else pic_weather(cv, WX_PARTLY, cx, cy, s, 0, A / 2);   // no forecast yet: a picture that stands still, dim
        break;
    case A_SHIPS: icon(cv, DESK_ICON_SHIPS, cx + s * 0.03f, cy, s, A); break;   // asked on demand, as the map: it stands lit
    case A_SCAN:  icon(cv, DESK_ICON_SCAN, cx, cy, s * 1.06f, A); break;   // its radio is off till it is opened: it stands still
    default: {
        const float z = s * 1.06f, hx = cx + (0.372f - 0.5f) * z, hy = cy + (0.572f - 0.5f) * z;
        icon(cv, DESK_ICON_MAP, cx, cy, z, A);
        // the drawing's pin is home: it breathes, you are here
        glow_ring(cv, hx, hy, lw * 2.4f, 0.45f, C_PRIM, (float)A / 255.0f * (0.25f + 0.6f * breathe()), FR, 4);
        spark(cv, hx, hy, fmaxf(0.6f, lw * 0.4f), (float)A / 255.0f * (0.6f + 0.4f * breathe()), C_PRIM);
        break;
    }
    }
}

/* --- the tiles --- */
#if !RADAR_ROUND

// a tile's outline: a cut at each corner, [top left, top right, bottom right, bottom left]
static void panel_pts(float x, float y, float w, float h, const float *c, float *P)
{
    const float Q[16] = { x + c[0], y, x + w - c[1], y, x + w, y + c[1], x + w, y + h - c[2],
                          x + w - c[2], y + h, x + c[3], y + h, x, y + h - c[3], x, y + c[0] };
    memcpy(P, Q, sizeof Q);
}

/* the drawing's frames are not ruled boxes: on two edges of each a stretch stands out a little, its ends at 45
 * degrees, and every corner burns brighter than the edges between. which edges, for the left column by row: 0 the
 * top, 1 the inner side, 2 the bottom, 3 the outer side; the stretch in parts of the edge from its corner, going
 * round clockwise. the right column is the mirror, as the cuts are */
static const float STEP[3][2][3] = {
    { { 0, 0.22f, 0.56f }, { 3, 0.42f, 0.80f } },      // the top row: along the top, down the outer side
    { { 3, 0.24f, 0.64f }, { 2, 0.18f, 0.52f } },      // the middle: the outer side, the bottom
    { { 2, 0.46f, 0.80f }, { 3, 0.20f, 0.56f } },      // the bottom row: the bottom, up the outer side
};

typedef struct { float P[32]; int n, ns; float S[2][8]; float C[4][8]; } frame_t;

// tile i's frame, w by h at (x, y), its cuts [top left, top right, bottom right, bottom left] as the left column has
// them: the outline with its steps (P, n points), the glass under each step (S), each corner's bright piece (C)
static void frame_of(int i, float x, float y, float w, float h, const float *c, frame_t *f)
{
    const float d = 2.0f * L.k, arm = fminf(w, h) * 0.14f;
    // each edge: where it starts, its way along, its way out
    const float E[4][6] = { { c[0], 0, 1, 0, 0, -1 }, { w, c[1], 0, 1, 1, 0 }, { w - c[2], h, -1, 0, 0, 1 }, { 0, h - c[3], 0, -1, -1, 0 } };
    const float len[4] = { w - c[0] - c[1], h - c[1] - c[2], w - c[2] - c[3], h - c[3] - c[0] };
    f->n = f->ns = 0;
    for (int e = 0; e < 4; e++) {
        const float *q = E[e];
        f->P[2 * f->n] = q[0];
        f->P[2 * f->n + 1] = q[1];
        f->n++;
        for (int s = 0; s < 2; s++) {
            const float *st = STEP[APP[i].row][s];
            if ((int)st[0] != e) continue;
            const float a = st[1] * len[e], b = st[2] * len[e];
            const float S[8] = { q[0] + q[2] * a, q[1] + q[3] * a, q[0] + q[2] * (a + d) + q[4] * d, q[1] + q[3] * (a + d) + q[5] * d,
                                 q[0] + q[2] * (b - d) + q[4] * d, q[1] + q[3] * (b - d) + q[5] * d, q[0] + q[2] * b, q[1] + q[3] * b };
            memcpy(&f->P[2 * f->n], S, sizeof S);
            memcpy(f->S[f->ns++], S, sizeof S);
            f->n += 4;
        }
    }
    const float C[4][8] = {
        { w - c[1] - arm, 0, w - c[1], 0, w, c[1], w, c[1] + arm },
        { w, h - c[2] - arm, w, h - c[2], w - c[2], h, w - c[2] - arm, h },
        { c[3] + arm, h, c[3], h, 0, h - c[3], 0, h - c[3] - arm },
        { 0, c[0] + arm, 0, c[0], c[0], 0, c[0] + arm, 0 } };
    memcpy(f->C, C, sizeof C);
    // the right column the mirror; then where the tile stands
    const int mir = !APP[i].left;
    for (int j = 0; j < f->n; j++) { f->P[2 * j] = x + (mir ? w - f->P[2 * j] : f->P[2 * j]); f->P[2 * j + 1] += y; }
    for (int s = 0; s < f->ns; s++)
        for (int j = 0; j < 4; j++) { f->S[s][2 * j] = x + (mir ? w - f->S[s][2 * j] : f->S[s][2 * j]); f->S[s][2 * j + 1] += y; }
    for (int s = 0; s < 4; s++)
        for (int j = 0; j < 4; j++) { f->C[s][2 * j] = x + (mir ? w - f->C[s][2 * j] : f->C[s][2 * j]); f->C[s][2 * j + 1] += y; }
}
#endif

// the drawing's warning sign: a triangle's outline round an exclamation mark, (x, y) its middle, r its half height
static void warning(canvas_t *cv, float x, float y, float r, uint32_t c, int a)
{
    if (a <= 0 || !gfx_touches(cv, (int)(y - r) - 2, (int)(y + r) + 2)) return;
    const float w = fmaxf(1.0f, r * 0.22f);
    gfx_line(cv, x, y - r, x + r * 1.1f, y + r * 0.95f, w, c, a);
    gfx_line(cv, x + r * 1.1f, y + r * 0.95f, x - r * 1.1f, y + r * 0.95f, w, c, a);
    gfx_line(cv, x - r * 1.1f, y + r * 0.95f, x, y - r, w, c, a);
    gfx_line(cv, x, y - r * 0.35f, x, y + r * 0.25f, w, c, a);
    gfx_disc(cv, x, y + r * 0.58f, w * 0.55f, c, a);
}

#if RADAR_ROUND
// the dial's glass across at dy from its middle, inside its inner line
static float dial_room(float dy)
{
    const float r = L.rs - 3 * L.k;
    return fabsf(dy) >= r ? 0.0f : 2.0f * sqrtf(r * r - dy * dy);
}

/* the round glass's tiles are dials, a chronograph's: dark glass a little lit from above; the frame a ring in its
 * state's colour, a stretch of its outer side standing out as a tile's step, short pieces burning at its four corners
 * (the diagonals); the name over the picture, what it says under it. the source's name has no room here: the line's
 * colour says how it is, the app says who */
// a dial's step, from the points the picture keeps; without one, worked out here
static void dial_step(canvas_t *cv, int i, float x, float y, uint32_t edge, float ea)
{
    const float k = L.k, rs = L.rs;
    const int a = (int)(255 * ea);
    if (P) {
        const pt_t *q = P->step[i];
        for (int j = 0; j < P->nstep[i]; j++) seg(cv, x + q[j].x, y + q[j].y, x + q[j + 1].x, y + q[j + 1].y, 1.0f * k, edge, a);
        for (int s = 0; s < 2; s++) {
            const pt_t *e = P->stem[i][s];
            seg(cv, x + e[0].x, y + e[0].y, x + e[1].x, y + e[1].y, 1.0f * k, edge, a);
        }
        return;
    }
    const float out = app_ang(i) + 90.0f, d = 2 * k, half = 32.0f, cut = d / rs / D2R;
    gfx_arc(cv, x, y, rs + d, out - half + cut, out + half - cut, 1.0f * k, edge, a);
    for (int s = -1; s <= 1; s += 2) {
        const float a0 = (out + (float)s * half) * D2R, a1 = (out + (float)s * (half - cut)) * D2R;
        seg(cv, x + sinf(a0) * rs, y - cosf(a0) * rs, x + sinf(a1) * (rs + d), y - cosf(a1) * (rs + d), 1.0f * k, edge, a);
    }
}

// a dial's four corners, burning, their middles glowing: as dial_step
static void dial_corners(canvas_t *cv, float x, float y, uint32_t edge, uint32_t hot, float ea)
{
    const float k = L.k, rs = L.rs;
    for (int c = 0; c < 4; c++) {
        float gx, gy;
        if (P) {
            const pt_t *q = P->corner[c];
            for (int j = 0; j < P->ncorner[c]; j++) seg(cv, x + q[j].x, y + q[j].y, x + q[j + 1].x, y + q[j + 1].y, 1.7f * k, hot, (int)(255 * ea));
            gx = x + P->cglow[c].x;
            gy = y + P->cglow[c].y;
        } else {
            const float a = 45.0f + 90.0f * (float)c;
            gx = x + sinf(a * D2R) * rs;
            gy = y - cosf(a * D2R) * rs;
            gfx_arc(cv, x, y, rs, a - 10.0f, a + 10.0f, 1.7f * k, hot, (int)(255 * ea));
        }
        if (gfx_touches(cv, (int)(gy - 7 * k), (int)(gy + 7 * k))) gfx_glow(cv, gx, gy, 6 * k, edge, (int)(110 * ea));
    }
}

static void d_tiles(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, rs = L.rs;
    for (int i = 0; i < NAPPS; i++) {
        if (!app_on(i)) continue;
        const float x = L.t[i].cx, y = L.t[i].cy;
        if (!gfx_touches(cv, (int)(y - rs - 8 * k), (int)(y + rs + 8 * k))) continue;
        const float vis = tile_vis(i);
        if (vis <= 0) continue;
        const int st = F.tst[i], failing = st == ST_FAIL || st == ST_NOWIFI, quiet = st_quiet(st);
        const uint32_t col = st_colour(st);
        const float gw = fmaxf(glow_after(F.t - L.t[i].lit), glow_after(since_s(u->desk.lit_app[i])));
        const int pressed = F.press == 1 + i;
        gfx_disc(cv, x, y, rs, desk_glass(pressed ? 2 : 0), (int)(235 * vis));
        gfx_glow(cv, x, y - rs * 0.5f, rs * 0.75f, C_PRIM, (int)(36 * vis));
        if (gw > 0) glow_ring(cv, x, y, rs, 3.0f, C_PRIM, 0.35f * gw * vis, FR, 2);
        const float ea = (pressed ? 1.0f : failing ? 0.35f + 0.65f * breathe() : quiet ? 0.55f : 1.0f) * vis;
        const uint32_t edge = pressed || gw > 0.3f ? C_FOCUS : col, hot = gfx_mix(edge, WHITE, 150);
        glow_ring(cv, x, y, rs, 1.0f, edge, ea, FR, 4);
        dial_step(cv, i, x, y, edge, ea);             // the step on its outer side, and the four corners burning
        dial_corners(cv, x, y, edge, hot, ea);
        gfx_ring(cv, x, y, rs - 2.5f * k, 1.0f, col, (int)(64 * vis));
        // the name over the picture, in the big letters where they fit; what it says under it, cut to its first word
        // where it does not, a warning sign beside it where there is room
        const font_t *fs = &FONT_SMALL;
        const int A = (int)(255 * vis);
        const float nb = y - 15 * k, sb = y + 21 * k;
        const font_t *fn = (float)font_width(L.fn, APP[i].name) <= dial_room(nb - (float)FONT_ASCENT(L.fn) - y) ? L.fn : fs;
        text_at(cv, fn, x, nb, APP[i].name, pressed ? C_FOCUS : C_PRIM, A, 0);
        const float ptop = nb + 2 * k, pbot = sb - (float)FONT_ASCENT(fs) - 2 * k, ps = fminf(L.t[i].pic, pbot - ptop);
        canvas_t in;
        if (gfx_sub(cv, (int)ptop, (int)pbot + 1, &in)) pic(u, &in, i, x, (ptop + pbot) / 2, ps, A);
        const uint32_t amber = quiet && !pressed ? gfx_mix(BRAND, C_PANEL, 97) : BRAND;
        char said[20];
        if (i == A_SKY) snprintf(said, sizeof said, "%.5s", F.clock);   // SKY at twelve says the hour: no UTC, no room
        else snprintf(said, sizeof said, "%s", F.said[i]);
        const float room = dial_room(sb - y);
        if (font_width(fs, said) > (int)room) {
            char *sp = strchr(said, ' ');
            if (sp) *sp = 0;
        }
        const float r = (float)FONT_ASCENT(fs) * 0.5f;
        const int warn = (failing || st == ST_SLOW) && (float)font_width(fs, said) + r * 3.2f <= room;
        const float tw = (float)font_width(fs, said) + (warn ? r * 3.2f : 0), tx = x - tw / 2;
        text_at(cv, fs, tx, sb, said, amber, A, -1);
        if (warn) warning(cv, tx + (float)font_width(fs, said) + r * 2.2f, sb - r * 0.95f, r, failing ? C_ALARM : BRAND,
                          (int)((float)A * (failing ? 0.45f + 0.55f * breathe() : 1.0f)));
    }
}
#else
static void d_tiles(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, big = 7 * k, small = 3 * k;
    for (int i = 0; i < NAPPS; i++) {
        const float x = L.t[i].x, y = L.t[i].y, w = L.tw, h = L.th;
        if (!gfx_touches(cv, (int)(y - 6 * k), (int)(y + h + 6 * k))) continue;
        const float vis = tile_vis(i);
        if (vis <= 0) continue;
        const int st = F.tst[i], failing = st == ST_FAIL || st == ST_NOWIFI, quiet = st_quiet(st), left = APP[i].left;
        const uint32_t col = st_colour(st);
        // a glow just after the drawing line found it, or its data came: as a plane after the radar's beam
        const float gw = fmaxf(glow_after(F.t - L.t[i].lit), glow_after(since_s(u->desk.lit_app[i])));
        // the big cuts on the outer top corner and the inner bottom one, small on the other two: mirrored about the owl
        const float cuts[4] = { left ? big : small, left ? small : big, left ? big : small, left ? small : big };
        float P[16], Q[16];
        panel_pts(x, y, w, h, cuts, P);
        const float lc[4] = { big, small, big, small };
        frame_t f;
        frame_of(i, x, y, w, h, lc, &f);
        const int pressed = F.press == 1 + i;          // its glass and its edge then as any button's (box)
        const uint32_t glass = desk_glass(pressed ? 2 : 0);
        gfx_poly(cv, P, 8, glass, (int)(235 * vis));   // dark glass, a little light from above; under the steps too
        for (int s = 0; s < f.ns; s++) gfx_poly(cv, f.S[s], 4, glass, (int)(235 * vis));
        const float lit_h = h * 0.45f;
        for (int r = 0; r < cv->h; r++) {               // the glass's rows; the span in the layout's pixels, then the glass's
            const float yy = gfx_lrowf(cv, r) + 0.5f;
            if (yy < y + 1 || yy > y + lit_h) continue;
            const float ca = yy < y + cuts[0] ? cuts[0] - (yy - y) : 0, cb = yy < y + cuts[1] ? cuts[1] - (yy - y) : 0;
            const int xa = GFX_Z((int)ceilf(x + ca + 1)), xb = GFX_Z((int)floorf(x + w - cb - 1) + 1) - 1;
            const uint32_t add = gfx_scale(C_PRIM, (uint32_t)(30 * vis * (1 - (yy - y) / lit_h)));
            uint32_t *row = cv->px + r * GFX_PW;
            for (int xx = xa < 0 ? 0 : xa; xx <= xb && xx < GFX_PW; xx++) row[xx] = gfx_add(row[xx], add);
        }
        if (gw > 0) glow_edges(cv, f.P, f.n, 1, 3.0f, C_PRIM, 0.35f * gw * vis, FR, 2);
        const float ea = (pressed ? 1.0f : failing ? 0.35f + 0.65f * breathe() : quiet ? 0.55f : 1.0f) * vis;
        const uint32_t edge = pressed || gw > 0.3f ? C_FOCUS : col;
        glow_edges(cv, f.P, f.n, 1, 1.0f, edge, ea, FR, 4);
        // the corners burn: a hot line over the outline's own glow. a glow of their own cost the boards a fifth of the frame
        for (int c = 0; c < 4; c++) {
            for (int e = 0; e < 3; e++)
                seg(cv, f.C[c][2 * e], f.C[c][2 * e + 1], f.C[c][2 * e + 2], f.C[c][2 * e + 3], 1.7f * k, gfx_mix(edge, WHITE, 150), (int)(255 * ea));
            const float gx = (f.C[c][2] + f.C[c][4]) / 2, gy = (f.C[c][3] + f.C[c][5]) / 2;   // the cut's middle glows
            if (gfx_touches(cv, (int)(gy - 7 * k), (int)(gy + 7 * k))) gfx_glow(cv, gx, gy, 6 * k, edge, (int)(110 * ea));
        }
        const float ic[4] = { fmaxf(1, cuts[0] - k), fmaxf(1, cuts[1] - k), fmaxf(1, cuts[2] - k), fmaxf(1, cuts[3] - k) };
        panel_pts(x + 2.5f * k, y + 2.5f * k, w - 5 * k, h - 5 * k, ic, Q);
        for (int e = 0; e < 8; e++) seg(cv, Q[2 * e], Q[2 * e + 1], Q[(2 * e + 2) % 16], Q[(2 * e + 3) % 16], 1.0f, col, (int)(64 * vis));
        // the golden cut: the picture's square on the outer side, the words on the inner
        const float ps = L.t[i].pic * 0.9f, px = left ? x + ps / 2 + 4 * k : x + w - ps / 2 - 4 * k;
        canvas_t in;
        if (gfx_sub(cv, (int)(y + 2 * k), (int)(y + h - 2 * k), &in)) pic(u, &in, i, px, L.t[i].cy, ps, (int)(255 * vis));
        // the drawing's words: the name in the instrument colour, where it comes from and what came in the bar's amber,
        // a warning sign beside what is wrong: amber when slow, red when it fails or there is no WiFi, breathing
        const font_t *fs = &FONT_SMALL;
        // the frame's inner side leans in towards its bottom cut, 5 k by the last line: the words keep 5 k off it there
        const float tx = left ? px + ps / 2 + 4 * k : x + 10 * k, room = (left ? x + w - 9 * k : px - ps / 2) - tx;
        const font_t *fn = font_width(L.fn, APP[i].name) > (int)room ? fs : L.fn;
        const float block = (float)(FONT_LINE_H(L.fn) + 2 * FONT_LINE_H(fs)) + 4 * k, top = L.t[i].cy - block / 2;
        const int A = (int)(255 * vis);
        text_at(cv, fn, tx, top + (float)FONT_ASCENT(L.fn), APP[i].name, pressed ? C_FOCUS : C_PRIM, A, -1);
        const uint32_t amber = quiet && !pressed ? gfx_mix(BRAND, C_PANEL, 97) : BRAND;
        const char *from = F.tsrc[i] >= 0 ? SRC[F.tsrc[i]].name : APP[i].from, *two = strchr(from, ' ');
        const float fb = top + (float)FONT_LINE_H(L.fn) + 2 * k + (float)FONT_ASCENT(fs);
        if (two && font_width(fs, from) > (int)room) {  // OPEN WATERS on the 2.8": half a space, or it ran into the ship
            char one[12];
            snprintf(one, sizeof one, "%.*s", (int)(two - from), from);
            text_at(cv, fs, tx, fb, one, amber, A, -1);
            text_at(cv, fs, tx + (float)font_width(fs, one) + 3 * k, fb, two + 1, amber, A, -1);
        } else {
            text_at(cv, fs, tx, fb, from, amber, A, -1);
        }
        int warn = failing || st == ST_SLOW;
        char said[20];
        snprintf(said, sizeof said, "%s", F.said[i]);
        if (font_width(fs, said) > (int)room) {        // what does not fit is cut to its first word
            char *sp = strchr(said, ' ');
            if (sp) *sp = 0;
        }
        // the words before the sign: where both do not fit the sign goes, the tile's frame says it too
        if (warn && (float)font_width(fs, said) + (float)FONT_ASCENT(fs) * 1.6f > room) warn = 0;
        const float sb = top + (float)(FONT_LINE_H(L.fn) + FONT_LINE_H(fs)) + 4 * k + (float)FONT_ASCENT(fs);
        text_at(cv, fs, tx, sb, said, amber, A, -1);
        if (warn) {
            const float r = (float)FONT_ASCENT(fs) * 0.5f;
            warning(cv, tx + (float)font_width(fs, said) + r * 2.2f, sb - r * 0.95f, r, failing ? C_ALARM : BRAND,
                    (int)((float)A * (failing ? 0.45f + 0.55f * breathe() : 1.0f)));
        }
    }
}
#endif

/* --- the owl: its amber ring, the compass, the glass, the owl itself, its name --- */
static void onring(float az, float *x, float *y) { polar(L.cx, L.cy, az - 90.0f, L.Rc, x, y); }

static void d_owl(const ui_t *u, canvas_t *cv, float x, float y, float R, int V)
{
    for (int sx = -1; sx <= 1; sx += 2)                // the ear tufts, over the rim
        gfx_tri(cv, x + (float)sx * R * 0.22f, y - R * 0.86f, x + (float)sx * R * 0.62f, y - R * 1.12f, x + (float)sx * R * 0.58f, y - R * 0.6f, BRAND, V * 230 / 255);
    for (int sx = -1; sx <= 1; sx += 2)                // the facial disc
        gfx_ring(cv, x + (float)sx * R * 0.36f, y - R * 0.08f, R * 0.47f, fmaxf(1.0f, R * 0.05f), C_PRIM, V * 90 / 255);
    for (int i = 0; i < 3; i++) {                      // the breast's feathers
        const float fy = y + R * (0.5f + (float)i * 0.14f), fw = R * (0.22f - (float)i * 0.04f);
        seg(cv, x - fw, fy - fw * 0.5f, x, fy, fmaxf(1.0f, R * 0.05f), C_PRIM, V * 90 / 255);
        seg(cv, x, fy, x + fw, fy - fw * 0.5f, fmaxf(1.0f, R * 0.05f), C_PRIM, V * 90 / 255);
    }
    // amber-rimmed eyes that look where the data is; they blink now and then, half shut with no WiFi
    const float er = R * 0.3f, rw = fmaxf(1.2f, R * 0.08f);
    for (int sx = -1; sx <= 1; sx += 2) {
        const float ex = x + (float)sx * R * 0.36f, ey = y - R * 0.08f;
        if (F.blink) { seg(cv, ex - er, ey, ex + er, ey, rw, BRAND, V); continue; }
        gfx_disc(cv, ex, ey, er, C_BG0, V);
        gfx_ring(cv, ex, ey, er, rw, BRAND, V);
        const float ix = ex + u->desk.ex * er * 0.35f, iy = ey + u->desk.ey * er * 0.35f + (F.sleepy ? er * 0.3f : 0);
        gfx_disc(cv, ix, iy, er * 0.62f, C_PRIM, V);
        gfx_glow(cv, ix, iy, er * 0.5f, C_FOCUS, V * 200 / 255);
        gfx_disc(cv, ix, iy, er * 0.24f, C_BG0, V);
        gfx_disc(cv, ix - er * 0.18f, iy - er * 0.2f, fmaxf(0.6f, er * 0.09f), WHITE, V * 230 / 255);
        if (F.sleepy) {                                // the upper lid down over half the eye
            float P[18];
            for (int j = 0; j < 9; j++) {
                P[2 * j] = ex + cosf((180.0f + 22.5f * (float)j) * D2R) * (er - 0.5f * L.k);
                P[2 * j + 1] = ey + sinf((180.0f + 22.5f * (float)j) * D2R) * (er - 0.5f * L.k);
            }
            gfx_poly(cv, P, 9, C_GLASS, V);
            seg(cv, ex - er, ey, ex + er, ey, rw, BRAND, V);
        }
    }
    gfx_tri(cv, x - R * 0.1f, y + R * 0.1f, x + R * 0.1f, y + R * 0.1f, x, y + R * 0.38f, BRAND, V);   // the beak
}

static void d_hub(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, x = L.cx, y = L.cy, R = L.R, vis = clampf(F.t / 0.3f, 0, 1);
    if (vis <= 0) return;
    const int V = (int)(255 * vis);
    if (gfx_touches(cv, (int)(y - L.Ra - 8 * k), (int)(y + L.Ra + 8 * k))) {
        glow_ring(cv, x, y, L.Ra, 0.8f, BRAND, vis, AMB, 4);   // the amber ring the spiral comes out of, phi times the glass
        // the compass between them: north, the sun and the moon where they stand now
        gfx_ring(cv, x, y, L.Rc, 1.0f, C_QUIET, (int)(140 * vis));
        for (int i = 0; i < 12; i++) seg(cv, P->tick[i][0], P->tick[i][1], P->tick[i][2], P->tick[i][3], 1.0f, C_QUIET, (int)(140 * vis));
        const float ny = y - L.Rc;
        gfx_tri(cv, x, ny - 3.5f * k, x + 2.2f * k, ny + 0.5f * k, x - 2.2f * k, ny + 0.5f * k, C_FOCUS, V);
        if (F.sky) {                                   // both always where they stand: under the horizon dim
            float sx, sy, mx, my;
            onring(F.moon_az, &mx, &my);
            const int ma = F.moon_el > 0 ? V : V * 80 / 255;
            moon_pic(cv, mx, my, SUN_R * 1.35f * k, F.moon_seen, ma);
            gfx_ring(cv, mx, my, SUN_R * 1.35f * k, 1.0f, RGB(238, 242, 250), ma / 2);   // its rim: a new moon is still there
            onring(F.sun_az, &sx, &sy);
            sun_pic(cv, sx, sy, SUN_R * k, F.ts, F.sun_el > -1.0f ? V : V * 70 / 255);
        }
        // the glass, lit as the radar's scope; its rim tells the WiFi: bright when strong, broken and breathing when gone
        gfx_disc(cv, x, y, R, C_GLASS, V);
        gfx_glow(cv, x, y - 0.45f * R, 0.8f * R, C_PRIM, V * 50 / 255);
        if (!F.bars) {
            const int a = (int)((float)V * (0.4f + 0.6f * breathe()));
            for (int i = 0; i < 12; i++) gfx_arc(cv, x, y, R, (float)i * 30.0f, (float)i * 30.0f + 15.0f, 1.6f * k, C_ALARM, a);
        } else if (since_s(u->desk.lit_hub) < 0.6f) {
            gfx_ring(cv, x, y, R, 1.6f * k, C_FOCUS, V);   // our site answered
        } else {
            gfx_ring(cv, x, y, R, 1.6f * k, C_PRIM, (int)((float)V * (0.35f + (float)F.bars * 0.16f)));
        }
        uint32_t fill, ink;
        if (alarm_colours(u, 0, &fill, &ink)) gfx_ring(cv, x, y, R, 4.5f * k, fill, V);   // SET's ON SCREEN: an app's way home lights, here the owl's rim
        d_owl(u, cv, x, y, R, V);
    }
#if !RADAR_ROUND                                       /* the round glass says how they are at twelve (d_bar) */
    // its name under it, and in a word how its servers are
    text_at(cv, L.fn, x, name_base(), "OWLOS", BRAND, V, 0);
    const float room = fminf(L.sum_room, 2 * (x - (L.t[A_SCAN].x + L.tw)) - 6 * k);   // between the bottom tiles and their lines
    text_at(cv, &FONT_SMALL, x, sum_base(), font_width(&FONT_SMALL, F.sum) > (int)room ? F.sum_short : F.sum, F.sum_c, V, 0);
#endif
}

static void wifi_bars(canvas_t *cv, float x, float y, float h, uint32_t c)
{
    const float k = L.k;
    for (int i = 0; i < 4; i++) {
        const float bh = h * (float)(i + 1) / 4.0f;
        gfx_fill(cv, (int)lroundf(x + (float)i * 3.5f * k), (int)lroundf(y + h - bh), (int)fmaxf(2.0f, roundf(2.2f * k)), (int)lroundf(bh), c, i < F.bars ? 255 : 64);
    }
    if (!F.bars) seg(cv, x - k, y + h, x + 14 * k, y, 1.4f * k, c, 255);
}

// a settings gear as everyone knows it: a body, eight square teeth, a hole through it in the colour it lies on
static void gear(canvas_t *cv, float x, float y, float r, uint32_t c, uint32_t under)
{
    if (!gfx_touches(cv, (int)(y - r) - 1, (int)(y + r) + 1)) return;
    gfx_disc(cv, x, y, r * 0.74f, c, 255);
    for (int i = 0; i < 8; i++) {
        const float a = (float)i * PI_F / 4.0f, foot = 0.30f, tip = 0.19f;   // half a tooth's width, radians
        const float q[8] = { x + cosf(a - foot) * r * 0.6f, y + sinf(a - foot) * r * 0.6f, x + cosf(a - tip) * r, y + sinf(a - tip) * r,
                             x + cosf(a + tip) * r, y + sinf(a + tip) * r, x + cosf(a + foot) * r * 0.6f, y + sinf(a + foot) * r * 0.6f };
        gfx_poly(cv, q, 4, c, 255);
    }
    gfx_disc(cv, x, y, r * 0.3f, under, 255);
}

void desk_gear(canvas_t *cv, float x, float y, float r, uint32_t c, uint32_t under) { gear(cv, x, y, r, c, under); }

uint32_t desk_glass(int state)
{
    const uint32_t glass = gfx_mix(C_PANEL, C_BG0, 128);
    return state == 2 ? gfx_mix(glass, C_PRIM, 90) : state ? gfx_mix(glass, C_PRIM, 40) : glass;
}

/* the desk's button: dark glass, its edge in halftones, its two cuts burning: top left and bottom right, or flip, top
 * right and bottom left (the way home, its cut in the screen's corner as the gear's under it). np: the edge's passes */
static void box(canvas_t *cv, float x, float y, float w, float h, int state, int np, int flip)
{
    const float k = L.k, c = fminf(6 * k, fminf(w, h) * 0.3f), arm = fminf(w, h) * 0.3f, m = flip ? 2 * x + w : 0;
    if (!gfx_touches(cv, (int)(y - 6 * k), (int)(y + h + 6 * k))) return;
    const uint32_t edge = state ? C_FOCUS : C_PRIM, hot = gfx_mix(edge, WHITE, 150);
    float P[12] = { x + c, y, x + w, y, x + w, y + h - c, x + w - c, y + h, x, y + h, x, y + c };
    float cut[2][8] = { { x, y + c + arm, x, y + c, x + c, y, x + c + arm, y },
                        { x + w, y + h - c - arm, x + w, y + h - c, x + w - c, y + h, x + w - c - arm, y + h } };
    if (flip) {                                        // the same, mirrored about its middle
        for (int i = 0; i < 12; i += 2) P[i] = m - P[i];
        for (int s = 0; s < 2; s++)
            for (int i = 0; i < 8; i += 2) cut[s][i] = m - cut[s][i];
    }
    gfx_poly(cv, P, 6, desk_glass(state), 235);
    if (FRAMES_PLAIN) {                                // SET's FRAMES PLAIN: a thin line round it, nothing burning, as up to 0.17
        for (int i = 0; i < 6; i++) {
            const int j = (i + 1) % 6;
            gfx_line(cv, P[2 * i], P[2 * i + 1], P[2 * j], P[2 * j + 1], 1.2f * k, edge, state ? 245 : 190);
        }
        return;
    }
    glow_edges(cv, P, 6, 1, 1.0f, edge, state ? 1.0f : 0.85f, FR + 4 - np, np);
    for (int s = 0; s < 2; s++) {                      // the two cuts burn, as the tiles' corners
        for (int e = 0; e < 3; e++) seg(cv, cut[s][2 * e], cut[s][2 * e + 1], cut[s][2 * e + 2], cut[s][2 * e + 3], 1.5f * k, hot, 255);
        const float gx = (cut[s][2] + cut[s][4]) / 2, gy = (cut[s][3] + cut[s][5]) / 2;
        if (gfx_touches(cv, (int)(gy - 7 * k), (int)(gy + 7 * k))) gfx_glow(cv, gx, gy, 6 * k, edge, state == 2 ? 170 : 110);
    }
}

void desk_box(canvas_t *cv, float x, float y, float w, float h, int state) { box(cv, x, y, w, h, state, 4, 0); }

// a key of the keyboard: forty of them on one page, so only the edge's two inner passes, the whole halo when pressed
void desk_key(canvas_t *cv, float x, float y, float w, float h, int state) { box(cv, x, y, w, h, state, state == 2 ? 4 : 2, 0); }

#if RADAR_ROUND
/* the round glass's bar, gone to the gaps over the dials since SKY stands at twelve: at half past ten the WiFi's bars over
 * how the servers are in a word, at half past one the gear, each the other's mirror. the clock is SKY's, in its dial */
static int rgear_hit(int x, int y)
{
    const float dx = (float)x - (L.cx + rgap_x()), dy = (float)y - rgap_y(), r = 13 * L.k;
    return dx * dx + dy * dy < r * r;
}

static void d_bar(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, wx = L.cx - rgap_x(), gx = L.cx + rgap_x(), y = rgap_y();
    if (!gfx_touches(cv, (int)(y - 16 * k), (int)(y + 16 * k))) return;
    wifi_bars(cv, wx - 6.4f * k, y - 11 * k, 10 * k, C_PRIM);
    text_at(cv, &FONT_SMALL, wx, y + 4 * k + (float)FONT_ASCENT(&FONT_SMALL), F.sum_short, F.sum_c, 255, 0);
    const int pressed = u->t_down && u->view == VIEW_DESK && !u->desk.card && rgear_hit(u->t_x0, u->t_y0);
    if (pressed) gfx_glow(cv, gx, y, 10 * k, C_PRIM, 150);
    gear(cv, gx, y, 6 * k, pressed ? C_FOCUS : C_PRIM, C_BG0);
}
#else
// the bar's room, from side to side, and where its gear's part starts: the bar's one control
static float bar_x0(void) { return roundf(3 * L.k); }
static float bar_x1(void) { return (float)GFX_W - roundf(3 * L.k); }
static float gear_sep_x(void) { return bar_x1() - 22 * L.k; }

/* the bar on the board: which version, which board, how long it runs, what it got and sent since power on. only its
 * words, on the desk's own sky: a frame round them weighed on everything under it. the readings' names in the
 * instrument colour, their values in the bar's amber. it stands still: the numbers change, nothing flashes (a chip
 * pressed on each byte broke the desk's calm). the gear lights while pressed */
static void d_bar(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, b = (float)L.bar - 1, x0 = bar_x0(), x1 = bar_x1(), sx = gear_sep_x();
    if (!gfx_touches(cv, 0, L.bar)) return;
    const uint32_t edge = C_PRIM;
    const int pressed = u->t_down && u->view == VIEW_DESK && !u->desk.card && u->t_y0 < L.bar + 4 && (float)u->t_x0 > sx - 2 * k;
    const float gx = (sx + x1) / 2 + k, gy = b / 2 + 0.5f;
    if (pressed) gfx_glow(cv, gx, gy, 10 * k, edge, 150);
    gear(cv, gx, gy, 6 * k, pressed ? C_FOCUS : edge, C_BG0);
    const font_t *f = GFX_H >= 320 ? &FONT_MEDIUM : &FONT_SMALL;
    const char *key[5] = { "", "", "UP ", "IN ", "OUT " };
    const char *val[5] = { ui_version ? ui_version : "?", L.board, F.up, F.in, F.out };
    const uint32_t name = edge, value = BRAND, line = gfx_mix(edge, C_PANEL, 140);
    const int ty = (L.bar - FONT_LINE_H(f)) / 2, slash = font_width(f, " / "), x_in = (int)(x0 + 5 * k);
    const float wx = sx - 18 * k;                      // the WiFi's bars
    const int cw = font_width(f, F.clock), clx = (int)(wx - 6 * k) - cw, right = clx - (int)(6 * k);
    int wid[5], first = 0, total = 0;
    for (int i = 0; i < 5; i++) { wid[i] = font_width(f, key[i]) + font_width(f, val[i]); total += wid[i] + (i ? slash : 0); }
    while (first < 2 && x_in + total > right) {        // what does not fit goes, the board first: the owl says OWLOS
        total -= wid[first == 0 ? 1 : 0] + slash;
        first++;
    }
    int x = x_in + (right - x_in - total > 0 ? (right - x_in - total) / 2 : 0), any = 0;   // in the middle of its room
    for (int i = 0; i < 5; i++) {
        if ((first >= 1 && i == 1) || (first >= 2 && i == 0)) continue;
        if (any++) x += font_text(cv, f, x, ty, " / ", line, 255);
        if (*key[i]) x += font_text(cv, f, x, ty, key[i], name, 255);
        x += font_text(cv, f, x, ty, val[i], value, 255);
    }
    font_text(cv, f, clx, ty, F.clock, name, 255);
    wifi_bars(cv, wx, 4 * k, b - 8 * k, name);
}
#endif

/* --- the cards: what a tap asks about --- */
#define CARD_ROWS 7
/* swatches: the board's five colours under the rows, a button each in its own light (the panels' HUE came here) */
typedef struct { const char *title; int n, swatches; char k[CARD_ROWS][16]; char v[CARD_ROWS][28]; uint32_t c[CARD_ROWS]; } card_t;

static void row(card_t *c, const char *key, uint32_t col, const char *fmt, ...)
{
    if (c->n >= CARD_ROWS) return;
    snprintf(c->k[c->n], sizeof c->k[0], "%s", key);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(c->v[c->n], sizeof c->v[0], fmt, ap);
    va_end(ap);
    c->c[c->n] = col;
    c->n++;
}

static void three(char *b, int sz, float deg) { snprintf(b, (size_t)sz, "%03d\xC2\xB0", ((int)lroundf(deg) % 360 + 360) % 360); }

static int card_of(const ui_t *u, card_t *c)
{
    char t[24];
    memset(c, 0, sizeof *c);
    switch (u->desk.card) {
    case DC_HUB:
        c->title = "THIS BOARD";
#if RADAR_DESK3D
        /* what the small desk's head does not say any more (ui_smalldesk.c), and the memory */
        row(c, "VERSION", C_PRIM, "%s", ui_version ? ui_version : "?");
        up_text(F.now, 1, t, sizeof t);
        row(c, "UP", C_PRIM, "%s", t);
        if (!F.bars) row(c, "WIFI", C_ALARM, "NONE");
        else if (u->net.rssi) row(c, "WIFI", C_PRIM, "%d OF 4, %d DBM", F.bars, u->net.rssi);
        else row(c, "WIFI", C_PRIM, "%d OF 4", F.bars);
        row(c, "CAME IN", C_PRIM, "%s", F.in);
        row(c, "WENT OUT", C_PRIM, "%s", F.out);
        if (u->net.ram_free) row(c, "MEMORY", C_PRIM, "%u KB FREE", (unsigned)(u->net.ram_free / 1024u));
#else
        row(c, "BOARD", C_PRIM, "%s", L.board);
        row(c, "VERSION", C_PRIM, "%s", ui_version ? ui_version : "?");
        up_text(F.now, 1, t, sizeof t);
        row(c, "UP", C_PRIM, "%s", t);
        if (F.bars) row(c, "WIFI", C_PRIM, "%d OF 4", F.bars);
        else row(c, "WIFI", C_ALARM, "NONE");
        if (u->net.rssi) row(c, "SIGNAL", C_PRIM, "%d DBM", u->net.rssi);
#endif
        src_text(u, S_SITE, t, sizeof t);
        row(c, "OUR SITE", st_colour(F.st[S_SITE]), "%s", t);
        c->swatches = 1;
        break;
    case DC_SUN:
        c->title = "THE SUN";
        three(t, sizeof t, F.sun_az);
        row(c, "BEARING", C_PRIM, "%s", t);
        row(c, "HEIGHT", F.sun_el > -1.0f ? C_PRIM : C_DIM, "%d\xC2\xB0", (int)lroundf(F.sun_el));
        break;
    case DC_MOON:
        c->title = "THE MOON";
        three(t, sizeof t, F.moon_az);
        row(c, "BEARING", C_PRIM, "%s", t);
        row(c, "HEIGHT", F.moon_el > 0 ? C_PRIM : C_DIM, "%d\xC2\xB0", (int)lroundf(F.moon_el));
        row(c, "LIT", C_PRIM, "%d%%", (int)lroundf((1.0f - cosf(F.moon_ph * 2.0f * PI_F)) * 50.0f));
        row(c, "GOING", C_PRIM, "%s", F.moon_ph < 0.5f ? "TO FULL" : "TO NEW");
        break;
    case DC_UP: {                                      // the gold: what it measures, and how far it has got
        static const char *const WHEN[4] = { "A MINUTE", "AN HOUR", "A DAY", "A WEEK" };
        static const char *const WHERE[4] = { "AT THE OWL", "HALF WAY OUT", "THE ELLIPSE", "ALL ROUND" };
        static const uint32_t S[4] = { 60u, 3600u, 86400u, 604800u };
        c->title = "TIME UP";
        up_text(F.now, 1, t, sizeof t);
        row(c, "UP", C_FOCUS, "%s", t);
        for (int i = 0; i < 4; i++) row(c, WHEN[i], F.now / 1000u >= S[i] ? BRAND : C_QUIET, "%s", WHERE[i]);
        break;
    }
    default:
        return 0;
    }
    return 1;
}

static card_t s_card;                                  // worked out with the frame: the strips of both cores read it
static int s_has_card;

static void card_frame(const ui_t *u)
{
    s_has_card = u->desk.card && card_of(u, &s_card);
}

#if RADAR_BIG
_Static_assert(CARD_ROWS == BIG_CARD_ROWS, "ui.h bigdesk_t keeps the owl's card's rows");

/* the owl's card's rows into the big desk's state, which its moving layer draws from (ui_bigdesk.c d_card) */
static void card_to_big(ui_t *u)
{
    u->big.card_n = 0;
    if (!s_has_card || u->desk.card != DC_HUB) {
        return;
    }
    for (int i = 0; i < s_card.n; i++) {
        snprintf(u->big.card_k[i], sizeof u->big.card_k[i], "%s", s_card.k[i]);
        snprintf(u->big.card_v[i], sizeof u->big.card_v[i], "%s", s_card.v[i]);
        u->big.card_c[i] = s_card.c[i];
    }
    u->big.card_n = (uint8_t)s_card.n;
}
#endif

/* where the card stands, its rows and its colours: the drawing and the touch take them from here. big enough to
 * read at arm's length and to hit with a thumb: the words in the tiles' names' size, the card most of the screen */
typedef struct { float x, y, w, h, lh, head, sw_y, sw_h, sw_w, sw_gap; } card_box_t;

static card_box_t card_box(const card_t *c)
{
    const float k = L.k, lh = (float)FONT_LINE_H(&FONT_MEDIUM) + 3 * k, head = (float)FONT_LINE_H(&FONT_MEDIUM) + 11 * k;
    const float sw_h = c->swatches ? 26 * k : 0, gap = 5 * k;
    const float h = head + lh * (float)c->n + (c->swatches ? 6 * k + sw_h : 0) + 9 * k;
    float w = fminf(GFX_W - 16 * k, 280 * k);
#if RADAR_ROUND
    const float rg = L.cx - 3 * k;                     // its corners on the round glass
    w = fminf(w, 2 * sqrtf(fmaxf(0.0f, rg * rg - h * h / 4)));
#endif
    const float y = (float)L.bar + ((float)(GFX_H - L.bar) - h) / 2;
    return (card_box_t){ (GFX_W - w) / 2, y, w, h, lh, head, y + head + lh * (float)c->n + 6 * k, sw_h, (w - 16 * k - (UI_THEMES - 1) * gap) / UI_THEMES, gap };
}

static int card_row_y(const card_box_t *b, int i) { return (int)(b->y + b->head + b->lh * (float)i); }

/* a value too long for the room its key leaves, on the round glass's narrower card: what comes after its first
 * middle dot goes (our site says its answer, a dot, how long it took: the answer stays), then a word at a time */
static void card_fit(const font_t *f, char *s, int room)
{
    while (font_width(f, s) > room) {
        char *cut = strstr(s, " \xC2\xB7 ");
        if (!cut) cut = strrchr(s, ' ');
        if (!cut) return;
        *cut = 0;
    }
}

// the drawing's frame on a card: its outline, and every corner burning brighter
static void card_outline(canvas_t *cv, float x, float y, float w, float h, float c, uint32_t col)
{
    const float arm = fminf(w, h) * 0.12f;
    const float P[12] = { x + c, y, x + w, y, x + w, y + h - c, x + w - c, y + h, x, y + h, x, y + c };
    glow_edges(cv, P, 6, 1, 1.0f, col, 1, FR, 4);
    const float C[4][8] = {
        { x, y + c + arm, x, y + c, x + c, y, x + c + arm, y },
        { x + w - arm, y, x + w, y, x + w, y + arm, x + w, y + arm },
        { x + w, y + h - c - arm, x + w, y + h - c, x + w - c, y + h, x + w - c - arm, y + h },
        { x + arm, y + h, x, y + h, x, y + h - arm, x, y + h - arm } };
    for (int i = 0; i < 4; i++) glow_edges(cv, C[i], 4, 0, 1.7f, gfx_mix(col, WHITE, 70), 1, FR, 4);
}

static void d_card(const ui_t *u, canvas_t *cv)
{
    if (!s_has_card) return;
    const card_t *c = &s_card;
    const card_box_t b = card_box(c);
    const float k = L.k, x = b.x, y = b.y, w = b.w;
    if (!gfx_touches(cv, (int)y - 6, (int)(y + b.h) + 6)) return;
    const float cut = 10 * k;
    const float G[12] = { x + cut, y, x + w, y, x + w, y + b.h - cut, x + w - cut, y + b.h, x, y + b.h, x, y + cut };
    gfx_poly(cv, G, 6, gfx_mix(C_PANEL, C_BG0, 96), 250);
    card_outline(cv, x, y, w, b.h, cut, C_PRIM);
    const font_t *f = &FONT_MEDIUM;
    font_text(cv, f, (int)(x + 12 * k), (int)(y + 5 * k), c->title, C_FOCUS, 255);
    seg(cv, x + 12 * k, y + b.head - 4 * k, x + w - 10 * k, y + b.head - 4 * k, 1.0f, C_PRIM, 90);
    for (int i = 0; i < c->n; i++) {
        const int ry = card_row_y(&b, i);
        char v[sizeof c->v[0]];
        snprintf(v, sizeof v, "%s", c->v[i]);
        card_fit(f, v, (int)(w - 22 * k - 8 * k) - font_width(f, c->k[i]));
        font_text(cv, f, (int)(x + 12 * k), ry, c->k[i], C_DIM, 255);
        font_text(cv, f, (int)(x + w - 10 * k) - font_width(f, v), ry, v, c->c[i], 255);
    }
    if (!c->swatches) return;
    for (int t = 0; t < UI_THEMES; t++) {              // the five colours, each a lamp in its own light; the board's framed white
        const theme_t *T = &UI_THEME[t];
        const float sx = x + 8 * k + (float)t * (b.sw_w + b.sw_gap), sy = b.sw_y, cx = sx + b.sw_w / 2, cy = sy + b.sw_h / 2;
        const int cur = t == u->theme, pressed = ui_pressing(u) && u->t_hit == HIT_DESK + H_THEME + t;
        chamfer(cv, sx, sy, b.sw_w, b.sw_h, 4 * k, pressed ? T->glass : T->panel, 255, cur ? T->focus : T->prim, cur ? 255 : 150, (cur ? 1.8f : 1.0f) * k);
        gfx_glow(cv, cx, cy, b.sw_h * 0.42f, T->prim, cur ? 200 : 130);
        gfx_disc(cv, cx, cy, b.sw_h * 0.2f, cur ? gfx_mix(T->prim, T->focus, 110) : T->prim, 255);
    }
}

// the colour under a tap on the card, its fifth of the card's width over the lamps' band; -1 off them (a tap
// anywhere else puts the card away)
static int card_swatch_at(int x, int y)
{
    if (!s_has_card || !s_card.swatches) return -1;
    const card_box_t b = card_box(&s_card);
    if ((float)x < b.x || (float)x >= b.x + b.w || (float)y < b.sw_y - 5 * L.k || (float)y >= b.y + b.h) return -1;
    const int t = (int)(((float)x - b.x) * UI_THEMES / b.w);
    return t < 0 ? 0 : t >= UI_THEMES ? UI_THEMES - 1 : t;
}

void desk_draw(ui_t *u, canvas_t *cv)
{
#if RADAR_BIG
    bigdesk_draw(u, cv);
    return;
#endif
#if RADAR_DESK3D
    smalldesk_draw(u, cv);
    d_card(u, cv);
    return;
#endif
    if (!L.ready) return;
    // the 10 s log's layers on the desk: "disc" the sky and the gold, "compass" the lines, "planes" the tiles,
    // "panel" the owl, "the rest" the bar and what lies over it. no memory for the picture: the tiles and the bar
    d_sky(cv);
    if (P) {
        d_fine(cv);
        d_golden(cv);
        d_gold_spark(cv, 0);
    }
    ui_lap(u, cv, 1);
    if (P) d_lines(u, cv);
    ui_lap(u, cv, 2);
    d_tiles(u, cv);
    if (P) d_gold_spark(cv, 1);
    ui_lap(u, cv, 3);
    if (P) d_hub(u, cv);
    ui_lap(u, cv, 4);
    d_bar(u, cv);
    d_card(u, cv);
}

/* --- the way home: a button top right on an app's screen, where a window's close is, the same on every one, drawn
 * as the window's other buttons are (the drawer's tab, the panel's): on the light map the paper's --- */
static int tab_shown(const ui_t *u) { return u->view == VIEW_MAIN || u->view == VIEW_SKY || u->view == VIEW_AIR; }

void desk_tab(ui_t *u, canvas_t *cv)
{
    if (RADAR_EPAPER || RADAR_ROUND || !L.ready || !tab_shown(u) || desk_covering(u)) return;   // paper: MENU and EXIT say DESK; round: its row
    const int x = DESK_HOME_X, y = DESK_HOME_Y, w = DESK_HOME_W, h = DESK_HOME_H;
    if (!gfx_touches(cv, y - 1, y + h + 3)) return;
    const int pressed = u->t_down && desk_tab_hit(u, u->t_x0, u->t_y0);
    const int paper = u->view == VIEW_MAIN && u->cfg.look == LOOK_CLASSIC;
    uint32_t c, fill;
    int dy = 0;
    if (!pressed && alarm_colours(u, paper, &fill, &c)) {   // SET's ON SCREEN: the other boards light the look's button
        alarm_face(cv, x, y, w, h, "", paper, fill, c);
    } else if (paper) {
        map_button(cv, x, y, w, h, NULL, pressed ? 2 : 0);
        c = pressed ? CL_BLUE : CL_INK;
        dy = pressed;                                  // the house sinks with the button
    } else {
        box(cv, (float)x, (float)y, (float)w, (float)h, pressed ? 2 : 0, 4, 1);   // its cut in the screen's corner
        c = pressed ? C_FOCUS : C_PRIM;
    }
    desk_house(cv, x + w / 2.0f, y + h / 2.0f + L.k + (float)dy, 6 * L.k, c);
}

void desk_close(ui_t *u, canvas_t *cv)
{
    if (RADAR_EPAPER || !L.ready || !close_shown(u)) return;
    const int x = CLOSE_X, y = DESK_HOME_Y, w = DESK_HOME_W, h = CLOSE_H;
    if (!gfx_touches(cv, y - 1, y + h + 3)) return;
    const int pressed = ui_pressing(u) && u->t_hit == HIT_DOTS;
    uint32_t c;
    int dy = 0;
    if (u->cfg.look == LOOK_CLASSIC) {                 // over the light map: paper, as the way home there
        map_button(cv, x, y, w, h, NULL, pressed ? 2 : 0);
        c = pressed ? CL_BLUE : CL_INK;
        dy = pressed;                                  // the cross sinks with the button
    } else {
        box(cv, (float)x, (float)y, (float)w, (float)h, pressed ? 2 : 0, 4, 0);
        c = pressed ? C_FOCUS : C_PRIM;
    }
    const float cx = x + w / 2.0f, cy = y + h / 2.0f + (float)dy, r = fminf(4.5f * L.k, h * 0.28f);
    seg(cv, cx - r, cy - r, cx + r, cy + r, 1.2f * L.k, c, 255);
    seg(cv, cx - r, cy + r, cx + r, cy - r, 1.2f * L.k, c, 255);
}

// the way home's sign: a house, r its half width
void desk_house(canvas_t *cv, float cx, float cy, float r, uint32_t c)
{
    const float k = r / 6;
    seg(cv, cx - r, cy, cx, cy - r * 0.9f, 1.2f * k, c, 255);
    seg(cv, cx, cy - r * 0.9f, cx + r, cy, 1.2f * k, c, 255);
    seg(cv, cx - r * 0.7f, cy - r * 0.2f, cx - r * 0.7f, cy + r * 0.7f, 1.2f * k, c, 255);
    seg(cv, cx - r * 0.7f, cy + r * 0.7f, cx + r * 0.7f, cy + r * 0.7f, 1.2f * k, c, 255);
    seg(cv, cx + r * 0.7f, cy + r * 0.7f, cx + r * 0.7f, cy - r * 0.2f, 1.2f * k, c, 255);
}

/* the map's own two buttons, beside the way home and like it, on the map only; with the panel out beside that, at the
 * map's corner. the first, a disc half lit, its two looks: dark (MAP) and light (CLASSIC). the second, left of it, what
 * stands on it: the planes with the ships faint under them, or the ships with the planes under. it shows what a tap
 * brings, a ship while the planes are up. the board keeps both, and the desk's MAP opens it as it was left */
static int map_shown(const ui_t *u)
{
    return !RADAR_ROUND && L.ready && u->view == VIEW_MAIN && (u->cfg.look == LOOK_MAP || u->cfg.look == LOOK_CLASSIC) && !desk_covering(u);
}
static int map_btn_x(const ui_t *u, int k)
{
    return (panel_shown(u) ? view_right(u) : DESK_HOME_ZX) - (k + 1) * (4 + DESK_HOME_W);
}
int desk_map_left(const ui_t *u) { return map_btn_x(u, 1); }

// button k's face, glass or on the light map paper, as the way home. its sign's colour; *dy: it sinks with the button
static uint32_t map_btn(ui_t *u, canvas_t *cv, int k, int hit, int *dy)
{
    const int x = map_btn_x(u, k), pressed = ui_pressing(u) && u->t_hit == hit;
    if (u->cfg.look == LOOK_CLASSIC) {
        map_button(cv, x, DESK_HOME_Y, DESK_HOME_W, DESK_HOME_H, NULL, pressed ? 2 : 0);
        *dy = pressed;
        return pressed ? CL_BLUE : CL_INK;
    }
    box(cv, (float)x, (float)DESK_HOME_Y, (float)DESK_HOME_W, (float)DESK_HOME_H, pressed ? 2 : 0, 4, 1);
    *dy = 0;
    return pressed ? C_FOCUS : C_PRIM;
}

void desk_map_buttons(ui_t *u, canvas_t *cv)
{
    if (!map_shown(u) || !gfx_touches(cv, DESK_HOME_Y - 1, DESK_HOME_Y + DESK_HOME_H + 3)) return;
    const float r = 6 * L.k;
    int dy;
    uint32_t c = map_btn(u, cv, 0, HIT_MAP_STYLE, &dy);
    float cx = map_btn_x(u, 0) + DESK_HOME_W / 2.0f, cy = DESK_HOME_Y + DESK_HOME_H / 2.0f + dy;
    gfx_ring(cv, cx, cy, r, 1.2f * L.k, c, 255);
    for (int i = (int)floorf(cx - r); i < (int)floorf(cx); i++) {   // its left half filled
        const float dx = (float)i + 0.5f - cx, hh = sqrtf(fmaxf(0.0f, r * r - dx * dx));
        gfx_fill(cv, i, (int)lroundf(cy - hh), 1, (int)lroundf(2.0f * hh), c, 255);
    }
    c = map_btn(u, cv, 1, HIT_MAP_SHIPS, &dy);
    cx = map_btn_x(u, 1) + DESK_HOME_W / 2.0f;
    cy = DESK_HOME_Y + DESK_HOME_H / 2.0f + dy;
    if (u->sea_on) {                                   // the planes back: the scope's own
        silhouette(cv, KIND_JET, cx, cy, 45.0f, 1.15f * L.k, c, 255);
        return;
    }
    // a ship from the side: its hull, the bow right, its bridge and funnel aft
    gfx_tri(cv, cx - 1.2f * r, cy + 0.15f * r, cx + 1.4f * r, cy + 0.15f * r, cx + 0.85f * r, cy + 0.9f * r, c, 255);
    gfx_tri(cv, cx - 1.2f * r, cy + 0.15f * r, cx + 0.85f * r, cy + 0.9f * r, cx - 0.95f * r, cy + 0.9f * r, c, 255);
    const int bx = (int)lroundf(cx - 0.9f * r), by = (int)lroundf(cy - 0.5f * r), deck = (int)lroundf(cy + 0.15f * r);
    gfx_fill(cv, bx, by, (int)lroundf(1.1f * r), deck - by, c, 255);
    gfx_fill(cv, bx + (int)lroundf(0.25f * r), (int)lroundf(cy - r), (int)lroundf(0.4f * r), by - (int)lroundf(cy - r), c, 255);
}

int desk_map_hit(const ui_t *u, int x, int y)
{
    if (!map_shown(u) || y >= DESK_HOME_Y + DESK_HOME_H + 8) return HIT_NONE;
    const int x0 = map_btn_x(u, 0), x1 = map_btn_x(u, 1);
    if (x >= x0 - 2 && x < x0 + DESK_HOME_W + 4) return HIT_MAP_STYLE;   // the gap between them halved
    return x >= x1 - 6 && x < x0 - 2 ? HIT_MAP_SHIPS : HIT_NONE;
}

void desk_map_ships(ui_t *u, ui_cmd_t *cmd)
{
    u->sea_on = u->map_ships = !u->sea_on;
    u->sel = 0;                                        // the one picked goes with what it was one of
    u->sea_sel = 0;
    cmd->refetch = 1;                                  // asked for at once
    toast(u, u->sea_on ? "SHIPS" : "PLANES");
}

void desk_map_style(ui_t *u, ui_cmd_t *cmd)
{
    u->cfg.look = u->cfg.look == LOOK_CLASSIC ? LOOK_MAP : LOOK_CLASSIC;
    u->map_light = u->cfg.look == LOOK_CLASSIC;
    cmd->cfg = 1;                                      // kept as any look is: the same map, its colours another
    toast(u, LOOK_NAME[u->cfg.look]);                 // its name as the tile and the site say it
}

int desk_tab_hit(const ui_t *u, int x, int y)
{
    return !RADAR_ROUND && tab_shown(u) && x >= DESK_HOME_ZX && y < DESK_HOME_ZY;   // the corner, not the button alone
}

int desk_covering(const ui_t *u)
{
    return u->desk.trans_at && u->desk.trans_app >= 0 && u->view != VIEW_DESK;
}

void desk_home(ui_t *u)
{
    u->view = VIEW_DESK;
    u->sel = 0;
    u->sea_on = 0;                                     // the firmware stops asking for the ships every 30 s
    u->sea_sel = 0;
    u->dome_sel = 0;
#if RADAR_ROUND
    u->dome_card = 0;
#endif
    u->air_sel = 0;
    u->air_find = 0;
    u->menu_until = 0;
    u->desk.ret = 0;
    u->desk.card = 0;
    u->desk.trans_at = u->now ? u->now : 1u;
    u->desk.trans_app = -1;
}

void desk_open(ui_t *u, ui_cmd_t *cmd, int i)
{
    u->desk.card = DC_NONE;
    u->desk.ret = 0;                                   // an app asked for by name (its tile, the site, a command): there, not where SET came from
    if (i == A_RADAR) ui_open_look(u, cmd, LOOK_RADAR);
    else if (i == A_WEATHER) ui_open_look(u, cmd, LOOK_WEATHER);
    else if (i == A_MAP && RADAR_EPAPER) ui_open_look(u, cmd, LOOK_CLASSIC);   // paper: its printed map, the planes on it
    else if (i == A_MAP) {                             // dark or light, the planes or the ships, as left
        ui_open_look(u, cmd, u->map_light ? LOOK_CLASSIC : LOOK_MAP);
        u->sea_on = u->map_ships;
        if (u->sea_on) cmd->refetch = 1;
    }
    else if (i == A_SKY) {
        u->view = VIEW_SKY;
        u->dome_sel = 0;
#if RADAR_ROUND
        u->dome_card = 0;                              // the round glass's SKY opens on the sky alone
#endif
    }
#if DESK_SQUARE
    else if (i == A_SHIPS) ui_open_sea(u, cmd);
    else { u->view = VIEW_AIR; u->air_sel = 0; u->air_find = u->air_ch = 0; u->air_scroll = 0; }   // WIFI SCAN
#endif
}

/* --- the app on the screen, said to the site and taken from it (ui.h ui_app_now) --- */
_Static_assert(UI_APPS == NAPPS, "ui.h UI_APPS is the desk's NAPPS");
static const char *const APP_WORD[NAPPS] = { "RADAR", "SKY", "WEATHER", "SHIPS", "SCAN", "MAP" };   /* A_*'s order */

static int look_app(const ui_t *u);

int ui_app_now(const ui_t *u)
{
    if (u->view == VIEW_DESK) return -1;
    if (u->view == VIEW_SKY) return A_SKY;
#if DESK_SQUARE
    if (u->view == VIEW_AIR) return A_SCAN;
#endif
    if (u->view != VIEW_MAIN) return NAPPS;            // the list, SET, the crosses, the WiFi pages: the app stays
    return look_app(u);
}

/* the app the radar's screen is, by its look: the list over it too */
static int look_app(const ui_t *u)
{
    if (u->cfg.look == LOOK_WEATHER) return A_WEATHER;
    if (u->cfg.look == LOOK_MAP || u->cfg.look == LOOK_CLASSIC) return A_MAP;
#if DESK_SQUARE
    if (u->sea_on) return A_SHIPS;                     // the radar's scope with the ships on it (ui_open_sea)
#endif
    return A_RADAR;
}

const char *ui_app_word(int app) { return app < 0 ? "DESK" : app < NAPPS ? APP_WORD[app] : ""; }

int ui_app_of(const char *word, int len)
{
    if (len == 4 && !memcmp(word, "DESK", 4)) return -1;
    for (int i = 0; i < NAPPS; i++) {
        if ((int)strlen(APP_WORD[i]) == len && !memcmp(word, APP_WORD[i], (size_t)len)) return i;
    }
    return NAPPS;
}

void ui_app_go(ui_t *u, ui_cmd_t *cmd, int app)
{
    if (app == ui_app_now(u)) return;                  // the twin follows the board and the board the twin: no echo
    if (app < 0) desk_home(u);
    else if (app < NAPPS && app_on(app)) desk_open(u, cmd, app);
}

int ui_start_now(const ui_t *u)
{
    if (desk_covering(u)) return -1;                   // an app opening: it is not there yet
    const int app = u->view == VIEW_LIST ? look_app(u) : ui_app_now(u);   // the LIST page: the app it is over
    if (app < 0) return 0;
    if (app >= NAPPS) return -1;
    // its panel as the person left it: the drawer's, not one a picked plane brought
    const int panel = (u->view == VIEW_MAIN || u->view == VIEW_LIST) && (square_look(u) ? u->panel_open : !u->bare);
    return (1 + app) | (panel ? START_PANEL : 0);
}

void ui_start_at(ui_t *u, ui_cmd_t *cmd, int start)
{
    const int app = (start & ~START_PANEL) - 1;
    if (u->view != VIEW_DESK || app < 0 || app >= NAPPS || !app_on(app)) return;   // the crosses first, or the desk
    if (u->cfg.lat == FIRST_LAT && u->cfg.lon == FIRST_LON) return;   // no home of its own yet: the desk asks for one
    desk_open(u, cmd, app);                            // as its tile opens it: the drawer shut
    if (!(start & START_PANEL) || u->view != VIEW_MAIN || RADAR_ROUND) return;
    if (square_look(u)) {
        u->panel_open = 1;
    } else if (u->bare) {
        u->bare = 0;
        cmd->bare = 1;                                 // kept, as a tap on its tab keeps it
    }
}

/* --- touch --- */
int desk_hit(const ui_t *u, int x, int y)
{
    if (!L.ready || (u->desk.trans_at && (int32_t)(u->now - u->desk.trans_at) < (int32_t)DEAF_MS)) return HIT_NONE;
#if RADAR_BIG
    return bigdesk_hit(u, x, y);
#endif
#if RADAR_DESK3D
    if (!u->desk.card || u->desk.card == SMALL_CARD_ALL) return smalldesk_hit(u, x, y);
#endif
    if (u->desk.card) {                                // a colour on the owl's card; any other tap puts the card away
        const int t = card_swatch_at(x, y);
        return t >= 0 ? HIT_DESK + H_THEME + t : HIT_DESK + H_CARD;
    }
    const float k = L.k, fx = (float)x, fy = (float)y;
#if RADAR_ROUND
    if (rgear_hit(x, y)) return HIT_DESK + H_GEAR;
#else
    if (fy < L.bar + 4 && fx > gear_sep_x() - 2 * k) return HIT_DESK + H_GEAR;
#endif
    for (int i = 0; i < NAPPS; i++) if (in_tile(fx, fy, i, 2 * k)) return HIT_DESK + H_APP + i;
    if (F.sky) {                                       // the sun and the moon on the owl's compass, up or not
        float sx, sy;
        onring(F.sun_az, &sx, &sy);
        if ((fx - sx) * (fx - sx) + (fy - sy) * (fy - sy) < 64 * k * k) return HIT_DESK + H_SUN;
        onring(F.moon_az, &sx, &sy);
        if ((fx - sx) * (fx - sx) + (fy - sy) * (fy - sy) < 64 * k * k) return HIT_DESK + H_MOON;
    }
    if ((fx - L.cx) * (fx - L.cx) + (fy - L.cy) * (fy - L.cy) < (L.Ra + 4 * k) * (L.Ra + 4 * k)) return HIT_DESK + H_HUB;
#if UI_WIFI_PAGE && !RADAR_ROUND                    /* the round boards take their home from the site */
    if (F.home_hint && fx > s_text.x0 && fx < s_text.x1 && fy > name_base() + k && fy < s_text.y1 + 4 * k) return HIT_DESK + H_HOME;   // SET YOUR HOME
#endif
    if (fx > s_text.x0 && fx < s_text.x1 && fy > s_text.y0 - 4 * k && fy < s_text.y1 + 4 * k) return HIT_DESK + H_HUB;   // its name
    for (int i = 0; P && i <= NSP; i++) {              // the gold: what it measures
        const pt_t *a = &P->sp[i], *b = &P->el[i];
        if ((fx - a->x) * (fx - a->x) + (fy - a->y) * (fy - a->y) < 49 * k * k) return HIT_DESK + H_GOLD;
        if (fy > L.bar && (fx - b->x) * (fx - b->x) + (fy - b->y) * (fy - b->y) < 49 * k * k) return HIT_DESK + H_GOLD;
    }
    return HIT_NONE;
}

void desk_act(ui_t *u, int hit, ui_cmd_t *cmd)
{
#if RADAR_BIG
    if (bigdesk_act(u, hit, cmd)) return;
#endif
#if RADAR_DESK3D
    if (smalldesk_act(u, hit, cmd)) return;
#endif
    const int h = hit - HIT_DESK;
    if (h == H_CARD) { u->desk.card = DC_NONE; return; }
    if (h >= H_THEME && h < H_THEME + UI_THEMES) {     // one of the five colours, at once; the card stays and frames it
        u->cfg.theme = (uint8_t)(h - H_THEME);
        ui_set_theme(u, u->cfg.theme);
        cmd->cfg = 1;
        return;
    }
    if (h >= H_APP && h < H_APP + NAPPS) {             // its app: at once if a frame showed the tile pressed, else after one that does
        const int i = h - H_APP;
        desk_open(u, cmd, i);
        u->desk.trans_at = F.press == 1 + i ? 0 : u->now ? u->now : 1u;
        u->desk.trans_app = (int8_t)i;
        return;
    }
    if (h == H_GEAR) {                                 // SET, and its BACK comes back here
        u->view = VIEW_SETUP;
        u->setup_scroll = 0;
        u->desk.ret = 2;
        return;
    }
    if (h == H_HOME) {                                 // the home's keyboard; FIND or CANCEL show SET's DATA, its BACK comes here
        setup_open_home(u);
        u->desk.ret = 2;
        return;
    }
    if (h == H_HUB) { u->desk.card = DC_HUB; return; }
    if (h == H_SUN) { u->desk.card = DC_SUN; return; }
    if (h == H_MOON) { u->desk.card = DC_MOON; return; }
    if (h == H_GOLD) { u->desk.card = DC_UP; return; }
}

#if RADAR_DESK3D
/* --- what the small boards' desk (ui_smalldesk.c) borrows of this file --- */
const char *desk_app_name(int app) { return app >= 0 && app < NAPPS ? APP[app].name : ""; }
void desk_app_pic(const ui_t *u, canvas_t *cv, int app, float cx, float cy, float s, int a) { pic(u, cv, app, cx, cy, s, a); }
void desk_word(canvas_t *cv, const font_t *f, float x, float base, const char *s, uint32_t c, int a, int align) { text_at(cv, f, x, base, s, c, a, align); }
void desk_edges(canvas_t *cv, const float *p, int n, float w, uint32_t c, float a) { glow_edges(cv, p, n, 1, w, c, a, FR, 4); }
void desk_ring(canvas_t *cv, float x, float y, float r, float w, uint32_t c, float a) { glow_ring(cv, x, y, r, w, c, a, FR, 4); }
void desk_bars(canvas_t *cv, float x, float y, float h, uint32_t c) { wifi_bars(cv, x, y, h, c); }
void desk_sign(canvas_t *cv, float x, float y, float r, uint32_t c, int a) { warning(cv, x, y, r, c, a); }
#endif

#if RADAR_EPAPER
#include "paper.h"

/* --- the desk printed: the 4.2" e-paper's own (ui_paper.c prints it, the keys' strip beside it) ---
 * the colour desk thought again for paper, on its own layout (layout(), the strip's room taken off). the first two
 * prints taught it ("ragged slanted lines in steps, rough black and white icons, ragged letters, a ground with no
 * meaning: halftone with two inks, and we have four"):
 *  - the ground is the owl's light: white round the owl, falling off to the golden ellipse, its edge, and darker
 *    past it to the corners. a tone between two of the panel's four greys is a fine pattern of those two
 *    (paper_tone), never black dots on white: smooth, as the glass blurs it
 *  - no slanted edges: the tiles are ruled, their cuts at 45 degrees, every pixel placed (pd_frame). what is round
 *    or curved, the ellipse, the spiral, the lines, the rings, the letters printed whole, has its edges in the greys
 *  - the pictures in the four greys: the colour desk's drawings' light dithered between the two greys either side
 *  - what changes is black and white on white (the partial refresh knows no grey, epd.c): the tile the dial is on,
 *    its frame thick; what came; the planes; the clock and the counts; the owl's eyes; the gold the time up has
 *    lived; the sun and the moon. their edges crisp
 *  - the owl stays as the second print had it: a halftone ball in black and white, lit from the upper left
 * the dial goes from tile to tile down the left and then down the right; a press opens the one it is on */
#define PD_PS     34.0f                                /* a tile's picture, its square, on the outer side */
#define PD_BAND   2.0f                                 /* the bezel's grey band between its two black rules */

static const uint8_t PD_ORDER[NAPPS] = { A_RADAR, A_MAP, A_SCAN, A_WEATHER, A_SKY, A_SHIPS };

int desk_paper_step(const ui_t *u, int d)
{
    int k = 0;
    for (int j = 0; j < NAPPS; j++) if (PD_ORDER[j] == u->desk.focus) k = j;
    return PD_ORDER[(k + NAPPS + d % NAPPS) % NAPPS];
}

const char *desk_app_name(int app) { return app >= 0 && app < NAPPS ? APP[app].name : ""; }

/* the owl's screen: dots growing round two centres in each 4 x 4, (0, 0) and (2, 2), so a 45 degree screen as the
 * newspapers'. a pixel is ink where its number is under the tone times 16 */
static const uint8_t PD_T[4][4] = { { 0, 2, 8, 10 }, { 4, 6, 12, 14 }, { 9, 11, 1, 3 }, { 13, 15, 5, 7 } };

static inline int pd_inked(int x, int y, float g) { return (float)PD_T[y & 3][x & 3] + 0.5f < g * 16.0f; }

/* the owl's glass: a ball in that screen, g_lit where the light (lx, ly) falls on it, darker away from it to g_far */
static void pd_ball(canvas_t *cv, float cx, float cy, float r, float g_lit, float g_far, float lx, float ly)
{
    for (int py = (int)floorf(cy - r); py <= (int)ceilf(cy + r); py++) {
        uint32_t *row = gfx_row(cv, py);
        if (!row) continue;
        for (int px = (int)floorf(cx - r); px <= (int)ceilf(cx + r); px++) {
            const float dx = (float)px + 0.5f - cx, dy = (float)py + 0.5f - cy;
            if (dx * dx + dy * dy > r * r || px < 0 || px >= (int)DESK_W) continue;
            const float ex = (float)px + 0.5f - lx, ey = (float)py + 0.5f - ly, t = fminf(1.0f, sqrtf(ex * ex + ey * ey) / (r * 1.55f));
            row[px] = pd_inked(px, py, g_lit + (g_far - g_lit) * t) ? P_BLACK : P_WHITE;
        }
    }
}

// a line through n points in ink, closed or not, only where it is near this strip
static void pd_poly(canvas_t *cv, const float *p, int n, int closed, float w, uint32_t ink)
{
    for (int i = 0; i + 1 < n + closed; i++) {
        const int j = (i + 1) % n;
        const float lo = fminf(p[2 * i + 1], p[2 * j + 1]), hi = fmaxf(p[2 * i + 1], p[2 * j + 1]);
        if (!gfx_touches(cv, (int)(lo - w - 2), (int)(hi + w + 2))) continue;
        paper_line(cv, p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1], w, ink);
    }
}

// the spiral or the ellipse from piece `from` to piece `to`, both fractions
static void pd_span(canvas_t *cv, const pt_t *p, float from, float to, float w, uint32_t ink)
{
    for (int i = (int)from; (float)i < to && i < NSP; i++) {
        const pt_t a = (float)i < from ? line_end(p, from) : p[i], b = (float)(i + 1) > to ? line_end(p, to) : p[i + 1];
        if (!gfx_touches(cv, (int)(fminf(a.y, b.y) - w - 2), (int)(fmaxf(a.y, b.y) + w + 2))) continue;
        paper_line(cv, a.x, a.y, b.x, b.y, w, ink);
    }
}

// a tile's golden line, whole or in dashes dash pixels long
static void pd_gline(canvas_t *cv, int i, float w, uint32_t ink, float dash)
{
    const pt_t *p = P->ln[i];
    for (int j = 0; j < NGL; j++) {
        if (!gfx_touches(cv, (int)(fminf(p[j].y, p[j + 1].y) - w - 2), (int)(fmaxf(p[j].y, p[j + 1].y) + w + 2))) continue;
        if (dash > 0 && fmodf((P->lc[i][j] + P->lc[i][j + 1]) / 2, 2 * dash) > dash) continue;
        paper_line(cv, p[j].x, p[j].y, p[j + 1].x, p[j + 1].y, w, ink);
    }
}

/* the moon in its phase, lit white and dark black in a black rim: seen 0 new, 0.5 full, growing lit on the right
 * (moon_side turns it south of the equator). a pixel at a time: it is a few dozen */
static void pd_moon(canvas_t *cv, float cx, float cy, float r, float seen)
{
    const float c = cosf(seen * 2.0f * PI_F);
    const int grow = seen < 0.5f;
    for (int y = (int)floorf(cy - r); y <= (int)ceilf(cy + r); y++) {
        if (!gfx_touches(cv, y, y)) continue;
        for (int x = (int)floorf(cx - r); x <= (int)ceilf(cx + r); x++) {
            const float dx = ((float)x + 0.5f - cx) / r, dy = ((float)y + 0.5f - cy) / r, q = 1.0f - dy * dy;
            if (dx * dx + dy * dy > 1.0f) continue;
            const float edge = c * sqrtf(fmaxf(0.0f, q));
            const int lit = grow ? dx > edge : dx < -edge;
            gfx_fill(cv, x, y, 1, 1, lit ? P_WHITE : P_BLACK, 255);
        }
    }
    paper_ring(cv, cx, cy, r, 1.2f, P_BLACK);
}

// the sun: a ring and its rays while it is up, the ring alone under the horizon
static void pd_sun(canvas_t *cv, float cx, float cy, float r, int up)
{
    paper_disc(cv, cx, cy, r * 1.9f, P_WHITE);
    paper_ring(cv, cx, cy, r, up ? 1.4f : 1.0f, P_BLACK);
    for (int i = 0; up && i < 8; i++) {
        const float a = (float)i * 45.0f * D2R;
        paper_line(cv, cx + sinf(a) * r * 1.35f, cy - cosf(a) * r * 1.35f, cx + sinf(a) * r * 1.8f, cy - cosf(a) * r * 1.8f, 1.2f, P_BLACK);
    }
}

/* one of the pictures cut from the colour desk's drawing, its light as ink in the four greys: each pixel the light of
 * the drawing's pixels it covers, between their mean and their brightest so a fine strand is not lost, dithered
 * between the two greys either side (paper_tone). z pixels square at (cx, cy).
 * land: the map's web of roads is finer than paper, a speckle; it prints as the land it covers instead, its tone how
 * thick the web is about each pixel, its busiest strands dark grey */
static void pd_icon(canvas_t *cv, const uint8_t *m, float cx, float cy, float z, int land)
{
    const int n = (int)lroundf(z), x0 = (int)lroundf(cx - (float)n / 2), y0 = (int)lroundf(cy - (float)n / 2);
    const float q = (float)DESK_ICON_N / (float)n;    // the drawing's pixels a pixel here, across
    for (int y = y0; y < y0 + n; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        const int ya = (int)((float)(y - y0) * q), yb = (int)fminf((float)DESK_ICON_N - 1, ceilf((float)(y - y0 + 1) * q) - 1);
        for (int x = x0; x < x0 + n; x++) {
            if (x < 0 || x >= (int)DESK_W) continue;
            const int xa = (int)((float)(x - x0) * q), xb = (int)fminf((float)DESK_ICON_N - 1, ceilf((float)(x - x0 + 1) * q) - 1);
            int sum = 0, cnt = 0, top = 0;
            if (land) {                                // the web about this pixel, three of the drawing's pixels round it
                for (int sy = ya - 3; sy <= yb + 3; sy++)
                    for (int sx = xa - 3; sx <= xb + 3; sx++) {
                        if (sx < 0 || sy < 0 || sx >= DESK_ICON_N || sy >= DESK_ICON_N) continue;
                        const int v = m[sy * DESK_ICON_N + sx] & 127;
                        sum += v;
                        cnt++;
                        if (sy >= ya && sy <= yb && sx >= xa && sx <= xb && v > top) top = v;
                    }
                const float mean = cnt ? (float)sum / (float)cnt : 0.0f, g = 1.0f - fminf(0.42f, mean / 30.0f);
                if (top >= 80) row[x] = P_DARK;
                else if (g < 0.97f) row[x] = paper_tone(g, x, y);
                continue;
            }
            for (int sy = ya; sy <= yb; sy++)
                for (int sx = xa; sx <= xb; sx++) {
                    const int v = m[sy * DESK_ICON_N + sx] & 127;
                    sum += v;
                    cnt++;
                    if (v > top) top = v;
                }
            const float v = cnt ? (0.55f * (float)sum / (float)cnt + 0.45f * (float)top) / 127.0f : 0.0f;
            const float g = 1.0f - fminf(1.0f, 1.25f * powf(v, 0.8f));
            if (g < 0.97f) row[x] = paper_tone(g, x, y);
        }
    }
}

/* the tiles' pictures, what stands still of them: the colour desk's, in the four greys */
static void pd_pic(canvas_t *cv, int app, float cx, float cy, float s)
{
    if (!gfx_touches(cv, (int)(cy - s * 0.6f), (int)(cy + s * 0.6f))) return;
    if (app == A_RADAR) {                              // the scope: the beam's light fading behind it, its rings
        const float R = s / 2, bd = -55.0f, trail = 100.0f;
        for (int py = (int)floorf(cy - R); py <= (int)ceilf(cy + R); py++) {
            uint32_t *row = gfx_row(cv, py);
            if (!row) continue;
            for (int px = (int)floorf(cx - R); px <= (int)ceilf(cx + R); px++) {
                const float dx = (float)px + 0.5f - cx, dy = (float)py + 0.5f - cy;
                if (dx * dx + dy * dy > R * R || px < 0 || px >= (int)DESK_W) continue;
                const float behind = fmodf(bd - atan2f(dy, dx) / D2R + 720.0f, 360.0f);
                if (behind < trail) row[px] = paper_tone(0.4f + 0.6f * behind / trail, px, py);
            }
        }
        paper_ring(cv, cx, cy, R * 0.34f, 1.0f, P_DARK);
        paper_ring(cv, cx, cy, R * 0.67f, 1.0f, P_DARK);
        paper_ring(cv, cx, cy, R, 1.6f, P_BLACK);
        float bx, by;
        polar(cx, cy, bd, R, &bx, &by);
        paper_line(cv, cx, cy, bx, by, 1.6f, P_BLACK);
        paper_disc(cv, cx, cy, 1.6f, P_BLACK);
    } else if (app == A_WEATHER) {                     // the weather's own picture of now (ui_weather.c)
        weather_paper_pic(cv, F.has_wx ? F.wx_kind : WX_PARTLY, F.wx_night, cx, cy, s);
    } else if (app == A_SKY) {                         // the night's dome, the drawing's constellation on it
        const float R = s / 2, q = R * 0.82f;
        paper_disc(cv, cx, cy, R, P_DARK);
        paper_ring(cv, cx, cy, R, 1.4f, P_BLACK);
        for (int i = 0; i < 15; i++)
            paper_line(cv, cx + SKY_STAR[SKY_LINE[i][0]][0] * q, cy + SKY_STAR[SKY_LINE[i][0]][1] * q,
                       cx + SKY_STAR[SKY_LINE[i][1]][0] * q, cy + SKY_STAR[SKY_LINE[i][1]][1] * q, 1.0f, P_LIGHT);
        for (int i = 0; i < 11; i++) {
            const float sx = cx + SKY_STAR[i][0] * q, sy = cy + SKY_STAR[i][1] * q;
            if (SKY_STAR[i][2] > 0) {                  // the bright ones: a cross of light
                paper_line(cv, sx - 3.2f, sy, sx + 3.2f, sy, 1.0f, P_WHITE);
                paper_line(cv, sx, sy - 3.2f, sx, sy + 3.2f, 1.0f, P_WHITE);
            }
            paper_disc(cv, sx, sy, SKY_STAR[i][2] > 0 ? 1.7f : 1.1f, P_WHITE);
        }
    } else if (app == A_SHIPS) {
        pd_icon(cv, DESK_ICON_SHIPS, cx + s * 0.03f, cy, s * 1.1f, 0);
    } else if (app == A_SCAN) {
        pd_icon(cv, DESK_ICON_SCAN, cx, cy, s * 1.15f, 0);
    } else {                                           // MAP: the land, home pinned on it, you are here
        const float z = s * 1.05f, hx = cx + (0.372f - 0.5f) * z, hy = cy + (0.572f - 0.5f) * z;
        pd_icon(cv, DESK_ICON_MAP, cx, cy, z, 1);
        paper_disc(cv, hx, hy, 4.4f, P_WHITE);
        paper_ring(cv, hx, hy, 3.4f, 1.3f, P_BLACK);
        paper_disc(cv, hx, hy, 1.4f, P_BLACK);
    }
}

// the planes on the radar's scope, where the last answer put them: black, crisp, a white edge round each
static void pd_planes(canvas_t *cv, float cx, float cy, float s)
{
    const float R = s / 2;
    for (int i = 0; i < F.np; i++) {
        float x, y;
        polar(cx, cy, F.pang[i], R * (0.1f + 0.85f * F.pkm[i] / fmaxf(F.range, 1.0f)), &x, &y);
        paper_disc(cv, x, y, 2.6f, P_WHITE);
        paper_disc(cv, x, y, 1.6f, P_BLACK);
    }
}

// a warning beside a tile's words: framed when it is slow, black when it fails or there is no WiFi
static void pd_warn(canvas_t *cv, float x, float base, int fails)
{
    const float h = 9.0f, w = 10.0f, y1 = base, y0 = base - h;
    if (fails) {
        gfx_tri(cv, x, y1, x + w, y1, x + w / 2, y0, P_BLACK, 255);
        gfx_fill(cv, (int)lroundf(x + w / 2 - 0.5f), (int)lroundf(y0 + 3.0f), 1, 3, P_WHITE, 255);
        gfx_fill(cv, (int)lroundf(x + w / 2 - 0.5f), (int)lroundf(y1 - 2.0f), 1, 1, P_WHITE, 255);
    } else {
        paper_line(cv, x, y1, x + w, y1, 1.2f, P_BLACK);
        paper_line(cv, x + w, y1, x + w / 2, y0, 1.2f, P_BLACK);
        paper_line(cv, x + w / 2, y0, x, y1, 1.2f, P_BLACK);
        gfx_fill(cv, (int)lroundf(x + w / 2 - 0.5f), (int)lroundf(y0 + 3.0f), 1, 3, P_BLACK, 255);
    }
}

/* a tile ruled for paper: the colour desk's shape, the big cuts on the outer top corner and the inner bottom one, in
 * whole pixels: its edges straight, its cuts at 45 degrees, so no edge goes in steps. an instrument's bezel in the
 * four inks, each pixel by its depth inside the outline (the nearest of the 8 edges): a black rule, a light grey band
 * PD_BAND deep, a black rule, then the glass white. near each corner the band is black, the colour desk's corners that
 * burn brighter than the edges; on two edges a stretch stands out, black, its ends at 45 degrees (frame_of's S).
 * the tile the dial is on: the glass's rule three deep, inside the white, so the band's grey never changes */
static void pd_frame(canvas_t *cv, int i, int on)
{
    const float k = L.k;
    const int left = APP[i].left;
    const float x0 = roundf(L.t[i].x), y0 = roundf(L.t[i].y), x1 = roundf(L.t[i].x + L.tw), y1 = roundf(L.t[i].y + L.th);
    const float big = roundf(7 * k), small = roundf(3 * k), arm = roundf(fminf(L.tw, L.th) * 0.14f);
    const float c[4] = { left ? big : small, left ? small : big, left ? big : small, left ? small : big };   // TL TR BR BL
    for (int y = (int)y0; y < (int)y1; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        const float py = (float)y + 0.5f;
        for (int x = (int)x0; x < (int)x1 && x < (int)DESK_W; x++) {
            const float px = (float)x + 0.5f;
            const float l = px - x0, r = x1 - px, t = py - y0, b = y1 - py;
            float d = fminf(fminf(l, r), fminf(t, b));
            d = fminf(d, (l + t - c[0]) * 0.7071f);
            d = fminf(d, (r + t - c[1]) * 0.7071f);
            d = fminf(d, (r + b - c[2]) * 0.7071f);
            d = fminf(d, (l + b - c[3]) * 0.7071f);
            if (d <= 0.0f) continue;
            const int corner = (l < c[0] + arm && t < c[0] + arm) || (r < c[1] + arm && t < c[1] + arm) ||
                               (r < c[2] + arm && b < c[2] + arm) || (l < c[3] + arm && b < c[3] + arm);
            row[x] = d <= 1.0f ? P_BLACK : d <= 1.0f + PD_BAND ? (corner ? P_BLACK : P_LIGHT) : d <= (on ? 4.0f : 2.0f) + PD_BAND ? P_BLACK : P_WHITE;
        }
    }
    const float lc[4] = { big, small, big, small };   // frame_of takes the left column's and mirrors them
    frame_t f;
    frame_of(i, x0, y0, x1 - x0, y1 - y0, lc, &f);
    for (int s = 0; s < f.ns; s++) gfx_poly(cv, f.S[s], 4, P_BLACK, 255);
}

// where a tile's words go: beside its picture, on the inner side, and how much room they have
static void pd_words_at(int i, float *tx, float *room, float *px)
{
    const float x = L.t[i].x, w = L.tw;
    const float in = 2.0f + PD_BAND;                   // the bezel
    if (APP[i].left) {                                 // 2 px off the bezel on the outer side, 3 between, 2 on the inner one
        *px = x + in + 2.0f + PD_PS / 2;
        *tx = *px + PD_PS / 2 + 3.0f;
        *room = x + w - in - 2.0f - *tx;
    } else {
        *px = x + w - in - 2.0f - PD_PS / 2;
        *tx = x + in + 2.0f;
        *room = *px - PD_PS / 2 - 3.0f - *tx;
    }
}

// what does not fit is cut to its first word
static void pd_cut(const font_t *f, char *b, float room)
{
    if ((float)font_width(f, b) <= room) return;
    char *sp = strchr(b, ' ');
    if (sp) *sp = 0;
}

/* a tile: white paper ruled black, its picture, its name black and where it comes from dark grey, printed whole with
 * their edges in the greys; a hairline; what came and a sign when it is slow or fails, black and crisp: they change.
 * the one the dial is on: its frame three times as deep */
static void pd_tile(canvas_t *cv, int i, int on)
{
    const float k = L.k, y = L.t[i].y, h = L.th;
    if (!gfx_touches(cv, (int)(y - 4 * k), (int)(y + h + 4 * k))) return;
    const int st = F.tst[i], fails = st == ST_FAIL || st == ST_NOWIFI;
    pd_frame(cv, i, on);
    float tx, room, px;
    pd_words_at(i, &tx, &room, &px);
    pd_pic(cv, i, px, L.t[i].cy, PD_PS);
    const font_t *fs = DESK_FS, *fn = font_width(L.fn, APP[i].name) > (int)room ? fs : L.fn;
    const float block = (float)(FONT_LINE_H(L.fn) + 2 * FONT_LINE_H(fs)) + 5 * k, top = L.t[i].cy - block / 2;
    text_at(cv, fn, tx, top + (float)FONT_ASCENT(L.fn), APP[i].name, P_BLACK, 255, -1);
    const char *from = F.tsrc[i] >= 0 ? SRC[F.tsrc[i]].name : APP[i].from, *two = strchr(from, ' ');
    const float fb = top + (float)FONT_LINE_H(L.fn) + 2 * k + (float)FONT_ASCENT(fs);
    if (two && font_width(fs, from) > (int)room) {     // OPEN WATERS: half a space, or its first word only
        char one[12];
        snprintf(one, sizeof one, "%.*s", (int)(two - from), from);
        const float w2 = (float)(font_width(fs, one) + font_width(fs, two + 1)) + 2.0f;
        text_at(cv, fs, tx, fb, one, P_DARK, 255, -1);
        if (w2 <= room) text_at(cv, fs, tx + (float)font_width(fs, one) + 2.0f, fb, two + 1, P_DARK, 255, -1);
    } else {
        text_at(cv, fs, tx, fb, from, P_DARK, 255, -1);
    }
    const float sb = fb + (float)FONT_LINE_H(fs) + 3 * k;   // a hairline between where it comes from and what came
    gfx_fill(cv, (int)tx, (int)(sb - (float)FONT_ASCENT(fs) - 2 * k), (int)room, 1, P_DARK, 255);
    const int soft = cv->soft;
    cv->soft = 0;
    if (i == A_RADAR) pd_planes(cv, px, L.t[i].cy, PD_PS);
    int warn = fails || st == ST_SLOW;
    char said[24];
    snprintf(said, sizeof said, "%s", F.said[i]);
    pd_cut(fs, said, room);
    if (warn && (float)font_width(fs, said) + 14.0f > room) warn = 0;   // the line and the frame say it then
    text_at(cv, fs, tx, sb, said, P_BLACK, 255, -1);
    if (warn) pd_warn(cv, tx + (float)font_width(fs, said) + 4.0f, sb, fails);
    cv->soft = soft;
}

/* the owl's medallion: white in the light, the ring the lines merge into dark grey, the amber ring black round it,
 * the compass and its ticks, north; printed whole, round, its edges in the greys */
static void pd_medallion(canvas_t *cv)
{
    const float k = L.k, x = L.cx, y = L.cy;
    if (!gfx_touches(cv, (int)(y - L.Ro - 4 * k), (int)(y + L.Ro + 4 * k))) return;
    paper_ring(cv, x, y, L.Ro, 1.4f, P_DARK);
    paper_disc(cv, x, y, L.Ra + 1.5f * k, P_WHITE);
    paper_ring(cv, x, y, L.Ra, 2.2f, P_BLACK);
    paper_ring(cv, x, y, L.Rc, 1.2f, P_BLACK);
    for (int i = 0; i < 12; i++) paper_line(cv, P->tick[i][0], P->tick[i][1], P->tick[i][2], P->tick[i][3], 1.2f, P_BLACK);
    const float ny = y - L.Rc;
    gfx_tri(cv, x, ny - 4.5f * k, x + 2.6f * k, ny + 0.5f * k, x - 2.6f * k, ny + 0.5f * k, P_BLACK, 255);
}

/* the owl, black and white: the glass a halftone ball lit from the upper left, in a black rim (broken with no WiFi);
 * the tufts black edged white, the facial discs engraved white, the eyes white in black rims, the beak white in
 * black, the breast's feathers white. the eyes look at the tile the dial is on, half shut with no WiFi; the sun and
 * the moon on the compass where they stand now */
static void pd_owl(const ui_t *u, canvas_t *cv)
{
    const float k = L.k, x = L.cx, y = L.cy, R = L.R;
    if (!gfx_touches(cv, (int)(y - L.Rc - 8 * k), (int)(y + L.Rc + 8 * k))) return;
    pd_ball(cv, x, y, R, 0.22f, 0.62f, x - R * 0.35f, y - R * 0.4f);
    const float er = R * 0.3f, ey = y - R * 0.08f;
    for (int sx = -1; sx <= 1; sx += 2) {              // the ear tufts over the rim, edged white where they cross the glass
        const float T[6] = { x + (float)sx * R * 0.2f, y - R * 0.84f, x + (float)sx * R * 0.64f, y - R * 1.16f, x + (float)sx * R * 0.6f, y - R * 0.56f };
        pd_poly(cv, T, 3, 1, 2.2f, P_WHITE);
        gfx_poly(cv, T, 3, P_BLACK, 255);
    }
    for (int sx = -1; sx <= 1; sx += 2)                // the facial discs, engraved white
        gfx_arc(cv, x + (float)sx * R * 0.36f, ey, R * 0.47f, sx < 0 ? 200.0f : -20.0f, sx < 0 ? 380.0f : 160.0f, 1.0f, P_WHITE, 255);
    for (int i = 0; i < 3; i++) {                      // the breast's feathers
        const float fy = y + R * (0.5f + (float)i * 0.14f), fw = R * (0.22f - (float)i * 0.04f);
        paper_line(cv, x - fw, fy - fw * 0.5f, x, fy, 1.4f, P_WHITE);
        paper_line(cv, x, fy, x + fw, fy - fw * 0.5f, 1.4f, P_WHITE);
    }
    for (int sx = -1; sx <= 1; sx += 2) {              // the eyes: white, an amber rim printed black, white round it
        const float ex = x + (float)sx * R * 0.36f;
        paper_disc(cv, ex, ey, er + 1.6f, P_WHITE);
        paper_ring(cv, ex, ey, er - 0.6f, 2.2f, P_BLACK);
    }
    const float B[6] = { x - R * 0.12f, y + R * 0.12f, x + R * 0.12f, y + R * 0.12f, x, y + R * 0.42f };   // the beak, white in black
    gfx_poly(cv, B, 3, P_WHITE, 255);
    pd_poly(cv, B, 3, 1, 1.0f, P_BLACK);
    if (F.bars) paper_ring(cv, x, y, R, 1.6f * k, P_BLACK);
    else for (int i = 0; i < 12; i++) gfx_arc(cv, x, y, R, (float)i * 30.0f, (float)i * 30.0f + 15.0f, 1.6f * k, P_BLACK, 255);
    const int fi = u->desk.focus < NAPPS ? u->desk.focus : A_RADAR;
    const float dx = L.t[fi].cx - x, dy = L.t[fi].cy - y, d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
    for (int sx = -1; sx <= 1; sx += 2) {
        const float ex = x + (float)sx * R * 0.36f;
        const float ix = ex + dx / d * er * 0.3f, iy = ey + dy / d * er * 0.3f + (F.sleepy ? er * 0.3f : 0.0f);
        paper_disc(cv, ix, iy, er * 0.5f, P_BLACK);
        paper_disc(cv, ix - er * 0.2f, iy - er * 0.22f, fmaxf(1.0f, er * 0.16f), P_WHITE);
        if (F.sleepy) {                                // the upper lid down over half the eye
            gfx_fill(cv, (int)floorf(ex - er + 1.0f), (int)floorf(ey - er + 1.0f), (int)ceilf(2.0f * er - 2.0f), (int)ceilf(er - 1.0f), P_WHITE, 255);
            paper_line(cv, ex - er, ey, ex + er, ey, 1.8f, P_BLACK);
        }
    }
    if (!F.sky) return;
    float mx, my, sx, sy;
    onring(F.moon_az, &mx, &my);
    paper_disc(cv, mx, my, 6.0f, P_WHITE);
    pd_moon(cv, mx, my, 4.4f, F.moon_seen);
    onring(F.sun_az, &sx, &sy);
    pd_sun(cv, sx, sy, 3.2f, F.sun_el > -1.0f);
}

// the WiFi's four bars: those it has black, the others framed; a stroke through them with none
static void pd_bars(canvas_t *cv, float x, float y, float h)
{
    const float k = L.k;
    const int w = (int)fmaxf(3.0f, roundf(2.4f * k));
    for (int i = 0; i < 4; i++) {
        const int bh = (int)lroundf(h * (float)(i + 1) / 4.0f), bx = (int)lroundf(x + (float)i * 3.5f * k), by = (int)lroundf(y + h) - bh;
        if (i < F.bars) {
            gfx_fill(cv, bx, by, w, bh, P_BLACK, 255);
        } else {
            gfx_fill(cv, bx, by, w, 1, P_BLACK, 255);
            gfx_fill(cv, bx, by + bh - 1, w, 1, P_BLACK, 255);
            gfx_fill(cv, bx, by, 1, bh, P_BLACK, 255);
            gfx_fill(cv, bx + w - 1, by, 1, bh, P_BLACK, 255);
        }
    }
    if (!F.bars) paper_line(cv, x - k, y + h, x + 14 * k, y, 1.4f * k, P_BLACK);
}

/* the bar, on white over the light: which version, which board, how long it runs, what it got and sent since power
 * on, the clock and the WiFi. the readings' names and the slashes dark grey, printed whole; their values, the clock
 * and the bars black and crisp: they change */
static void pd_bar(canvas_t *cv)
{
    if (!gfx_touches(cv, 0, L.bar)) return;
    const float k = L.k, x0 = roundf(3 * k), x1 = DESK_W - roundf(3 * k);
    const font_t *f = DESK_FS;
    const char *key[5] = { "", "", "UP ", "IN ", "OUT " };
    const char *val[5] = { ui_version ? ui_version : "?", L.board, F.up, F.in, F.out };
    const int ty = (L.bar - FONT_LINE_H(f)) / 2 + 1, slash = font_width(f, " / ");
    const float wx = x1 - 14 * k;
    const int cw = font_width(f, F.clock), clx = (int)(wx - 6 * k) - cw, right = clx - (int)(6 * k);
    int wid[5], first = 0, total = 0;
    for (int i = 0; i < 5; i++) { wid[i] = font_width(f, key[i]) + font_width(f, val[i]); total += wid[i] + (i ? slash : 0); }
    while (first < 2 && (int)x0 + total > right) {     // what does not fit goes, the board first: the owl says OWLOS
        total -= wid[first == 0 ? 1 : 0] + slash;
        first++;
    }
    const int soft = cv->soft;
    int x = (int)x0, any = 0;
    for (int i = 0; i < 5; i++) {
        if ((first >= 1 && i == 1) || (first >= 2 && i == 0)) continue;
        cv->soft = soft;
        if (any++) x += font_text(cv, f, x, ty, " / ", P_DARK, 255);
        if (*key[i]) x += font_text(cv, f, x, ty, key[i], P_DARK, 255);
        cv->soft = 0;
        x += font_text(cv, f, x, ty, val[i], P_BLACK, 255);
    }
    cv->soft = 0;
    font_text(cv, f, clx, ty, F.clock, P_BLACK, 255);
    pd_bars(cv, wx, 4 * k, (float)L.bar - 8 * k);
    cv->soft = soft;
}

/* the ground: the owl's light. white round the owl, falling off to the golden ellipse, a step darker past it and on
 * to the corners; each tone a fine pattern of the two greys either side of it (paper_tone) */
static void pd_light(canvas_t *cv)
{
    const float in0 = (L.Ra + 2.0f * L.k) / L.eb;      // where the light starts to fall, in the ellipse's measure
    for (int y = cv->y0 > L.bar ? cv->y0 : L.bar; y < cv->y0 + cv->h; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        const float dy = ((float)y + 0.5f - L.cy) / L.eb;
        for (int x = 0; x < (int)DESK_W; x++) {
            const float dx = ((float)x + 0.5f - L.cx) / L.ea, e = sqrtf(dx * dx + dy * dy);
            float g;
            if (e < 1.0f) {
                const float t = fminf(1.0f, fmaxf(0.0f, (e - in0) / (1.0f - in0)));
                g = 1.0f - 0.24f * t * t;
            } else {
                g = 0.73f - 0.17f * fminf(1.0f, (e - 1.0f) / 0.7f);
            }
            row[x] = paper_tone(g, x, y);
        }
    }
}

// words on the ground: a white plate in a tile's bezel under them
static void pd_plate(canvas_t *cv, float top, float bottom, float half)
{
    const int x0 = (int)roundf(L.cx - half), x1 = (int)roundf(L.cx + half), y0 = (int)roundf(top), y1 = (int)roundf(bottom), c = 3;
    for (int y = y0; y < y1; y++) {
        uint32_t *row = gfx_row(cv, y);
        if (!row) continue;
        for (int x = x0; x < x1; x++) {
            const float l = (float)(x - x0) + 0.5f, r = (float)(x1 - x) - 0.5f, t = (float)(y - y0) + 0.5f, b = (float)(y1 - y) - 0.5f;
            float d = fminf(fminf(l, r), fminf(t, b));
            d = fminf(d, fminf(fminf(l + t, r + t), fminf(r + b, l + b)) * 0.7071f - (float)c * 0.7071f);
            if (d > 0.0f) row[x] = d <= 1.0f ? P_BLACK : d <= 1.0f + PD_BAND ? P_LIGHT : d <= 2.0f + PD_BAND ? P_BLACK : P_WHITE;
        }
    }
}

void desk_paper(ui_t *u, canvas_t *cv)
{
    const int soft = cv->soft;
    gfx_fill(cv, 0, cv->y0, GFX_W, cv->h, P_WHITE, 255);   // the keys' strip too: white between its thirds
    if (!P) {                                          // no memory for the drawing: the bar and the words alone
        cv->soft = 0;
        pd_bar(cv);
        cv->soft = soft;
        return;
    }
    const float k = L.k;
    const int fi = u->desk.focus < NAPPS ? u->desk.focus : -1;
    cv->soft = 1;                                      // printed whole: round edges in the greys
    pd_light(cv);
    pd_span(cv, P->el, 0, NSP, 1.4f, P_DARK);          // the golden ellipse, the light's edge, and the spiral out of the owl
    pd_span(cv, P->sp, 0, NSP, 1.4f, P_DARK);
    for (int i = 0; i < NAPPS; i++) {                  // the golden lines, by how their servers are
        if (P->lc[i][NGL] <= 0 || i == fi) continue;
        const int st = F.tst[i], quiet = st_quiet(st), fails = st == ST_FAIL || st == ST_NOWIFI;
        pd_gline(cv, i, quiet ? 1.2f : 1.6f, fails ? P_BLACK : P_DARK, quiet || fails ? 3.0f * k : 0.0f);
    }
    pd_medallion(cv);
    for (int i = 0; i < NAPPS; i++) {                  // where each line leaves the ring and where it meets its tile
        if (P->lc[i][NGL] <= 0) continue;
        const pt_t *s = &P->ln[i][0], *e = &P->ln[i][NGL];
        if (gfx_touches(cv, (int)s->y - 4, (int)s->y + 4)) paper_disc(cv, s->x, s->y, i == fi ? 2.8f : 2.0f, P_BLACK);
        if (gfx_touches(cv, (int)e->y - 4, (int)e->y + 4)) paper_disc(cv, e->x, e->y, 1.6f, P_BLACK);
    }
    cv->soft = 0;                                      // what changes under the tiles: black and white, crisp
    if (fi >= 0 && P->lc[fi][NGL] > 0) pd_gline(cv, fi, 2.4f, P_BLACK, 0.0f);
    pd_span(cv, P->sp, 0, fminf(F.live_sp, NSP), 2.0f, P_BLACK);   // the gold the time up has lived, and where it is now
    if (F.live_el > 0) pd_span(cv, P->el, 0, fminf(F.live_el, NSP), 2.0f, P_BLACK);
    const pt_t at = F.live_el > 0 ? line_end(P->el, F.live_el) : line_end(P->sp, F.live_sp);
    if (gfx_touches(cv, (int)at.y - 6, (int)at.y + 6)) {
        paper_disc(cv, at.x, at.y, 3.6f, P_WHITE);
        paper_ring(cv, at.x, at.y, 3.0f, 1.4f, P_BLACK);
        paper_disc(cv, at.x, at.y, 1.2f, P_BLACK);
    }
    cv->soft = 1;
    for (int i = 0; i < NAPPS; i++) pd_tile(cv, i, i == fi);
    const float nb = name_base(), sb = sum_base(), room = fminf(L.sum_room, 2 * (L.cx - (L.t[A_SCAN].x + L.tw)) - 6 * k);
    const char *sum = font_width(DESK_FS, F.sum) > (int)room ? F.sum_short : F.sum;
    const float half = (float)(font_width(L.fn, "OWLOS") > font_width(DESK_FS, sum) ? font_width(L.fn, "OWLOS") : font_width(DESK_FS, sum)) / 2 + 9.0f;
    pd_plate(cv, nb - (float)FONT_ASCENT(L.fn) - 6.0f, sb + 5.0f, half);
    text_at(cv, L.fn, L.cx, nb, "OWLOS", P_BLACK, 255, 0);
    cv->soft = 0;                                      // the owl and what the desk says: black and white, crisp
    pd_owl(u, cv);
    text_at(cv, DESK_FS, L.cx, sb, sum, P_BLACK, 255, 0);
    cv->soft = 1;
    pd_bar(cv);
    cv->soft = soft;
}
#endif

#endif
