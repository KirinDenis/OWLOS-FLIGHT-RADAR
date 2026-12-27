/* the big face's desk (0.19): the S3 boards with an RGB panel of 800x480 and more (config.h RADAR_BIG). the site's map
 * page at home: the map of home under the whole glass in the day's light, the owl at home in the middle, the four apps
 * that say most as the site's windows round it, each showing what it has, the other two as chips under the owl, the
 * board's own words and the clock along the top. drawn in the glass's own pixels (canvas_t.glass), laid out in the
 * 800ths of the 7"'s width and half as big again on the 7B's 600 rows: uu() below is the mock's (radar-big-mock,
 * desk.js), and so are the numbers in it.
 * ui_desk.c keeps what every desk shares: what each server is doing, the dashes along the lines, the owl's eyes, the
 * apps opening. this file only lays it out and draws it. on the boards with the moving layer (RADAR_OVERLAY) the
 * background is drawn on the other core from a copy of ui_t while the next frame is worked out, so what it draws is in
 * ui_t (bigdesk_t), worked out once a frame by bigdesk_frame; the moving layer has the planes on the map, the radar
 * window's planes, the dashes and the eyes, and the panel adds the radar window's sweep itself */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_int.h"
#include "font.h"
#include "sun.h"
#include "astro.h"
#include "stars.h"
#include "ui_big.h"

#if RADAR_BIG

/* the site's day (site/map/js/map.js: its land, its sea, its roads and the day's edge), as a screen shows it */
#define DAY_LAND   RGB(44, 133, 54)
#define DAY_WATER  RGB(60, 154, 219)
#define DAY_SHORE  RGB(150, 215, 245)
#define DAY_MAJOR  RGB(166, 96, 72)
#define DAY_MINOR  RGB(192, 184, 173)
#define DAY_LETTER RGB(22, 40, 26)
#define DAY_BORDER RGB(120, 84, 60)
#define DAY_EDGE   RGB(23, 50, 79)
#define DAY_DOME   RGB(38, 104, 160)
#define DUSK       RGB(255, 146, 64)                    /* the low sun's warmth */
#define BLUE_HOUR  RGB(34, 58, 104)                     /* the land at dusk, before the night has it */
#define SUN_C      RGB(255, 214, 110)
#define RAIN_C     RGB(77, 166, 255)                    /* the WEATHER page's rain and low sun (ui_weather.c) */
#define DAWN_C     RGB(255, 150, 72)
#define WHITE      RGB(255, 255, 255)

/* the windows by day (2026-12-25): over a light ground, the picture taken by day or the live map in the day's light, a
 * window is frosted glass, as paper: light, lit from the top left, a soft shadow under it, its words dark; over the
 * picture as much of it through as by night (DAY_OP). its rounds the day's sky (DAY_SKY), their lines dark. by night as
 * ever. TH is global, and the other core draws with it meanwhile: the day's colours are handed down, never swapped in */
static const theme_t DAY_GLASS = { "DAY", RGB(206, 213, 222), RGB(206, 213, 222), RGB(250, 251, 253), RGB(236, 240, 245), WHITE,
                                   RGB(150, 160, 172), RGB(70, 82, 96), 0, 0, 0, 0 };
#define DAY_NAME  RGB(70, 82, 96)                        /* a window's name by day */
#define DAY_VALUE RGB(18, 26, 36)                        /* its numbers, and a state that is well */
#define DAY_LABEL RGB(96, 108, 122)                      /* the names over them, and where its data comes from */
#define DAY_KEY   RGB(40, 52, 66)                        /* a key's word */
#define DAY_OP    158u                                   /* the frost's paint over the picture, of 256: 0.618, as the night's */
/* the rounds by day: the day's sky, light glass over the frost, not dark set in it. RADAR's planes and SKY's sun in it,
 * WEATHER's clouds white on it, SHIPS' sea. light, but under the white: the radar's beam adds its light on it */
#define DAY_SKY   RGB(150, 195, 235)
#define DAY_LENS  210
typedef struct {
    int      day;                                      /* the windows frosted: DAY_GLASS */
    uint32_t name, value, label;                       /* their words' colours */
    uint32_t line, quiet, dim, focus;                  /* the rounds': rims and ticks, rings, small words, what they show */
} inks_t;

/* --- where everything is (the mock's layout()) --- */
enum { W_RADAR, W_WEATHER, W_SKY, W_SHIPS, WINS };
static const uint8_t WIN_APP[WINS] = { DESK_A_RADAR, DESK_A_WEATHER, DESK_A_SKY, DESK_A_SHIPS };
static const char *const WIN_NAME[WINS] = { "RADAR", "WEATHER", "SKY", "SHIPS" };
static const uint8_t CHIP_APP[2] = { DESK_A_MAP, DESK_A_SCAN };
static const char *const CHIP_NAME[2] = { "MAP", "WIFI SCAN" };
#define WIN_R uu(18)                                     /* a window's corners: the keys' radius (7) by the golden section twice */
#define KEY_R uu(7)                                      /* a button's: the tube's keys' (tube_side.c face) */
#define LAMP_C mixc(C_DIM, C_FOCUS, 0.45f)               /* the night's roads: the streets' white lamps (amber is the low planes') */
#define VIG_N  ((BW * BW + BH * BH) / 256 + 2)
#define ARC_N  24                                        /* the pieces of an arc from the owl to a window */

static struct {
    int     ready;
    box_t   win[WINS], chip[2], credit, look[BIGLS], gear, owlbox;
    box_t   card, sw[UI_THEMES], pkey;                 /* the owl's card, its colours, its key for the windows */
    int     ox, oy, orr;                               /* the owl, up in the top line's middle */
    int     hx, hy;                                    /* home on the glass: the map's middle, the owl's old place */
    float   ap[WINS][ARC_N + 1][2], al[WINS][ARC_N + 1];   /* each window's arc from the owl's ring: its points, the way to each */
    int     dx[WINS], dy[WINS], sr, dr;                /* each window's dial: the radar's scope sr, the others dr */
    uint8_t vig[VIG_N];                                /* how far to the glass's edge, by the distance from home squared / 256 */
} G;

/* the line from the owl to a window: an arc, as a route on a map, bowed up and away from the middle; from the owl's
 * ring to the window's side towards it, halfway down. a curve through three points, the owl's middle, the pull and the
 * window's side, cut where it leaves the ring and laid as ARC_N pieces, each with the way along to it */
#define ARC_BOW 0.2f                                     /* the pull out from the middle of the way, of its length */
static void arc_lay(int k)
{
    const box_t *w = &G.win[k];
    const float ox = (float)G.ox, oy = (float)G.oy;
    const float ex = (float)(w->x < G.ox ? w->x + w->w : w->x), ey = (float)w->y + (float)w->h / 2.0f;
    const float dx = ex - ox, dy = ey - oy, l = sqrtf(dx * dx + dy * dy);
    float nx = dy / l, ny = -dx / l;                   // across the way: the side that is up
    if (ny > 0.0f) {
        nx = -nx;
        ny = -ny;
    }
    const float px = (ox + ex) * 0.5f + nx * l * ARC_BOW, py = (oy + ey) * 0.5f + ny * l * ARC_BOW;
    const float r0 = (float)(G.orr + uu(16));
    float t0 = 0.0f;
    for (int i = 0; i <= 256; i++) {                   // where it leaves the owl's ring
        const float t = (float)i / 256.0f, s = 1.0f - t;
        const float x = s * s * ox + 2.0f * s * t * px + t * t * ex, y = s * s * oy + 2.0f * s * t * py + t * t * ey;
        if ((x - ox) * (x - ox) + (y - oy) * (y - oy) >= r0 * r0) {
            t0 = t;
            break;
        }
    }
    float run = 0.0f;
    for (int i = 0; i <= ARC_N; i++) {
        const float t = t0 + (1.0f - t0) * (float)i / (float)ARC_N, s = 1.0f - t;
        G.ap[k][i][0] = s * s * ox + 2.0f * s * t * px + t * t * ex;
        G.ap[k][i][1] = s * s * oy + 2.0f * s * t * py + t * t * ey;
        if (i > 0) {
            const float sx = G.ap[k][i][0] - G.ap[k][i - 1][0], sy = G.ap[k][i][1] - G.ap[k][i - 1][1];
            run += sqrtf(sx * sx + sy * sy);
        }
        G.al[k][i] = run;
    }
}

static void lay(void)
{
    if (G.ready) return;
    const int ww = uu(224), wh = uu(206), top = uu(44), low = uu(258);
    G.win[W_RADAR] = (box_t){ uu(8), top, ww, wh };
    G.win[W_WEATHER] = (box_t){ BW - uu(8) - ww, top, ww, wh };
    G.win[W_SKY] = (box_t){ uu(8), low, ww, wh };
    G.win[W_SHIPS] = (box_t){ BW - uu(8) - ww, low, ww, wh };
    G.hx = BW / 2;                                     // home: the middle of what the top line and the keys leave
    G.hy = (uu(40) + BH - uu(46)) / 2;
    G.orr = uu(34);                                    // the owl up in the top line, clear of the picture's middle:
    G.ox = BW / 2;                                     // its outer ring as high as the gear's top
    G.oy = uu(6) + G.orr + uu(16);
    G.owlbox = (box_t){ G.ox - G.orr - uu(20), G.oy - G.orr - uu(20), 2 * G.orr + uu(40), 2 * G.orr + uu(64) };
    // the owl's card under it, between the windows: as wide as the golden section of its height; at its foot the
    // colours (the 7"'s three) and the windows' key
    G.card = (box_t){ BW / 2 - uu(160), G.owlbox.y + G.owlbox.h + uu(10), uu(320), uu(198) };
    for (int t = 0; t < UI_THEMES; t++) {
        G.sw[t] = (box_t){ G.card.x + uu(16) + t * uu(32), G.card.y + G.card.h - uu(44), uu(26), uu(28) };
    }
    G.pkey = (box_t){ G.card.x + uu(20) + UI_THEMES * uu(32), G.card.y + G.card.h - uu(44), G.card.w - uu(36) - UI_THEMES * uu(32), uu(28) };
    for (int k = 0; k < WINS; k++) {
        G.dx[k] = G.win[k].x + (int)lroundf((float)G.win[k].w * 0.36f);
        // the scopes with an N over them (RADAR, SHIPS) lower by its height: higher, the N ran into the header's state.
        // the weather's dial and the sky's dome where they were: lower, the dial met its source's words at the foot
        G.dy[k] = G.win[k].y + (k == W_RADAR || k == W_SHIPS ? uu(118) : uu(106));
    }
    G.sr = uu(64);
    G.dr = uu(62);
    const int cw0 = font_gwidth(&FONT_SMALL, CHIP_NAME[0]) + uu(24), cw1 = font_gwidth(&FONT_SMALL, CHIP_NAME[1]) + uu(24);
    const int gap = uu(10), x0 = (int)lroundf((float)BW / 2.0f - (float)(cw0 + cw1 + gap) / 2.0f);
    G.chip[0] = (box_t){ x0, BH - uu(56), cw0, uu(30) };
    G.chip[1] = (box_t){ x0 + cw0 + gap, BH - uu(56), cw1, uu(30) };
    const int crw = font_gwidth(&FONT_SMALL, CREDIT) + uu(10);
    G.credit = (box_t){ (int)lroundf((float)BW / 2.0f - (float)crw / 2.0f), BH - uu(22), crw, uu(18) };
    // the top right, from the edge in: the gear, the WiFi, the clock with the date under it, the switch
    const int clock_left = BW - uu(82) - imx(font_gwidth(&FONT_MEDIUM, "00:00"), font_gwidth(&FONT_TINY, "00 DEC 0000"));
    static const float WS[BIGLS] = { 36, 28, 28, 28 };
    int bx = clock_left - uu(12) - (uu(WS[0]) + uu(WS[1]) + uu(WS[2]) + uu(WS[3]));
    for (int k = 0; k < BIGLS; k++) {
        G.look[k] = (box_t){ bx, uu(6), uu(WS[k]), uu(30) };
        bx += uu(WS[k]);
    }
    G.gear = (box_t){ BW - uu(44), uu(6), uu(36), uu(30) };
    const float r0 = (float)uu(60), r1 = sqrtf((float)(BW * BW + BH * BH)) * 0.62f;
    for (int i = 0; i < VIG_N; i++) {
        const float d = sqrtf((float)i * 256.0f + 128.0f);
        G.vig[i] = (uint8_t)(clampf((d - r0) / (r1 - r0), 0, 1) * 255.0f);
    }
    for (int k = 0; k < WINS; k++) {
        arc_lay(k);
    }
    G.ready = 1;
}

void bigdesk_ground(const fr_cfg_t *c, float *kpx, int *w, int *h)
{
#if RADAR_TUBE
    ui_ground_size(c, w, h, &(int){ 0 });              // the board's one map, at the range's scale
    *kpx = ui_ground_kpx(c);
#else
    // the tiles of zoom 12 a pixel a texel, as the mock: the town and the country round it
    *kpx = 256.0f * 4096.0f / (40075.016f * cosf(clampf(c->lat, -85.0f, 85.0f) * D2R));
    *w = BW;
    *h = BH;
#endif
}

static const uint32_t *volatile s_pic;                /* bigdesk_picture's: the console's task sets it, the frame reads it */
static const uint32_t *volatile s_frost;
static volatile float s_pic_lat, s_pic_lon;          /* the home it was made for */
static volatile uint32_t s_pic_n;                    /* how many pictures were handed over: SET's thumbnail (bigdesk_thumb) */
static volatile int s_pic_day;                       /* drawn by day: its own colours, under darker glass */

void bigdesk_picture(const uint32_t *pic, const uint32_t *frost, float lat, float lon, int day)
{
    if (!pic) {
        s_pic = NULL;                                  // the picture first: a frame takes the frost only with it
        s_frost = NULL;
        return;
    }
    s_frost = frost;
    s_pic_lat = lat;
    s_pic_lon = lon;
    s_pic_day = day;
    s_pic_n++;
    s_pic = pic;
}

/* --- the windows' glass over the picture, frosted: through it the light round about, not its edges, so the
 * words on the glass stay clear of the city's lights behind them --- */
#define FK 8                                           /* a frost cell: 8 x 8 of the picture's pixels */
#define FW ((BW + FK - 1) / FK)
#define FH ((BH + FK - 1) / FK)

int bigdesk_frost_size(void) { return FW * FH; }

/* 1 2 1 along n colours, step apart, in place */
static void frost_soften(uint32_t *c, int n, int step)
{
    uint32_t prev = c[0];
    for (int i = 0; i < n; i++) {
        const uint32_t here = c[i * step], next = c[(i + 1 < n ? i + 1 : i) * step];
        uint32_t v = 0;
        for (int s = 0; s <= 16; s += 8) {
            const uint32_t a = prev >> s & 255u, b = here >> s & 255u, d = next >> s & 255u;
            v |= ((a + 2u * b + d + 2u) >> 2) << s;
        }
        prev = here;
        c[i * step] = v;
    }
}

/* the frost of a picture's numbers (BW x BH) in the colours pal */
static void frost_make(const uint32_t *pal, const uint8_t *num, uint32_t *frost)
{
    for (int j = 0; j < FH; j++) {
        for (int i = 0; i < FW; i++) {
            uint32_t r = 0, g = 0, b = 0, n = 0;
            for (int y = j * FK; y < imn(j * FK + FK, BH); y++) {
                const uint8_t *s = num + (size_t)y * BW;
                for (int x = i * FK; x < imn(i * FK + FK, BW); x++) {
                    const uint32_t c = pal[s[x]];
                    r += c >> 16 & 255u;
                    g += c >> 8 & 255u;
                    b += c & 255u;
                    n++;
                }
            }
            frost[j * FW + i] = RGB(r / n, g / n, b / n);
        }
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int j = 0; j < FH; j++) {
            frost_soften(frost + j * FW, FW, 1);
        }
        for (int i = 0; i < FW; i++) {
            frost_soften(frost + i, FH, FW);
        }
    }
}

void bigdesk_frost(const uint32_t *pic, uint32_t *frost) { frost_make(pic, (const uint8_t *)(pic + 256), frost); }

#if RADAR_TUBE
/* the 7": the picture in the board's colour (ui.c's three) as its radars are, each of its 256 colours by its light along
 * the theme's own five (the radars' stops, tube.c DIG_AT), and its frost made again from them. by the ui task
 * (bigdesk_frame), when the picture or the colour is another, into the pair's other half: the background, drawn from a
 * copy of a frame before, may still be reading the half it took */
CORE_BIG static uint32_t s_tint[2][256];
CORE_BIG static uint32_t s_tint_frost[2][FW * FH];
static int      s_tint_at = -1;                        /* the half made last, -1 none yet */
static uint32_t s_tint_n;                              /* the picture it was made of (s_pic_n) */
static int      s_tint_theme;                          /* and in which colour */

static void tint_keep(const ui_t *u)
{
    const uint32_t n = s_pic_n;
    const uint32_t *pic = s_pic;
    if (!pic || s_pic_day || (s_tint_at >= 0 && s_tint_n == n && s_tint_theme == u->theme)) {   // a day's keeps its own
        return;
    }
    static const float AT[5] = { 0.0f, 0.14f, 0.42f, 0.72f, 1.0f };
    const theme_t *th = &UI_THEME[u->theme];          // the board's, not TH: the radars' pages put their own there
    const uint32_t ink[5] = { th->bg0, th->glass, th->quiet, th->prim, th->focus };
    const int h = s_tint_at == 0 ? 1 : 0;
    for (int k = 0; k < 256; k++) {
        const uint32_t c = pic[k];
        const float l = ((float)(c >> 16 & 255u) * 0.2126f + (float)(c >> 8 & 255u) * 0.7152f + (float)(c & 255u) * 0.0722f) / 255.0f;
        int s = 0;
        while (s < 3 && l > AT[s + 1]) {
            s++;
        }
        s_tint[h][k] = mixc(ink[s], ink[s + 1], (l - AT[s]) / (AT[s + 1] - AT[s]));
    }
    frost_make(s_tint[h], (const uint8_t *)(pic + 256), s_tint_frost[h]);
    s_tint_n = n;
    s_tint_theme = u->theme;
    s_tint_at = h;
}
#endif

/* the picture's 256 colours and its frost as the desk shows them: as they came; a night's on the 7" in the board's colour */
static const uint32_t *pic_colours(void)
{
#if RADAR_TUBE
    const int h = s_tint_at;
    if (h >= 0 && s_tint_n == s_pic_n) {
        return s_tint[h];
    }
#endif
    return s_pic;
}

static const uint32_t *pic_frost(void)
{
#if RADAR_TUBE
    const int h = s_tint_at;
    if (h >= 0 && s_tint_n == s_pic_n) {
        return s_tint_frost[h];
    }
#endif
    return s_frost;
}

/* the windows' glass over the picture, its paint of 256 (big_round_glass op): 0.618 of the way, the golden section, the
 * picture through the rest; over a day's light 0.854 (1 - 0.382 squared), so the white words on it read as well */
uint32_t bigdesk_glass_op(void) { return s_pic_day ? 219u : 158u; }

/* the windows' words, and whether they are frosted: over the picture by its day, over the live map by its light (as
 * ui_bigsea.c by_day) */
static void inks_of(const ui_t *u, inks_t *k)
{
    k->day = u->big.pic ? s_pic_day : u->big.day > 0.55f;
    k->name = k->day ? DAY_NAME : title_ink();
    k->value = k->day ? DAY_VALUE : ink2();
    k->label = k->day ? DAY_LABEL : C_QUIET;
    k->line = k->day ? mixc(C_PRIM, RGB(0, 0, 0), 0.35f) : C_PRIM;   // by day the theme's own colour, deep
    k->quiet = k->day ? DAY_LABEL : C_QUIET;
    k->dim = k->day ? DAY_LABEL : C_DIM;
    k->focus = k->day ? k->line : C_FOCUS;
}

/* a colour that says something, a state's or a height's: dark enough to read on the frosted glass by day */
OUT_OF_LINE uint32_t day_ink(const inks_t *k, uint32_t c)
{
    return !k->day ? c : c == C_FOCUS ? DAY_VALUE : mixc(c, RGB(0, 0, 0), 0.45f);
}

/* a frosted window's soft shadow: three of its shapes under it, each a little lower and fainter, as the light from the
 * top left casts it. a polygon of 12 corners, three round each of its own (gfx_poly's most): U the ways out to them
 * from the round corners' middles, from the top right clockwise */
static void plate_shadow(canvas_t *cv, const box_t *b, int r)
{
    static const float U[12][2] = { { 0, -1 }, { 0.7071f, -0.7071f }, { 1, 0 }, { 1, 0 }, { 0.7071f, 0.7071f }, { 0, 1 },
                                    { 0, 1 }, { -0.7071f, 0.7071f }, { -1, 0 }, { -1, 0 }, { -0.7071f, -0.7071f }, { 0, -1 } };
    for (int s = 3; s >= 1; s--) {
        float xy[24];
        for (int i = 0; i < 12; i++) {
            xy[2 * i] = (float)(i < 6 ? b->x + b->w - r : b->x + r) + U[i][0] * (float)r + (float)s * BS;
            xy[2 * i + 1] = (float)(i >= 3 && i < 9 ? b->y + b->h - r : b->y + r) + U[i][1] * (float)r + 2.0f * (float)s * BS;
        }
        gfx_poly(cv, xy, 12, RGB(0, 0, 0), 38 - 8 * s);
    }
}

/* row y's pixels x0..x1-1 from the frost, between its cells' middles (8i + 3.5) */
static void frost_span(const uint32_t *f, uint32_t *row, int x0, int x1, int y)
{
    const int fy = imx(0, imn((FH - 1) * 256, y * 32 - 112));   // (y - 3.5) / 8, of 256
    const int j = fy >> 8, j1 = imn(j + 1, FH - 1);
    const uint32_t wy = (uint32_t)(fy & 255);
    const uint32_t *r0 = f + j * FW, *r1 = f + j1 * FW;
    for (int x = imx(x0, 0); x < imn(x1, BW); x++) {
        const int fx = imx(0, imn((FW - 1) * 256, x * 32 - 112));
        const int i = fx >> 8, i1 = imn(i + 1, FW - 1);
        const uint32_t wx = (uint32_t)(fx & 255);
        row[x] = blend(blend(r0[i], r0[i1], wx), blend(r1[i], r1[i1], wx), wy) | GFX_OPAQUE;
    }
}

/* row y of the frost all across, for SET's ground: frost_span's, quicker, as SET wants all its rows each frame. each
 * cell's column between the two rows of cells once, then from a cell's middle to the next one's in eighths */
static void frost_row(const uint32_t *f, uint32_t *row, int y)
{
    const int fy = imx(0, imn((FH - 1) * 256, y * 32 - 112));   // (y - 3.5) / 8, of 256
    const int j = fy >> 8, j1 = imn(j + 1, FH - 1);
    const uint32_t wy = (uint32_t)(fy & 255);
    const uint32_t *r0 = f + j * FW, *r1 = f + j1 * FW;
    uint32_t col[FW];
    for (int i = 0; i < FW; i++) {
        col[i] = blend(r0[i], r1[i], wy);
    }
    int x = 0;
    for (; x < imn(4, BW); x++) {                       // left of the first middle (3.5)
        row[x] = col[0] | GFX_OPAQUE;
    }
    for (int i = 0; i + 1 < FW && x < BW; i++) {       // pixel 8i + 4 + k: (16 + 32k) / 256 of the way to the next middle
        const uint32_t a = col[i], b = col[i + 1];
        const int n = imn(8, BW - x);                  // the row's end tested once a cell, not each pixel
        for (int k = 0; k < n; k++) {
            row[x + k] = blend(a, b, (uint32_t)(16 + 32 * k)) | GFX_OPAQUE;
        }
        x += n;
    }
    for (; x < BW; x++) {                               // right of the last middle
        row[x] = col[FW - 1] | GFX_OPAQUE;
    }
}

int bigdesk_fits(int w, int h) { return w == BW && h == BH; }

/* SET's ground (ui_pages.c) while the desk has its picture: the picture frosted all over, as the desk's windows show it.
 * 0: none (no picture, or home moved off it) */
int bigdesk_frost_ground(const ui_t *u, canvas_t *cv)
{
    const uint32_t *pic = s_pic, *f = pic_frost();
    if (!pic || !f || fabsf(s_pic_lat - u->cfg.lat) > 1e-4f || fabsf(s_pic_lon - u->cfg.lon) > 1e-4f) {
        return 0;
    }
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r;
        if (y < 0 || y >= BH) {
            continue;
        }
        frost_row(f, cv->px + r * GFX_PW, y);
    }
    return 1;
}

/* SET's SCREEN tab (ui_pages.c): the desk's picture small, a square of its middle, in a box of side s, its corners round
 * r. made once a picture and a size, an average of 16 of each piece's pixels, then only copied: one for each core that
 * draws (canvas_t.helper). 0: no picture, or home moved off it */
static struct { uint32_t *px; uint32_t n; int s; const uint32_t *pal; } s_thumb[2];

int bigdesk_thumb(const ui_t *u, canvas_t *cv, int x, int y, int s, int r)
{
    const uint32_t *pic = s_pic;
    if (!pic || s < 8 || s > 96 || fabsf(s_pic_lat - u->cfg.lat) > 1e-4f || fabsf(s_pic_lon - u->cfg.lon) > 1e-4f) {
        return 0;
    }
    const int me = cv->helper ? 1 : 0;
    if (!s_thumb[me].px) {
        s_thumb[me].px = malloc(96 * 96 * sizeof(uint32_t));
        if (!s_thumb[me].px) {
            return 0;
        }
        s_thumb[me].s = 0;
    }
    uint32_t *th = s_thumb[me].px;
    const uint32_t n = s_pic_n;
    const uint32_t *pal = pic_colours();               // the 7"'s in the board's colour: made again when it is another
    if (s_thumb[me].n != n || s_thumb[me].s != s || s_thumb[me].pal != pal) {
        const int side = BH * 4 / 5, sx0 = (BW - side) / 2, sy0 = (BH - side) / 2;   // the picture's middle, a square
        const uint8_t *num = (const uint8_t *)(pic + 256);   // its 256 colours, then a byte a pixel
        for (int j = 0; j < s; j++) {
            const int ya = sy0 + j * side / s, yh = imx(1, sy0 + (j + 1) * side / s - ya);
            for (int i = 0; i < s; i++) {
                const int xa = sx0 + i * side / s, xw = imx(1, sx0 + (i + 1) * side / s - xa);
                uint32_t rb = 0, g = 0;
                for (int q = 0; q < 16; q++) {
                    const uint32_t p = pal[num[(size_t)(ya + (q >> 2) * yh / 4) * BW + (size_t)(xa + (q & 3) * xw / 4)]];
                    rb += p & 0xFF00FFu;
                    g += p & 0x00FF00u;
                }
                th[j * s + i] = ((rb >> 4) & 0xFF00FFu) | ((g >> 4) & 0x00FF00u);
            }
        }
        s_thumb[me].n = n;
        s_thumb[me].s = s;
        s_thumb[me].pal = pal;
    }
    const float half = (float)s * 0.5f, in = half - (float)r;
    for (int py = imx(y, cv->y0); py < imn(y + s, cv->y0 + cv->h); py++) {
        uint32_t *row = cv->px + (py - cv->y0) * GFX_PW;
        const int j = py - y;
        const float qy = fabsf((float)j + 0.5f - half) - in;
        for (int i = imx(0, -x); i < imn(s, GFX_PW - x); i++) {
            const float qx = fabsf((float)i + 0.5f - half) - in, ox = fmaxf(qx, 0.0f), oy = fmaxf(qy, 0.0f);
            const float len = ox > 0.0f && oy > 0.0f ? ui_root(ox * ox + oy * oy) : ox + oy;   // a root round the corners only
            const float d = len + fminf(fmaxf(qx, qy), 0.0f) - (float)r;   // from the round edge, inside below 0
            const float a = clampf(0.5f - d, 0.0f, 1.0f);
            if (a <= 0.0f) {
                continue;
            }
            row[x + i] = blend(row[x + i], th[j * s + i], (uint32_t)(a * 256.0f)) | GFX_OPAQUE;
        }
    }
    return 1;
}

/* its memory given back, 37 KB a core: the tube asks while no core draws a page, and its own rooms leave less than that.
 * kept for good, one look at SET and no app of the 7" opened any more (2026-12-27). SET makes it again */
void bigdesk_thumb_give(void)
{
    for (int k = 0; k < 2; k++) {
        free(s_thumb[k].px);
        s_thumb[k].px = NULL;
    }
}

/* the desk's boxes, for a small picture of it (SET's SCREEN): its windows, its two keys, the owl's round */
void bigdesk_layout(box_t win[4], box_t chip[2], box_t *owl)
{
    lay();
    for (int k = 0; k < WINS; k++) {
        win[k] = G.win[k];
    }
    for (int k = 0; k < 2; k++) {
        chip[k] = G.chip[k];
    }
    *owl = (box_t){ G.ox - G.orr, G.oy - G.orr, 2 * G.orr, 2 * G.orr };
}

static const bigcam_t *volatile s_cam;                /* bigdesk_camera's, as s_pic */

static float s_top;                                    /* its ground's highest point, in the scene's units */

void bigdesk_camera(const bigcam_t *cam)
{
    float top = 0.0f;
    for (int k = 0; cam && k < cam->n * cam->n; k++) {
        top = fmaxf(top, (float)cam->y[k] * 0.001f);
    }
    s_top = top;
    s_cam = cam;
}

static volatile int s_planes_shot;

void bigdesk_planes_shot(int on) { s_planes_shot = on; }

/* the site's one scale for all that has a height (site/map/js/map.js shown): km up into the scene's units, twice as
 * high up to 500 m, above that by a root */
static float shown_km(float h)
{
    if (h <= 0.0f) {
        return 0.0f;
    }
    return h <= 0.5f ? 2.0f * h : 1.0f + 0.75f * (sqrtf(h) - 0.70710678f);
}

/* the ground under x z, between the grid's points */
static float cam_ground(const bigcam_t *c, float x, float z)
{
    const float hi = (float)(c->n - 1) - 0.001f;
    const float gx = clampf((x - c->x0) / c->step, 0, hi), gz = clampf((z - c->z0) / c->step, 0, hi);
    const int i = (int)gx, j = (int)gz;
    const float fx = gx - (float)i, fz = gz - (float)j;
    const int16_t *r0 = c->y + j * c->n, *r1 = r0 + c->n;
    const float a = (float)r0[i] + (float)(r0[i + 1] - r0[i]) * fx, b = (float)r1[i] + (float)(r1[i + 1] - r1[i]) * fx;
    return (a + (b - a) * fz) * 0.001f;
}

/* a point of the scene onto the glass, as three.js put it there; 0 if it is behind the camera */
static int cam_put(const bigcam_t *c, float x, float y, float z, float *sx, float *sy, float *w)
{
    const float *m = c->m;
    const float cx = m[0] * x + m[4] * y + m[8] * z + m[12];
    const float cy = m[1] * x + m[5] * y + m[9] * z + m[13];
    const float cw = m[3] * x + m[7] * y + m[11] * z + m[15];
    if (cw < 0.1f) {
        return 0;
    }
    *sx = (cx / cw + 1.0f) * 0.5f * (float)BW;
    *sy = (1.0f - cy / cw) * 0.5f * (float)BH;
    *w = cw;
    return 1;
}

static float desk_kpx(const ui_t *u)
{
    float k;
    int w, h;
    bigdesk_ground(&u->cfg, &k, &w, &h);
    return k;
}

/* a window as the radar's plate (ui_big.h big_round_glass): the paint lit from the top left, its grain, the edge in the
 * same light, its corners round; a step brighter while a finger is on it. over the picture it is glass: its paint 0.618
 * of the way (the golden section), the picture through the rest; over a day's darker (bigdesk_glass_op). by day frosted
 * (inks_t), its shadow under it */
static void window_frame(canvas_t *cv, int k, int pressed, int on_pic, int day)
{
    const box_t *b = &G.win[k];
    if (day) {
        plate_shadow(cv, b, WIN_R);
    }
    big_round_glass_of(day ? &DAY_GLASS : TH, cv, b->x, b->y, b->w, b->h, WIN_R, pressed, 0, 0, on_pic ? (day ? DAY_OP : bigdesk_glass_op()) : 256u);
}

/* a button as the radar's plate, its word in the buttons' ink, white while pressed. op: its paint of 256, as a window's
 * (window_frame): over the picture it is glass; day: frosted as the windows */
static void chip(canvas_t *cv, const box_t *b, const char *s, int lit_up, uint32_t op, int day)
{
    if (day) {
        plate_shadow(cv, b, KEY_R);
    }
    big_round_glass_of(day ? &DAY_GLASS : TH, cv, b->x, b->y, b->w, b->h, KEY_R, lit_up, 0, 0, op);
    txt(cv, &FONT_SMALL, s, (float)b->x + (float)b->w / 2.0f, (float)b->y + (float)b->h / 2.0f + 15.36f * BS * 0.34f,
        day ? DAY_KEY : lit_up ? C_FOCUS : icon_ink(), 255, T_CENTRE, T_SPACED);
}

/* SET: the radar's gear (flat teeth) on a key; the hole the key's own paint */
static void gear(canvas_t *cv, const box_t *b)
{
    const float cx = (float)(b->x + b->w / 2), cy = (float)(b->y + b->h / 2);   // on whole pixels, as the radar's
    const uint32_t back = big_round_glass(cv, b->x, b->y, b->w, b->h, KEY_R, 0, cx, cy, 256u);
    big_gear_pic(cv, cx, cy, icon_ink(), back);
}

/* --- the light: the sun from home, and what it does to the desk (the mock's lightAt) --- */
static void sun_light(float el, float *day, float *lamps, float *stars, float *glow)
{
    *day = smooth(-6, 6, el);
    *lamps = 1.0f - smooth(-2, 5, el);
    *stars = 1.0f - smooth(-12, -4, el);
    *glow = expf(-((el + 1.5f) / 4.5f) * ((el + 1.5f) / 4.5f));
}

static float hour_of(uint32_t utc, int off) { return (float)(((int64_t)utc + off) % 86400) / 3600.0f; }

/* the stars up now, placed on the dome as SKY's (ui_dome.c): north up, east on the left, the horizon its rim */
static int star_at(const float M[3][3], int s, int16_t *x, int16_t *y)
{
    const star_t *p = &STAR[s];
    float v[3];
    for (int r = 0; r < 3; r++) v[r] = (M[r][0] * (float)p->x + M[r][1] * (float)p->y + M[r][2] * (float)p->z) * (1.0f / 32767.0f);
    if (v[2] <= 0.0f) return 0;
    const float h = sqrtf(v[0] * v[0] + v[1] * v[1]), alt = atan2f(v[2], h) / D2R, rr = (90.0f - alt) / 90.0f * 4096.0f;
    *x = (int16_t)(h > 1e-6f ? lroundf(-v[0] / h * rr) : 0);
    *y = (int16_t)(h > 1e-6f ? lroundf(-v[1] / h * rr) : 0);
    return 1;
}

static int s_up;                                       /* the catalogue's stars up: bigdesk_frame's, the UI task's */

static void stars_place(bigdesk_t *b, float lat, float lon, uint32_t utc)
{
    const double d = astro_day(utc), lst = astro_lst(d, lon);
    const float t = (float)lst * D2R, f = lat * D2R, st = sinf(t), ct = cosf(t), sf = sinf(f), cf = cosf(f);
    const float M[3][3] = { { -st, ct, 0 }, { -sf * ct, -sf * st, cf }, { cf * ct, cf * st, sf } };
    b->ns = 0;
    b->nl = 0;
    s_up = 0;
    for (int s = 0; s < STARS; s++) {                  // the brightest first
        int16_t x, y;
        if (!star_at(M, s, &x, &y)) continue;
        s_up++;
        if (b->ns >= BIG_STARS) continue;
        const float mag = (float)STAR[s].mag20 / 20.0f;
        b->sx[b->ns] = x;
        b->sy[b->ns] = y;
        b->sa[b->ns] = (uint8_t)(clampf((3.5f - mag) / 4.5f, 0, 1) * 255.0f);
        b->ns++;
    }
    for (int c = 0; c < CONS && b->nl < BIG_LINES; c++) {   // the figures named first on SKY, so the dots read as the sky
        if (CON[c].rank != 1) continue;
        for (int l = CON[c].line0; l < CON[c].line0 + CON[c].lines && b->nl < BIG_LINES; l++) {
            int16_t x0, y0, x1, y1;
            if (!star_at(M, STAR_LINE[l][0], &x0, &y0) || !star_at(M, STAR_LINE[l][1], &x1, &y1)) continue;
            b->lx[b->nl][0] = x0;
            b->lx[b->nl][1] = y0;
            b->lx[b->nl][2] = x1;
            b->lx[b->nl][3] = y1;
            b->nl++;
        }
    }
}

/* --- once a frame: what the strips draw --- */
#if DESK_SQUARE
static void ships_frame(ui_t *u);                      /* SHIPS' numbers and the ships' marks, once a frame (below) */
#endif
static void planes_frame(ui_t *u);                     /* the picture's planes, once a frame (below) */

void bigdesk_frame(ui_t *u)
{
    lay();
    bigdesk_t *b = &u->big;
    const uint32_t utc = u->net.utc;
    const int off = u->wx ? u->wx->utc_min * 60 : 0;
    const float lat = u->cfg.lat, lon = u->cfg.lon;
    b->sky = utc != 0;

    // the real sun, SKY's; the day's times and the stars once a minute
    float el = -30.0f, az = 0.0f;
    if (b->sky) sun_place(lat, lon, utc, &el, &az);
    b->sky_el = el;
    b->sky_az = az;
    float dummy;
    sun_light(el, &b->sky_day, &dummy, &b->sky_stars, &b->sky_glow);
    static uint32_t t_min;
    static float t_lat, t_lon, noon_el = 25.0f, eve_el = -3.0f, eve_az = 240.0f;
    static uint32_t rise, set;
    if (b->sky && (utc / 60u != t_min || lat != t_lat || lon != t_lon)) {
        t_min = utc / 60u;
        t_lat = lat;
        t_lon = lon;
        const uint32_t mid = utc - (uint32_t)(((int64_t)utc + off) % 86400);   // home's midnight
        const int32_t r = astro_cross(AST_SUN, mid, lat, lon, -0.8333f, 1), s = astro_cross(AST_SUN, mid, lat, lon, -0.8333f, 0);
        rise = r > 0 ? mid + (uint32_t)r : 0;
        set = s > 0 ? mid + (uint32_t)s : 0;
        float a;
        sun_place(lat, lon, mid + 45000u, &noon_el, &a);   // half past twelve
        if (set) sun_place(lat, lon, set + 900u, &eve_el, &eve_az);
        else {
            eve_el = -3.0f;
            eve_az = 240.0f;
        }
        stars_place(b, lat, lon, utc);
        const float hn = hour_of(utc, off);
        for (int i = 0; i < 72; i++) {                 // the sun round the weather's dial: each third of an hour, the next time it comes
            const float ahead = fmodf((float)i / 3.0f + 1.0f / 6.0f - hn + 24.0f, 24.0f);
            float se, sa;
            sun_place(lat, lon, utc + (uint32_t)(ahead * 3600.0f), &se, &sa);
            b->skye[i] = (int8_t)lroundf(clampf(se, -90.0f, 90.0f));
        }
    }

    // the switch: the real sun, or the day, the evening or the night it says
    if (b->look == BIGL_DAY) {
        el = fmaxf(b->sky ? noon_el : 25.0f, 9.0f);
        az = 180.0f;
    } else if (b->look == BIGL_EVENING) {
        el = clampf(b->sky ? eve_el : -3.0f, -5.5f, 5.5f);
        az = b->sky ? eve_az : 240.0f;
    } else if (b->look == BIGL_NIGHT || !b->sky) {
        el = -30.0f;
        az = 0.0f;
    }
    b->el = el;
    b->az = az;
    sun_light(el, &b->day, &b->lamps, &b->stars, &b->glow);
    b->tw = 4.0f * b->day * (1.0f - b->day) * 0.75f;
    b->phase = (uint8_t)(el > 6.0f ? BIGL_DAY : el > -6.0f ? BIGL_EVENING : BIGL_NIGHT);

    /* the map in this light, as the site's map goes between its two looks: by night roads amber by their rank, the
     * towns a warm glow, the water dark with its edge in light, the letters pale; by day the land green, the water
     * blue, the big roads brick, the streets a light grey, the letters dark. the night's lights are added over, so at
     * dusk they come on over a land that still has some of its colour */
    enum { K_LAND, K_LETTER, K_WATER, K_MOTOR, K_MAJOR, K_MINOR, K_TOWN, K_BORDER, K_N };
    const uint32_t bg = C_BG0;
    const uint32_t night[K_N] = { bg, mixc(bg, C_FOCUS, 0.5f), mixc(bg, C_GLASS, 0.9f), bg, bg, bg, bg, mixc(bg, C_DIM, 0.35f) };
    const uint32_t dayc[K_N] = { DAY_LAND, DAY_LETTER, DAY_WATER, DAY_MAJOR, mixc(DAY_MAJOR, DAY_MINOR, 0.35f), DAY_MINOR,
                                 mixc(DAY_LAND, DAY_MINOR, 0.3f), DAY_BORDER };
    static const float LAMP[K_N] = { 0, 0, 0, 0.95f, 0.7f, 0.3f, 0.09f, 0 };   // the roads by their rank, the towns' glow
    static const uint8_t DUSKY[K_N] = { 1, 0, 1, 0, 0, 0, 1, 0 };            // the land, the water, the towns go blue first
    uint32_t now[K_N], seac[K_N];
    for (int k = 0; k < K_N; k++) {
        uint32_t c = mixc(night[k], dayc[k], b->day);
        if (DUSKY[k]) c = mixc(c, BLUE_HOUR, b->tw);
        now[k] = lit(c, LAMP_C, bg, LAMP[k] * b->lamps);
        seac[k] = lit(c, C_LOW, bg, LAMP[k] * b->lamps);   // SHIPS' map keeps its amber roads, as approved
    }
    static const uint8_t KIND[16] = { [M_LAND] = K_LAND, [M_WATER] = K_WATER, [M_WOOD] = K_LAND, [M_GREEN] = K_LAND,
                                      [M_URBAN] = K_TOWN, [M_BUILDING] = K_TOWN, [M_ROAD] = K_MINOR, [M_MAJOR] = K_MAJOR,
                                      [M_MOTOR] = K_MOTOR, [M_RAIL] = K_MINOR, [M_BORDER] = K_BORDER, [M_TEXT] = K_LETTER,
                                      [M_AERO] = K_TOWN, [M_HALO] = K_LAND, [M_SOFT] = K_LETTER, [M_NONE] = K_LAND };
    for (int k = 0; k < 16; k++) {
        b->pal[k] = now[KIND[k]];
        b->sea_pal[k] = seac[KIND[k]];
    }
    b->pal[M_SOFT] = mixc(now[K_LAND], now[K_LETTER], 0.5f);
    b->sea_pal[M_SOFT] = mixc(seac[K_LAND], seac[K_LETTER], 0.5f);
    b->shore = lit(mixc(bg, mixc(DAY_WATER, DAY_SHORE, 0.5f), b->day), C_PRIM, bg, 0.95f * b->lamps);
    b->edge = mixc(mixc(bg, DAY_EDGE, b->day), BLUE_HOUR, b->tw * 0.6f);   // by night the theme's own dark, by day the site's
    b->edge_a = (uint8_t)al(0.72f - 0.2f * b->day);
    b->ring = mixc(C_PRIM, WHITE, b->day);
    {   // the map under it: the one made for the desk (bigdesk_ground), not the radar's left from before
        const map_t *m = u->map;
        b->map = (uint8_t)(m && m->ready && m->tiles && m->w == BW && m->h == BH && !m->disc && m->lat == lat && m->lon == lon &&
                           fabsf(m->kpx - desk_kpx(u)) < 0.01f);
    }
#if RADAR_TUBE
    tint_keep(u);                                      // the picture in the board's colour, made again if either is another
#endif
    b->pic = s_pic;                                    // another home than its own: the desk's own map, till home is back
    if (b->pic && (fabsf(s_pic_lat - u->cfg.lat) > 1e-4f || fabsf(s_pic_lon - u->cfg.lon) > 1e-4f)) {
        b->pic = NULL;
    }
    b->pic_pal = b->pic ? pic_colours() : NULL;
    b->frost = b->pic ? pic_frost() : NULL;

    // the top line
    if (b->home_hint) snprintf(b->place, sizeof b->place, "SET YOUR HOME");
    else caps(u->cfg.place[0] ? u->cfg.place : "HOME", b->place, sizeof b->place);
    if (b->sky) date_of(utc, off, b->date, sizeof b->date);
    else b->date[0] = 0;
#if RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600
    snprintf(b->words[1], sizeof b->words[1], "7B");
#else
    {
        const char *board = RADAR_BOARD;
        int n = 0;
        while (board[n] && board[n] != ' ' && n < (int)sizeof b->words[1] - 1) n++;
        memcpy(b->words[1], board, (size_t)n);
        b->words[1][n] = 0;
    }
#endif

    // RADAR: the nearest three beside its scope
    b->range = range_km(&u->cfg);
    b->nn = 0;
    uint8_t taken[SKY_MAX] = { 0 };
    for (int n = 0; n < BIG_NEAR; n++) {
        int best = -1;
        for (int i = 0; i < u->snap.n; i++) {
            const plane_t *p = &u->snap.p[i];
            if (!p->icao || p->ground || taken[i]) continue;
            if (best < 0 || p->dist < u->snap.p[best].dist) best = i;
        }
        if (best < 0) break;
        taken[best] = 1;
        const plane_t *p = &u->snap.p[best];
        if (p->flight[0]) snprintf(b->near_f[n], sizeof b->near_f[n], "%s", p->flight);
        else snprintf(b->near_f[n], sizeof b->near_f[n], "%06X", (unsigned)p->icao);
        dist_text(u, p->dist, b->near_d[n], sizeof b->near_d[n]);
        b->near_c[n] = alt_colour(u, p);
        b->nn++;
    }

    // WEATHER: the next 24 hours round the dial by home's clock, midnight at its foot
    const weather_t *w = u->wx;
    b->has_wx = (uint8_t)(w && w->at);
    if (b->has_wx) {
        const int h0 = (int)((((int64_t)w->at + w->utc_min * 60) / 3600) % 24);
        b->lo10 = INT16_MAX;
        b->hi10 = INT16_MIN;
        for (int h = 0; h < 24; h++) {
            const wx_hour_t *hr = &w->hour[(h - h0 + 24) % 24];
            const int16_t t = hr->t10;
            b->t10[h] = t;
            b->cl[h] = hr->cloud;
            b->rain[h] = (uint8_t)(hr->rain10 > 255 ? 255 : hr->rain10);
            if (t < b->lo10) { b->lo10 = t; b->lo_h = (uint8_t)h; }
            if (t > b->hi10) { b->hi10 = t; b->hi_h = (uint8_t)h; }
        }
        deg_text(u, w->now_t10, b->now_t, sizeof b->now_t);
        b->wx_kind = w->now_kind;
        deg_text(u, w->feels10, b->feels, sizeof b->feels);
        static const char *const PT[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
        static const char *const WN[WIND_UNITS] = { "KMH", "KMH", "M/S", "MPH", "KT" };
        const int wu = wx_unit(u, WXU_WIND), kmh = w->wind_kmh;
        const int ws = wu == WIND_MS ? (int)lroundf((float)kmh / 3.6f) : wu == WIND_MPH ? (int)lroundf((float)kmh * 0.621371f) :
                       wu == WIND_KN ? (int)lroundf((float)kmh * 0.539957f) : kmh;
        snprintf(b->wind_k, sizeof b->wind_k, "WIND %s", WN[wu < WIND_UNITS ? wu : 0]);
        snprintf(b->wind, sizeof b->wind, "%s %d", PT[((w->wind_from + 22) / 45) & 7], ws);
        const int pu = wx_unit(u, WXU_PRES);
        const float hpa = (float)w->now_hpa10 * 0.1f;
        if (pu == PRES_INHG) {
            snprintf(b->pres_k, sizeof b->pres_k, "INHG");
            snprintf(b->pres, sizeof b->pres, "%.2f", (double)(hpa * 0.02953f));
        } else if (pu == PRES_MMHG) {
            snprintf(b->pres_k, sizeof b->pres_k, "MMHG");
            snprintf(b->pres, sizeof b->pres, "%d", (int)lroundf(hpa * 0.750062f));
        } else {
            snprintf(b->pres_k, sizeof b->pres_k, "HPA");
            snprintf(b->pres, sizeof b->pres, "%d", (int)lroundf(hpa));
        }
    }
    b->now_h = b->sky ? hour_of(utc, off) : 12.0f;
    if (rise && set) {
        b->rise_h = hour_of(rise, off);
        b->set_h = hour_of(set, off);
    } else {                                           // no sunrise today: the polar day, or its night
        b->rise_h = 0.0f;
        b->set_h = noon_el > 0.0f ? 24.0f : 0.0f;
    }

    // SKY: the day's times beside the dome, its moon, its word
    if (b->sky && rise && set) {
        hhmm(set, off, b->sunset, sizeof b->sunset);
        hhmm(rise, off, b->sunrise, sizeof b->sunrise);
    } else {
        snprintf(b->sunset, sizeof b->sunset, "--:--");
        snprintf(b->sunrise, sizeof b->sunrise, "--:--");
    }
    if (b->sky && b->sky_stars > 0.05f) {
        snprintf(b->third_k, sizeof b->third_k, "STARS");
        snprintf(b->third_v, sizeof b->third_v, "%d", (int)lroundf((float)s_up * b->sky_stars));
    } else {
        const int m = rise && set ? (int)((set - rise) / 60u) : 0;
        snprintf(b->third_k, sizeof b->third_k, "DAY");
        if (m) snprintf(b->third_v, sizeof b->third_v, "%d:%02d", m / 60, m % 60);
        else snprintf(b->third_v, sizeof b->third_v, "--:--");
    }
    if (b->sky) {
        moon_place(lat, lon, utc, &b->moon_el, &b->moon_az);
        b->moon_ph = moon_phase(utc);
        b->moon_lit = (uint8_t)lroundf((1.0f - cosf(b->moon_ph * 6.2831853f)) * 50.0f);
        if (b->sky_el > 0.0f) snprintf(b->state[W_SKY], sizeof b->state[W_SKY], "SUN %d" DEG, (int)lroundf(b->sky_el));
        else if (b->sky_el > -12.0f) snprintf(b->state[W_SKY], sizeof b->state[W_SKY], "TWILIGHT");
        else snprintf(b->state[W_SKY], sizeof b->state[W_SKY], "MOON %d%%", b->moon_lit);
    }

    // SHIPS: its numbers and the ships' marks, worked out here once a second (ships_frame): a ship moves a pixel in
    // seconds, and the background draws them, its frame every 1.7 s on the 7"
#if DESK_SQUARE
    caps(u->sea_at.own && u->sea_at.place[0] ? u->sea_at.place : u->cfg.place[0] ? u->cfg.place : "HOME", b->ships_at, sizeof b->ships_at);
    if (!b->ships_ms || u->now - b->ships_ms >= 1000u || b->ships_pic != (const void *)b->pic || b->ships_range != b->range) {
        b->ships_ms = u->now ? u->now : 1u;
        b->ships_pic = b->pic;
        b->ships_range = b->range;
        ships_frame(u);
    }
#else
    b->ships_here = 0;
    b->nship = 0;
    b->nmove = 0;
    b->nsm = 0;
    b->npm = 0;
#endif
    planes_frame(u);                                   // the picture's planes the same way: the bands only draw them
}

/* --- the ground: the map of home in the light, the edges of the glass going into the sky round it, the low sun's
 * warmth on its side, a shade under the top line by day. a pixel at a time --- */
static inline int at4(const uint32_t *row, int x) { return (int)(row[x >> 3] >> ((x & 7) * 4)) & 15; }
static inline int wet(int k) { return k == M_WATER || k == M_TEXT || k == M_SOFT || k == M_HALO || k == M_NONE; }

static void d_ground(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    if (b->pic) {
        const uint8_t *num = (const uint8_t *)(b->pic + 256);
        const uint32_t *pal = b->pic_pal ? b->pic_pal : b->pic;
        for (int r = 0; r < cv->h; r++) {
            const int y = cv->y0 + r;
            if (y < 0 || y >= BH) {
                continue;
            }
            uint32_t *row = cv->px + r * GFX_PW;
            const uint8_t *s = num + (size_t)y * BW;
            for (int x = 0; x < BW; x++) {
                row[x] = pal[s[x]] | GFX_OPAQUE;
            }
            for (int k = 0; k < WINS + 2 && b->frost && !b->bare; k++) {   // the windows' glass and the keys', while they are up
                const box_t *w = k < WINS ? &G.win[k] : &G.chip[k - WINS];
                if (y >= w->y && y < w->y + w->h) {
                    frost_span(b->frost, row, w->x, w->x + w->w, y);
                }
            }
        }
        return;
    }
    const map_t *m = b->map ? u->map : NULL;
    if (m && (!m->ready || m->w != BW || m->h != BH)) m = NULL;
    const int voff = BH / 2 - G.hy;
    const uint32_t edge = b->edge, none = edge;
    const uint32_t ea = b->edge_a;
    const int dusk = b->glow > 0.02f;
    const float sdx = sinf(b->az * D2R), sdy = -cosf(b->az * D2R), reach = fabsf(sdx) * BW / 2.0f + fabsf(sdy) * BH / 2.0f + 1.0f;
    const int top_h = uu(56);
    for (int r = 0; r < cv->h; r++) {
        const int y = cv->y0 + r;
        uint32_t *row = cv->px + r * GFX_PW;
        int v = y + voff;
        v = v < 0 ? 0 : v > BH - 1 ? BH - 1 : v;
        const uint32_t *mr = m ? m->row[v] : NULL, *mu = m && v > 0 ? m->row[v - 1] : NULL, *md = m && v < BH - 1 ? m->row[v + 1] : NULL;
        const int dy = y - G.hy, dy2 = dy * dy;
        const uint32_t ta = b->day > 0.01f && y < top_h ? (uint32_t)(0.85f * b->day * (1.0f - (float)y / (float)top_h) * 256.0f) : 0;
        // the low sun's gradient along this row: 0 on its side of the glass, 1 on the other
        const float p0 = 0.5f - ((-(float)BW / 2.0f) * sdx + ((float)y - (float)BH / 2.0f) * sdy) / (2.0f * reach);
        const float dp = -sdx / (2.0f * reach);
        for (int x = 0; x < BW; x++) {
            uint32_t c = none;
            if (mr) {
                const int k = at4(mr, x);
                c = b->pal[k];
                if (k == M_WATER) {                    // where the water meets the land: its edge in light
                    const int l = x > 0 ? at4(mr, x - 1) : k, rt = x < BW - 1 ? at4(mr, x + 1) : k;
                    const int up = mu ? at4(mu, x) : k, dn = md ? at4(md, x) : k;
                    if (!wet(l) || !wet(rt) || !wet(up) || !wet(dn)) c = b->shore;
                }
            }
            const int dx = x - G.hx;
            const uint32_t vg = G.vig[(uint32_t)(dx * dx + dy2) >> 8];
            if (vg) c = blend(c, edge, (vg * ea) >> 8);
            if (dusk) {
                const float p = p0 + (float)x * dp;
                float a = p < 0.0f ? 0.62f : p < 0.45f ? 0.62f - 0.4f * p / 0.45f : p < 0.85f ? 0.22f * (1.0f - (p - 0.45f) / 0.4f) : 0.0f;
                a *= b->glow;
                if (a > 0.004f) {                      // screened over: lighter, never darker
                    const int ai = (int)(a * 256.0f);
                    int cr = chn(c, 16), cg = chn(c, 8), cb = chn(c, 0);
                    cr += ((255 * ai >> 8) * (255 - cr)) >> 8;
                    cg += ((146 * ai >> 8) * (255 - cg)) >> 8;
                    cb += ((64 * ai >> 8) * (255 - cb)) >> 8;
                    c = RGB(cr, cg, cb);
                }
            }
            if (ta) c = blend(c, edge, ta);
            row[x] = c | GFX_OPAQUE;
        }
    }
}

/* the rings round home, as on the site's map: 2 and 5 of the person's unit. on the board's one map (config.h RADAR_TUBE)
 * the two whole distances that stand well clear of the owl at its scale */
static void d_rings(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    if (!b->map || b->pic) return;
    const float k = desk_kpx(u) * unit_km(u->cfg.dist_unit);
#if RADAR_TUBE
    static const int WHOLE[] = { 1, 2, 5, 10, 20, 50, 100, 200 };
    int in = 0;
    while (in < 6 && (float)WHOLE[in + 1] * k <= (float)uu(115)) {
        in++;
    }
    const int R[2] = { WHOLE[in], WHOLE[in + 1] };
#else
    static const int R[2] = { 2, 5 };
#endif
    for (int i = 0; i < 2; i++) {
        const float r = (float)R[i] * k;
        dash_ring(cv, (float)G.hx, (float)G.hy, r, (float)uu(2), (float)uu(5), b->ring, al(0.35f + 0.3f * b->day));
        char s[12];
        snprintf(s, sizeof s, "%d %s", R[i], unit_name(u->cfg.dist_unit));
        txt(cv, &FONT_LABEL, s, (float)G.hx + r * 0.7071f + (float)uu(4), (float)G.hy + r * 0.7071f + (float)uu(4),
            mixc(C_DIM, WHITE, b->day), al(0.9f), T_LEFT, T_SHADOW);
    }
}

/* from the owl's ring to a window's inner edge */
/* a point on window k's arc, f of the way from the owl's ring to the window, and its way there (a unit vector) */
static void arc_point(int k, float f, float *x, float *y, float *ux, float *uy)
{
    const float want = clampf(f, 0, 1) * G.al[k][ARC_N];
    int i = 1;
    while (i < ARC_N && G.al[k][i] < want) {
        i++;
    }
    const float l = G.al[k][i] - G.al[k][i - 1], t = l > 1e-4f ? (want - G.al[k][i - 1]) / l : 0.0f;
    const float dx = G.ap[k][i][0] - G.ap[k][i - 1][0], dy = G.ap[k][i][1] - G.ap[k][i - 1][1];
    *x = G.ap[k][i - 1][0] + dx * t;
    *y = G.ap[k][i - 1][1] + dy * t;
    *ux = l > 1e-4f ? dx / l : 0.0f;
    *uy = l > 1e-4f ? dy / l : 0.0f;
}

/* the arcs, dashed as the lines were: on pixels drawn and off left, along the bend */
static void d_lines(canvas_t *cv)
{
    const float on = (float)uu(3), off = (float)uu(4);
    for (int k = 0; k < WINS; k++) {                   // SKY asks no one: its line is quiet
        const float len = G.al[k][ARC_N];
        const uint32_t c = k == W_SKY ? C_QUIET : C_PRIM;
        const int a = k == W_SKY ? 115 : 141;
        for (float d = 0.0f; len > 1.0f && d < len; d += on + off) {
            float x0, y0, x1, y1, ux, uy;
            arc_point(k, d / len, &x0, &y0, &ux, &uy);
            arc_point(k, fminf(d + on, len) / len, &x1, &y1, &ux, &uy);
            gfx_seg(cv, x0, y0, x1, y1, 1.0f, c, a);
        }
    }
}

/* home, where the owl no longer stands: a dot in a ring, the map's middle or where the picture's camera has it */
static void d_home(const ui_t *u, canvas_t *cv)
{
    float x = (float)G.hx, y = (float)G.hy, w = 0.0f;
    if (u->big.pic) {
        const bigcam_t *c = s_cam;
        if (!c || !cam_put(c, 0.0f, cam_ground(c, 0.0f, 0.0f), 0.0f, &x, &y, &w)) {
            return;
        }
    }
    if (!gfx_touches(cv, (int)y - uu(10), (int)y + uu(10))) {
        return;
    }
    gfx_ring(cv, x, y, 8.0f * BS, lw(1.2f), C_FOCUS, al(0.75f));
    gfx_disc(cv, x, y, 3.5f * BS, C_BG0, al(0.8f));
    gfx_disc(cv, x, y, 2.2f * BS, C_FOCUS, 255);
}

/* the dashes: out to the window when the board asks its server, back when it answers, red at the window when not */
static void d_pulses(const ui_t *u, canvas_t *cv)
{
    if (u->big.pic) {                                  // the flat map's, not the picture's
        return;
    }
    for (int q = 0; q < 8; q++) {
        const uint32_t t0 = u->desk.pulse[q].t0;
        if (!t0) continue;
        int k = -1;
        for (int i = 0; i < WINS; i++) if (WIN_APP[i] == u->desk.pulse[q].line) k = i;
        if (k < 0) continue;
        const int dir = u->desk.pulse[q].dir;
        const int32_t dur = dir == 1 ? 700 : dir == -1 ? 800 : 1400;   // ui_desk.c OUT_MS, BACK_MS, FAIL_MS
        const int32_t e = (int32_t)(u->now - t0);
        if (e < 0 || e >= dur) continue;
        const float f = (float)e / (float)dur;
        const float pos = dir == 1 ? f : dir == -1 ? 1.0f - f : 1.0f;
        float px, py, ux, uy;
        arc_point(k, pos, &px, &py, &ux, &uy);         // along its arc, and the way it goes there
        ux *= (float)uu(9);
        uy *= (float)uu(9);
        const uint32_t c = dir == 1 ? C_PRIM : dir == -1 ? C_FOCUS : C_ALARM;
        gfx_line(cv, px - ux, py - uy, px + ux, py + uy, lw(2), c, dir == 0 ? al(1.0f - f) : 255);
    }
}

/* a box clear of the windows, the chips, the credit and the owl: where a plane's words may stand */
static int overlaps(const box_t *a, const box_t *b) { return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h; }
static int free_box(const ui_t *u, const box_t *b)
{
    for (int k = 0; k < WINS && !u->big.bare; k++) if (overlaps(b, &G.win[k])) return 0;   // bare: no windows, no keys
    for (int k = 0; k < 2 && !u->big.bare; k++) if (overlaps(b, &G.chip[k])) return 0;
    if (overlaps(b, &G.credit) || overlaps(b, &G.owlbox)) return 0;
    return b->y > uu(40) && b->x > 0 && b->x + b->w < BW && b->y + b->h < BH;
}

/* the planes over the map, as the site shows them: the track behind, the mark, its words beside it */
static void d_map_planes(const ui_t *u, canvas_t *cv)
{
    if (u->big.pic) {                                  // the flat map's: a picture at a slant needs its own camera
        return;
    }
    const float k = desk_kpx(u), top = (float)uu(40);
#if RADAR_TUBE
    enum { WORDS = 32 };
    box_t said[WORDS];                                 // the words there are: at a far range the planes stand close
    int ns = 0;
#endif
    for (int i = 0; i < u->snap.n; i++) {
        const plane_t *p = &u->snap.p[i];
        if (!p->icao) continue;
        float x, y;
        plane_now(&u->snap, p, u->now, &x, &y);
        const float sx = (float)G.hx + x * k, sy = (float)G.hy - y * k;
        const uint32_t col = alt_colour(u, p);
        for (int t = 0; t < p->tn; t++) {
            const float tx = (float)G.hx + (float)p->tx[t] * 0.01f * k, ty = (float)G.hy - (float)p->ty[t] * 0.01f * k;
            if (ty < top || tx < -4 || tx > BW + 4 || ty > BH + 4) continue;
            gfx_disc(cv, tx, ty, 1.3f * BS, col, al(0.15f + 0.5f * (float)t / (float)p->tn));
        }
        if (sx < -20 || sx > BW + 20 || sy < top || sy > BH + 20) continue;
        silhouette(cv, p->kind, sx, sy, p->track, 8.0f * BS / 9.0f * 1.3f, C_BG0, 216);   // a dark rim round it
        silhouette(cv, p->kind, sx, sy, p->track, 8.0f * BS / 9.0f, col, 255);
        char h[12], s[24];
        fmt_alt(u, p, h, sizeof h, 1);
        if (p->flight[0]) snprintf(s, sizeof s, "%s %s", p->flight, h);
        else snprintf(s, sizeof s, "%06X %s", (unsigned)p->icao, h);
        const int w = tw(&FONT_LABEL, s, 0);
        const box_t right = { (int)sx + uu(11), (int)sy - uu(18), w, uu(14) }, left = { (int)sx - uu(11) - w, (int)sy - uu(18), w, uu(14) };
        const box_t *at = free_box(u, &right) ? &right : free_box(u, &left) ? &left : NULL;   // the words where the windows leave room
#if RADAR_TUBE
        for (int side = 0; side < 2; side++) {         // and no other plane's words are
            const box_t *b = side ? &left : &right;
            int clear = ns < WORDS && free_box(u, b);
            for (int j = 0; j < ns && clear; j++) {
                clear = !overlaps(b, &said[j]);
            }
            at = clear ? b : NULL;
            if (at) {
                said[ns++] = *at;
                break;
            }
        }
#endif
        if (at) txt(cv, &FONT_LABEL, s, (float)at->x, (float)(at->y + uu(11)), ink2(), 255, T_LEFT, T_SHADOW);
    }
}

/* --- the top line: home in capitals as the radar has it, the board's own words, the switch, the clock, the WiFi, the
 * gear. SET YOUR HOME a lit button: it is to be pressed --- */
/* home's distance from the camera: a plane or a ship there is drawn as on the flat map, nearer bigger */
static float pic_home_w(const bigcam_t *c)
{
    float hx, hy, w;
    return cam_put(c, 0.0f, cam_ground(c, 0.0f, 0.0f), 0.0f, &hx, &hy, &w) ? w : 13.5f;
}

static float det3(const float a[3][3])
{
    return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) +
           a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
}

/* where the camera stands in the scene: the point its matrix takes to x = y = w = 0 (Cramer's rule on those rows) */
static int cam_eye(const bigcam_t *c, float *eye)
{
    const float *m = c->m;
    const float a[3][3] = { { m[0], m[4], m[8] }, { m[1], m[5], m[9] }, { m[3], m[7], m[11] } };
    const float b[3] = { -m[12], -m[13], -m[15] };
    const float d = det3(a);
    if (fabsf(d) < 1e-9f) {
        return 0;
    }
    for (int k = 0; k < 3; k++) {
        float t[3][3];
        memcpy(t, a, sizeof t);
        for (int r = 0; r < 3; r++) {
            t[r][k] = b[r];
        }
        eye[k] = det3(t) / d;
    }
    return 1;
}

/* hidden from the camera by the ground between: the line from the point to the camera's eye walked over the ground's
 * grid, and a hill standing clear above it hides the point. the grid is coarse (some 3 km a step at the site's zoom 11),
 * its hills lower and rounder than the picture's: the walk starts half a step out, past the shore the point lies by,
 * and it ends where the line is above the highest hill (top) or past the map */
static int cam_hidden(const bigcam_t *c, const float *eye, float x, float y, float z, float top)
{
    const float dx = eye[0] - x, dy = eye[1] - y, dz = eye[2] - z, run = sqrtf(dx * dx + dz * dz);
    const float side = (float)(c->n - 1) * c->step;
    if (run < 1e-3f || dy <= 0.0f) {
        return 0;
    }
    for (float r = c->step * 0.5f; r < run; r += c->step * 0.25f) {
        const float t = r / run, ly = y + dy * t, qx = x + dx * t, qz = z + dz * t;
        if (ly > top || qx < c->x0 || qx > c->x0 + side || qz < c->z0 || qz > c->z0 + side) {
            return 0;
        }
        if (cam_ground(c, qx, qz) > ly + 0.04f) {
            return 1;
        }
    }
    return 0;
}

/* a ship's mark's three corners: its bow out front, its stern's two back, m its size */
static void ship_corners(float x, float y, float a, float m, float *p)
{
    const float fx = sinf(a), fy = -cosf(a), rx = cosf(a), ry = sinf(a);
    p[0] = x + fx * 6.5f * m;
    p[1] = y + fy * 6.5f * m;
    p[2] = x - fx * 4.5f * m + rx * 3.4f * m;
    p[3] = y - fy * 4.5f * m + ry * 3.4f * m;
    p[4] = x - fx * 4.5f * m - rx * 3.4f * m;
    p[5] = y - fy * 4.5f * m - ry * 3.4f * m;
}

static void ship_outline(canvas_t *cv, const float *p, float lw, uint32_t col, int alpha)
{
    for (int i = 0; i < 3; i++) {
        const int j = (i + 1) % 3;
        gfx_line(cv, p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1], lw, col, alpha);
    }
}

/* a ship's mark's colour, as SHIPS has them: what it carries, or a call for help */
static uint32_t mark_col(int c)
{
    return c == 4 ? C_ALARM : c == 1 ? C_LOW : c == 2 ? C_PRIM : c == 3 ? C_FOCUS : C_DIM;
}

#if DESK_SQUARE
/* once a second, for the background to draw: the ships round where SHIPS looks, out to the range, their numbers
 * and their marks on its scope, north up; and over the picture the same ships where the picture has them, from its
 * camera and not behind its hills, the farthest first. no buoys */
static void ships_frame(ui_t *u)
{
    bigdesk_t *b = &u->big;
    b->ships_here = 0;
    b->nship = 0;
    b->nmove = 0;
    b->nsm = 0;
    b->npm = 0;
    const sea_t *s = sea_here(u);
    const bigcam_t *c = b->pic ? s_cam : NULL;
    const sea_t *under = c ? sea_under(u) : NULL;      // the picture's: SHIPS looking round home, its answer not old
    const float side = c ? (float)(c->n - 1) * c->step : 0.0f, home_w = c ? pic_home_w(c) : 1.0f, sea = 0.004f;
    const float sk = (float)G.dr / fmaxf(b->range, 1.0f);
    float eye[3] = { 0.0f, 0.0f, 0.0f }, ox = 0.0f, oy = 0.0f, pw[SEA_MAX], dmin = -1.0f;
    const int seen = under && cam_eye(c, eye);
    if (under) {
        geo_offset(u->cfg.lat, u->cfg.lon, under->home_lat, under->home_lon, &ox, &oy);   // the vague point asked, moved home
    }
    for (int i = 0; s && i < s->n && i < SEA_MAX; i++) {
        const vessel_t *v = &s->v[i];
        if (!v->mmsi || v->kind == SEAK_ATON) {
            continue;
        }
        float e, n;
        vessel_now(s, v, u->now, &e, &n);
        const float hd = vessel_head(v);
        const int go = vessel_moving(v);
        const uint8_t col = (uint8_t)(v->kind == SEAK_SAR || ((v->has & SEA_NAV) && v->nav == 14) ? 4 : sea_class(v));
        if (under == s) {                              // where the picture has it: on the sea, the map's 0
            const float x = (e + ox) * c->per_km, z = -(n + oy) * c->per_km, tr = (hd < 0.0f ? 0.0f : hd) * D2R;
            float sx, sy, w, hx, hy, hw;
            if (x > c->x0 && x < c->x0 + side && z > c->z0 && z < c->z0 + side && !(seen && cam_hidden(c, eye, x, sea, z, s_top)) &&
                cam_put(c, x, sea, z, &sx, &sy, &w) && cam_put(c, x + sinf(tr) * 0.3f, sea, z - cosf(tr) * 0.3f, &hx, &hy, &hw)) {
                bigmark_t *m = &b->pm[b->npm];
                m->x = sx;
                m->y = sy;
                m->a = hd < 0.0f ? -1.0f : atan2f(hx - sx, -(hy - sy));   // its bow as the glass shows it, 0 up, clockwise
                m->k = clampf(home_w / w, 0.6f, 1.7f); // nearer, bigger: 1 at home's distance
                m->col = col;
                m->moving = (uint8_t)go;
                m->sog = (uint8_t)(v->sog10 > 255u ? 255u : v->sog10);
                pw[b->npm++] = w;
            }
        }
        const float d = sqrtf(e * e + n * n);
        if (d > b->range) {
            continue;
        }
        b->nship++;
        b->nmove += go ? 1 : 0;
        if (dmin < 0.0f || d < dmin) {
            dmin = d;
        }
        bigmark_t *m = &b->sm[b->nsm++];               // on SHIPS' scope
        m->x = (float)G.dx[W_SHIPS] + e * sk;
        m->y = (float)G.dy[W_SHIPS] - n * sk;
        m->a = hd < 0.0f ? -1.0f : hd * D2R;
        m->k = 1.0f;
        m->col = col;
        m->moving = (uint8_t)go;
        m->sog = 0;
    }
    for (int a = 1; a < b->npm; a++) {                 // the farthest first: the near ones over them
        for (int j = a; j > 0 && pw[j - 1] < pw[j]; j--) {
            const bigmark_t tm = b->pm[j];
            const float tw = pw[j];
            b->pm[j] = b->pm[j - 1];
            pw[j] = pw[j - 1];
            b->pm[j - 1] = tm;
            pw[j - 1] = tw;
        }
    }
    b->ships_here = s && s->updated ? 1 : 0;
    if (dmin >= 0.0f) {
        dist_text(u, dmin, b->ship_d, sizeof b->ship_d);
    }
}
#endif

/* the ships on the picture, where the browser's camera sees them: on the sea, the map's 0, as the site sets them on it;
 * the farthest first, and under the planes. SHIPS' mark in what it carries' colour, its bow where the picture shows it
 * heading, nearer bigger: filled with a wake behind it under way, an outline a size smaller standing, a ring when it has
 * said neither its heading nor a course; dark round it, so it reads on the lit town as on the night's sea. no names, no
 * buoys, none a hill hides from the camera. Open Waters is asked round home made vague (main.c): the table's km from
 * there are moved to the picture's home */
static void d_pic_ships(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    for (int o = 0; o < b->npm; o++) {
        const bigmark_t *m = &b->pm[o];
        const float k = m->k * BS, x = m->x, y = m->y;
        if (!gfx_touches(cv, (int)(y - 34.0f * k), (int)(y + 34.0f * k))) {   // its wake, the longest, ends 32 k behind it
            continue;
        }
        const uint32_t col = mark_col(m->col);
        if (m->a < 0.0f) {
            gfx_ring(cv, x, y, 3.0f * k, 3.2f * BS, C_BG0, al(0.6f));
            gfx_ring(cv, x, y, 3.0f * k, 1.2f * BS, col, al(0.92f));
            continue;
        }
        float p[6];
        if (m->moving) {
            const float a = m->a, fx = sinf(a), fy = -cosf(a);
            const float wake = fminf(8.0f + (float)m->sog * 0.1f, 26.0f) * k;   // longer the faster, to 18 kn
            const float wx = x - fx * 6.0f * k, wy = y - fy * 6.0f * k;   // from behind its dark edge
            const uint32_t foam = mixc(col, C_FOCUS, 0.5f);
            gfx_line(cv, wx, wy, wx - fx * wake * 0.5f, wy - fy * wake * 0.5f, 1.6f * BS, foam, al(0.6f));
            gfx_line(cv, wx - fx * wake * 0.5f, wy - fy * wake * 0.5f, wx - fx * wake, wy - fy * wake, 1.2f * BS, foam, al(0.25f));
            ship_corners(x, y, a, k * 1.35f, p);
            gfx_tri(cv, p[0], p[1], p[2], p[3], p[4], p[5], C_BG0, al(0.66f));
            ship_corners(x, y, a, k, p);
            gfx_tri(cv, p[0], p[1], p[2], p[3], p[4], p[5], mixc(col, C_FOCUS, 0.24f), 255);
        } else {
            ship_corners(x, y, m->a, k * 0.8f, p);
            ship_outline(cv, p, 3.2f * BS, C_BG0, al(0.55f));
            ship_outline(cv, p, 1.2f * BS, col, al(0.92f));
        }
    }
}

/* how much the picture's camera shortens the ground down the glass against across it, round home: 1 from above, some
 * 0.35 from the desk's low view (the site's DESK_VIEW, 20 degrees up). the ways east and north take at the glass's
 * middle, the area they span over the square of their widths across, for a camera that does not lean, whichever way it
 * faces: of the matrix alone, the rest cancels */
static float cam_squash(const bigcam_t *c)
{
    const float *m = c->m, l2 = m[0] * m[0] + m[8] * m[8];
    return l2 > 1e-12f ? clampf((float)BH / (float)BW * fabsf(m[0] * m[9] - m[1] * m[8]) / l2, 0.1f, 1.0f) : 1.0f;
}

/* a plane's axes on the glass, for silhouette_on: drawn as from above, turned and then shortened down the glass as the
 * picture's camera shortens the ground (k, cam_squash), but to SQUASH at most, its nose on the way the glass has it head
 * (f: the pixels to 0.3 of the scene's units ahead of it). drawn flat as from above and only turned, a plane heading
 * across the desk's low view had its wings up and down the glass: it flew on its side */
#define SQUASH 0.55f
static void plane_axes(float ax[4], float fx, float fy, float k)
{
    const float q = fmaxf(k, SQUASH), a = q * fx, b = -fy, h = hypotf(a, b), ih = h > 1e-4f ? 1.0f / h : 0.0f;
    const float s = a * ih, c = h > 1e-4f ? b * ih : 1.0f;   // its heading turned so, that shortened it lies on f
    ax[0] = c;
    ax[1] = q * s;
    ax[2] = -s;
    ax[3] = q * c;
}

/* once a frame, for the moving layer's bands to draw: each plane where the picture's camera has it, the ground under it,
 * where it heads, its size and colour, the farthest first; then its words, in that order, beside it where they are
 * clear of the windows, the keys and the owl (and on the tube of the words before them): none under a window's glass */
static void planes_frame(ui_t *u)
{
    bigdesk_t *b = &u->big;
    const bigcam_t *c = s_cam;
    b->npl = 0;
    if (!b->pic || !c) {
        return;
    }
    const float side = (float)(c->n - 1) * c->step, home_w = pic_home_w(c), squash = cam_squash(c);
    float pw[SKY_MAX];
    for (int i = 0; i < u->snap.n && i < SKY_MAX; i++) {
        const plane_t *p = &u->snap.p[i];
        if (!p->icao) {
            continue;
        }
        float e, nn;
        plane_now(&u->snap, p, u->now, &e, &nn);
        const float x = e * c->per_km, z = -nn * c->per_km;   // km into the scene's units; the air's heights as they are
        const int over = x > c->x0 && x < c->x0 + side && z > c->z0 && z < c->z0 + side;   // over the map
        const float g = cam_ground(c, x, z);
        const float y = p->ground ? g + 0.004f : fmaxf(shown_km((float)p->alt * 0.0003048f), g + 0.02f);
        const float tr = p->track * D2R, ts = sinf(tr), tc = cosf(tr);
        float sx, sy, w, bx, by, bw, hx, hy, hw;
        if (!cam_put(c, x, y, z, &sx, &sy, &w) || !cam_put(c, x, g, z, &bx, &by, &bw) ||
            !cam_put(c, x + ts * 0.3f, y, z - tc * 0.3f, &hx, &hy, &hw)) {
            continue;
        }
        bigplane_t *q = &b->pl[b->npl];
        q->x = sx;
        q->y = sy;
        q->gx = bx;
        q->gy = by;
        plane_axes(q->ax, hx - sx, hy - sy, squash);   // its nose and its wings, as the glass shows them
        q->k = clampf(home_w / w, 0.6f, 1.7f);       // nearer, bigger: 1 at home's distance
        q->col = alt_colour(u, p);
        q->kind = p->kind;
        q->over = (uint8_t)over;
        q->words_on = 0;
        char h[12];
        fmt_alt(u, p, h, sizeof h, 1);
        if (p->flight[0]) {
            snprintf(q->words, sizeof q->words, "%s %s", p->flight, h);
        } else {
            snprintf(q->words, sizeof q->words, "%06X %s", (unsigned)p->icao, h);
        }
        pw[b->npl++] = w;
    }
    for (int a = 1; a < b->npl; a++) {                 // the farthest first: the near ones over them
        for (int j = a; j > 0 && pw[j - 1] < pw[j]; j--) {
            const bigplane_t tq = b->pl[j];
            const float tw0 = pw[j];
            b->pl[j] = b->pl[j - 1];
            pw[j] = pw[j - 1];
            b->pl[j - 1] = tq;
            pw[j - 1] = tw0;
        }
    }
#if RADAR_TUBE
    enum { WORDS = 32 };
    box_t said[WORDS];
    int ns = 0;
#endif
    for (int o = 0; o < b->npl; o++) {
        bigplane_t *q = &b->pl[o];
        const int w = tw(&FONT_LABEL, q->words, 0), sx = (int)q->x, sy = (int)q->y;
        const box_t right = { sx + uu(11), sy - uu(18), w, uu(14) }, left = { sx - uu(11) - w, sy - uu(18), w, uu(14) };
        const box_t *at = NULL;
        int under = 0;                                 // under a window's glass: seen pale, its words not there
        for (int k = 0; k < WINS && !b->bare; k++) {
            under |= sx >= G.win[k].x && sx < G.win[k].x + G.win[k].w && sy >= G.win[k].y && sy < G.win[k].y + G.win[k].h;
        }
#if !RADAR_TUBE
        if (!under) {
            at = free_box(u, &right) ? &right : free_box(u, &left) ? &left : NULL;
        }
#else
        for (int sd = 0; sd < 2 && !at && !under; sd++) {
            const box_t *box = sd ? &left : &right;
            int clear = ns < WORDS && free_box(u, box);
            for (int j = 0; j < ns && clear; j++) {
                clear = !overlaps(box, &said[j]);
            }
            if (clear) {
                at = box;
                said[ns++] = *box;
            }
        }
#endif
        // the rows it touches: its silhouette's dark edge at the biggest (ui_scope.c: 11.5 a size, 2 rows round it), the
        // ground's dot, and its words as txt has them (their top line, their height, 2 rows round them)
        const float r = 13.3f * q->k * BS + 3.0f;
        float x0 = q->x - r, x1 = q->x + r, y0 = q->y - r, y1 = q->y + r;
        if (q->over) {
            x0 = fminf(x0, q->gx - 3.0f * BS - 2.0f);
            x1 = fmaxf(x1, q->gx + 3.0f * BS + 2.0f);
            y0 = fminf(y0, q->gy - 3.0f * BS - 2.0f);
            y1 = fmaxf(y1, q->gy + 3.0f * BS + 2.0f);
        }
        if (at) {
            const int ty = (int)lroundf((float)(at->y + uu(11))) - FONT_LABEL.ascent;
            q->words_on = 1;
            q->lx = at->x;
            q->ly = at->y;
            x0 = fminf(x0, (float)(at->x - 2));
            x1 = fmaxf(x1, (float)(at->x + w + 2));
            y0 = fminf(y0, (float)(ty - 2));
            y1 = fmaxf(y1, (float)(ty + FONT_LABEL.line_h + 2));
        }
        q->x0 = (int)clampf(floorf(x0), -30000.0f, 30000.0f);
        q->x1 = (int)clampf(ceilf(x1), -30000.0f, 30000.0f);
        q->y0 = (int)clampf(floorf(y0), -30000.0f, 30000.0f);
        q->y1 = (int)clampf(ceilf(y1), -30000.0f, 30000.0f);
    }
}

/* the planes on the picture, where the browser's camera sees them: each over its place on the ground, a line down to
 * it as on the site, the farthest first. all the radar has, as the flat map shows them: past the picture's map (its
 * ground's grid) a plane stands in the sky with no line down, there is no ground under it there */
static void d_pic_planes(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    for (int o = 0; o < b->npl; o++) {                 // from planes_frame, each in the rows it touches
        const bigplane_t *q = &b->pl[o];
        if (!gfx_touches(cv, q->y0, q->y1)) {
            continue;
        }
        if (q->over) {
            gfx_line(cv, q->gx, q->gy, q->x, q->y, 1.0f * BS, q->col, al(0.45f));
            gfx_disc(cv, q->gx, q->gy, 1.6f * BS, q->col, al(0.6f));
        }
        silhouette_on(cv, q->kind, q->x, q->y, q->ax, 0.0f, 8.0f * BS / 9.0f * 1.3f * q->k, C_BG0, 216);
        silhouette_on(cv, q->kind, q->x, q->y, q->ax, 0.0f, 8.0f * BS / 9.0f * q->k, q->col, 255);
        if (q->words_on) {
            txt(cv, &FONT_LABEL, q->words, (float)q->lx, (float)(q->ly + uu(11)), ink2(), 255, T_LEFT, T_SHADOW);
        }
    }
}

static box_t place_box(const ui_t *u)
{
    if (u->big.home_hint) return (box_t){ uu(8), uu(6), tw(&FONT_SMALL, u->big.place, T_SPACED) + uu(16), uu(30) };
    return (box_t){ uu(10), uu(6), tw(&FONT_MEDIUM, u->big.place, 0), uu(30) };
}

static void look_row(int y, int *xa, int *xb)          /* the switch's row y between its round corners */
{
    const int x0 = G.look[0].x, x1 = G.look[BIGLS - 1].x + G.look[BIGLS - 1].w, y0 = G.look[0].y, y1 = y0 + G.look[0].h;
    const float R = (float)KEY_R, ry = (float)(y - y0), ty = (float)(y1 - 1 - y);
    const float c = ry < R ? R - ry : ty < R ? R - ty : 0.0f;
    if (c <= 0.0f) {
        return;
    }
    const int in = (int)lroundf(R - sqrtf(fmaxf((R + 0.5f) * (R + 0.5f) - c * c, 0.0f)));
    if (in > 0) {
        *xa = imx(*xa, x0 + in);
        *xb = imn(*xb, x1 - in);
    }
}

static void look_fill(canvas_t *cv, int x, int y, int w, int h, uint32_t c, int a)
{
    for (int yy = y; yy < y + h; yy++) {
        int xa = x, xb = x + w;
        look_row(yy, &xa, &xb);
        fill(cv, xa, yy, xb - xa, 1, c, a);
    }
}

/* day or night where the clock is, as the site's map has it at its top right: AUTO, the sun, the sun on the horizon,
 * the moon in one row on one key, its corners round; the one picked filled and underlined,
 * and in AUTO the one the sun makes now marked with a line round it */
static void d_look(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const box_t *b0 = &G.look[0];
    const int x0 = b0->x, x1 = G.look[BIGLS - 1].x + G.look[BIGLS - 1].w, y0 = b0->y, y1 = b0->y + b0->h;
    if (!gfx_touches(cv, y0, y1)) return;
    const box_t *mq = &G.look[BIGL_NIGHT];              // the moon's bite: the plate's own paint shows through it
    const float bx = (float)mq->x + (float)mq->w / 2.0f - 0.5f + (float)uu(3.4f), by = (float)mq->y + (float)mq->h / 2.0f - (float)uu(1) - 0.5f - (float)uu(2.2f);
    const uint32_t paint = big_round_glass(cv, x0, y0, x1 - x0, y1 - y0, KEY_R, 0, bx, by, 256u);
    for (int k = 0; k < BIGLS; k++) {
        const box_t *q = &G.look[k];
        const int on = b->look == k;
        if (on) {
            look_fill(cv, q->x, q->y, q->w, q->h, C_PRIM, 61);
            look_fill(cv, q->x, q->y + q->h - uu(2), q->w, uu(2), C_PRIM, 255);
        }
        if (b->look == BIGL_AUTO && k == b->phase) {
            const box_t r = { q->x + 2, q->y + 2, q->w - 4, q->h - 4 };
            rect_line(cv, &r, C_PRIM, 191);
        }
        if (k) fill(cv, q->x, q->y, 1, q->h, C_PRIM, 77);
        const float cx = (float)q->x + (float)q->w / 2.0f - 0.5f, cy = (float)q->y + (float)q->h / 2.0f - (float)uu(1) - 0.5f;
        const int a = on ? 255 : 179;
        if (k == BIGL_AUTO) txt(cv, &FONT_TINY, "AUTO", cx + 0.5f, cy + (float)uu(4.5f), on ? C_FOCUS : C_DIM, a, T_CENTRE, T_BOLD);
        else if (k == BIGL_DAY) {                      // the sun, as the site's icon
            gfx_disc(cv, cx, cy, (float)uu(4), SUN_C, a);
            for (int r = 0; r < 8; r++) {
                const float t = (float)r * 0.785398f;
                gfx_line(cv, cx + cosf(t) * uu(6.5f), cy + sinf(t) * uu(6.5f), cx + cosf(t) * uu(8.5f), cy + sinf(t) * uu(8.5f), lw(1.5f), SUN_C, a);
            }
        } else if (k == BIGL_EVENING) {                // the sun on the horizon, its rays up
            const float hy = cy + (float)uu(3), r = (float)uu(4.5f);
            float q2[24];
            for (int i = 0; i < 12; i++) {             // its top half
                const float t = 3.14159265f + (float)i / 11.0f * 3.14159265f;
                q2[2 * i] = cx + cosf(t) * r;
                q2[2 * i + 1] = hy + sinf(t) * r;
            }
            gfx_poly(cv, q2, 12, DUSK, a);
            static const float RAY[5] = { -90, -135, -45, -170, -10 };
            for (int i = 0; i < 5; i++) {
                const float t = RAY[i] * D2R;
                gfx_line(cv, cx + cosf(t) * uu(7), hy + sinf(t) * uu(7), cx + cosf(t) * uu(9), hy + sinf(t) * uu(9), lw(1.5f), DUSK, a);
            }
            gfx_line(cv, cx - (float)uu(10), hy + (float)uu(1), cx + (float)uu(10), hy + (float)uu(1), lw(1.5f), DUSK, a);
        } else {                                       // the moon: a disc with a disc taken out of it
            gfx_disc(cv, cx, cy, (float)uu(6), C_FOCUS, a);
            gfx_disc(cv, cx + (float)uu(3.4f), cy - (float)uu(2.2f), (float)uu(5.4f), on ? blend(paint, C_PRIM, 61) & 0xFFFFFFu : paint, 255);
        }
    }
}

static void d_top(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    if (!gfx_touches(cv, 0, uu(44))) return;
    const box_t pb = place_box(u);
    if (b->home_hint) chip(cv, &pb, b->place, 1, 256u, 0);
    else txt(cv, &FONT_MEDIUM, b->place, (float)pb.x, (float)uu(28), ink2(), 255, T_LEFT, T_SHADOW);
    gear(cv, &G.gear);
    if (!b->pic) {                                     // over a picture no switch: it lights the desk's own map only
        d_look(u, cv);
    }
    // the board's own words on the place's baseline, the version and the board, the slash quieter; over a picture none,
    // the place and the clock are enough on it. the time up and the bytes in and out are ABOUT's
    float x = (float)(pb.x + pb.w + (b->home_hint ? uu(14) : uu(18)));
    const float y = (float)uu(28);
    const int fits = (float)(tw(&FONT_SMALL, b->words[0], 0) + tw(&FONT_SMALL, " / ", 0) + tw(&FONT_SMALL, b->words[1], 0)) <=
                     (float)(G.owlbox.x - uu(8)) - x;   // a long place leaves them no room before the owl: none then
    for (int k = 0; k < 2 && !b->pic && fits; k++) {
        if (k) x += (float)txt(cv, &FONT_SMALL, " / ", x, y, C_QUIET, 153, T_LEFT, T_SHADOW);
        x += (float)txt(cv, &FONT_SMALL, b->words[k], x, y, C_DIM, 255, T_LEFT, T_SHADOW);
    }
    const int gx = BW - uu(44);
    for (int k = 0; k < 4; k++) {                      // the WiFi's bars
        const int on = k < b->bars;
        fill(cv, gx - uu(30) + k * uu(6), uu(28) - (k + 1) * uu(4), uu(4), (k + 1) * uu(4), on ? icon_ink() : C_QUIET, on ? 255 : 128);
    }
    // the clock in the width the switch was laid out for: the UTC it says till the weather has home's zone goes on the
    // date's line, in the year's place (on the clock's it ran into AUTO)
    char t[8], d[sizeof b->date + 4];
    const int utc = strstr(b->clock, "UTC") != NULL;
    snprintf(t, sizeof t, "%.5s", b->clock);
    if (utc) {
        snprintf(d, sizeof d, "UTC %s", b->date);
        char *yr = strrchr(d, ' ');
        if (yr > d + 3) {
            *yr = 0;
        }
    } else {
        snprintf(d, sizeof d, "%s", b->date);
    }
    txt(cv, &FONT_MEDIUM, t, (float)(gx - uu(38)), (float)uu(23), ink2(), 255, T_RIGHT, T_SHADOW);
    if (d[0]) txt(cv, &FONT_TINY, d, (float)(gx - uu(38)), (float)uu(37), C_DIM, 255, T_RIGHT, T_SHADOW);
}

/* --- the windows --- */
static void window_title(canvas_t *cv, int k, const char *state, uint32_t sc, const inks_t *ik)
{
    const box_t *w = &G.win[k];
    const int x = w->x + uu(14), y = w->y + uu(22);     // no tag before the name: a bar there reads as I
    const int nw = txt(cv, &FONT_SMALL, WIN_NAME[k], (float)x, (float)y, ik->name, 255, T_LEFT, T_SPACED);
    // the state at the right, on the line its source keeps at the foot (src_chip): the name and the state read as one
    // header, not as a name with words run on after it into the column beside the picture
    const int right = w->x + w->w - uu(14), sx = x + nw + uu(8), room = right - sx;
    sc = sc == C_FOCUS ? ik->value : day_ink(ik, sc);   // a state that is well: the values' ink. a trouble keeps its colour
    char s[32];
    snprintf(s, sizeof s, "%s", state);
    char *sp;
    while (tw(&FONT_SMALL, s, T_SPACED) > room && (sp = strrchr(s, ' ')) != NULL) *sp = 0;   // the last words go when they do not fit
    if (s[0] && tw(&FONT_SMALL, s, T_SPACED) <= room) txt(cv, &FONT_SMALL, s, (float)right, (float)y, sc, 255, T_RIGHT, T_SPACED);
}

static void src_chip(canvas_t *cv, int k, const char *s, const inks_t *ik)   /* where the window's data comes from: quiet words at its foot */
{
    const box_t *w = &G.win[k];
    const int right = w->x + w->w - uu(14);           // the round corner is clear of it; the header's state ends here too
    txt(cv, &FONT_TINY, s, (float)right, (float)(w->y + w->h - uu(12)), ik->label, 255, T_RIGHT, T_SPACED);
}

/* a name over its number, three, in the column beside window w's round. a name spaced out as the rest where it fits the
 * column, else close (WIND MPH and PRESSURE ran into WEATHER's edge) */
static void rows3(canvas_t *cv, int w, const char *const k[3], const char *const v[3], const inks_t *ik)
{
    const int x = G.dx[w] + G.dr + uu(14), room = G.win[w].x + G.win[w].w - uu(8) - x;
    int y = G.win[w].y + uu(62);
    for (int i = 0; i < 3; i++, y += uu(38)) {
        txt(cv, &FONT_TINY, k[i], (float)x, (float)y, ik->label, 255, T_LEFT, tw(&FONT_TINY, k[i], T_SPACED) <= room ? T_SPACED : 0);
        txt(cv, &FONT_SMALL, v[i], (float)x, (float)(y + uu(18)), ik->value, 255, T_LEFT, 0);
    }
}

static void d_radar(const ui_t *u, canvas_t *cv, const inks_t *ik)
{
    const bigdesk_t *b = &u->big;
    const box_t *w = &G.win[W_RADAR];
    const float x = (float)G.dx[W_RADAR], y = (float)G.dy[W_RADAR], r = (float)G.sr;
    gfx_disc(cv, x, y, r, ik->day ? DAY_SKY : C_GLASS, ik->day ? DAY_LENS : 115);   // by day the day's sky, its lines dark
    gfx_ring(cv, x, y, r, lw(1.5f), ik->line, 204);
    dash_ring(cv, x, y, r / 3.0f, (float)uu(2), (float)uu(4), ik->quiet, 179);
    dash_ring(cv, x, y, r * 2.0f / 3.0f, (float)uu(2), (float)uu(4), ik->quiet, 179);
    for (int d = 0; d < 360; d += 30) {
        const float r0 = r + (float)uu(2), r1 = r + (float)uu(d % 90 == 0 ? 7.0f : 4.0f), s = sinf((float)d * D2R), c = cosf((float)d * D2R);
        gfx_line(cv, x + s * r0, y - c * r0, x + s * r1, y - c * r1, 1.0f, ik->line, 204);
    }
    txt(cv, &FONT_SMALL, "N", x + 0.5f, y - r - (float)uu(9), ik->value, 255, T_CENTRE, 0);
    const float nx = x + r + (float)uu(12);
    float ny = (float)(w->y + uu(62));
    txt(cv, &FONT_TINY, "NEAREST", nx, ny, ik->label, 255, T_LEFT, T_SPACED);
    ny += (float)uu(20);
    for (int n = 0; n < b->nn; n++, ny += (float)uu(38)) {
        txt(cv, &FONT_SMALL, b->near_f[n], nx, ny, ik->value, 255, T_LEFT, 0);
        txt(cv, &FONT_SMALL, b->near_d[n], nx, ny + (float)uu(16), day_ink(ik, b->near_c[n]), 255, T_LEFT, 0);
    }
}

static float hour_a(float h) { return (h / 24.0f * 360.0f + 180.0f); }   /* degrees, 0 h at the foot, clockwise */

static float loop_r(const bigdesk_t *b, float t10)     /* colder in, warmer out */
{
    const float span = b->hi10 > b->lo10 ? (float)(b->hi10 - b->lo10) : 1.0f;
    return (float)G.dr * (0.38f + (t10 - (float)b->lo10) / span * 0.36f);
}

/* the weather's 24 hours round a dial, as the site's window has them: midnight at the foot, noon at the top, the day's
 * light on the ring, the temperature as a loop that goes out when it is warmer, now as a hand */
/* an hour of the dial's ring, its ends cut square as the mock's: one convex polygon, the outer edge in three chords,
 * the inner in one (an hour's inner edge bows less than half a pixel) */
static void ring_piece(canvas_t *cv, float x, float y, float r, float w, float d0, float d1, uint32_t c, int a)
{
    float xy[12];
    const float ro = r + w * 0.5f, ri = r - w * 0.5f;
    for (int i = 0; i < 4; i++) {
        const float a = (d0 + (d1 - d0) * (float)i / 3.0f) * D2R;
        xy[2 * i] = x + sinf(a) * ro;
        xy[2 * i + 1] = y - cosf(a) * ro;
    }
    xy[8] = x + sinf(d1 * D2R) * ri;
    xy[9] = y - cosf(d1 * D2R) * ri;
    xy[10] = x + sinf(d0 * D2R) * ri;
    xy[11] = y - cosf(d0 * D2R) * ri;
    gfx_poly(cv, xy, 6, c, a);
}

/* halfway between two ways, unit vectors: where the joint of their pieces is cut */
static void half_way(const float *a, const float *b, float *o)
{
    const float x = a[0] + b[0], y = a[1] + b[1], l = sqrtf(x * x + y * y);
    o[0] = l < 1e-4f ? b[0] : x / l;
    o[1] = l < 1e-4f ? b[1] : y / l;
}

/* a closed line through n points (xy pairs), its pieces cut where they meet, halfway between their ways, so every pixel
 * round a joint is one piece's (ui_desk.c glow_poly). with round ends each joint's edge was laid twice, and the
 * temperature's loop came out rough */
#define LOOP_N 96
static void loop_line(canvas_t *cv, const float *p, int n, float w, uint32_t c)
{
    float u[2 * LOOP_N];                               // each piece's way: a unit vector, 0 0 if it has no length
    if (n < 3 || n > LOOP_N) {
        return;
    }
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        const float dx = p[2 * j] - p[2 * i], dy = p[2 * j + 1] - p[2 * i + 1], l = sqrtf(dx * dx + dy * dy);
        u[2 * i] = l > 1e-4f ? dx / l : 0.0f;
        u[2 * i + 1] = l > 1e-4f ? dy / l : 0.0f;
    }
    gfx_halo_t H;
    const float pw[1] = { w };
    const int pa[1] = { 255 };
    gfx_halo(&H, 1, pw, pa, 1);
    for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n, h = (i + n - 1) % n;
        if (u[2 * i] == 0.0f && u[2 * i + 1] == 0.0f) {
            continue;
        }
        float cut[4];
        half_way(u + 2 * h, u + 2 * i, cut);
        half_way(u + 2 * i, u + 2 * j, cut + 2);
        gfx_seg_halo(cv, p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1], &H, c, c, 0, 1, cut);
    }
}

/* the same scatter each frame for the ring's stars: they stand still */
static float wx_rnd(uint32_t v)
{
    v ^= v >> 16;
    v *= 0x7feb352du;
    v ^= v >> 15;
    v *= 0x846ca68bu;
    v ^= v >> 16;
    return (float)(v & 0xFFFFu) / 65535.0f;
}

/* a cloud on the ring, as the WEATHER page lays them (ui_weather.c cloud_puffs): five puffs along it at the angle a,
 * r out from the dial's middle, w wide, the middle one biggest; edge: its outline, darker and a pixel wider all round,
 * laid before every fill so neighbours run into one band */
static void wx_puffs(canvas_t *cv, float cx, float cy, float a, float r, float w, uint32_t c, int edge)
{
    static const float AT[5] = { -0.55f, -0.28f, 0.0f, 0.28f, 0.55f }, R[5] = { 0.17f, 0.23f, 0.29f, 0.24f, 0.18f };
    static const float OUT[5] = { 0.02f, 0.07f, 0.09f, 0.05f, 0.0f };   // out from the middle: a rounder top
    const float rx = sinf(a), ry = -cosf(a), x = cx + rx * r, y = cy + ry * r;
    const uint32_t ink = edge ? mixc(c, RGB(0, 0, 0), 0.27f) : c;
    for (int i = 0; i < 5; i++) {
        const float px = x - ry * AT[i] * w + rx * OUT[i] * w, py = y + rx * AT[i] * w + ry * OUT[i] * w;
        gfx_disc(cv, px, py, R[i] * w + (edge ? BS : 0.0f), ink, 255);
    }
}

static void moon_disc(canvas_t *cv, float cx, float cy, float r, float phase);

#define WX_RING uu(12)                                   /* the ring of sky: wide enough for its clouds */
static void d_weather(const ui_t *u, canvas_t *cv, const inks_t *ik)
{
    const bigdesk_t *b = &u->big;
    const float x = (float)G.dx[W_WEATHER], y = (float)G.dy[W_WEATHER], r = (float)G.dr, band = (float)WX_RING;
    if (!gfx_touches(cv, (int)(y - r - band), (int)(y + r + band))) {
        // its rows stand beside it, higher
    } else {
        if (ik->day) {                                 // by day its middle is the day's sky: the clouds white on it
            gfx_disc(cv, x, y, r - band * 0.5f, DAY_SKY, DAY_LENS);
        }
        for (int i = 0; i < 72; i++) {                 // the sky, a third of an hour a piece, each a little over the last: no seam
            const uint32_t c = b->sky ? wx_sky_colour((float)b->skye[i]) : mixc(C_BG0, C_QUIET, 0.35f);
            ring_piece(cv, x, y, r, band, hour_a((float)i / 3.0f), hour_a((float)(i + 1) / 3.0f) + 0.4f, c, 255);
        }
        gfx_ring(cv, x, y, r + band * 0.5f, 1.0f, ik->line, al(0.55f));   // its edges in the theme's line
        gfx_ring(cv, x, y, r - band * 0.5f, 1.0f, ik->line, al(0.4f));
        for (int i = 0; i < 72 && b->sky; i++) {       // the night's stars on it: two a piece where the sky is dark
            if (b->skye[i] > -9) {
                continue;
            }
            for (int s = 0; s < 2; s++) {
                const uint32_t q = (uint32_t)(i * 2 + s) * 2654435761u;
                const float a = hour_a(((float)i + wx_rnd(q)) / 3.0f) * D2R, rr = r + (wx_rnd(q + 1u) - 0.5f) * band * 0.75f;
                gfx_disc(cv, x + sinf(a) * rr, y - cosf(a) * rr, (0.5f + 0.5f * wx_rnd(q + 2u)) * BS, WHITE,
                         al(0.45f + 0.45f * wx_rnd(q + 3u)));
            }
        }
        if (b->has_wx) {
            for (int pass = 1; pass >= 0; pass--) {    // the clouds: every outline, then every fill
                for (int h = 0; h < 24; h++) {
                    if (b->cl[h] < 15) {
                        continue;
                    }
                    const int night = b->sky && b->skye[h * 3 + 1] < -3;
                    const uint32_t c = b->rain[h] ? (night ? RGB(62, 72, 96) : RGB(168, 178, 196)) : night ? RGB(74, 86, 114) : RGB(244, 248, 253);
                    wx_puffs(cv, x, y, hour_a((float)h + 0.5f) * D2R, r, band * (0.45f + 0.62f * (float)b->cl[h] / 100.0f), c, pass);
                }
            }
            for (int h = 0; h < 24; h++) {             // the rain under the ring, longer the more
                if (!b->rain[h]) {
                    continue;
                }
                const float a = hour_a((float)h + 0.5f) * D2R, mm = (float)b->rain[h] / 10.0f;
                const float r0 = r - band * 0.5f - (float)uu(2), r1 = r0 - clampf(3.0f + mm * 4.0f, 3.0f, 10.0f) * BS;
                gfx_line(cv, x + sinf(a) * r0, y - cosf(a) * r0, x + sinf(a) * r1, y - cosf(a) * r1, lw(1.6f), RAIN_C, 235);
            }
        }
        if (b->sky && b->set_h > b->rise_h) {          // the sun up and down: the low sun's colour across the ring
            const float hs[2] = { b->rise_h, b->set_h };
            for (int i = 0; i < 2; i++) {
                const float a = hour_a(hs[i]) * D2R, ri = r - band * 0.5f, ro = r + band * 0.5f;
                gfx_line(cv, x + sinf(a) * ri, y - cosf(a) * ri, x + sinf(a) * ro, y - cosf(a) * ro, lw(1.4f), DAWN_C, 230);
            }
        }
        for (int h = 0; h < 24; h += 6) {              // noon and midnight in words, six and eighteen a tick
            const float a = hour_a((float)h) * D2R, s = sinf(a), c = cosf(a), ri = r - band * 0.5f;
            if (h % 12 == 0) {
                char t[4];
                snprintf(t, sizeof t, "%02d", h);
                txt(cv, &FONT_TINY, t, x + s * (ri - (float)uu(9)) + 0.5f, y - c * (ri - (float)uu(9)) + (float)uu(4), ik->dim, 255, T_CENTRE, 0);
            } else {
                gfx_line(cv, x + s * (ri - (float)uu(1)), y - c * (ri - (float)uu(1)), x + s * (ri - (float)uu(6)), y - c * (ri - (float)uu(6)), 1.0f, ik->dim, 255);
            }
        }
        if (b->has_wx) {
            float xy[2 * LOOP_N];
            for (int k = 0; k < LOOP_N; k++) {         // the temperature's loop, a point every quarter of an hour
                const float h = (float)k * 24.0f / (float)LOOP_N;
                const int i0 = (int)h % 24, i1 = (i0 + 1) % 24;
                const float t = (float)b->t10[i0] + (float)(b->t10[i1] - b->t10[i0]) * (h - floorf(h));
                const float rr = loop_r(b, t), a = hour_a(h) * D2R;
                xy[2 * k] = x + sinf(a) * rr;
                xy[2 * k + 1] = y - cosf(a) * rr;
            }
            loop_line(cv, xy, LOOP_N, lw(1.5f), ik->focus);
            const int hh[2] = { b->lo_h, b->hi_h };
            const int16_t tt[2] = { b->lo10, b->hi10 };
            for (int i = 0; i < 2; i++) {              // the coldest and the warmest hour, as the site's dial says them
                const float a = hour_a((float)hh[i]) * D2R, rr = loop_r(b, (float)tt[i]), qx = x + sinf(a) * rr, qy = y - cosf(a) * rr;
                gfx_disc(cv, qx, qy, 2.2f * BS, ik->focus, 255);
                char t[8];
                deg_text(u, tt[i], t, sizeof t);
                const float lo = rr + (float)uu(12) > r - band * 0.5f - (float)uu(5) ? -(float)uu(11) : (float)uu(12);   // inside the loop when the ring is near
                txt(cv, &FONT_TINY, t, qx + sinf(a) * lo + 0.5f, qy - cosf(a) * lo + (float)uu(4), ik->focus, 255, T_CENTRE, 0);
            }
            wx_pic(cv, b->wx_kind, b->sky_el < -0.833f, x, y - (float)uu(17), (float)uu(18), 0.0f, 255);   // the weather now, as the page's middle
            txt(cv, &FONT_MEDIUM, b->now_t, x + 0.5f, y + (float)uu(8), ik->value, 255, T_CENTRE, 0);
        }
        txt(cv, &FONT_TINY, b->clock, x + 0.5f, y + (float)uu(26), ik->dim, 255, T_CENTRE, 0);
        if (b->sky) {                                  // the now hand, the same on every page; the sun or the moon at its tip
            const float a = hour_a(b->now_h) * D2R, s = sinf(a), c = cosf(a), tx = x + s * r, ty = y - c * r;
            gfx_line(cv, x + s * r * 0.42f, y - c * r * 0.42f, x + s * (r - band * 0.5f), y - c * (r - band * 0.5f), lw(1.5f), C_LOW, 255);
            gfx_disc(cv, tx, ty, 5.0f * BS, C_BG0, al(0.6f));
            if (b->sky_el > -0.833f) {
                gfx_disc(cv, tx, ty, 3.8f * BS, SUN_C, 255);
            } else {
                moon_disc(cv, tx, ty, 3.8f * BS, b->moon_ph);
            }
        }
    }
    const char *const k[3] = { "FEELS", b->has_wx ? b->wind_k : "WIND", b->has_wx ? b->pres_k : "PRESSURE" };
    const char *const v[3] = { b->has_wx ? b->feels : "--", b->has_wx ? b->wind : "--", b->has_wx ? b->pres : "--" };
    rows3(cv, W_WEATHER, k, v, ik);
}

/* the moon in its phase: a faint disc of earthshine, the lit part over it, its edge half an ellipse cos(phase) wide;
 * waxing lit on the right, as the board's moon_pic */
static void moon_disc(canvas_t *cv, float cx, float cy, float r, float phase)
{
    gfx_disc(cv, cx, cy, r, C_FOCUS, 41);
    const float k = cosf(phase * 6.2831853f), e = fmaxf(fabsf(k) * r, 0.01f);
    const int waxing = phase < 0.5f;
    for (int yy = (int)floorf(cy - r - 1); yy <= (int)ceilf(cy + r + 1); yy++) {
        uint32_t *row = gfx_row(cv, yy);
        if (!row) continue;
        for (int xx = (int)floorf(cx - r - 1); xx <= (int)ceilf(cx + r + 1); xx++) {
            if (xx < 0 || xx >= BW) continue;
            const float dx = (float)xx - cx, dy = (float)yy - cy, d = sqrtf(dx * dx + dy * dy), cov = clampf(r - d + 0.5f, 0, 1);
            if (cov <= 0.0f) continue;
            const int half = waxing ? dx >= 0.0f : dx <= 0.0f, in_e = (dx / e) * (dx / e) + (dy / r) * (dy / r) <= 1.0f;
            const int on = k > 0.0f ? half && !in_e : half || in_e;
            if (on) row[xx] = gfx_mix(row[xx], C_FOCUS | GFX_OPAQUE, (uint32_t)(cov * 256.0f));
        }
    }
}

/* the sky as the dome from below: the horizon a circle, the zenith its middle, north up and east on the left, as SKY's
 * dome and a star chart held over your head; the stars as dark as it is, the sun where it is, its warmth on the rim
 * when it is just under. the real sky, whatever the switch says */
static void d_sky(const ui_t *u, canvas_t *cv, const inks_t *ik)
{
    const bigdesk_t *b = &u->big;
    // the dome a little smaller than the other windows' rounds: its four letters round it clear of the column beside it
    // (the W ran into SUNRISE)
    const float x = (float)G.dx[W_SKY], y = (float)G.dy[W_SKY], r = (float)(G.dr - uu(8));
    if (gfx_touches(cv, (int)(y - r - uu(14)), (int)(y + r + uu(14)))) {
        // a star chart: the day only a blue over it. by the desk's day look the day's sky, as WEATHER's middle
        const uint32_t dome = ik->day ? DAY_SKY : mixc(C_BG0, DAY_DOME, b->sky_day * 0.45f);
        const float gx = x - sinf(b->sky_az * D2R) * r, gy = y - cosf(b->sky_az * D2R) * r;
        for (int yy = (int)(y - r - 1); yy <= (int)(y + r + 1); yy++) {   // the dome, the low sun's light on its rim inside
            uint32_t *row = gfx_row(cv, yy);
            if (!row) continue;
            for (int xx = (int)(x - r - 1); xx <= (int)(x + r + 1); xx++) {
                const float dx = (float)xx - x, dy = (float)yy - y, d = sqrtf(dx * dx + dy * dy), cov = clampf(r - d + 0.5f, 0, 1);
                if (cov <= 0.0f) continue;
                uint32_t c = dome;
                if (b->sky_glow > 0.02f) {
                    const float ex = (float)xx - gx, ey = (float)yy - gy, g = 0.75f * b->sky_glow * (1.0f - sqrtf(ex * ex + ey * ey) / (r * 1.1f));
                    if (g > 0.0f) c = mixc(c, DUSK, g);
                }
                row[xx] = gfx_mix(row[xx], c | GFX_OPAQUE, (uint32_t)(cov * 0.95f * 256.0f));
            }
        }
        gfx_ring(cv, x, y, r, lw(1.5f), ik->line, 204);
        if (b->sky && b->sky_el > -0.833f) {           // the sun: the higher, the nearer the middle
            const float rr = r * fmaxf(0.0f, 90.0f - b->sky_el) / 90.0f;
            const float sx = x - sinf(b->sky_az * D2R) * rr, sy = y - cosf(b->sky_az * D2R) * rr;
            gfx_disc(cv, sx, sy, (float)uu(16), SUN_C, 28);
            gfx_disc(cv, sx, sy, (float)uu(11), SUN_C, 46);
            gfx_disc(cv, sx, sy, (float)uu(6), SUN_C, 255);
        }
        if (b->sky) {                                  // the stars up now, by day too: SKY's chart, a little quieter then
            const float k = (r - (float)uu(3)) / 4096.0f, st = 0.7f + 0.3f * b->sky_stars;
            for (int l = 0; l < b->nl; l++) {
                gfx_line(cv, x + b->lx[l][0] * k, y + b->lx[l][1] * k, x + b->lx[l][2] * k, y + b->lx[l][3] * k, 1.0f, ik->line,
                         al(0.45f * st));
            }
            for (int s = 0; s < b->ns; s++) {
                const float m = (float)b->sa[s] / 255.0f;
                gfx_disc(cv, x + b->sx[s] * k, y + b->sy[s] * k, (0.6f + m * 0.9f) * BS, ik->focus, al((0.35f + m * 0.6f) * st));
            }
        }
        if (b->sky && b->moon_el > 0.0f) {             // the moon where it is now, as much of it lit; by day too
            const float rr = r * (90.0f - b->moon_el) / 90.0f;
            moon_disc(cv, x - sinf(b->moon_az * D2R) * rr, y - cosf(b->moon_az * D2R) * rr, (float)uu(8), b->moon_ph);
        }
        static const char *const NESW[4] = { "N", "E", "S", "W" };
        for (int i = 0; i < 4; i++) {
            const float a = (float)(i * 90) * D2R;
            txt(cv, &FONT_TINY, NESW[i], x - sinf(a) * (r + (float)uu(8)) + 0.5f, y - cosf(a) * (r + (float)uu(8)) + (float)uu(4),
                ik->dim, 255, T_CENTRE, 0);
        }
    }
    const char *const k[3] = { "SUNSET", "SUNRISE", b->third_k };
    const char *const v[3] = { b->sunset, b->sunrise, b->third_v };
    rows3(cv, W_SKY, k, v, ik);
}

/* SHIPS as RADAR has its planes: a scope round where SHIPS looks, north up, out to the radar's range, the ships on it
 * the moving layer's (d_scope_ships); beside it how many there are, how many under way, and the nearest */
static void d_ships(const ui_t *u, canvas_t *cv, const inks_t *ik)
{
    const bigdesk_t *b = &u->big;
    const float x = (float)G.dx[W_SHIPS], y = (float)G.dy[W_SHIPS], r = (float)G.dr;
    gfx_disc(cv, x, y, r, ik->day ? DAY_SKY : C_GLASS, ik->day ? DAY_LENS : 115);   // by day the sea's light, as RADAR's sky
    gfx_ring(cv, x, y, r, lw(1.5f), ik->line, 204);
    dash_ring(cv, x, y, r / 3.0f, (float)uu(2), (float)uu(4), ik->quiet, 179);
    dash_ring(cv, x, y, r * 2.0f / 3.0f, (float)uu(2), (float)uu(4), ik->quiet, 179);
    for (int d = 0; d < 360; d += 30) {
        const float r0 = r + (float)uu(2), r1 = r + (float)uu(d % 90 == 0 ? 7.0f : 4.0f), s = sinf((float)d * D2R), c = cosf((float)d * D2R);
        gfx_line(cv, x + s * r0, y - c * r0, x + s * r1, y - c * r1, 1.0f, ik->line, 204);
    }
    txt(cv, &FONT_SMALL, "N", x + 0.5f, y - r - (float)uu(9), ik->value, 255, T_CENTRE, 0);
    char vn[8], vm[8];
    snprintf(vn, sizeof vn, "%d", b->nship);
    snprintf(vm, sizeof vm, "%d", b->nmove);
    const char *const k[3] = { "SHIPS", "MOVING", "NEAREST" };
    const char *const v[3] = { b->ships_here ? vn : "--", b->ships_here ? vm : "--", b->ships_here && b->nship ? b->ship_d : "--" };
    rows3(cv, W_SHIPS, k, v, ik);
}

/* --- the owl at home: the desk's owl, smaller, in the theme's colours; its rings --- */
static void eye(canvas_t *cv, float ex, float ey, float ox, float oy)
{
    gfx_disc(cv, ex, ey, (float)uu(11), C_LOW, 255);
    gfx_disc(cv, ex, ey, (float)uu(8), C_FOCUS, 255);
    gfx_disc(cv, ex + ox, ey + oy, (float)uu(5.5f), C_PRIM, 255);
    gfx_disc(cv, ex + ox, ey + oy, (float)uu(3), C_BG0, 255);
    gfx_disc(cv, ex + ox - 1.6f * BS, ey + oy - 1.8f * BS, fmaxf(0.8f, (float)uu(1)), WHITE, 230);
}

static void d_owl(canvas_t *cv)
{
    const float x = (float)G.ox - 0.5f, y = (float)G.oy - 0.5f, r = (float)G.orr;
    if (!gfx_touches(cv, (int)(y - r - uu(20)), (int)(y + r + uu(44)))) return;
    gfx_disc(cv, x, y, r + (float)uu(16), C_BG0, 204);
    gfx_ring(cv, x, y, r + (float)uu(10), lw(1.5f), C_PRIM, 217);
    gfx_ring(cv, x, y, r + (float)uu(16), 1.0f, C_LOW, 230);
    gfx_disc(cv, x, y + (float)uu(2), r - (float)uu(2), C_GLASS, 255);   // the head, the ears
    gfx_ring(cv, x, y + (float)uu(2), r - (float)uu(2), lw(1.5f), C_PRIM, 230);
    for (int s = -1; s <= 1; s += 2) {
        gfx_tri(cv, x + (float)(s * uu(12)), y - r + (float)uu(9), x + (float)(s * uu(24)), y - r - (float)uu(4),
                x + (float)(s * uu(26)), y - r + (float)uu(14), C_LOW, 255);
        eye(cv, x + (float)(s * uu(12)), y - (float)uu(1), 0, 0);
    }
    gfx_tri(cv, x - (float)uu(4), y + (float)uu(9), x + (float)uu(4), y + (float)uu(9), x, y + (float)uu(16), C_LOW, 255);   // the beak
    txt(cv, &FONT_SMALL, "OWLOS", x + 0.5f, y + r + (float)uu(36), ink2(), 255, T_CENTRE, T_BOLD | T_SPACED | T_SHADOW);
}

/* where it looks now (ui_desk.c turns them), and shut a moment now and then */
static void d_eyes(const ui_t *u, canvas_t *cv)
{
    const float x = (float)G.ox - 0.5f, y = (float)G.oy - 0.5f;
    for (int s = -1; s <= 1; s += 2) {
        const float ex = x + (float)(s * uu(12)), ey = y - (float)uu(1);
        if (u->big.blink) {                            // shut: the head over it, the lid's amber line
            gfx_disc(cv, ex, ey, (float)uu(11) + 1.0f, C_GLASS, 255);
            gfx_line(cv, ex - (float)uu(11), ey, ex + (float)uu(11), ey, lw(2), C_LOW, 255);
            continue;
        }
        eye(cv, ex, ey, u->desk.ex * 2.6f * BS, u->desk.ey * 2.6f * BS);
    }
}

/* the radar window's planes, on its scope, its range out to the ring */
static void d_scope_planes(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const float x = (float)G.dx[W_RADAR], y = (float)G.dy[W_RADAR], k = (float)G.sr / fmaxf(b->range, 1.0f);
    if (!gfx_touches(cv, (int)(y - G.sr - 10), (int)(y + G.sr + 10))) return;
    for (int i = 0; i < u->snap.n; i++) {
        const plane_t *p = &u->snap.p[i];
        if (!p->icao) continue;
        float px, py;
        plane_now(&u->snap, p, u->now, &px, &py);
        if (px * px + py * py > b->range * b->range) continue;
        const float glow = sweep_glow(u->opt.sweep, wrap360(u->beam - atan2f(px, py) / D2R));   // SWEEP CLASSIC: as the radar's
        if (glow <= 0.0f) continue;
        silhouette(cv, p->kind, x + px * k, y - py * k, p->track, 5.5f * BS / 9.0f * 1.35f, C_BG0, (int)(200.0f * glow));
        silhouette(cv, p->kind, x + px * k, y - py * k, p->track, 5.5f * BS / 9.0f, alt_colour(u, p), (int)(255.0f * glow));
    }
}

/* SHIPS' window's ships on its scope, as RADAR's planes are on its own: each in what it carries' colour as SHIPS has
 * it, its bow where it heads, filled under way and an outline standing, a dot when it says neither. no buoys */
static void d_scope_ships(const ui_t *u, canvas_t *cv, const inks_t *ik)
{
    const bigdesk_t *b = &u->big;
    for (int i = 0; i < b->nsm; i++) {                 // from their marks (ships_frame), each in the bands it touches
        const bigmark_t *m = &b->sm[i];
        if (!gfx_touches(cv, (int)m->y - uu(8), (int)m->y + uu(8))) {
            continue;
        }
        const uint32_t col = day_ink(ik, mark_col(m->col));   // by day dark enough for the clear glass
        if (m->a < 0.0f) {
            gfx_disc(cv, m->x, m->y, 1.5f * BS, col, al(0.9f));
            continue;
        }
        float p[6];
        ship_corners(m->x, m->y, m->a, 0.9f * BS, p);
        if (m->moving) {
            gfx_tri(cv, p[0], p[1], p[2], p[3], p[4], p[5], mixc(col, ik->focus, 0.24f), 255);
        } else {
            ship_outline(cv, p, 1.0f, col, al(0.92f));
        }
    }
}

/* the sweep, where the panel does not add it itself (the boards with no moving layer) */
static void d_sweep(const ui_t *u, canvas_t *cv)
{
    if (u->opt.sweep == SWEEP_OFF) return;
    const float x = (float)G.dx[W_RADAR], y = (float)G.dy[W_RADAR], r = (float)G.sr - 1.0f;
    if (!gfx_touches(cv, (int)(y - r), (int)(y + r))) return;
    const float edge = (float)(u->now % beam_turn_ms(u)) / (float)beam_turn_ms(u) * 360.0f;
    const int dim = u->opt.sweep == SWEEP_DIM, lv = sweep_bright(u->opt.sweep);
    const float ta = dim ? 30.0f : lv == 2 ? 192.0f : lv == 1 ? 144.0f : 77.0f;   // MEDIUM and CLASSIC brighter, as ovl.c's
    for (int i = 0; i < 11; i++) {                     // its trail, 55 degrees, fading behind it
        const float a0 = (edge - 55.0f + (float)i * 5.0f) * D2R, a1 = (edge - 50.0f + (float)i * 5.0f) * D2R;
        gfx_tri(cv, x, y, x + sinf(a0) * r, y - cosf(a0) * r, x + sinf(a1) * r, y - cosf(a1) * r, C_PRIM, (int)((float)(i + 1) / 11.0f * ta));
    }
    gfx_line(cv, x, y, x + sinf(edge * D2R) * r, y - cosf(edge * D2R) * r, 1.0f, C_FOCUS, dim ? 90 : lv == 2 ? 255 : lv == 1 ? 235 : 179);
}

/* the owl's card, THIS BOARD, as the small desks have it (ui_desk.c card_of): the board's state in two columns of
 * three, a name over its value as in the windows; at its foot the colours, a lamp each on a key, the one in use
 * lit, and the key that puts the windows away or brings them back. on the moving layer: up the moment it is asked */
static void d_card(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const box_t *c = &G.card;
    if (!b->card_n || !gfx_touches(cv, c->y - 1, c->y + c->h + 1)) {
        return;
    }
    big_round_glass(cv, c->x, c->y, c->w, c->h, WIN_R, 0, 0, 0, 256u);
    txt(cv, &FONT_SMALL, "THIS BOARD", (float)(c->x + uu(14)), (float)(c->y + uu(22)), title_ink(), 255, T_LEFT, T_SPACED);
    for (int i = 0; i < b->card_n; i++) {
        const int right = i >= 3, x = c->x + (right ? uu(168) : uu(16)), y = c->y + uu(52) + (i % 3) * uu(34);
        const int room = (right ? c->x + c->w - uu(14) : c->x + uu(160)) - x;
        char v[sizeof b->card_v[0]];
        snprintf(v, sizeof v, "%s", b->card_v[i]);
        char *sp;
        while (tw(&FONT_SMALL, v, 0) > room && (sp = strrchr(v, ' ')) != NULL) {   // the last words go when they do not fit
            *sp = 0;
        }
        const uint32_t vc = b->card_c[i] == C_PRIM || b->card_c[i] == C_FOCUS ? ink2() : b->card_c[i];   // a trouble keeps its colour
        txt(cv, &FONT_TINY, b->card_k[i], (float)x, (float)y, C_QUIET, 255, T_LEFT, T_SPACED);
        txt(cv, &FONT_SMALL, v, (float)x, (float)(y + uu(18)), vc, 255, T_LEFT, 0);
    }
    for (int t = 0; t < UI_THEMES; t++) {
        const box_t *s = &G.sw[t];
        const int cur = t == u->theme;
        const float cx = (float)s->x + (float)s->w / 2.0f, cy = (float)s->y + (float)s->h / 2.0f;
        big_round_glass(cv, s->x, s->y, s->w, s->h, KEY_R, cur, 0, 0, 256u);
        gfx_glow(cv, cx, cy, (float)s->h * 0.42f, UI_THEME[t].prim, cur ? 200 : 130);
        gfx_disc(cv, cx, cy, (float)s->h * 0.2f, UI_THEME[t].prim, 255);
    }
    chip(cv, &G.pkey, b->bare ? "SHOW PANELS" : "HIDE PANELS", ui_pressing(u) && u->t_hit == HIT_DESK + BIG_H_PANELS, 256u, 0);
}

/* --- the strips --- */
void bigdesk_draw(ui_t *u, canvas_t *cv)
{
    if (!G.ready) return;
#if RADAR_OVERLAY
    const int bg_only = cv->layer == UI_LAYER_BG;
#else
    const int bg_only = 0;
#endif
    canvas_t g = *cv;
    g.glass = 1;
    const bigdesk_t *b = &u->big;
    inks_t ik;                                         // the windows' words, frosted by day: this draw's own, the other core's TH stays
    inks_of(u, &ik);
    d_ground(u, &g);
    d_rings(u, &g);
    if (!b->bare) {                                    // the windows put away (the owl's card): no lines to them
        d_lines(&g);
    }
    d_home(u, &g);
    d_pic_ships(u, &g);                                // the ships: the background's, they hardly move (ships_frame)
    if (!bg_only) {                                    // under the windows' glass: the moving layer puts them over it
        if (!b->bare) {
            d_pulses(u, &g);
        }
        d_map_planes(u, &g);
        d_pic_planes(u, &g);
    } else if (s_planes_shot) {
        d_pic_planes(u, &g);
    }
    d_top(u, &g);
    if (!b->bare) {
        for (int k = 0; k < WINS; k++) {
            window_frame(&g, k, b->press == 1 + WIN_APP[k], b->pic != NULL, ik.day);
            window_title(&g, k, k == W_SHIPS && b->ships_here ? b->ships_at : b->state[k], k == W_SHIPS && b->ships_here ? C_FOCUS : b->state_c[k],
                         &ik);
        }
        src_chip(&g, W_RADAR, u->net.server[0] ? u->net.server : "ADSB.LOL", &ik);
        src_chip(&g, W_WEATHER, "OPEN-METEO", &ik);
        src_chip(&g, W_SKY, "ON BOARD", &ik);
        src_chip(&g, W_SHIPS, "OPEN WATERS", &ik);
        for (int k = 0; k < 2; k++) {
            chip(&g, &G.chip[k], CHIP_NAME[k], b->press == 1 + CHIP_APP[k], b->pic ? (ik.day ? DAY_OP : bigdesk_glass_op()) : 256u, ik.day);
        }
    }
    if (b->map || b->pic) {                            // whose map it is: the licence asks for the name to be read
        fill(&g, G.credit.x, G.credit.y, G.credit.w, G.credit.h, C_BG0, 115);
        txt(&g, &FONT_SMALL, CREDIT, (float)BW / 2.0f, (float)(G.credit.y + uu(14)), C_DIM, 242, T_CENTRE, 0);
    }
    d_owl(&g);
    if (!b->bare) {
        d_radar(u, &g, &ik);
        d_weather(u, &g, &ik);
        d_sky(u, &g, &ik);
        d_ships(u, &g, &ik);
        d_scope_ships(u, &g, &ik);                     // its ships on its scope: the background's too
    }
    if (!bg_only) {
        d_eyes(u, &g);
        if (!b->bare) {
            d_sweep(u, &g);
            d_scope_planes(u, &g);
        }
        d_card(u, &g);
    } else if (s_planes_shot) {                        // OWLOS DESKPIC SHOTS: what the moving layer has, in the shots too
        d_card(u, &g);
    }
}

#if RADAR_OVERLAY
static void clear_box(canvas_t *cv, int x, int y, int w, int h)
{
    for (int yy = imx(y, cv->y0); yy < imn(y + h, cv->y0 + cv->h); yy++) {
        const int a = imx(x, 0), e = imn(x + w, GFX_PW);
        if (a < e) memset(cv->px + (yy - cv->y0) * GFX_PW + a, 0, (size_t)(e - a) * sizeof(uint32_t));
    }
}

/* the layer in a box k of 256 as strong: its colour and its coverage both (gfx.h: the colour is scaled by it) */
static void dim_box(canvas_t *cv, int x, int y, int w, int h, uint32_t k)
{
    for (int yy = imx(y, cv->y0); yy < imn(y + h, cv->y0 + cv->h); yy++) {
        uint32_t *row = cv->px + (yy - cv->y0) * GFX_PW;
        for (int xx = imx(x, 0); xx < imn(x + w, GFX_PW); xx++) {
            const uint32_t p = row[xx];
            if (p) {
                row[xx] = (((p & 0x00FF00FFu) * k >> 8) & 0x00FF00FFu) | (((p >> 8 & 0x00FF00FFu) * k) & 0xFF00FF00u);
            }
        }
    }
}

/* the glass over what flies behind a window or a key on the picture, only where the planes drawn there are: from the
 * leftmost one's left to the rightmost one's right, over the band's rows the box has (dim_box). the rest of the layer
 * there is empty: dimmed, nothing of it would change */
static void dim_planes(const ui_t *u, canvas_t *cv, const box_t *w)
{
    const bigdesk_t *b = &u->big;
    int x0 = w->x + w->w, x1 = w->x;
    for (int o = 0; o < b->npl; o++) {
        const bigplane_t *q = &b->pl[o];
        if (q->x1 < w->x || q->x0 >= w->x + w->w || q->y1 < w->y || q->y0 >= w->y + w->h || !gfx_touches(cv, q->y0, q->y1)) {
            continue;
        }
        x0 = imn(x0, q->x0);
        x1 = imx(x1, q->x1 + 1);
    }
    x0 = imx(x0, w->x);
    x1 = imn(x1, w->x + w->w);
    if (x1 > x0) {
        dim_box(cv, x0, w->y, x1 - x0, w->h, s_pic_day ? 37u : 85u);   // what the glass lets through: a day's less
    }
}

void bigdesk_top(ui_t *u, canvas_t *cv)
{
    if (!G.ready) return;
    canvas_t g = *cv;
    g.glass = 1;
    const int bare = u->big.bare;                      // the windows put away (the owl's card): no glass, nothing in them
    if (!bare) {
        d_pulses(u, &g);
    }
    d_map_planes(u, &g);
    d_pic_planes(u, &g);                               // (the ships are the background's: they hardly move)
    // the windows and the owl stand over the sky: nothing of the planes in them, nor over the top line. over the picture
    // the windows are glass: what flies behind one is seen through it, a third of its light (d_pic_planes: no words),
    // laid only where a plane is
    for (int k = 0; k < WINS && !bare; k++) {
        if (u->big.pic) {
            dim_planes(u, &g, &G.win[k]);
        } else {
            clear_box(&g, G.win[k].x, G.win[k].y, G.win[k].w, G.win[k].h);
        }
    }
    for (int k = 0; k < 2 && u->big.pic && !bare; k++) {   // the keys under the owl are glass there too
        dim_planes(u, &g, &G.chip[k]);
    }
    clear_box(&g, G.owlbox.x, G.owlbox.y, G.owlbox.w, G.owlbox.h);
    clear_box(&g, 0, 0, GFX_PW, uu(40));
    d_eyes(u, &g);
    if (!bare) {
        d_scope_planes(u, &g);
    }
    d_card(u, &g);                                     // the owl's card over all, the moment it is asked
}

void bigdesk_top_info(const ui_t *u, ui_top_t *t)
{
    memset(t, 0, sizeof *t);
    t->beam = u->opt.sweep != SWEEP_OFF && !u->big.bare;   // the radar window's sweep, the panel's own: none, the windows away
    t->cx = G.dx[W_RADAR];
    t->cy = G.dy[W_RADAR];
    t->r = G.sr;
    t->prim = u->opt.sweep == SWEEP_DIM ? gfx_scale(C_PRIM, SWEEP_DIM_K) : C_PRIM;
    t->focus = u->opt.sweep == SWEEP_DIM ? gfx_scale(C_FOCUS, SWEEP_DIM_K) : C_FOCUS;
    t->bright = sweep_bright(u->opt.sweep);
    t->turn_ms = beam_turn_ms(u);
    t->clip_x = GFX_PW;
    t->any = 1;
    t->x0 = 0;
    t->y0 = uu(40);
    t->x1 = GFX_PW;
    t->y1 = GFX_PH;
}
#endif

/* --- taps: the layout's pixels as the touch has them, on the glass's --- */
static int in(const box_t *b, int x, int y, int pad)
{
    return x >= b->x - pad && x < b->x + b->w + pad && y >= b->y - pad && y < b->y + b->h + pad;
}

int bigdesk_hit(const ui_t *u, int x, int y)
{
    if (!G.ready) return HIT_NONE;
    const int gx = (int)GFX_PX((float)x), gy = (int)GFX_PX((float)y);
    if (u->desk.card) {                                // the owl's card up: a colour, its key; any other tap puts it away
        for (int t = 0; t < UI_THEMES; t++) {
            if (in(&G.sw[t], gx, gy, uu(3))) {
                return HIT_DESK + DESK_H_THEME + t;
            }
        }
        return in(&G.pkey, gx, gy, uu(4)) ? HIT_DESK + BIG_H_PANELS : HIT_DESK + DESK_H_CARD;
    }
    if (in(&G.gear, gx, gy, uu(4))) return HIT_DESK + DESK_H_GEAR;
    if (in(&G.owlbox, gx, gy, 0)) {                    // the owl: its card
        return HIT_DESK + DESK_H_HUB;
    }
    for (int k = 0; k < BIGLS && !u->big.pic; k++) {   // the switch, where it is drawn: not over a picture
        if (in(&G.look[k], gx, gy, 0) || (gy < G.look[k].y && in(&G.look[k], gx, gy + uu(6), 0))) {
            return HIT_DESK + BIG_H_LOOK + k;
        }
    }
#if UI_WIFI_PAGE
    if (u->big.home_hint) {                            // SET YOUR HOME: the home's keyboard
        const box_t pb = place_box(u);
        if (in(&pb, gx, gy, uu(4))) return HIT_DESK + DESK_H_HOME;
    }
#endif
    for (int k = 0; k < WINS && !u->big.bare; k++) if (in(&G.win[k], gx, gy, 0)) return HIT_DESK + DESK_H_APP + WIN_APP[k];
    for (int k = 0; k < 2 && !u->big.bare; k++) if (in(&G.chip[k], gx, gy, uu(4))) return HIT_DESK + DESK_H_APP + CHIP_APP[k];
    return gy >= uu(44) ? HIT_DESK + BIG_H_MAP : HIT_NONE;   // the map under the top line: the windows away, or back
}

int bigdesk_act(ui_t *u, int hit, ui_cmd_t *cmd)
{
    const int h = hit - HIT_DESK;
    if (h == BIG_H_PANELS || h == BIG_H_MAP) {         // the card's key or the map: the windows away, or back; the card goes too
        u->big.bare = (uint8_t)!u->big.bare;
        u->desk.card = 0;
        cmd->desk_bare = 1;                            // kept: the desk starts so again
        return 1;
    }
    if (h >= BIG_H_LOOK && h < BIG_H_LOOK + BIGLS) {   // the day or night switch: the next background has it
        u->big.look = (uint8_t)(h - BIG_H_LOOK);
        return 1;
    }
    return 0;
}

void bigdesk_aim(int app, float *dx, float *dy)
{
    lay();
    const box_t *b = NULL;
    for (int k = 0; k < WINS; k++) if (WIN_APP[k] == app) b = &G.win[k];
    for (int k = 0; k < 2; k++) if (CHIP_APP[k] == app) b = &G.chip[k];
    *dx = *dy = 0.0f;
    if (!b) return;
    const float x = (float)b->x + (float)b->w / 2.0f - (float)G.ox, y = (float)b->y + (float)b->h / 2.0f - (float)G.oy;
    const float l = sqrtf(x * x + y * y);
    if (l < 1.0f) return;
    *dx = x / l;
    *dy = y / l;
}

#endif
