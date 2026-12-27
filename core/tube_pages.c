/* the pages in the side's middle: the instruments, the heights, the ships' sizes, the sun and the moon, the weather, and SET.
 * see tube_side.h */
#include "tube_side.h"
#if RADAR_TUBE
#include "tube_ink.h"
#include "tube_six.h"
#include "tube_ship.h"
#include "astro.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAD_OF ((float)M_PI / 180.0f)

static float clip(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* --- SET: a row a question, its answers on keys: up to four with a lamp under the one taken, a rocker with where it stands
 * on it, or what it is now and a key that changes it on the keyboard. its first page is the look's, the others the window's
 * own (ui_pages.c's end) --- */

typedef struct { const char *name, *word[4]; } ask_t;

void side_set_look(side_set_t *s, int on)
{
    static const ask_t LOOK = { "LOOK", { "CLASSIC", "DIGITAL", "SOFT" } };   // the colour is the board's (ui.c), no window's
    static const ask_t ASK[ONS][3] = {
        { { "SHOW", { "LABELS", "LINES", "RINGS" } }, { "BEAM", { "SLOW", "MEDIUM", "FAST" } }, { "SHIPS BEHIND THEM", { "NONE", "FAINT", "CLEAR" } } },
        { { "SHOW", { "LABELS", "LINES", "RINGS" } }, { "BEAM", { "SLOW", "MEDIUM", "FAST" } }, { "PLANES BEHIND THEM", { "NONE", "FAINT", "CLEAR" } } },
        { { "TEMPERATURE", { "\xB0" "C", "\xB0" "F" } }, { "PRESSURE", { "HPA", "MMHG", "INHG" } }, { "WIND", { "KM/H", "M/S", "MPH", "KNOTS" } } },
        { { NULL } },
        { { "SHOW", { "NAMES", "FIGURES", "RINGS" } }, { "THE WAY YOU FACE", { "N", "E", "S", "W" } }, { NULL } },
    };
    for (int k = 0; k < SIDE_ASKS && k < 4; k++) {     // the look, then the window's own three
        const ask_t *a = k < 1 ? &LOOK : &ASK[on][k - 1];
        if (!a->name) {
            break;
        }
        side_ask_t *q = &s->a[k];
        q->kind = ASK_PICK;
        snprintf(q->name, sizeof q->name, "%s", a->name);
        for (int i = 0; i < 4 && a->word[i]; i++) {
            snprintf(q->word[i], sizeof q->word[i], "%s", a->word[i]);
        }
    }
}

/* MAP's first page: its look, the dark map or CLASSIC, the light one (the board's cfg.look, as the site and the desk's tile
 * have it); what stands on it, as its old button had it; then the radar's two. it has no beam */
void side_set_map(side_set_t *s, int sea)
{
    static const ask_t ASK[5] = {
        { "LOOK", { "MAP", "CLASSIC" } },
        { "ON THE MAP", { "PLANES", "SHIPS" } },
        { "SHOW", { "LABELS", "LINES", "RINGS" } },
        { "SHIPS BEHIND THEM", { "NONE", "FAINT", "CLEAR" } },
        { "PLANES BEHIND THEM", { "NONE", "FAINT", "CLEAR" } },
    };
    for (int k = 0; k < SIDE_ASKS && k < 4; k++) {
        const ask_t *a = &ASK[k + (k == 3 && sea)];
        side_ask_t *q = &s->a[k];
        q->kind = ASK_PICK;
        snprintf(q->name, sizeof q->name, "%s", a->name);
        for (int i = 0; i < 4 && a->word[i]; i++) {
            snprintf(q->word[i], sizeof q->word[i], "%s", a->word[i]);
        }
    }
}

void side_set(const side_env_t *e, const side_set_t *s)
{
    part_rows(MID_Y, MID_H);
    for (int k = 0; k < SIDE_ASKS && s->a[k].kind; k++) {
        const side_ask_t *a = &s->a[k];
        const int y = MID_Y + 5 + k * SET_ROW, four = a->word[3][0] != 0, w = four ? 62 : 84, step = four ? 70 : 94, key = K_SEG + k * 4;
        text(L, y + 13, a->name, &FONT_SIDE_S, DIM);
        if (a->note[0]) {
            text_r(R, y + 13, a->note, &FONT_SIDE_S, 300);
        }
        if (a->kind == ASK_STEP) {                     // a rocker: less at its left, more at its right, where it stands on it
            const int less = s->pressed == key, more = s->pressed == key + 1;
            face(L, y + 18, 136, 42, less, 1, 0);
            face(L + 136, y + 18, 136, 42, more, 0, 1);
            ink_bar(L + 16, y + 38, 15, 3, less ? 0 : a->lit & 1 ? BRIGHT : 240);
            ink_bar(R - 31, y + 38, 15, 3, more ? 0 : a->lit & 2 ? BRIGHT : 240);
            ink_bar(R - 25, y + 32, 3, 15, more ? 0 : a->lit & 2 ? BRIGHT : 240);
            text_c(L + 136, y + 43, a->say, &FONT_SIDE_S, BRIGHT);
        } else if (a->kind == ASK_KEY) {               // what it is now, and the key that changes it
            const int down = s->pressed == key;
            fitted(L, y + 43, a->say, R - 84 - 12 - L, TEXT);
            face(R - 84, y + 18, 84, 42, down, 1, 1);
            text_c(R - 42, y + 43, a->word[0], &FONT_SIDE_S, ink_on(down));
        }
        for (int i = 0; a->kind == ASK_PICK && i < 4 && a->word[i][0]; i++) {
            const int down = s->pressed == key + i, on = a->lit >> i & 1, x = L + i * step, mid = x + w / 2;
            face(x, y + 18, w, 42, down, 1, 1);
            text_c(mid, y + 43, a->word[i], &FONT_SIDE_S, down ? 0 : on ? BRIGHT : 480);
            if (on && !down) {                         // the one taken: a lamp under its word
                ink_bar(mid - 20, y + 50, 40, 1, LIT * 2 / 3);
                ink_bar(mid - 21, y + 51, 42, 2, BRIGHT);
                ink_bar(mid - 20, y + 53, 40, 1, LIT * 2 / 3);
            }
        }
    }
    int rows = 0;
    while (rows < SIDE_ASKS && s->a[rows].kind) {
        rows++;
    }
    const int under = 175 + (rows - 1) * SET_ROW, step = rows > 1 && s->nl > 6 ? 20 : 26;   // two rows over all eight of them: closer
    for (int k = 0; s->list && k < s->nl; k++) {       // under the rows, WATCH's: each one and what it does now, a lamp before the near
        const int y = under + k * step, lit = s->l[k].lit;
        if (lit) {
            ink_bar(L, y - 12, 4, 13, BRIGHT);
        }
        text(L + (lit ? 11 : 0), y, s->l[k].name, &FONT_SIDE_S, lit ? BRIGHT : TEXT);
        text_r(R, y, s->l[k].say, &FONT_SIDE_S, lit ? BRIGHT : DIM);
    }
    if (s->list && !s->nl) {                           // nobody on it: what it is for
        text(L, under, s->none[0], &FONT_SIDE_S, TEXT);
        text(L, under + 26, s->none[1], &FONT_SIDE_S, DIM);
        text(L, under + 52, s->none[2], &FONT_SIDE_S, DIM);
    }
    part_colour(e);
    part_close(e);
}

int side_set_hit(const side_set_t *s, int x, int y)
{
    const int k = (y - MID_Y) / SET_ROW, row = k > SIDE_ASKS - 1 ? SIDE_ASKS - 1 : k, key = K_SEG + row * 4;
    const side_ask_t *a = &s->a[row];
    if (a->kind == ASK_STEP) {
        return key + (x >= L + 136);
    }
    if (a->kind == ASK_KEY) {                          // all of its row: the key is the one thing on it to press
        return key;
    }
    if (a->kind != ASK_PICK) {
        return K_NONE;
    }
    int most = 0;
    while (most < 3 && a->word[most + 1][0]) {
        most++;
    }
    const int i = a->word[3][0] ? (x - L + 4) / 70 : (x - L + 5) / 94;      // four answers are narrower keys
    return key + (i > most ? most : i);
}

/* --- the instruments: the six on their plate (tube_six.c), and under them in words and numbers what they say --- */

static CORE_BIG words_t s_word;                // the words over and under them, as drawn
static const struct { int16_t x0, x1, y0, h; } WORD_AT[WORDS] = {      // the place each has
    { L, 648, 88, 24 }, { 648, R, 88, 24 }, { L, R, 308, 24 }, { L, 576, 344, 31 }, { 584, 712, 344, 31 }, { 720, R + 2, 344, 31 },
};

static void gauge_words(const side_gauges_t *g, words_t t)
{
    char v[16];
    const int vs = (int)lroundf(g->vs / 100.0f) * 100;
    memset(t, 0, WORDS * 48);
    snprintf(t[W_NAME], 48, "%s", g->have ? g->flight : "");
    snprintf(t[W_TYPE], 48, "%s", g->have ? g->type : "WAITING");
    if (g->have) {
        number(v, sizeof v, abs(vs));
        snprintf(t[W_SAY], 48, "%s%s%s", abs(vs) < 200 ? "FLYING LEVEL" : vs > 0 ? "CLIMBING " : "DESCENDING ", abs(vs) < 200 ? "" : v, abs(vs) < 200 ? "" : " FT/MIN");
        snprintf(t[W_KT], 48, "%d", (int)lroundf(g->kt));
        number(t[W_ALT], 48, (int)lroundf(g->alt / 100.0f) * 100);
        snprintf(t[W_HEAD], 48, "%03d", ((int)lroundf(g->head) % 360 + 360) % 360);
    }
}

static void gauge_word(int k)
{
    const char *t = s_word[k];
    if (k == W_NAME) {
        text(L, 105, t, &FONT_SIDE_S, BRIGHT);
    } else if (k == W_TYPE) {
        text_r(R, 105, t, &FONT_SIDE_S, DIM);
    } else if (k == W_SAY) {
        text(L, 326, t, &FONT_SIDE_S, TEXT);
    } else if (k == W_KT) {
        text(L, 367, t, &FONT_SIDE_M, BRIGHT);
    } else if (k == W_ALT) {
        text_c(648, 367, t, &FONT_SIDE_M, BRIGHT);
    } else {
        text_r(R + 1, 367, t, &FONT_SIDE_M, BRIGHT);
    }
}

void words_all(const side_env_t *e, const words_t t, const char *a, const char *b, const char *c)
{
    memcpy(s_word, t, sizeof s_word);
    part_rows(MID_Y, MID_H);
    for (int k = 0; k < WORDS; k++) {
        gauge_word(k);
    }
    text(L, 389, a, &FONT_SIDE_S, DIM);
    text_c(648, 389, b, &FONT_SIDE_S, DIM);
    text_r(R, 389, c, &FONT_SIDE_S, DIM);
    part_colour(e);
}

void words_step(const side_env_t *e, const words_t t)
{
    static int next;
    for (int n = 0; n < WORDS; n++) {
        next = (next + 1) % WORDS;
        if (strcmp(t[next], s_word[next])) {
            memcpy(s_word[next], t[next], 48);
            part_rows(WORD_AT[next].y0, WORD_AT[next].h);
            gauge_word(next);
            part_colour(e);
            part_box(e, WORD_AT[next].x0, WORD_AT[next].x1);
            break;
        }
    }
}

int side_gauges_ahead(const side_env_t *e, int rows) { return six_still(e, 0, rows); }
int side_ship_ahead(const side_env_t *e, int rows) { return ship_still(e, ship_lamps() < 0 ? 0 : ship_lamps(), rows); }

void side_gauges(const side_env_t *e, const side_gauges_t *g, float dt, int fresh)
{
    words_t t;
    if (!six_still(e, g->lamps, SIX_H)) {
        return;
    }
    gauge_words(g, t);
    if (fresh || six_lamps() != g->lamps) {            // the page whole: from its top down
        words_all(e, t, "KNOTS", "FEET", "TRACK");
        six_move(e, g, dt, 1);
        part_close(e);
        return;
    }
    six_move(e, g, dt, 0);
    words_step(e, t);
}

static void ship_words(const side_ship_t *g, words_t t)
{
    memset(t, 0, sizeof(words_t));
    snprintf(t[W_NAME], 48, "%s", g->have ? g->name : "");
    if (!g->have) {
        snprintf(t[W_TYPE], 48, "WAITING");
        return;
    }
    if (strlen(g->name) + strlen(g->type) < 24) {      // beside its name while there is room
        snprintf(t[W_TYPE], 48, "%s", g->type);
    }
    ship_seen(g, t[W_SAY], 48);
    snprintf(t[W_KT], 48, "%.1f", (double)g->kt);
    snprintf(t[W_ALT], 48, g->draught > 0 ? "%.1f" : "--", (double)g->draught);
    snprintf(t[W_HEAD], 48, g->has_head ? "%03d" : "---", ((int)lroundf(g->head) % 360 + 360) % 360);
}

void side_ship(const side_env_t *e, const side_ship_t *g, float dt, int fresh)
{
    words_t t;
    if (!ship_still(e, g->lamps, SIX_H)) {
        return;
    }
    ship_words(g, t);
    // a long name goes over the type's place: another ship is another page
    if (fresh || ship_lamps() != g->lamps || strcmp(t[W_NAME], s_word[W_NAME]) || strcmp(t[W_TYPE], s_word[W_TYPE])) {
        words_all(e, t, "KNOTS", "DRAUGHT", "BOW");
        ship_move(e, g, dt, 1);
        part_close(e);
        return;
    }
    ship_move(e, g, dt, 0);
    words_step(e, t);
}

void waiting(const side_env_t *e, const char *t)
{
    part_rows(MID_Y, MID_H);
    text(L, 105, t, &FONT_SIDE_S, DIM);
    part_colour(e);
    part_close(e);
}

/* --- the heights: the lens seen from its lower edge, each plane over its place on the ground --- */

#define HX0 544                        // the lens's left edge, its right one
#define HX1 776
#define HY0 372                        // the ground
#define HY_PX 5.6f                     // pixels a thousand feet

void side_height_at(const side_high_t *p, int *x, int *y)
{
    *x = HX0 + (int)lroundf(p->x * (float)(HX1 - HX0));
    *y = HY0 - (int)lroundf(clip((float)p->alt, 0, 44000) * HY_PX / 1000.0f);
}

/* --- the ships from the side, all to one ruler --- */

#define ZY0    112                     // the first one's row, and how tall a row is
#define ZROW   54
#define ZTOP   27                      // a ship over the water, pixels at the most

typedef struct { float u, h; } edge_t; // the outline over the water from the stern to the bow, in lengths of the ship

static const edge_t BOX[] = { { 0, .05f }, { .05f, .05f }, { .05f, .085f }, { .17f, .085f }, { .17f, .13f }, { .23f, .13f }, { .23f, .16f }, { .28f, .16f },
                              { .28f, .09f }, { .9f, .09f }, { .9f, .045f }, { 1, .06f } };
static const edge_t COASTER[] = { { 0, .07f }, { .04f, .07f }, { .04f, .17f }, { .08f, .17f }, { .08f, .2f }, { .13f, .2f }, { .13f, .15f }, { .17f, .15f },
                                  { .17f, .055f }, { .9f, .055f }, { .9f, .08f }, { 1, .1f } };
static const edge_t TANKER[] = { { 0, .05f }, { .05f, .05f }, { .05f, .1f }, { .08f, .1f }, { .08f, .13f }, { .15f, .13f }, { .15f, .035f }, { .47f, .035f },
                                 { .47f, .07f }, { .49f, .07f }, { .49f, .035f }, { .93f, .035f }, { .93f, .055f }, { 1, .065f } };
static const edge_t LINER[] = { { 0, .06f }, { .06f, .06f }, { .06f, .13f }, { .24f, .13f }, { .24f, .19f }, { .32f, .19f }, { .32f, .15f }, { .76f, .15f },
                                { .8f, .1f }, { .86f, .1f }, { .88f, .06f }, { 1, .075f } };
static const edge_t TUG[] = { { 0, .06f }, { .42f, .07f }, { .42f, .19f }, { .5f, .19f }, { .5f, .31f }, { .53f, .31f }, { .53f, .27f }, { .68f, .27f },
                              { .7f, .17f }, { .78f, .17f }, { .78f, .11f }, { 1, .15f } };
static const edge_t PILOT[] = { { 0, .07f }, { .3f, .08f }, { .34f, .22f }, { .6f, .22f }, { .72f, .1f }, { 1, .12f } };
static const edge_t SAIL[] = { { 0, .07f }, { .12f, .07f }, { .12f, .16f }, { .55f, 1.0f }, { .57f, 1.0f }, { .57f, .1f }, { .6f, .84f }, { .97f, .1f }, { 1, .1f } };
static const edge_t TRAWLER[] = { { 0, .08f }, { .08f, .08f }, { .08f, .3f }, { .11f, .3f }, { .11f, .09f }, { .52f, .1f }, { .52f, .27f }, { .74f, .27f },
                                  { .77f, .13f }, { 1, .2f } };

static float over_water(const edge_t *e, int n, float u)
{
    int k = 0;
    while (k < n - 2 && u > e[k + 1].u) {
        k++;
    }
    const float w = e[k + 1].u - e[k].u;
    return w <= 0 ? e[k + 1].h : e[k].h + (e[k + 1].h - e[k].h) * (u - e[k].u) / w;
}

static void column_down(int x, float top, float foot, int ink)       // its ends as soft as they fall
{
    for (int y = (int)floorf(top); y < (int)ceilf(foot); y++) {
        const float k = fminf((float)y + 1, foot) - fmaxf((float)y, top);
        put(x, y, ink, (int)(clip(k, 0, 1) * 255.0f));
    }
}

static void from_side(const side_size_t *p, int water, float px)
{
#define OF(t) { t, (int)(sizeof t / sizeof *t) }
    static const struct { const edge_t *e; int n; } KIND[] = { OF(PILOT), OF(BOX), OF(TANKER), OF(LINER), OF(TUG), OF(PILOT), OF(SAIL), OF(TRAWLER) };
#undef OF
    const int small = p->kind == SK_CARGO && p->len < 130;
    const edge_t *e = small ? COASTER : KIND[p->kind].e;
    const int n = small ? (int)(sizeof COASTER / sizeof *COASTER) : KIND[p->kind].n, w = (int)lroundf(fmaxf(p->len * px, 6));
    float most = 0;
    for (int k = 0; k < n; k++) {
        most = fmaxf(most, e[k].h);
    }
    const float tall = fminf(p->len * px, (float)ZTOP / most), deep = clip(p->draught > 0 ? p->draught * px : 0, 2, 6);
    const int ink = p->lit ? BRIGHT : 600, dim = p->lit ? 420 : 250;
    for (int i = 0; i < w; i++) {
        const float u = ((float)i + 0.5f) / (float)w, top = (float)water - over_water(e, n, u) * tall;
        const int gap = !small && p->kind == SK_CARGO && u > .3f && u < .89f && i % 7 == 0;       // between the boxes on its deck
        column_down(L + i, gap ? (float)water - .045f * tall : top, (float)water, ink);
        if (p->kind == SK_PASSENGER && tall > 90 && u > .09f && u < .74f && i % 4 > 1) {           // its rows of windows
            for (int k = 0; k < 2; k++) {
                put(L + i, water - (int)(tall * (.075f + .035f * (float)k)), 160, 255);
            }
        }
        if (u > .015f && u < .985f) {                  // the hull under the water
            column_down(L + i, (float)water + 1, (float)water + 1 + deep, dim);
        }
    }
}

int side_size_at(int y) { return y < ZY0 || y >= ZY0 + ZROW * SIDE_NZ ? -1 : (y - ZY0) / ZROW; }

void side_sizes(const side_env_t *e, const side_sizes_t *s)
{
    char t[16];
    int full = 100;
    if (!s->n) {
        waiting(e, "NO SIZES HEARD YET");
        return;
    }
    while (full < 400 && (float)full < s->p[0].len) {
        full *= 2;
    }
    if ((float)full < s->p[0].len) {
        full = 500;                                    // SEA_LONGEST fits
    }
    const float px = (float)(R - L) / (float)full;
    part_rows(MID_Y, MID_H);
    text(L, 105, "SIZES", &FONT_SIDE_S, DIM);
    text_r(R, 105, "METRES", &FONT_SIDE_S, DIM);
    for (int k = 0; k < s->n; k++) {
        const side_size_t *p = &s->p[k];
        const int y = ZY0 + k * ZROW, ink = p->lit ? BRIGHT : TEXT;
        text(L, y + 15, p->name, &FONT_SIDE_S, ink);
        snprintf(t, sizeof t, "%d", (int)lroundf(p->len));
        text_r(R, y + 15, t, &FONT_SIDE_S, ink);
        ink_bar(L, y + 46, R - L, 1, 110);             // the water
        from_side(p, y + 46, px);
    }
    const int foot = ZY0 + ZROW * SIDE_NZ + 4;         // the ruler
    ink_bar(L, foot, R - L, 1, DIM);
    for (int k = 0; k <= 10; k++) {
        const int x = L + (R - L - 1) * k / 10, h = k % 5 ? 4 : 8;
        ink_bar(x, foot - h, 1, h, DIM);
    }
    snprintf(t, sizeof t, "%d", full / 2);
    text_c((L + R) / 2, 399, t, &FONT_LABEL, DIM);
    snprintf(t, sizeof t, "%d M", full);
    text_r(R, 399, t, &FONT_LABEL, DIM);
    text(L, 399, "0", &FONT_LABEL, DIM);
    part_colour(e);
    part_close(e);
}

static void way_word(char *t, size_t n, int deg)       // N, E, S, W, else the degrees
{
    deg = (deg % 360 + 360) % 360;
    const int q = (deg + 45) / 90 % 4, off = abs((deg - q * 90 + 540) % 360 - 180);
    if (off < 3) {
        snprintf(t, n, "%c", "NESW"[q]);
    } else {
        snprintf(t, n, "%03d", deg);
    }
}

void side_heights(const side_env_t *e, const side_heights_t *s)
{
    char t[16];
    int16_t box[SIDE_NH * 2][4];
    int nb = 0;
    part_rows(MID_Y, MID_H);
    text(L, 105, "HEIGHTS", &FONT_SIDE_S, DIM);
    text_r(R, 105, "THOUSAND FEET", &FONT_SIDE_S, DIM);
    for (int k = 1; k <= 4; k++) {
        const int y = HY0 - (int)lroundf((float)k * 10 * HY_PX);
        snprintf(t, sizeof t, "%d", k * 10);
        text(L, y + 7, t, &FONT_SIDE_S, DIM);
        ink_bar(HX0, y, R - HX0, 1, 90);
    }
    ink_bar(HX0, HY0, R - HX0, 2, 420);                    // the ground, and home on it
    for (int k = 0; k < 6; k++) {
        ink_bar((HX0 + HX1) / 2 - k, HY0 + 3 + k, 2 * k + 1, 1, DIM);
    }
    way_word(t, sizeof t, s->left);
    text(HX0, 392, t, &FONT_SIDE_S, DIM);
    way_word(t, sizeof t, s->left + 180);
    text_r(R, 392, t, &FONT_SIDE_S, DIM);
    for (int k = 0; k < s->n; k++) {                   // the way down to the ground, and the planes' own places
        int x, y;
        side_height_at(&s->p[k], &x, &y);
        for (int q = y + 9; q < HY0; q++) {
            put(x, q, s->p[k].lit ? 330 : 120, 255);
        }
        box[nb][0] = (int16_t)(x - 11);
        box[nb][1] = (int16_t)(y - 8);
        box[nb][2] = (int16_t)(x + 11);
        box[nb++][3] = (int16_t)(y + 8);
    }
    for (int pass = 0; pass < 2; pass++) {             // the names where there is room: the one the page is about first
        for (int k = 0; k < s->n; k++) {
            const side_high_t *p = &s->p[k];
            if (p->lit != !pass) {
                continue;
            }
            const font_t *f = p->lit ? &FONT_SIDE_S : &FONT_LABEL;
            const int w = wide(p->flight, f), h = p->lit ? 14 : 10;
            int x, y;
            side_height_at(p, &x, &y);
            for (int q = 0; q < 4; q++) {              // right of it, left, over it, under it
                int bx = q == 0 ? x + 14 : q == 1 ? x - 14 - w : x - w / 2, by = q < 2 ? y - h / 2 : q == 2 ? y - 11 - h : y + 12;
                bx = q >= 2 ? (bx < HX0 ? HX0 : bx + w > R ? R - w : bx) : bx;
                int ok = bx >= HX0 && bx + w <= R && by > 110 && by + h < HY0 - 1;
                for (int b = 0; b < nb && ok; b++) {
                    ok = b == k || bx > box[b][2] + 2 || bx + w + 2 < box[b][0] || by > box[b][3] + 1 || by + h + 1 < box[b][1];
                }
                if (ok) {
                    ink_bar(bx - 2, by - 1, w + 4, h + 2, SIDE_GROUND);    // no stem or line through a name
                    text(bx, by + h, p->flight, f, p->lit ? BRIGHT : 560);
                    box[nb][0] = (int16_t)bx;
                    box[nb][1] = (int16_t)by;
                    box[nb][2] = (int16_t)(bx + w);
                    box[nb++][3] = (int16_t)(by + h);
                    break;
                }
            }
        }
    }
    part_colour(e);
    for (int k = 0; k < s->n; k++) {                   // nose up in a climb, more than it is, so that it can be seen
        const side_high_t *p = &s->p[k];
        const float tip = clip((float)p->vs / 100.0f, -25, 25);
        int x, y;
        side_height_at(p, &x, &y);
        plane(e, p->shape, p->hue, p->right ? 90.0f - tip : 270.0f + tip, x, y, p->lit ? 12.0f : 9.0f);
    }
    part_close(e);
}

/* --- the sun and the moon --- */

// the moon's dark plains, as the eye sees them: degrees east and north on its face, their reach, how dark of 100
static const int8_t MARE[15][4] = {
    { -16, 34, 19, 40 }, { 18, 27, 12, 42 }, { 31, 8, 14, 44 }, { 59, 17, 8, 46 }, { 51, -7, 12, 36 }, { 35, -15, 7, 34 }, { -15, -20, 13, 34 },
    { -39, -24, 8, 40 }, { -56, 20, 18, 40 }, { -48, 2, 15, 38 }, { -23, -10, 10, 32 }, { 3, 13, 6, 26 }, { -31, 8, 12, 32 }, { 0, 57, 9, 24 },
    { 28, 55, 7, 20 },
};

/* phase 0 new, 0.25 the right half, 0.5 full */
void moon(int cx, int cy, int r, float phase)
{
    float m[15][3], reach[15];
    for (int k = 0; k < 15; k++) {
        reach[k] = cosf(((float)MARE[k][2] + 3.5f) * RAD_OF);
        const float lo = MARE[k][0] * RAD_OF, la = MARE[k][1] * RAD_OF;
        m[k][0] = cosf(la) * sinf(lo);
        m[k][1] = sinf(la);
        m[k][2] = cosf(la) * cosf(lo);
    }
    const float a = phase * 2.0f * (float)M_PI, sx = sinf(a), sz = -cosf(a);
    for (int y = -r - 1; y <= r + 1; y++) {
        for (int x = -r - 1; x <= r + 1; x++) {
            const float d = sqrtf((float)(x * x + y * y)), cov = (float)r + 0.5f - d;
            if (cov <= 0) {
                continue;
            }
            const float u = (float)x / ((float)r + 0.5f), v = -(float)y / ((float)r + 0.5f), w = sqrtf(clip(1.0f - u * u - v * v, 0, 1));
            float al = 1.0f;
            for (int k = 0; k < 15; k++) {
                const float q = u * m[k][0] + v * m[k][1] + w * m[k][2];
                if (q <= reach[k]) {
                    continue;
                }
                const float ang = acosf(clip(q, -1, 1)) / RAD_OF;
                const float in = clip(((float)MARE[k][2] - ang) / 7.0f + 0.5f, 0, 1);
                al = fminf(al, 1.0f - in * (float)MARE[k][3] / 100.0f);
            }
            const float sun = u * sx + w * sz;         // the ground is dust: as bright at its edge as in its middle
            const float l = sun > 0 ? clip(sqrtf(sun) * 1.35f, 0, 1) : 0;
            put(cx + x, cy + y, 48 + (int)((890.0f * l + 26.0f) * al), (int)(clip(cov, 0, 1) * 255.0f));
        }
    }
}

void clock_text(char *t, size_t n, uint32_t utc, int utc_min)
{
    const uint32_t m = (utc + 30) / 60 + (uint32_t)utc_min;
    snprintf(t, n, "%02d:%02d", (int)(m / 60 % 24), (int)(m % 60));
}

void three(const char *a, const char *an, int x, const char *b, const char *bn, const char *c, const char *cn)
{
    text(L, 228, a, &FONT_SIDE_M, BRIGHT);
    text(L, 250, an, &FONT_SIDE_S, DIM);
    text(x, 228, b, &FONT_SIDE_M, BRIGHT);
    text(x, 250, bn, &FONT_SIDE_S, DIM);
    text_r(R + 1, 228, c, &FONT_SIDE_M, BRIGHT);
    text_r(R, 250, cn, &FONT_SIDE_S, DIM);
    ink_bar(L, 266, R - L, 1, 130);
}

static float up_at(int which, uint32_t utc, float lat, float lon)      // how high it stands
{
    const double d = astro_day(utc);
    astro_body_t b;
    float alt, az;
    astro_body(which, d, &b);
    astro_altaz(b.ra, b.dec, lat, astro_lst(d, lon), &alt, &az);
    return which == AST_MOON ? astro_moon_topo(alt, b.dist) : alt;
}

static float phase_at(uint32_t utc)
{
    astro_body_t s, m;
    astro_body(AST_SUN, astro_day(utc), &s);
    astro_body(AST_MOON, astro_day(utc), &m);
    return astro_moon_phase(&s, &m);
}

/* what the page says, reckoned a step at a time while another page is shown: the board has no doubles of its own, a day's
 * curves are a third of a second */
enum { SKY_STEP = 20, SKY_N = 24 * 60 / SKY_STEP + 1, SKY_RISE = SKY_N * 2, SKY_SET, SKY_NOW, SKY_LEFT, SKY_NEXT, SKY_ALL };       // minutes between two points of a curve
static CORE_BIG struct {
    uint32_t day0, minute;             // the day the curves are of, the minute the rest is of
    float    lat, lon;
    int      at;                       // steps done
    float    h[2][SKY_N];              // how high the sun and the moon stand
    int32_t  rise, set, left;
    float    phase, sun, moon;
    double   days;                     // to the next full or new moon
} F;

int side_sky_ahead(const side_sky_t *s, int steps)
{
    if (!s->minute) {
        return 0;
    }
    const uint32_t utc = s->minute * 60, day0 = utc - (s->minute + (uint32_t)s->utc_min) % 1440 * 60;
    if (F.day0 != day0 || F.lat != s->lat || F.lon != s->lon) {
        F.day0 = day0;
        F.lat = s->lat;
        F.lon = s->lon;
        F.at = 0;
    }
    if (F.minute != s->minute) {
        F.minute = s->minute;
        F.at = F.at > SKY_NOW ? SKY_NOW : F.at;
    }
    for (; steps > 0 && F.at < SKY_ALL; steps--, F.at++) {
        const int k = F.at;
        if (k < SKY_RISE) {
            F.h[k & 1][k / 2] = up_at(k & 1 ? AST_MOON : AST_SUN, day0 + (uint32_t)(k / 2 * SKY_STEP * 60), s->lat, s->lon);
        } else if (k == SKY_RISE) {
            F.rise = astro_cross(AST_SUN, day0, s->lat, s->lon, -0.8333f, 1);
        } else if (k == SKY_SET) {
            F.set = astro_cross(AST_SUN, day0, s->lat, s->lon, -0.8333f, 0);
        } else if (k == SKY_NOW) {
            F.phase = phase_at(utc);
            F.sun = up_at(AST_SUN, utc, s->lat, s->lon);
            F.moon = up_at(AST_MOON, utc, s->lat, s->lon);
        } else if (k == SKY_LEFT) {
            F.left = astro_cross(AST_SUN, utc, s->lat, s->lon, -0.8333f, F.sun <= -0.8333f);
        } else {                                       // what comes next, and when: a round takes the moon 29.53 days
            const double at = F.phase < 0.5f ? 0.5 : 1.0;
            F.days = (at - (double)F.phase) * 29.53;
            for (int i = 0; i < 4; i++) {
                double off = (double)phase_at(utc + (uint32_t)(F.days * 86400.0)) - at;
                off = off < -0.5 ? off + 1.0 : off;
                F.days -= off * 29.53;
                F.days = F.days < 0 ? 0 : F.days;
            }
        }
    }
    return F.at >= SKY_ALL;
}

void side_sky(const side_env_t *e, const side_sky_t *s)
{
    enum { NS = SKY_N };
    char t[32], a[8], b[8];
    if (!s->minute) {
        waiting(e, "WAITING FOR THE TIME");
        return;
    }
    side_sky_ahead(s, SKY_ALL);
    const uint32_t local = s->minute + (uint32_t)s->utc_min, day0 = F.day0;
    const float phase = F.phase, sun_now = F.sun, moon_now = F.moon;
    const float (*const h)[SKY_N] = (const float (*)[SKY_N])F.h;
    part_rows(MID_Y, MID_H);

    const int up = sun_now > -0.8333f;
    const int32_t left = F.left;
    text(L, 105, !left ? "THE SUN STAYS" : up ? "SUN SETS IN" : "SUN RISES IN", &FONT_SIDE_S, DIM);
    const int mins = (int)(left + 30) / 60;
    if (!left) {
        snprintf(t, sizeof t, up ? "UP" : "DOWN");
    } else if (mins >= 60) {
        snprintf(t, sizeof t, "%dH %02dM", mins / 60, mins % 60);
    } else {
        snprintf(t, sizeof t, "%dM", mins);
    }
    text(L - 3, 153, t, &FONT_SIDE_L, BRIGHT);

    const int full = phase < 0.5f;
    const int in = (int)((local + (uint32_t)(F.days * 1440.0)) / 1440 - local / 1440);
    if (in <= 0) {
        snprintf(t, sizeof t, "%s MOON TODAY", full ? "FULL" : "NEW");
    } else if (in == 1) {
        snprintf(t, sizeof t, "%s MOON TOMORROW", full ? "FULL" : "NEW");
    } else {
        snprintf(t, sizeof t, "%s MOON IN %d DAYS", full ? "FULL" : "NEW", in);
    }
    text(L, 180, t, &FONT_SIDE_S, TEXT);
    moon(745, 126, 37, phase);

    const int32_t rise = F.rise, set = F.set;
    clock_text(a, sizeof a, day0 + (uint32_t)rise, s->utc_min);
    clock_text(b, sizeof b, day0 + (uint32_t)set, s->utc_min);
    snprintf(t, sizeof t, "%d%%", (int)lroundf((1.0f - cosf(phase * 2.0f * (float)M_PI)) * 50.0f));
    three(rise ? a : "--", "SUNRISE", 620, set ? b : "--", "SUNSET", t, "MOON");

    // the day from midnight to midnight: how high each stands. over the line it is up
    const int hor = 356, x0 = L, x1 = R - 1;
    float top = 10;
    for (int k = 0; k < NS; k++) {
        for (int w = 0; w < 2; w++) {
            top = h[w][k] > top ? h[w][k] : top;
        }
    }
    const float px = 66.0f / top, now = (float)(local % 1440) / 1440.0f;
    for (int x = x0; x <= x1; x++) {                   // the daylight under the sun's way
        const float q = (float)(x - x0) / (float)(x1 - x0) * (float)(NS - 1);
        const int k = q >= NS - 1 ? NS - 2 : (int)q;
        const float y = (h[0][k] + (h[0][k + 1] - h[0][k]) * (q - (float)k)) * px;
        for (int j = 1; (float)j < y; j++) {
            put(x, hor - j, 210, 255);
        }
    }
    for (int k = 1; k < 4; k++) {
        const int x = x0 + (x1 - x0) * k / 4;
        ink_bar(x, hor - 3, 1, 7, DIM);
        snprintf(t, sizeof t, "%02d", k * 6);
        text_c(x + 1, 397, t, &FONT_LABEL, DIM);
    }
    ink_bar(x0, hor, x1 - x0 + 1, 1, 260);
    for (int w = 1; w >= 0; w--) {
        for (int k = 0; k < NS - 1; k++) {
            const float xa = (float)x0 + (float)((x1 - x0) * k) / (NS - 1), xb = (float)x0 + (float)((x1 - x0) * (k + 1)) / (NS - 1);
            const float ya = (float)hor - fmaxf(h[w][k] * px, -24), yb = (float)hor - fmaxf(h[w][k + 1] * px, -24);
            const int over = h[w][k] + h[w][k + 1] > 0;
            if (over || (h[w][k] * px > -24 && h[w][k + 1] * px > -24)) {
                line(xa, ya, xb, yb, over ? 1.8f : 1.0f, over ? w ? 460 : 700 : 130);
            }
        }
    }
    const float nx = (float)x0 + now * (float)(x1 - x0);
    ink_bar((int)lroundf(nx), 284, 1, 100, 200);
    for (int w = 1; w >= 0; w--) {                     // where they stand now: the sun full, the moon a ring
        const float v = w ? moon_now : sun_now, y = (float)hor - fmaxf(v * px, -24), r = w ? 5.0f : 6.5f;
        disc(nx, y, r + 2.5f, SIDE_GROUND);
        if (w) {
            disc(nx, y, r, v > 0 ? 330 : 60);
            ring(nx, y, r, 1.8f, v > 0 ? TEXT : 330);
        } else {
            disc(nx, y, r, v > 0 ? BRIGHT : 200);
        }
    }
    part_colour(e);
    part_close(e);
}

/* --- the weather --- */

void side_weather(const side_env_t *e, const side_weather_t *s)
{
    static const char *const WIND[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    char t[32], v[24], h[8];
    if (!s->have) {
        waiting(e, "WAITING FOR THE FORECAST");
        return;
    }
    part_rows(MID_Y, MID_H);
    text(L, 105, "WEATHER NOW", &FONT_SIDE_S, DIM);
    snprintf(t, sizeof t, "%d\xB0%c", (int)lroundf((float)s->t10 / 10.0f), s->deg);
    text(L - 3, 153, t, &FONT_SIDE_L, BRIGHT);
    text(L, 180, s->say, &FONT_SIDE_S, TEXT);

    const float cx = 746, cy = 131, a = (float)(s->from + 180) * RAD_OF, dx = sinf(a), dy = -cosf(a);
    disc(cx, cy, 32, 30);                              // the wind: the arrow goes as it blows, north at the top
    ring(cx, cy, 32, 1.4f, 250);
    for (int k = 0; k < 8; k++) {
        const float q = (float)k * 45 * RAD_OF, r = k & 1 ? 28 : 26;
        line(cx + r * sinf(q), cy - r * cosf(q), cx + 30 * sinf(q), cy - 30 * cosf(q), k ? 1.2f : 2.4f, k ? 380 : TEXT);
    }
    line(cx - dx * 19, cy - dy * 19, cx + dx * 14, cy + dy * 14, 2.8f, BRIGHT);
    for (int k = 0; k < 9; k++) {                      // its head
        const float at = 22.0f - (float)k, w = (float)k * 0.62f;
        line(cx + dx * at - dy * w, cy + dy * at + dx * w, cx + dx * at + dy * w, cy + dy * at - dx * w, 1.3f, BRIGHT);
    }

    snprintf(v, sizeof v, "%s %s", WIND[(s->from + 22) / 45 % 8], s->wind_k);
    snprintf(h, sizeof h, "%d%%", s->humid);
    three(s->pres, s->pres_k, 618, s->wind, v, h, "HUMID");

    // the next 24 hours: how warm, and the rain under it
    int lo = 0, hi = 0;
    for (int k = 1; k < 25; k++) {
        lo = s->t[k] < s->t[lo] ? k : lo;
        hi = s->t[k] > s->t[hi] ? k : hi;
    }
    const int base = 380, x0 = L + 6, x1 = R - 8;
    const float span = fmaxf((float)(s->t[hi] - s->t[lo]), 40.0f), px = 46.0f / span;
    for (int k = 0; k < 24; k++) {                     // a bar an hour, 4 mm the tallest
        const int x = x0 + (x1 - x0) * k / 24, tall = s->rain10[k] ? 4 + (int)clip((float)s->rain10[k], 0, 40) : 0;
        ink_bar(x + 1, base - tall, 8, tall, 300);
    }
    ink_bar(L, base, R - L, 1, 200);
    for (int k = 0; k < 25; k++) {
        const int hr = (s->hour + k) % 24;
        if (hr % 6 == 0) {
            const int x = x0 + (x1 - x0) * k / 24;
            ink_bar(x, base, 1, 4, DIM);
            snprintf(t, sizeof t, "%02d", hr);
            const int w = wide(t, &FONT_LABEL);
            text(x - w / 2 < L ? L : x + w / 2 > R ? R - w : x - w / 2, 397, t, &FONT_LABEL, DIM);
        }
    }
    float yat[25];
    for (int k = 0; k < 25; k++) {
        yat[k] = 358.0f - (float)(s->t[k] - s->t[lo]) * px;
    }
    for (int pass = 0; pass < 2; pass++) {             // the dark round the line first
        for (int k = 0; k < 24; k++) {
            const float xa = (float)x0 + (float)((x1 - x0) * k) / 24, xb = (float)x0 + (float)((x1 - x0) * (k + 1)) / 24;
            line(xa, yat[k], xb, yat[k + 1], pass ? 1.9f : 5.0f, pass ? 720 : SIDE_GROUND);
        }
    }
    for (int k = 0; k < 2; k++) {                      // its warmest and its coldest
        const int i = k ? lo : hi, x = x0 + (x1 - x0) * i / 24, y = (int)lroundf(yat[i]);
        snprintf(t, sizeof t, "%d\xB0", (int)lroundf((float)s->t[i] / 10.0f));
        const int w = wide(t, &FONT_SIDE_S), bx = x - w / 2 < L ? L : x + w / 2 > R ? R - w : x - w / 2;
        disc((float)x, (float)y, 5.0f, SIDE_GROUND);
        disc((float)x, (float)y, 3.0f, BRIGHT);
        text(bx + 3, k ? y + 20 : y - 8, t, &FONT_SIDE_S, TEXT);
    }
    disc((float)x0, yat[0], 5.0f, SIDE_GROUND);        // now
    disc((float)x0, yat[0], 3.4f, BRIGHT);
    part_colour(e);
    part_close(e);
}
#endif
