/* the side's pages while the glass shows WIFI SCAN: a network, its six instruments, the channels, who takes the air, and
 * all of them counted. what the instruments are made of is tube_dial.c's.
 *
 * the six: how loud it is, the second hand its last ten seconds; its last minute, a petal a second as long as it was loud,
 * the hand going round over them as a clock's; warmer or colder, for who walks with the board to find it; its channel, the
 * second hand the board's own network's; how busy that channel is; and the lights, what it says of itself */
#include "tube_side.h"
#if RADAR_TUBE
#include "tube_air.h"
#include "tube_dial.h"
#include "tube_ink.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NONE  (-128)                   // a second it was not heard in (air.h AIR_NONE)
#define LOW   (-95.0f)                 // the quietest a network is heard at, dBm, and as loud as one beside the board
#define LOUD  (-35.0f)

static float near_of(float dbm) { return clampf((dbm - LOW) / (LOUD - LOW), 0, 1); }

// a name in the letters there is room for: the large ones have capitals and figures only
void name_text(int x, int y, const char *t, int most, int ink)
{
    const font_t *f = &FONT_SIDE_L;
    for (const char *c = t; *c; c++) {
        f = (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == ' ' || *c == '-' ? f : &FONT_SIDE_M;
    }
    if (f == &FONT_SIDE_L && wide(t, f) > most) {
        f = &FONT_SIDE_M;
    }
    if (f == &FONT_SIDE_M && wide(t, f) > most) {
        f = &FONT_SIDE_S;
    }
    char s[34];
    snprintf(s, sizeof s, "%s", t);
    for (size_t n = strlen(s); n > 1 && wide(s, f) > most; ) {
        s[--n] = 0;
    }
    text(f == &FONT_SIDE_L ? x - 3 : x, f == &FONT_SIDE_L ? y : f == &FONT_SIDE_M ? y - 4 : y - 6, s, f, ink);
}

void fitted(int x, int y, const char *t, int most, int ink)     // in the small letters, cut where the room ends
{
    char s[34];
    snprintf(s, sizeof s, "%s", t);
    for (size_t n = strlen(s); n > 1 && wide(s, &FONT_SIDE_S) > most; ) {
        s[--n] = 0;
    }
    text(x, y, s, &FONT_SIDE_S, ink);
}

// the waves of a transmitter, lit from the middle out as far as it is loud
static void waves(float cx, float cy, float f)
{
    const float lit = f * 4.0f;
    disc(cx, cy, 4.0f, BRIGHT);
    for (int k = 0; k < 4; k++) {
        const float r = 14.0f + (float)k * 11.0f, on = clampf(lit - (float)k + 0.4f, 0, 1);
        const int ink = 150 + (int)(on * 700.0f);
        float px = 0, py = 0;
        for (int i = -9; i <= 9; i++) {
            const float a = (float)i * 5.2f * D2R, x = cx + sinf(a) * r, y = cy - cosf(a) * r;
            if (i > -9) {
                line(px, py, x, y, 4.0f, ink);
            }
            px = x;
            py = y;
        }
    }
}

/* --- a network: the one picked, or the loudest; and the loudest of all under it --- */

void side_net(const side_env_t *e, const side_net_t *s)
{
    char t[16], v[16];
    if (!s->have) {
        waiting(e, "LISTENING");
        return;
    }
    part_rows(MID_Y, MID_H);
    text(L, 105, s->mine ? "YOUR NETWORK" : s->picked ? "YOU PICKED" : "THE LOUDEST", &FONT_SIDE_S, DIM);
    name_text(L, 153, s->name, 190, BRIGHT);
    text(L, 180, s->what, &FONT_SIDE_S, TEXT);
    waves(752, 152, near_of((float)s->dbm));
    snprintf(t, sizeof t, "%d", s->dbm);
    snprintf(v, sizeof v, "%d", s->ch);
    three(t, "DBM", 606, v, "CHANNEL", s->last, s->last_k);
    text(L, 298, "LOUDEST", &FONT_SIDE_S, DIM);
    text_r(706, 298, "CH", &FONT_SIDE_S, DIM);
    text_r(R, 298, "DBM", &FONT_SIDE_S, DIM);
    for (int k = 0; k < s->n; k++) {
        const int y = 326 + k * 29, ink = s->pressed == K_ROW + k || s->lit == k ? BRIGHT : 720;
        ink_bar(L, y - 12, 4, 13, s->p[k].mine ? BRIGHT : 380);
        fitted(L + 12, y, s->p[k].name, 150, ink);
        snprintf(t, sizeof t, "%d", s->p[k].ch);
        text_r(706, y, t, &FONT_SIDE_S, ink);
        snprintf(t, sizeof t, "%d", s->p[k].dbm);
        text_r(R, y, t, &FONT_SIDE_S, ink);
    }
    part_colour(e);
    part_close(e);
}

/* --- the channels: how much of the time each is taken --- */

void side_channels(const side_env_t *e, const side_channels_t *s)
{
    static const int CH3[3] = { 1, 6, 11 };
    char t[24], v[3][8], w[3][8];
    part_rows(MID_Y, MID_H);
    text(L, 105, s->best ? "QUIETEST" : "LISTENING", &FONT_SIDE_S, DIM);
    if (s->best) {
        snprintf(t, sizeof t, "CH %d", s->best);
    } else {
        snprintf(t, sizeof t, "--");
    }
    text(L - 3, 153, t, &FONT_SIDE_L, BRIGHT);
    if (!s->mine) {
        snprintf(t, sizeof t, "OF 1, 6 AND 11");
    } else if (s->mine == s->best) {
        snprintf(t, sizeof t, "YOURS IS ON IT");
    } else {
        snprintf(t, sizeof t, "YOURS IS ON %d", s->mine);
    }
    text(L, 180, t, &FONT_SIDE_S, TEXT);
    for (int k = 0; k < 3; k++) {
        snprintf(v[k], sizeof v[k], "%d%%", s->busy[CH3[k]]);
        snprintf(w[k], sizeof w[k], "CH %d", CH3[k]);
    }
    three(v[0], w[0], 621, v[1], w[1], v[2], w[2]);

    int most = 20;                                     // the tallest bar's %, by steps
    for (int c = 1; c < SIDE_CH; c++) {
        most = s->busy[c] > most ? s->busy[c] : most;
    }
    most = most <= 20 ? 20 : most <= 40 ? 40 : most <= 65 ? 65 : 100;
    snprintf(t, sizeof t, "%d%%", most);
    text(L, 290, "BUSY", &FONT_SIDE_S, DIM);
    text_r(R, 290, t, &FONT_SIDE_S, DIM);
    const int base = 376, high = 76;
    for (int c = 1; c < SIDE_CH; c++) {
        const int x = L + (c - 1) * 21, tall = s->known[c] ? 2 + s->busy[c] * (high - 2) / most : 0;
        const int own = c == s->mine, free = c == s->best;
        ink_bar(x, base - high, 16, high, 32);
        ink_bar(x, base - tall, 16, tall, own ? BRIGHT : 520);
        for (int y = base - 6; y > base - tall; y -= 6) {              // in steps, a level meter's
            ink_bar(x, y, 16, 1, SIDE_GROUND);
        }
        snprintf(t, sizeof t, "%d", c);
        text_c(x + 8, 391, t, &FONT_LABEL, own || free ? BRIGHT : DIM);
        if (free) {                                    // the lamp under the quietest
            ink_bar(x, 395, 16, 2, BRIGHT);
        }
    }
    part_colour(e);
    part_close(e);
}

/* --- who takes the air, the most of its channel's time first --- */

void side_talk(const side_env_t *e, const side_talk_t *s)
{
    char t[16];
    if (!s->n) {
        waiting(e, "LISTENING");
        return;
    }
    part_rows(MID_Y, MID_H);
    text(L, 105, "WHO TALKS", &FONT_SIDE_S, DIM);
    text_r(R, 105, "OF THE TIME", &FONT_SIDE_S, DIM);
    const int most = s->p[0].tenth > 100 ? s->p[0].tenth : 100;        // the first's bar, or 10%, is the whole width
    for (int k = 0; k < s->n; k++) {
        const int y = 136 + k * 38, own = s->p[k].mine;
        snprintf(t, sizeof t, s->p[k].tenth < 100 ? "%.1f%%" : "%.0f%%", (double)s->p[k].tenth * 0.1);
        fitted(L, y, s->p[k].name, 200, own ? BRIGHT : 720);
        text_r(R, y, t, &FONT_SIDE_S, own ? BRIGHT : TEXT);
        ink_bar(L, y + 9, R - L, 4, 32);
        ink_bar(L, y + 9, 2 + s->p[k].tenth * (R - L - 2) / most, 4, own ? BRIGHT : 560);
    }
    part_colour(e);
    part_close(e);
}

/* --- all of them, counted --- */

void side_all(const side_env_t *e, const side_all_t *s)
{
    char t[24], v[3][12];
    part_rows(MID_Y, MID_H);
    text(L, 105, "NETWORKS", &FONT_SIDE_S, DIM);
    snprintf(t, sizeof t, "%d", s->nets);
    text(L - 3, 153, t, &FONT_SIDE_L, BRIGHT);
    if (s->fresh) {
        snprintf(t, sizeof t, "%d NEW IN A MINUTE", s->fresh);
    } else {
        snprintf(t, sizeof t, "ON 13 CHANNELS");
    }
    text(L, 180, t, &FONT_SIDE_S, TEXT);
    snprintf(v[0], sizeof v[0], "%d", s->open);
    snprintf(v[1], sizeof v[1], "%d", s->old);
    snprintf(v[2], sizeof v[2], "%d", s->hidden);
    three(v[0], "OPEN", 598, v[1], "OLD LOCK", v[2], "HIDDEN");
    const struct { const char *name; int v, of; } ROW[4] = { { "ON CHANNEL 1", s->on[0], 0 }, { "ON CHANNEL 6", s->on[1], 0 }, { "ON CHANNEL 11", s->on[2], 0 },
                                                             { s->say ? "DEVICES ON THEM" : "WIFI 6 OR NEWER", s->say ? s->devices : s->six, 0 } };
    for (int k = 0; k < 4; k++) {
        const int y = 295 + k * 27;
        text(L, y, ROW[k].name, &FONT_SIDE_S, DIM);
        snprintf(t, sizeof t, "%d", ROW[k].v);
        text_r(R, y, t, &FONT_SIDE_S, TEXT);
    }
    part_colour(e);
    part_close(e);
}

/* --- the receiver: the six --- */

enum { D_LOUD, D_LAST, D_WARM, D_CH, D_BUSY, DIALS };

static CORE_BIG struct {
    dial_t loud, last, warm, ch, busy, lamps;
    int    once;
    side_radio_t g;                    // whose
    float  dbm, slow, trend, at, own, part;            // where the hands are
    float  drawn[DIALS];
} T;

static float turn_of(float f) { return (-135.0f + 270.0f * clampf(f, 0, 1)) * D2R; }
static float warm_angle(float db) { return (-90.0f + 13.0f * clampf(db, -10, 10)) * D2R; }         // steady points left, warmer is up
static float ch_angle(float c) { return (-150.0f + 25.0f * (c - 1.0f)) * D2R; }
static uint32_t near_ink(float f) { return f < 0.5f ? m(0x5CE1FFu) : f < 0.75f ? o(RADIO) : m(HIGH); }

static void ticks(const piece_t *cv, const dial_t *c, float a, int big, uint32_t ink)
{
    const float R6 = (float)c->rad;
    tick6(cv, c, a, R6 * (big ? 0.8f : 0.875f), R6 * 0.935f, big ? 1.15f : 1.0f, ink);
}

static void figure(const piece_t *cv, const dial_t *c, float a, const char *t, float px)
{
    const float R6 = (float)c->rad;
    fig6(cv, fig6_font(px), t, (float)c->cx + sinf(a) * R6 * 0.63f, (float)c->cy - cosf(a) * R6 * 0.63f, m(HIGH));
}

static void draw_still(const piece_t *cv)
{
    static const lamp6_t LAMP[AIR_LAMPS] = {
        { "OPEN", RADIO, 0 }, { "OLD", RADIO, 0 }, { "WPA2", GOOD, 0 }, { "WPA3", GOOD, 0 }, { "HIDDEN", HIGH, 1 }, { "YOURS", WIRE, 0 }, { "WIFI6", WIRE, 0 }, { "WIDE", WIRE, 0 },
    };
    _Static_assert(AIR_LAMPS == LAMPS6, "the panel has so many");
    char t[8];
    const uint32_t hi = m(HIGH), dim = m(DIMF);
    const dial_t *c = &T.loud;                         // how loud
    for (int v = -95; v <= -35; v += 5) {
        const float a = turn_of(near_of((float)v));
        ticks(cv, c, a, v % 20 == 0 || v == -95, v >= -50 ? o(RADIO) : hi);
        if (v % 20 == 0) {
            snprintf(t, sizeof t, "%d", v);
            figure(cv, c, a, t, least6(0.2f, (float)c->rad));
        }
    }
    fig6(cv, &FONT_FIG_S, "DBM", (float)c->cx, (float)c->cy + (float)c->rad * 0.62f, dim);

    c = &T.last;                                       // the last minute: a clock's face
    for (int k = 0; k < 12; k++) {
        ticks(cv, c, (float)k * 30.0f * D2R, k % 3 == 0, k % 3 ? dim : hi);
    }

    c = &T.warm;                                       // warmer or colder
    for (int v = -10; v <= 10; v++) {
        const int big = v % 5 == 0;
        ticks(cv, c, warm_angle((float)v), big, v > 2 ? o(RADIO) : v < -2 ? o(WIRE) : hi);
        if (big) {
            snprintf(t, sizeof t, "%d", abs(v));
            figure(cv, c, warm_angle((float)v), t, least6(0.2f, (float)c->rad));
        }
    }
    const float X = (float)c->cx, Y = (float)c->cy, R6 = (float)c->rad;
    fig6(cv, &FONT_FIG_S, "WARM", X + R6 * 0.15f, Y - R6 * 0.25f, dim);
    fig6(cv, &FONT_FIG_S, "COLD", X + R6 * 0.15f, Y + R6 * 0.25f, dim);
    fig6(cv, &FONT_FIG_S, "DB", X + R6 * 0.62f, Y, dim);

    c = &T.ch;                                         // its channel
    for (int v = 1; v <= 13; v++) {
        const int big = v == 1 || v == 6 || v == 11;
        ticks(cv, c, ch_angle((float)v), big, big ? hi : dim);
        if (big || v == 13) {
            snprintf(t, sizeof t, "%d", v);
            figure(cv, c, ch_angle((float)v), t, least6(big ? 0.22f : 0.18f, (float)c->rad));
        }
    }
    fig6(cv, &FONT_FIG_S, "CH", (float)c->cx, (float)c->cy + (float)c->rad * 0.32f, dim);

    c = &T.busy;                                       // how busy it is
    for (int v = 0; v <= 100; v += 5) {
        ticks(cv, c, turn_of((float)v / 100.0f), v % 20 == 0, v >= 50 ? o(RADIO) : hi);
        if (v % 20 == 0) {
            snprintf(t, sizeof t, "%d", v);
            figure(cv, c, turn_of((float)v / 100.0f), t, least6(0.2f, (float)c->rad));
        }
    }
    fig6(cv, &FONT_FIG_S, "BUSY %", (float)c->cx, (float)c->cy + (float)c->rad * 0.62f, dim);
    lamps6(cv, &T.lamps, LAMP, dial6.lit, "IT SAYS");
}

static const six_t RADIO6 = { { &T.loud, &T.last, &T.warm, &T.ch, &T.busy, NULL }, NULL, draw_still };

static int radio_still(const side_env_t *e, int lamps, int rows)
{
    if (!T.once) {
        T.once = 1;
        dial_t *const D[6] = { &T.loud, &T.last, &T.warm, &T.ch, &T.busy, &T.lamps };
        for (int k = 0; k < 6; k++) {
            *D[k] = dial6_at(k);
        }
    }
    return still6(e, &RADIO6, lamps, rows);
}

static void second_hand(const piece_t *cv, const dial_t *c, float a)        // the amber one, under the first
{
    static const float shaft[8] = { -0.02f, 0.18f, 0.02f, 0.18f, 0.02f, -0.62f, -0.02f, -0.62f }, tip[6] = { -0.075f, -0.6f, 0.075f, -0.6f, 0, -0.84f };
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    turned6(cv, X, Y, a, shaft, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.4f);
    turned6(cv, X, Y, a, shaft, 4, R6, 0, 0, o(RADIO), 1);
    turned6(cv, X, Y, a, tip, 3, R6, 0, 0, o(RADIO), 1);
}

static void minute(const piece_t *cv)                  // a second keeps its place, and pales till the hand comes to it again
{
    const dial_t *c = &T.last;
    const float X = (float)c->cx, Y = (float)c->cy, R6 = (float)c->rad, r0 = R6 * 0.4f, w = 360.0f / SIDE_MIN * D2R;
    for (int k = 0; k < SIDE_MIN; k++) {
        if (T.g.hist[k] == NONE) {
            continue;
        }
        const float a = ((float)k + 0.5f) * w, f = fmaxf(near_of((float)T.g.hist[k]), 0.06f), r1 = r0 + 1.0f + f * R6 * 0.36f;
        const float sn = sinf(a), cs = cosf(a), h0 = r0 * w * 0.38f, h1 = r1 * w * 0.38f;
        const float q[8] = { X + sn * r0 - cs * h0, Y - cs * r0 - sn * h0, X + sn * r1 - cs * h1, Y - cs * r1 - sn * h1,
                             X + sn * r1 + cs * h1, Y - cs * r1 + sn * h1, X + sn * r0 + cs * h0, Y - cs * r0 + sn * h0 };
        const int age = (T.g.head + SIDE_MIN - 1 - k + SIDE_MIN) % SIDE_MIN;
        poly6(cv, q, 4, near_ink(f), 1.0f - (float)age * 0.72f / SIDE_MIN);
    }
    const float a = (float)T.g.head * w, sn = sinf(a), cs = cosf(a);
    line6(cv, X + sn * r0, Y - cs * r0, X + sn * R6 * 0.93f, Y - cs * R6 * 0.93f, 1.6f, m(HIGH), 1);
    char t[8];
    snprintf(t, sizeof t, "%d", (int)lroundf(T.g.dbm));
    fig6(cv, fig6_font(least6(0.24f, R6)), t, X, Y, m(HIGH));
}

static void draw_dial(int d, const piece_t *cv)
{
    if (!T.g.have) {
        return;
    }
    if (d == D_LOUD) {
        second_hand(cv, &T.loud, turn_of(near_of(T.slow)));
        pointer6(cv, &T.loud, turn_of(near_of(T.dbm)), 0.9f);
    } else if (d == D_LAST) {
        minute(cv);
    } else if (d == D_WARM) {
        pointer6(cv, &T.warm, warm_angle(T.trend), 0.9f);
    } else if (d == D_CH) {
        if (T.g.own > 0 && T.g.own != T.g.ch) {
            second_hand(cv, &T.ch, ch_angle(T.own));
        }
        pointer6(cv, &T.ch, ch_angle(T.at), 0.9f);
    } else {
        pointer6(cv, &T.busy, turn_of(T.part), 0.9f);
    }
}

static int s_lamps = -1;

static void radio_move(const side_env_t *e, const side_radio_t *g, float dt, int all)
{
    const int other = T.g.have != g->have || T.g.own != g->own || T.g.ch != g->ch, turned = memcmp(T.g.hist, g->hist, sizeof g->hist) || T.g.head != g->head || other;
    const float k5 = 1.0f - expf(-dt / 0.35f);
    T.g = *g;
    if (all) {
        s_lamps = dial6.lit;
        still6_lay();
    } else {
        part_on(MID_Y, MID_H);
    }
#define GO(v, aim) (v) += ((aim) - (v)) * k5
    GO(T.dbm, g->have ? g->dbm : LOW);
    GO(T.slow, g->have ? g->slow : LOW);
    GO(T.trend, g->trend);
    GO(T.at, (float)(g->ch > 0 ? g->ch : 1));
    GO(T.own, (float)(g->own > 0 ? g->own : 1));
    GO(T.part, g->busy);
#undef GO
    const float want[DIALS] = { turn_of(near_of(T.dbm)) + turn_of(near_of(T.slow)) * 1.01f, 0, warm_angle(T.trend), ch_angle(T.at) + ch_angle(T.own) * 1.01f, turn_of(T.part) };
    for (int d = 0; d < DIALS; d++) {
        if (!all && !other && !(turned && d == D_LAST) && fabsf(want[d] - T.drawn[d]) < 0.004f) {
            continue;
        }
        const dial_t *c = RADIO6.glass[d];
        const int box[4] = { c->cx - c->rad, c->cy - c->rad, c->cx + c->rad + 1, c->cy + c->rad + 1 };
        T.drawn[d] = want[d];
        paint6(e, box, draw_dial, d, all);
    }
}

int side_radio_ahead(const side_env_t *e, int lamps, int rows) { return radio_still(e, lamps, rows); }

void side_radio(const side_env_t *e, const side_radio_t *g, float dt, int fresh)
{
    words_t t;
    if (!radio_still(e, g->lamps, SIX_H)) {
        return;
    }
    memset(t, 0, sizeof t);
    snprintf(t[W_NAME], 48, "%.20s", g->have ? g->name : "");
    snprintf(t[W_TYPE], 48, "%s", g->have ? g->lock : "LISTENING");
    if (g->have) {
        snprintf(t[W_SAY], 48, "%s, %s", g->trend > 3.0f ? "WARMER" : g->trend < -3.0f ? "COLDER" : "STEADY", g->far);
        snprintf(t[W_KT], 48, "%d", (int)lroundf(g->dbm));
        snprintf(t[W_ALT], 48, "%d", g->ch);
        snprintf(t[W_HEAD], 48, "%d%%", (int)lroundf(g->busy * 100.0f));
    }
    if (fresh || s_lamps != dial6.lit) {
        words_all(e, t, "DBM", "CHANNEL", "BUSY");
        radio_move(e, g, dt, 1);
        part_close(e);
        return;
    }
    radio_move(e, g, dt, 0);
    words_step(e, t);
}
#endif
