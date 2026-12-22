/* the side's pages while the glass shows SKY: the one picked, the observatory's six instruments, the night with all that comes
 * up in it, the sun's day, the moon. what the instruments are made of is tube_dial.c's.
 *
 * the six: the sun's clock, a day round with noon at its top, night, twilight and day in it as they are at home today; the
 * moon as it is, and where in its month; the stars' own clock, a round of 23 hours 56 minutes; how high the picked one
 * stands, the hand its telescope; which way it stands; and the lights.
 *
 * three days are reckoned ahead, a step at a time while another page is shown: the bodies' places every six hours, how high
 * each stands every ten minutes. what rises and sets is read off that */
#include "tube_side.h"
#if RADAR_TUBE
#include "astro.h"
#include "tube_dial.h"
#include "tube_ink.h"
#include "tube_sky.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the reckoning --- */

enum { STEP = 10, DAY_K = 1440 / STEP, HEIGHTS = 3 * DAY_K + 1, KNOTS = 13, BODY_STEPS = KNOTS * AST_N, ROW_STEPS = BODY_STEPS + AST_N, NIGHT_STEPS = ROW_STEPS + 4 };
enum { SUN_EDGE = -83, PLANET_EDGE = -57, DUSK_EDGE = -600, DARK_EDGE = -1800 };      // hundredths of a degree

static CORE_BIG struct {
    uint32_t noon;                     // the noon before today's midnight at home, minutes UTC
    float    lat, lon;
    int      at, no;                   // steps done; which reckoning it is, for what is drawn by it
    double   lst;                      // at that noon
    float    ra[AST_N][KNOTS], dec[AST_N][KNOTS], dist[KNOTS];         // dist: the moon's
    int16_t  h[AST_N][HEIGHTS];
    uint32_t next[4];                  // the next first quarter, full, last quarter, new moon, UTC seconds
} N;

static double phase_of(double day)
{
    astro_body_t s, m;
    astro_body(AST_SUN, day, &s);
    astro_body(AST_MOON, day, &m);
    return (double)astro_moon_phase(&s, &m);
}

static uint32_t next_phase(uint32_t from, double want)
{
    const double d0 = astro_day(from);
    double t = fmod(want - phase_of(d0) + 2.0, 1.0) * 29.530589;
    for (int k = 0; k < 4; k++) {
        double off = phase_of(d0 + t) - want;
        off -= floor(off + 0.5);
        t -= off * 29.530589;
    }
    return from + (uint32_t)((t < 0 ? t + 29.530589 : t) * 86400.0);
}

static void heights(int b)
{
    const float sf = sinf(N.lat * D2R), cf = cosf(N.lat * D2R);
    for (int k = 0; k < HEIGHTS; k++) {
        const float q = (float)k * (float)(KNOTS - 1) / (float)(HEIGHTS - 1);
        const int i = q >= KNOTS - 1 ? KNOTS - 2 : (int)q;
        const float f = q - (float)i, ra = N.ra[b][i] + (N.ra[b][i + 1] - N.ra[b][i]) * f, dec = (N.dec[b][i] + (N.dec[b][i + 1] - N.dec[b][i]) * f) * D2R;
        const float ha = remainderf((float)N.lst + (float)k * (float)STEP * (360.98565f / 1440.0f) - ra, 360.0f) * D2R;
        const float alt = asinf(clampf(sf * sinf(dec) + cf * cosf(dec) * cosf(ha), -1, 1)) / D2R;
        N.h[b][k] = (int16_t)lroundf(100.0f * (b == AST_MOON ? astro_moon_topo(alt, N.dist[i] + (N.dist[i + 1] - N.dist[i]) * f) : alt));
    }
}

int side_night_ahead(const side_night_t *s, int steps)
{
    static const double QUARTER[4] = { 0.25, 0.5, 0.75, 0.0 };
    if (!s->minute) {
        return 0;
    }
    const uint32_t local = s->minute + (uint32_t)s->utc_min, noon = local / 1440u * 1440u - 720u - (uint32_t)s->utc_min;
    if (N.noon != noon || N.lat != s->lat || N.lon != s->lon) {
        N.noon = noon;
        N.lat = s->lat;
        N.lon = s->lon;
        N.at = 0;
    }
    for (int k = 0; k < 4 && N.at >= NIGHT_STEPS; k++) {               // one of them is over
        N.at = N.next[k] < s->minute * 60u ? ROW_STEPS : N.at;
    }
    for (; steps > 0 && N.at < NIGHT_STEPS; steps--) {
        const int k = N.at;
        if (k < BODY_STEPS) {
            const int b = k / KNOTS, i = k % KNOTS;
            const double d = astro_day(N.noon * 60u + (uint32_t)i * 21600u);
            astro_body_t p;
            astro_body(b, d, &p);
            N.lst = k ? N.lst : astro_lst(d, N.lon);
            N.ra[b][i] = i ? N.ra[b][i - 1] + remainderf(p.ra - N.ra[b][i - 1], 360.0f) : p.ra;       // on from the one before: no jump at 360
            N.dec[b][i] = p.dec;
            N.dist[i] = b == AST_MOON ? p.dist : N.dist[i];
        } else if (k < ROW_STEPS) {
            heights(k - BODY_STEPS);
        } else {
            N.next[k - ROW_STEPS] = next_phase(s->minute * 60u, QUARTER[k - ROW_STEPS]);
        }
        if (++N.at == NIGHT_STEPS) {
            N.no++;
        }
    }
    return N.at >= NIGHT_STEPS;
}

static int edge_of(int b) { return b == AST_SUN || b == AST_MOON ? SUN_EDGE : PLANET_EDGE; }

static float height_at(int b, uint32_t minute)         // hundredths of a degree
{
    const float q = clampf((float)(int32_t)(minute - N.noon) / (float)STEP, 0, HEIGHTS - 1.001f);
    const int k = (int)q;
    return (float)N.h[b][k] + (float)(N.h[b][k + 1] - N.h[b][k]) * (q - (float)k);
}

// the first minute from .. until it crosses that height going up, or down. 0: it does not
static uint32_t crosses(int b, int edge, int up, uint32_t from, uint32_t until)
{
    const float a = clampf((float)(int32_t)(from - N.noon) / (float)STEP, 0, HEIGHTS - 1), z = clampf((float)(int32_t)(until - N.noon) / (float)STEP, 0, HEIGHTS - 1);
    for (int k = (int)a; k < HEIGHTS - 1 && (float)k < z; k++) {
        const int h0 = N.h[b][k] - edge, h1 = N.h[b][k + 1] - edge;
        if (up ? h0 < 0 && h1 >= 0 : h0 >= 0 && h1 < 0) {
            const float at = (float)k + (float)h0 / (float)(h0 - h1);
            if (at >= a && at <= z) {
                return N.noon + (uint32_t)lroundf(at * (float)STEP);
            }
        }
    }
    return 0;
}

static uint32_t next_of(int b, int up, uint32_t from) { return crosses(b, edge_of(b), up, from, N.noon + 4320u); }

static void time_of(char *t, size_t n, uint32_t minute, int utc_min)
{
    if (minute) {
        clock_text(t, n, minute * 60u, utc_min);
    } else {
        snprintf(t, n, "--");
    }
}

static void date_of(char *t, size_t n, uint32_t utc, int utc_min)      // 24 DEC
{
    static const char *const MON[12] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
    int y, m, d;
    civil_date(((int64_t)utc + utc_min * 60) / 86400, &y, &m, &d);
    snprintf(t, n, "%d %s", d, MON[(m + 11) % 12]);
}

/* --- the bodies as a small telescope shows them, in the lamp's light --- */

static void glow(float cx, float cy, float r, int ink, float k)
{
    const int n = (int)ceilf(r);
    for (int y = -n; y <= n; y++) {
        for (int x = -n; x <= n; x++) {
            const float f = 1.0f - (float)(x * x + y * y) / (r * r);
            if (f > 0) {
                put((int)cx + x, (int)cy + y, ink, (int)(255.0f * k * f * f));
            }
        }
    }
}

static float spot(float u, float v, float cu, float cv, float ru, float rv)            // 1 in its middle, 0 out of it
{
    const float a = (u - cu) / ru, b = (v - cv) / rv, d = a * a + b * b;
    return d >= 1 ? 0 : (1 - d) * (1 - d);
}

static float belt(float v, float at, float half) { return clampf((half - fabsf(v - at)) / 0.05f + 0.5f, 0, 1); }

static float ground_of(int b, float u, float v, float w)               // how light it is there, of 1
{
    if (b == AST_JUPITER) {
        const float q = v + 0.03f * sinf(u * 11.0f) * w;               // the belts' edges are not straight
        float k = 0.95f - 0.42f * belt(q, -0.22f, 0.10f) - 0.36f * belt(q, 0.24f, 0.08f) - 0.16f * belt(q, 0.50f, 0.05f) - 0.16f * belt(q, -0.52f, 0.06f);
        k -= 0.22f * clampf((fabsf(v) - 0.66f) * 4.0f, 0, 1);
        return k - 0.30f * spot(u, v, 0.32f, 0.33f, 0.24f, 0.13f) + 0.12f * spot(u, v, 0.32f, 0.33f, 0.36f, 0.2f);      // the great spot
    }
    if (b == AST_SATURN) {
        return 0.95f - 0.16f * belt(v, -0.30f, 0.14f) - 0.12f * belt(v, 0.34f, 0.14f) - 0.2f * clampf((fabsf(v) - 0.7f) * 4.0f, 0, 1);
    }
    if (b == AST_MARS) {
        const float dark = fmaxf(fmaxf(spot(u, v, 0.18f, 0.02f, 0.26f, 0.42f), spot(u, v, -0.42f, 0.28f, 0.5f, 0.2f)), spot(u, v, 0.45f, 0.42f, 0.42f, 0.2f));
        return 0.72f - 0.40f * dark + 0.6f * clampf((-v - 0.84f) * 9.0f, 0, 1);        // the ice at its pole
    }
    if (b == AST_MERCURY) {
        return 0.7f - 0.2f * spot(u, v, 0.3f, -0.3f, 0.4f, 0.4f) - 0.2f * spot(u, v, -0.2f, 0.4f, 0.5f, 0.35f);
    }
    return 0.97f;
}

static void globe(int b, float cx, float cy, float r, float phase)
{
    const float a = phase * 2.0f * (float)M_PI, sx = sinf(a), sz = -cosf(a);
    const int n = (int)ceilf(r + 1);
    for (int y = -n; y <= n; y++) {
        for (int x = -n; x <= n; x++) {
            const float d = sqrtf((float)(x * x + y * y)), in = r + 0.5f - d;
            if (in <= 0) {
                continue;
            }
            const float u = (float)x / (r + 0.5f), v = (float)y / (r + 0.5f), w = sqrtf(fmaxf(1.0f - u * u - v * v, 0));
            const float sun = b == AST_SUN ? 1.0f : clampf(u * sx + w * sz, 0, 1), shade = b == AST_SUN ? 0.72f + 0.28f * w : 0.30f + 0.70f * w;
            const float l = b == AST_SUN ? shade : ground_of(b, u, v, w) * shade * clampf(sqrtf(sun) * 1.4f, 0, 1);
            put((int)cx + x, (int)cy + y, 40 + (int)(930.0f * clampf(l, 0, 1)), (int)(255.0f * clampf(in, 0, 1)));
        }
    }
}

static void rings_of(float cx, float cy, float r, float open, int front)               // the half of them before the globe, or behind it
{
    const float a1 = r * 2.27f, a0 = r * 1.24f;
    const int n = (int)ceilf(a1 + 1);
    for (int y = front ? 0 : -n; y <= (front ? n : 0); y++) {
        for (int x = -n; x <= n; x++) {
            float cov = 0, ink = 0;
            for (int s = 0; s < 4; s++) {              // four rows of a pixel: they are thin
                const float q = ((float)y + ((float)s - 1.5f) * 0.25f) / open, d = sqrtf((float)(x * x) + q * q) / r;
                if (d * r < a1 && d * r > a0 && !(d > 1.95f && d < 2.03f)) {           // the gap Cassini saw
                    cov += 0.25f;
                    ink = d < 1.53f ? 330 : d < 1.95f ? 900 : 640;
                }
            }
            if (cov > 0) {
                put((int)cx + x, (int)cy + y, (int)ink, (int)(255.0f * cov));
            }
        }
    }
}

static void body_light(int b, float cx, float cy, float phase, float open, int mag10)
{
    if (b < 0) {                                       // a star is a point: the glass draws its cross
        const float k = clampf(1.0f - (float)mag10 / 55.0f, 0.3f, 1);
        glow(cx, cy, 30.0f * k + 6.0f, 560, 0.75f);
        for (int s = -1; s <= 1; s += 2) {
            for (int j = 0; j < 2; j++) {
                for (int i = 0; i < (int)(40.0f * k); i++) {
                    const int c = (int)(230.0f * (1.0f - (float)i / (40.0f * k)));
                    put((int)cx + (j ? 0 : s * i), (int)cy + (j ? s * i : 0), BRIGHT, c);
                }
            }
        }
        disc(cx, cy, 3.0f + 4.0f * k, BRIGHT);
    } else if (b == AST_MOON) {
        moon((int)cx, (int)cy, 37, phase);
    } else if (b == AST_SUN) {
        glow(cx, cy, 42, 620, 0.8f);
        globe(b, cx, cy, 23, 0.5f);
    } else if (b == AST_SATURN) {
        open = fmaxf(open, 0.07f);
        rings_of(cx, cy, 17.5f, open, 0);
        globe(b, cx, cy, 17.5f, 0.5f);
        rings_of(cx, cy, 17.5f, open, 1);
    } else {
        globe(b, cx, cy, b == AST_JUPITER ? 34.0f : b == AST_VENUS ? 28.0f : b == AST_MARS ? 25.0f : 19.0f, phase);
    }
}

/* --- the one picked, and those after it --- */

void side_star(const side_env_t *e, const side_star_t *s)
{
    char a[12], b[12], c[12];
    if (!s->have) {
        waiting(e, "WAITING FOR THE TIME");
        return;
    }
    const side_night_t night = { 0, s->minute, s->lat, s->lon, s->utc_min, -1 };
    uint32_t goes = s->goes;
    const int known = s->body < 0 || (s->ready && side_night_ahead(&night, 0));     // a body's times wait for the reckoning
    if (s->body >= 0 && known) {
        goes = next_of(s->body, !s->up, s->minute);
    }
    part_rows(MID_Y, MID_H);
    text(L, 105, s->picked || !s->up ? s->kind : "HIGHEST NOW", &FONT_SIDE_S, DIM);
    name_text(L, 153, s->name, 178, BRIGHT);
    fitted(L, 180, s->what, 272, TEXT);
    body_light(s->body, 742, 126, s->phase, s->open, s->mag10);
    snprintf(a, sizeof a, "%d\xB0", s->alt);
    snprintf(b, sizeof b, "%d\xB0", s->az);
    time_of(c, sizeof c, goes, s->utc_min);
    three(a, s->alt < 0 ? "UNDER" : "HIGH", 614, s->to, b, c, goes || !known ? s->up ? "SETS" : "RISES" : s->up ? "ALWAYS UP" : "NEVER UP");
    if (s->n) {
        text(L, 298, s->picked ? "AFTER IT" : "THEN", &FONT_SIDE_S, DIM);
        text_r(722, 298, "HIGH", &FONT_SIDE_S, DIM);
        text_r(R, 298, "TO", &FONT_SIDE_S, DIM);
    } else {
        text(L, 298, "NOTHING ELSE IN SIGHT YET", &FONT_SIDE_S, DIM);
    }
    for (int k = 0; k < s->n; k++) {
        const int y = 326 + k * 29, ink = s->pressed == K_ROW + k ? BRIGHT : 720;
        disc((float)L + 5, (float)y - 6, s->p[k].body ? 5.0f : 2.5f, s->p[k].body ? ink : 560);
        fitted(L + 20, y, s->p[k].name, 154, ink);
        snprintf(a, sizeof a, "%d\xB0", s->p[k].alt);
        text_r(722, y, a, &FONT_SIDE_S, ink);
        text_r(R, y, s->p[k].to, &FONT_SIDE_S, ink);
    }
    part_colour(e);
    part_close(e);
}

/* --- the night: from before it falls till after the day has come, a row for each --- */

#define NROW  38
#define NY0   122
static const uint8_t ROW_OF[6] = { AST_MOON, AST_MERCURY, AST_VENUS, AST_MARS, AST_JUPITER, AST_SATURN };

int side_night_at(int y) { return y >= NY0 && y < NY0 + 6 * NROW ? ROW_OF[(y - NY0) / NROW] : -1; }

void side_night(const side_env_t *e, const side_night_t *s)
{
    char t[40], a[8], b[8];
    if (!s->minute) {
        waiting(e, "WAITING FOR THE TIME");
        return;
    }
    side_night_ahead(s, NIGHT_STEPS);
    const int before = (s->minute + (uint32_t)s->utc_min) % 1440u < 720u;              // the night this day began with
    const uint32_t noon = N.noon + (before ? 0u : 1440u);
    uint32_t from = crosses(AST_SUN, SUN_EDGE, 0, noon, noon + 1440u), to = crosses(AST_SUN, SUN_EDGE, 1, from ? from : noon, noon + 1440u);
    const uint32_t dark0 = crosses(AST_SUN, DARK_EDGE, 0, noon, noon + 1440u), dark1 = crosses(AST_SUN, DARK_EDGE, 1, dark0 ? dark0 : noon, noon + 1440u);
    if (!from || !to) {                                // no night, or no day: from noon to noon
        from = noon;
        to = noon + 1440u;
    } else {                                           // to whole hours of home's
        from -= 30u + (from - 30u + (uint32_t)s->utc_min) % 60u;
        to += 30u + (60u - (to + 30u + (uint32_t)s->utc_min) % 60u) % 60u;
    }
    const float px = (float)(R - L) / (float)(to - from);
    const int foot = NY0 + 6 * NROW + 2;
    part_rows(MID_Y, MID_H);
    text(L, 105, before && s->minute < to ? "THIS NIGHT" : "TONIGHT", &FONT_SIDE_S, DIM);
    if (dark0 && dark1) {
        clock_text(a, sizeof a, dark0 * 60u, s->utc_min);
        clock_text(b, sizeof b, dark1 * 60u, s->utc_min);
        snprintf(t, sizeof t, "DARK %s-%s", a, b);
    } else {
        snprintf(t, sizeof t, "NOT QUITE DARK");
    }
    text_r(R, 105, t, &FONT_SIDE_S, DIM);
    for (int k = 0; k < 6; k++) {
        const int who = ROW_OF[k], y = NY0 + k * NROW, lit = s->lit == who, up = height_at(who, s->minute) >= (float)edge_of(who);
        const uint32_t goes = next_of(who, !up, s->minute);
        text(L, y + 15, astro_name(who), &FONT_SIDE_S, lit ? BRIGHT : up ? 760 : 480);
        if (goes) {
            time_of(a, sizeof a, goes, s->utc_min);
            snprintf(t, sizeof t, "%s %s", up ? "SETS" : "RISES", a);
        } else {
            snprintf(t, sizeof t, up ? "ALWAYS UP" : "NEVER UP");
        }
        text_r(R, y + 15, t, &FONT_SIDE_S, lit ? BRIGHT : up ? 700 : DIM);
        for (int x = L; x < R; x++) {                  // brighter the higher; by day the sky is before it
            const uint32_t at = from + (uint32_t)((float)(x - L) / px);
            const float h = height_at(who, at) / 100.0f, sun = height_at(AST_SUN, at) / 100.0f;
            const float night = clampf((-sun - 2.0f) / 8.0f, 0, 1);
            const int ink = h * 100.0f < (float)edge_of(who) ? 34 : (int)((190.0f + 780.0f * sinf(clampf(h, 0, 90) * D2R)) * (0.3f + 0.7f * night));
            ink_bar(x, y + 22, 1, 7, ink);
        }
    }
    for (uint32_t h = from; h <= to; h += 60u) {       // the hours
        const int x = L + (int)((float)(h - from) * px), hour = (int)((h + (uint32_t)s->utc_min) / 60u % 24u), every = to - from > 1000u ? 6 : 3;
        ink_bar(x < R ? x : R - 1, foot, 1, hour % every ? 3 : 6, hour % every ? 260 : DIM);
        if (hour % every == 0 && x > L + 6 && x < R - 6) {
            snprintf(t, sizeof t, "%02d", hour);
            text_c(x + 1, foot + 21, t, &FONT_LABEL, DIM);
        }
    }
    if (s->minute >= from && s->minute <= to) {        // now
        const int x = L + (int)((float)(s->minute - from) * px);
        for (int k = 0; k < 6; k++) {
            ink_bar(x - 2, NY0 + k * NROW + 19, 5, 13, SIDE_GROUND);
            ink_bar(x - 1, NY0 + k * NROW + 19, 2, 13, BRIGHT);
        }
    }
    part_colour(e);
    part_close(e);
}

/* --- the sun's day --- */

static int day_ink(float h)                            // the sky's light by the sun's height, degrees
{
    return h <= -18 ? 26 : h < -0.83f ? 26 + (int)(330.0f * powf((h + 18.0f) / 17.2f, 1.6f)) : 470 + (int)(330.0f * clampf(h / 35.0f, 0, 1));
}

static void row(int y, const char *name, const char *value)
{
    text(L, y, name, &FONT_SIDE_S, DIM);
    text_r(R, y, value, &FONT_SIDE_S, TEXT);
}

void side_sun(const side_env_t *e, const side_night_t *s)
{
    char t[40], a[8], b[8], c[8];
    if (!s->minute) {
        waiting(e, "WAITING FOR THE TIME");
        return;
    }
    side_night_ahead(s, NIGHT_STEPS);
    const uint32_t day = N.noon + 720u;                // home's midnight
    const uint32_t rise = crosses(AST_SUN, SUN_EDGE, 1, day, day + 1440u), set = crosses(AST_SUN, SUN_EDGE, 0, day, day + 1440u);
    const int up = height_at(AST_SUN, s->minute) >= SUN_EDGE;
    const uint32_t goes = next_of(AST_SUN, !up, s->minute);
    int top = DAY_K / 2, long0 = 0, long1 = 0;         // when it is highest; how long this day is, and the next
    for (int k = DAY_K / 2; k < DAY_K * 3 / 2; k++) {
        top = N.h[AST_SUN][k] > N.h[AST_SUN][top] ? k : top;
    }
    const float h0 = N.h[AST_SUN][top - 1], h1 = N.h[AST_SUN][top], h2 = N.h[AST_SUN][top + 1], bend = h0 - 2.0f * h1 + h2;
    const uint32_t noon = N.noon + (uint32_t)lroundf(((float)top + (bend < -0.01f ? 0.5f * (h0 - h2) / bend : 0.0f)) * (float)STEP);
    for (int k = 0; k < DAY_K; k++) {                  // the parts of each ten minutes it is up
        for (int d = 0; d < 2; d++) {
            const int i = DAY_K / 2 + d * DAY_K + k, p = N.h[AST_SUN][i] - SUN_EDGE, q = N.h[AST_SUN][i + 1] - SUN_EDGE;
            const float in = p >= 0 && q >= 0 ? 1.0f : p < 0 && q < 0 ? 0.0f : p >= 0 ? (float)p / (float)(p - q) : (float)q / (float)(q - p);
            *(d ? &long1 : &long0) += (int)lroundf(in * STEP * 60.0f);
        }
    }

    part_rows(MID_Y, MID_H);
    text(L, 105, !goes ? "THE SUN STAYS" : up ? "THE SUN SETS IN" : "THE SUN RISES IN", &FONT_SIDE_S, DIM);
    const int mins = goes ? (int)(goes - s->minute) : 0;
    if (!goes) {
        snprintf(t, sizeof t, up ? "UP" : "DOWN");
    } else if (mins >= 60) {
        snprintf(t, sizeof t, "%dH %02dM", mins / 60, mins % 60);
    } else {
        snprintf(t, sizeof t, "%dM", mins);
    }
    name_text(L, 153, t, 178, BRIGHT);
    const float now = height_at(AST_SUN, s->minute) / 100.0f;
    if (now >= 0) {
        snprintf(t, sizeof t, "%d\xB0 HIGH NOW", (int)lroundf(now));
    } else {
        snprintf(t, sizeof t, "%d\xB0 UNDER, %s", (int)lroundf(-now), now > -6 ? "LIGHT YET" : now > -18 ? "TWILIGHT" : "NIGHT");
    }
    text(L, 180, t, &FONT_SIDE_S, TEXT);
    body_light(AST_SUN, 742, 126, 0.5f, 0, 0);
    time_of(a, sizeof a, rise, s->utc_min);
    snprintf(b, sizeof b, "%d\xB0", (int)lroundf(height_at(AST_SUN, noon) / 100.0f));
    time_of(c, sizeof c, set, s->utc_min);
    three(a, "SUNRISE", 626, b, "AT NOON", c, "SUNSET");

    const int y0 = 284, high = 24;                     // the day from midnight to midnight, as light as it is
    for (int x = L; x < R; x++) {
        ink_bar(x, y0, 1, high, day_ink(height_at(AST_SUN, day + (uint32_t)((x - L) * 1440 / (R - L))) / 100.0f));
    }
    ink_bar(L, y0 - 1, R - L, 1, 200);
    ink_bar(L, y0 + high, R - L, 1, 200);
    for (int k = 1; k < 4; k++) {
        const int x = L + (R - L) * k / 4;
        ink_bar(x, y0 + high + 1, 1, 4, DIM);
        snprintf(t, sizeof t, "%02d", k * 6);
        text_c(x + 1, y0 + high + 18, t, &FONT_LABEL, DIM);
    }
    const int nx = L + (int)((s->minute - day) * (uint32_t)(R - L) / 1440u);
    ink_bar(nx - 2, y0 - 5, 5, high + 10, SIDE_GROUND);
    ink_bar(nx - 1, y0 - 5, 2, high + 10, BRIGHT);

    snprintf(t, sizeof t, "%dH %02dM", (long0 + 30) / 3600, (long0 + 30) / 60 % 60);
    row(347, "DAYLIGHT", t);
    const int more = (int)lroundf((float)(long1 - long0) / 60.0f);
    if (more) {
        snprintf(t, sizeof t, "%d MIN %s", abs(more), more > 0 ? "LONGER" : "SHORTER");
    } else {
        snprintf(t, sizeof t, "AS LONG");
    }
    row(371, "TOMORROW", t);
    const uint32_t dusk = crosses(AST_SUN, DUSK_EDGE, 0, day + 720u, day + 2160u);
    time_of(a, sizeof a, dusk, s->utc_min);
    row(395, "LIGHT TILL", dusk ? a : "ALL NIGHT");
    part_colour(e);
    part_close(e);
}

/* --- the moon --- */

static const char *moon_word(float p)
{
    static const char *const W[8] = { "NEW", "WAXING", "1ST QTR", "WAXING", "FULL", "WANING", "LAST QTR", "WANING" };
    static const float AT[8] = { 0.03f, 0.22f, 0.28f, 0.47f, 0.53f, 0.72f, 0.78f, 0.97f };
    int k = 0;
    while (k < 8 && p >= AT[k]) {
        k++;
    }
    return W[k % 8];
}

void side_moon(const side_env_t *e, const side_night_t *s)
{
    static const char *const W[4] = { "1ST", "FULL", "LAST", "NEW" };
    static const float AT[4] = { 0.25f, 0.5f, 0.75f, 0.0f };
    char t[40], a[8], b[8];
    if (!s->minute) {
        waiting(e, "WAITING FOR THE TIME");
        return;
    }
    side_night_ahead(s, NIGHT_STEPS);
    const float p = (float)phase_of(astro_day(s->minute * 60u));
    const int south = s->lat < 0, up = height_at(AST_MOON, s->minute) >= SUN_EDGE;
    const uint32_t rise = next_of(AST_MOON, 1, s->minute), set = next_of(AST_MOON, 0, s->minute);
    part_rows(MID_Y, MID_H);
    text(L, 105, up ? "THE MOON IS UP" : "THE MOON IS DOWN", &FONT_SIDE_S, DIM);
    name_text(L, 153, moon_word(p), 178, BRIGHT);
    snprintf(t, sizeof t, "%d%% LIT", (int)lroundf((1.0f - cosf(p * 2.0f * (float)M_PI)) * 50.0f));
    text(L, 180, t, &FONT_SIDE_S, TEXT);
    moon(742, 130, 41, south ? 1.0f - p : p);
    time_of(a, sizeof a, up ? set : rise, s->utc_min);
    time_of(b, sizeof b, up ? rise : set, s->utc_min);
    snprintf(t, sizeof t, "%d", (int)lroundf(p * 29.53f));
    three(a, up ? "SETS" : "RISES", 612, b, up ? "RISES" : "SETS", t, "DAYS OLD");
    int first = 0;
    for (int k = 1; k < 4; k++) {
        first = N.next[k] < N.next[first] ? k : first;
    }
    for (int k = 0; k < 4; k++) {                      // the next four, in their order
        const int i = (first + k) % 4, x = L + 34 + k * 68;
        text_c(x, 292, W[i], &FONT_SIDE_S, k ? DIM : TEXT);
        moon(x, 326, 20, south ? 1.0f - AT[i] : AT[i]);
        if (i == 3) {
            ring((float)x, 326, 20, 1.0f, 300);
        }
        date_of(t, sizeof t, N.next[i], s->utc_min);
        text_c(x, 370, t, &FONT_SIDE_S, k ? 640 : BRIGHT);
        const int in = (int)(((int64_t)N.next[i] + s->utc_min * 60) / 86400 - ((int64_t)s->minute + s->utc_min) / 1440);
        if (in > 1) {
            snprintf(t, sizeof t, "IN %d DAYS", in);
        } else {
            snprintf(t, sizeof t, in == 1 ? "TOMORROW" : "TODAY");
        }
        text_c(x, 390, t, &FONT_LABEL, DIM);
    }
    part_colour(e);
    part_close(e);
}

/* --- the observatory: the six --- */

enum { D_SUN, D_MOON, D_STAR, D_ALT, D_AZ, DIALS };

static CORE_BIG struct {
    dial_t sun, moon, star, alt, az, lamps;
    int    once;
    side_heavens_t g;
    float  clock, stars, high, way;    // where the hands are, degrees
    float  drawn[DIALS];
} T;

static float day_angle(float minute) { return (minute - 720.0f) * 0.25f * D2R; }       // noon at the top

static void round_poly(const piece_t *cv, const dial_t *c, float a0, float a1, float r0, float r1, uint32_t ink)
{
    const float X = (float)c->cx, Y = (float)c->cy;
    const float q[8] = { X + sinf(a0) * r0, Y - cosf(a0) * r0, X + sinf(a0) * r1, Y - cosf(a0) * r1, X + sinf(a1) * r1, Y - cosf(a1) * r1, X + sinf(a1) * r0, Y - cosf(a1) * r0 };
    poly6(cv, q, 4, ink, 1);
}

static void moon6(const piece_t *cv, float cx, float cy, float r, float phase)
{
    const float a = phase * 2.0f * (float)M_PI, k = cosf(a), side = phase < 0.5f ? 1.0f : -1.0f;
    for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) {
        uint32_t *to = row_of(cv, y);
        for (int x = (int)(cx - r - 1); to && x <= (int)(cx + r + 1); x++) {
            const float dx = (float)x - cx, dy = (float)y - cy, d = sqrtf(dx * dx + dy * dy), half = sqrtf(fmaxf(r * r - dy * dy, 0));
            const float lit = cover(side * dx - k * half + 0.5f);
            put6(cv, to, x, mixc(m(0x22304Au), m(0xF2F6FFu), lit), cover(r + 0.5f - d));
        }
    }
}

static uint32_t sky_ink(float h)                       // the sky by the sun's height, in the sun's clock
{
    if (h >= -0.83f) {
        return mixc(o(0xE8A33Cu), o(0xFFD98Au), h / 35.0f);
    }
    return h <= -18.0f ? m(0x101B38u) : mixc(m(0x101B38u), o(0xB8643Cu), powf((h + 18.0f) / 17.2f, 1.8f));
}

static void draw_still(const piece_t *cv)
{
    static const lamp6_t LAMP[HEAVEN_LAMPS] = {
        { "DAY", RADIO, 0 }, { "DARK", WIRE, 0 }, { "DUSK", RADIO, 0 }, { "MOON", HIGH, 0 }, { "CLIMBS", GOOD, 1 }, { "SINKS", RADIO, 1 }, { "EYE", GOOD, 0 }, { "LOW", CLOSE, 0 },
    };
    _Static_assert(HEAVEN_LAMPS == LAMPS6, "the panel has so many");
    char t[8];
    const uint32_t hi = m(HIGH), dim = m(DIMF);
    const dial_t *c = &T.sun;                          // the sun's clock
    const float R6 = (float)c->rad;                    // they are all one size
    for (int k = 0; k < DAY_K; k++) {                  // today, as light as it is
        const float h = N.at >= ROW_STEPS ? (float)N.h[AST_SUN][DAY_K / 2 + k] / 100.0f : -18.0f;
        round_poly(cv, c, day_angle((float)k * STEP), day_angle((float)(k + 1) * STEP + 1.0f), R6 * 0.80f, R6 * 0.94f, sky_ink(h));
    }
    for (int k = 0; k < 24; k += 2) {
        const float a = day_angle((float)k * 60.0f);
        tick6(cv, c, a, R6 * (k % 6 ? 0.72f : 0.66f), R6 * 0.78f, k % 6 ? 1.0f : 1.15f, k % 6 ? dim : hi);
        if (k % 6 == 0) {
            snprintf(t, sizeof t, "%d", k ? k : 24);
            fig6(cv, fig6_font(least6(0.2f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.5f, (float)c->cy - cosf(a) * R6 * 0.5f, hi);
        }
    }

    c = &T.moon;                                       // the moon's month: new at the top
    for (int k = 0; k < 8; k++) {
        const int big = k % 2 == 0;
        tick6(cv, c, (float)k * 45.0f * D2R, R6 * (big ? 0.8f : 0.86f), R6 * 0.935f, big ? 1.15f : 1.0f, big ? hi : dim);
    }

    c = &T.star;                                       // the stars' clock
    for (int k = 0; k < 24; k++) {
        const float a = (float)k * 15.0f * D2R;
        const int big = k % 6 == 0;
        tick6(cv, c, a, R6 * (big ? 0.78f : k % 2 ? 0.88f : 0.84f), R6 * 0.935f, big ? 1.15f : 1.0f, big ? hi : dim);
        if (big) {
            snprintf(t, sizeof t, "%d", k);
            fig6(cv, fig6_font(least6(0.2f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.6f, (float)c->cy - cosf(a) * R6 * 0.6f, hi);
        }
    }
    fig6(cv, &FONT_FIG_S, "STAR TIME", (float)c->cx, (float)c->cy + R6 * 0.32f, dim);

    c = &T.alt;                                        // how high: the ground under, the sky over
    for (int y = c->cy; y < c->cy + c->rad; y++) {
        const float half = sqrtf(fmaxf(R6 * R6 * 0.90f - (float)((y - c->cy) * (y - c->cy)), 0));
        fill6(cv, c->cx - (int)half, y, 2 * (int)half + 1, 1, m(0x02050Cu), 0.75f);
    }
    line6(cv, (float)c->cx - R6 * 0.94f, (float)c->cy, (float)c->cx + R6 * 0.94f, (float)c->cy, 1.0f, dim, 1);
    for (int v = -90; v <= 90; v += 10) {
        const float a = (90.0f - (float)v) * D2R;
        const int big = v % 30 == 0;
        tick6(cv, c, a, R6 * (big ? 0.8f : 0.875f), R6 * 0.935f, big ? 1.15f : 1.0f, v < 0 ? dim : v < 15 ? o(CLOSE) : hi);
        if (big && v > 0) {
            snprintf(t, sizeof t, "%d", v);
            fig6(cv, fig6_font(least6(0.18f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.62f, (float)c->cy - cosf(a) * R6 * 0.62f, hi);
        }
    }
    fig6(cv, &FONT_FIG_S, "HIGH", (float)c->cx - R6 * 0.42f, (float)c->cy - R6 * 0.38f, dim);

    card6_face(cv, &T.az);
    lamps6(cv, &T.lamps, LAMP, dial6.lit & 255, "NOW");
}

static const six_t HEAVENS = { { &T.sun, &T.moon, &T.star, &T.alt, &T.az, NULL }, NULL, draw_still };

static int heavens_still(const side_env_t *e, int lamps, int rows)
{
    if (!T.once) {
        T.once = 1;
        dial_t *const D[6] = { &T.sun, &T.moon, &T.star, &T.alt, &T.az, &T.lamps };
        for (int k = 0; k < 6; k++) {
            *D[k] = dial6_at(k);
        }
    }
    return still6(e, &HEAVENS, (lamps & 255) | N.no << 8, rows);       // another day has another ring
}

static void draw_dial(int d, const piece_t *cv)
{
    if (!T.g.have) {
        return;
    }
    if (d == D_SUN) {
        pointer6(cv, &T.sun, (T.clock - 180.0f) * D2R, 0.86f);
    } else if (d == D_MOON) {
        const dial_t *c = &T.moon;
        const float R6 = (float)c->rad, a = T.g.phase * 360.0f * D2R, x = (float)c->cx + sinf(a) * R6 * 0.87f, y = (float)c->cy - cosf(a) * R6 * 0.87f;
        moon6(cv, (float)c->cx, (float)c->cy, R6 * 0.60f, T.g.seen);
        disc6(cv, x, y, R6 * 0.11f, m(0x050C1Cu), 1);
        disc6(cv, x, y, R6 * 0.075f, o(RADIO), 1);
    } else if (d == D_STAR) {
        static const float hour[8] = { -0.05f, 0.14f, 0.05f, 0.14f, 0.04f, -0.5f, -0.04f, -0.5f };
        const float R6 = (float)T.star.rad, X = (float)T.star.cx, Y = (float)T.star.cy;
        turned6(cv, X, Y, T.stars * D2R, hour, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);
        turned6(cv, X, Y, T.stars * D2R, hour, 4, R6, 0, 0, o(WIRE), 1);
        pointer6(cv, &T.star, T.stars * 24.0f * D2R, 0.86f);
    } else if (d == D_ALT) {                           // the telescope
        static const float tube[8] = { -0.08f, 0.2f, 0.08f, 0.2f, 0.065f, -0.66f, -0.065f, -0.66f }, hood[8] = { -0.1f, -0.66f, 0.1f, -0.66f, 0.1f, -0.8f, -0.1f, -0.8f };
        const dial_t *c = &T.alt;
        const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy, a = (90.0f - T.high) * D2R;
        turned6(cv, X, Y, a, tube, 4, R6, R6 * 0.02f, R6 * 0.04f, 0, 0.5f);
        turned6(cv, X, Y, a, tube, 4, R6, 0, 0, o(WIRE), 1);
        turned6(cv, X, Y, a, hood, 4, R6, 0, 0, m(HIGH), 1);
        disc6(cv, X, Y, R6 * 0.12f, m(0x0B1424u), 1);
        loop6(cv, X, Y, R6 * 0.12f, 1.0f, m(0x7F95ADu), 1);
    } else {
        static const float shaft[8] = { -0.03f, 0.44f, 0.03f, 0.44f, 0.03f, -0.36f, -0.03f, -0.36f }, head[6] = { 0, -0.60f, 0.12f, -0.32f, -0.12f, -0.32f };
        const float R6 = (float)T.az.rad, X = (float)T.az.cx, Y = (float)T.az.cy, a = T.way * D2R;
        card6(cv, &T.az, 0);
        turned6(cv, X, Y, a, shaft, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);
        turned6(cv, X, Y, a, shaft, 4, R6, 0, 0, o(WIRE), 1);
        turned6(cv, X, Y, a, head, 3, R6, 0, 0, o(WIRE), 1);
        disc6(cv, X, Y, R6 * 0.07f, m(HIGH), 1);
    }
}

static int s_lamps = -1;

static float round_to(float from, float to, float k) { return from + remainderf(to - from, 360.0f) * k; }

static void heavens_move(const side_env_t *e, const side_heavens_t *g, float dt, int all)
{
    const float k5 = 1.0f - expf(-dt / 0.45f);
    const int other = T.g.have != g->have;
    T.g = *g;
    if (all) {
        s_lamps = dial6.lit;
        still6_lay();
    } else {
        part_on(MID_Y, MID_H);
    }
    T.clock = round_to(T.clock, g->clock * 0.25f, k5);
    T.stars = round_to(T.stars, g->star, k5);
    T.high += (g->alt - T.high) * k5;
    T.way = round_to(T.way, g->az, k5);
    const float want[DIALS] = { T.clock * D2R, g->phase * 360.0f * D2R, T.stars * D2R * 8.0f, T.high * D2R, T.way * D2R };
    for (int d = 0; d < DIALS; d++) {
        if (!all && !other && fabsf(want[d] - T.drawn[d]) < 0.006f) {
            continue;
        }
        const dial_t *c = HEAVENS.glass[d];
        const int box[4] = { c->cx - c->rad, c->cy - c->rad, c->cx + c->rad + 1, c->cy + c->rad + 1 };
        T.drawn[d] = want[d];
        paint6(e, box, draw_dial, d, all);
    }
}

int side_heavens_ahead(const side_env_t *e, int lamps, int rows) { return N.at >= NIGHT_STEPS && heavens_still(e, lamps, rows); }

void side_heavens(const side_env_t *e, const side_heavens_t *g, float dt, int fresh)
{
    words_t t;
    if (!heavens_still(e, g->lamps, SIX_H)) {
        return;
    }
    memset(t, 0, sizeof t);
    snprintf(t[W_NAME], 48, "%.18s", g->have ? g->name : "");
    snprintf(t[W_TYPE], 48, "%s", g->have ? g->kind : "WAITING");
    if (g->have) {
        snprintf(t[W_SAY], 48, "%s", g->say);
        snprintf(t[W_KT], 48, "%d\xB0", (int)lroundf(g->alt));
        snprintf(t[W_ALT], 48, "%d\xB0", (int)lroundf(g->az) % 360);
        snprintf(t[W_HEAD], 48, "%.1f", (double)g->mag);
    }
    if (fresh || s_lamps != dial6.lit) {
        words_all(e, t, "HIGH", "TO", "MAG");
        heavens_move(e, g, dt, 1);
        part_close(e);
        return;
    }
    heavens_move(e, g, dt, 0);
    words_step(e, t);
}
#endif
