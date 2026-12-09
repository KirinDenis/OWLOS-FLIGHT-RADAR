/* ui_dome - the desk's SKY: the sky over home now, worked out on the board from its clock and home alone (astro.c),
 * no server asked. a round chart: the zenith in the middle, the horizon its rim, north up and east on the left, a
 * star chart's way: held over your head, or turned so the way you face is at the bottom, it is the sky you see.
 * the dome is the sky's own colour at this hour, the day's blue, the sun's glow low down at dusk and dawn, dark at
 * night, and what stands out in it is what can be seen now: by day the sun and the moon, Venus at her brightest; at
 * dusk the planets first, the faint ones as it darkens. a data screen: nothing moves on it but the sky itself */
#include "ui_int.h"
#include "astro.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if UI_DESK

#define GRAD_N   64              /* the dome's colours from the zenith out, and the glows' from their middle out */
#define NECL     72              /* the ecliptic, a point each 5 degrees */
#define SUN_H0   (-0.8333f)      /* the sun's upper edge on the horizon: the air lifts it half a degree */
#define PLANET_H0 (-0.5667f)
#define DARK_H   (-18.0f)        /* the sun this low: the sky as dark as it gets */
#define REACH    (HUD_BIG ? 22 : 18)   /* how near a finger has to come to a body to pick it */

static float dk(void) { return (float)GFX_H / 240.0f; }
static float dome_r(void) { return (float)SR - 15.0f * dk(); }   /* the horizon: outside it the compass's band */
#define DOME_CX ((float)SCX)
#define DOME_CY ((float)SCY)

typedef struct {
    uint32_t utc;                /* the sky worked out for this second, 0: not yet */
    uint32_t ev_utc;             /* the risings and settings worked out at this second */
    float    lat, lon;
    astro_body_t b[AST_N];
    float    alt[AST_N], az[AST_N];   /* the moon's seen from the ground, not the earth's middle */
    float    x[AST_N], y[AST_N];
    int32_t  rise[AST_N], set[AST_N]; /* seconds from ev_utc till it rises, sets. 0: not today, up or down all day */
    int32_t  dark;               /* till the sun is down at DARK_H, 0: not tonight */
    float    phase, lit;         /* the moon: 0 new, 0.5 full; how much of it is lit, 0..1 */
    int      sun_up;             /* the sun climbs: east of the meridian */
    float    lim;                /* the faintest magnitude that can be seen now */
    int      gsx, gsy, gmx, gmy; /* the sun's and the moon's glows' middles on the chart (the sun's off it when down) */
    uint32_t gscale, sscale, mscale, slim, mlim;   /* a distance squared to an index of each table; the glows' reach */
    uint32_t grad[GRAD_N], sglow[GRAD_N], mglow[GRAD_N];
    int      moon_glow;
    float    ex[NECL], ey[NECL], ealt[NECL];
} dome_t;
static dome_t *D;                /* in the heap while SKY is on the screen: the 3.5" has no PSRAM and its map wants the room */

/* --- where on the chart: the stereographic projection, which keeps the constellations' shapes --- */

static void project(float alt, float az, float *x, float *y)
{
    float z = (90.0f - alt) * D2R * 0.5f;              // half the distance from the zenith
    if (z > 1.35f) z = 1.35f;                          // far under the horizon: no further than ~4.5 radii out
    const float r = dome_r() * tanf(z), a = az * D2R;
    *x = DOME_CX - r * sinf(a);                        // east to the left
    *y = DOME_CY - r * cosf(a);
}

/* --- the sky's colour by the sun's height: the zenith's, the horizon's, the sun's glow and how far it reaches --- */

typedef struct { float h; uint8_t z[3], hz[3], g[3]; float ga, gr; } sky_key_t;
static const sky_key_t KEY[] = {
    { -18.0f, {  2,  3,  9 }, {   4,   6,  14 }, {   0,   0,   0 }, 0.00f, 1.0f },
    { -12.0f, {  3,  5, 16 }, {   8,  11,  28 }, {  70,  50,  72 }, 0.18f, 1.1f },
    {  -6.0f, {  7, 13, 38 }, {  20,  28,  58 }, { 230, 105,  50 }, 0.45f, 1.1f },
    {  -2.0f, { 14, 28, 68 }, {  52,  60,  92 }, { 255, 150,  60 }, 0.62f, 1.0f },
    {   2.0f, { 20, 48, 104 }, {  96, 122, 150 }, { 255, 200, 120 }, 0.55f, 0.8f },
    {  10.0f, { 24, 60, 126 }, {  76, 124, 178 }, { 255, 248, 225 }, 0.45f, 0.55f },
};
#define NKEY ((int)(sizeof KEY / sizeof KEY[0]))

static uint32_t mix3(const uint8_t *a, const uint8_t *b, float t, float scale)
{
    float c[3];
    for (int i = 0; i < 3; i++) c[i] = ((float)a[i] + ((float)b[i] - (float)a[i]) * t) * scale;
    return RGB((int)clampf(c[0], 0, 255), (int)clampf(c[1], 0, 255), (int)clampf(c[2], 0, 255));
}

static void sky_colours(float h)
{
    int i = 0;
    while (i < NKEY - 2 && h >= KEY[i + 1].h) i++;
    const sky_key_t *a = &KEY[i], *b = &KEY[i + 1];
    const float t = clampf((h - a->h) / (b->h - a->h), 0, 1);
    uint8_t z[3], hz[3], g[3];
    for (int c = 0; c < 3; c++) {
        z[c] = (uint8_t)lroundf(a->z[c] + (b->z[c] - a->z[c]) * t);
        hz[c] = (uint8_t)lroundf(a->hz[c] + (b->hz[c] - a->hz[c]) * t);
        g[c] = (uint8_t)lroundf(a->g[c] + (b->g[c] - a->g[c]) * t);
    }
    const float ga = a->ga + (b->ga - a->ga) * t, gr = (a->gr + (b->gr - a->gr) * t) * dome_r();
    for (int k = 0; k < GRAD_N; k++) {
        const float u = (float)k / (GRAD_N - 1);       // the distance from the zenith squared, 0..1 at the horizon
        D->grad[k] = mix3(z, hz, u * u, 1.0f);          // the last 20 degrees over the horizon lighten most
        const float f = 1.0f - sqrtf(u);               // a glow: strongest at its middle, gone at its reach
        D->sglow[k] = mix3(g, g, 0, ga * f * f);
    }
    const float R = dome_r();
    D->gscale = (uint32_t)(65536.0f * (GRAD_N - 1) / (R * R));
    D->slim = (uint32_t)(gr * gr);
    D->sscale = (uint32_t)(65536.0f * (GRAD_N - 1) / (gr * gr));
    // the moon's light, at night: a faint pale glow round it, as much as it is lit
    D->moon_glow = h < -4.0f && D->alt[AST_MOON] > 0 && D->lit > 0.25f;
    if (D->moon_glow) {
        const float mr = 0.45f * R, ma = 0.22f * D->lit * clampf((-h - 4.0f) / 6.0f, 0, 1);
        static const uint8_t pale[3] = { 150, 160, 190 };
        for (int k = 0; k < GRAD_N; k++) {
            const float f = 1.0f - sqrtf((float)k / (GRAD_N - 1));
            D->mglow[k] = mix3(pale, pale, 0, ma * f * f);
        }
        D->mlim = (uint32_t)(mr * mr);
        D->mscale = (uint32_t)(65536.0f * (GRAD_N - 1) / (mr * mr));
    }
}

/* the faintest magnitude seen with the sun this high: by day the moon and Venus at her brightest, the first stars
 * of magnitude 1 at the sun 3 under, all an eye sees at 18 under. a bright moon up takes a magnitude off */
static float limit_mag(float h)
{
    float m;
    if (h >= 0) m = -3.8f;
    else if (h >= -6) m = -3.8f + 5.8f * (-h / 6.0f);
    else if (h >= -12) m = 2.0f + 2.0f * ((-h - 6.0f) / 6.0f);
    else if (h >= -18) m = 4.0f + 1.5f * ((-h - 12.0f) / 6.0f);
    else m = 5.5f;
    if (h < -6 && D->alt[AST_MOON] > 0) m -= 1.2f * D->lit;
    return m;
}

static float seen(float mag) { return clampf((D->lim - mag) / 1.5f + 0.25f, 0.18f, 1.0f); }

/* --- risings and settings --- */

static void events(uint32_t utc)
{
    D->ev_utc = utc;
    for (int i = 0; i < AST_N; i++) {
        const float h0 = i == AST_SUN ? SUN_H0 : PLANET_H0;
        D->rise[i] = astro_cross(i, utc, D->lat, D->lon, h0, 1);
        D->set[i] = astro_cross(i, utc, D->lat, D->lon, h0, 0);
    }
    D->dark = astro_cross(AST_SUN, utc, D->lat, D->lon, DARK_H, 0);
}

/* seconds still to go of one worked out at ev_utc */
static int32_t left(int32_t s, uint32_t utc) { return s ? s - (int32_t)(utc - D->ev_utc) : 0; }

/* --- once a frame --- */

void dome_frame(ui_t *u)
{
    if (u->view != VIEW_SKY) {
        if (D) { free(D); D = NULL; }
        return;
    }
    if (!D && (D = calloc(1, sizeof *D)) == NULL) return;
    const uint32_t utc = u->net.utc;
    if (!utc) { D->utc = 0; return; }
    const int moved = u->cfg.lat != D->lat || u->cfg.lon != D->lon;
    if (D->utc && !moved && (uint32_t)(utc - D->utc) < 10u) return;   // the sky turns a degree in 4 minutes
    D->utc = utc;
    D->lat = u->cfg.lat;
    D->lon = u->cfg.lon;
    const double d = astro_day(utc), lst = astro_lst(d, D->lon);
    for (int i = 0; i < AST_N; i++) {
        astro_body(i, d, &D->b[i]);
        astro_altaz(D->b[i].ra, D->b[i].dec, D->lat, lst, &D->alt[i], &D->az[i]);
        if (i == AST_MOON) D->alt[i] = astro_moon_topo(D->alt[i], D->b[i].dist);
        project(D->alt[i], D->az[i], &D->x[i], &D->y[i]);
    }
    D->sun_up = fmod(lst - D->b[AST_SUN].ra + 720.0, 360.0) > 180.0;   // its hour angle: before noon
    D->phase = astro_moon_phase(&D->b[AST_SUN], &D->b[AST_MOON]);
    D->lit = (1.0f - cosf(D->phase * 360.0f * D2R)) * 0.5f;
    D->lim = limit_mag(D->alt[AST_SUN]);
    sky_colours(D->alt[AST_SUN]);
    D->gsx = (int)lroundf(D->x[AST_SUN]);
    D->gsy = (int)lroundf(D->y[AST_SUN]);
    D->gmx = (int)lroundf(D->x[AST_MOON]);
    D->gmy = (int)lroundf(D->y[AST_MOON]);
    const float eps = (23.4393f - 3.563e-7f * (float)d) * D2R;   // the ecliptic, the sun's way round the sky
    for (int i = 0; i < NECL; i++) {
        const float l = (float)i * (360.0f / NECL) * D2R;
        const float ra = atan2f(sinf(l) * cosf(eps), cosf(l)) / D2R, dec = asinf(sinf(eps) * sinf(l)) / D2R;
        float az;
        astro_altaz(ra, dec, D->lat, lst, &D->ealt[i], &az);
        project(D->ealt[i], az, &D->ex[i], &D->ey[i]);
    }
    if (moved || !D->ev_utc || (uint32_t)(utc - D->ev_utc) >= 60u) events(utc);
}

/* --- drawing --- */

static uint32_t body_colour(int i)
{
    switch (i) {
    case AST_SUN:     return RGB(255, 236, 170);
    case AST_MOON:    return RGB(226, 230, 240);
    case AST_MERCURY: return RGB(196, 188, 178);
    case AST_VENUS:   return RGB(255, 250, 236);
    case AST_MARS:    return RGB(255, 146, 104);
    case AST_JUPITER: return RGB(246, 224, 188);
    default:          return RGB(236, 212, 150);
    }
}

// the dome itself, pixel by pixel: the sky's colour from the zenith out, the sun's glow, the moon's. the desk boards
// are never scaled (UI_DESK), so a layout pixel is a pixel of the glass
static void dome_fill(canvas_t *cv)
{
    const float R = dome_r();
    const int cx = (int)DOME_CX, cy = (int)DOME_CY, R2 = (int)(R * R);
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r, dy = y - cy;
        if (dy * dy >= R2) continue;
        const int hw = (int)sqrtf((float)(R2 - dy * dy));
        uint32_t *row = gfx_row(cv, y);
        const int sdy = y - D->gsy, mdy = y - D->gmy;
        const uint32_t sdy2 = (uint32_t)(sdy * sdy), mdy2 = (uint32_t)(mdy * mdy);
        const int x0 = cx - hw < 0 ? 0 : cx - hw, x1 = cx + hw >= GFX_PW ? GFX_PW - 1 : cx + hw;
        for (int x = x0; x <= x1; x++) {
            const int dx = x - cx;
            uint32_t i = ((uint32_t)(dx * dx + dy * dy) * D->gscale) >> 16;
            uint32_t c = D->grad[i < GRAD_N ? i : GRAD_N - 1];
            const int sdx = x - D->gsx;
            const uint32_t s2 = (uint32_t)(sdx * sdx) + sdy2;
            if (s2 < D->slim) c = gfx_add(c, D->sglow[(s2 * D->sscale) >> 16]);
            if (D->moon_glow) {
                const int mdx = x - D->gmx;
                const uint32_t m2 = (uint32_t)(mdx * mdx) + mdy2;
                if (m2 < D->mlim) c = gfx_add(c, D->mglow[(m2 * D->mscale) >> 16]);
            }
            row[x] = c;
        }
    }
}

// the heights 30 and 60, the zenith, the ecliptic dashed: where the sun, the moon and the planets go
static void dome_lines(canvas_t *cv)
{
    const float k = dk(), R = dome_r(), cx = DOME_CX, cy = DOME_CY;
    const float dayish = clampf((D->alt[AST_SUN] + 6.0f) / 12.0f, 0, 1);   // on the day's blue the lines show less
    const int a = (int)(55 - 20 * dayish);
    gfx_ring(cv, cx, cy, R * tanf(30.0f * 0.5f * D2R), 1.0f, C_PRIM, a);
    gfx_ring(cv, cx, cy, R * tanf(60.0f * 0.5f * D2R), 1.0f, C_PRIM, a);
    gfx_line(cv, cx - 3 * k, cy, cx + 3 * k, cy, 1.0f, C_PRIM, a + 40);
    gfx_line(cv, cx, cy - 3 * k, cx, cy + 3 * k, 1.0f, C_PRIM, a + 40);
    for (int i = 0; i < NECL; i += 2) {                // dashed: every other piece
        const int j = (i + 1) % NECL;
        float x0 = D->ex[i], y0 = D->ey[i], x1 = D->ex[j], y1 = D->ey[j];
        const float h0 = D->ealt[i], h1 = D->ealt[j];
        if (h0 < 0 && h1 < 0) continue;
        if (h0 < 0 || h1 < 0) {                        // the piece through the horizon: up to it only
            const float t = h0 / (h0 - h1);
            const float xm = x0 + (x1 - x0) * t, ym = y0 + (y1 - y0) * t;
            if (h0 < 0) { x0 = xm; y0 = ym; } else { x1 = xm; y1 = ym; }
        }
        gfx_line(cv, x0, y0, x1, y1, 1.0f, P_AMBER, (int)(120 - 50 * dayish));
    }
}

// the compass round the horizon: ticks each 10 degrees, N E S W
static void dome_rim(canvas_t *cv)
{
    const float k = dk(), R = dome_r(), cx = DOME_CX, cy = DOME_CY, Ro = (float)SR;
    gfx_ring(cv, cx, cy, R, 1.4f * k, C_PRIM, 210);
    gfx_ring(cv, cx, cy, Ro, 1.0f, C_QUIET, 150);
    for (int a = 10; a < 360; a += 10) {
        if (a % 90 == 0) continue;
        const float s = sinf(a * D2R), c = cosf(a * D2R), r0 = R + 2.0f * k, len = (a % 30 == 0 ? 4.5f : 2.5f) * k;
        gfx_line(cv, cx - s * r0, cy - c * r0, cx - s * (r0 + len), cy - c * (r0 + len), 1.0f, C_PRIM, a % 30 ? 110 : 170);
    }
    static const char *const W[4] = { "N", "E", "S", "W" };
    const float rl = R + 9.5f * k;                     // beyond the marks of the sun and the moon under the horizon
    for (int q = 0; q < 4; q++) {
        const float a = q * 90.0f * D2R, x = cx - sinf(a) * rl, y = cy - cosf(a) * rl;
        const int w = font_width(&FONT_SMALL, W[q]), h = FONT_LINE_H(&FONT_SMALL);
        if (!gfx_touches(cv, (int)y - h, (int)y + h)) continue;
        font_text(cv, &FONT_SMALL, (int)lroundf(x - w / 2.0f), (int)lroundf(y - h / 2.0f), W[q], q == 0 ? C_FOCUS : C_PRIM, 245);
    }
}

typedef struct { int x0, y0, x1, y1; } lbox_t;

static int lbox_free(const lbox_t *b, int n, lbox_t c)
{
    for (int i = 0; i < n; i++)
        if (c.x0 < b[i].x1 && b[i].x0 < c.x1 && c.y0 < b[i].y1 && b[i].y0 < c.y1) return 0;
    return 1;
}

// a body's name beside it: right of it, else left, above, under, wherever no other name is
static void label(canvas_t *cv, lbox_t *used, int *nu, float x, float y, float r, const char *s, int a)
{
    const int w = hud_width(s), h = HUD_H, g = (int)(r + 3 * dk());
    const lbox_t T[4] = {
        { (int)x + g, (int)y - h / 2, (int)x + g + w, (int)y + h / 2 + 1 },
        { (int)x - g - w, (int)y - h / 2, (int)x - g, (int)y + h / 2 + 1 },
        { (int)x - w / 2, (int)y - g - h, (int)x + w / 2, (int)y - g },
        { (int)x - w / 2, (int)y + g, (int)x + w / 2, (int)y + g + h },
    };
    int pick = 0;
    for (int t = 0; t < 4; t++) if (T[t].x1 < PX - 2 && T[t].x0 > 1 && lbox_free(used, *nu, T[t])) { pick = t; break; }
    if (*nu < AST_N + 1) used[(*nu)++] = T[pick];
    hud_text(cv, T[pick].x0, T[pick].y0, s, C_PRIM, a);
}

static float body_r(int i)
{
    const float k = dk();
    if (i == AST_SUN) return 5.0f * k;
    if (i == AST_MOON) return 6.0f * k;
    return clampf(2.6f - 0.45f * D->b[i].mag, 1.2f, 3.6f) * k;
}

static void dome_bodies(ui_t *u, canvas_t *cv)
{
    const float k = dk(), R = dome_r();
    lbox_t used[AST_N + 1];
    int nu = 0;
    // under the horizon the sun and the moon wait on its rim, dim: where they will come up, where the dusk glows from
    for (int i = AST_SUN; i <= AST_MOON; i++) {
        if (D->alt[i] >= 0 || (i == AST_SUN && D->alt[i] < DARK_H)) continue;
        const float a = D->az[i] * D2R, rr = R + 4.0f * k, x = DOME_CX - sinf(a) * rr, y = DOME_CY - cosf(a) * rr;
        if (i == AST_SUN) gfx_ring(cv, x, y, 2.2f * k, 1.2f, body_colour(i), 170);
        else moon_pic(cv, x, y, 2.4f * k, D->phase, 150);
    }
    if (D->alt[AST_SUN] >= -1.0f) {                     // the sun: its own glow over the sky's
        const float lowish = clampf(1.0f - D->alt[AST_SUN] / 20.0f, 0.3f, 1);   // high up it is white on the blue
        gfx_glow(cv, D->x[AST_SUN], D->y[AST_SUN], 12 * k, RGB(255, 225, 150), (int)(130 * lowish));
        gfx_disc(cv, D->x[AST_SUN], D->y[AST_SUN], body_r(AST_SUN), body_colour(AST_SUN), 255);
    }
    for (int i = AST_MERCURY; i < AST_N; i++) {        // the planets, as bright as they can be seen now
        if (D->alt[i] < 0) continue;
        const float a = seen(D->b[i].mag), r = body_r(i);
        if (a > 0.5f) gfx_glow(cv, D->x[i], D->y[i], r * 3.0f, body_colour(i), (int)(60 * a));
        gfx_disc(cv, D->x[i], D->y[i], r, body_colour(i), (int)(255 * a));
    }
    if (D->alt[AST_MOON] >= 0) moon_pic(cv, D->x[AST_MOON], D->y[AST_MOON], body_r(AST_MOON), D->phase, 255);
    if (u->dome_sel) {                                 // the picked one: a ring round it
        const int i = u->dome_sel - 1;
        if (D->alt[i] >= 0) gfx_ring(cv, D->x[i], D->y[i], body_r(i) + 5 * k, 1.3f * k, C_FOCUS, 240);
    }
    // the names last, over everything: the moon's and the planets', the sun's needs none
    for (int i = AST_MOON; i < AST_N; i++) {
        if (D->alt[i] < 0) continue;
        const float a = i == AST_MOON ? 1.0f : seen(D->b[i].mag);
        label(cv, used, &nu, D->x[i], D->y[i], body_r(i) + (u->dome_sel == i + 1 ? 5 * k : 0), astro_name(i), (int)(255 * (0.45f + 0.55f * a)));
    }
}

/* --- the panel --- */

static void fmt_in(int32_t s, char *buf, int sz)
{
    if (s < 60) { snprintf(buf, (size_t)sz, "<1M"); return; }
    const int h = (int)(s / 3600), m = (int)(s / 60 % 60);
    if (h) snprintf(buf, (size_t)sz, "%dH %02dM", h, m);
    else snprintf(buf, (size_t)sz, "%dM", m);
}

static const char *daypart(void)
{
    const float h = D->alt[AST_SUN];
    if (h >= SUN_H0) return "DAY";
    if (h >= -6.0f) return D->sun_up ? "DAWN" : "DUSK";
    if (h >= DARK_H) return "TWILIGHT";
    return "NIGHT";
}

// what comes next for the sun: its setting, the dark, its rising
static void next_sun(char *buf, int sz)
{
    char t[16];
    const float h = D->alt[AST_SUN];
    const int32_t set = left(D->set[AST_SUN], D->utc), rise = left(D->rise[AST_SUN], D->utc), dark = left(D->dark, D->utc);
    if (h >= SUN_H0) {
        if (!set) { snprintf(buf, (size_t)sz, "SUN UP ALL DAY"); return; }
        fmt_in(set, t, sizeof t);
        snprintf(buf, (size_t)sz, "SUNSET IN %s", t);
    } else if (dark && h > DARK_H && dark < rise) {    // going down: the dark first
        fmt_in(dark, t, sizeof t);
        snprintf(buf, (size_t)sz, "DARK IN %s", t);
    } else if (rise) {
        fmt_in(rise, t, sizeof t);
        snprintf(buf, (size_t)sz, "SUNRISE IN %s", t);
    } else snprintf(buf, (size_t)sz, "NO SUNRISE TODAY");
}

static const char *moon_words(void)
{
    const float p = D->phase;
    if (p < 0.03f || p > 0.97f) return "NEW";
    if (p < 0.22f) return "WAXING";
    if (p < 0.28f) return "FIRST QTR";
    if (p < 0.47f) return "WAXING";
    if (p < 0.53f) return "FULL";
    if (p < 0.72f) return "WANING";
    if (p < 0.78f) return "LAST QTR";
    return "WANING";
}

// the bodies up now, highest first: the list's rows, and NEXT goes round them
static int up_order(int *ord)
{
    int n = 0;
    for (int i = 0; i < AST_N; i++) if (D->alt[i] >= 0) ord[n++] = i;
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0 && D->alt[ord[b]] > D->alt[ord[b - 1]]; b--) { const int t = ord[b]; ord[b] = ord[b - 1]; ord[b - 1] = t; }
    return n;
}

#define UP_HY    (DOME_LIST_Y0 - (PANEL_WIDE ? 12 : 9))   /* UP NOW's caption */
#define UP_Y0    DOME_LIST_Y0
#define UP_H     DOME_LIST_H

static void small_line(canvas_t *cv, int y, const char *s, uint32_t c)
{
    if (!gfx_touches(cv, y - 2, y + 12)) return;
    if (PANEL_WIDE) font_text_clip(cv, &FONT_SMALL, TX, y, s, c, 240, TX2 - TX);
    else micro_text(cv, TX, y + 2, s, c, 235, 1);
}

static void dome_overview(ui_t *u, canvas_t *cv)
{
    char buf[40];
    const int wide = PANEL_WIDE;
    const uint32_t now = D->utc % 86400u;
    snprintf(buf, sizeof buf, "%02u:%02u UTC", (unsigned)(now / 3600u), (unsigned)(now / 60u % 60u));
    panel_title(u, cv, "SKY", D->utc ? buf : NULL);
    if (!D->utc) {
        small_line(cv, 22, "NO CLOCK YET", C_DIM);
        small_line(cv, 36, "THE SKY COMES WITH THE TIME", C_QUIET);
        return;
    }
    if (gfx_touches(cv, 18, 34)) font_text(cv, &FONT_MEDIUM, TX, wide ? 19 : 20, daypart(), C_FOCUS, 255);
    next_sun(buf, sizeof buf);
    small_line(cv, wide ? 36 : 34, buf, C_DIM);
    snprintf(buf, sizeof buf, "MOON %d%% %s", (int)lroundf(D->lit * 100.0f), moon_words());
    small_line(cv, wide ? 49 : 43, buf, C_DIM);
    if (gfx_touches(cv, UP_HY - 3, UP_HY + 9)) {
        hud_text(cv, TX, UP_HY, "UP NOW", C_QUIET, 230);
        if (wide) {
            hud_text(cv, NEAR_ALT_R - hud_width("ALT"), UP_HY, "ALT", C_QUIET, 230);
            hud_text(cv, NEAR_DIST_R - hud_width("DIR"), UP_HY, "DIR", C_QUIET, 230);
        }
        gfx_hline(cv, TX, TX2, UP_HY + (HUD_BIG ? 9 : 7), C_QUIET, 110);
    }
    int ord[AST_N];
    const int n = up_order(ord);
    for (int k = 0; k < n; k++) {
        const int i = ord[k], y = UP_Y0 + k * UP_H;
        if (y + UP_H > BTN_Y - 2) break;
        if (!gfx_touches(cv, y - 1, y + UP_H - 2)) continue;
        if (ui_pressing(u) && u->t_hit == HIT_ROW + k) gfx_fill(cv, TX - 2, y - 1, TX2 - TX + 4, UP_H - 1, C_PRIM, 60);
        const float my = y + UP_H / 2.0f - 0.5f;
        if (i == AST_MOON) moon_pic(cv, TX + 3.0f, my, wide ? 3.6f : 3.0f, D->phase, 255);
        else gfx_disc(cv, TX + 3.0f, my, wide ? 3.0f : 2.4f, body_colour(i), 255);
        if (wide) snprintf(buf, sizeof buf, "%d\xC2\xB0", (int)lroundf(D->alt[i]));
        else snprintf(buf, sizeof buf, "%d", (int)lroundf(D->alt[i]));   // the pixel font has no degree sign
        if (wide) {
            const int ny = (UP_H - 14) / 2;
            font_text_clip(cv, &FONT_MEDIUM, TX + 10, y + ny, astro_name(i), C_FOCUS, 250, NEAR_ALT_R - 40 - (TX + 10));
            font_text(cv, &FONT_SMALL, NEAR_ALT_R - font_width(&FONT_SMALL, buf), y + ny + 3, buf, C_DIM, 240);
            const char *dir = compass8(D->az[i]);
            font_text(cv, &FONT_SMALL, NEAR_DIST_R - font_width(&FONT_SMALL, dir), y + ny + 3, dir, C_DIM, 240);
        } else {
            font_text_clip(cv, &FONT_SMALL, TX + 8, y + 1, astro_name(i), C_FOCUS, 245, TX2 - micro_width(buf, 1) - 4 - (TX + 8));
            micro_text(cv, TX2 - micro_width(buf, 1), y + 3, buf, C_DIM, 230, 1);
        }
    }
    if (!n) small_line(cv, UP_Y0 + 2, "ONLY STARS", C_DIM);
}

static void dome_buttons(ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, BTN_Y - 1, BTN_Y + BTN_H + 1)) return;
    button(cv, TX - 3, BTN_Y, BTN2_W, BTN_H, "NEXT", ui_pressing(u) && u->t_hit == HIT_BTN + 1 ? 2 : 0);
    button(cv, TX - 3 + BTN2_W + 3, BTN_Y, BTN2_W, BTN_H, "X", ui_pressing(u) && u->t_hit == HIT_BTN + 2 ? 2 : 0);
}

// the picked body's card: how high, which way, when it comes up or goes down, how bright, how far
static void dome_card(ui_t *u, canvas_t *cv, int i)
{
    char buf[40], t[16];
    const int wide = PANEL_WIDE;
    const char *kind = i == AST_SUN ? "STAR" : i == AST_MOON ? "MOON" : "PLANET";
    if (!wide) panel_title(u, cv, kind, NULL);
    else panel_title(u, cv, "SKY", kind);
    const int y0 = wide ? 52 : 46, vy = y0 + (wide ? 12 : 9);
    if (gfx_touches(cv, 19, vy + 26)) {
        font_text_clip(cv, &FONT_MEDIUM, TX, wide ? 19 : 21, astro_name(i), C_FOCUS, 255, PW - 10);
        if (i == AST_MOON) snprintf(buf, sizeof buf, "%d%% LIT, %s", (int)lroundf(D->lit * 100.0f), moon_words());
        else snprintf(buf, sizeof buf, "MAG %.1f", (double)D->b[i].mag);
        small_line(cv, wide ? 36 : 34, buf, C_DIM);
        if (wide) font_text(cv, &FONT_SMALL, TX, y0 + 1, "ALTITUDE, DEG", C_QUIET, 240);
        else micro_text(cv, TX, y0 + 2, "ALTITUDE, DEG", C_QUIET, 230, 1);
        snprintf(buf, sizeof buf, "%+d", (int)lroundf(D->alt[i]));   // the big letters have no degree sign
        font_text(cv, &FONT_LARGE, TX - 1, vy, buf, D->alt[i] >= 0 ? body_colour(i) : C_DIM, 255);
    }
    int y = y0 + (wide ? 42 : 38);
    snprintf(buf, sizeof buf, "%03d\xC2\xB0 %s", (int)lroundf(D->az[i]) % 360, compass8(D->az[i]));
    y = panel_row(cv, y, "DIR", buf, C_PRIM);
    // up, when it goes down; down, when it comes up. which is next says which it is, at the horizon too
    const int32_t rise = left(D->rise[i], D->utc), set = left(D->set[i], D->utc);
    const int up = rise && set ? set < rise : D->alt[i] >= 0, s = up ? set : rise;
    if (s) { fmt_in(s, t, sizeof t); snprintf(buf, sizeof buf, "IN %s", t); }
    else snprintf(buf, sizeof buf, up ? "UP ALL DAY" : "DOWN ALL DAY");
    y = panel_row(cv, y, up ? "SET" : "RISE", buf, C_PRIM);
    if (i == AST_MOON) snprintf(buf, sizeof buf, "%.0f KM", (double)D->b[i].dist * 6378.14);
    else snprintf(buf, sizeof buf, "%.2f AU", (double)D->b[i].dist);
    panel_row(cv, y, "DIST", buf, C_DIM);
    dome_buttons(u, cv);
}

void dome_draw(ui_t *u, canvas_t *cv)
{
    if (!D) return;
    dome_fill(cv);
    if (D->utc) {
        dome_lines(cv);
        dome_bodies(u, cv);
    }
    dome_rim(cv);
    if (!D->utc && gfx_touches(cv, (int)DOME_CY - 10, (int)DOME_CY + 10)) {
        const char *s = "NO CLOCK YET";
        font_text(cv, &FONT_SMALL, (int)DOME_CX - font_width(&FONT_SMALL, s) / 2, (int)DOME_CY - 5, s, C_DIM, 240);
    }
    if (u->dome_sel && D->utc) dome_card(u, cv, u->dome_sel - 1);
    else dome_overview(u, cv);
}

/* --- taps --- */

int dome_hit(const ui_t *u, int x, int y)
{
    if (!D) return HIT_NONE;
    if (x < PX) return HIT_SCOPE;
    if (u->dome_sel) return y >= BTN_Y - 2 ? btn_hit(x, 1) : HIT_PANEL;
    if (y >= UP_Y0 && y < BTN_Y - 2) {
        int ord[AST_N];
        const int n = up_order(ord), k = (y - UP_Y0) / UP_H;
        if (k < n) return HIT_ROW + k;
    }
    return HIT_PANEL;
}

static int pick_at(int x, int y)
{
    int best = -1;
    float bd = (float)(REACH * REACH);
    for (int i = 0; i < AST_N; i++) {
        if (D->alt[i] < 0) continue;
        const float dx = D->x[i] - x, dy = D->y[i] - y, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void dome_act(ui_t *u, int hit, int x, int y)
{
    if (!D || !D->utc) return;
    if (hit == HIT_SCOPE) {
        const int i = pick_at(x, y);
        u->dome_sel = (uint8_t)(i >= 0 && u->dome_sel != i + 1 ? i + 1 : 0);   // the picked one again: let go
        return;
    }
    int ord[AST_N];
    const int n = up_order(ord);
    if (hit >= HIT_ROW && hit < HIT_ROW + AST_N) {
        const int k = hit - HIT_ROW;
        if (k < n) u->dome_sel = (uint8_t)(ord[k] + 1);
        return;
    }
    if (u->dome_sel && (hit == HIT_BTN + 1 || hit == HIT_PANEL)) {   // NEXT: the next lower, round again
        int at = -1;
        for (int k = 0; k < n; k++) if (ord[k] == u->dome_sel - 1) at = k;
        if (n) u->dome_sel = (uint8_t)(ord[(at + 1) % n] + 1);
        return;
    }
    if (hit == HIT_BTN + 2) u->dome_sel = 0;
}

#endif
