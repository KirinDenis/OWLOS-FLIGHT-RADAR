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
#define WHITE      RGB(255, 255, 255)

/* --- where everything is (the mock's layout()) --- */
enum { W_RADAR, W_WEATHER, W_SKY, W_SHIPS, WINS };
static const uint8_t WIN_APP[WINS] = { DESK_A_RADAR, DESK_A_WEATHER, DESK_A_SKY, DESK_A_SHIPS };
static const char *const WIN_NAME[WINS] = { "RADAR", "WEATHER", "SKY", "SHIPS" };
static const uint8_t CHIP_APP[2] = { DESK_A_MAP, DESK_A_SCAN };
static const char *const CHIP_NAME[2] = { "MAP", "WIFI SCAN" };
static const uint8_t WIN_CUT[WINS] = { K_BR, K_BL, K_TR, K_TL };     /* each window's cut toward the owl */
static const uint8_t CHIP_CUT[2] = { K_TL, K_TR };                    /* the buttons' up, toward it too */
#define LAMP_C mixc(C_DIM, C_FOCUS, 0.45f)               /* the night's roads: the streets' white lamps (amber is the low planes') */
#define VIG_N  ((BW * BW + BH * BH) / 256 + 2)

static struct {
    int     ready;
    box_t   win[WINS], chip[2], credit, look[BIGLS], gear, owlbox;
    int     ox, oy, orr;                               /* the owl at home: where home is on the glass */
    int     dx[WINS], dy[WINS], sr, dr;                /* each window's dial: the radar's scope sr, the others dr */
    uint8_t vig[VIG_N];                                /* how far to the glass's edge, by the distance from home squared / 256 */
} G;

static void lay(void)
{
    if (G.ready) return;
    const int ww = uu(224), wh = uu(206), top = uu(44), low = uu(258);
    G.win[W_RADAR] = (box_t){ uu(8), top, ww, wh };
    G.win[W_WEATHER] = (box_t){ BW - uu(8) - ww, top, ww, wh };
    G.win[W_SKY] = (box_t){ uu(8), low, ww, wh };
    G.win[W_SHIPS] = (box_t){ BW - uu(8) - ww, low, ww, wh };
    G.ox = BW / 2;
    G.oy = (uu(40) + BH - uu(46)) / 2;
    G.orr = uu(34);
    G.owlbox = (box_t){ G.ox - G.orr - uu(20), G.oy - G.orr - uu(20), 2 * G.orr + uu(40), 2 * G.orr + uu(64) };
    for (int k = 0; k < WINS; k++) {
        G.dx[k] = G.win[k].x + (int)lroundf((float)G.win[k].w * 0.36f);
        G.dy[k] = G.win[k].y + uu(106);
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

static float desk_kpx(const ui_t *u)
{
    float k;
    int w, h;
    bigdesk_ground(&u->cfg, &k, &w, &h);
    return k;
}

/* a window as the radar's plate (ui_big.h big_plate): the paint lit from the top left, its grain, the edge in the same
 * light, its cut toward the owl; a step brighter while a finger is on it */
static void window_frame(canvas_t *cv, int k, int pressed)
{
    const box_t *b = &G.win[k];
    big_plate(cv, b->x, b->y, b->w, b->h, uu(12), pressed, WIN_CUT[k], 0, 0);
}

/* a button as the radar's plate, its word in the buttons' ink, white while pressed */
static void chip(canvas_t *cv, const box_t *b, const char *s, int lit_up, int cuts)
{
    big_plate(cv, b->x, b->y, b->w, b->h, uu(8), lit_up, cuts, 0, 0);
    txt(cv, &FONT_SMALL, s, (float)b->x + (float)b->w / 2.0f, (float)b->y + (float)b->h / 2.0f + 15.36f * BS * 0.34f,
        lit_up ? C_FOCUS : icon_ink(), 255, T_CENTRE, T_SPACED);
}

/* SET: the radar's gear (flat teeth) on a plate, its corner cut at the glass's; the hole the plate's own paint */
static void gear(canvas_t *cv, const box_t *b)
{
    const float cx = (float)(b->x + b->w / 2), cy = (float)(b->y + b->h / 2);   // on whole pixels, as the radar's
    const uint32_t back = big_plate(cv, b->x, b->y, b->w, b->h, uu(7), 0, K_TR, cx, cy);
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
            const int16_t t = w->hour[(h - h0 + 24) % 24].t10;
            b->t10[h] = t;
            if (t < b->lo10) { b->lo10 = t; b->lo_h = (uint8_t)h; }
            if (t > b->hi10) { b->hi10 = t; b->hi_h = (uint8_t)h; }
        }
        deg_text(u, w->now_t10, b->now_t, sizeof b->now_t);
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

    // SHIPS: the nearest three where it looks
    b->nship = 0;
#if DESK_SQUARE
    caps(u->sea_at.own && u->sea_at.place[0] ? u->sea_at.place : u->cfg.place[0] ? u->cfg.place : "HOME", b->ships_at, sizeof b->ships_at);
    const sea_t *sea = u->sea;
    uint8_t staken[SEA_MAX] = { 0 };
    for (int n = 0; sea && n < 3; n++) {
        int best = -1;
        for (int i = 0; i < sea->n; i++) {
            if (!sea->v[i].mmsi || staken[i]) continue;
            if (best < 0 || sea->v[i].dist < sea->v[best].dist) best = i;
        }
        if (best < 0) break;
        staken[best] = 1;
        const vessel_t *v = &sea->v[best];
        char nb[12];
        snprintf(b->ship_n[n], sizeof b->ship_n[n], "%s", sea_name(v, nb, sizeof nb));
        dist_text(u, v->dist, b->ship_d[n], sizeof b->ship_d[n]);
        b->ship_moving[n] = (uint8_t)vessel_moving(v);
        const char *nav = sea_nav_name(v);
        if (b->ship_moving[n]) snprintf(b->ship_s[n], sizeof b->ship_s[n], "%d.%d KN", v->sog10 / 10, v->sog10 % 10);
        else snprintf(b->ship_s[n], sizeof b->ship_s[n], "%s", nav ? nav : "STILL");
        const int k = sea_class(v);
        b->ship_c[n] = k == 1 ? C_LOW : k == 2 ? C_PRIM : k == 3 ? C_FOCUS : C_DIM;
        b->nship++;
    }
#endif
}

/* --- the ground: the map of home in the light, the edges of the glass going into the sky round it, the low sun's
 * warmth on its side, a shade under the top line by day. a pixel at a time --- */
static inline int at4(const uint32_t *row, int x) { return (int)(row[x >> 3] >> ((x & 7) * 4)) & 15; }
static inline int wet(int k) { return k == M_WATER || k == M_TEXT || k == M_SOFT || k == M_HALO || k == M_NONE; }

static void d_ground(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const map_t *m = b->map ? u->map : NULL;
    if (m && (!m->ready || m->w != BW || m->h != BH)) m = NULL;
    const int voff = BH / 2 - G.oy;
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
        const int dy = y - G.oy, dy2 = dy * dy;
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
            const int dx = x - G.ox;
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
    if (!b->map) return;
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
        dash_ring(cv, (float)G.ox, (float)G.oy, r, (float)uu(2), (float)uu(5), b->ring, al(0.35f + 0.3f * b->day));
        char s[12];
        snprintf(s, sizeof s, "%d %s", R[i], unit_name(u->cfg.dist_unit));
        txt(cv, &FONT_LABEL, s, (float)G.ox + r * 0.7071f + (float)uu(4), (float)G.oy + r * 0.7071f + (float)uu(4),
            mixc(C_DIM, WHITE, b->day), al(0.9f), T_LEFT, T_SHADOW);
    }
}

/* from the owl's ring to a window's inner edge */
static void line_ends(int k, float *x0, float *y0, float *x1, float *y1)
{
    const box_t *w = &G.win[k];
    const float ex = (float)(w->x < G.ox ? w->x + w->w : w->x), ey = (float)w->y + (float)w->h / 2.0f;
    const float dx = ex - (float)G.ox, dy = ey - (float)G.oy, l = sqrtf(dx * dx + dy * dy), r0 = (float)(G.orr + uu(16));
    *x0 = (float)G.ox + dx / l * r0;
    *y0 = (float)G.oy + dy / l * r0;
    *x1 = ex;
    *y1 = ey;
}

static void d_lines(canvas_t *cv)
{
    for (int k = 0; k < WINS; k++) {                   // SKY asks no one: its line is quiet
        float x0, y0, x1, y1;
        line_ends(k, &x0, &y0, &x1, &y1);
        dash(cv, x0, y0, x1, y1, (float)uu(3), (float)uu(4), 1.0f, k == W_SKY ? C_QUIET : C_PRIM, k == W_SKY ? 115 : 141);
    }
}

/* the dashes: out to the window when the board asks its server, back when it answers, red at the window when not */
static void d_pulses(const ui_t *u, canvas_t *cv)
{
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
        float x0, y0, x1, y1;
        line_ends(k, &x0, &y0, &x1, &y1);
        const float pos = dir == 1 ? f : dir == -1 ? 1.0f - f : 1.0f, l = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
        const float px = x0 + (x1 - x0) * pos, py = y0 + (y1 - y0) * pos, ux = (x1 - x0) / l * (float)uu(9), uy = (y1 - y0) / l * (float)uu(9);
        const uint32_t c = dir == 1 ? C_PRIM : dir == -1 ? C_FOCUS : C_ALARM;
        gfx_line(cv, px - ux, py - uy, px + ux, py + uy, lw(2), c, dir == 0 ? al(1.0f - f) : 255);
    }
}

/* a box clear of the windows, the chips, the credit and the owl: where a plane's words may stand */
static int overlaps(const box_t *a, const box_t *b) { return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h; }
static int free_box(const box_t *b)
{
    for (int k = 0; k < WINS; k++) if (overlaps(b, &G.win[k])) return 0;
    for (int k = 0; k < 2; k++) if (overlaps(b, &G.chip[k])) return 0;
    if (overlaps(b, &G.credit) || overlaps(b, &G.owlbox)) return 0;
    return b->y > uu(40) && b->x > 0 && b->x + b->w < BW && b->y + b->h < BH;
}

/* the planes over the map, as the site shows them: the track behind, the mark, its words beside it */
static void d_map_planes(const ui_t *u, canvas_t *cv)
{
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
        const float sx = (float)G.ox + x * k, sy = (float)G.oy - y * k;
        const uint32_t col = alt_colour(u, p);
        for (int t = 0; t < p->tn; t++) {
            const float tx = (float)G.ox + (float)p->tx[t] * 0.01f * k, ty = (float)G.oy - (float)p->ty[t] * 0.01f * k;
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
        const box_t *at = free_box(&right) ? &right : free_box(&left) ? &left : NULL;   // the words where the windows leave room
#if RADAR_TUBE
        for (int side = 0; side < 2; side++) {         // and no other plane's words are
            const box_t *b = side ? &left : &right;
            int clear = ns < WORDS && free_box(b);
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
static box_t place_box(const ui_t *u)
{
    if (u->big.home_hint) return (box_t){ uu(8), uu(6), tw(&FONT_SMALL, u->big.place, T_SPACED) + uu(16), uu(30) };
    return (box_t){ uu(10), uu(6), tw(&FONT_MEDIUM, u->big.place, 0), uu(30) };
}

static void look_row(int y, int *xa, int *xb)          /* the switch's row y between its cut corners */
{
    const int x0 = G.look[0].x, x1 = G.look[BIGLS - 1].x + G.look[BIGLS - 1].w, y0 = G.look[0].y, y1 = y0 + G.look[0].h, c = uu(8);
    if (y - y0 < c) *xa = imx(*xa, x0 + c - (y - y0));
    if (y1 - 1 - y < c) *xb = imn(*xb, x1 - c + (y1 - 1 - y));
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
 * the moon in one row, the first corner cut at the top, the last at the foot; the one picked filled and underlined,
 * and in AUTO the one the sun makes now marked with a line round it */
static void d_look(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const box_t *b0 = &G.look[0];
    const int x0 = b0->x, x1 = G.look[BIGLS - 1].x + G.look[BIGLS - 1].w, y0 = b0->y, y1 = b0->y + b0->h, c = uu(8);
    if (!gfx_touches(cv, y0, y1)) return;
    const box_t *mq = &G.look[BIGL_NIGHT];              // the moon's bite: the plate's own paint shows through it
    const float bx = (float)mq->x + (float)mq->w / 2.0f - 0.5f + (float)uu(3.4f), by = (float)mq->y + (float)mq->h / 2.0f - (float)uu(1) - 0.5f - (float)uu(2.2f);
    const uint32_t paint = big_plate(cv, x0, y0, x1 - x0, y1 - y0, c, 0, K_TL | K_BR, bx, by);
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
    if (b->home_hint) chip(cv, &pb, b->place, 1, K_TL);
    else txt(cv, &FONT_MEDIUM, b->place, (float)pb.x, (float)uu(28), ink2(), 255, T_LEFT, T_SHADOW);
    gear(cv, &G.gear);
    d_look(u, cv);
    // the board's own words on the place's baseline: names quiet, values the mid ink, the slashes quieter
    static const char *const NAME[5] = { "", "", "UP ", "IN ", "OUT " };
    float x = (float)(pb.x + pb.w + (b->home_hint ? uu(14) : uu(18)));
    const float y = (float)uu(28);
    for (int k = 0; k < 5; k++) {
        if (k) x += (float)txt(cv, &FONT_SMALL, " / ", x, y, C_QUIET, 153, T_LEFT, T_SHADOW);
        if (NAME[k][0]) x += (float)txt(cv, &FONT_SMALL, NAME[k], x, y, C_QUIET, 255, T_LEFT, T_SHADOW);
        x += (float)txt(cv, &FONT_SMALL, b->words[k], x, y, C_DIM, 255, T_LEFT, T_SHADOW);
    }
    const int gx = BW - uu(44);
    for (int k = 0; k < 4; k++) {                      // the WiFi's bars
        const int on = k < b->bars;
        fill(cv, gx - uu(30) + k * uu(6), uu(28) - (k + 1) * uu(4), uu(4), (k + 1) * uu(4), on ? icon_ink() : C_QUIET, on ? 255 : 128);
    }
    txt(cv, &FONT_MEDIUM, b->clock, (float)(gx - uu(38)), (float)uu(23), ink2(), 255, T_RIGHT, T_SHADOW);
    if (b->date[0]) txt(cv, &FONT_TINY, b->date, (float)(gx - uu(38)), (float)uu(37), C_DIM, 255, T_RIGHT, T_SHADOW);
}

/* --- the windows --- */
static void window_title(canvas_t *cv, int k, const char *state, uint32_t sc)
{
    const box_t *w = &G.win[k];
    const int x = w->x + uu(14), y = w->y + uu(22);     // no tag before the name: a bar there reads as I
    const int nw = txt(cv, &FONT_SMALL, WIN_NAME[k], (float)x, (float)y, title_ink(), 255, T_LEFT, T_SPACED);
    const int sx = x + nw + uu(8), room = w->x + w->w - uu(10) - sx;
    if (sc == C_FOCUS) sc = ink2();                    // a state that is well: the values' ink. a trouble keeps its colour
    char s[32];
    snprintf(s, sizeof s, "%s", state);
    char *sp;
    while (tw(&FONT_SMALL, s, T_SPACED) > room && (sp = strrchr(s, ' ')) != NULL) *sp = 0;   // the last words go when they do not fit
    if (s[0] && tw(&FONT_SMALL, s, T_SPACED) <= room) txt(cv, &FONT_SMALL, s, (float)sx, (float)y, sc, 255, T_LEFT, T_SPACED);
}

static void src_chip(canvas_t *cv, int k, const char *s)   /* where the window's data comes from: quiet words at its foot */
{
    const box_t *w = &G.win[k];
    const int right = w->x + w->w - uu(12) - (WIN_CUT[k] == K_BR ? uu(10) : 0);   // clear of a cut there
    txt(cv, &FONT_TINY, s, (float)right, (float)(w->y + w->h - uu(12)), C_QUIET, 255, T_RIGHT, T_SPACED);
}

static void rows3(canvas_t *cv, int x, int y, const char *const k[3], const char *const v[3])   /* a name over its number, three */
{
    for (int i = 0; i < 3; i++, y += uu(38)) {
        txt(cv, &FONT_TINY, k[i], (float)x, (float)y, C_QUIET, 255, T_LEFT, T_SPACED);
        txt(cv, &FONT_SMALL, v[i], (float)x, (float)(y + uu(18)), ink2(), 255, T_LEFT, 0);
    }
}

static void d_radar(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const box_t *w = &G.win[W_RADAR];
    const float x = (float)G.dx[W_RADAR], y = (float)G.dy[W_RADAR], r = (float)G.sr;
    gfx_disc(cv, x, y, r, C_GLASS, 115);
    gfx_ring(cv, x, y, r, lw(1.5f), C_PRIM, 204);
    dash_ring(cv, x, y, r / 3.0f, (float)uu(2), (float)uu(4), C_QUIET, 179);
    dash_ring(cv, x, y, r * 2.0f / 3.0f, (float)uu(2), (float)uu(4), C_QUIET, 179);
    for (int d = 0; d < 360; d += 30) {
        const float r0 = r + (float)uu(2), r1 = r + (float)uu(d % 90 == 0 ? 7.0f : 4.0f), s = sinf((float)d * D2R), c = cosf((float)d * D2R);
        gfx_line(cv, x + s * r0, y - c * r0, x + s * r1, y - c * r1, 1.0f, C_PRIM, 204);
    }
    txt(cv, &FONT_SMALL, "N", x + 0.5f, y - r - (float)uu(9), ink2(), 255, T_CENTRE, 0);
    const float nx = x + r + (float)uu(12);
    float ny = (float)(w->y + uu(62));
    txt(cv, &FONT_TINY, "NEAREST", nx, ny, C_QUIET, 255, T_LEFT, T_SPACED);
    ny += (float)uu(20);
    for (int n = 0; n < b->nn; n++, ny += (float)uu(38)) {
        txt(cv, &FONT_SMALL, b->near_f[n], nx, ny, ink2(), 255, T_LEFT, 0);
        txt(cv, &FONT_SMALL, b->near_d[n], nx, ny + (float)uu(16), b->near_c[n], 255, T_LEFT, 0);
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
static void ring_piece(canvas_t *cv, float x, float y, float r, float w, float d0, float d1, uint32_t c)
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
    gfx_poly(cv, xy, 6, c, 255);
}

static void d_weather(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const float x = (float)G.dx[W_WEATHER], y = (float)G.dy[W_WEATHER], r = (float)G.dr;
    if (!gfx_touches(cv, (int)(y - r - uu(10)), (int)(y + r + uu(10)))) {
        // its rows stand beside it, higher
    } else {
        for (int h = 0; h < 24; h++) {                 // an hour a piece, in the colour it makes over the window's glass
            const int day = (float)h + 0.5f > b->rise_h && (float)h + 0.5f < b->set_h;
            ring_piece(cv, x, y, r, (float)uu(6), hour_a((float)h) + 1.15f, hour_a((float)(h + 1)) - 1.15f,
                       day ? mixc(C_BG0, C_LOW, 0.55f) : mixc(C_BG0, C_QUIET, 0.35f));
        }
        for (int h = 0; h < 24; h += 6) {              // noon and midnight in words, six and eighteen a tick
            const float a = hour_a((float)h) * D2R, s = sinf(a), c = cosf(a);
            if (h % 12 == 0) {
                char t[4];
                snprintf(t, sizeof t, "%02d", h);
                txt(cv, &FONT_TINY, t, x + s * (r - (float)uu(13)) + 0.5f, y - c * (r - (float)uu(13)) + (float)uu(4), C_DIM, 255, T_CENTRE, 0);
            } else {
                gfx_line(cv, x + s * (r - (float)uu(6)), y - c * (r - (float)uu(6)), x + s * (r - (float)uu(12)), y - c * (r - (float)uu(12)), 1.0f, C_DIM, 255);
            }
        }
        if (b->has_wx) {
            float px = 0, py = 0;
            for (int k = 0; k <= 96; k++) {            // the temperature's loop
                const float h = (float)k / 4.0f;
                const int i0 = (int)h % 24, i1 = (i0 + 1) % 24;
                const float t = (float)b->t10[i0] + (float)(b->t10[i1] - b->t10[i0]) * (h - floorf(h));
                const float rr = loop_r(b, t), a = hour_a(h) * D2R, qx = x + sinf(a) * rr, qy = y - cosf(a) * rr;
                // round ends, whole: square ends leave a notch at each bend, see-through pieces bead where they overlap
                if (k) gfx_line(cv, px, py, qx, qy, lw(1.5f), C_FOCUS, 255);
                px = qx;
                py = qy;
            }
            const int hh[2] = { b->lo_h, b->hi_h };
            const int16_t tt[2] = { b->lo10, b->hi10 };
            for (int i = 0; i < 2; i++) {              // the coldest and the warmest hour, as the site's dial says them
                const float a = hour_a((float)hh[i]) * D2R, rr = loop_r(b, (float)tt[i]), qx = x + sinf(a) * rr, qy = y - cosf(a) * rr;
                gfx_disc(cv, qx, qy, 2.2f * BS, C_FOCUS, 255);
                char t[8];
                deg_text(u, tt[i], t, sizeof t);
                txt(cv, &FONT_TINY, t, qx + sinf(a) * (float)uu(12) + 0.5f, qy - cosf(a) * (float)uu(12) + (float)uu(4), C_FOCUS, 255, T_CENTRE, 0);
            }
            txt(cv, &FONT_MEDIUM, b->now_t, x + 0.5f, y + (float)uu(8), ink2(), 255, T_CENTRE, 0);
        }
        txt(cv, &FONT_TINY, b->clock, x + 0.5f, y + (float)uu(26), C_DIM, 255, T_CENTRE, 0);
        if (b->sky) {                                  // the now hand, the same on every page
            const float a = hour_a(b->now_h) * D2R, s = sinf(a), c = cosf(a), r1 = r + (float)uu(5);
            gfx_line(cv, x + s * r * 0.42f, y - c * r * 0.42f, x + s * r1, y - c * r1, lw(1.5f), C_LOW, 255);
            gfx_disc(cv, x + s * r1, y - c * r1, (float)uu(3), C_LOW, 255);
        }
    }
    const char *const k[3] = { "FEELS", b->has_wx ? b->wind_k : "WIND", b->has_wx ? b->pres_k : "PRESSURE" };
    const char *const v[3] = { b->has_wx ? b->feels : "--", b->has_wx ? b->wind : "--", b->has_wx ? b->pres : "--" };
    rows3(cv, G.dx[W_WEATHER] + G.dr + uu(14), G.win[W_WEATHER].y + uu(62), k, v);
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
static void d_sky(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const float x = (float)G.dx[W_SKY], y = (float)G.dy[W_SKY], r = (float)G.dr;
    if (gfx_touches(cv, (int)(y - r - uu(14)), (int)(y + r + uu(14)))) {
        const uint32_t dome = mixc(C_BG0, DAY_DOME, b->sky_day);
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
        gfx_ring(cv, x, y, r, lw(1.5f), C_PRIM, 204);
        if (b->sky && b->sky_el > -0.833f) {           // the sun: the higher, the nearer the middle
            const float rr = r * fmaxf(0.0f, 90.0f - b->sky_el) / 90.0f;
            const float sx = x - sinf(b->sky_az * D2R) * rr, sy = y - cosf(b->sky_az * D2R) * rr;
            gfx_disc(cv, sx, sy, (float)uu(16), SUN_C, 28);
            gfx_disc(cv, sx, sy, (float)uu(11), SUN_C, 46);
            gfx_disc(cv, sx, sy, (float)uu(6), SUN_C, 255);
        }
        if (b->sky && b->sky_stars > 0.01f) {
            const float k = (r - (float)uu(3)) / 4096.0f;
            for (int l = 0; l < b->nl; l++)
                gfx_line(cv, x + b->lx[l][0] * k, y + b->lx[l][1] * k, x + b->lx[l][2] * k, y + b->lx[l][3] * k, 1.0f, C_PRIM,
                         al(0.45f * b->sky_stars));
            for (int s = 0; s < b->ns; s++) {
                const float m = (float)b->sa[s] / 255.0f;
                gfx_disc(cv, x + b->sx[s] * k, y + b->sy[s] * k, (0.6f + m * 0.9f) * BS, C_FOCUS, al((0.35f + m * 0.6f) * b->sky_stars));
            }
        }
        if (b->sky && b->moon_el > 0.0f) {             // the moon where it is now, as much of it lit; by day too
            const float rr = r * (90.0f - b->moon_el) / 90.0f;
            moon_disc(cv, x - sinf(b->moon_az * D2R) * rr, y - cosf(b->moon_az * D2R) * rr, (float)uu(8), b->moon_ph);
        }
        static const char *const NESW[4] = { "N", "E", "S", "W" };
        for (int i = 0; i < 4; i++) {
            const float a = (float)(i * 90) * D2R;
            txt(cv, &FONT_TINY, NESW[i], x - sinf(a) * (r + (float)uu(9)) + 0.5f, y - cosf(a) * (r + (float)uu(9)) + (float)uu(4), C_DIM, 255, T_CENTRE, 0);
        }
    }
    const char *const k[3] = { "SUNSET", "SUNRISE", b->third_k };
    const char *const v[3] = { b->sunset, b->sunrise, b->third_v };
    rows3(cv, G.dx[W_SKY] + G.dr + uu(14), G.win[W_SKY].y + uu(62), k, v);
}

static void ship_mark(canvas_t *cv, float x, float y, uint32_t col, int moving)   /* SHIPS' mark, its bow to the right */
{
    const float s = 1.4f * BS;
    if (moving) {
        gfx_tri(cv, x + 6.5f * s, y, x - 4.5f * s, y - 3.4f * s, x - 4.5f * s, y + 3.4f * s, mixc(col, C_FOCUS, 0.24f), 255);
        return;
    }
    const float w = fmaxf(1.0f, roundf(1.2f * BS * 2.0f) / 2.0f);
    gfx_line(cv, x + 6.5f * s, y, x - 4.5f * s, y - 3.4f * s, w, col, 235);
    gfx_line(cv, x - 4.5f * s, y - 3.4f * s, x - 4.5f * s, y + 3.4f * s, w, col, 235);
    gfx_line(cv, x - 4.5f * s, y + 3.4f * s, x + 6.5f * s, y, w, col, 235);
}

/* the ships: the nearest three, as SHIPS lists them, each its mark in what it carries' colour, filled under way, an
 * outline standing; its speed, or what it does instead, in that colour */
static void d_ships(const ui_t *u, canvas_t *cv)
{
    const bigdesk_t *b = &u->big;
    const box_t *w = &G.win[W_SHIPS];
    int y = w->y + uu(56);
    if (!b->nship) {
        txt(cv, &FONT_SMALL, b->state[W_SHIPS], (float)(w->x + uu(38)), (float)y, C_QUIET, 255, T_LEFT, 0);
        return;
    }
    for (int n = 0; n < b->nship; n++, y += uu(44)) {
        ship_mark(cv, (float)(w->x + uu(22)), (float)(y - uu(5)), b->ship_c[n], b->ship_moving[n]);
        txt(cv, &FONT_SMALL, b->ship_n[n], (float)(w->x + uu(38)), (float)y, ink2(), 255, T_LEFT, 0);
        txt(cv, &FONT_SMALL, b->ship_d[n], (float)(w->x + w->w - uu(12)), (float)y, ink2(), 255, T_RIGHT, 0);
        txt(cv, &FONT_SMALL, b->ship_s[n], (float)(w->x + uu(38)), (float)(y + uu(17)), b->ship_c[n], 255, T_LEFT, 0);
    }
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
    d_ground(u, &g);
    d_rings(u, &g);
    d_lines(&g);
    if (!bg_only) {                                    // under the windows' glass: the moving layer puts them over it
        d_pulses(u, &g);
        d_map_planes(u, &g);
    }
    d_top(u, &g);
    for (int k = 0; k < WINS; k++) {
        window_frame(&g, k, b->press == 1 + WIN_APP[k]);
        window_title(&g, k, k == W_SHIPS && b->nship ? b->ships_at : b->state[k], k == W_SHIPS && b->nship ? C_FOCUS : b->state_c[k]);
    }
    src_chip(&g, W_RADAR, u->net.server[0] ? u->net.server : "ADSB.LOL");
    src_chip(&g, W_WEATHER, "OPEN-METEO");
    src_chip(&g, W_SKY, "ON BOARD");
    src_chip(&g, W_SHIPS, "OPEN WATERS");
    for (int k = 0; k < 2; k++) chip(&g, &G.chip[k], CHIP_NAME[k], b->press == 1 + CHIP_APP[k], CHIP_CUT[k]);
    if (b->map) {                                      // whose map it is: the licence asks for the name to be read
        fill(&g, G.credit.x, G.credit.y, G.credit.w, G.credit.h, C_BG0, 115);
        txt(&g, &FONT_SMALL, CREDIT, (float)BW / 2.0f, (float)(G.credit.y + uu(14)), C_DIM, 242, T_CENTRE, 0);
    }
    d_owl(&g);
    d_radar(u, &g);
    d_weather(u, &g);
    d_sky(u, &g);
    d_ships(u, &g);
    if (!bg_only) {
        d_eyes(u, &g);
        d_sweep(u, &g);
        d_scope_planes(u, &g);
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

void bigdesk_top(ui_t *u, canvas_t *cv)
{
    if (!G.ready) return;
    canvas_t g = *cv;
    g.glass = 1;
    d_pulses(u, &g);
    d_map_planes(u, &g);
    // the windows and the owl stand over the sky: nothing of the planes in them, nor over the top line
    for (int k = 0; k < WINS; k++) clear_box(&g, G.win[k].x, G.win[k].y, G.win[k].w, G.win[k].h);
    clear_box(&g, G.owlbox.x, G.owlbox.y, G.owlbox.w, G.owlbox.h);
    clear_box(&g, 0, 0, GFX_PW, uu(40));
    d_eyes(u, &g);
    d_scope_planes(u, &g);
}

void bigdesk_top_info(const ui_t *u, ui_top_t *t)
{
    memset(t, 0, sizeof *t);
    t->beam = u->opt.sweep != SWEEP_OFF;               // the radar window's sweep, the panel's own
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
    if (in(&G.gear, gx, gy, uu(4))) return HIT_DESK + DESK_H_GEAR;
    for (int k = 0; k < BIGLS; k++) if (in(&G.look[k], gx, gy, 0) || (gy < G.look[k].y && in(&G.look[k], gx, gy + uu(6), 0))) return HIT_DESK + BIG_H_LOOK + k;
#if UI_WIFI_PAGE
    if (u->big.home_hint) {                            // SET YOUR HOME: the home's keyboard
        const box_t pb = place_box(u);
        if (in(&pb, gx, gy, uu(4))) return HIT_DESK + DESK_H_HOME;
    }
#endif
    for (int k = 0; k < WINS; k++) if (in(&G.win[k], gx, gy, 0)) return HIT_DESK + DESK_H_APP + WIN_APP[k];
    for (int k = 0; k < 2; k++) if (in(&G.chip[k], gx, gy, uu(4))) return HIT_DESK + DESK_H_APP + CHIP_APP[k];
    return HIT_NONE;
}

int bigdesk_act(ui_t *u, int hit)
{
    const int h = hit - HIT_DESK;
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
