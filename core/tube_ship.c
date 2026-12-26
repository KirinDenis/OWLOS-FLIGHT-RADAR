/* a ship's six instruments, beside the radar while it shows ships. they say what a ship says of itself by its radio, and
 * nothing it does not: its speed; its lights, as they would be seen at night from the middle of the lens; the draught marks
 * on its bow and the water at them; what it is doing; its compass, the card turned to where the bow points and a hand for
 * the way it really goes; its hull to scale, with the receiver's place on it. what they are made of is tube_dial.c's.
 *
 * the lights are the ones the rules of the sea ask for (COLREG, rules 21 to 30), by its status, its length and its kind.
 * from ahead a red and a green one, from port the red, from starboard the green, from astern a white one: at night that
 * is how one ship knows which way another goes */
#include "tube_ship.h"
#if RADAR_TUBE
#include "tube_dial.h"
#include "tube_ink.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { D_LOG, D_PORT, D_MARKS, D_CARD, D_HULL, DIALS };

#define HOLE   0.93f                   // the porthole's glass and the draught's, in glass radii
#define LEVEL  0.26f                   // the horizon in the porthole, under its middle
#define WATER  0.1f                    // the water in the draught's window
#define METRE  0.38f                   // a metre there
#define SWELL  8.0f                    // the sea is drawn anew so many times a second

static CORE_BIG struct {
    dial_t log, port, marks, lamps, card, hull;
    int    once;
    side_ship_t g;                     // whose
    float  kt, head, cog, draught, seen;       // where the hands are; seen: the bearing from its bow to us
    float  sea;                        // the swell's time, s
    float  drawn[DIALS];               // what each showed when it was drawn
} T;

static float knot_angle(float kt)      // spread wide up to 20, pressed together above
{
    const float v = clampf(kt, 0, 42);
    return (v <= 20.0f ? -135.0f + 10.5f * v : 75.0f + 3.0f * (v - 20.0f)) * D2R;
}

static float turn180(float deg) { return remainderf(deg, 360.0f); }

/* --- the still part --- */

static win_t log_window(void) { return drum6(&T.log, 3, 0, 0.66f); }

static void log_face(const piece_t *cv)
{
    static const int LABELS[7] = { 0, 5, 10, 15, 20, 30, 40 };
    const dial_t *c = &T.log;
    const float R6 = (float)c->rad;
    char t[12];
    for (int v = 0; v <= 40; v += v < 20 ? 1 : 5) {
        const int major = v % 5 == 0 && v != 25 && v != 35;
        tick6(cv, c, knot_angle((float)v), R6 * (major ? 0.8f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, m(HIGH));
    }
    for (int k = 0; k < 7; k++) {
        const float a = knot_angle((float)LABELS[k]);
        snprintf(t, sizeof t, "%d", LABELS[k]);
        fig6(cv, fig6_font(least6(0.2f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.64f, (float)c->cy - cosf(a) * R6 * 0.64f, m(HIGH));
    }
    fig6(cv, &FONT_FIG_S, "KNOTS", (float)c->cx, (float)c->cy - R6 * 0.27f, m(DIMF));
    const win_t w = log_window();
    cut6(cv, &w);
}

static void port_face(const piece_t *cv)               // the night outside: the sky lighter at the horizon, the sea
{
    static const int8_t STAR[10][3] = { { -18, -17, 5 }, { -9, -25, 9 }, { 3, -14, 4 }, { 12, -24, 6 }, { 20, -12, 9 }, { -24, -4, 5 }, { -2, -29, 5 },
                                        { 8, -6, 3 }, { 25, -3, 4 }, { -13, -8, 4 } };
    const dial_t *c = &T.port;
    const float rw = (float)c->rad * HOLE, hz = (float)c->rad * LEVEL;
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        uint32_t *row = row_of(cv, y);
        const float dy = (float)(y - c->cy), up = clampf((hz - dy) / (hz + rw), 0, 1), down = clampf((dy - hz) / (rw - hz), 0, 1);
        const uint32_t col = o(dy < hz ? mixc(0x2A4C72u, 0x050A1Au, sqrtf(up)) : mixc(0x17314Cu, 0x030812u, sqrtf(down)));
        for (int x = c->cx - c->rad; x <= c->cx + c->rad; x++) {
            const float dx = (float)(x - c->cx);
            put6(cv, row, x, col, cover(rw + 0.5f - sqrtf(dx * dx + dy * dy)));
        }
    }
    for (int k = 0; k < 10; k++) {
        uint32_t *row = row_of(cv, c->cy + STAR[k][1]);
        if (row) {
            put6(cv, row, c->cx + STAR[k][0], m(HIGH), (float)STAR[k][2] * 0.1f);
        }
    }
}

static void marks_face(const piece_t *cv)              // the level the water stands at, on the rim
{
    const dial_t *c = &T.marks;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy + R6 * WATER;
    for (int s = -1; s <= 1; s += 2) {
        const float tri[6] = { X + (float)s * R6 * 0.86f, Y, X + (float)s * R6 * 1.0f, Y - R6 * 0.08f, X + (float)s * R6 * 1.0f, Y + R6 * 0.08f };
        poly6(cv, tri, 3, o(RADIO), 1);
    }
}

static void hull_face(const piece_t *cv)               // the ruler, its top and its foot as far apart as the hull's scale
{
    const dial_t *c = &T.hull;
    const float R6 = (float)c->rad, x = (float)c->cx - R6 * 0.42f;
    line6(cv, x, (float)c->cy - R6 * 0.8f, x, (float)c->cy + R6 * 0.8f, 1, m(DIMF), 0.8f);
    for (int k = 0; k <= 8; k++) {
        const float y = (float)c->cy + R6 * (0.8f - 0.2f * (float)k);
        line6(cv, x, y, x - (k % 4 ? 3.0f : 5.5f), y, 1, m(DIMF), 0.8f);
    }
}

static const lamp6_t LAMP[SHIP_LAMPS] = {
    { "MOVING", GOOD, 1 }, { "ANCHOR", RADIO, 1 }, { "MOORED", WIRE, 1 },   { "GROUND", SOS, 1 },
    { "NO CMD", SOS, 1 },  { "LIMITED", RADIO, 1 }, { "FISHING", CLOSE, 1 }, { "SILENT", RADIO, 1 },
};
_Static_assert(SHIP_LAMPS == LAMPS6, "the panel has so many");

static void draw_still(const piece_t *cv)
{
    log_face(cv);
    port_face(cv);
    marks_face(cv);
    card6_face(cv, &T.card);
    hull_face(cv);
    lamps6(cv, &T.lamps, LAMP, dial6.lit, "STATUS");
}

static const six_t SHIP = { { &T.log, &T.port, &T.marks, &T.card, &T.hull, NULL }, NULL, draw_still };

int ship_still(const side_env_t *e, int lit, int rows)
{
    if (!T.once) {
        T.once = 1;
        dial_t *const D[6] = { &T.log, &T.port, &T.marks, &T.lamps, &T.card, &T.hull };
        for (int k = 0; k < 6; k++) {
            *D[k] = dial6_at(k);
        }
    }
    return still6(e, &SHIP, lit, rows);
}

/* --- the lights --- */

enum { ALL_ROUND, MASTHEAD, TO_PORT, TO_STARBOARD, ASTERN };   // from where one is seen, rule 21
enum { L_WHITE, L_RED, L_GREEN };
typedef struct { float u, v, h; uint8_t from, colour; } light6_t;      // along the ship, -1 its stern; across, 1 starboard; how high
#define LIGHTS 9

typedef struct { float bridge, blen, bhigh, fore, forehigh, main, mainhigh, sides; } rig_t;    // in half lengths of the hull

static const rig_t *rig_of(const side_ship_t *g)
{
    static const rig_t RIG[3] = {
        { -0.7f, 0.1f, 0.36f, 0.78f, 0.36f, -0.68f, 0.56f, 0.27f },    // a cargo ship, a tanker: the bridge aft
        { 0.0f, 0.78f, 0.27f, 0.55f, 0.42f, -0.28f, 0.58f, 0.2f },     // one for passengers: decks from end to end
        { 0.12f, 0.27f, 0.36f, 0.1f, 0.62f, 0.1f, 0.62f, 0.3f },       // a small one
    };
    return &RIG[g->kind == SK_CARGO || g->kind == SK_TANKER ? 0 : g->kind == SK_PASSENGER && g->len >= 50 ? 1 : 2];
}

static int stack(light6_t *l, int n, const rig_t *r, const uint8_t *c, int many)      // one over another on the mast
{
    for (int k = 0; k < many; k++) {
        l[n++] = (light6_t){ r->main, 0, r->mainhigh + 0.17f * (float)(many - k), ALL_ROUND, c[k] };
    }
    return n;
}

static int lights_of(const side_ship_t *g, light6_t *l)
{
    static const uint8_t REDS[3] = { L_RED, L_RED, L_RED }, LIMITED[3] = { L_RED, L_WHITE, L_RED }, PILOT[2] = { L_WHITE, L_RED }, FISHING[1] = { L_WHITE };
    const rig_t *r = rig_of(g);
    int n = 0;
    if (g->nav == 5) {                                 // moored: none asked for
        return 0;
    }
    if (g->nav == 1 || g->nav == 6) {                  // at anchor, aground (rule 30): white, a long one two, the after one lower
        l[n++] = (light6_t){ 0.86f, 0, 0.42f, ALL_ROUND, L_WHITE };
        if (g->len >= 50) {
            l[n++] = (light6_t){ -0.92f, 0, 0.24f, ALL_ROUND, L_WHITE };
        }
        return g->nav == 6 ? stack(l, n, r, REDS, 2) : n;
    }
    int masthead = 1, way = 1;
    if (g->nav == 2) {                                 // not under command (rule 27)
        n = stack(l, n, r, REDS, 2);
        masthead = 0;
        way = g->moving;
    } else if (g->nav == 3) {
        n = stack(l, n, r, LIMITED, 3);
        masthead = way = g->moving;
    } else if (g->nav == 4) {                          // held to deep water by its draught (rule 28)
        n = stack(l, n, r, REDS, 3);
    } else if (g->nav == 7) {                          // fishing (rule 26): the white of its two is common to all of them
        n = stack(l, n, r, FISHING, 1);
        masthead = 0;
        way = g->moving;
    } else if (g->nav == 8 || g->kind == SK_SAIL) {
        masthead = 0;
    } else if (g->kind == SK_PILOT) {                  // rule 29
        n = stack(l, n, r, PILOT, 2);
        masthead = 0;
    }
    if (masthead) {
        l[n++] = (light6_t){ r->fore, 0, r->forehigh, MASTHEAD, L_WHITE };
        if (g->len >= 50) {
            l[n++] = (light6_t){ r->main, 0, r->mainhigh, MASTHEAD, L_WHITE };
        }
    }
    if (way) {
        const float at = r->bridge + r->blen;
        l[n++] = (light6_t){ at, -1, r->sides, TO_PORT, L_RED };
        l[n++] = (light6_t){ at, 1, r->sides, TO_STARBOARD, L_GREEN };
        l[n++] = (light6_t){ -0.98f, 0, 0.16f, ASTERN, L_WHITE };
    }
    return n;
}

static int in_arc(int from, float rel)                 // rel: the bearing from its bow to us, starboard positive
{
    const float a = fabsf(rel);
    return from == ALL_ROUND || (from == MASTHEAD && a <= 112.5f) || (from == ASTERN && a >= 112.5f) || (from == TO_PORT && rel <= 3 && a <= 112.5f) ||
           (from == TO_STARBOARD && rel >= -3 && a <= 112.5f);
}

void ship_seen(const side_ship_t *g, char *t, int n)
{
    const float rel = turn180(g->us - g->head);
    const char *s = "";
    if (!g->have) {
        s = "";
    } else if (g->nav == 5) {
        s = "MOORED, ONLY DECK LIGHTS";
    } else if (g->nav == 1) {
        s = g->len >= 50 ? "AT ANCHOR: TWO WHITE" : "AT ANCHOR: A WHITE LIGHT";
    } else if (g->nav == 6) {
        s = "AGROUND: TWO RED LIGHTS";
    } else if (!g->has_head) {
        s = "ITS HEADING IS NOT SAID";
    } else if (fabsf(rel) <= 10) {
        s = g->moving ? "COMING STRAIGHT AT US" : "ITS BOW IS TOWARDS US";
    } else if (fabsf(rel) >= 112.5f) {
        s = g->moving ? "GOING AWAY: WHITE ASTERN" : "WHITE: WE SEE ITS STERN";
    } else {
        s = rel > 0 ? "GREEN: ITS STARBOARD" : "RED: ITS PORT SIDE";
    }
    snprintf(t, (size_t)n, "%s", s);
}

/* --- what moves --- */

static void block(const piece_t *cv, float xa, float xb, float ya, float yb, uint32_t c)
{
    const float p[8] = { xa, ya, xb, ya, xb, yb, xa, yb };
    poly6(cv, p, 4, c, 1);
}

/* the ship outside the porthole as it lies to us: dark against the sky, its lights and what the water gives back of them */
static void port_ship(const piece_t *cv)
{
    static const uint32_t COLOUR[3] = { 0xFFF1CFu, 0xFF3A34u, 0x38E878u };
    const side_ship_t *g = &T.g;
    const dial_t *c = &T.port;
    const float R6 = (float)c->rad, X = (float)c->cx, level = (float)c->cy + R6 * LEVEL;
    const float big = clampf(0.42f + 0.58f * sqrtf(g->len / 300.0f), 0.5f, 1.0f), a = R6 * 0.68f * big;
    const float b = a * clampf(g->len > 0 ? 1.4f * g->beam / g->len : 0.24f, 0.16f, 0.36f);
    const float s = sinf(T.seen * D2R), k = cosf(T.seen * D2R), as = fabsf(s), ak = fabsf(k);
    const float hz = level + 0.6f + 0.7f * sinf(T.sea * 0.9f), deck = a * 0.15f;
    const rig_t *r = rig_of(g);
    if (!g->have) {
        return;
    }
    light6_t l[LIGHTS];
    const int n = lights_of(g, l);
    const int knows = g->has_head;                     // which side of it we see
#define AT(u, v) (X + (u) * a * s - (v) * b * k)
    for (int i = 0; i < n; i++) {                      // in the water: each light drawn out, broken by the swell
        if ((!knows && l[i].from != ALL_ROUND) || !in_arc(l[i].from, T.seen)) {
            continue;
        }
        const uint32_t col = o(COLOUR[l[i].colour]);
        const float x0 = AT(l[i].u, l[i].v);
        for (int y = (int)hz + 1; y < (int)hz + 13; y++) {
            uint32_t *row = row_of(cv, y);
            const float f = (float)y - hz, x = x0 + sinf(f * 1.1f + T.sea * 2.2f + (float)i) * (0.4f + f * 0.12f);
            const float lit = 0.6f * (1.0f - f / 13.0f) * (0.62f + 0.38f * sinf(f * 1.9f - T.sea * 3.1f));
            const int xa = (int)floorf(x);
            if (row) {
                put6(cv, row, xa, col, lit * (1.0f - (x - (float)xa)));
                put6(cv, row, xa + 1, col, lit * (x - (float)xa));
            }
        }
    }
    const uint32_t dark = m(0x04070Du);
    const float stern = AT(-1, 0), bow = AT(1, 0), wide = b * ak;
    const float xa = fminf(stern - wide * 0.85f, fminf(AT(0.6f, 0) - wide, bow)), xb = fmaxf(stern + wide * 0.85f, fmaxf(AT(0.6f, 0) + wide, bow));
    const float right = s > 0 ? 1.0f : 0.0f, sheer = a * 0.07f * as, in = a * 0.09f * as + wide * 0.22f;
    const float hull[8] = { xa, hz - deck - sheer * (1.0f - right), xb, hz - deck - sheer * right, xb - (s > 0 ? in : in * 0.3f), hz + 0.5f,
                            xa + (s > 0 ? in * 0.3f : in), hz + 0.5f };
    poly6(cv, hull, 4, dark, 1);
    block(cv, AT(r->bridge, 0) - r->blen * a * as - wide * 0.8f, AT(r->bridge, 0) + r->blen * a * as + wide * 0.8f, hz - deck - r->bhigh * a, hz - deck + 1, dark);
    if (g->kind == SK_CARGO && g->len >= 120) {        // what it carries, before the bridge
        block(cv, AT(0.1f, 0) - 0.62f * a * as - wide * 0.9f, AT(0.1f, 0) + 0.62f * a * as + wide * 0.9f, hz - deck - 0.17f * a, hz - deck + 1, dark);
    }
    if (g->kind == SK_PASSENGER && g->len >= 50) {     // its funnel
        block(cv, AT(-0.45f, 0) - 0.09f * a * as - wide * 0.3f, AT(-0.45f, 0) + 0.09f * a * as + wide * 0.3f, hz - deck - 0.42f * a, hz - deck, dark);
    }
    line6(cv, AT(r->main, 0), hz - deck, AT(r->main, 0), hz - deck - (r->mainhigh - 0.1f) * a, 1, dark, 0.9f);
    line6(cv, AT(r->fore, 0), hz - deck, AT(r->fore, 0), hz - deck - (r->forehigh - 0.1f) * a, 1, dark, 0.9f);
    if (g->nav == 5 || (g->kind == SK_PASSENGER && g->len >= 50)) {    // lit windows
        for (int q = -4; q <= 4; q++) {
            const float at = r->bridge + r->blen * 0.2f * (float)q, x = AT(at, 0), y = hz - deck - (r->bhigh * 0.55f) * a;
            uint32_t *row = row_of(cv, (int)lroundf(y));
            if (row && (as > 0.4f || !(q % 4)) && (g->kind == SK_PASSENGER || !(q % 2))) {
                put6(cv, row, (int)lroundf(x), o(0xFFC86Au), 0.55f);
            }
        }
    }
    for (int i = 0; i < n; i++) {
        if ((!knows && l[i].from != ALL_ROUND) || !in_arc(l[i].from, T.seen)) {
            continue;
        }
        const uint32_t col = o(COLOUR[l[i].colour]);
        const float x = AT(l[i].u, l[i].v), y = hz - deck - l[i].h * a;
        const grad_t halo = { 1, x, y, 0, x, y, 6.0f, 2, { 0, 1 }, { col, col }, { 0.5f, 0 } };
        ring6(cv, x, y, 0, 6.0f, &halo, 0, 1);
        disc6(cv, x, y, 1.25f, mixc(col, m(0xFFFFFFu), l[i].colour ? 0.15f : 0.5f), 1);
    }
#undef AT
}

/* the plate at its bow: the metres painted on it, each figure's foot at its height, and the water up to its draught */
static void marks_water(const piece_t *cv)
{
    const side_ship_t *g = &T.g;
    const dial_t *c = &T.marks;
    const float R6 = (float)c->rad, rw = R6 * HOLE, yw = (float)c->cy + R6 * WATER, ppm = R6 * METRE, heave = 0.8f * sinf(T.sea * 0.8f);
    const uint32_t sea = o(0x0D4468u), foam = o(0xBFE6F6u);
    const int cut = c->rad * 82 / 100;
    float surf[128];
    for (int x = 0; x <= 2 * c->rad && x < 128; x++) {
        surf[x] = yw + heave + 0.7f * sinf((float)x * 0.21f + T.sea * 1.3f) + 0.35f * sinf((float)x * 0.47f - T.sea * 1.9f);
    }
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        uint32_t *row = row_of(cv, y);
        const float dy = (float)(y - c->cy);
        for (int x = c->cx - c->rad; x <= c->cx + c->rad; x++) {
            const float dx = (float)(x - c->cx), k = cover(rw + 0.5f - sqrtf(dx * dx + dy * dy));
            if (k <= 0) {
                continue;
            }
            const float under = (float)y - surf[x - c->cx + c->rad], shade = 0.5f + dx / (2.4f * rw);
            const uint32_t plate = mixc(m(0x31486Bu), m(0x141F33u), shade), red = mixc(o(0x8A3428u), o(0x3A1512u), shade);
            put6(cv, row, x, under > 0 ? blend(red, sea, (uint32_t)clampf(140.0f + under * 4.0f, 0, 236)) : plate, k);
        }
    }
    if (g->have && T.draught > 0) {
        char t[16];
        for (int q = (int)T.draught * 4 - 12; q <= (int)T.draught * 4 + 16; q++) {
            const float y = yw - ((float)q * 0.25f - T.draught) * ppm;
            if (q < 0 || fabsf(y - 4.0f - (float)c->cy) > (float)cut) {
                continue;
            }
            const float under = clampf((y - yw) / 3.0f, 0, 1);
            const uint32_t ink = mixc(m(HIGH), sea, under * 0.6f);
            if (q % 4 == 0) {
                snprintf(t, sizeof t, "%d", q / 4);
                fig6_in(cv, &FONT_FIG, t, (float)c->cx - R6 * 0.16f, y - 4.0f, ink, 0, c->cy - cut, c->cy + cut);
            }
            line6(cv, (float)c->cx + R6 * 0.12f, y, (float)c->cx + R6 * (q % 4 ? 0.22f : 0.34f), y, 1, ink, q % 4 ? 0.7f : 1.0f);
        }
    } else {
        fig6(cv, &FONT_FIG_S, "NOT SAID", (float)c->cx, (float)c->cy - R6 * 0.3f, m(DIMF));
    }
    for (int x = c->cx - c->rad; x <= c->cx + c->rad; x++) {           // where the water ends: a light line over all of it
        const float y = surf[x - c->cx + c->rad], dx = (float)(x - c->cx), dy = y - (float)c->cy;
        const int ya = (int)floorf(y);
        const float in = cover(rw - sqrtf(dx * dx + dy * dy));
        for (int q = 0; q < 2; q++) {
            uint32_t *row = row_of(cv, ya + q);
            if (row) {
                put6(cv, row, x, foam, 0.75f * in * (q ? y - (float)ya : 1.0f - (y - (float)ya)));
            }
        }
    }
}

/* the compass: under the fixed ship the card, turned to its heading; the hand is the way it goes over the ground: a stream
 * or a wind sets a ship aside of where its bow points */
static void compass(const piece_t *cv)
{
    static const float body[10] = { 0, -0.42f, 0.085f, -0.2f, 0.085f, 0.32f, -0.085f, 0.32f, -0.085f, -0.2f };
    static const float shaft[8] = { -0.018f, -0.1f, 0.018f, -0.1f, 0.018f, -0.66f, -0.018f, -0.66f }, tip[6] = { -0.07f, -0.62f, 0.07f, -0.62f, 0, -0.84f };
    const side_ship_t *g = &T.g;
    const dial_t *c = &T.card;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    card6(cv, c, T.head);
    if (!g->have || !g->has_head) {
        return;
    }
    turned6(cv, X, Y, 0, body, 5, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.5f);
    turned6(cv, X, Y, 0, body, 5, R6, 0, 0, o(RADIO), 1);
    if (g->has_cog && g->moving) {
        const float a = (T.cog - T.head) * D2R;
        turned6(cv, X, Y, a, shaft, 4, R6, R6 * 0.02f, R6 * 0.035f, 0, 0.45f);
        turned6(cv, X, Y, a, shaft, 4, R6, 0, 0, o(WIRE), 1);
        turned6(cv, X, Y, a, tip, 3, R6, 0, 0, o(WIRE), 1);
    }
}

/* the hull from above, to the ruler's scale: 25, 50, 100, 200 or 400 metres from its foot to its top */
static void hull_plan(const piece_t *cv)
{
    const side_ship_t *g = &T.g;
    const dial_t *c = &T.hull;
    const float R6 = (float)c->rad, X = (float)c->cx + R6 * 0.02f, Y = (float)c->cy;
    char t[12];
    if (!g->have || g->len <= 0) {
        fig6(cv, &FONT_FIG_S, "NOT", X, Y - 4, m(DIMF));
        fig6(cv, &FONT_FIG_S, "SAID", X, Y + 4, m(DIMF));
        return;
    }
    int full = 25;
    while (full < 400 && (float)full < g->len) {
        full *= 2;
    }
    const float px = 1.6f * R6 / (float)full, l = g->len * px * 0.5f, w = fmaxf(g->beam * px * 0.5f, 1.2f);
    const uint32_t deck = m(0xB9CBE0u), dark = m(0x1B2C48u);
    const float nose = g->kind == SK_CARGO || g->kind == SK_TANKER ? 0.13f : 0.28f;           // how much of it the bow takes
    const float hull[12] = { X, Y - l, X + w * 0.75f, Y - l * (1.0f - nose), X + w, Y - l * (1.0f - 2.0f * nose), X + w, Y + l, X - w, Y + l, X - w, Y - l * (1.0f - 2.0f * nose) };
    const float left[8] = { X, Y - l, X, Y - l * (1.0f - 2.0f * nose), X - w, Y - l * (1.0f - 2.0f * nose), X - w * 0.75f, Y - l * (1.0f - nose) };
    poly6(cv, hull, 6, deck, 1);
    poly6(cv, left, 4, deck, 1);
    if (l > 9.0f && (g->kind == SK_CARGO || g->kind == SK_TANKER)) {
        block(cv, X - w * 0.85f, X + w * 0.85f, Y + l * 0.62f, Y + l * 0.62f + fmaxf(2.0f, l * 0.13f), dark);     // the bridge across it
        if (g->kind == SK_TANKER) {
            line6(cv, X, Y - l * 0.7f, X, Y + l * 0.55f, 1, dark, 0.7f);           // the pipes along the deck
        } else {
            for (float y = Y - l * 0.62f; y < Y + l * 0.55f; y += fmaxf(3.0f, l * 0.16f)) {      // the holds
                line6(cv, X - w * 0.7f, y, X + w * 0.7f, y, 1, dark, 0.6f);
            }
        }
    } else if (l > 5.0f) {                             // the house on its deck
        const float ya = g->kind == SK_PASSENGER ? -0.55f : -0.25f, yb = g->kind == SK_PASSENGER ? 0.8f : 0.3f;
        block(cv, X - w * 0.55f, X + w * 0.55f, Y + l * ya, Y + l * yb, mixc(deck, dark, 0.55f));
    }
    if (g->bow >= 0 && g->port >= 0) {                 // where its receiver stands
        disc6(cv, X - w + clampf((float)g->port * px, 0, 2 * w), Y - l + clampf((float)g->bow * px, 0, 2 * l), 1.5f, o(RADIO), 1);
    }
    snprintf(t, sizeof t, "%d", full);
    fig6(cv, &FONT_FIG_S, t, (float)c->cx - R6 * 0.68f, Y, m(DIMF));
    snprintf(t, sizeof t, "%d", (int)lroundf(g->len));
    fig6(cv, &FONT_FIG, t, (float)c->cx + R6 * 0.54f, Y - R6 * 0.16f, m(HIGH));
    fig6(cv, &FONT_FIG_S, "M", (float)c->cx + R6 * 0.52f, Y + R6 * 0.42f, m(DIMF));
    if (g->beam > 0) {
        snprintf(t, sizeof t, "x%d", (int)lroundf(g->beam));
        t[0] = 'X';
        fig6(cv, &FONT_FIG_S, t, (float)c->cx + R6 * 0.54f, Y + R6 * 0.13f, m(HIGH));
    }
}

static void draw_dial(int d, const piece_t *cv)
{
    if (d == D_LOG) {
        const win_t w = log_window();
        drums6(cv, &w, clampf(T.kt, 0, 99.9f) * 10.0f, 3, 0);
        disc6(cv, (float)w.x + (float)w.w * 0.667f - 0.5f, (float)(w.y + w.h) - 3.0f, 0.9f, m(HIGH), 1);       // the point before the tenths
        pointer6(cv, &T.log, knot_angle(T.kt), 0.9f);
    } else if (d == D_PORT) {
        port_ship(cv);
    } else if (d == D_MARKS) {
        marks_water(cv);
    } else if (d == D_CARD) {
        compass(cv);
    } else {
        hull_plan(cv);
    }
}

static int s_lamps = -1;
int ship_lamps(void) { return s_lamps; }

/* the hands a part of their way, and the dials that changed drawn over the still part, each to the glass at once. the sea in
 * the two round windows goes on all the time, slowly. all: every one of them, into the piece the page has begun */
void ship_move(const side_env_t *e, const side_ship_t *g, float dt, int all)
{
    const float rel = g->have && g->has_head ? turn180(g->us - g->head) : 90.0f;
    const int other = T.g.id != g->id || T.g.have != g->have || T.g.kind != g->kind || T.g.nav != g->nav || T.g.len != g->len || T.g.beam != g->beam ||
                      T.g.bow != g->bow || T.g.has_head != g->has_head || T.g.has_cog != g->has_cog || T.g.moving != g->moving;
    if (T.g.id != g->id) {                             // another one: what is written on it is there at once
        T.draught = g->draught;
        T.seen = rel;
        T.head = g->head;
        T.cog = g->cog;
    }
    T.g = *g;
    T.sea = fmodf(T.sea + (dt > 1 ? 0 : dt), 6283.0f);
    const float k3 = 1.0f - expf(-dt / 0.3f);
    T.kt = ease6(T.kt, g->have ? g->kt : 0, 0.5f, dt);
    T.draught = ease6(T.draught, g->draught, 0.5f, dt);
    T.seen = turn180(T.seen + turn180(rel - T.seen) * k3);
    T.head = fmodf(T.head + turn180(g->head - T.head) * k3 + 360.0f, 360.0f);
    T.cog = fmodf(T.cog + turn180(g->cog - T.cog) * k3 + 360.0f, 360.0f);

    if (!all) {
        part_on(MID_Y, MID_H);
    } else {
        s_lamps = dial6.lit;
        still6_lay();
    }
    const float want[DIALS] = { T.kt * 10.0f, floorf(T.sea * SWELL), floorf(T.sea * SWELL + 0.5f), T.head * 3.0f + turn180(T.cog - T.head) * 1000.0f, 0 };
    static const float LEAST[DIALS] = { 0.15f, 0.5f, 0.5f, 1.0f, 1.0f };       // a move that can be seen
    for (int d = 0; d < DIALS; d++) {
        if (!all && !other && fabsf(want[d] - T.drawn[d]) < LEAST[d]) {
            continue;
        }
        const dial_t *c = SHIP.glass[d];
        const int n = c->rad;
        const int box[4] = { c->cx - n, c->cy - n, c->cx + n + 1, c->cy + n + 1 };
        T.drawn[d] = want[d];
        paint6(e, box, draw_dial, d, all);
    }
}
#endif
