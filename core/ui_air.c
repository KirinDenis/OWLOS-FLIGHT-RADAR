/* ui_air - the desk's WIFI SCAN: the air round the board, from its own radio (air.h), no server asked. three pages,
 * the panel's buttons:
 * BUSY   how much of the time each channel is taken: a column a channel, the round before behind it, and so on back.
 *        solid what the board hears itself, pale what the routers there say of their own channel
 * WAVES  every network a wave on its channel, as high as it is loud, as wide as the channels it takes, one behind
 *        another: the faint ones in front, the loud ones the mountains behind them
 * LIST   all of them, with what each says of itself
 * a tap on one picks it: its card, its last minute round a dial, and FIND, to walk with: the last minute a golden
 * spiral of columns, now the nearest, that winds into the network itself, a star as bright as it is near.
 * colours: the theme's own for a network with a good lock, amber for one without or with an old one (WEP, the first
 * WPA), the board's own network in home's, red in ARCTIC */
#include "ui_int.h"
#include <stdlib.h>
#if RADAR_EPAPER
#include "paper.h"
#endif

#if DESK_SQUARE

#define WAVES_MAX  16              /* the loudest, drawn */
#define LABELS_MAX 10
#define FLOOR_DB   (-96.0f)
#define TREND_DB   3.0f            /* in 10 s: more is warmer, less than minus this colder */

static float dk(void) { return (float)GFX_H / 240.0f; }

/* the picture, left of the panel */
#define BX0   4
#define BX1   (PX - 4)
#define LROW  (HUD_BIG ? 34 : 30)  /* LIST's rows */
#define LIST_T (HUD_BIG ? 26 : 22)
#define LIST_B (GFX_H - 10)

#if RADAR_EPAPER
/* paper (ui_paper.c paper_draw): the page in the inks, its theme black on white, and drawn on top every 5 s in black
 * and white only, which the panel's partial refresh draws as it is: nothing that moves leaves a grey behind, and the
 * page is printed whole only when it is another one, and every 10 minutes (epd.c). a tone is a mark, turned into its
 * lines when the strip is done (paper_marks): pale a 45 degree line in four, half a line in two, dots every other
 * pixel. what is now is solid, what is older or only said by the routers paler, a network not heard for a while dotted */
#define PA_PALE RGB(0, 0, 9)
#define PA_HALF RGB(0, 0, 10)
#define PA_DOTS RGB(0, 0, 11)

static void paper_marks(canvas_t *cv)
{
    for (int r = 0; r < cv->h; r++) {
        uint32_t *row = cv->px + r * GFX_PW;
        const int y = cv->y0 + r;
        for (int x = 0; x < GFX_PW; x++) {
            const uint32_t c = row[x] & 0xFFFFFFu;
            if (c == PA_PALE) row[x] = ((x + y) & 3) == 0 ? P_BLACK : P_WHITE;
            else if (c == PA_HALF) row[x] = ((x + y) & 3) < 2 ? P_BLACK : P_WHITE;
            else if (c == PA_DOTS) row[x] = (x + y) & 1 ? P_BLACK : P_WHITE;
        }
    }
}

// part of a row in whole pixels, between the corners: a mark must stay itself
static void pspan(canvas_t *cv, int y, float x0, float x1, uint32_t c)
{
    const int a = (int)lroundf(fmaxf(x0, (float)BX0)), b = (int)lroundf(fminf(x1, (float)BX1)) - 1;
    if (b >= a) gfx_hline(cv, a, b, y, c, 256);
}

// a channel's number, the board's own white on black
static void ch_text(canvas_t *cv, int x, int y, const char *b, int own)
{
    const int w = hud_width(b);
    if (own) gfx_fill(cv, x - w / 2 - 2, y - 2, w + 4, (HUD_BIG ? 9 : MICRO_H) + 3, P_BLACK, 256);
    hud_text(cv, x - w / 2, y, b, own ? P_WHITE : P_BLACK, 256);
}
#define PAPER_OR(p, c) (p)                             /* the paper's colour, or the glass's */
#else
#define PAPER_OR(p, c) (c)
#endif

typedef struct { uint8_t net; float z, level, mid, flat; } wave_t;   /* z: how far back; mid, flat: its middle and half its flat top, channels */
typedef struct { int16_t x0, x1, y, h, full, dx, dy; uint8_t age; } col_t;   /* a column of FIND's: its front's foot, its height, of what; the way back */

typedef struct {
    uint16_t id[AIR_NETS];         /* how loud each is drawn, and how far back its wave, on their way to what they are now */
    float    level[AIR_NETS], z[AIR_NETS];   /* z under 0: not drawn yet */
    int      n;
    float    top;                  /* WAVES' scale: the dBm at its top */
    wave_t   w[WAVES_MAX];         /* the furthest back first */
    int      waves;
    struct { uint8_t net; int16_t x, y, w; } label[LABELS_MAX];
    int      labels;
    float    heard[AIR_CH + 1], busy[AIR_CH + 1], full;   /* BUSY's front row, and what its columns' full height is */
    uint8_t  talk[AIR_NETS];       /* who takes the most of the air first, sorted once a round */
    int      talks;
    col_t    col[AIR_HIST];        /* FIND's, the furthest back first */
    int      cols, star;           /* star: the network itself comes after this many of them */
    int16_t  sp[AIR_HIST][2];      /* its spiral on the floor, a point a second */
    uint32_t rounds;
} page_t;
static page_t *W;                  /* in the heap while the page is on the screen */

/* --- the words and colours --- */

static const char *net_name(const air_net_t *n)
{
    if (!n->ssid[0]) return "HIDDEN";
    for (const char *p = n->ssid; *p; p++) if ((unsigned char)*p > ' ') return n->ssid;
    return "NO NAME";                                  // only spaces
}

static const char *sec_name(int sec)
{
    static const char *const S[] = { "OPEN", "WEP", "WPA", "WPA2", "WPA3" };
    return S[sec <= AIR_WPA3 ? sec : AIR_WPA2];
}

static uint32_t net_colour(const air_t *a, const air_net_t *n)
{
    if (n == air_mine(a)) return C_HOME;
    return n->sec <= AIR_WPA ? C_LOW : C_PRIM;
}

/* the mark before a network's name, in its colour. paper: the board's own solid, one with no lock or an old one
 * striped, the others a line */
static void net_mark(canvas_t *cv, const air_t *a, const air_net_t *n, int x, int y, int w, int h)
{
#if RADAR_EPAPER
    if (n == air_mine(a)) gfx_fill(cv, x, y, w, h, P_BLACK, 256);
    else if (n->sec <= AIR_WPA) gfx_fill(cv, x, y, w, h, PA_HALF, 256);
    else gfx_fill(cv, x, y, 1, h, P_BLACK, 256);
#else
    gfx_fill(cv, x, y, w, h, net_colour(a, n), 240);
#endif
}

// how near a level is, 0..1, and its colour on FIND's columns and the dial: far, nearer, here
static float nearness(float level) { return clampf((level + 95.0f) / 60.0f, 0, 1); }
static uint32_t near_colour(float f) { return f < 0.5f ? C_PRIM : f < 0.75f ? C_LOW : C_FOCUS; }

/* not heard for a while: drawn paler till it is heard again or gone */
static int faded(const ui_t *u, const air_net_t *n) { return (int32_t)(u->now - n->last) > 25000; }

static float shown(int i) { return i < W->n ? W->level[i] : FLOOR_DB; }

/* a channel's colour by how busy it is: up to a quarter of the time, up to half, more */
static uint32_t busy_colour(float b) { return b < 0.25f ? C_PRIM : b < 0.5f ? C_LOW : TH == &UI_THEME[2] ? RGB(255, 76, 56) : C_ALARM; }   // AMBER's alarm is a purple

/* WAVES' room: a floor with a line a channel, the waves across it one behind another, the scale on the wall behind */
#define RG_F    ((float)GFX_H - (HUD_BIG ? 42.0f : 34.0f))     /* the floor's front edge */
#define RG_V    (0.03f * (float)GFX_H)                         /* the floor's lines run together up there */
#define RG_H    (0.67f * (float)GFX_H)                         /* the scale's full height at the front */
#define RG_X    ((float)PX * 0.5f)
#define RG_P    (((float)PX - 12.0f) / 15.8f)                  /* a channel at the front */
#define RG_BACK 15.0f                                          /* the last wave; the wall a step behind it */
#define RG_DEEP 0.75f                                          /* a wave is this thick */
#define NUM_Y   ((int)RG_F + (HUD_BIG ? 8 : 6))
#define HEAT_Y  (NUM_Y + (HUD_BIG ? 14 : 10))

static float rg_s(float z) { return 1.0f / (1.0f + 0.04f * z); }
static float rg_floor(float s) { return RG_V + (RG_F - RG_V) * s; }
static float rg_x(float ch, float s) { return RG_X + (ch - 7.0f) * RG_P * s; }
static float rg_db(float s) { return RG_H * s / (W->top - FLOOR_DB); }                        // pixels a dB
// half a wave's width so many dB under its top, channels: round shoulders, flat's width, the slopes
static float rg_half(const wave_t *w, float d) { return w->flat * (d < 5.0f ? 0.62f + 0.38f * sqrtf(fmaxf(d, 0) / 5.0f) : 1.0f) + sqrtf(fmaxf(d, 0) / 40.0f); }
static float rg_top(const wave_t *w) { const float s = rg_s(w->z); return rg_floor(s) - fmaxf((w->level - FLOOR_DB) * rg_db(s), 2.0f); }

/* --- once a frame --- */

/* a network's wave: flat over its channel, down past 1.4 channels from the middle, 40 dB a channel and faster. 40 MHz
 * is flat over both halves. drawn from its level, not measured: the board has no spectrum analyser */
static void place_waves(const air_t *a)
{
    const int n = a->nets < WAVES_MAX ? a->nets : WAVES_MAX;
    const float step = n > 1 ? clampf(RG_BACK / (float)(n - 1), 1.0f, 2.4f) : 0;
    W->waves = 0;
    for (int k = 0; k < a->nets; k++) {
        const int i = a->order[k];
        const air_net_t *t = &a->net[i];
        if (k >= n) { W->z[i] = -1.0f; continue; }
        const float z = (float)(n - 1 - k) * step;     // the loudest at the back: it stands over all in front of it
        W->z[i] = W->z[i] < 0 ? z : W->z[i] + (z - W->z[i]) * 0.3f;
        const wave_t w = { (uint8_t)i, W->z[i], W->level[i], (float)t->ch + 2.0f * (float)t->side, t->side ? 3.4f : 1.4f };
        int j = W->waves++;
        while (j > 0 && W->w[j - 1].z < w.z) { W->w[j] = W->w[j - 1]; j--; }
        W->w[j] = w;
    }
}

/* the names over the waves, the loudest first: moved up where one is already, left out where that does not help */
static void place_labels(const ui_t *u, const air_t *a)
{
    const int h = HUD_BIG ? 12 : 10, most = HUD_BIG ? 92 : 70;
    W->labels = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < W->waves && W->labels < LABELS_MAX; k++) {
            const wave_t *v = &W->w[k];
            const air_net_t *n = &a->net[v->net];
            const int first = n->id == u->air_sel || n == air_mine(a);   // the picked one's and the board's own before all
            if (first == pass) continue;
            if (u->air_ch && !first && !air_reaches(n, u->air_ch)) continue;
            int w = font_width(&FONT_SMALL, net_name(n));
            if (w > most) w = most;
            const float s = rg_s(v->z + RG_DEEP);
            int x = (int)rg_x(v->mid, s) - w / 2, y = (int)(rg_top(v) - (rg_floor(rg_s(v->z)) - rg_floor(s))) - h - 1, ok = 0;
            if (x < BX0 + 6) x = BX0 + 6;
            if (x + w > BX1 - 6) x = BX1 - 6 - w;
            for (int t = 0; t < 2 && !ok; t++) {
                ok = y >= (HUD_BIG ? 22 : 18);
                for (int q = 0; q < W->labels && ok; q++)
                    if (x < W->label[q].x + W->label[q].w + 4 && W->label[q].x < x + w + 4 && y < W->label[q].y + h && W->label[q].y < y + h) ok = 0;
                if (!ok) y -= h;
            }
            if (!ok) continue;
            W->label[W->labels].net = v->net;
            W->label[W->labels].x = (int16_t)x;
            W->label[W->labels].y = (int16_t)y;
            W->label[W->labels++].w = (int16_t)w;
        }
}

/* FIND's floor: a golden spiral, as the desk's own: a quarter turn is 1.618 times nearer its middle. now at its outer
 * end, the nearest to the eye; a second is 7.2 degrees on, so the minute goes round once and winds into the middle */
#define SP_R     (1.12f * (float)GFX_H)                        /* now from the middle, at the front */
#define SP_D     (1.60f * (float)GFX_H)                        /* the eye from the front */
#define SP_F     ((float)GFX_H - (HUD_BIG ? 30.0f : 24.0f))
#define SP_V     (-0.20f * (float)GFX_H)
#define SP_H     (0.60f * (float)GFX_H)                        /* a full column at the front */
#define SP_X     ((float)PX * 0.74f)
#define SP_TURN  0.1257f
#define SP_0     0.17f                                         /* now is this far round already: the middle looks out beside it */
#define SP_STAR  0.40f                                         /* the star's height, of a full column there */

// the spiral's point of so many seconds ago, how far back it is. what is there is s times its size at the front
static float sp_s(float depth) { return SP_D / (SP_D + depth); }
static float sp_y(float s) { return SP_V + (SP_F - SP_V) * s; }
static float sp_at(float age, float *r, float *x)
{
    const float t = age * SP_TURN;
    *r = SP_R * expf(-0.30635f * t);                   // ln 1.618 a quarter turn
    const float depth = SP_R - *r * cosf(t + SP_0);
    *x = SP_X - *r * sinf(t + SP_0) * sp_s(depth);
    return depth;
}

static void place_spiral(const ui_t *u, const air_net_t *n)
{
    const float part = (float)(u->now % 1000u) / 1000.0f;      // a second's column goes on to the next one's place in that second
    float back[AIR_HIST], r, x;
    W->cols = W->star = 0;
    for (int i = 0; i < AIR_HIST; i++) {               // 0: now, as it is heard; then the minute's seconds
        const float at = sp_at((float)i, &r, &x);
        W->sp[i][0] = (int16_t)lroundf(x);
        W->sp[i][1] = (int16_t)lroundf(sp_y(sp_s(at)));
        const int8_t v = i ? n->hist[(n->head + AIR_HIST - i) % AIR_HIST] : 0;
        if (v == AIR_NONE || (i == 1 && part < 0.5f)) continue;   // not heard then; still inside now's
        const float depth = sp_at(i ? (float)i - 1.0f + part : 0, &r, &x), s = sp_s(depth), half = r * SP_TURN * 0.37f;
        const float s1 = sp_s(depth + 2.0f * half), f = fmaxf(nearness(i ? (float)v : n->level), 0.03f), full = SP_H * s * powf(r / SP_R, 0.6f);
        const col_t c = { (int16_t)lroundf(x - half * s), (int16_t)lroundf(x + half * s), (int16_t)lroundf(sp_y(s)),
                          (int16_t)lroundf(f * full), (int16_t)lroundf(full), (int16_t)lroundf(((float)PX * 0.5f - x) * (1.0f - s1 / s)),
                          (int16_t)lroundf(sp_y(s) - sp_y(s1)), (uint8_t)i };
        int j = W->cols++;
        while (j > 0 && back[j - 1] < depth) { W->col[j] = W->col[j - 1]; back[j] = back[j - 1]; j--; }
        W->col[j] = c;
        back[j] = depth;
    }
    while (W->star < W->cols && back[W->star] > SP_R) W->star++;
}

void air_page_frame(ui_t *u)
{
    if (u->view != VIEW_AIR || !u->air) {
        if (W) { free(W); W = NULL; }
        return;
    }
    const air_t *a = u->air;
    if (!W) {
        if ((W = calloc(1, sizeof *W)) == NULL) return;
        W->top = -40.0f;
        W->full = 0.5f;
    }
    if (u->air_sel && !air_find(a, u->air_sel)) {      // not heard for a while
        toast(u, "NETWORK GONE");
        u->air_sel = 0;
        u->air_find = 0;
    }
    uint16_t id[AIR_NETS];                             // each one's level eased on, wherever it stands in the table now
    float lv[AIR_NETS], z[AIR_NETS], loud = FLOOR_DB;
    for (int i = 0; i < a->nets; i++) {
        float was = FLOOR_DB;                          // a new one grows out of the floor
        z[i] = -1.0f;
        for (int k = 0; k < W->n; k++) if (W->id[k] == a->net[i].id) { was = W->level[k]; z[i] = W->z[k]; }
        id[i] = a->net[i].id;
        lv[i] = was + (a->net[i].level - was) * 0.35f;
        loud = fmaxf(loud, a->net[i].slow);
    }
    memcpy(W->id, id, sizeof id[0] * a->nets);
    memcpy(W->level, lv, sizeof lv[0] * a->nets);
    memcpy(W->z, z, sizeof z[0] * a->nets);
    W->n = a->nets;
    /* the scale fits what is there, in steps of 10 dB: up to -30 the far networks of a quiet place all lay on the floor */
    const float want = clampf(ceilf((loud + 5.0f) / 10.0f) * 10.0f, -60.0f, -20.0f);
    if (a->nets && (want > W->top || loud + 12.0f < W->top - 10.0f)) W->top = want;
    float most = 0;
    for (int c = 1; c <= AIR_CH; c++) {
        W->heard[c] += (a->heard[c] - W->heard[c]) * 0.35f;
        W->busy[c] += (a->busy[c] - W->busy[c]) * 0.35f;
        most = fmaxf(most, a->busy[c]);
        for (int r = 0; r < a->rows; r++) most = fmaxf(most, (float)a->row[r][c] / 255.0f);
    }
    {   /* a column's full height: the least step the busiest fits under, down again only well clear of it */
        static const float F[] = { 0.2f, 0.3f, 0.4f, 0.5f, 0.65f, 0.8f, 1.0f };
        int k = 0;
        while (k < 6 && most > F[k] * 0.95f) k++;
        if (F[k] > W->full || most < W->full * 0.6f || !W->rounds) W->full = F[k];
    }
    if (a->rounds != W->rounds || W->talks != a->nets) {
        W->rounds = a->rounds;
        W->talks = a->nets;
        for (int i = 0; i < a->nets; i++) {
            int j = i - 1;
            while (j >= 0 && a->net[W->talk[j]].share < a->net[i].share) { W->talk[j + 1] = W->talk[j]; j--; }
            W->talk[j + 1] = (uint8_t)i;
        }
    }
    if (u->air_find && u->air_sel) {
        place_spiral(u, air_find(a, u->air_sel));
    } else if (u->air_page == AIRP_WAVES) {
        place_waves(a);
        place_labels(u, a);
    }
}

/* --- WAVES --- */

static void ch_numbers(const ui_t *u, canvas_t *cv, const air_t *a)
{
    if (!gfx_touches(cv, (int)RG_F, GFX_H)) return;
    char b[8];
    const air_net_t *mine = air_mine(a);
    const int cell = (int)RG_P - 2, h = HUD_BIG ? 5 : 4;
    for (int c = 1; c <= AIR_CH; c++) {
        const int x = (int)lroundf(rg_x((float)c, 1.0f));
        snprintf(b, sizeof b, "%d", c);
#if RADAR_EPAPER
        ch_text(cv, x, NUM_Y, b, mine && mine->ch == c);
        if (!a->known[c]) continue;                    // how busy: a bar along the cell's foot, as long as it is
        gfx_hline(cv, x - cell / 2, x - cell / 2 + cell - 1, HEAT_Y + h - 1, P_BLACK, 256);
        gfx_fill(cv, x - cell / 2, HEAT_Y, (int)lroundf((float)cell * clampf(W->busy[c] * 2.0f, 0, 1)), h, P_BLACK, 256);
        continue;
#endif
        const uint32_t col = mine && mine->ch == c ? C_HOME : c == u->air_ch ? C_FOCUS : C_DIM;
        hud_text(cv, x - hud_width(b) / 2, NUM_Y, b, col, 245);
        if (!a->known[c]) continue;                    // how busy it is: BUSY's column from above
        gfx_fill(cv, x - cell / 2, HEAT_Y, cell, h, C_QUIET, 60);
        gfx_fill(cv, x - cell / 2, HEAT_Y, cell, h, busy_colour(W->busy[c]), (int)(60.0f + 195.0f * clampf(W->busy[c] * 2.0f, 0, 1)));
    }
}

// part of a row between two points, its ends as much of their pixels as they cover
static void span(canvas_t *cv, int y, float x0, float x1, uint32_t c, int a)
{
    x0 = fmaxf(x0, (float)BX0);
    x1 = fminf(x1, (float)BX1);
    if (x1 - x0 < 0.1f) return;
    const int i0 = (int)ceilf(x0), i1 = (int)floorf(x1);
    if (i0 > i1) { gfx_hline(cv, i1, i1, y, c, (int)((float)a * (x1 - x0))); return; }
    if ((float)i0 > x0) gfx_hline(cv, i0 - 1, i0 - 1, y, c, (int)((float)a * ((float)i0 - x0)));
    if (i1 > i0) gfx_hline(cv, i0, i1 - 1, y, c, a);
    if (x1 > (float)i1) gfx_hline(cv, i1, i1, y, c, (int)((float)a * (x1 - (float)i1)));
}

/* a wave, a solid as thick as RG_DEEP, row by row: its back's outline where that looks out past its front, the roof
 * lit, the left side less, the right one in the shade; then its front, darker downwards, with a hot edge.
 * state 1: the picked one. 2: another is asked about */
static void wave_draw(canvas_t *cv, const wave_t *w, uint32_t c, int state)
{
    const float s0 = rg_s(w->z), s1 = rg_s(w->z + RG_DEEP), b0 = rg_floor(s0), top = rg_top(w), k = rg_db(s0), p = RG_P * s0;
    const float xm = rg_x(w->mid, s0), dx = rg_x(w->mid, s1) - xm, h = b0 - top;
    const int dy = (int)fmaxf(roundf(b0 - rg_floor(s1)), 2.0f), bot = (int)roundf(b0);
    int ya = (int)ceilf(top) - dy, yb = bot - 1;
    if (!gfx_touches(cv, ya, yb)) return;
    if (ya < gfx_lrow0(cv)) ya = gfx_lrow0(cv);      // the layout's rows this strip touches
    if (yb > gfx_lrow1(cv)) yb = gfx_lrow1(cv);
#if RADAR_EPAPER
    {   /* paper: its roof and sides pale lines (the picked one's black, one not asked about bare), its front white over
         * the waves behind it, its edge black (dotted on one not asked about) */
        const uint32_t sky = state == 1 ? P_BLACK : state == 2 ? P_WHITE : PA_PALE, edge = state == 2 ? PA_DOTS : P_BLACK;
        float over = 0;
        (void)c;
        for (int y = ya; y <= yb; y++) {
            const int n = dy < bot - y ? dy : bot - y;
            const float bd = ((float)(y + n) - top) / k, back = rg_half(w, bd) * p, m = xm + dx * (float)n / (float)dy;
            if ((float)y < top) { pspan(cv, y, m - back, m + back, sky); continue; }
            const float d = (float)y - top, half = rg_half(w, d / k) * p;
            if (y == ya || d < 1.0f) over = d < 1.0f ? 0 : rg_half(w, (d - 1.0f) / k) * p;
            if (m - back < xm - half) pspan(cv, y, m - back, xm - half, sky);
            if (m + back > xm + half) pspan(cv, y, xm + half, m + back, sky);
            pspan(cv, y, xm - half, xm + half, P_WHITE);
            const float in = fminf(over, half - (state == 1 ? 2.6f : 1.6f));
            pspan(cv, y, xm - half, xm - in, edge);
            pspan(cv, y, xm + in, xm + half, edge);
            over = half;
        }
        return;
    }
#endif
    const int lit = state == 1 ? 256 : state == 2 ? 95 : 210;
    const uint32_t roof = gfx_mix(C_BG0, c, (uint32_t)(lit * 225 / 256)), left = gfx_mix(C_BG0, c, (uint32_t)(lit * 120 / 256));
    const uint32_t right = gfx_mix(C_BG0, c, (uint32_t)(lit * 70 / 256)), hot = gfx_mix(gfx_mix(C_BG0, c, (uint32_t)lit), RGB(255, 255, 255), state == 2 ? 0 : 80);
    float over = 0;                                    // the front's half width a row higher: the edge goes as far in
    for (int y = ya; y <= yb; y++) {
        const int n = dy < bot - y ? dy : bot - y;     // the back, n rows up the screen, dx along
        const float bd = ((float)(y + n) - top) / k, back = rg_half(w, bd) * p, m = xm + dx * (float)n / (float)dy;
        if ((float)y < top) { span(cv, y, m - back, m + back, roof, 256); continue; }
        const float d = (float)y - top, half = rg_half(w, d / k) * p;
        if (y == ya || d < 1.0f) over = d < 1.0f ? 0 : rg_half(w, (d - 1.0f) / k) * p;
        const uint32_t up = (uint32_t)clampf(256.0f - bd * 40.0f, 0, 256);   // the shoulders still look up
        if (m - back < xm - half) span(cv, y, m - back, xm - half, gfx_mix(left, roof, up), 256);
        if (m + back > xm + half) span(cv, y, xm + half, m + back, gfx_mix(right, roof, up), 256);
        span(cv, y, xm - half, xm + half, gfx_mix(C_BG0, c, (uint32_t)((float)lit * (0.50f - 0.38f * d / h))), 240);
        const float in = fminf(over, half - 1.6f);
        span(cv, y, xm - half, xm - in, hot, 256);
        span(cv, y, xm + in, xm + half, hot, 256);
        over = half;
    }
}

static void waves_draw(ui_t *u, canvas_t *cv, const air_t *a)
{
    char b[16];
    const float sw = rg_s(RG_BACK + 1.5f), fw = rg_floor(sw);
    const int x0 = BX0 + (HUD_BIG ? 10 : 7), x1 = BX1 - (HUD_BIG ? 10 : 7);
    for (int db = (int)W->top; db > (int)FLOOR_DB; db -= 10) {   // the wall behind, its scale
        const int y = (int)lroundf(fw - ((float)db - FLOOR_DB) * rg_db(sw));
        if (!gfx_touches(cv, y - 10, y + 10)) continue;
        snprintf(b, sizeof b, "%d", db);
        hud_text(cv, x0, y - (HUD_BIG ? 5 : 2), b, C_QUIET, 235);
        gfx_hline(cv, x0 + hud_width(b) + 5, x1, y, PAPER_OR(PA_DOTS, C_QUIET), PAPER_OR(256, 70));
    }
    if (u->air_ch) {                                   // the asked channel's lane
        const float c = (float)u->air_ch, q[8] = { rg_x(c - 0.5f, 1), RG_F, rg_x(c + 0.5f, 1), RG_F, rg_x(c + 0.5f, sw), fw, rg_x(c - 0.5f, sw), fw };
        gfx_poly(cv, q, 4, C_FOCUS, 60);
    }
    if (gfx_touches(cv, (int)fw - 2, (int)RG_F + 2)) {
#if RADAR_EPAPER
        for (int c = 1; c <= AIR_CH; c++) {            // paper: the channels' lines dotted, the far edge too, the near one a line
            const float xa = rg_x((float)c, 1), xb = rg_x((float)c, sw);
            for (float y = RG_F; y >= fw; y -= 3.0f)
                gfx_fill(cv, (int)lroundf(xa + (xb - xa) * (RG_F - y) / (RG_F - fw)), (int)lroundf(y), 1, 1, P_BLACK, 256);
        }
        gfx_hline(cv, x0, x1, (int)fw, PA_DOTS, 256);
        gfx_hline(cv, x0, x1, (int)RG_F, P_BLACK, 256);
#else
        for (int c = 1; c <= AIR_CH; c++) gfx_line(cv, rg_x((float)c, 1), RG_F, rg_x((float)c, sw), fw, 1.0f, C_QUIET, c == u->air_ch ? 220 : 90);
        gfx_hline(cv, x0, x1, (int)fw, C_QUIET, 110);
        gfx_hline(cv, x0, x1, (int)RG_F, C_QUIET, 200);
#endif
    }
    for (int k = 0; k < W->waves; k++) {
        const air_net_t *n = &a->net[W->w[k].net];
        const int sel = n->id == u->air_sel;
        const int out = (u->air_ch && !air_reaches(n, u->air_ch)) || (u->air_sel && !sel) || faded(u, n);   // another one is asked about
        wave_draw(cv, &W->w[k], sel ? C_FOCUS : net_colour(a, n), sel ? 1 : out ? 2 : 0);
    }
    for (int k = 0; k < W->labels; k++) {
        const air_net_t *n = &a->net[W->label[k].net];
        const int y = W->label[k].y, sel = n->id == u->air_sel, out = u->air_sel && !sel;
        if (!gfx_touches(cv, y - 2, y + 14)) continue;
        gfx_fill(cv, W->label[k].x - 2, y, W->label[k].w + 4, HUD_BIG ? 12 : 10, C_BG0, PAPER_OR(256, out ? 60 : 140));
        font_text_clip(cv, &FONT_SMALL, W->label[k].x, y, net_name(n), sel ? C_FOCUS : net_colour(a, n), out ? 110 : 255, W->label[k].w + 1);
    }
    ch_numbers(u, cv, a);
}

/* --- BUSY: the columns, a round behind a round, seen from above their front row --- */

#define CITY_F   ((float)GFX_H - (HUD_BIG ? 40.0f : 32.0f))   /* the front row stands here */
#define CITY_V   (-0.02f * (float)GFX_H)                      /* the rows run together up there */
#define CITY_H   (0.48f * (float)GFX_H)                       /* a full column of the front row */
#define CITY_X   ((float)PX * 0.5f)
#define CITY_P   (((float)PX - 20.0f) / 13.2f)
#define DEEP     0.55f                                        /* a column, of the way to the next row */

static float city_s(float z) { return 1.0f / (1.0f + 0.085f * z); }
static float city_y(float s) { return CITY_V + (CITY_F - CITY_V) * s; }

// far rows go into the dark
static uint32_t fog(uint32_t c, int light, float z)
{
    const uint32_t l = gfx_mix(C_BG0, c, (uint32_t)light);
    return gfx_mix(l, C_BG0, (uint32_t)clampf(z * 12.0f, 0, 185));
}

/* a column: its side towards the middle, its roof, its front. v its height, 0..1 of full, own the solid part of it.
 * the colours go up it as on a level meter: to a quarter of the time, to half, over it */
static void column(canvas_t *cv, int c, float z, float v, float own, int lit)
{
    const float s0 = city_s(z), s1 = city_s(z + DEEP), b0 = city_y(s0), b1 = city_y(s1);
    const float full = W->full, h0 = fmaxf(v / full, 0.012f) * CITY_H * s0, h1 = h0 * s1 / s0;
    if (!gfx_touches(cv, (int)(b1 - h1) - 1, (int)b0 + 2)) return;
    const float off = ((float)c - 7.0f) * CITY_P, half = CITY_P * 0.36f;
    const float l0 = CITY_X + (off - half) * s0, r0 = CITY_X + (off + half) * s0;
    const float l1 = CITY_X + (off - half) * s1, r1 = CITY_X + (off + half) * s1;
    const float cut[4] = { 0, fminf(0.25f, v), fminf(0.5f, v), v };
    const uint32_t col[3] = { C_PRIM, C_LOW, C_ALARM };
    const int x0 = (int)lroundf(l0), x1 = (int)lroundf(r0);
#if RADAR_EPAPER
    {   /* paper: a box in lines, white over what is behind it, its side pale lines. the front row what the board heard
         * solid and what the routers say on top of it half lines; the rounds before white, in their lines only */
        (void)cut;
        (void)col;
        (void)lit;
        if (c != 7) {
            const float f = c < 7 ? r0 : l0, e = c < 7 ? r1 : l1;
            const int from = (int)lroundf(fminf(f, e)), to = (int)lroundf(fmaxf(f, e));
            for (int x = from; x < to; x++) {
                const float t = clampf(((float)x + 0.5f - f) / (e - f), 0, 1);
                gfx_vline(cv, x, (int)lroundf(b0 - h0 + (b1 - h1 - b0 + h0) * t), (int)lroundf(b0 + (b1 - b0) * t), PA_PALE, 256);
            }
        }
        const int y0 = (int)lroundf(b1 - h1), y1 = (int)lroundf(b0 - h0), yb = (int)lroundf(b0);
        for (int y = y0; y < y1; y++) {                // the roof white, its edges black
            const float t = ((float)y + 0.5f - (float)y0) / (float)(y1 - y0);
            const int l = (int)lroundf(l1 + (l0 - l1) * t), r = (int)lroundf(r1 + (r0 - r1) * t) - 1;
            gfx_hline(cv, l, r, y, y == y0 ? P_BLACK : P_WHITE, 256);
            gfx_fill(cv, l, y, 1, 1, P_BLACK, 256);
            gfx_fill(cv, r, y, 1, 1, P_BLACK, 256);
        }
        if (z > 0) {
            gfx_fill(cv, x0, y1, x1 - x0, yb - y1, P_WHITE, 256);
        } else {
            int ym = (int)lroundf(b0 - fminf(own, v) / full * CITY_H * s0);
            if (ym < y1) ym = y1;
            gfx_fill(cv, x0, y1, x1 - x0, ym - y1, PA_HALF, 256);
            gfx_fill(cv, x0, ym, x1 - x0, yb - ym, P_BLACK, 256);
        }
        gfx_hline(cv, x0, x1 - 1, y1, P_BLACK, 256);
        gfx_vline(cv, x0, y1, yb - 1, P_BLACK, 256);
        gfx_vline(cv, x1 - 1, y1, yb - 1, P_BLACK, 256);
        return;
    }
#endif
    if (c != 7) {                                      // the side
        const float f = c < 7 ? r0 : l0, e = c < 7 ? r1 : l1;
        const int from = (int)lroundf(fminf(f, e)), to = (int)lroundf(fmaxf(f, e));
        const uint32_t dark = fog(busy_colour(v), lit ? 130 : 90, z);
        for (int x = from; x < to; x++) {
            const float t = clampf(((float)x + 0.5f - f) / (e - f), 0, 1);
            gfx_vline(cv, x, (int)lroundf(b0 - h0 + (b1 - h1 - b0 + h0) * t), (int)lroundf(b0 + (b1 - b0) * t), dark, 256);
        }
    }
    const int y0 = (int)lroundf(b1 - h1), y1 = (int)lroundf(b0 - h0);
    const uint32_t roof = fog(busy_colour(v), lit ? 250 : 215, z);
    for (int y = y0; y < y1; y++) {                    // the roof
        const float t = ((float)y + 0.5f - (float)y0) / (float)(y1 - y0);
        gfx_hline(cv, (int)lroundf(l1 + (l0 - l1) * t), (int)lroundf(r1 + (r0 - r1) * t) - 1, y, roof, 256);
    }
    for (int k = 0; k < 3; k++) {                      // the front
        if (k && cut[k + 1] <= cut[k]) break;
        const float lo = cut[k], hi = k == 0 && v / full < 0.012f ? 0.012f * full : cut[k + 1];
        const int ya = (int)lroundf(b0 - hi / full * CITY_H * s0), yb = (int)lroundf(b0 - lo / full * CITY_H * s0);
        const int ym = (int)lroundf(b0 - clampf(own, lo, hi) / full * CITY_H * s0);
        if (ym > ya) gfx_fill(cv, x0, ya, x1 - x0, ym - ya, fog(col[k], lit ? 120 : 95, z), 256);
        if (yb > ym) gfx_fill(cv, x0, ym, x1 - x0, yb - ym, fog(col[k], lit ? 250 : z > 0 ? 115 : 195, z), 256);
    }
}

static void city_draw(ui_t *u, canvas_t *cv, const air_t *a)
{
    char b[16];
    const air_net_t *sel = air_find(a, u->air_sel), *mine = air_mine(a);
    const int seg = HUD_BIG ? 5 : 4;
    for (int z = a->rows; z >= 0; z--) {
        const uint8_t *row = z ? a->row[(a->row_at + 2 * AIR_ROWS - z) % AIR_ROWS] : NULL;
        if (z == AIR_ROWS) continue;                   // the oldest is next to go: its place is the new one's
        const float s = city_s((float)z);
        if (!gfx_touches(cv, (int)(city_y(city_s((float)z + DEEP)) - CITY_H * s) - 1, (int)city_y(s) + 2)) continue;
        for (int k = 0; k < AIR_CH; k++) {             // from both ends to the middle: a side is hidden by the next front
            const int c = k & 1 ? AIR_CH - k / 2 : 1 + k / 2;
            const float v = row ? (float)row[c] / 255.0f : W->busy[c];
            column(cv, c, (float)z, v, row ? v : W->heard[c], sel && sel->ch == c);
        }
    }
    for (int y = (int)CITY_F - seg; y > (int)(CITY_F - CITY_H); y -= seg) {   // the front row in steps, a level meter's
        if (!gfx_touches(cv, y, y + 1)) continue;
        for (int c = 1; c <= AIR_CH; c++) {
            if (CITY_F - W->busy[c] / W->full * CITY_H > (float)y) continue;
            const float x = CITY_X + ((float)c - 7.0f) * CITY_P;
            gfx_hline(cv, (int)lroundf(x - CITY_P * 0.36f), (int)lroundf(x + CITY_P * 0.36f) - 1, y, C_BG0, 170);
        }
    }
    for (int c = 1; c <= AIR_CH; c++) {
        const int x = (int)lroundf(CITY_X + ((float)c - 7.0f) * CITY_P), y = (int)(CITY_F - W->busy[c] / W->full * CITY_H) - (HUD_BIG ? 13 : 8);
        if (a->known[c] && gfx_touches(cv, y - 2, y + 12)) {   // how much, over its column
            snprintf(b, sizeof b, "%d", (int)lroundf(W->busy[c] * 100.0f));
            const int w = hud_width(b);
            gfx_fill(cv, x - w / 2 - 1, y, w + 2, HUD_BIG ? 11 : 7, C_BG0, PAPER_OR(256, 150));
            hud_text(cv, x - w / 2, y + 1, b, C_FOCUS, 250);
        }
        if (!gfx_touches(cv, (int)CITY_F, GFX_H)) continue;
        snprintf(b, sizeof b, "%d", c);
#if RADAR_EPAPER
        ch_text(cv, x, (int)CITY_F + (HUD_BIG ? 8 : 6), b, mine && mine->ch == c);
#else
        hud_text(cv, x - hud_width(b) / 2, (int)CITY_F + (HUD_BIG ? 8 : 6), b, mine && mine->ch == c ? C_HOME : sel && sel->ch == c ? C_FOCUS : C_DIM, 245);
#endif
    }
}

/* --- LIST --- */

static int list_rows_h(void) { return LIST_B - LIST_T; }

int air_list_max(const ui_t *u)
{
    const int m = (u->air ? u->air->nets : 0) * LROW - list_rows_h();
    return m > 0 ? m : 0;
}

static void level_bar(canvas_t *cv, int x, int y, int w, int h, float level, uint32_t c, int old)
{
    const int cell = HUD_BIG ? 5 : 4, n = w / cell, on = (int)lroundf(clampf((level + 95.0f) / 60.0f, 0.03f, 1) * (float)n);
#if RADAR_EPAPER
    (void)c;
    for (int i = 0; i < n; i++) {                      // paper: the cells it is up to solid, dotted when not heard lately, the rest their foot
        if (i < on) gfx_fill(cv, x + i * cell, y, cell - 1, h, old ? PA_DOTS : P_BLACK, 256);
        else gfx_hline(cv, x + i * cell, x + i * cell + cell - 2, y + h - 1, P_BLACK, 256);
    }
#else
    (void)old;
    for (int i = 0; i < n; i++) gfx_fill(cv, x + i * cell, y, cell - 1, h, i < on ? c : C_QUIET, i < on ? 235 : 60);
#endif
}

static void air_list_draw(ui_t *u, canvas_t *full, const air_t *a)
{
    canvas_t in, *cv = &in;
    char b[64];
    if (!gfx_sub(full, LIST_T, LIST_B, &in)) return;
    const int l = BX0 + (HUD_BIG ? 6 : 4), r = BX1 - (HUD_BIG ? 6 : 4);   // between the corners
    const int bw = HUD_BIG ? 60 : 44, right = air_list_max(u) ? r - 6 : r;
    for (int k = 0; k < a->nets; k++) {
        const int y = LIST_T + k * LROW - u->air_scroll;
        if (y > LIST_B) break;
        if (y + LROW < LIST_T || !gfx_touches(cv, y, y + LROW)) continue;
        const int i = a->order[k];
        const air_net_t *n = &a->net[i];
        const uint32_t c = net_colour(a, n);
        const int press = ui_pressing(u) && u->t_hit == HIT_SCOPE && u->t_y0 >= y && u->t_y0 < y + LROW && u->t_y0 >= LIST_T;
#if RADAR_EPAPER
        (void)press;
        if (n->id == u->air_sel) {                     // paper: the picked one framed
            gfx_hline(cv, l, right - 1, y, P_BLACK, 256);
            gfx_hline(cv, l, right - 1, y + LROW - 2, P_BLACK, 256);
            gfx_vline(cv, l, y, y + LROW - 2, P_BLACK, 256);
            gfx_vline(cv, right - 1, y, y + LROW - 2, P_BLACK, 256);
        }
#else
        if (press || n->id == u->air_sel) gfx_fill(cv, l, y, right - l, LROW - 1, press ? C_PRIM : C_FOCUS, press ? 60 : 26);
#endif
        net_mark(cv, a, n, l + 2, y + 4, 3, LROW - 9);
        snprintf(b, sizeof b, "%d", (int)lroundf(shown(i)));
        font_text_clip(cv, &FONT_MEDIUM, l + 11, y + 2, net_name(n), n->id == u->air_sel ? C_FOCUS : c, 255, right - bw - 8 - (l + 11));
        font_text(cv, &FONT_MEDIUM, right - 4 - font_width(&FONT_MEDIUM, b), y + 2, b, faded(u, n) ? C_DIM : C_FOCUS, 255);
        int at = snprintf(b, sizeof b, "%sCH %d  %s", air_new(a, n, u->now) ? "NEW  " : "", n->ch, sec_name(n->sec));
        if (n->gen >= 6) at += snprintf(b + at, sizeof b - (size_t)at, "  WIFI %d", n->gen);
        if (n->devices > 0) snprintf(b + at, sizeof b - (size_t)at, HUD_BIG ? "  %d ON IT" : "  %d ON", n->devices);
        hud_text(cv, l + 11, y + LROW - (HUD_BIG ? 14 : 11), b, C_DIM, 240);
        level_bar(cv, right - 4 - bw, y + LROW - (HUD_BIG ? 12 : 10), bw, HUD_BIG ? 6 : 5, shown(i), c, faded(u, n));
        gfx_hline(cv, l + 2, right, y + LROW - 1, PAPER_OR(PA_DOTS, C_QUIET), PAPER_OR(256, 60));
    }
    const int most = air_list_max(u), vis = list_rows_h();
    if (most) {
        const int th = vis * vis / (a->nets * LROW), ty = LIST_T + (vis - th) * u->air_scroll / most;
        gfx_fill(cv, r - 2, LIST_T, 2, vis, PAPER_OR(PA_DOTS, C_QUIET), PAPER_OR(256, 60));
        gfx_fill(cv, r - 2, ty, 2, th, C_FOCUS, 200);
    }
}

/* --- the picked one --- */

/* its last minute round a dial, a petal a second, as long as it was loud. a second keeps its place, as on a clock: the
 * hand goes round over them, now under it, and each petal pales till the hand comes to it again. how loud it is now
 * in the middle */
static void dial(const ui_t *u, canvas_t *cv, const air_net_t *n, float cx, float cy, float r)
{
    if (!gfx_touches(cv, (int)(cy - r) - 4, (int)(cy + r) + 4)) return;
    char b[8];
    const int step = HUD_BIG ? 1 : 2;                  // the 2.8": a petal two seconds
    const float r0 = r * 0.47f, wide = 6.2832f / (float)AIR_HIST * (float)step;
    for (int i = 0; i < AIR_HIST; i += step) {
        const int v = step == 2 && n->hist[i + 1] > n->hist[i] ? n->hist[i + 1] : n->hist[i];
        if (v == AIR_NONE) continue;
        const float a = ((float)i + 0.5f * (float)step) * 6.2832f / (float)AIR_HIST, f = fmaxf(nearness((float)v), 0.05f);
        const float r1 = r0 + 1.5f + f * (r - r0 - 4.0f), a0 = a - wide * 0.40f, a1 = a + wide * 0.40f, c0 = cosf(a0), c1 = cosf(a1);
        const float lo = cy - fmaxf(c0, c1) * r1, hi = cy - fminf(c0, c1) * r1, in0 = cy - cosf(a) * r0;
        if (!gfx_touches(cv, (int)fminf(lo, in0) - 2, (int)fmaxf(hi, in0) + 2)) continue;
        const float q[8] = { cx + sinf(a0) * r0, cy - c0 * r0, cx + sinf(a0) * r1, cy - c0 * r1, cx + sinf(a1) * r1, cy - c1 * r1, cx + sinf(a1) * r0, cy - c1 * r0 };
        const int age = (n->head + AIR_HIST - 1 - i) % AIR_HIST;
#if RADAR_EPAPER
        gfx_poly(cv, q, 4, age < AIR_HIST / 3 ? P_BLACK : age < AIR_HIST * 2 / 3 ? PA_HALF : PA_PALE, 256);   // paper: paler by thirds
#else
        gfx_poly(cv, q, 4, near_colour(f), 255 - age * 185 / AIR_HIST);
#endif
    }
    gfx_ring(cv, cx, cy, r, 1.2f, C_PRIM, 210);
    gfx_ring(cv, cx, cy, r0 - 1.5f, 1.0f, C_QUIET, 200);
    for (int i = 0; i < 12; i++) {
        const float a = (float)i * 0.5236f, l = i % 3 ? 2.0f : 4.5f;
        gfx_line(cv, cx + sinf(a) * (r - l), cy - cosf(a) * (r - l), cx + sinf(a) * r, cy - cosf(a) * r, 1.0f, C_PRIM, 220);
    }
    const float a = ((float)n->head + (float)(u->now % 1000u) / 1000.0f) * 6.2832f / (float)AIR_HIST, sx = sinf(a), sy = -cosf(a), t = HUD_BIG ? 4.0f : 3.0f;
    gfx_line(cv, cx + sx * r0, cy + sy * r0, cx + sx * (r - 2.0f), cy + sy * (r - 2.0f), HUD_BIG ? 2.0f : 1.6f, C_FOCUS, 255);
    gfx_tri(cv, cx + sx * (r + 2.0f), cy + sy * (r + 2.0f), cx + sx * (r - 2.0f * t) - sy * t, cy + sy * (r - 2.0f * t) + sx * t,
            cx + sx * (r - 2.0f * t) + sy * t, cy + sy * (r - 2.0f * t) - sx * t, C_FOCUS, 255);
    snprintf(b, sizeof b, "%d", (int)lroundf(n->level));
    const font_t *f = HUD_BIG ? &FONT_LARGE : &FONT_MEDIUM;
    font_text(cv, f, (int)cx - font_width(f, b) / 2, (int)cy - (HUD_BIG ? 16 : 10), b, C_FOCUS, 255);
    micro_text(cv, (int)cx - micro_width("DBM", 1) / 2, (int)cy + (HUD_BIG ? 13 : 6), "DBM", C_DIM, 240, 1);
}

// metres, feet for who has the radar in miles
static void far_text(const ui_t *u, char *b, int sz, float level)
{
    const int ft = u->cfg.dist_unit == DIST_MI;
    const float m = air_metres(level) * (ft ? 3.281f : 1.0f);
    snprintf(b, (size_t)sz, ft ? "~%d FT" : "~%d M", m < 10.0f ? (int)lroundf(fmaxf(m, 1.0f)) : (int)lroundf(m / 5.0f) * 5);
}

// one of FIND's columns: its side, its roof, its front in a level meter's steps. the older the darker
static void find_col(canvas_t *cv, const col_t *c)
{
    const int y1 = c->y - c->h, x1 = c->x1 > c->x0 ? c->x1 : c->x0 + 1;
    if (!gfx_touches(cv, y1 - c->dy - 1, c->y + 1)) return;
    const int old = 256 - c->age * 5 / 2;
    const uint32_t top = near_colour((float)c->h / (float)c->full);
    const uint32_t side = gfx_mix(C_BG0, top, (uint32_t)(old * 85 / 256)), roof = gfx_mix(C_BG0, top, (uint32_t)(old * 235 / 256));
    const int from = c->dx > 0 ? x1 : c->x0 + c->dx, to = c->dx > 0 ? x1 + c->dx : c->x0;
    for (int x = from; x < to; x++) {
        const int up = c->dy * (c->dx > 0 ? x - x1 + 1 : c->x0 - x) / abs(c->dx);
        gfx_vline(cv, x, y1 - up, c->y - up, side, 256);
    }
    for (int j = 1; j <= c->dy; j++) gfx_hline(cv, c->x0 + c->dx * j / c->dy, x1 - 1 + c->dx * j / c->dy, y1 - j, roof, 256);
    const int cut[4] = { 0, c->h < c->full / 2 ? c->h : c->full / 2, c->h < c->full * 3 / 4 ? c->h : c->full * 3 / 4, c->h };
    for (int k = 0; k < 3; k++) {
        if (cut[k + 1] <= cut[k]) continue;
        const uint32_t col = k == 0 ? C_PRIM : k == 1 ? C_LOW : C_FOCUS;
        gfx_fill(cv, c->x0, c->y - cut[k + 1], x1 - c->x0, cut[k + 1] - cut[k], gfx_mix(C_BG0, col, (uint32_t)(old * (c->age ? 150 : 250) / 256)), 256);
    }
    const float seg = (float)c->full / 24.0f;
    for (float q = seg; seg >= 3.0f && q < (float)c->h; q += seg) gfx_hline(cv, c->x0, x1 - 1, c->y - (int)lroundf(q), C_BG0, 170);
}

/* FIND: to walk with. the minute's spiral, how loud now, big, and whether it gets warmer */
static void find_draw(const ui_t *u, canvas_t *cv, const air_net_t *n)
{
    char b[32];
    const float k = dk(), tr = air_trend(n), f = nearness(n->level), s = sp_s(SP_R), px = SP_X, py = sp_y(s);
    const int x0 = BX0 + (int)(8 * k), x1 = BX1 - (int)(8 * k), way = tr > TREND_DB ? 1 : tr < -TREND_DB ? -1 : 0;
    for (int i = 1; i < AIR_HIST; i++) {               // the way they go, on the floor
        const int ya = W->sp[i - 1][1], yb = W->sp[i][1];
        if (gfx_touches(cv, (ya < yb ? ya : yb) - 2, (ya > yb ? ya : yb) + 2))
            gfx_line(cv, (float)W->sp[i - 1][0], (float)ya, (float)W->sp[i][0], (float)yb, 1.2f, C_PRIM, 150);
    }
    for (int i = 0; i <= W->cols; i++) {
        if (i == W->star) {                            // the network itself
            const float r = (9.0f + 30.0f * f) * k, y = py - SP_STAR * SP_H * s;
            if (gfx_touches(cv, (int)(y - r) - 1, (int)(y + r) + 1)) {
                gfx_glow(cv, px, y, r, near_colour(f), 230);
                gfx_glow(cv, px, y, r * 0.45f, C_FOCUS, 255);
                gfx_disc(cv, px, y, (1.5f + 2.5f * f) * k, RGB(255, 255, 255), 255);
            }
        }
        if (i < W->cols) find_col(cv, &W->col[i]);
    }
    {   // its name over it
        const int most = HUD_BIG ? 110 : 80, full = font_width(&FONT_SMALL, net_name(n)), w = full < most ? full : most;
        const int h = HUD_BIG ? 12 : 10, y = (int)(py - SP_STAR * SP_H * s - 23.0f * k) - h;
        const int x = (int)px - w / 2 + w > BX1 - 8 ? BX1 - 8 - w : (int)px - w / 2;
        if (gfx_touches(cv, y - 2, y + 14)) {
            gfx_fill(cv, x - 3, y, w + 6, h, C_BG0, 150);
            font_text_clip(cv, &FONT_SMALL, x, y, net_name(n), C_FOCUS, 255, w + 1);
        }
    }
    const int y1 = (int)(9 * k), ty = y1 + (int)(3 * k), yn = (int)SP_F + (HUD_BIG ? 9 : 7);
    if (gfx_touches(cv, y1 - 4, y1 + (int)(46 * k))) {
        snprintf(b, sizeof b, "%d", (int)lroundf(n->level));
        const int nw = font_text(cv, &FONT_HUGE, x0 - 2, y1, b, C_FOCUS, 255);
        hud_text(cv, x0 + nw + 2, y1 + (HUD_BIG ? 27 : 28), "DBM", C_DIM, 240);
        const uint32_t c = way > 0 ? C_LOW : way < 0 ? C_PRIM : C_DIM;   // warm is amber, cold is blue
        const char *w = way > 0 ? "WARMER" : way < 0 ? "COLDER" : "STEADY";
        const int tx = x1 - font_width(&FONT_MEDIUM, w);
        font_text(cv, &FONT_MEDIUM, tx, ty, w, c, 255);
        const float ax = (float)tx - 13.0f * k, ay = (float)ty + 7.0f, r = 6.0f * k;
        if (way > 0) gfx_tri(cv, ax - r, ay + r * 0.7f, ax + r, ay + r * 0.7f, ax, ay - r * 0.9f, c, 255);
        else if (way < 0) gfx_tri(cv, ax - r, ay - r * 0.7f, ax + r, ay - r * 0.7f, ax, ay + r * 0.9f, c, 255);
        else gfx_fill(cv, (int)(ax - r), (int)ay - 1, (int)(2 * r), 3, c, 240);
        far_text(u, b, sizeof b, u->air_find ? n->level : n->slow);
        font_text(cv, &FONT_MEDIUM, x1 - font_width(&FONT_MEDIUM, b), ty + (int)(14 * k), b, C_FOCUS, 255);
    }
    if (gfx_touches(cv, yn - 3, yn + 10)) {
        hud_text(cv, W->sp[0][0] - hud_width("NOW") / 2, yn, "NOW", C_FOCUS, 245);
        hud_text(cv, x0 + (HUD_BIG ? 6 : 4), yn, "THE LAST MINUTE", C_QUIET, 235);
    }
}

/* --- the panel --- */

#define PL_Y0 DOME_LIST_Y0
#define PL_H  DOME_LIST_H
#define PL_N  ((BTN_Y - 4 - PL_Y0) / PL_H)
#define PL_HY (PL_Y0 - (PANEL_WIDE ? 13 : 10))
/* the panel's big line and the two small ones under it: on the 2.8" it runs under the way home's button, so below that */
#define BIG_Y (PANEL_WIDE ? 19 : 26)
#define SUB_Y (PANEL_WIDE ? 36 : 38)
#define SUB2_Y (PANEL_WIDE ? 49 : 46)

static void line(canvas_t *cv, int y, const char *s, uint32_t c)
{
    if (!gfx_touches(cv, y - 2, y + 12)) return;
    if (PANEL_WIDE) font_text_clip(cv, &FONT_SMALL, TX, y, s, c, 240, TX2 - TX);
    else micro_text(cv, TX, y + 2, s, c, 235, 1);
}

// the panel's list: WAVES the loudest, with a channel asked about those on it; BUSY who takes the air. its length
static int panel_list(const ui_t *u, const air_t *a, int *out)
{
    int n = 0;
    for (int k = 0; k < a->nets && n < PL_N; k++) {
        const int i = u->air_page == AIRP_BUSY && k < W->talks ? W->talk[k] : a->order[k];
        if (i >= a->nets) continue;
        if (u->air_page == AIRP_WAVES && u->air_ch && !air_reaches(&a->net[i], u->air_ch)) continue;
        if (u->air_page == AIRP_BUSY && a->net[i].share < 0.005f) continue;
        out[n++] = i;
    }
    return n;
}

static void totals(canvas_t *cv, const air_t *a)
{
    int open = 0, old = 0, hidden = 0, six = 0, dev = 0, say = 0;
    char b[24];
    for (int i = 0; i < a->nets; i++) {
        const air_net_t *n = &a->net[i];
        open += n->sec == AIR_OPEN;
        old += n->sec == AIR_WEP || n->sec == AIR_WPA;
        hidden += !n->ssid[0];
        six += n->gen >= 6;
        if (n->devices >= 0) { dev += n->devices; say++; }
    }
    const struct { const char *key; int v; uint32_t c; } R[] = {
        { "OPEN", open, open ? C_LOW : C_DIM }, { "OLD LOCK", old, old ? C_LOW : C_DIM }, { "HIDDEN", hidden, C_PRIM },
        { "WIFI 6, 7", six, C_PRIM }, { "DEVICES", dev, C_PRIM },
    };
    int y = PL_Y0;
    for (int k = 0; k < 5; k++, y += PL_H) {
        if (!gfx_touches(cv, y - 1, y + PL_H)) continue;
        if (k == 4 && !say) break;                     // no router here says
        line(cv, y + (PANEL_WIDE ? 4 : 1), R[k].key, C_DIM);
        snprintf(b, sizeof b, "%d", R[k].v);
        const font_t *f = PANEL_WIDE ? &FONT_MEDIUM : &FONT_SMALL;
        font_text(cv, f, TX2 - font_width(f, b), y + 1, b, R[k].c, 255);
    }
    if (!say) return;
    snprintf(b, sizeof b, "%d OF %d SAY", say, a->nets);
    line(cv, y + 1, b, C_QUIET);
}

static void overview(ui_t *u, canvas_t *cv, const air_t *a)
{
    static const char *const P[AIR_PAGES] = { "BUSY", "WAVES", "LIST" };
    char b[48];
    const int wide = PANEL_WIDE, best = air_quietest(a);
    const air_net_t *mine = air_mine(a);
    snprintf(b, sizeof b, !wide ? "%d" : a->nets == 1 ? "%d NET" : "%d NETS", a->nets);
    panel_title(u, cv, "WIFI", a->nets ? b : NULL);
    if (u->air_page == AIRP_WAVES && u->air_ch) {      // a channel a finger asked about
        snprintf(b, sizeof b, "CHANNEL %d", u->air_ch);
        if (gfx_touches(cv, BIG_Y - 2, BIG_Y + 16)) font_text_clip(cv, &FONT_MEDIUM, TX, BIG_Y, b, C_FOCUS, 255, TX2 - TX);
        snprintf(b, sizeof b, "BUSY %d%% OF THE TIME", (int)lroundf(a->busy[u->air_ch] * 100.0f));
        if (!wide) snprintf(b, sizeof b, "BUSY %d%%", (int)lroundf(a->busy[u->air_ch] * 100.0f));
        line(cv, SUB_Y, b, C_DIM);
        const int on = air_on_channel(a, u->air_ch);
        if (on == 1) snprintf(b, sizeof b, wide ? "1 NETWORK REACHES IT" : "1 REACHES IT");
        else snprintf(b, sizeof b, wide ? "%d NETWORKS REACH IT" : "%d REACH IT", on);
        line(cv, SUB2_Y, b, C_DIM);
    } else {
        if (!best) snprintf(b, sizeof b, "%s", RADAR_AIR_LISTEN ? "LISTENING" : "CANNOT LISTEN");
        else snprintf(b, sizeof b, wide ? "QUIETEST: CH %d" : "BEST CH %d", best);
        if (gfx_touches(cv, BIG_Y - 2, BIG_Y + 16)) font_text_clip(cv, &FONT_MEDIUM, TX, BIG_Y, b, C_FOCUS, 255, TX2 - TX);
        if (!best && !RADAR_AIR_LISTEN) snprintf(b, sizeof b, wide ? "ITS WIFI CHIP WILL NOT" : "NOT ON A P4");   // config.h
        else if (!best) snprintf(b, sizeof b, wide ? "13 CHANNELS, ONE BY ONE" : "13 CHANNELS");
        else if (!mine) snprintf(b, sizeof b, "OF 1, 6 AND 11");
        else if (mine->ch == best) snprintf(b, sizeof b, wide ? "YOURS IS ON IT" : "YOU ARE ON IT");
        else snprintf(b, sizeof b, wide ? "YOURS IS ON %d" : "YOURS: %d", mine->ch);
        line(cv, SUB_Y, b, best && mine ? C_HOME : C_DIM);
        if (best && mine) {
            snprintf(b, sizeof b, wide ? "%d%% BUSY THERE, %d%% ON %d" : "%d%%, %d%% ON %d", (int)lroundf(a->busy[mine->ch] * 100.0f),
                     (int)lroundf(a->busy[best] * 100.0f), best);
            if (mine->ch == best) snprintf(b, sizeof b, "%d%% BUSY", (int)lroundf(a->busy[best] * 100.0f));
            line(cv, SUB2_Y, b, C_DIM);
        }
    }
    if (gfx_touches(cv, PL_HY - 3, PL_HY + 10)) {
        const char *l = u->air_page == AIRP_BUSY ? (wide ? "WHO TALKS" : "TALKS") : u->air_page == AIRP_LIST ? "IN ALL" : wide ? "LOUDEST" : "LOUD";
        const char *r = u->air_page == AIRP_BUSY ? "HEARD" : u->air_page == AIRP_LIST ? "" : "DBM";
        hud_text(cv, TX, PL_HY, l, C_QUIET, 230);
        hud_text(cv, TX2 - hud_width(r), PL_HY, r, C_QUIET, 230);
        gfx_hline(cv, TX, TX2, PL_HY + (HUD_BIG ? 9 : 7), C_QUIET, 110);
    }
    if (u->air_page == AIRP_LIST) {
        totals(cv, a);
    } else {
        int row[AIR_NETS];
        const int n = panel_list(u, a, row);
        for (int k = 0; k < n; k++) {
            const int y = PL_Y0 + k * PL_H;
            if (!gfx_touches(cv, y - 1, y + PL_H - 2)) continue;
            const air_net_t *t = &a->net[row[k]];
            const uint32_t c = net_colour(a, t);
            if (ui_pressing(u) && u->t_hit == HIT_ROW + k) gfx_fill(cv, TX - 2, y - 1, TX2 - TX + 4, PL_H - 1, C_PRIM, 60);
            if (u->air_page == AIRP_BUSY) snprintf(b, sizeof b, "%d%%", (int)lroundf(t->share * 100.0f));
            else snprintf(b, sizeof b, "%d", (int)lroundf(t->slow));
            net_mark(cv, a, t, TX, y + 1, 2, PL_H - 5);
            const int rw = wide ? font_width(&FONT_SMALL, b) : micro_width(b, 1);
            font_text_clip(cv, wide ? &FONT_MEDIUM : &FONT_SMALL, TX + 6, y + (wide ? 2 : 1), net_name(t), c, 250, TX2 - rw - 5 - (TX + 6));
            if (wide) font_text(cv, &FONT_SMALL, TX2 - rw, y + 5, b, C_DIM, 240);
            else micro_text(cv, TX2 - rw, y + 3, b, C_DIM, 235, 1);
        }
    }
    if (RADAR_EPAPER || !gfx_touches(cv, BTN_Y - 1, BTN_Y + BTN_H + 1)) return;   // paper: the keys' strip says them
    for (int i = 0; i < AIR_PAGES; i++)
        button(cv, TX - 3 + i * (BTN_W + 3), BTN_Y, BTN_W, BTN_H, P[i], ui_pressing(u) && u->t_hit == HIT_BTN + i ? 2 : u->air_page == i ? 1 : 0);
}

static void card(ui_t *u, canvas_t *cv, const air_t *a, const air_net_t *n)
{
    static const char *const P[3] = { "FIND", "NEXT", "X" };
    char b[32];
    const int wide = PANEL_WIDE, mine = n == air_mine(a), r = !wide ? 37 : GFX_H < 320 ? 45 : 62, cy = (wide ? 54 : 51) + r;
    panel_title(u, cv, wide ? "WIFI" : "NETWORK", wide ? "NETWORK" : NULL);
    if (gfx_touches(cv, BIG_Y - 2, SUB_Y + 12)) {
        font_text_clip(cv, &FONT_MEDIUM, TX, BIG_Y, net_name(n), mine ? C_HOME : C_FOCUS, 255, TX2 - TX);
        const char *lock = n->sec == AIR_OPEN ? "OPEN, NO LOCK" : sec_name(n->sec);
        if (wide) snprintf(b, sizeof b, "%s%s, WIFI %d", mine ? "YOURS, " : "", lock, n->gen);
        else if (mine || n->sec == AIR_OPEN) snprintf(b, sizeof b, "%s%s", mine ? "YOURS, " : "", mine ? sec_name(n->sec) : lock);
        else snprintf(b, sizeof b, "%s WIFI %d", lock, n->gen);
        line(cv, SUB_Y, b, n->sec <= AIR_WPA ? C_LOW : C_DIM);
    }
    dial(u, cv, n, (float)(TX + TX2) * 0.5f, (float)cy, (float)r);
    int y = cy + r + (wide ? 8 : 6);
    snprintf(b, sizeof b, n->side ? "%d, 40 MHZ" : "%d", n->ch);
    y = panel_row(cv, y, "CH", b, C_PRIM);
    far_text(u, b, sizeof b, u->air_find ? n->level : n->slow);
    y = panel_row(cv, y, "FAR", b, C_PRIM);
    if (n->devices >= 0) {
        snprintf(b, sizeof b, n->devices == 1 ? "%d DEVICE" : "%d DEVICES", n->devices);
        y = panel_row(cv, y, "HAS", b, C_PRIM);
    }
    if (n->load > 0) {                                 // its own word for how busy its channel is
        snprintf(b, sizeof b, "%d%% BUSY", (int)lroundf((float)n->load / 2.55f));
        panel_row(cv, y, "AIR", b, C_PRIM);
    }
    if (RADAR_EPAPER || !gfx_touches(cv, BTN_Y - 1, BTN_Y + BTN_H + 1)) return;
    for (int i = 0; i < 3; i++)
        button(cv, TX - 3 + i * (BTN_W + 3), BTN_Y, BTN_W, BTN_H, P[i], ui_pressing(u) && u->t_hit == HIT_BTN + i ? 2 : !i && u->air_find ? 1 : 0);
}

void air_page_draw(ui_t *u, canvas_t *cv)
{
    if (!W || !u->air) {                               // its memory was not to be had just now: asked again each frame
        panel_title(u, cv, "WIFI", NULL);             // the site's twin has no radio: what the board hears stays there
        line(cv, SUB_Y, RADAR_WEB ? "ON THE BOARD ONLY" : "WAITING FOR MEMORY", C_DIM);
        return;
    }
    const air_t *a = u->air;
    const air_net_t *sel = air_find(a, u->air_sel);
    if (sel && u->air_find) {
        find_draw(u, cv, sel);
    } else {
        const int ty = HUD_BIG ? 11 : 10;
        if (gfx_touches(cv, ty - 2, ty + 12)) {
            static const char *const T[AIR_PAGES] = { "HOW BUSY, PERCENT", "2.4 GHZ, HOW LOUD", "ALL NETWORKS" };
            hud_text(cv, BX0 + 10, ty, T[u->air_page], C_QUIET, 235);
            if (u->air_page == AIRP_BUSY) {            // solid and pale, what they are
                const char *p = HUD_BIG ? "ROUTERS SAY" : "ROUTERS", *s = "HEARD";
                int x = BX1 - (HUD_BIG ? 14 : 10) - hud_width(p);
                hud_text(cv, x, ty, p, C_DIM, 235);
                gfx_fill(cv, x -= HUD_BIG ? 10 : 8, ty + (HUD_BIG ? 2 : 0), HUD_BIG ? 7 : 5, HUD_BIG ? 7 : 5, PAPER_OR(PA_HALF, gfx_mix(C_BG0, C_PRIM, 95)), 256);
                x -= hud_width(s) + (HUD_BIG ? 8 : 5);
                hud_text(cv, x, ty, s, C_DIM, 235);
                gfx_fill(cv, x - (HUD_BIG ? 10 : 8), ty + (HUD_BIG ? 2 : 0), HUD_BIG ? 7 : 5, HUD_BIG ? 7 : 5, PAPER_OR(P_BLACK, gfx_mix(C_BG0, C_PRIM, 200)), 256);
            }
        }
        if (u->air_page == AIRP_WAVES) waves_draw(u, cv, a);
        else if (u->air_page == AIRP_BUSY) city_draw(u, cv, a);
        else air_list_draw(u, cv, a);
    }
#if RADAR_EPAPER
    for (int i = 0; i < 4; i++) {                      // paper: the corners in lines, no glow
        const float x = i & 1 ? (float)PX - 6.0f : 3.0f, y = i & 2 ? (float)GFX_H - 4.0f : 3.0f, sx = i & 1 ? -1.0f : 1.0f, sy = i & 2 ? -1.0f : 1.0f;
        gfx_line(cv, x, y + sy * 20, x, y + sy * 6, 1.5f, P_BLACK, 255);
        gfx_line(cv, x, y + sy * 6, x + sx * 6, y, 1.5f, P_BLACK, 255);
        gfx_line(cv, x + sx * 6, y, x + sx * 20, y, 1.5f, P_BLACK, 255);
    }
#else
    for (int i = 0; i < 4; i++) bracket(cv, i & 1 ? (float)PX - 6.0f : 3.0f, i & 2 ? (float)GFX_H - 4.0f : 3.0f, i & 1 ? -1.0f : 1.0f, i & 2 ? -1.0f : 1.0f);
#endif
    if (sel) card(u, cv, a, sel);
    else overview(u, cv, a);
#if RADAR_EPAPER
    paper_marks(cv);
#endif
}

/* --- taps --- */

int air_page_hit(const ui_t *u, int x, int y)
{
    if (!W || !u->air) return HIT_NONE;
    if (x < PX) return HIT_SCOPE;
    if (y >= BTN_Y - 2) return btn_hit(x, 0);
    if (u->air_sel || u->air_page == AIRP_LIST || y < PL_Y0) return HIT_PANEL;
    int row[AIR_NETS];
    const int k = (y - PL_Y0) / PL_H;
    return k < panel_list(u, u->air, row) ? HIT_ROW + k : HIT_PANEL;
}

static void pick(ui_t *u, int i)
{
    u->air_sel = u->air->net[i].id;
    u->air_ch = 0;
}

/* WAVES: a name is its network; else the front one of the waves under the finger; the numbers under them, a channel */
static void waves_tap(ui_t *u, int x, int y)
{
    const air_t *a = u->air;
    int best = -1;
    if (y >= (int)RG_F - 2) {
        const int c = (int)clampf(roundf(((float)x - RG_X) / RG_P + 7.0f), 1, AIR_CH);
        u->air_ch = (uint8_t)(u->air_ch == c ? 0 : c);
        u->air_sel = 0;
        return;
    }
    for (int k = 0; k < W->labels; k++)
        if (x >= W->label[k].x - 4 && x <= W->label[k].x + W->label[k].w + 4 && y >= W->label[k].y - 3 && y <= W->label[k].y + 13) best = W->label[k].net;
    for (int k = W->waves - 1; k >= 0 && best < 0; k--) {
        const wave_t *w = &W->w[k];
        const float s = rg_s(w->z), top = rg_top(w) - 6.0f, d = (float)y - top;   // a little over it counts
        if (d < 0 || (float)y > rg_floor(s)) continue;
        if (fabsf((float)x - rg_x(w->mid, s)) <= rg_half(w, d / rg_db(s)) * RG_P * s) best = w->net;
    }
    const uint16_t was = u->air_sel;
    u->air_sel = u->air_ch = 0;
    if (best >= 0 && best < a->nets && a->net[best].id != was) pick(u, best);   // the picked one again, or none: let go
}

void air_page_act(ui_t *u, int hit, int x, int y)
{
    if (!W || !u->air) return;
    const air_t *a = u->air;
    if (hit == HIT_SCOPE) {
        if (u->air_find) u->air_find = 0;              // back to the page it was opened from
        else if (u->air_page == AIRP_WAVES) waves_tap(u, x, y);
        else if (u->air_page == AIRP_LIST && y >= LIST_T && y < LIST_B) {
            const int k = (y - LIST_T + u->air_scroll) / LROW;
            if (k < a->nets) {
                const int same = a->net[a->order[k]].id == u->air_sel;
                pick(u, a->order[k]);
                if (same) u->air_sel = 0;
            }
        } else u->air_sel = 0;
        return;
    }
    if (hit >= HIT_ROW && hit < HIT_ROW + AIR_NETS) {
        int row[AIR_NETS];
        const int n = panel_list(u, a, row);
        if (hit - HIT_ROW < n) pick(u, row[hit - HIT_ROW]);
        return;
    }
    if (hit < HIT_BTN || hit > HIT_BTN + 2) return;
    const int b = hit - HIT_BTN;
    if (!u->air_sel) {
        u->air_page = (uint8_t)b;
        u->air_ch = 0;
    } else if (b == 0) {
        u->air_find = !u->air_find;
    } else if (b == 1) {                               // NEXT: the next one down the list, round again
        int at = -1;
        for (int k = 0; k < a->nets; k++) if (a->net[a->order[k]].id == u->air_sel) at = k;
        if (a->nets) u->air_sel = a->net[a->order[(at + 1) % a->nets]].id;
    } else {
        u->air_sel = 0;
        u->air_find = 0;
    }
}

#if RADAR_EPAPER
/* paper (ui.c ui_key): the dial turns the pages, a press picks the loudest; on its card the dial goes up and down
 * the list, EXIT lets it go. no FIND: a picture every 5 s could not follow a step. 0: not its key */
static const char *const AIR_PAGE_NAME[AIR_PAGES] = { "BUSY", "WAVES", "LIST" };

int air_key(ui_t *u, int key)
{
    if (!W || !u->air) return 0;
    const air_t *a = u->air;
    if (u->air_sel) {
        if (key == KEY_BACK) {
            u->air_sel = 0;
            u->air_find = 0;
            return 1;
        }
        if ((key != KEY_UP && key != KEY_DOWN) || !a->nets) return 0;
        int at = 0;
        for (int k = 0; k < a->nets; k++) if (a->net[a->order[k]].id == u->air_sel) at = k;
        pick(u, a->order[(at + (key == KEY_UP ? a->nets - 1 : 1)) % a->nets]);
        return 1;
    }
    if (key == KEY_UP || key == KEY_DOWN) {
        u->air_page = (uint8_t)((u->air_page + (key == KEY_UP ? AIR_PAGES - 1 : 1)) % AIR_PAGES);
        u->air_ch = 0;
        return 1;
    }
    if (key == KEY_OK && a->nets) {
        pick(u, a->order[0]);
        return 1;
    }
    return 0;
}

// what the dial says on the keys' strip (ui_paper.c), NULL: nothing
const char *air_key_word(const ui_t *u, int key)
{
    if (!W || !u->air) return NULL;
    if (u->air_sel) return key == KEY_UP ? "BEFORE" : key == KEY_DOWN ? "NEXT" : NULL;
    if (key == KEY_UP) return AIR_PAGE_NAME[(u->air_page + AIR_PAGES - 1) % AIR_PAGES];
    if (key == KEY_DOWN) return AIR_PAGE_NAME[(u->air_page + 1) % AIR_PAGES];
    return key == KEY_OK && u->air->nets ? "PICK" : NULL;
}
#endif

#endif
