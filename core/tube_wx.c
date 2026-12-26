/* the side's pages while the glass shows the weather: now in words and numbers, the station's six instruments, the next
 * days. the sky and the 24 hours are tube_pages.c's, the planes and the ships have them too. what the instruments are made
 * of is tube_dial.c's.
 *
 * the six: the thermometer, its second hand how it feels; the barometer, its second hand where the pressure goes within
 * twelve hours, as one sets the hand of the brass ones; the hygrometer; the wind's speed, the second hand its gusts; where
 * it blows from, north at the top; and the lights: the forecast's warnings, and what falls or freezes now */
#include "tube_side.h"
#if RADAR_TUBE
#include "tube_dial.h"
#include "tube_ink.h"
#include "tube_wx.h"
#include "weather.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the sky as a small picture, in the lamp's light: the dial's own (ui_weather.c wx_pic) --- */

static void puffs(float cx, float cy, float w, float more, int ink)
{
    disc(cx - 0.22f * w, cy + 0.02f * w, 0.20f * w + more, ink);
    disc(cx + 0.02f * w, cy - 0.10f * w, 0.27f * w + more, ink);
    disc(cx + 0.26f * w, cy + 0.03f * w, 0.18f * w + more, ink);
    ink_bar((int)(cx - 0.22f * w), (int)(cy + 0.02f * w), (int)(0.48f * w), (int)(0.20f * w + more), ink);
}

static void sun_light(float cx, float cy, float r)
{
    disc(cx, cy, r, BRIGHT);
    for (int k = 0; k < 8; k++) {
        const float a = (float)k * 45.0f * D2R, s = sinf(a), c = cosf(a);
        line(cx + s * r * 1.45f, cy - c * r * 1.45f, cx + s * r * 1.9f, cy - c * r * 1.9f, 2.0f, BRIGHT);
    }
}

void sky_light(int kind, int night, float cx, float cy, float s)
{
    const int cloud = night ? 560 : 760, over = kind == WX_PARTLY;
    if (kind == WX_CLEAR || over) {
        const float x = over ? cx - s * 0.15f : cx, y = over ? cy - s * 0.15f : cy;
        if (night) {
            moon((int)x, (int)y, (int)(s * (over ? 0.21f : 0.3f)), 0.16f);
        } else {
            sun_light(x, y, s * (over ? 0.16f : 0.23f));
        }
        if (!over) {
            return;
        }
    }
    if (kind == WX_FOG) {
        for (int k = 0; k < 4; k++) {
            const float y = cy - s * 0.24f + (float)k * s * 0.16f, in = k & 1 ? s * 0.08f : 0;
            line(cx - s * 0.38f + in, y, cx + s * 0.38f - (k & 1 ? 0 : s * 0.08f), y, 3.0f, cloud);
        }
        return;
    }
    const float x = over ? cx + s * 0.07f : cx, y = over ? cy + s * 0.12f : kind == WX_CLOUDY ? cy : cy - s * 0.1f, w = s * (over ? 0.74f : 0.86f);
    puffs(x, y, w, 2.5f, SIDE_GROUND);                 // a dark rim: it stands before the sun
    puffs(x, y, w, 0, cloud);
    if (kind == WX_DRIZZLE || kind == WX_RAIN || kind == WX_SNOW) {
        for (int k = 0; k < 3; k++) {
            const float dx = cx + ((float)k - 1.0f) * s * 0.22f, dy = cy + s * (k == 1 ? 0.30f : 0.24f);
            if (kind == WX_RAIN) {
                line(dx, dy, dx - s * 0.06f, dy + s * 0.17f, 2.2f, BRIGHT);
            } else {
                disc(dx, dy + s * 0.07f, kind == WX_SNOW ? s * 0.055f : s * 0.035f, BRIGHT);
            }
        }
    } else if (kind == WX_STORM) {
        line(cx + s * 0.06f, cy + s * 0.13f, cx - s * 0.07f, cy + s * 0.29f, 2.4f, BRIGHT);
        line(cx - s * 0.07f, cy + s * 0.29f, cx + s * 0.07f, cy + s * 0.29f, 2.4f, BRIGHT);
        line(cx + s * 0.07f, cy + s * 0.29f, cx - s * 0.05f, cy + s * 0.46f, 2.4f, BRIGHT);
    }
}

/* --- now --- */

void side_now(const side_env_t *e, const side_now_t *s)
{
    char t[40], v[16];
    if (!s->have) {
        waiting(e, "WAITING FOR THE FORECAST");
        return;
    }
    part_rows(MID_Y, MID_H);
    snprintf(t, sizeof t, "FEELS %d\xB0", (int)lroundf((float)s->feels10 / 10.0f));
    text(L, 105, t, &FONT_SIDE_S, DIM);
    snprintf(t, sizeof t, "%d\xB0%c", (int)lroundf((float)s->t10 / 10.0f), s->deg);
    text(L - 3, 153, t, &FONT_SIDE_L, BRIGHT);
    text(L, 180, s->say, &FONT_SIDE_S, TEXT);
    sky_light(s->kind, s->night, 744, 130, 76);

    snprintf(t, sizeof t, "%d%%", s->humid);
    snprintf(v, sizeof v, "%d%%", s->cloud);
    three(t, "HUMID", 608, v, "CLOUD", s->air, s->air_k);
    for (int k = 0; k < SIDE_NW; k++) {                // what comes: a line each
        const int y = 293 + k * 26, lit = s->row[k].lit;
        if (lit) {                                     // a warning: a lamp before it
            ink_bar(L, y - 12, 4, 13, BRIGHT);
        }
        text(L + (lit ? 11 : 0), y, s->row[k].name, &FONT_SIDE_S, lit ? BRIGHT : DIM);
        text_r(R, y, s->row[k].value, &FONT_SIDE_S, lit ? BRIGHT : TEXT);
    }
    part_colour(e);
    part_close(e);
}

/* --- the next days: how warm from the night to the day, all of them on one scale --- */

void side_days(const side_env_t *e, const side_days_t *s)
{
    char t[16];
    if (!s->n) {
        waiting(e, "WAITING FOR THE FORECAST");
        return;
    }
    int lo = s->d[0].lo10, hi = s->d[0].hi10;
    for (int k = 1; k < s->n; k++) {
        lo = s->d[k].lo10 < lo ? s->d[k].lo10 : lo;
        hi = s->d[k].hi10 > hi ? s->d[k].hi10 : hi;
    }
    hi = hi < lo + 60 ? lo + 60 : hi;
    const int x0 = L + 88, x1 = R - 42, step = 71, ice = s->deg == 'F' ? 320 : 0;
    const float px = (float)(x1 - x0) / (float)(hi - lo);
    part_rows(MID_Y, MID_H);
    text(L, 105, "NEXT DAYS", &FONT_SIDE_S, DIM);
    snprintf(t, sizeof t, "\xB0%c", s->deg);
    text_r(R, 105, t, &FONT_SIDE_S, DIM);
    if (ice > lo && ice < hi) {                        // where water freezes
        const int x = x0 + (int)lroundf((float)(ice - lo) * px);
        for (int y = 122; y < 396; y += 6) {
            ink_bar(x, y, 1, 3, 230);
        }
    }
    for (int k = 0; k < s->n; k++) {
        const int y = 118 + k * step, bar = y + 48;
        const int xa = x0 + (int)lroundf((float)(s->d[k].lo10 - lo) * px), xb = x0 + (int)lroundf((float)(s->d[k].hi10 - lo) * px);
        sky_light(s->d[k].kind, 0, (float)L + 24, (float)y + 31, 44);
        text(L + 62, y + 20, s->d[k].day, &FONT_SIDE_S, BRIGHT);
        text_r(R, y + 20, s->d[k].say, &FONT_SIDE_S, DIM);
        line((float)x0, (float)bar, (float)x1, (float)bar, 1.0f, 130);
        line((float)xa, (float)bar, (float)xb, (float)bar, 5.0f, 720);
        disc((float)xb, (float)bar, 4.5f, BRIGHT);
        disc((float)xa, (float)bar, 3.5f, 420);
        snprintf(t, sizeof t, "%d", (int)lroundf((float)s->d[k].lo10 / 10.0f));
        text_r(xa - 9, bar + 5, t, &FONT_SIDE_S, DIM);
        snprintf(t, sizeof t, "%d", (int)lroundf((float)s->d[k].hi10 / 10.0f));
        text(xb + 11, bar + 5, t, &FONT_SIDE_S, BRIGHT);
        if (k < s->n - 1) {
            ink_bar(L, y + step - 5, R - L, 1, 100);
        }
    }
    part_colour(e);
    part_close(e);
}

/* --- the station: the six --- */

enum { D_TEMP, D_PRES, D_HUMID, D_WIND, D_FROM, DIALS };

typedef struct { float lo, hi, tick, big, word; const char *form; } scale_t;     // a tick every, a longer one, its figure

static const scale_t WARM[2] = { { -30, 50, 2, 10, 20, "%.0f" }, { -20, 120, 5, 20, 40, "%.0f" } };
static const scale_t PRES[3] = { { 960, 1060, 2, 10, 40, "%.0f" }, { 720, 790, 2, 10, 20, "%.0f" }, { 28.4f, 31.2f, 0.1f, 0.5f, 1, "%.0f" } };
static const scale_t WIND[4] = { { 0, 120, 5, 20, 20, "%.0f" }, { 0, 35, 1, 5, 5, "%.0f" }, { 0, 80, 2, 10, 20, "%.0f" }, { 0, 70, 2, 10, 10, "%.0f" } };
static const scale_t FULL = { 0, 100, 5, 20, 20, "%.0f" };

static CORE_BIG struct {
    dial_t temp, pres, humid, wind, from, lamps;
    int    once;
    side_station_t g;                  // the units its faces are made in, and what it says
    int    kind;                       // of the units, as the still part has them
    float  t, feels, p, goes, h, w, gust, way;         // where the hands are
    float  drawn[DIALS];
} T;

static float angle_of(const scale_t *s, float v) { return (-135.0f + 270.0f * (clampf(v, s->lo, s->hi) - s->lo) / (s->hi - s->lo)) * D2R; }

static uint32_t warm_colour(float c10)                 // the dial's colours of how warm (ui_weather.c temp_colour)
{
    static const int16_t AT[WX_WARM_N] = WX_WARM_AT;
    static const uint32_t IN[WX_WARM_N] = WX_WARM_IN;
    int k = 1;
    while (k < WX_WARM_N - 1 && c10 > (float)AT[k]) {
        k++;
    }
    return mixc(IN[k - 1], IN[k], (c10 - (float)AT[k - 1]) / (float)(AT[k] - AT[k - 1]));
}

static void scale6(const piece_t *cv, const dial_t *c, const scale_t *s, const char *name, int warm)
{
    const float R6 = (float)c->rad;
    const int n = (int)lroundf((s->hi - s->lo) / s->tick);
    char t[12];
    for (int k = 0; k <= n; k++) {
        const float v = s->lo + (float)k * s->tick, q = v / s->big, w = v / s->word, a = angle_of(s, v);
        const int big = fabsf(q - roundf(q)) < 0.01f;
        const float c10 = warm == 2 ? (v - 32.0f) * 50.0f / 9.0f : v * 10.0f;          // tenths of degrees C
        tick6(cv, c, a, R6 * (big ? 0.8f : 0.875f), R6 * 0.935f, big ? 1.15f : 1.0f, warm ? o(warm_colour(c10)) : m(HIGH));
        if (fabsf(w - roundf(w)) < 0.01f) {
            snprintf(t, sizeof t, s->form, (double)v);
            fig6(cv, fig6_font(strlen(t) > 3 ? 8.0f : least6(0.2f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.62f, (float)c->cy - cosf(a) * R6 * 0.62f, m(HIGH));
        }
    }
    fig6(cv, &FONT_FIG_S, name, (float)c->cx, (float)c->cy + R6 * 0.62f, m(DIMF));
}

static void lamps_face(const piece_t *cv)
{
    static const lamp6_t LAMP[STATION_LAMPS] = {
        { "STORM", SOS, 0 }, { "PRESS", RADIO, 0 }, { "AIR", RADIO, 0 }, { "GAMMA", SOS, 0 }, { "RAIN", WIRE, 0 }, { "SNOW", HIGH, 0 }, { "FOG", CLOSE, 0 }, { "FROST", WIRE, 0 },
    };
    _Static_assert(STATION_LAMPS == LAMPS6, "the panel has so many");
    lamps6(cv, &T.lamps, LAMP, dial6.lit & 255, "SIGNS");
}

static void draw_still(const piece_t *cv)
{
    static const char *const PN[3] = { "HPA", "MMHG", "INHG" }, *const WN[4] = { "KM/H", "M/S", "MPH", "KNOTS" };
    const int f = T.kind & 1, p = T.kind >> 1 & 3, w = T.kind >> 3 & 3;
    scale6(cv, &T.temp, &WARM[f], f ? "DEG F" : "DEG C", f ? 2 : 1);
    scale6(cv, &T.pres, &PRES[p], PN[p], 0);
    scale6(cv, &T.humid, &FULL, "HUMID %", 0);
    scale6(cv, &T.wind, &WIND[w], WN[w], 0);
    card6_face(cv, &T.from);
    lamps_face(cv);
}

static const six_t STATION = { { &T.temp, &T.pres, &T.humid, &T.wind, &T.from, NULL }, NULL, draw_still };

static int station_still(const side_env_t *e, const side_station_t *g, int rows)
{
    if (!T.once) {
        T.once = 1;
        dial_t *const D[6] = { &T.temp, &T.pres, &T.humid, &T.wind, &T.from, &T.lamps };
        for (int k = 0; k < 6; k++) {
            *D[k] = dial6_at(k);
        }
    }
    T.kind = (g->fahrenheit ? 1 : 0) | g->pres_unit << 1 | g->wind_unit << 3;
    return still6(e, &STATION, (g->lamps & 255) | T.kind << 8, rows);      // other units are another face, as another lamp is
}

static void second_hand(const piece_t *cv, const dial_t *c, float a)        // the amber one, under the first
{
    static const float shaft[8] = { -0.02f, 0.18f, 0.02f, 0.18f, 0.02f, -0.62f, -0.02f, -0.62f }, tip[6] = { -0.075f, -0.6f, 0.075f, -0.6f, 0, -0.84f };
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    turned6(cv, X, Y, a, shaft, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.4f);
    turned6(cv, X, Y, a, shaft, 4, R6, 0, 0, o(RADIO), 1);
    turned6(cv, X, Y, a, tip, 3, R6, 0, 0, o(RADIO), 1);
}

static void draw_dial(int d, const piece_t *cv)
{
    const int f = T.kind & 1, p = T.kind >> 1 & 3, w = T.kind >> 3 & 3;
    if (!T.g.have) {
        return;
    }
    if (d == D_TEMP) {
        second_hand(cv, &T.temp, angle_of(&WARM[f], T.feels));
        pointer6(cv, &T.temp, angle_of(&WARM[f], T.t), 0.9f);
    } else if (d == D_PRES) {
        second_hand(cv, &T.pres, angle_of(&PRES[p], T.goes));
        pointer6(cv, &T.pres, angle_of(&PRES[p], T.p), 0.9f);
    } else if (d == D_HUMID) {
        pointer6(cv, &T.humid, angle_of(&FULL, T.h), 0.9f);
    } else if (d == D_WIND) {
        second_hand(cv, &T.wind, angle_of(&WIND[w], T.gust));
        pointer6(cv, &T.wind, angle_of(&WIND[w], T.w), 0.9f);
    } else {                                           // the vane: its tail where the wind comes from, its head where it goes
        static const float shaft[8] = { -0.03f, -0.3f, 0.03f, -0.3f, 0.03f, 0.46f, -0.03f, 0.46f }, head[8] = { 0, -0.52f, 0.13f, -0.2f, 0, -0.28f, -0.13f, -0.2f };
        static const float left[8] = { 0, 0.3f, -0.13f, 0.4f, -0.13f, 0.58f, 0, 0.48f }, right[8] = { 0, 0.3f, 0.13f, 0.4f, 0.13f, 0.58f, 0, 0.48f };
        const float R6 = (float)T.from.rad, X = (float)T.from.cx, Y = (float)T.from.cy, a = (T.way + 180.0f) * D2R;
        const uint32_t ink = o(WIRE);
        card6(cv, &T.from, 0);
        if (T.g.wind <= 0) {
            fig6(cv, &FONT_FIG_S, "CALM", X, Y, m(DIMF));
            return;
        }
        turned6(cv, X, Y, a, shaft, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);
        turned6(cv, X, Y, a, shaft, 4, R6, 0, 0, ink, 1);
        turned6(cv, X, Y, a, head, 4, R6, 0, 0, ink, 1);
        turned6(cv, X, Y, a, left, 4, R6, 0, 0, ink, 1);
        turned6(cv, X, Y, a, right, 4, R6, 0, 0, ink, 1);
    }
}

static float turn180(float deg) { return remainderf(deg, 360.0f); }

static int s_lamps = -1;

static void station_move(const side_env_t *e, const side_station_t *g, float dt, int all)
{
    const int other = memcmp(&T.g, g, sizeof *g) != 0;
    const float k5 = 1.0f - expf(-dt / 0.5f);
    T.g = *g;
    if (all) {                                         // the page comes up with its hands from their stops
        s_lamps = dial6.lit;
        still6_lay();
    } else {
        part_on(MID_Y, MID_H);
    }
#define GO(v, aim) (v) += ((aim) - (v)) * k5
    GO(T.t, g->t);
    GO(T.feels, g->feels);
    GO(T.p, g->pres);
    GO(T.goes, g->goes);
    GO(T.h, g->humid);
    GO(T.w, g->wind);
    GO(T.gust, g->gust);
#undef GO
    T.way = fmodf(T.way + turn180(g->from - T.way) * k5 + 360.0f, 360.0f);
    const int f = T.kind & 1, p = T.kind >> 1 & 3, w = T.kind >> 3 & 3;
    const float want[DIALS] = { angle_of(&WARM[f], T.t) + angle_of(&WARM[f], T.feels) * 1.01f, angle_of(&PRES[p], T.p) + angle_of(&PRES[p], T.goes) * 1.01f, angle_of(&FULL, T.h),
                                angle_of(&WIND[w], T.w) + angle_of(&WIND[w], T.gust) * 1.01f, T.way * D2R };
    for (int d = 0; d < DIALS; d++) {
        if (!all && !(other && d == D_FROM) && fabsf(want[d] - T.drawn[d]) < 0.004f) {
            continue;
        }
        const dial_t *c = STATION.glass[d];
        const int box[4] = { c->cx - c->rad, c->cy - c->rad, c->cx + c->rad + 1, c->cy + c->rad + 1 };
        T.drawn[d] = want[d];
        paint6(e, box, draw_dial, d, all);
    }
}

int side_station_ahead(const side_env_t *e, const side_station_t *g, int rows) { return station_still(e, g, rows); }

void side_station(const side_env_t *e, const side_station_t *g, float dt, int fresh)
{
    static const char *const PN[3] = { "HPA", "MMHG", "INHG" }, *const WN[4] = { "KM/H", "M/S", "MPH", "KNOTS" };
    words_t t;
    if (!station_still(e, g, SIX_H)) {
        return;
    }
    memset(t, 0, sizeof t);
    snprintf(t[W_NAME], 48, "%s", g->have ? g->say : "");
    snprintf(t[W_TYPE], 48, "%s", g->have ? "" : "WAITING");
    if (g->have) {
        snprintf(t[W_SAY], 48, "%s", g->goes_say);
        snprintf(t[W_KT], 48, "%d", (int)lroundf(g->t));
        snprintf(t[W_ALT], 48, g->pres_unit == 2 ? "%.2f" : "%.0f", (double)g->pres);
        snprintf(t[W_HEAD], 48, "%d", (int)lroundf(g->wind));
    }
    if (fresh) {
        memset(T.drawn, 0, sizeof T.drawn);
    }
    if (fresh || s_lamps != dial6.lit) {
        words_all(e, t, g->fahrenheit ? "DEG F" : "DEG C", PN[g->pres_unit], WN[g->wind_unit]);
        station_move(e, g, dt, 1);
        part_close(e);
        return;
    }
    station_move(e, g, dt, 0);
    words_step(e, t);
}
#endif
