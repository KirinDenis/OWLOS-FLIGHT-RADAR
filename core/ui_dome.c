/* ui_dome - the desk's SKY: the sky over home now, worked out on the board from its clock and home alone (astro.c),
 * no server asked. a round chart: the zenith in the middle, the horizon its rim, north up and east on the left, a
 * star chart's way: held over your head, or turned so the way you face is at the bottom, it is the sky you see. a
 * finger on the dome turns it round, so the way you face can stand at the bottom, and the board keeps it so.
 * the dome is the sky's own colour at this hour, the day's blue, the sun's glow low down at dusk and dawn, dark at
 * night, and what stands out in it is what can be seen now: by day the sun and the moon, Venus at her brightest; at
 * dusk the planets first, the faint ones as it darkens. a data screen: nothing moves on it but the sky itself.
 * the stars are stars.c's, to magnitude 4, the constellations' figures between them: bright when an eye could see them
 * now, by day a shade of the brightest, where they stand behind the blue. a tap on one lights its constellation.
 * the round glass has no panel: the dome is all of it, and what the panel says comes in a card under the zenith */
#include "ui_int.h"
#include "astro.h"
#include "stars.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_big.h"

#if UI_DESK

#define GRAD_N   64              /* the dome's colours from the zenith out, and the glows' from their middle out */
#define NECL     72              /* the ecliptic, a point each 5 degrees */
#define SUN_H0   (-0.8333f)      /* the sun's upper edge on the horizon: the air lifts it half a degree */
#define PLANET_H0 (-0.5667f)
#define DARK_H   (-18.0f)        /* the sun this low: the sky as dark as it gets */
#define REACH    (HUD_BIG ? 22 : 18)   /* how near a finger has to come to a body to pick it */
#define DAY_SLOTS 96             /* SUN's day strip: a quarter of an hour each */
#define NAMES_MAX 24             /* the constellations' names on the dome at once */

/* the dome's middle, its compass's outer ring, the right edge of what it stands in. on the big face the glass's left
 * square, where the radar has its scope, the ring as the radar's range ring: its column beside it (bigsky_draw) */
#if RADAR_BIG
#define DOME_CX  BIGR_LC
#define DOME_CY  BIGR_LC
#define DOME_SR  (((float)GFX_PH / 2.0f - (float)uu(8)) / GFX_SCALE_F)
#define DOME_PX  ((float)GFX_PH / GFX_SCALE_F)
#else
#define DOME_CX  ((float)SCX)
#define DOME_CY  ((float)SCY)
#define DOME_SR  ((float)SR)
#define DOME_PX  ((float)PX)
#endif

static float dk(void) { return (float)GFX_H / 240.0f; }
/* the horizon's ring and the picked one's, wide as k of dk: on the big face its mock's pixel and a half */
static float ring_w(float k) { return RADAR_BIG ? 1.0f : k * dk(); }
static float dome_r(void) { return DOME_SR - 15.0f * dk(); }   /* the horizon: outside it the compass's band */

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
    float    ex[NECL], ey[NECL], ealt[NECL], eaz[NECL];
    int      up;                 /* the dome turned this far for the places x, y: -1, to be placed again */
    /* the stars: the turn from their places in the sky to east, north and up here now, and where each is on the chart */
    float    turn[3][3], lst;
    int16_t  sx[STARS], sy[STARS];    /* in eighths of a pixel */
    uint8_t  sa[STARS];               /* how bright it is drawn, 0: under the horizon, or not at this hour */
    int      line_a;                  /* the figures' lines */
    struct { uint8_t con; int16_t x, y; } name[NAMES_MAX];   /* the constellations' names that found room */
    int      names;
    /* the panel's SUN and MOON: this day's, in home's own clock (the forecast's), or in UTC till it is known */
    int32_t  tz;                 /* seconds ahead of UTC */
    int      tz_ok;              /* the forecast said it */
    uint32_t day0;               /* this day's midnight, utc. 0: to be worked out again */
    uint32_t rise_t, set_t, dawn_t, dusk_t, dark_t, noon_t;   /* the sun's this day, utc. 0: not this day */
    float    noon_alt;           /* how high it stands at noon */
    int32_t  day_len, day_was;   /* seconds of daylight this day, and the day before */
    uint32_t mrise_t, mset_t;    /* the moon's this day */
    uint32_t full_t, new_t;      /* the next full moon, the next new one */
    uint32_t day_c[DAY_SLOTS];   /* the day strip: the sky's colour each quarter of an hour from midnight */
} dome_t;
static dome_t *D;                /* in the heap while SKY is on the screen: the 3.5" has no PSRAM and its map wants the room */

/* --- where on the chart: the stereographic projection, which keeps the constellations' shapes --- */

static void project(float alt, float az, float *x, float *y)
{
    float z = (90.0f - alt) * D2R * 0.5f;              // half the distance from the zenith
    if (z > 1.35f) z = 1.35f;                          // far under the horizon: no further than ~4.5 radii out
    const float r = dome_r() * tanf(z), a = (az - (float)D->up) * D2R;   // the way D->up at the top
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

/* the sky low down with the sun this high, its glow in it: the day strip's night, twilight, dawn and day */
static uint32_t sky_tone(float h)
{
    int i = 0;
    while (i < NKEY - 2 && h >= KEY[i + 1].h) i++;
    const sky_key_t *a = &KEY[i], *b = &KEY[i + 1];
    const float t = clampf((h - a->h) / (b->h - a->h), 0, 1), ga = a->ga + (b->ga - a->ga) * t;
    int c[3];
    for (int k = 0; k < 3; k++) {
        const float hz = a->hz[k] + (b->hz[k] - a->hz[k]) * t, g = a->g[k] + (b->g[k] - a->g[k]) * t;
        c[k] = (int)lroundf(hz + (g - hz) * ga);
    }
    return RGB(c[0], c[1], c[2]);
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

// how bright a planet is drawn: one no eye finds now is paler, not gone
static float seen(float mag) { return clampf((D->lim - mag) / 1.5f + 0.25f, 0.7f, 1.0f); }

/* --- the stars --- */

/* a way in the sky (stars.h) as east, north and up from here */
static void turned(int x, int y, int z, float *v)
{
    for (int r = 0; r < 3; r++) v[r] = (D->turn[r][0] * (float)x + D->turn[r][1] * (float)y + D->turn[r][2] * (float)z) * (1.0f / 32767.0f);
}

static void star_altaz(int s, float *alt, float *az)
{
    float v[3];
    turned(STAR[s].x, STAR[s].y, STAR[s].z, v);
    *alt = asinf(clampf(v[2], -1, 1)) / D2R;
    *az = atan2f(v[0], v[1]) / D2R;
    if (*az < 0) *az += 360.0f;
}

static float star_mag(int s) { return (float)STAR[s].mag20 * 0.05f; }

/* the sky's turn at this place and hour: lst degrees, the stars' places by a product, no angle worked out for any */
static void stars_turn(double lst)
{
    const float t = (float)lst * D2R, f = D->lat * D2R, st = sinf(t), ct = cosf(t), sf = sinf(f), cf = cosf(f);
    const float M[3][3] = { { -st, ct, 0 }, { -sf * ct, -sf * st, cf }, { cf * ct, cf * st, sf } };
    memcpy(D->turn, M, sizeof M);
    D->lst = (float)lst;
}

/* a way from here on the chart, as project does it: no tangent, the same stereographic dome */
static void chart(const float *v, float c, float s, float *x, float *y)
{
    if (v[2] < -0.9f) {                                // nearly under our feet: out of the way. not by the sum, which held
        *x = DOME_CX + 5.0f * dome_r();                // back near 0 brought a figure there inside the dome, drawn huge
        *y = DOME_CY;
        return;
    }
    const float f = dome_r() / (1.0f + v[2]);          // 4.4 radii out at the most
    *x = DOME_CX - (v[0] * c - v[1] * s) * f;
    *y = DOME_CY - (v[1] * c + v[0] * s) * f;
}

/* how bright star s is drawn when it is up, v2 the sine of its height: by its magnitude, what an eye sees at this hour,
 * and less low down, through the air. one that cannot be seen now is paler, the brightest only */
static int star_a(int s, float v2)
{
    const float m = star_mag(s), see = (D->lim - m) / 1.5f + 0.25f;
    float a = clampf(1.3f - 0.13f * m, 0.65f, 1.0f);
    if (see < 1.0f) a *= fmaxf(see, m < 3.2f ? 0.68f : 0.0f);
    return (int)(255.0f * a * clampf(0.7f + v2 * 2.5f, 0, 1));
}

/* seconds till star s goes up (up 1) or down through the horizon. 0: never, it is up or down all day */
static int32_t star_cross(int s, int up)
{
    const float dec = asinf(clampf((float)STAR[s].z / 32767.0f, -1, 1)), lat = D->lat * D2R;
    const float q = cosf(lat) * cosf(dec);
    if (q < 1e-4f) return 0;
    const float ch = (sinf(PLANET_H0 * D2R) - sinf(lat) * sinf(dec)) / q;
    if (ch <= -1.0f || ch >= 1.0f) return 0;
    const float h0 = acosf(ch) / D2R, ha = D->lst - atan2f((float)STAR[s].y, (float)STAR[s].x) / D2R;
    const float go = fmodf((up ? -h0 : h0) - ha + 1080.0f, 360.0f);
    return (int32_t)(go * (86400.0f / 360.9856f)) + 1;
}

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

/* --- this day's times, for the panel's SUN and MOON --- */

#define SYNODIC 29.530589        /* days from a new moon to the next */

/* the body crossing h0 going up or down in the day from day0, utc. 0: not in that day */
static uint32_t on_day(uint32_t day0, int which, float h0, int up)
{
    const int32_t s = astro_cross(which, day0, D->lat, D->lon, h0, up);
    return s > 0 && s < 86400 ? day0 + (uint32_t)s : 0;
}

/* seconds of daylight in the day from day0: rising to setting; near the poles, where it sets first, the day less
 * the night between; all of it or none when it does neither */
static int32_t daylight(uint32_t day0, float noon_alt)
{
    const uint32_t r = on_day(day0, AST_SUN, SUN_H0, 1), s = on_day(day0, AST_SUN, SUN_H0, 0);
    if (r && s) return s > r ? (int32_t)(s - r) : 86400 - (int32_t)(r - s);
    if (r) return (int32_t)(day0 + 86400u - r);
    if (s) return (int32_t)(s - day0);
    return noon_alt > SUN_H0 ? 86400 : 0;
}

/* the sun at its highest in the day from day0: on the meridian, its hour angle 0. how high then in alt */
static uint32_t noon_of(uint32_t day0, float *alt)
{
    const double d0 = astro_day(day0);
    double d = d0 + 0.5;
    astro_body_t b;
    for (int it = 0; it < 3; it++) {
        astro_body(AST_SUN, d, &b);
        d -= (fmod(astro_lst(d, D->lon) - b.ra + 540.0, 360.0) - 180.0) / 360.9856;   // its hour angle, -180..180
    }
    float az;
    astro_body(AST_SUN, d, &b);
    astro_altaz(b.ra, b.dec, D->lat, astro_lst(d, D->lon), alt, &az);
    return day0 + (uint32_t)lround((d - d0) * 86400.0);
}

/* the next moment from D->utc the moon's phase is p (0 new, 0.5 full), utc */
static uint32_t next_phase(float p)
{
    const double d0 = astro_day(D->utc);
    double t = fmod((double)p - D->phase + 1.0, 1.0) * SYNODIC;   // days on: as far as the phase has to go
    for (int it = 0; it < 4; it++) {
        astro_body_t s, m;
        astro_body(AST_SUN, d0 + t, &s);
        astro_body(AST_MOON, d0 + t, &m);
        double e = astro_moon_phase(&s, &m) - p;
        e -= floor(e + 0.5);                           // -0.5..0.5
        t -= e * SYNODIC;
    }
    if (t < 0) t += SYNODIC;                           // a moment ago: the next one
    return D->utc + (uint32_t)(t * 86400.0);
}

static void day_times(void)
{
    const uint32_t d0 = D->day0;
    D->rise_t = on_day(d0, AST_SUN, SUN_H0, 1);
    D->set_t = on_day(d0, AST_SUN, SUN_H0, 0);
    D->dawn_t = on_day(d0, AST_SUN, -6.0f, 1);         // the civil twilight: light enough to see by
    D->dusk_t = on_day(d0, AST_SUN, -6.0f, 0);
    D->dark_t = on_day(d0, AST_SUN, DARK_H, 0);
    D->noon_t = noon_of(d0, &D->noon_alt);
    D->day_len = daylight(d0, D->noon_alt);
    D->day_was = daylight(d0 - 86400u, D->noon_alt);
    D->mrise_t = on_day(d0, AST_MOON, 0, 1);           // the moon's height of crossing is its own (astro_cross)
    D->mset_t = on_day(d0, AST_MOON, 0, 0);
    D->full_t = next_phase(0.5f);
    D->new_t = next_phase(0.0f);
    for (int k = 0; k < DAY_SLOTS; k++) {              // the sun's height at the middle of each quarter hour
        const double d = astro_day(d0 + (uint32_t)k * (86400u / DAY_SLOTS) + 450u);
        astro_body_t b;
        float alt, az;
        astro_body(AST_SUN, d, &b);
        astro_altaz(b.ra, b.dec, D->lat, astro_lst(d, D->lon), &alt, &az);
        D->day_c[k] = sky_tone(alt);
    }
}

/* --- once a frame --- */

typedef struct { int x0, y0, x1, y1; } lbox_t;

static int lbox_free(const lbox_t *b, int n, lbox_t c)
{
    for (int i = 0; i < n; i++)
        if (c.x0 < b[i].x1 && b[i].x0 < c.x1 && c.y0 < b[i].y1 && b[i].y0 < c.y1) return 0;
    return 1;
}

/* where the name s goes beside a body at x, y, r its radius: right of it, else left, above, under, wherever no other is */
static lbox_t label_spot(const lbox_t *used, int nu, float x, float y, float r, const char *s)
{
    const int w = hud_width(s), h = HUD_H, g = (int)(r + 3 * dk());
    const lbox_t T[4] = {
        { (int)x + g, (int)y - h / 2, (int)x + g + w, (int)y + h / 2 + 1 },
        { (int)x - g - w, (int)y - h / 2, (int)x - g, (int)y + h / 2 + 1 },
        { (int)x - w / 2, (int)y - g - h, (int)x + w / 2, (int)y - g },
        { (int)x - w / 2, (int)y + g, (int)x + w / 2, (int)y + g + h },
    };
    const float R = dome_r() - 2.0f * dk();
    for (int t = 0; t < 4; t++) {                      // first one whole inside the dome: the rim went through a letter
        const float dx = fmaxf(fabsf((float)T[t].x0 - DOME_CX), fabsf((float)T[t].x1 - DOME_CX));
        const float dy = fmaxf(fabsf((float)T[t].y0 - DOME_CY), fabsf((float)T[t].y1 - DOME_CY));
        if (dx * dx + dy * dy < R * R && lbox_free(used, nu, T[t])) return T[t];
    }
    for (int t = 0; t < 4; t++) if ((float)T[t].x1 < DOME_PX - 2.0f && T[t].x0 > 1 && lbox_free(used, nu, T[t])) return T[t];
    return T[0];
}

static float body_r(int i)
{
    const float k = dk();
    if (i == AST_SUN) return 5.0f * k;
    if (i == AST_MOON) return 6.0f * k;
    return clampf(2.6f - 0.45f * D->b[i].mag, 1.2f, 3.6f) * k;
}

/* how much of the stars a name at b would cover: the bright ones count more */
static float covers(lbox_t b)
{
    float n = 0;
    for (int i = 0; i < STARS; i++) {
        if (!D->sa[i]) continue;
        const int x = D->sx[i] >> 3, y = D->sy[i] >> 3;
        if (x >= b.x0 - 2 && x <= b.x1 + 1 && y >= b.y0 - 2 && y <= b.y1 + 1) n += STAR[i].mag20 < 50 ? 3.0f : 1.0f;
    }
    return n;
}

/* the constellations' names: the HUD's small words; on the big face the tiny ones, its mock's. the box's top at y */
#if RADAR_BIG
#define CON_H 7
static int con_w(const char *s) { return font_width(&FONT_TINY, s); }
static void con_text(canvas_t *cv, int x, int y, const char *s, uint32_t c, int a)
{
    if (gfx_touches(cv, y - 1, y + CON_H + 1)) font_text(cv, &FONT_TINY, x, y, s, c, a);
}
#else
#define CON_H HUD_H
static int con_w(const char *s) { return hud_width(s); }
static void con_text(canvas_t *cv, int x, int y, const char *s, uint32_t c, int a) { hud_text(cv, x, y, s, c, a); }
#endif

/* the constellations' names, the best known first, each at the middle of its figure or a line off it, where it covers
 * the fewest stars: whole inside the dome, clear of the other names and of the bodies with theirs. not more of them:
 * crowded, a name stood by its neighbour's figure. the rest say theirs when one of their stars is picked */
static void place_names(float c, float s)
{
    static const float AT[5] = { 0, -1.0f, 1.0f, -1.9f, 1.9f };   // off the middle, in its own heights
    lbox_t used[NAMES_MAX + 2 * AST_N];
    const float k = dk(), R = dome_r() - 3.0f * k;
    const int h = CON_H, mx = (int)(5 * k), my = (int)(3 * k);
    int nu = 0;
    D->names = 0;
    for (int i = AST_MOON; i < AST_N; i++) {           // in dome_bodies' order: the same spots
        if (D->alt[i] >= 0) { used[nu] = label_spot(used, nu, D->x[i], D->y[i], body_r(i), astro_name(i)); nu++; }
    }
    for (int i = 0; i < AST_N; i++) {
        const int r = (int)(body_r(i) + 1.0f);
        if (D->alt[i] >= 0) used[nu++] = (lbox_t){ (int)D->x[i] - r, (int)D->y[i] - r, (int)D->x[i] + r, (int)D->y[i] + r };
    }
    const int ranks = HUD_BIG && D->lim > 2.0f ? 2 : 1;   // the 3.5" at night has the room for more
    for (int rank = 1; rank <= ranks; rank++)
        for (int i = 0; i < CONS && D->names < NAMES_MAX; i++) {
            if (CON[i].rank != rank) continue;
            float v[3], x, y;
            turned(CON[i].x, CON[i].y, CON[i].z, v);
            if (v[2] < 0.1f) continue;
            chart(v, c, s, &x, &y);
            const int w = con_w(CON[i].name);
            lbox_t best = { 0, 0, 0, 0 };
            float bc = 1e9f;
            for (int t = 0; t < 5; t++) {
                const float ty = y + AT[t] * (float)h, off = fabsf(AT[t]);
                const lbox_t b = { (int)x - w / 2, (int)ty - h / 2, (int)x - w / 2 + w, (int)ty - h / 2 + h };
                const float dx = fmaxf(fabsf((float)b.x0 - DOME_CX), fabsf((float)b.x1 - DOME_CX)), dy = fabsf(ty - DOME_CY) + (float)h * 0.5f;
                if (dx * dx + dy * dy > R * R) continue;
                if (!lbox_free(used, nu, (lbox_t){ b.x0 - mx, b.y0 - my, b.x1 + mx, b.y1 + my })) continue;
                const float cost = off + covers(b);
                if (cost < bc) { bc = cost; best = b; }
            }
            if (bc >= 1e9f) continue;
            used[nu++] = best;
            D->name[D->names].con = (uint8_t)i;
            D->name[D->names].x = (int16_t)best.x0;
            D->name[D->names++].y = (int16_t)best.y0;
        }
}

static void place_stars(void)
{
    const float c = cosf((float)D->up * D2R), s = sinf((float)D->up * D2R);
    for (int i = 0; i < STARS; i++) {
        float v[3], x, y;
        turned(STAR[i].x, STAR[i].y, STAR[i].z, v);
        chart(v, c, s, &x, &y);
        D->sx[i] = (int16_t)lroundf(x * 8.0f);
        D->sy[i] = (int16_t)lroundf(y * 8.0f);
        D->sa[i] = v[2] > 0 ? (uint8_t)star_a(i, v[2]) : 0;
    }
    D->line_a = (int)(120.0f + 40.0f * clampf((D->lim + 1.0f) / 5.0f, 0, 1));
    place_names(c, s);
}

/* where each thing stands on the chart with the way up at its top */
static void place(int up)
{
    D->up = up;
    for (int i = 0; i < AST_N; i++) project(D->alt[i], D->az[i], &D->x[i], &D->y[i]);
    for (int i = 0; i < NECL; i++) project(D->ealt[i], D->eaz[i], &D->ex[i], &D->ey[i]);
    D->gsx = (int)lroundf(D->x[AST_SUN]);
    D->gsy = (int)lroundf(D->y[AST_SUN]);
    D->gmx = (int)lroundf(D->x[AST_MOON]);
    D->gmy = (int)lroundf(D->y[AST_MOON]);
    place_stars();
}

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
    if (!D->utc || moved || (uint32_t)(utc - D->utc) >= 10u) {   // the sky turns a degree in 4 minutes
        D->utc = utc;
        D->lat = u->cfg.lat;
        D->lon = u->cfg.lon;
        const double d = astro_day(utc), lst = astro_lst(d, D->lon);
        for (int i = 0; i < AST_N; i++) {
            astro_body(i, d, &D->b[i]);
            astro_altaz(D->b[i].ra, D->b[i].dec, D->lat, lst, &D->alt[i], &D->az[i]);
            if (i == AST_MOON) D->alt[i] = astro_moon_topo(D->alt[i], D->b[i].dist);
        }
        D->sun_up = fmod(lst - D->b[AST_SUN].ra + 720.0, 360.0) > 180.0;   // its hour angle: before noon
        D->phase = astro_moon_phase(&D->b[AST_SUN], &D->b[AST_MOON]);
        D->lit = (1.0f - cosf(D->phase * 360.0f * D2R)) * 0.5f;
        D->lim = limit_mag(D->alt[AST_SUN]);
        stars_turn(lst);
        sky_colours(D->alt[AST_SUN]);
        const float eps = (23.4393f - 3.563e-7f * (float)d) * D2R;   // the ecliptic, the sun's way round the sky
        for (int i = 0; i < NECL; i++) {
            const float l = (float)i * (360.0f / NECL) * D2R;
            const float ra = atan2f(sinf(l) * cosf(eps), cosf(l)) / D2R, dec = asinf(sinf(eps) * sinf(l)) / D2R;
            astro_altaz(ra, dec, D->lat, lst, &D->ealt[i], &D->eaz[i]);
        }
        if (moved || !D->ev_utc || (uint32_t)(utc - D->ev_utc) >= 60u) events(utc);
        if (moved) D->day0 = 0;
        D->up = -1;
    }
    // this day's times: a new day, home's clock known now, or a full or a new moon gone by
    const int32_t tz = u->wx ? (int32_t)u->wx->utc_min * 60 : 0;
    const int tz_ok = u->wx != NULL;
    const int64_t loc = (int64_t)D->utc + tz;
    const uint32_t day0 = (uint32_t)(loc - loc % 86400 - tz);
    if (day0 != D->day0 || tz != D->tz || tz_ok != D->tz_ok || D->utc >= D->full_t || D->utc >= D->new_t) {
        D->tz = tz;
        D->tz_ok = tz_ok;
        D->day0 = day0;
        day_times();
    }
    if (D->up != u->dome_up) place(u->dome_up);        // a finger turns the dome: only the places again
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

// the dome itself, pixel by pixel: the sky's colour from the zenith out, the sun's glow, the moon's. in the glass's
// pixels: on the 5" and 7" boards the middles, the reaches and the tables' steps are scaled to them first
static void dome_fill(canvas_t *cv)
{
    const float R = dome_r();
#if GFX_SCALED
    const float s = GFX_SCALE_F, ss = s * s, Rg = R * s;
    const int cx = (int)lroundf(GFX_PX((float)(int)DOME_CX)), cy = (int)lroundf(GFX_PX((float)(int)DOME_CY)), R2 = (int)(Rg * Rg);
    const int gsx = (int)lroundf(GFX_PX((float)D->gsx)), gsy = (int)lroundf(GFX_PX((float)D->gsy));
    const int gmx = (int)lroundf(GFX_PX((float)D->gmx)), gmy = (int)lroundf(GFX_PX((float)D->gmy));
    const uint32_t gscale = (uint32_t)(65536.0f * (GRAD_N - 1) / (Rg * Rg));
    const uint32_t slim = (uint32_t)((float)D->slim * ss), sscale = (uint32_t)((float)D->sscale / ss);
    const uint32_t mlim = (uint32_t)((float)D->mlim * ss), mscale = (uint32_t)((float)D->mscale / ss);
#else
    const int cx = (int)DOME_CX, cy = (int)DOME_CY, R2 = (int)(R * R);
    const int gsx = D->gsx, gsy = D->gsy, gmx = D->gmx, gmy = D->gmy;
    const uint32_t gscale = D->gscale, slim = D->slim, sscale = D->sscale, mlim = D->mlim, mscale = D->mscale;
#endif
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r, dy = y - cy;
        if (dy * dy >= R2) continue;
        const int hw = (int)sqrtf((float)(R2 - dy * dy));
        uint32_t *row = gfx_row(cv, y);
        const int sdy = y - gsy, mdy = y - gmy;
        const uint32_t sdy2 = (uint32_t)(sdy * sdy), mdy2 = (uint32_t)(mdy * mdy);
        const int x0 = cx - hw < 0 ? 0 : cx - hw, x1 = cx + hw >= GFX_PW ? GFX_PW - 1 : cx + hw;
        for (int x = x0; x <= x1; x++) {
            const int dx = x - cx;
            uint32_t i = ((uint32_t)(dx * dx + dy * dy) * gscale) >> 16;
            uint32_t c = D->grad[i < GRAD_N ? i : GRAD_N - 1];
            const int sdx = x - gsx;
            const uint32_t s2 = (uint32_t)(sdx * sdx) + sdy2;
            if (s2 < slim) c = gfx_add(c, D->sglow[(s2 * sscale) >> 16]);
            if (D->moon_glow) {
                const int mdx = x - gmx;
                const uint32_t m2 = (uint32_t)(mdx * mdx) + mdy2;
                if (m2 < mlim) c = gfx_add(c, D->mglow[(m2 * mscale) >> 16]);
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

// the compass round the horizon: ticks each 10 degrees, N E S W, the way up at the top
static void dome_rim(canvas_t *cv, int up)
{
    const float k = dk(), R = dome_r(), cx = DOME_CX, cy = DOME_CY, Ro = DOME_SR;
    gfx_ring(cv, cx, cy, R, ring_w(1.4f), C_PRIM, 210);
    gfx_ring(cv, cx, cy, Ro, 1.0f, C_QUIET, 150);
    for (int a = 10; a < 360; a += 10) {
        if (a % 90 == 0) continue;
        const float t = (float)(a - up) * D2R;
        const float s = sinf(t), c = cosf(t), r0 = R + 2.0f * k, len = (a % 30 == 0 ? 4.5f : 2.5f) * k;
        gfx_line(cv, cx - s * r0, cy - c * r0, cx - s * (r0 + len), cy - c * (r0 + len), 1.0f, C_PRIM, a % 30 ? 110 : 170);
    }
    static const char *const W[4] = { "N", "E", "S", "W" };
    const float rl = R + 9.5f * k;                     // beyond the marks of the sun and the moon under the horizon
    for (int q = 0; q < 4; q++) {
        const float a = (float)(q * 90 - up) * D2R, x = cx - sinf(a) * rl, y = cy - cosf(a) * rl;
        const int w = font_width(&FONT_SMALL, W[q]), h = FONT_LINE_H(&FONT_SMALL);
        if (!gfx_touches(cv, (int)y - h, (int)y + h)) continue;
        font_text(cv, &FONT_SMALL, (int)lroundf(x - w / 2.0f), (int)lroundf(y - h / 2.0f), W[q], q == 0 ? C_FOCUS : C_PRIM, 245);
    }
}

static uint32_t star_colour(int s)
{
    static const uint32_t C[5] = { RGB(188, 208, 255), RGB(232, 238, 255), RGB(255, 246, 222), RGB(255, 220, 176), RGB(255, 190, 148) };
    return C[STAR[s].hue < 5 ? STAR[s].hue : 1];
}

static float star_r(int s) { return clampf(2.3f - 0.42f * star_mag(s), 0.75f, 2.8f) * dk(); }

#define C_STARS RGB(176, 194, 222)   /* the constellations' names: paler than the planets', light enough for the panel by day */

/* what a star is called: its own name, else its letter or its number in its constellation */
static void star_title(int s, char *buf, int sz)
{
    for (int i = 0; i < STAR_NAMES; i++)
        if (STAR_NAME[i].star == s) { snprintf(buf, (size_t)sz, "%s", STAR_NAME[i].name); return; }
    if (STAR[s].greek) snprintf(buf, (size_t)sz, "%s", STAR_GREEK[STAR[s].greek - 1]);
    else if (STAR[s].flam) snprintf(buf, (size_t)sz, "STAR %d", STAR[s].flam);
    else snprintf(buf, (size_t)sz, "STAR");
}

// a line of a figure: its ends short of the stars, so they stand free, and cut at the horizon
static void figure_line(canvas_t *cv, int a, int b, uint32_t c, int al)
{
    const int s0 = gfx_lrow0(cv) * 8 - 16, s1 = (gfx_lrow1(cv) + 1) * 8 + 16;   // the layout's rows, 1/8 px
    if ((D->sy[a] < s0 && D->sy[b] < s0) || (D->sy[a] > s1 && D->sy[b] > s1)) return;
    const float R = dome_r();
    float x0 = (float)D->sx[a] * 0.125f - DOME_CX, y0 = (float)D->sy[a] * 0.125f - DOME_CY;
    float x1 = (float)D->sx[b] * 0.125f - DOME_CX, y1 = (float)D->sy[b] * 0.125f - DOME_CY;
    const int in0 = x0 * x0 + y0 * y0 < R * R, in1 = x1 * x1 + y1 * y1 < R * R;
    if (!in0 && !in1) return;
    const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    if (len < 1.5f) return;
    const float g0 = fminf(star_r(a) + 1.5f * dk(), len * 0.22f), g1 = fminf(star_r(b) + 1.5f * dk(), len * 0.22f);
    float t0 = g0 / len, t1 = 1.0f - g1 / len;
    if (!in0 || !in1) {                                // where it goes through the horizon
        const float B = x0 * dx + y0 * dy, A = dx * dx + dy * dy, C = x0 * x0 + y0 * y0 - R * R, q = sqrtf(fmaxf(B * B - A * C, 0));
        if (!in0) t0 = fmaxf(t0, (-B - q) / A);
        else t1 = fminf(t1, (-B + q) / A);
        if (t1 <= t0) return;
    }
    gfx_line(cv, DOME_CX + x0 + dx * t0, DOME_CY + y0 + dy * t0, DOME_CX + x0 + dx * t1, DOME_CY + y0 + dy * t1, 1.0f, c, al);
}

// the stars, the figures under them, the constellations' names. the picked star's figure lit, its name with it
static void dome_stars(ui_t *u, canvas_t *cv)
{
    const int sel = u->dome_sel > AST_N ? u->dome_sel - 1 - AST_N : -1, lit = sel >= 0 ? STAR[sel].con : -1;
    const uint32_t ink = gfx_mix(C_PRIM, C_FOCUS, (uint32_t)(170.0f * clampf((2.0f - D->lim) / 5.8f, 0, 1)));   // the lines: paler on the blue of the day
    for (int i = 0; i < CONS; i++)
        for (int l = CON[i].line0; l < CON[i].line0 + CON[i].lines; l++)
            figure_line(cv, STAR_LINE[l][0], STAR_LINE[l][1], i == lit ? C_FOCUS : ink, i == lit ? 240 : D->line_a);
    const int s0 = gfx_lrow0(cv) * 8 - 64, s1 = (gfx_lrow1(cv) + 1) * 8 + 64;
    for (int i = 0; i < STARS; i++) {
        if (!D->sa[i] || D->sy[i] < s0 || D->sy[i] > s1) continue;
        const float x = (float)D->sx[i] * 0.125f, y = (float)D->sy[i] * 0.125f, r = star_r(i);
        const uint32_t c = star_colour(i);
        const int a = STAR[i].con == lit && D->sa[i] < 200 ? 200 : D->sa[i];
        if (r < 0.95f) { gfx_dot(cv, x, y, c, a); continue; }
        if (STAR[i].mag20 < 30 && a > 190) gfx_glow(cv, x, y, r * 2.6f, c, a * 50 / 255);
        gfx_disc(cv, x, y, r, c, a);
    }
    lbox_t own = { 0, 0, 0, 0 };                       // the picked star's name, dome_bodies': the others make way for it
    if (sel >= 0) {
        char buf[40];
        star_title(sel, buf, sizeof buf);
        own = label_spot(NULL, 0, (float)D->sx[sel] * 0.125f, (float)D->sy[sel] * 0.125f, star_r(sel) + 4 * dk(), buf);
    }
    for (int i = 0; i < D->names; i++) {
        const int con = D->name[i].con, x = D->name[i].x, y = D->name[i].y;
        if (!gfx_touches(cv, y - 3, y + CON_H + 3)) continue;
        if (sel >= 0 && !lbox_free(&own, 1, (lbox_t){ x - 2, y - 1, x + con_w(CON[con].name) + 2, y + CON_H + 1 })) continue;
        con_text(cv, x, y, CON[con].name, con == lit ? C_FOCUS : C_STARS, con == lit ? 255 : D->line_a + 90);
    }
}

// a name beside what it is of
static void label(canvas_t *cv, lbox_t *used, int *nu, float x, float y, float r, const char *s, int a)
{
    const lbox_t b = label_spot(used, *nu, x, y, r, s);
    if (*nu < AST_N + 2) used[(*nu)++] = b;
#if RADAR_BIG
    if (gfx_touches(cv, b.y0 - 4, b.y0 + HUD_H + 2)) {   // a dark rim round it, as the mock's: the glows under it
        static const int8_t O[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 0, 1 }, { 1, 1 } };
        for (int k = 0; k < 8; k++) font_text(cv, &FONT_SMALL, b.x0 + O[k][0], b.y0 - 3 + O[k][1], s, C_BG0, al(0.7f));
    }
#endif
    hud_text(cv, b.x0, b.y0, s, C_PRIM, a);
}

// on the dome: the sun while its upper edge is, the others by their middle
static int body_up(int i) { return D->alt[i] >= (i == AST_SUN ? -1.0f : 0.0f); }

static void dome_bodies(ui_t *u, canvas_t *cv)
{
    const float k = dk(), R = dome_r();
    lbox_t used[AST_N + 2];
    int nu = 0;
    const float ph = cosf((float)D->up * D2R) < 0 ? 1.0f - D->phase : D->phase;   // lit toward the sun: with south at the top on the left
    // under the horizon the sun and the moon wait on its rim, dim: where they will come up, where the dusk glows from
    for (int i = AST_SUN; i <= AST_MOON; i++) {
        if (body_up(i) || (i == AST_SUN && D->alt[i] < DARK_H)) continue;
        const float a = (D->az[i] - (float)D->up) * D2R, rr = R + 4.0f * k, x = DOME_CX - sinf(a) * rr, y = DOME_CY - cosf(a) * rr;
        if (i == AST_SUN) gfx_ring(cv, x, y, 2.2f * k, 1.2f, body_colour(i), 170);
        else moon_pic(cv, x, y, 2.4f * k, ph, 150);
    }
    if (body_up(AST_SUN)) {                            // the sun: its own glow over the sky's
        const float lowish = clampf(1.0f - D->alt[AST_SUN] / 20.0f, 0.3f, 1);   // high up it is white on the blue
        gfx_glow(cv, D->x[AST_SUN], D->y[AST_SUN], 12 * k, RGB(255, 225, 150), (int)(130 * lowish));
        gfx_disc(cv, D->x[AST_SUN], D->y[AST_SUN], body_r(AST_SUN), body_colour(AST_SUN), 255);
    }
    for (int i = AST_MERCURY; i < AST_N; i++) {        // the planets, as bright as they can be seen now
        if (D->alt[i] < 0) continue;
        const float a = seen(D->b[i].mag), r = body_r(i);
        if (a > 0.75f) gfx_glow(cv, D->x[i], D->y[i], r * 3.0f, body_colour(i), (int)(60 * a));
        gfx_disc(cv, D->x[i], D->y[i], r, body_colour(i), (int)(255 * a));
    }
    if (D->alt[AST_MOON] >= 0) moon_pic(cv, D->x[AST_MOON], D->y[AST_MOON], body_r(AST_MOON), ph, 255);
    const int star = u->dome_sel > AST_N ? u->dome_sel - 1 - AST_N : -1;
    if (star >= 0) {                                   // the picked one: a ring round it
        const float x = (float)D->sx[star] * 0.125f, y = (float)D->sy[star] * 0.125f, dx = x - DOME_CX, dy = y - DOME_CY;
        if (dx * dx + dy * dy < R * R) {
            char buf[40];
            star_title(star, buf, sizeof buf);
            gfx_ring(cv, x, y, star_r(star) + 4 * k, ring_w(1.3f), C_FOCUS, 240);
            label(cv, used, &nu, x, y, star_r(star) + 4 * k, buf, 255);
        }
    } else if (u->dome_sel) {
        const int i = u->dome_sel - 1;
        if (body_up(i)) gfx_ring(cv, D->x[i], D->y[i], body_r(i) + 5 * k, ring_w(1.3f), C_FOCUS, 240);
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

#if RADAR_ROUND
#define UP_ROWS  12              /* the round glass has no list: its card's NEXT goes round as many */
#elif RADAR_BIG
#define UP_ROWS  6               /* the big face's UP NOW (its NEXT goes further, bigsky_act) */
#else
#define UP_HY    (DOME_LIST_Y0 - (PANEL_WIDE ? 12 : 9))   /* UP NOW's caption */
#define UP_Y0    DOME_LIST_Y0
#define UP_H     DOME_LIST_H
#define UP_ROWS  ((BTN_Y - 2 - UP_Y0) / UP_H)
#endif
#define UP_MAX   (AST_N + 16)

// what is up now, the list's rows, and NEXT goes round them: the bodies, highest first, then as many of the stars an
// eye can see now as there are rows left, the brightest first, those with a name. a star is AST_N and its number
static int up_list(int *ord, int rows)
{
    int n = 0;
    for (int i = 0; i < AST_N; i++) if (body_up(i)) ord[n++] = i;
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0 && D->alt[ord[b]] > D->alt[ord[b - 1]]; b--) { const int t = ord[b]; ord[b] = ord[b - 1]; ord[b - 1] = t; }
    for (int k = 0; k < STAR_NAMES && n < rows && n < UP_MAX; k++) {
        const int s = STAR_NAME[k].star;
        if (star_mag(s) > D->lim) break;               // the rest are fainter
        if (D->sa[s]) ord[n++] = AST_N + s;
    }
    return n;
}

static int up_order(int *ord) { return up_list(ord, UP_ROWS); }

static void id_altaz(int id, float *alt, float *az)
{
    if (id >= AST_N) { star_altaz(id - AST_N, alt, az); return; }
    *alt = D->alt[id];
    *az = D->az[id];
}

#if !RADAR_ROUND && !RADAR_BIG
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
    const int64_t now = ((int64_t)D->utc + D->tz) % 86400;   // home's clock once the forecast has said it
    snprintf(buf, sizeof buf, D->tz_ok ? "%02d:%02d" : "%02d:%02d UTC", (int)(now / 3600), (int)(now / 60 % 60));
    panel_title(u, cv, "SKY", D->utc ? buf : NULL);
    if (!D->utc) {
        small_line(cv, 22, "NO CLOCK YET", C_DIM);
        small_line(cv, 36, wide ? "THE SKY COMES WITH THE TIME" : "IT NEEDS THE TIME", C_QUIET);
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
    int ord[UP_MAX];
    const int n = up_order(ord);
    for (int k = 0; k < n; k++) {
        const int i = ord[k], y = UP_Y0 + k * UP_H;
        if (y + UP_H > BTN_Y - 2) break;
        if (!gfx_touches(cv, y - 1, y + UP_H - 2)) continue;
        if (ui_pressing(u) && u->t_hit == HIT_ROW + k) gfx_fill(cv, TX - 2, y - 1, TX2 - TX + 4, UP_H - 1, C_PRIM, 60);
        const float my = y + UP_H / 2.0f - 0.5f;
        float alt, az;
        char name[40];
        id_altaz(i, &alt, &az);
        if (i >= AST_N) star_title(i - AST_N, name, sizeof name);
        else snprintf(name, sizeof name, "%s", astro_name(i));
        if (i == AST_MOON) moon_pic(cv, TX + 3.0f, my, wide ? 3.6f : 3.0f, moon_side(u, D->phase), 255);
        else if (i >= AST_N) gfx_disc(cv, TX + 3.0f, my, wide ? 1.8f : 1.4f, star_colour(i - AST_N), 255);
        else gfx_disc(cv, TX + 3.0f, my, wide ? 3.0f : 2.4f, body_colour(i), 255);
        if (wide) snprintf(buf, sizeof buf, "%d\xC2\xB0", (int)lroundf(alt));
        else snprintf(buf, sizeof buf, "%d", (int)lroundf(alt));   // the pixel font has no degree sign
        if (wide) {
            const int ny = (UP_H - 14) / 2;
            font_text_clip(cv, &FONT_MEDIUM, TX + 10, y + ny, name, i < AST_N ? C_FOCUS : C_PRIM, 250, NEAR_ALT_R - 26 - (TX + 10));
            font_text(cv, &FONT_SMALL, NEAR_ALT_R - font_width(&FONT_SMALL, buf), y + ny + 3, buf, C_DIM, 240);
            const char *dir = compass8(az);
            font_text(cv, &FONT_SMALL, NEAR_DIST_R - font_width(&FONT_SMALL, dir), y + ny + 3, dir, C_DIM, 240);
        } else {
            font_text_clip(cv, &FONT_SMALL, TX + 8, y + 1, name, i < AST_N ? C_FOCUS : C_PRIM, 245, TX2 - micro_width(buf, 1) - 4 - (TX + 8));
            micro_text(cv, TX2 - micro_width(buf, 1), y + 3, buf, C_DIM, 230, 1);
        }
    }
    if (!n) small_line(cv, UP_Y0 + 2, "NOTHING YET", C_DIM);
}
#endif

/* --- the panel's SUN and MOON: this day's times --- */

/* a time of this day as home's clock says it, to the nearest minute. --:-- not this day */
static void fmt_clock(uint32_t t, char *buf, int sz)
{
    if (!t) { snprintf(buf, (size_t)sz, "--:--"); return; }
    const int64_t s = ((int64_t)t + D->tz + 30) % 86400;
    snprintf(buf, (size_t)sz, "%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60));
}

#if !RADAR_BIG
static void fmt_date(uint32_t t, char *buf, int sz)
{
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    int y, m, d;
    civil_date(((int64_t)t + D->tz) / 86400, &y, &m, &d);
    snprintf(buf, (size_t)sz, "%s %d", MON[(m + 11) % 12], d);
}
#endif

#if !RADAR_ROUND && !RADAR_BIG
/* a page's title: its name, and the day it tells of, UTC's until home's clock is known */
static void page_title(ui_t *u, canvas_t *cv, const char *name)
{
    char d[16], t[24];
    fmt_date(D->utc, d, sizeof d);
    snprintf(t, sizeof t, D->tz_ok ? "%s" : "%s UTC", d);
    panel_title(u, cv, name, t);
}

/* a time of this day in its row: bright still to come, dim gone by, quiet when it does not come */
static int time_row(canvas_t *cv, int y, const char *key, uint32_t t)
{
    char buf[16];
    fmt_clock(t, buf, sizeof buf);
    return panel_row(cv, y, key, buf, !t ? C_QUIET : t > D->utc ? C_PRIM : C_DIM);
}

/* a full or a new moon: its day, TODAY, and the hour where the row has the room */
static int phase_row(canvas_t *cv, int y, const char *key, uint32_t t)
{
    char d[16], c[16], buf[32];
    const int today = ((int64_t)t + D->tz) / 86400 == ((int64_t)D->utc + D->tz) / 86400;
    if (today) snprintf(d, sizeof d, "TODAY");
    else fmt_date(t, d, sizeof d);
    fmt_clock(t, c, sizeof c);
    snprintf(buf, sizeof buf, "%s %s", d, c);
    const font_t *f = PANEL_WIDE ? &FONT_MEDIUM : &FONT_SMALL;
    return panel_row(cv, y, key, font_width(f, buf) <= TX2 - TX - PROW_KEY ? buf : d, today ? C_FOCUS : C_PRIM);
}

/* the day from midnight to midnight in the sky's colours, the hours 6, 12 and 18 marked and now */
static void day_strip(canvas_t *cv, int y)
{
    const int h = PANEL_WIDE ? 12 : 8, x0 = TX, w = TX2 - TX;
    if (!gfx_touches(cv, y - 2, y + h + (HUD_BIG ? 16 : 11))) return;
    for (int k = 0; k < DAY_SLOTS; k++) {
        const int a = x0 + k * w / DAY_SLOTS, b = x0 + (k + 1) * w / DAY_SLOTS;
        gfx_fill(cv, a, y, b - a, h, D->day_c[k], 255);
    }
    gfx_hline(cv, x0 - 1, x0 + w, y - 1, C_QUIET, 160);  // a frame: the night's ends are as dark as the panel
    gfx_hline(cv, x0 - 1, x0 + w, y + h, C_QUIET, 160);
    gfx_fill(cv, x0 - 1, y, 1, h, C_QUIET, 160);
    gfx_fill(cv, x0 + w, y, 1, h, C_QUIET, 160);
    static const char *const H[3] = { "6", "12", "18" };
    for (int q = 1; q < 4; q++) {
        const int x = x0 + q * w / 4;
        gfx_fill(cv, x, y + h + 1, 1, 2, C_QUIET, 200);
        hud_text(cv, x - hud_width(H[q - 1]) / 2, y + h + (HUD_BIG ? 7 : 5), H[q - 1], C_DIM, 220);
    }
    const int nx = x0 + (int)((int64_t)(D->utc - D->day0) * w / 86400);   // now
    gfx_fill(cv, nx - 1, y - 3, 2, h + 6, C_FOCUS, 255);
}

// SUN: this day's rising and setting, how long it is and how much longer than the day before, noon, the twilights
static void dome_sun(ui_t *u, canvas_t *cv)
{
    char buf[32], ch[12];
    page_title(u, cv, "SUN");
    int y = PANEL_WIDE ? 22 : 20;
    y = time_row(cv, y, "RISE", D->rise_t);
    y = time_row(cv, y, "SET", D->set_t);
    const int32_t dv = D->day_len - D->day_was;        // longer than the day before by this, or shorter
    if (dv > -60 && dv < 60) snprintf(ch, sizeof ch, "%+dS", (int)dv);
    else snprintf(ch, sizeof ch, "%+dM", (int)((dv + (dv > 0 ? 30 : -30)) / 60));
    const int mins = (D->day_len + 30) / 60;
    if (D->day_len >= 86400) snprintf(buf, sizeof buf, "ALL DAY");
    else if (D->day_len <= 0) snprintf(buf, sizeof buf, "NO SUN");
    else snprintf(buf, sizeof buf, PANEL_WIDE ? "%dH %02dM  %s" : "%dH%02dM %s", mins / 60, mins % 60, ch);
    y = panel_row(cv, y, "DAY", buf, C_PRIM);
    fmt_clock(D->noon_t, buf, sizeof buf);
    snprintf(buf + strlen(buf), sizeof buf - strlen(buf), PANEL_WIDE ? "  %d\xC2\xB0" : " %d\xC2\xB0", (int)lroundf(D->noon_alt));
    y = panel_row(cv, y, "NOON", buf, D->noon_t > D->utc ? C_PRIM : C_DIM);
    y = time_row(cv, y, "DAWN", D->dawn_t);
    y = time_row(cv, y, "DUSK", D->dusk_t);
    y = time_row(cv, y, "DARK", D->dark_t);
    day_strip(cv, y + (PANEL_WIDE ? 8 : 6));
}

// MOON: its phase and its age, when it rises and sets this day, the next full and new moons
static void dome_moon(ui_t *u, canvas_t *cv)
{
    char buf[24];
    const int wide = PANEL_WIDE;
    page_title(u, cv, "MOON");
    // the phase in big letters, as NOW's part of the day
    if (gfx_touches(cv, 18, 36)) font_text(cv, &FONT_MEDIUM, TX, wide ? 19 : 20, moon_words(), C_FOCUS, 255);
    int y = wide ? 42 : 37;
    snprintf(buf, sizeof buf, "%d%%", (int)lroundf(D->lit * 100.0f));
    y = panel_row(cv, y, "LIT", buf, C_PRIM);
    const int age = (int)lround(D->phase * SYNODIC);
    snprintf(buf, sizeof buf, age == 1 ? "%d DAY" : "%d DAYS", age);
    y = panel_row(cv, y, "AGE", buf, C_PRIM);
    y = time_row(cv, y, "RISE", D->mrise_t);
    y = time_row(cv, y, "SET", D->mset_t);
    y = phase_row(cv, y, "FULL", D->full_t);
    y = phase_row(cv, y, "NEW", D->new_t);
    // the moon as it is, big, in the room under the rows
    const float room = (float)(BTN_Y - y), r = fminf(fminf(room / 2.0f - 8.0f, (TX2 - TX) / 2.0f - 6.0f), wide ? 34.0f : 26.0f);
    if (r >= 8.0f) moon_pic(cv, (TX + TX2) / 2.0f, (float)y + room / 2.0f, r, moon_side(u, D->phase), 255);
}

#endif

#if !RADAR_BIG
// NOW, SUN, MOON: the panel's pages, the one shown lit
static const char *const PAGE_NAME[3] = { "NOW", "SUN", "MOON" };
#endif

#if !RADAR_ROUND && !RADAR_BIG
static void page_buttons(ui_t *u, canvas_t *cv)
{
    const char *const *L = PAGE_NAME;
    if (RADAR_EPAPER || !gfx_touches(cv, BTN_Y - 1, BTN_Y + BTN_H + 1)) return;   // paper: the keys' strip says them
    for (int i = 0; i < 3; i++)
        button(cv, TX - 3 + i * (BTN_W + 3), BTN_Y, BTN_W, BTN_H, L[i],
               ui_pressing(u) && u->t_hit == HIT_BTN + i ? 2 : u->dome_page == i ? 1 : 0);
}

static void dome_buttons(ui_t *u, canvas_t *cv)
{
    if (RADAR_EPAPER || !gfx_touches(cv, BTN_Y - 1, BTN_Y + BTN_H + 1)) return;
    button(cv, TX - 3, BTN_Y, BTN2_W, BTN_H, "NEXT", ui_pressing(u) && u->t_hit == HIT_BTN + 1 ? 2 : 0);
    button(cv, TX - 3 + BTN2_W + 3, BTN_Y, BTN2_W, BTN_H, "X", ui_pressing(u) && u->t_hit == HIT_BTN + 2 ? 2 : 0);
}

// the picked one's card: how high, which way, when it comes up or goes down, how bright, how far a body is, a star's
// constellation
static void dome_card(ui_t *u, canvas_t *cv, int i)
{
    char buf[40], t[16], name[40];
    const int wide = PANEL_WIDE, star = i >= AST_N ? i - AST_N : -1;
    const char *kind = star >= 0 || i == AST_SUN ? "STAR" : i == AST_MOON ? "MOON" : "PLANET";
    float alt, az;
    id_altaz(i, &alt, &az);
    if (star >= 0) star_title(star, name, sizeof name);
    else snprintf(name, sizeof name, "%s", astro_name(i));
    if (!wide) panel_title(u, cv, kind, NULL);
    else panel_title(u, cv, "SKY", kind);
    const int y0 = wide ? 52 : 46, vy = y0 + (wide ? 12 : 9);
    if (gfx_touches(cv, 19, vy + 26)) {
        font_text_clip(cv, &FONT_MEDIUM, TX, wide ? 19 : 21, name, C_FOCUS, 255, PW - 10);
        if (star >= 0) snprintf(buf, sizeof buf, "IN %s", CON[STAR[star].con].name);
        else if (i == AST_MOON) snprintf(buf, sizeof buf, "%d%% LIT, %s", (int)lroundf(D->lit * 100.0f), moon_words());
        else snprintf(buf, sizeof buf, "MAG %.1f", (double)D->b[i].mag);
        small_line(cv, wide ? 36 : 34, buf, C_DIM);
        if (wide) font_text(cv, &FONT_SMALL, TX, y0 + 1, "ALTITUDE, DEG", C_QUIET, 240);
        else micro_text(cv, TX, y0 + 2, "ALTITUDE, DEG", C_QUIET, 230, 1);
        snprintf(buf, sizeof buf, "%+d", (int)lroundf(alt));   // the big letters have no degree sign
        font_text(cv, &FONT_LARGE, TX - 1, vy, buf, alt < 0 ? C_DIM : star >= 0 ? star_colour(star) : body_colour(i), 255);
    }
    int y = y0 + (wide ? 42 : 38);
    snprintf(buf, sizeof buf, "%03d\xC2\xB0 %s", (int)lroundf(az) % 360, compass8(az));
    y = panel_row(cv, y, "DIR", buf, C_PRIM);
    // up, when it goes down; down, when it comes up. which is next says which it is, at the horizon too
    const int32_t rise = star >= 0 ? star_cross(star, 1) : left(D->rise[i], D->utc);
    const int32_t set = star >= 0 ? star_cross(star, 0) : left(D->set[i], D->utc);
    const int up = rise && set ? set < rise : alt >= 0, s = up ? set : rise;
    if (s) { fmt_in(s, t, sizeof t); snprintf(buf, sizeof buf, "IN %s", t); }
    else if (star >= 0) snprintf(buf, sizeof buf, "NEVER");   // round the pole, up at every hour of the year
    else snprintf(buf, sizeof buf, up ? "UP ALL DAY" : "DOWN ALL DAY");
    y = panel_row(cv, y, up ? "SET" : "RISE", buf, C_PRIM);
    if (star >= 0) {
        snprintf(buf, sizeof buf, "%.1f", (double)star_mag(star));
        panel_row(cv, y, "MAG", buf, C_DIM);
        dome_buttons(u, cv);
        return;
    }
    if (i == AST_MOON) snprintf(buf, sizeof buf, "%.0f KM", (double)D->b[i].dist * 6378.14);
    else snprintf(buf, sizeof buf, "%.2f AU", (double)D->b[i].dist);
    panel_row(cv, y, "DIST", buf, C_DIM);
    dome_buttons(u, cv);
}

/* --- the corners: which way is up, and how a finger turns it, as the radar's --- */

#define CORNER_L   (HUD_BIG ? 14 : 11)
#define CORNER_TOP (HUD_BIG ? 10 : 9)
#define CORNER_BOT (GFX_H - (HUD_BIG ? 17 : 15))

/* words in a corner left of the dome, clear of its compass's ring, or not at all */
static void corner_words(canvas_t *cv, int y, const char *s, uint32_t c, int a)
{
    const int x0 = CORNER_L, x1 = x0 + hud_width(s), y0 = y - (HUD_BIG ? 3 : 0), y1 = y + (HUD_BIG ? 8 : 5);
    if (!gfx_touches(cv, y0, y1)) return;
    const float R = (float)SR + 3.0f;                  // the box's point nearest the middle, outside the ring
    const float dx = clampf(DOME_CX, (float)x0, (float)x1) - DOME_CX, dy = clampf(DOME_CY, (float)y0, (float)y1) - DOME_CY;
    if (dx * dx + dy * dy < R * R) return;
    hud_text(cv, x0, y, s, c, a);
}

static void dome_corners(const ui_t *u, canvas_t *cv)
{
    char buf[16];
    if (u->dome_up) snprintf(buf, sizeof buf, HUD_BIG ? "UP %03d\xC2\xB0" : "UP %03d*", u->dome_up);   // the pixel font's * is a degree
    corner_words(cv, CORNER_TOP, u->dome_up ? buf : "NORTH UP", u->dome_up ? C_FOCUS : C_QUIET, 235);
    if (!RADAR_EPAPER) corner_words(cv, CORNER_BOT, "DRAG: TURN", C_QUIET, 200);   // paper: no finger
}

#elif RADAR_ROUND
/* --- the round glass: no panel, no corners. what the panel says comes in a card under the zenith, as the radar's
 * picked plane does: the picked one's, or a page's, NOW, SUN or MOON, asked for in the row a tap on the compass's ring
 * brings, the way home first in it (on the dome a finger always finds a star). over the zenith instead when what it
 * tells of stands where the card would cover it --- */

static int row_up(const ui_t *u) { return !u->dome_sel && ui_until(u->menu_until, u->now); }
static int card_up(const ui_t *u) { return D && D->utc && (u->dome_sel || u->dome_card) && !row_up(u); }

static int card_y(const ui_t *u)
{
    if (!u->dome_sel) return CARD_Y;
    const int i = u->dome_sel - 1;
    const float y = i >= AST_N ? (float)D->sy[i - AST_N] * 0.125f : D->y[i];
    return y > (float)(CARD_Y - 10) ? SCY - 22 - CARD_H : CARD_Y;
}

// the card's frame in the colour of what it tells of, lit while a finger is on it. 0: not in this strip
static int card_frame(ui_t *u, canvas_t *cv, int y, uint32_t col)
{
    if (!gfx_touches(cv, y, y + CARD_H)) return 0;
    const int pressed = ui_pressing(u) && u->t_hit == HIT_PANEL;
    chamfer_box(cv, SCX - CARD_W / 2, y, CARD_W, CARD_H, pressed ? C_PRIM : C_BG0, pressed ? 120 : 215, col, 220);
    return 1;
}

// its head: a name in the big letters, a word at its right in the small ones
static void card_head(canvas_t *cv, int y, const char *name, const char *tag, int room)
{
    const int x = SCX - CARD_W / 2, tw = micro_width(tag, 1);
    font_text_clip(cv, &FONT_MEDIUM, x + 6, y + 2, name, C_FOCUS, 255, room - (tw ? tw + 6 : 0));
    if (tw) micro_text(cv, x + CARD_W - 6 - tw, y + 6, tag, C_DIM, 235, 1);
}

// a time of this day: bright still to come, dim gone by, quiet when it does not come
static uint32_t time_c(uint32_t t) { return !t ? C_QUIET : t > D->utc ? C_PRIM : C_DIM; }

// the picked one: what it is, how high and which way, when it goes down or comes up, how bright or how far
static void round_body(ui_t *u, canvas_t *cv, int i)
{
    char buf[40], far[16], tm[16], name[40];
    const int star = i >= AST_N ? i - AST_N : -1, x = SCX - CARD_W / 2, y = card_y(u);
    const uint32_t col = star >= 0 ? star_colour(star) : body_colour(i);
    if (!card_frame(u, cv, y, col)) return;
    float alt, az;
    id_altaz(i, &alt, &az);
    if (star >= 0) star_title(star, name, sizeof name);
    else snprintf(name, sizeof name, "%s", astro_name(i));
    card_head(cv, y, name, star >= 0 || i == AST_SUN ? "STAR" : i == AST_MOON ? "MOON" : "PLANET", CARD_W - 12);
    if (star >= 0) snprintf(buf, sizeof buf, "IN %s", CON[STAR[star].con].name);
    else if (i == AST_MOON) snprintf(buf, sizeof buf, "%d%% LIT, %s", (int)lroundf(D->lit * 100.0f), moon_words());
    else snprintf(buf, sizeof buf, "MAG %.1f", (double)D->b[i].mag);
    font_text_clip(cv, &FONT_SMALL, x + 6, y + 17, buf, C_DIM, 235, CARD_W - 12);
    snprintf(buf, sizeof buf, "%+d\xC2\xB0", (int)lroundf(alt));   // how high in its own colour, which way after it
    const int w = font_text(cv, &FONT_MEDIUM, x + 6, y + 27, buf, alt < 0 ? C_DIM : col, 255);
    snprintf(buf, sizeof buf, "%03d\xC2\xB0 %s", (int)lroundf(az) % 360, compass8(az));
    font_text(cv, &FONT_SMALL, x + 6 + w + 6, y + 30, buf, C_PRIM, 240);
    const int32_t rise = star >= 0 ? star_cross(star, 1) : left(D->rise[i], D->utc);
    const int32_t set = star >= 0 ? star_cross(star, 0) : left(D->set[i], D->utc);
    const int up = rise && set ? set < rise : alt >= 0, s = up ? set : rise;
    if (s) { fmt_in(s, tm, sizeof tm); snprintf(buf, sizeof buf, up ? "SETS IN %s" : "RISES IN %s", tm); }
    else snprintf(buf, sizeof buf, star >= 0 ? "NEVER SETS" : up ? "UP ALL DAY" : "DOWN ALL DAY");
    micro_text(cv, x + 6, y + 45, buf, C_PRIM, 240, 1);
    if (star >= 0) snprintf(far, sizeof far, "MAG %.1f", (double)star_mag(star));
    else if (i == AST_MOON) snprintf(far, sizeof far, "%.0f KM", (double)D->b[i].dist * 6378.14);
    else snprintf(far, sizeof far, "%.2f AU", (double)D->b[i].dist);
    micro_text(cv, x + CARD_W - 6 - micro_width(far, 1), y + 45, far, C_DIM, 230, 1);
}

// NOW: the part of the day and the hour, what the sun does next, the moon, the planets up
static void round_now(ui_t *u, canvas_t *cv)
{
    char buf[48], clk[16];
    const int x = SCX - CARD_W / 2, y = CARD_Y;
    if (!card_frame(u, cv, y, C_PRIM)) return;
    const int64_t now = ((int64_t)D->utc + D->tz) % 86400;   // home's clock once the forecast has said it
    snprintf(clk, sizeof clk, D->tz_ok ? "%02d:%02d" : "%02d:%02d UTC", (int)(now / 3600), (int)(now / 60 % 60));
    card_head(cv, y, daypart(), clk, CARD_W - 12);
    next_sun(buf, sizeof buf);
    font_text_clip(cv, &FONT_SMALL, x + 6, y + 17, buf, C_PRIM, 245, CARD_W - 12);
    snprintf(buf, sizeof buf, "MOON %d%% %s", (int)lroundf(D->lit * 100.0f), moon_words());
    font_text_clip(cv, &FONT_SMALL, x + 6, y + 29, buf, C_DIM, 235, CARD_W - 12);
    int n = snprintf(buf, sizeof buf, "UP:"), any = 0;
    for (int i = AST_MERCURY; i < AST_N; i++) {        // the planets up, as many as the card has room for
        if (D->alt[i] < 0) continue;
        const char *nm = astro_name(i);
        if (micro_width(buf, 1) + MICRO_ADV * (int)(strlen(nm) + 1) > CARD_W - 12) break;
        n += snprintf(buf + n, sizeof buf - (size_t)n, " %s", nm);
        any = 1;
    }
    micro_text(cv, x + 6, y + 45, any ? buf : "NO PLANET UP", any ? C_PRIM : C_QUIET, 235, 1);
}

// SUN: this day's rising and setting, how long it is and how much longer than the day before, noon, the day's colours
static void round_sun(ui_t *u, canvas_t *cv)
{
    char buf[32], tag[24], a[16], b[16], ch[12];
    const int x = SCX - CARD_W / 2, y = CARD_Y;
    if (!card_frame(u, cv, y, body_colour(AST_SUN))) return;
    fmt_date(D->utc, a, sizeof a);
    snprintf(tag, sizeof tag, D->tz_ok ? "%s" : "%s UTC", a);
    card_head(cv, y, "SUN", tag, CARD_W - 12);
    fmt_clock(D->rise_t, a, sizeof a);
    fmt_clock(D->set_t, b, sizeof b);
    int tx = x + 6;
    tx += font_text(cv, &FONT_SMALL, tx, y + 17, "RISE ", C_DIM, 235);
    tx += font_text(cv, &FONT_SMALL, tx, y + 17, a, time_c(D->rise_t), 245);
    tx += font_text(cv, &FONT_SMALL, tx, y + 17, "  SET ", C_DIM, 235);
    font_text(cv, &FONT_SMALL, tx, y + 17, b, time_c(D->set_t), 245);
    const int32_t dv = D->day_len - D->day_was;        // longer than the day before by this, or shorter
    if (dv > -60 && dv < 60) snprintf(ch, sizeof ch, "%+dS", (int)dv);
    else snprintf(ch, sizeof ch, "%+dM", (int)((dv + (dv > 0 ? 30 : -30)) / 60));
    const int mins = (D->day_len + 30) / 60, some = D->day_len > 0 && D->day_len < 86400;
    if (D->day_len >= 86400) snprintf(buf, sizeof buf, "ALL DAY");
    else if (D->day_len <= 0) snprintf(buf, sizeof buf, "NO SUN");
    else snprintf(buf, sizeof buf, "%dH %02dM", mins / 60, mins % 60);
    const int w = font_text(cv, &FONT_MEDIUM, x + 6, y + 26, buf, C_PRIM, 255);
    if (some) micro_text(cv, x + 6 + w + 5, y + 31, ch, C_DIM, 230, 1);
    fmt_clock(D->noon_t, a, sizeof a);
    snprintf(buf, sizeof buf, "NOON %s", a);
    micro_text(cv, x + CARD_W - 6 - micro_width(buf, 1), y + 31, buf, time_c(D->noon_t), 230, 1);
    // the day from midnight to midnight in the sky's colours, 6, 12 and 18 marked, now on it
    const int sy = y + 43, sh = 6, x0 = x + 7, sw = CARD_W - 14;
    for (int k = 0; k < DAY_SLOTS; k++) {
        const int a0 = x0 + k * sw / DAY_SLOTS, a1 = x0 + (k + 1) * sw / DAY_SLOTS;
        gfx_fill(cv, a0, sy, a1 - a0, sh, D->day_c[k], 255);
    }
    gfx_hline(cv, x0 - 1, x0 + sw, sy - 1, C_QUIET, 160);   // a frame: the night's ends are as dark as the card
    gfx_hline(cv, x0 - 1, x0 + sw, sy + sh, C_QUIET, 160);
    gfx_fill(cv, x0 - 1, sy, 1, sh, C_QUIET, 160);
    gfx_fill(cv, x0 + sw, sy, 1, sh, C_QUIET, 160);
    for (int q = 1; q < 4; q++) gfx_fill(cv, x0 + q * sw / 4, sy + sh + 1, 1, 2, C_QUIET, 200);
    const int nx = x0 + (int)((int64_t)(D->utc - D->day0) * sw / 86400);
    gfx_fill(cv, nx - 1, sy - 3, 2, sh + 6, C_FOCUS, 255);
}

// MOON: its phase, how much of it is lit and its age, the next full or new moon, when it rises and sets this day
static void round_moon(ui_t *u, canvas_t *cv)
{
    char buf[40], a[16], b[16], d[24];
    const int x = SCX - CARD_W / 2, y = CARD_Y;
    if (!card_frame(u, cv, y, body_colour(AST_MOON))) return;
    const float mr = 15.0f;                            // the moon as it is, at the card's right
    moon_pic(cv, (float)(x + CARD_W - 9) - mr, (float)y + CARD_H / 2.0f - 2.0f, mr, moon_side(u, D->phase), 255);
    const int room = CARD_W - 12 - (int)(2 * mr) - 6;
    card_head(cv, y, moon_words(), "", room);
    snprintf(buf, sizeof buf, "%d%% LIT, DAY %d", (int)lroundf(D->lit * 100.0f), (int)lround(D->phase * SYNODIC));
    font_text_clip(cv, &FONT_SMALL, x + 6, y + 17, buf, C_DIM, 235, room);
    const int full = D->full_t < D->new_t;             // the nearer of the two: its day, or TODAY and its hour
    const uint32_t t = full ? D->full_t : D->new_t;
    const int today = ((int64_t)t + D->tz) / 86400 == ((int64_t)D->utc + D->tz) / 86400;
    if (today) { fmt_clock(t, a, sizeof a); snprintf(d, sizeof d, "TODAY %s", a); }
    else fmt_date(t, d, sizeof d);
    snprintf(buf, sizeof buf, "%s %s", full ? "FULL" : "NEW", d);
    font_text_clip(cv, &FONT_SMALL, x + 6, y + 29, buf, today ? C_FOCUS : C_PRIM, 245, room);
    fmt_clock(D->mrise_t, a, sizeof a);
    fmt_clock(D->mset_t, b, sizeof b);
    int tx = x + 6;
    tx += micro_text(cv, tx, y + 45, "RISE", C_DIM, 230, 1) + MICRO_ADV + 1;
    tx += micro_text(cv, tx, y + 45, a, time_c(D->mrise_t), 240, 1) + 3 * MICRO_ADV;
    tx += micro_text(cv, tx, y + 45, "SET", C_DIM, 230, 1) + MICRO_ADV + 1;
    micro_text(cv, tx, y + 45, b, time_c(D->mset_t), 240, 1);
}

// the row a tap on nothing brings: the way home, then the pages, the one shown lit
static void round_row(ui_t *u, canvas_t *cv)
{
    if (!gfx_touches(cv, MENU_Y, MENU_Y + MENU_H)) return;
    for (int i = 0; i < MENU_N; i++) {
        const int hit = i ? HIT_BTN + i - 1 : HIT_DESK_HOME, pressed = ui_pressing(u) && u->t_hit == hit;
        const int lit = i && u->dome_card && u->dome_page == i - 1;
        button(cv, menu_x(i), MENU_Y, MENU_W, MENU_H, i ? PAGE_NAME[i - 1] : "", pressed ? 2 : lit ? 1 : 0);
        if (!i) desk_house(cv, menu_x(0) + MENU_W / 2.0f, MENU_Y + MENU_H / 2.0f + 1.0f, 6.0f, pressed ? C_FOCUS : C_PRIM);
    }
}

static void round_cards(ui_t *u, canvas_t *cv)
{
    if (row_up(u)) round_row(u, cv);
    else if (!card_up(u)) return;
    else if (u->dome_sel) round_body(u, cv, u->dome_sel - 1);
    else if (u->dome_page == 1) round_sun(u, cv);
    else if (u->dome_page == 2) round_moon(u, cv);
    else round_now(u, cv);
}
#endif

#if RADAR_BIG
/* --- the big face's SKY, its mock's: the dome in the glass's left square, where the radar has its scope, and beside it
 * a column of its own, as the weather's: the clock, what the day does, what is up now or the picked one's card, the
 * sun's day and the moon. the column and the corners in the glass's own pixels, the mock's sizes --- */

typedef struct { box_t home, gear, up, next, close, sun, moon; int col_x, col_w, row_y0, row_h; } bigsky_t;
static bigsky_t BQ;

static void bigsky_lay(void)
{
    if (BQ.col_w) return;
    BQ.col_x = BH + uu(16);
    BQ.col_w = BW - BQ.col_x - uu(8);
    BQ.home = (box_t){ BW - uu(52), uu(4), uu(46), uu(38) };
    BQ.gear = (box_t){ BW - uu(52), BH - uu(38), uu(46), uu(34) };
    BQ.up = (box_t){ BQ.col_x, uu(76), BQ.col_w, uu(176) };
    BQ.row_y0 = BQ.up.y + uu(30);
    BQ.row_h = uu(24);
    BQ.next = (box_t){ BQ.up.x + BQ.up.w - uu(112), BQ.up.y + uu(7), uu(58), uu(24) };
    BQ.close = (box_t){ BQ.up.x + BQ.up.w - uu(48), BQ.up.y + uu(7), uu(40), uu(24) };
    const int y = BQ.up.y + BQ.up.h + uu(8), hw = (BQ.col_w - uu(6)) / 2;
    BQ.sun = (box_t){ BQ.col_x, y, hw, BH - uu(44) - y };
    BQ.moon = (box_t){ BQ.col_x + BQ.col_w - hw, y, hw, BQ.sun.h };
}

/* a glass pixel's place in the layout's: what moon_pic takes */
static float lay(float g) { return (g - (GFX_SCALE_F - 1.0f) * 0.5f) / GFX_SCALE_F; }

/* a day of home's as the desk says it: 24 DEC */
static void day_mon(uint32_t t, char *buf, int sz)
{
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    int y, m, d;
    civil_date(((int64_t)t + D->tz) / 86400, &y, &m, &d);
    snprintf(buf, (size_t)sz, "%d %s", d, MON[(m + 11) % 12]);
}

/* a small key in a panel, its word in the middle: lit while a finger is on it */
static void sky_key(canvas_t *g, const box_t *b, const char *s, int lit)
{
    big_glass(g, b->x, b->y, b->w, b->h, uu(5), lit);
    txt(g, &FONT_SMALL, s, (float)b->x + (float)b->w / 2.0f, (float)b->y + (float)b->h / 2.0f + 5.5f * BS, lit ? C_FOCUS : C_PRIM, 255,
        T_CENTRE, 0);
}

/* a time of this day in a panel's row: bright still to come, dim gone by, quiet when it does not come this day */
static void sky_time(canvas_t *g, const box_t *b, int y, const char *key, uint32_t t)
{
    char c[16];
    fmt_clock(t, c, sizeof c);
    txt(g, &FONT_SMALL, key, (float)(b->x + uu(10)), (float)y, C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, c, (float)(b->x + b->w - uu(10)), (float)y, !t ? C_QUIET : t < D->utc ? C_DIM : C_FOCUS, 255, T_RIGHT, 0);
}

/* the square's corners, as the radar's: where, whose sky (this board's own sums), which way is up, what a finger does */
static void sky_corners(const ui_t *u, canvas_t *g)
{
    if (gfx_touches(g, 0, uu(52))) {
        char b[24];
        if (u->cfg.place[0]) font_text_clip(g, &FONT_MEDIUM, uu(8), uu(24) - FONT_MEDIUM.ascent, u->cfg.place, C_FOCUS, 255, uu(132));
        txt(g, &FONT_SMALL, "ON BOARD", (float)uu(8), (float)uu(46), C_QUIET, 255, T_LEFT, 0);
        snprintf(b, sizeof b, "UP %03d" DEG, u->dome_up);
        txt(g, &FONT_SMALL, u->dome_up ? b : "NORTH UP", (float)(BH - uu(4)), (float)uu(22), u->dome_up ? C_FOCUS : C_QUIET, 255, T_RIGHT, 0);
    }
    if (!gfx_touches(g, BH - uu(30), BH)) return;
    txt(g, &FONT_SMALL, "DRAG: TURN", (float)uu(8), (float)(BH - uu(10)), C_DIM, al(0.8f), T_LEFT, 0);
    txt(g, &FONT_SMALL, "TAP: A STAR", (float)(BH - uu(4)), (float)(BH - uu(10)), C_DIM, al(0.8f), T_RIGHT, 0);
}

/* the column's top line: the clock, the WiFi, the day */
static void sky_top(const ui_t *u, canvas_t *g)
{
    if (!gfx_touches(g, 0, uu(36))) return;
    const int cw = txt(g, &FONT_MEDIUM, u->big.clock, (float)(BQ.col_x + uu(2)), (float)uu(29), C_FOCUS, 255, T_LEFT, 0);
    const int wx = BQ.col_x + uu(2) + cw + uu(8);
    big_bars(g, wx, uu(27), u->big.bars);
    if (!D || !D->utc) return;
    static const char *const WD[7] = { "SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT" };
    char d[16], s[24];
    day_mon(D->utc, d, sizeof d);
    snprintf(s, sizeof s, "%s %s", WD[(((int64_t)D->utc + D->tz) / 86400 + 4) % 7], d);   // the days from 1970, a Thursday
    txt(g, &FONT_SMALL, s, (float)(wx + uu(36)), (float)uu(27), C_DIM, 255, T_LEFT, 0);
}

/* UP NOW: the bodies, highest first, then the brightest stars an eye can see now, how high and which way each */
static void sky_list(const ui_t *u, canvas_t *g)
{
    const box_t *P = &BQ.up;
    if (!gfx_touches(g, P->y - 1, P->y + P->h + 1)) return;
    big_glass(g, P->x, P->y, P->w, P->h, uu(8), 0);
    const int altr = P->x + P->w - uu(66), dirr = P->x + P->w - uu(12), nx = P->x + uu(34);
    txt(g, &FONT_SMALL, "UP NOW", (float)(P->x + uu(12)), (float)(P->y + uu(20)), C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, "ALT", (float)altr, (float)(P->y + uu(20)), C_QUIET, 255, T_RIGHT, 0);
    txt(g, &FONT_SMALL, "DIR", (float)dirr, (float)(P->y + uu(20)), C_QUIET, 255, T_RIGHT, 0);
    fill(g, P->x + uu(10), P->y + uu(27), P->w - uu(20), 1, C_QUIET, al(0.3f));
    int ord[UP_MAX];
    const int n = up_order(ord);
    for (int k = 0; k < n; k++) {
        const int id = ord[k], y = BQ.row_y0 + k * BQ.row_h;
        if (!gfx_touches(g, y - 1, y + BQ.row_h + 1)) continue;
        if (ui_pressing(u) && u->t_hit == HIT_ROW + k) fill(g, P->x + uu(6), y, P->w - uu(12), BQ.row_h - 1, C_PRIM, 60);
        const float ix = (float)(P->x + uu(20)), my = (float)y + (float)BQ.row_h / 2.0f;
        float alt, az;
        char name[40], buf[16];
        id_altaz(id, &alt, &az);
        if (id >= AST_N) star_title(id - AST_N, name, sizeof name);
        else snprintf(name, sizeof name, "%s", astro_name(id));
        if (id == AST_MOON) moon_pic(g, lay(ix), lay(my), (float)uu(6.5f) / GFX_SCALE_F, moon_side(u, D->phase), 255);
        else if (id >= AST_N) gfx_disc(g, ix, my, 2.6f * BS, star_colour(id - AST_N), 255);
        else gfx_disc(g, ix, my, (id == AST_SUN ? 6.0f : 4.0f) * BS, body_colour(id), 255);
        font_text_clip(g, &FONT_MEDIUM, nx, y + uu(18) - FONT_MEDIUM.ascent, name, id < AST_N ? C_FOCUS : C_PRIM, 255, altr - uu(44) - nx);
        snprintf(buf, sizeof buf, "%d" DEG, (int)lroundf(alt));
        txt(g, &FONT_SMALL, buf, (float)altr, (float)(y + uu(17)), C_DIM, 255, T_RIGHT, 0);
        txt(g, &FONT_SMALL, compass8(az), (float)dirr, (float)(y + uu(17)), C_DIM, 255, T_RIGHT, 0);
    }
    if (!n) txt(g, &FONT_SMALL, "NOTHING YET", (float)(P->x + uu(12)), (float)(BQ.row_y0 + uu(18)), C_DIM, 255, T_LEFT, 0);
}

/* a row of the card: its word, and what it says right */
static void card_row(canvas_t *g, const box_t *P, int k, const char *key, const char *val)
{
    const float y = (float)(P->y + uu(108) + k * uu(24));
    txt(g, &FONT_SMALL, key, (float)P->x + lroundf((float)P->w * 0.4f), y, C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, val, (float)(P->x + P->w - uu(12)), y, C_FOCUS, 255, T_RIGHT, 0);
}

/* the picked one's card, where the list was: how high, which way, when it comes up or goes down, how far a body is,
 * how bright a star */
static void sky_card(const ui_t *u, canvas_t *g, int i)
{
    const box_t *P = &BQ.up;
    if (!gfx_touches(g, P->y - 1, P->y + P->h + 1)) return;
    char buf[40], t[16], name[40];
    const int star = i >= AST_N ? i - AST_N : -1;
    const char *kind = star >= 0 || i == AST_SUN ? "STAR" : i == AST_MOON ? "MOON" : "PLANET";
    float alt, az;
    id_altaz(i, &alt, &az);
    if (star >= 0) star_title(star, name, sizeof name);
    else snprintf(name, sizeof name, "%s", astro_name(i));
    big_glass(g, P->x, P->y, P->w, P->h, uu(8), 1);
    const float lx = (float)(P->x + uu(12));
    txt(g, &FONT_SMALL, kind, lx, (float)(P->y + uu(22)), C_QUIET, 255, T_LEFT, 0);
    sky_key(g, &BQ.next, "NEXT", ui_pressing(u) && u->t_hit == HIT_BTN + 1);
    sky_key(g, &BQ.close, "X", ui_pressing(u) && u->t_hit == HIT_BTN + 2);
    font_text_clip(g, &FONT_MEDIUM, P->x + uu(12), P->y + uu(56) - FONT_MEDIUM.ascent, name, C_FOCUS, 255, P->w - uu(24));
    if (star >= 0) snprintf(buf, sizeof buf, "IN %s", CON[STAR[star].con].name);
    else if (i == AST_MOON) snprintf(buf, sizeof buf, "%d%% LIT, %s", (int)lroundf(D->lit * 100.0f), moon_words());
    else snprintf(buf, sizeof buf, "MAG %.1f", (double)D->b[i].mag);
    txt(g, &FONT_SMALL, buf, lx, (float)(P->y + uu(78)), C_DIM, 255, T_LEFT, 0);
    txt(g, &FONT_TINY, "ALTITUDE, DEG", lx, (float)(P->y + uu(104)), C_QUIET, 255, T_LEFT, 0);
    snprintf(buf, sizeof buf, "%+d", (int)lroundf(alt));   // the big letters have no degree sign
    txt(g, &FONT_LARGE, buf, (float)(P->x + uu(10)), (float)(P->y + uu(146)), alt < 0 ? C_DIM : star >= 0 ? star_colour(star) : body_colour(i),
        255, T_LEFT, 0);
    snprintf(buf, sizeof buf, "%03d" DEG " %s", (int)lroundf(az) % 360, compass8(az));
    card_row(g, P, 0, "DIR", buf);
    // up, when it goes down; down, when it comes up. which is next says which it is, at the horizon too
    const int32_t rise = star >= 0 ? star_cross(star, 1) : left(D->rise[i], D->utc);
    const int32_t set = star >= 0 ? star_cross(star, 0) : left(D->set[i], D->utc);
    const int up = rise && set ? set < rise : alt >= 0, s = up ? set : rise;
    if (s) {
        fmt_in(s, t, sizeof t);
        snprintf(buf, sizeof buf, "IN %s", t);
    } else if (star >= 0) {
        snprintf(buf, sizeof buf, "NEVER");            // round the pole, up at every hour of the year
    } else {
        snprintf(buf, sizeof buf, up ? "UP ALL DAY" : "DOWN ALL DAY");
    }
    card_row(g, P, 1, up ? "SET" : "RISE", buf);
    if (star >= 0) {
        snprintf(buf, sizeof buf, "%.1f", (double)star_mag(star));
    } else if (i == AST_MOON) {
        const long km = lround((double)D->b[i].dist * 6378.14);
        if (km >= 1000) snprintf(buf, sizeof buf, "%ld,%03ld KM", km / 1000, km % 1000);
        else snprintf(buf, sizeof buf, "%ld KM", km);
    } else {
        snprintf(buf, sizeof buf, "%.2f AU", (double)D->b[i].dist);
    }
    card_row(g, P, 2, star >= 0 ? "MAG" : "DIST", buf);
}

/* SUN: this day in the sky's colours, a quarter of an hour each, now on it; how long it is; its rising, setting, dusk
 * and dark */
static void sky_sun(canvas_t *g)
{
    const box_t *B = &BQ.sun;
    if (!gfx_touches(g, B->y - 1, B->y + B->h + 1)) return;
    big_glass(g, B->x, B->y, B->w, B->h, uu(8), 0);
    char buf[24];
    const int mins = (D->day_len + 30) / 60;
    if (D->day_len >= 86400) snprintf(buf, sizeof buf, "ALL DAY");
    else if (D->day_len <= 0) snprintf(buf, sizeof buf, "NO SUN");
    else snprintf(buf, sizeof buf, "%dH %02dM", mins / 60, mins % 60);
    txt(g, &FONT_SMALL, "SUN", (float)(B->x + uu(10)), (float)(B->y + uu(20)), C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, buf, (float)(B->x + B->w - uu(10)), (float)(B->y + uu(20)), C_FOCUS, 255, T_RIGHT, 0);
    const int x0 = B->x + uu(10), w = B->w - uu(20), y = B->y + uu(32), h = uu(22);
    for (int k = 0; k < DAY_SLOTS; k++) {
        const int a = x0 + k * w / DAY_SLOTS, b = x0 + (k + 1) * w / DAY_SLOTS;
        fill(g, a, y, b - a, h, D->day_c[k], 255);
    }
    fill(g, x0 - 1, y - 1, w + 2, 1, C_QUIET, al(0.65f));   // a frame: the night's ends are as dark as the panel
    fill(g, x0 - 1, y + h, w + 2, 1, C_QUIET, al(0.65f));
    fill(g, x0 - 1, y, 1, h, C_QUIET, al(0.65f));
    fill(g, x0 + w, y, 1, h, C_QUIET, al(0.65f));
    static const char *const HR[3] = { "6", "12", "18" };
    for (int q = 1; q < 4; q++) {
        const int x = x0 + q * w / 4;
        fill(g, x, y + h + 1, 1, uu(3), C_QUIET, al(0.8f));
        txt(g, &FONT_TINY, HR[q - 1], (float)x, (float)(y + h + uu(15)), C_DIM, 255, T_CENTRE, 0);
    }
    int64_t into = (int64_t)D->utc - (int64_t)D->day0;   // now, into this day
    if (into < 0) into = 0;
    if (into > 86400) into = 86400;
    const int nx = x0 + (int)(into * w / 86400);
    fill(g, nx - 1, y - uu(4), 2, h + uu(8), C_FOCUS, 255);
    sky_time(g, B, B->y + uu(100), "RISE", D->rise_t);
    sky_time(g, B, B->y + uu(120), "SET", D->set_t);
    sky_time(g, B, B->y + uu(140), "DUSK", D->dusk_t);
    sky_time(g, B, B->y + uu(160), "DARK", D->dark_t);
}

/* MOON: as it is, its phase and its age, its rising and setting this day, the next full and new */
static void sky_moon(const ui_t *u, canvas_t *g)
{
    const box_t *B = &BQ.moon;
    if (!gfx_touches(g, B->y - 1, B->y + B->h + 1)) return;
    big_glass(g, B->x, B->y, B->w, B->h, uu(8), 0);
    char buf[24];
    const float lx = (float)(B->x + uu(10)), rx = (float)(B->x + B->w - uu(10)), wx = (float)(B->x + uu(62));
    snprintf(buf, sizeof buf, "%d%%", (int)lroundf(D->lit * 100.0f));
    txt(g, &FONT_SMALL, "MOON", lx, (float)(B->y + uu(20)), C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, buf, rx, (float)(B->y + uu(20)), C_FOCUS, 255, T_RIGHT, 0);
    moon_pic(g, lay((float)(B->x + uu(32))), lay((float)(B->y + uu(54))), (float)uu(20) / GFX_SCALE_F, moon_side(u, D->phase), 255);
    txt(g, &FONT_SMALL, moon_words(), wx, (float)(B->y + uu(50)), C_FOCUS, 255, T_LEFT, 0);
    snprintf(buf, sizeof buf, "AGE %d D", (int)lround((double)D->phase * SYNODIC));
    txt(g, &FONT_SMALL, buf, wx, (float)(B->y + uu(70)), C_DIM, 255, T_LEFT, 0);
    sky_time(g, B, B->y + uu(100), "RISE", D->mrise_t);
    sky_time(g, B, B->y + uu(120), "SET", D->mset_t);
    day_mon(D->full_t, buf, sizeof buf);
    txt(g, &FONT_SMALL, "FULL", lx, (float)(B->y + uu(140)), C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, buf, rx, (float)(B->y + uu(140)), C_FOCUS, 255, T_RIGHT, 0);
    day_mon(D->new_t, buf, sizeof buf);
    txt(g, &FONT_SMALL, "NEW", lx, (float)(B->y + uu(160)), C_QUIET, 255, T_LEFT, 0);
    txt(g, &FONT_SMALL, buf, rx, (float)(B->y + uu(160)), C_FOCUS, 255, T_RIGHT, 0);
}

static void bigsky_draw(ui_t *u, canvas_t *cv)
{
    canvas_t g = *cv;                                  // the column and the corners: the glass's own pixels
    g.glass = 1;
    bigsky_lay();
    big_ground(&g);
    if (D) dome_fill(cv);
    if (D && D->utc) {
        dome_lines(cv);
        dome_stars(u, cv);
        dome_bodies(u, cv);
    }
    dome_rim(cv, u->dome_up);
    sky_corners(u, &g);
    sky_top(u, &g);
    char buf[40];
    if (!D || !D->utc) {                               // no memory for it just now (asked again each frame), or no clock yet
        const char *s = !D ? "WAITING FOR MEMORY" : "NO CLOCK YET";
        if (gfx_touches(cv, (int)DOME_CY - 10, (int)DOME_CY + 10))
            font_text(cv, &FONT_SMALL, (int)DOME_CX - font_width(&FONT_SMALL, s) / 2, (int)DOME_CY - 5, s, C_DIM, 240);
        if (gfx_touches(&g, uu(44), uu(100))) {
            txt(&g, &FONT_MEDIUM, s, (float)(BQ.col_x + uu(4)), (float)uu(66), C_DIM, 255, T_LEFT, 0);
            if (D) txt(&g, &FONT_SMALL, "THE SKY COMES WITH THE TIME", (float)(BQ.col_x + uu(4)), (float)uu(92), C_QUIET, 255, T_LEFT, 0);
        }
    } else {
        if (gfx_touches(&g, uu(44), uu(72))) {         // the part of the day in words, what the sun does next beside it
            txt(&g, &FONT_MEDIUM, daypart(), (float)(BQ.col_x + uu(4)), (float)uu(66), C_FOCUS, 255, T_LEFT, 0);
            next_sun(buf, sizeof buf);
            txt(&g, &FONT_SMALL, buf, (float)(BQ.col_x + BQ.col_w - uu(2)), (float)uu(66), C_DIM, 255, T_RIGHT, 0);
        }
        if (u->dome_sel) sky_card(u, &g, u->dome_sel - 1);
        else sky_list(u, &g);
        sky_sun(&g);
        sky_moon(u, &g);
        if (gfx_touches(&g, BH - uu(30), BH - uu(8))) {   // how faint a star an eye finds now, where the radar says how many planes it lists
            const int nw = txt(&g, &FONT_SMALL, "EYE SEES TO MAG ", (float)(BQ.col_x + uu(2)), (float)(BH - uu(14)), C_QUIET, 255, T_LEFT, 0);
            snprintf(buf, sizeof buf, "%.1f", (double)D->lim);
            txt(&g, &FONT_SMALL, buf, (float)(BQ.col_x + uu(2) + nw), (float)(BH - uu(14)), C_FOCUS, 255, T_LEFT, 0);
        }
    }
    big_home(&g, &BQ.home, ui_pressing(u) && u->t_hit == HIT_DESK_HOME);
    big_gear(&g, &BQ.gear, ui_pressing(u) && u->t_hit == HIT_GEAR);
}

static int bigsky_hit(const ui_t *u, int x, int y)
{
    bigsky_lay();
    const int gx = (int)GFX_PX((float)x), gy = (int)GFX_PX((float)y);
    if (big_in(&BQ.home, gx, gy, uu(6))) return HIT_DESK_HOME;
    if (big_in(&BQ.gear, gx, gy, uu(6))) return HIT_GEAR;
    if (!D || !D->utc) return HIT_NONE;
    if (gx < BH) return HIT_SCOPE;                     // the dome: what is there picked, or the dome turned (dome_turns)
    if (u->dome_sel) {
        if (big_in(&BQ.next, gx, gy, uu(2))) return HIT_BTN + 1;
        if (big_in(&BQ.close, gx, gy, uu(2))) return HIT_BTN + 2;
        return HIT_NONE;
    }
    if (big_in(&BQ.up, gx, gy, 0) && gy >= BQ.row_y0) {
        int ord[UP_MAX];
        const int n = up_order(ord), k = (gy - BQ.row_y0) / BQ.row_h;
        if (k < n) return HIT_ROW + k;
    }
    return HIT_NONE;
}
#endif

void dome_draw(ui_t *u, canvas_t *cv)
{
#if RADAR_BIG
    bigsky_draw(u, cv);
#else
    if (!D) {                                          // its memory was not to be had just now: asked again each frame
#if RADAR_ROUND
        const char *s = "WAITING FOR MEMORY";
        if (gfx_touches(cv, SCY - 10, SCY + 10)) font_text(cv, &FONT_SMALL, SCX - font_width(&FONT_SMALL, s) / 2, SCY - 5, s, C_DIM, 240);
        if (row_up(u)) round_row(u, cv);               // the way home all the same
#else
        panel_title(u, cv, "SKY", NULL);
        small_line(cv, 22, "WAITING FOR MEMORY", C_DIM);
#endif
        return;
    }
    dome_fill(cv);
    if (D->utc) {
        dome_lines(cv);
        dome_stars(u, cv);
        dome_bodies(u, cv);
    }
    dome_rim(cv, u->dome_up);
#if !RADAR_ROUND
    dome_corners(u, cv);
#endif
    if (!D->utc && gfx_touches(cv, (int)DOME_CY - 10, (int)DOME_CY + 10)) {
        const char *s = "NO CLOCK YET";
        font_text(cv, &FONT_SMALL, (int)DOME_CX - font_width(&FONT_SMALL, s) / 2, (int)DOME_CY - 5, s, C_DIM, 240);
    }
#if RADAR_ROUND
    round_cards(u, cv);
#else
    if (u->dome_sel && D->utc) dome_card(u, cv, u->dome_sel - 1);
    else if (D->utc && u->dome_page == 1) dome_sun(u, cv);
    else if (D->utc && u->dome_page == 2) dome_moon(u, cv);
    else dome_overview(u, cv);
    if (!u->dome_sel && D->utc) page_buttons(u, cv);
#endif
#endif
}

/* --- taps --- */

int dome_hit(const ui_t *u, int x, int y)
{
#if RADAR_ROUND
    const int dx = x - SCX, dy = y - SCY;              // the row, with no memory too: the way home is in it
    if (dx * dx + dy * dy > (SR + 8) * (SR + 8)) return HIT_NONE;
    if (row_up(u) && y >= MENU_Y - 2 && y < MENU_Y + MENU_H + 2)
        for (int i = 0; i < MENU_N; i++) if (x >= menu_x(i) && x < menu_x(i) + MENU_W) return i ? HIT_BTN + i - 1 : HIT_DESK_HOME;
    if (card_up(u) && in_box(x, y, SCX - CARD_W / 2, card_y(u), CARD_W, CARD_H)) return HIT_PANEL;
    return HIT_SCOPE;
#elif RADAR_BIG
    return bigsky_hit(u, x, y);
#else
    if (!D) return HIT_NONE;
    if (x < PX) return HIT_SCOPE;
    if (u->dome_sel) return y >= BTN_Y - 2 ? btn_hit(x, 1) : HIT_PANEL;
    if (y >= BTN_Y - 2) return D->utc ? btn_hit(x, 0) : HIT_PANEL;   // NOW, SUN, MOON
    if (u->dome_page == 0 && y >= UP_Y0) {
        int ord[UP_MAX];
        const int n = up_order(ord), k = (y - UP_Y0) / UP_H;
        if (k < n) return HIT_ROW + k;
    }
    return HIT_PANEL;
#endif
}

/* a finger put down on the dome turns it, but in its middle, where the way round is too short to steer by */
int dome_turns(int x, int y)
{
    if (!D) return 0;
    const float dx = (float)x - DOME_CX, dy = (float)y - DOME_CY, r2 = dx * dx + dy * dy;
    const float r0 = dome_r() * 0.25f, r1 = DOME_SR + 6.0f;
    return r2 >= r0 * r0 && r2 <= r1 * r1;
}

static int pick_at(int x, int y)
{
    int best = -1;
    float bd = (float)(REACH * REACH);
    for (int i = 0; i < AST_N; i++) {
        if (!body_up(i)) continue;
        const float dx = D->x[i] - x, dy = D->y[i] - y, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0) return best;
    bd = (float)REACH;                                 // no body there: a star, a bright one from further off than a faint
    for (int s = 0; s < STARS; s++) {
        if (!D->sa[s]) continue;
        const float dx = (float)D->sx[s] * 0.125f - (float)x, dy = (float)D->sy[s] * 0.125f - (float)y;
        const float d = sqrtf(dx * dx + dy * dy) + 1.6f * dk() * fmaxf(star_mag(s), 0);
        if (d < bd) { bd = d; best = AST_N + s; }
    }
    return best;
}

#if RADAR_BIG
/* the big face's: its gear opens SET at the screen's tab, and SET's BACK comes back here (ui_desk.c, desk.ret 3); a
 * tap on the dome picks what is there or lets the picked one go; a row of UP NOW its card; NEXT the next lower of
 * what is up, further down than the list goes; X lets it go */
static void bigsky_act(ui_t *u, int hit, int x, int y)
{
    if (hit == HIT_GEAR) {
        setup_open_screen(u);
        u->desk.ret = 3;
        return;
    }
    if (!D || !D->utc) return;
    int ord[UP_MAX];
    if (hit == HIT_SCOPE) {
        const float dx = (float)x - DOME_CX, dy = (float)y - DOME_CY, r = dome_r() + 2.0f;
        const int i = dx * dx + dy * dy < r * r ? pick_at(x, y) : -1;   // on the compass's ring: nothing
        u->dome_sel = (uint16_t)(i >= 0 && u->dome_sel != i + 1 ? i + 1 : 0);   // the picked one again: let go
        return;
    }
    if (hit >= HIT_ROW && hit < HIT_ROW + UP_MAX) {
        const int n = up_order(ord), k = hit - HIT_ROW;
        if (k < n) u->dome_sel = (uint16_t)(ord[k] + 1);
        return;
    }
    if (u->dome_sel && hit == HIT_BTN + 1) {
        const int n = up_list(ord, UP_ROWS + 16);
        int at = -1;
        for (int k = 0; k < n; k++) if (ord[k] == u->dome_sel - 1) at = k;
        if (n) u->dome_sel = (uint16_t)(ord[(at + 1) % n] + 1);
        return;
    }
    if (hit == HIT_BTN + 2) u->dome_sel = 0;
}
#endif

void dome_act(ui_t *u, int hit, int x, int y)
{
#if RADAR_ROUND
    const int ok = D && D->utc;
    if (hit >= HIT_BTN && hit < HIT_BTN + 3) {         // NOW, SUN, MOON in the row: that page's card, and the row goes
        u->dome_page = (uint8_t)(hit - HIT_BTN);
        u->dome_card = 1;
        u->menu_until = 0;
        return;
    }
    if (hit == HIT_PANEL && ok) {                      // the card: the next lower of what is up, or the next page
        if (u->dome_sel) {
            int ord[UP_MAX], at = -1;
            const int n = up_order(ord);
            for (int k = 0; k < n; k++) if (ord[k] == u->dome_sel - 1) at = k;
            if (n) u->dome_sel = (uint16_t)(ord[(at + 1) % n] + 1);
        } else {
            u->dome_page = (uint8_t)((u->dome_page + 1) % 3);
        }
        return;
    }
    if (hit != HIT_SCOPE) return;
    const float dx = (float)x - DOME_CX, dy = (float)y - DOME_CY, r = dome_r() + 2.0f;
    const int i = ok && dx * dx + dy * dy < r * r ? pick_at(x, y) : -1;   // on the compass's ring: nothing
    if (i >= 0) {                                      // a thing in the sky: its card. the picked one again: let go
        u->dome_sel = (uint16_t)(u->dome_sel != i + 1 ? i + 1 : 0);
        u->menu_until = 0;
    } else if (u->dome_sel) {                          // nothing there: the picked one let go, a page put away,
        u->dome_sel = 0;
    } else if (u->dome_card && !row_up(u)) {
        u->dome_card = 0;
    } else {                                           // else the row with the way home in it, or away again
        u->menu_until = ui_until(u->menu_until, u->now) ? 0 : u->now + ROUND_MENU_MS;
    }
#elif RADAR_BIG
    bigsky_act(u, hit, x, y);
#else
    if (!D || !D->utc) return;
    if (hit == HIT_SCOPE) {
        const int i = pick_at(x, y);
        u->dome_sel = (uint16_t)(i >= 0 && u->dome_sel != i + 1 ? i + 1 : 0);   // the picked one again: let go
        return;
    }
    if (!u->dome_sel && hit >= HIT_BTN && hit < HIT_BTN + 3) {   // a page of the panel
        u->dome_page = (uint8_t)(hit - HIT_BTN);
        return;
    }
    int ord[UP_MAX];
    const int n = up_order(ord);
    if (hit >= HIT_ROW && hit < HIT_ROW + UP_MAX) {
        const int k = hit - HIT_ROW;
        if (k < n) u->dome_sel = (uint16_t)(ord[k] + 1);
        return;
    }
    if (u->dome_sel && (hit == HIT_BTN + 1 || hit == HIT_PANEL)) {   // NEXT: the next lower, round again
        int at = -1;
        for (int k = 0; k < n; k++) if (ord[k] == u->dome_sel - 1) at = k;
        if (n) u->dome_sel = (uint16_t)(ord[(at + 1) % n] + 1);
        return;
    }
    if (hit == HIT_BTN + 2) u->dome_sel = 0;
#endif
}

#if RADAR_EPAPER
/* paper (ui.c ui_key): the dial turns the panel's pages, a press picks the highest up; on its card the dial goes up
 * and down the list, EXIT lets it go. 0: not its key */
int dome_key(ui_t *u, int key)
{
    if (!D || !D->utc) return 0;
    int ord[UP_MAX];
    const int n = up_order(ord);
    if (u->dome_sel) {
        if (key == KEY_BACK) {
            u->dome_sel = 0;
            return 1;
        }
        if ((key != KEY_UP && key != KEY_DOWN) || !n) return 0;
        int at = 0;
        for (int k = 0; k < n; k++) if (ord[k] == u->dome_sel - 1) at = k;
        u->dome_sel = (uint16_t)(ord[(at + (key == KEY_UP ? n - 1 : 1)) % n] + 1);
        return 1;
    }
    if (key == KEY_UP || key == KEY_DOWN) {
        u->dome_page = (uint8_t)((u->dome_page + (key == KEY_UP ? 2 : 1)) % 3);
        return 1;
    }
    if (key == KEY_OK && n) {
        u->dome_sel = (uint16_t)(ord[0] + 1);
        return 1;
    }
    return 0;
}

// what the dial says on the keys' strip (ui_paper.c), NULL: nothing
const char *dome_key_word(const ui_t *u, int key)
{
    if (!D || !D->utc) return NULL;
    if (u->dome_sel) return key == KEY_UP ? "BEFORE" : key == KEY_DOWN ? "NEXT" : NULL;
    if (key == KEY_UP) return PAGE_NAME[(u->dome_page + 2) % 3];
    if (key == KEY_DOWN) return PAGE_NAME[(u->dome_page + 1) % 3];
    return key == KEY_OK ? "PICK" : NULL;
}
#endif

#endif
