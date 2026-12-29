/* the other pages: the list of flights, setup, the touch alignment */
#include "ui_int.h"
#include <stdlib.h>
#if RADAR_BIG
#include "ui_big.h"
#endif

/* --- the list: every plane, nearest first --- */

/* the columns were laid out on 320 wide, wider screens spread them. the round glass has room
 * for less: no column names, the name, the height and how far */
#define LX(x) ((x) * GFX_W / 320)   /* LIST_HEAD: ui_int.h, the scroll's end counts it too */

static int list_y(const ui_t *u, int k) { return LIST_Y0 + LIST_HEAD + k * LIST_ROW - u->list_scroll; }

int list_hit(const ui_t *u, int x, int y)
{
    (void)x;
    int b = bar_hit(x, y, 2);
    if (b >= 0) return HIT_BAR + b;
    if (y < LIST_Y0 + LIST_HEAD || y >= LIST_Y1) return HIT_NONE;
    int k = (y - LIST_Y0 - LIST_HEAD + u->list_scroll) / LIST_ROW;
    return k >= 0 && k < u->n_order ? HIT_ROW + k : HIT_NONE;
}

void list_draw(ui_t *u, canvas_t *cv)
{
    char buf[24];
    canvas_t lc;
    if (gfx_sub(cv, LIST_Y0 + LIST_HEAD, LIST_Y1 - 1, &lc)) {
        for (int k = 0; k < u->n_order; k++) {
            int y = list_y(u, k);
            if (!gfx_touches(&lc, y, y + LIST_ROW)) continue;
            const plane_t *p = &u->snap.p[u->order[k]];
            int pressed = ui_pressing(u) && u->t_hit == HIT_ROW + k;
            if (pressed || p->icao == u->sel) gfx_fill(&lc, PG_L + 4, y, PG_R - PG_L - 8, LIST_ROW - 2, C_PRIM, pressed ? 70 : 35);
            gfx_hline(&lc, PG_L + 6, PG_R - 7, y + LIST_ROW - 1, C_QUIET, 70);
            uint32_t col = alt_colour(u, p);
            silhouette(&lc, p->kind, PG_L + 14.0f, y + 10.0f, p->track, 0.9f, col, 255);
            char d[16];
#if RADAR_ROUND
            font_text_clip(&lc, &FONT_SMALL, PG_L + 26, y + 6, p->flight[0] ? p->flight : p->reg, C_FOCUS, 250, 58);
            fmt_alt(u, p, buf, sizeof buf, 1);
            font_text(&lc, &FONT_SMALL, PG_L + 88, y + 6, buf, col, 245);
            fmt_dist(u, from_home(u, p, NULL), d, sizeof d);
            char *sp = strchr(d, ' ');
            if (sp) *sp = 0;                            // the number, the unit is in the title
            font_text(&lc, &FONT_SMALL, PG_R - 6 - font_width(&FONT_SMALL, d), y + 6, d, C_DIM, 235);
            continue;
#endif
            font_text_clip(&lc, &FONT_MEDIUM, 28, y + 4, p->flight[0] ? p->flight : p->reg, C_FOCUS, 250, LX(102) - 32);
            font_text_clip(&lc, &FONT_SMALL, LX(102), y + 6, p->type[0] ? p->type : "----", C_DIM, 235, 34);
            fmt_alt(u, p, buf, sizeof buf, 1);
            font_text(&lc, &FONT_SMALL, LX(140), y + 6, buf, col, 245);
            if (p->has_spd) fmt_speed(u, p->gs, buf, sizeof buf); else snprintf(buf, sizeof buf, "--");
            font_text(&lc, &FONT_SMALL, LX(190), y + 6, buf, C_PRIM, 235);
            float brg;
            fmt_dist(u, from_home(u, p, &brg), d, sizeof d);   // from home, a plane followed or not
            snprintf(buf, sizeof buf, "%s %s", d, compass8(brg));
            font_text(&lc, &FONT_SMALL, GFX_W - 8 - font_width(&FONT_SMALL, buf), y + 6, buf, C_DIM, 235);
        }
        if (!u->n_order) micro_text(&lc, PG_L + 12, LIST_Y0 + 24, "NOTHING IN RANGE", C_DIM, 230, RADAR_ROUND ? 1 : 2);
    }
    char d[16], right[24];
    fmt_dist(u, range_km(&u->cfg), d, sizeof d);
    snprintf(right, sizeof right, "%d IN %s", u->n_order, d);
    page_header(cv, "FLIGHTS", right, C_FOCUS);
    if (!RADAR_ROUND && gfx_touches(cv, LIST_Y0, LIST_Y0 + 12)) {
        static const char *const H[5] = { "FLIGHT", "TYPE", "HEIGHT", "SPEED", "DISTANCE" };
        const int X[5] = { 28, LX(102), LX(140), LX(190), 0 };
        for (int i = 0; i < 4; i++) micro_text(cv, X[i], LIST_Y0 + 4, H[i], C_QUIET, 230, 1);
        micro_text(cv, GFX_W - 8 - micro_width(H[4], 1), LIST_Y0 + 4, H[4], C_QUIET, 230, 1);
    }
    if (RADAR_ROUND) snprintf(right, sizeof right, "ZOOM");            // the round bar is short
    else snprintf(right, sizeof right, "ZOOM %s", d);
    const char *L[2] = { right, "BACK" };
    bar(u, cv, L, 2, -1);
}

/* --- setup: one row a setting, what it does under its name. the rows sit in tabs: how it looks,
 * what it shows and where from, the units, the radar's own, the LED. the tabs are the bottom bar's buttons,
 * BACK the last --- */

enum { S_RANGE, S_GROUND, S_WATCH, S_DIST, S_ALT, S_SPEED, S_TEMP, S_PRES, S_WIND, S_RAIN,   /* the weather's units in WXU_* order */
       S_UP, S_FLIP, S_BACKLIGHT, S_NIGHT,
#if RADAR_BL_GPIO6
       S_DIMMING,                                     /* the Waveshare 7's backlight mod (config.h) */
#endif
#if RADAR_BIG
       S_DESKMAP,                                     /* the light on the big desk's own map (ui.h BIGL_*) */
#endif
       S_LABELS, S_THEME, S_LOOK, S_TURN_WX, S_TURN_LOOK, S_MAP, S_NAMES, S_CARDS, S_FRAMES,
       S_FL_LO, S_FL_HI, S_TYPE, S_BLOCK, S_AUTOPILOT, S_VECTORS, S_SWEEP, S_BEAMSPD, S_BEAM, S_CLOCK, S_LOST, S_CONFLICT,
       S_SOURCE, S_SERVER, S_HOME,
#if DESK_SQUARE
       S_SHIPS,                                       /* where SHIPS looks: home, or a point of its own */
#endif
       S_WIFI, S_HELP,
       S_WX_STORM, S_WX_PRESSURE, S_WX_AIR, S_WX_RADIATION,   /* in the order of WXA_* (weather.h) */
#if UI_EVENTS
       S_LED_SOS, S_LED_RANGE, S_LED_UP, S_LED_DOWN, S_LED_NEAR, S_LED_NEAR_KM, S_LED_NODATA, S_LED_WEATHER, S_LED_SCREEN,
       S_LED_LEVEL, S_LED_HOLD, S_LED_TEST,
#if RADAR_LED_RED_PIN
       S_LED_RED,
#endif
#endif
       S_TOUCH, S_ABOUT, S_ROWS };
// a row's keys are HIT_SDEC, HIT_SINC, HIT_SBTN + its number: more rows than a range holds and a press lands on another
_Static_assert(S_ROWS <= HIT_SINC - HIT_SDEC && S_ROWS <= HIT_SBTN - HIT_SINC && S_ROWS <= HIT_NET - HIT_SBTN,
               "more SET rows than the HIT_ ranges in ui_int.h hold");
enum { K_NUM, K_BTN, K_INFO };
/* the tabs, in the order of the bar. the round glass's bar has no room for a third and it has no
 * gear: the radar's rows and the units go under VIEW there, its alarms (it has no LED) under DATA */
#if RADAR_ROUND
enum { T_VIEW, T_DATA, T_LED = T_DATA, T_RADAR = T_VIEW, T_UNITS = T_VIEW };
#define TABS 2
#else
enum { T_VIEW, T_DATA, T_UNITS, T_RADAR, T_LED };
#define TABS (UI_EVENTS ? 5 : 4)
#endif

static const struct { const char *label, *desc; int kind, tab; } ROWS[S_ROWS] = {
    { "RANGE",       RADAR_TUBE ? "or - and + on the side" : "or drag inside the scope", K_NUM, T_VIEW },   /* tube_side.c */
    { "ON GROUND",   "planes parked or taxiing",     K_BTN, T_DATA },
    { "WATCH",       "",                             UI_WIFI_PAGE ? K_BTN : K_INFO, T_DATA },   /* planes to follow */
    { "DISTANCE",    "km, nautical miles or miles",  K_BTN, T_UNITS },
    { "ALTITUDE",    "feet or metres",               K_BTN, T_UNITS },
    { "SPEED",       "the planes': knots, km/h or mph", K_BTN, T_UNITS },
    /* the weather's units (ui.h TEMP_* ...): AUTO is home's country's own; the page's radar has no forecast */
    { "TEMPERATURE", "C or F, AUTO: home's country", K_BTN, RADAR_WEB ? -1 : T_UNITS },
    { "PRESSURE",    "hPa, mmHg at home's height, inHg", K_BTN, RADAR_WEB ? -1 : T_UNITS },
    { "WIND",        "km/h, m/s, mph or knots",      K_BTN, RADAR_WEB ? -1 : T_UNITS },
    { "RAIN",        "millimetres or inches",        K_BTN, RADAR_WEB ? -1 : T_UNITS },
    { "MAP UP",      "or drag the scope's rim",      K_NUM, T_VIEW },
    { "SCREEN",      "mounted upside down?",         K_BTN, T_VIEW },
    /* the screen's light: only where it turns down, and the site's radar has none */
    { "BACKLIGHT",   "how bright the screen is",     K_BTN, RADAR_HAS_DIM && !RADAR_WEB ? T_VIEW : -1 },
    { "NIGHT",       "dimmer from dusk till dawn",   K_BTN, RADAR_HAS_DIM && !RADAR_WEB ? T_VIEW : -1 },
#if RADAR_BL_GPIO6
    { "DIMMING",     "the picture, or a GPIO 6 mod", K_BTN, RADAR_WEB ? -1 : T_VIEW },     /* issue #15's wire. the twin has no light */
#endif
#if RADAR_BIG
    { "DESK MAP",    "day or night, AUTO by the sun", K_BTN, T_VIEW },
#endif
    { "LABELS",      "names beside the planes",      K_BTN, T_VIEW },
#if RADAR_TUBE
    { "COLOURS",     "one of three, the whole board", K_BTN, T_VIEW },
#else
    { "COLOURS",     "five colour themes",           K_BTN, T_VIEW },
#endif
    { "LOOK",        "radar, two maps, the weather", K_BTN, T_VIEW },
    /* the weather and the look take turns by themselves (ui.c ui_turn). the page's radar has no forecast of its
     * own and turns with the board it shows */
    { "WEATHER FOR", "comes by itself, then the look", K_NUM, RADAR_WEB ? -1 : T_VIEW },
    { "LOOK FOR",    "then the weather again",       K_NUM, RADAR_WEB ? -1 : T_VIEW },
    { "MAP",         "OpenStreetMap under the scope", K_BTN, T_VIEW },
    { "MAP NAMES",   "town names on the dark maps",  K_BTN, T_VIEW },   /* ui.h NAMES_* */
    /* issue #20: ui.h scope_opt_t cards. paper draws its own cards, black on white (ui_paper.c): there the row
     * changed nothing (the review of 2026-12-02) */
    { "CARDS",       "under labels: solid or clear", K_BTN, RADAR_EPAPER ? -1 : T_VIEW },
    /* issue #21: the desk boards' buttons and corners, burning or thin as up to 0.17. the boards without touch have
     * only the thin ones; paper prints its own in its four greys */
    { "FRAMES",      "buttons, corners: glow or plain", K_BTN, UI_DESK && !RADAR_EPAPER ? T_VIEW : -1 },
    { "LOWEST",      "planes under this are hidden", K_NUM, T_RADAR },
    { "HIGHEST",     "planes over this are hidden",  K_NUM, T_RADAR },
    { "TYPE",        "labels: the type, not the height", K_BTN, T_RADAR },   /* issue #12 */
    { "DATA BLOCK",  "labels: climbing and speed",   K_BTN, T_RADAR },
    { "AUTOPILOT",   "labels: the height it is set to", K_BTN, T_RADAR },
    { "VECTORS",     "a line ahead of each plane",   K_BTN, T_RADAR },
    /* issue #14: the beam very visible. paper has none (ui_scope.c disc) */
#if RADAR_BIG
    { "SWEEP",       "the beam: off, soft, medium or classic", K_BTN, T_RADAR },   /* 0.19: the big face's own two */
#else
    { "SWEEP",       "the beam: full, dim or off",   K_BTN, RADAR_EPAPER ? -1 : T_RADAR },
#endif
    { "BEAM SPEED",  "once round in 6, 12 or 20 s",   K_BTN, RADAR_EPAPER ? -1 : T_RADAR },
    { "BEAM STEPS",  "planes move as the beam passes", K_BTN, T_RADAR },
    { "CLOCK",       "the time in UTC",              K_BTN, T_RADAR },
    { "LOST PLANES", "dim when no fresh position",   K_BTN, T_RADAR },
    { "CONFLICT",    "two planes closing turn red",  K_BTN, T_RADAR },
    { "DATA",        "free, or FR24 with a key",     K_BTN, T_DATA },
    { "FREE SERVER", "tried first, others back up",  K_BTN, T_DATA },
    { "HOME",        "",                             UI_WIFI_PAGE ? K_BTN : K_INFO, T_DATA },   /* typed on the WiFi keyboard */
#if DESK_SQUARE
    { "SHIPS AT",    "",                             K_BTN, T_DATA },   /* the same keyboard, or HOME */
#endif
    { "WIFI",        "",                             UI_WIFI_PAGE ? K_BTN : K_INFO, T_DATA },
    /* the site's map of boards: country and board type, only when on. the page's radar has no board to count */
    { "COUNT ME",    "country, board: the site's map", K_BTN, RADAR_WEB ? -1 : T_DATA },
    /* the weather's warnings on every look (weather.h); the page's radar has no forecast. the round
     * glass's row has twelve letters before its switch: the pressure and the radiation by their units */
    { "STORM ALERT", "gusts from 75 km/h, thunder",  K_BTN, RADAR_WEB ? -1 : T_DATA },
    { RADAR_ROUND ? "HPA ALERT" : "PRESSURE ALERT", "6 hPa up or down in 12 hours", K_BTN, RADAR_WEB ? -1 : T_DATA },
    { "AIR ALERT",   "the air poor or worse",        K_BTN, RADAR_WEB ? -1 : T_DATA },
    { RADAR_ROUND ? "GAMMA ALERT" : "RADIATION ALERT", "over 0.3 \xC2\xB5Sv/h near home", K_BTN, RADAR_WEB ? -1 : T_DATA },
#if UI_EVENTS
    /* the LED's events (core/light.h), each on or off, in the order they win: the LED on the back lights, and the
     * screen too (ON SCREEN). no LED: the screen alone, under ALARM (the round: DATA) */
    { "SOS",         "7500 7600 7700 round home: red", K_BTN, T_LED },
    { "IN RANGE",    "a watched plane comes: green", K_BTN, T_LED },
    { "TAKE-OFF",    "a watched plane takes off: blue", K_BTN, T_LED },
    { "LANDING",     "a watched plane lands: cyan",  K_BTN, T_LED },
    { "ANY NEAR",    "any plane in the air near: white", K_BTN, T_LED },
    { "HOW NEAR",    "from home, for ANY NEAR",      K_BTN, T_LED },
    { "NO DATA",     "no WiFi or no answer: amber",  K_BTN, T_LED },
    { "WEATHER",     "a weather warning: yellow",    K_BTN, T_LED },
    { "ON SCREEN",   RADAR_ROUND ? "the rim lights in its colour" :
                     UI_DESK ? "the house lights too, or the owl" :
                     RADAR_HAS_LED ? "the look's button lights too" : "the look's button lights in its colour", K_BTN,
                     UI_SCREEN_ALARM ? T_LED : -1 },
    { "BRIGHTNESS",  "low for the night",            K_BTN, RADAR_HAS_LED ? T_LED : -1 },
    { "HOW LONG",    "till touched, 10 s, while it lasts", K_BTN, T_LED },
    { "TEST",        "red, green, blue in turn",     K_BTN, RADAR_HAS_LED ? T_LED : -1 },
#if RADAR_LED_RED_PIN
    { "RED ON",      "no red in TEST: the other",    K_BTN, T_LED },   /* GPIO 4 or 22: light.h */
#endif
#endif
    { "TOUCH",       "align the touch screen",       K_BTN, T_VIEW },
    { "ABOUT",       "",                             RADAR_HAS_TOUCH ? K_BTN : K_INFO, T_DATA },   /* the version, the site */
};

#if RADAR_BIG
/* the big face's SET (0.19, its mock's settings.js, the section at the end of this file): six tabs of its own, each row
 * above in one of them in the mock's order, WEATHER FOR and LOOK FOR under the LOOK they take turns with. a row this
 * board has not (its tab -1 above) is left out. u->setup_tab is one of these there, u->setup_pick the row shown */
enum { BT_SCREEN, BT_RADAR, BT_PLANES, BT_UNITS, BT_ALARM, BT_DATA, BTABS };
#define BT_MAX 20
static const int8_t BT_ROWS[BTABS][BT_MAX] = {
#if RADAR_TUBE
    /* the tube's board: the six tabs, as the other big faces have them (asked for on 2026-12-24: the radar's, the planes',
     * the units' and the alarms' rows were in the windows' SET alone), each with the rows the tube does something with.
     * what it draws its own way, its look, the beam, the labels' words and the lines ahead, is in the windows' SET (the
     * end of this file). those keep the rows about their window too: the same settings, a press nearer */
    { S_BACKLIGHT, S_NIGHT,
#if RADAR_BL_GPIO6
      S_DIMMING,
#endif
      S_DESKMAP, S_FLIP, S_THEME, S_TOUCH, -1 },
    { S_RANGE, S_UP, S_MAP, S_TURN_WX, S_TURN_LOOK, -1 },
    { S_GROUND, S_FL_LO, S_FL_HI, S_WATCH, -1 },
    { S_DIST, S_ALT, S_SPEED, S_TEMP, S_PRES, S_WIND, S_RAIN, -1 },
    {
#if UI_EVENTS
      S_LED_SOS, S_LED_RANGE, S_LED_UP, S_LED_DOWN, S_LED_NEAR, S_LED_NEAR_KM, S_LED_NODATA, S_LED_WEATHER,
#endif
      S_WX_STORM, S_WX_PRESSURE, S_WX_AIR, S_WX_RADIATION,
#if UI_EVENTS
      S_LED_HOLD,                                      /* no ON SCREEN: the side's lamp lights in any case (main.c) */
#endif
      -1 },
    { S_WIFI, S_HOME,
#if DESK_SQUARE
      S_SHIPS,
#endif
      S_SOURCE, S_SERVER, S_HELP, S_ABOUT, -1 },
#else
    { S_BACKLIGHT, S_NIGHT,
#if RADAR_BL_GPIO6
      S_DIMMING,
#endif
      S_DESKMAP, S_FLIP, S_THEME, S_FRAMES, S_TOUCH, -1 },
    { S_RANGE, S_UP, S_LOOK, S_TURN_WX, S_TURN_LOOK, S_MAP, S_NAMES, S_SWEEP, S_BEAMSPD, S_BEAM, S_CLOCK, -1 },
    { S_LABELS, S_CARDS, S_TYPE, S_BLOCK, S_AUTOPILOT, S_VECTORS, S_LOST, S_CONFLICT, S_GROUND, S_FL_LO, S_FL_HI, S_WATCH, -1 },
    { S_DIST, S_ALT, S_SPEED, S_TEMP, S_PRES, S_WIND, S_RAIN, -1 },
    {
#if UI_EVENTS
      S_LED_SOS, S_LED_RANGE, S_LED_UP, S_LED_DOWN, S_LED_NEAR, S_LED_NEAR_KM, S_LED_NODATA, S_LED_WEATHER,
#endif
      S_WX_STORM, S_WX_PRESSURE, S_WX_AIR, S_WX_RADIATION,
#if UI_EVENTS
      S_LED_SCREEN, S_LED_LEVEL, S_LED_HOLD, S_LED_TEST,
#if RADAR_LED_RED_PIN
      S_LED_RED,
#endif
#endif
      -1 },
    { S_WIFI, S_HOME,
#if DESK_SQUARE
      S_SHIPS,
#endif
      S_SOURCE, S_SERVER, S_HELP, S_ABOUT, -1 },
#endif
};

// the k-th row of tab t this board has, -1 past the last
static int brow(int t, int k)
{
    for (int j = 0; j < BT_MAX && BT_ROWS[t][j] >= 0; j++) {
        const int i = BT_ROWS[t][j];
        if (ROWS[i].tab >= 0 && k-- == 0) return i;
    }
    return -1;
}

static int brows(int t)
{
    int n = 0;
    while (brow(t, n) >= 0) n++;
    return n;
}

/* the tab shown: the one asked for if it has rows on this board, else the first that has */
static int bt_tab(const ui_t *u)
{
    if (u->setup_tab >= 0 && u->setup_tab < BTABS && brows(u->setup_tab)) {
        return u->setup_tab;
    }
    for (int t = 0; t < BTABS; t++) {
        if (brows(t)) {
            return t;
        }
    }
    return 0;
}

static int bt_of(int row, int *at)                     /* the tab a row is in, and where in it */
{
    for (int t = 0; t < BTABS; t++)
        for (int k = 0, i; (i = brow(t, k)) >= 0; k++)
            if (i == row) {
                if (at) *at = k;
                return t;
            }
    if (at) *at = 0;
    return BT_DATA;
}

static void bigset_at(ui_t *u, int t, int row);        /* the tab t, row picked in it and in view (-1: its first, the top) */
static void bigset_draw(ui_t *u, canvas_t *cv);
static int  bigset_hit(const ui_t *u, int x, int y);
static int  bigset_act(ui_t *u, int hit, int longp, ui_cmd_t *cmd);   /* 1: done there */
#endif

#define SB_X  (PG_R - 84)                     /* the keys of a row */
#define SB_W  38
#define SK_H  (RADAR_ROUND ? 26 : 30)
#define SK_Y  ((ROW_H - SK_H) / 2)

// the k-th row seen in the tab shown: its S_ number, -1 past the last
static int row_at(const ui_t *u, int k)
{
    for (int i = 0; i < S_ROWS; i++) if (ROWS[i].tab == u->setup_tab && k-- == 0) return i;
    return -1;
}

int setup_rows(const ui_t *u)
{
    int n = 0;
    for (int i = 0; i < S_ROWS; i++) n += ROWS[i].tab == u->setup_tab;
    return n;
}

static int row_y(const ui_t *u, int k) { return LIST_Y0 + k * ROW_H - u->setup_scroll; }

int setup_hit(const ui_t *u, int x, int y)
{
#if RADAR_BIG
    return bigset_hit(u, x, y);
#endif
    int b = bar_hit(x, y, TABS + 1);
    if (b >= 0) return HIT_BAR + b;
    if (y < LIST_Y0 || y > BAR_Y - 3) return HIT_NONE;
    int i = row_at(u, (y - LIST_Y0 + u->setup_scroll) / ROW_H);
    if (i < 0 || x < SB_X - 4) return HIT_NONE;
    if (ROWS[i].kind == K_NUM) return x < SB_X + SB_W + 2 ? HIT_SDEC + i : HIT_SINC + i;
    if (ROWS[i].kind == K_BTN) return HIT_SBTN + i;
    return HIT_NONE;
}

int setup_repeats(int hit) { return hit >= HIT_SDEC && hit < HIT_SBTN; }

#if UI_EVENTS
// the LED event a row switches on and off, -1 for the rows that are not one
static int led_event(int i)
{
    switch (i) {
    case S_LED_SOS:    return LIGHT_SOS;
    case S_LED_RANGE:  return LIGHT_RANGE;
    case S_LED_UP:     return LIGHT_UP;
    case S_LED_DOWN:   return LIGHT_DOWN;
    case S_LED_NEAR:   return LIGHT_NEAR;
    case S_LED_NODATA: return LIGHT_NODATA;
    case S_LED_WEATHER: return LIGHT_WEATHER;
    default:           return -1;
    }
}
#endif

/* the big face's ALIGN asks first: a press says START on its key, a second within six seconds aligns (setup_act). one
 * touch began it at once and the crosses took the taps after it */
static int touch_asked(const ui_t *u) { return RADAR_BIG && u->cal_ask && u->now - u->cal_ask < 6000u; }

#if RADAR_BIG
static const char *const DESKMAP_NAME[BIGLS] = { "AUTO", "DAY", "DUSK", "NIGHT" };
#endif

static void value_text(const ui_t *u, int i, char *b, int sz)
{
    const fr_cfg_t *c = &u->cfg;
    b[0] = 0;
    switch (i) {
    case S_RANGE:  fmt_dist(u, range_said(c), b, sz); break;
    case S_GROUND: snprintf(b, (size_t)sz, c->ground ? "SHOW" : "HIDE"); break;
    case S_DIST:   snprintf(b, (size_t)sz, "%s", unit_name(c->dist_unit)); break;
    case S_ALT:    snprintf(b, (size_t)sz, c->alt_unit ? "M" : "FT"); break;
    case S_SPEED:  snprintf(b, (size_t)sz, "%s", speed_name(u->opt.speed_unit)); break;
    case S_TEMP: case S_PRES: case S_WIND: case S_RAIN: wx_unit_text(u, WXU_TEMP + (i - S_TEMP), b, sz); break;
    case S_UP:     if (c->up) snprintf(b, (size_t)sz, "%03d\xC2\xB0", c->up); else snprintf(b, (size_t)sz, "NORTH"); break;
    case S_FLIP:   snprintf(b, (size_t)sz, c->flip ? "FLIPPED" : "NORMAL"); break;
    case S_BACKLIGHT: snprintf(b, (size_t)sz, "%d%%", ui_backlight_pct(u->backlight)); break;
    case S_NIGHT:
        if (u->night) snprintf(b, (size_t)sz, "%d%%", ui_backlight_pct(u->night));
        else snprintf(b, (size_t)sz, "OFF");
        break;
#if RADAR_BL_GPIO6
    case S_DIMMING: snprintf(b, (size_t)sz, u->bl_pwm ? "GPIO 6" : "PICTURE"); break;
#endif
#if RADAR_BIG
    case S_DESKMAP: snprintf(b, (size_t)sz, "%s", DESKMAP_NAME[u->big.look % BIGLS]); break;
#endif
    case S_LABELS: snprintf(b, (size_t)sz, c->labels ? "PICKED" : "ALL"); break;
    case S_THEME:  snprintf(b, (size_t)sz, "%s", UI_THEME[u->theme].name); break;
    case S_LOOK:   snprintf(b, (size_t)sz, "%s", LOOK_NAME[c->look < LOOKS ? c->look : 0]); break;
    case S_TURN_WX:
        if (u->turn_wx) snprintf(b, (size_t)sz, "%d MIN", u->turn_wx);
        else snprintf(b, (size_t)sz, "OFF");
        break;
    case S_TURN_LOOK: snprintf(b, (size_t)sz, "%d MIN", u->turn_look); break;
    case S_MAP:    snprintf(b, (size_t)sz, c->map ? "ON" : "OFF"); break;
    case S_NAMES: {
        static const char *const NAME[NAMES_STYLES] = { "SOFT", "THIN", "BOLD" };
        snprintf(b, (size_t)sz, "%s", NAME[u->names < NAMES_STYLES ? u->names : 0]);
        break;
    }
    case S_FL_LO:
    case S_FL_HI: {
        int fl = i == S_FL_LO ? u->opt.fl_lo : u->opt.fl_hi;
        if (fl) fmt_height(u, fl * 100, b, sz);
        else snprintf(b, (size_t)sz, "ALL");
        break;
    }
    case S_TYPE:      snprintf(b, (size_t)sz, u->opt.type ? "ON" : "OFF"); break;
    case S_CARDS:     snprintf(b, (size_t)sz, u->opt.cards ? "CLEAR" : "SOLID"); break;
    case S_FRAMES:    snprintf(b, (size_t)sz, u->opt.frames ? "PLAIN" : "GLOW"); break;
    case S_BLOCK:     snprintf(b, (size_t)sz, u->opt.block ? "ON" : "OFF"); break;
    case S_AUTOPILOT: snprintf(b, (size_t)sz, u->opt.autopilot ? "ON" : "OFF"); break;
    case S_VECTORS:   snprintf(b, (size_t)sz, u->opt.vectors ? "ON" : "OFF"); break;
    case S_SWEEP: {
#if RADAR_BIG
        static const char *const NAME[SWEEPS] = { "SOFT", "DIM", "OFF", "MEDIUM", "CLASSIC" };   // FULL the softest of three here
#else
        static const char *const NAME[SWEEPS] = { "FULL", "DIM", "OFF", "FULL", "FULL" };   // FULL, not BRIGHT: short on its key
#endif
        snprintf(b, (size_t)sz, "%s", NAME[u->opt.sweep < SWEEPS ? u->opt.sweep : 0]);
        break;
    }
    case S_BEAMSPD: {
        static const char *const NAME[BEAM_SPEEDS] = { "FAST", "MEDIUM", "SLOW" };
        snprintf(b, (size_t)sz, "%s", NAME[u->opt.beam_speed < BEAM_SPEEDS ? u->opt.beam_speed : BEAM_MEDIUM]);
        break;
    }
    case S_BEAM:      snprintf(b, (size_t)sz, u->opt.beam_step ? "ON" : "OFF"); break;
    case S_CLOCK:     snprintf(b, (size_t)sz, u->opt.clock ? "ON" : "OFF"); break;
    case S_LOST:      snprintf(b, (size_t)sz, u->opt.lost ? "ON" : "OFF"); break;
    case S_CONFLICT:  snprintf(b, (size_t)sz, u->opt.conflict ? "ON" : "OFF"); break;
    case S_SOURCE: snprintf(b, (size_t)sz, c->source == SRC_FR24 ? "FR24" : "FREE"); break;
    case S_SERVER: snprintf(b, (size_t)sz, "%s", SERVER_NAME[c->server < FREE_SERVERS ? c->server : 0]); break;
    case S_TOUCH:  snprintf(b, (size_t)sz, "%s", touch_asked(u) ? "START" : "ALIGN"); break;
    case S_WIFI:   snprintf(b, (size_t)sz, u->net.configured ? "CHANGE" : "SET UP"); break;
    case S_HOME:   snprintf(b, (size_t)sz, "CHANGE"); break;
#if DESK_SQUARE
    case S_SHIPS:  snprintf(b, (size_t)sz, "CHANGE"); break;
#endif
    case S_WATCH:  snprintf(b, (size_t)sz, u->watch.n ? "CHANGE" : "SET UP"); break;
    case S_HELP:   snprintf(b, (size_t)sz, u->help == 1 ? "ON" : "OFF"); break;
    case S_WX_STORM: case S_WX_PRESSURE: case S_WX_AIR: case S_WX_RADIATION:
        snprintf(b, (size_t)sz, u->alerts & (1u << (i - S_WX_STORM)) ? "ON" : "OFF");
        break;
    case S_ABOUT:  if (ui_update(u)) update_text(u, b, sz, 1); else snprintf(b, (size_t)sz, "OPEN"); break;
#if UI_EVENTS
    case S_LED_SOS: case S_LED_RANGE: case S_LED_UP: case S_LED_DOWN: case S_LED_NEAR: case S_LED_NODATA: case S_LED_WEATHER:
        snprintf(b, (size_t)sz, u->light.on[led_event(i)] ? "ON" : "OFF");
        break;
    case S_LED_SCREEN: snprintf(b, (size_t)sz, u->screen_alarm ? "ON" : "OFF"); break;
    case S_LED_NEAR_KM: snprintf(b, (size_t)sz, "%d %s", light_near_units(&u->light), unit_name(c->dist_unit)); break;
    case S_LED_LEVEL: {
        static const char *const L[LIGHT_LEVELS] = { "LOW", "MID", "HIGH" };
        snprintf(b, (size_t)sz, "%s", L[u->light.level < LIGHT_LEVELS ? u->light.level : LIGHT_MID]);
        break;
    }
    case S_LED_HOLD: {
        static const char *const H[LIGHT_HOLDS] = { "TOUCH", "10 S", "WHILE" };
        snprintf(b, (size_t)sz, "%s", H[u->light.hold < LIGHT_HOLDS ? u->light.hold : LIGHT_TOUCH]);
        break;
    }
    case S_LED_TEST: snprintf(b, (size_t)sz, "TEST"); break;
#if RADAR_LED_RED_PIN
    case S_LED_RED:  snprintf(b, (size_t)sz, "GPIO %d", light_red_gpio(&u->light)); break;
#endif
#endif
    default: break;
    }
}

/* SET's icons, its coloured + and -, and switches whose word says their state: the colour glass. the round glass
 * reads well as it is and keeps its rows as they were; paper prints its own grey */
#define SET_ICONS (!RADAR_ROUND && !RADAR_EPAPER)

#if SET_ICONS
/* --- an icon beside each row's name, drawn in lines as the scope is: the theme's colour, and an accent of the
 * palette (ui_int.h P_*) where it says something: the sun amber, the moon violet, north red. a colour of a row's
 * own only where the setting is a colour: COLOURS, the LED's events. 18 x 18 layout pixels round (cx, cy) --- */
#define IC_W 1.6f                                      /* an icon's lines */
#define IC_X 24                                        /* how far the name moves right for it */

static void ic(canvas_t *cv, float x0, float y0, float x1, float y1, uint32_t c) { gfx_line(cv, x0, y0, x1, y1, IC_W, c, 235); }

static void ic_box(canvas_t *cv, float x0, float y0, float x1, float y1, uint32_t c)
{
    ic(cv, x0, y0, x1, y0, c);
    ic(cv, x1, y0, x1, y1, c);
    ic(cv, x1, y1, x0, y1, c);
    ic(cv, x0, y1, x0, y0, c);
}

static void ic_plane(canvas_t *cv, float x, float y, float heading, float size, uint32_t c)
{
    silhouette(cv, KIND_JET, x, y, heading, size, c, 255);   // the scope's own plane
}

static void ic_cloud(canvas_t *cv, float cx, float cy, uint32_t c)
{
    gfx_arc(cv, cx - 3.0f, cy + 1.0f, 3.8f, 200.0f, 360.0f, IC_W, c, 255);
    gfx_arc(cv, cx + 2.0f, cy - 0.5f, 4.8f, 300.0f, 450.0f, IC_W, c, 255);
    ic(cv, cx - 6.8f, cy + 4.8f, cx + 6.8f, cy + 4.8f, c);
    ic(cv, cx - 6.8f, cy + 4.8f, cx - 6.8f, cy + 2.2f, c);
    ic(cv, cx + 6.8f, cy + 4.8f, cx + 6.8f, cy + 1.5f, c);
}

static void ic_sun(canvas_t *cv, float cx, float cy, uint32_t c, int rays)
{
    gfx_disc(cv, cx, cy, 3.2f, c, 255);
    for (int k = 0; k < rays; k++) {
        const float a = (float)k * 6.2831853f / (float)rays, s = sinf(a), co = cosf(a);
        ic(cv, cx + 5.4f * s, cy - 5.4f * co, cx + 8.4f * s, cy - 8.4f * co, c);
    }
}

/* a crescent moon lit on the left, as the sun is a filled disc: the moon's disc less one a little up and right of its
 * middle. in strips from horn to horn, each between the two edges and a little over the next: convex pieces with no
 * seam, the horns sharp where the edges meet (two arcs ran past them: a hook). a horn is one corner of its strip: the
 * fill takes no edge of no length */
static void ic_moon(canvas_t *cv, float cx, float cy, uint32_t c)
{
    const float R = 7.5f, r = 6.6f, sx = 3.8f, sy = -2.4f;       // the shadow's middle from the moon's, its radius
    const float D = sqrtf(sx * sx + sy * sy), ux = sx / D, uy = sy / D, vx = -uy, vy = ux;
    const float a = (R * R - r * r + D * D) / (2.0f * D), h = sqrtf(R * R - a * a);   // a horn: a towards the shadow, h across
    const float am = atan2f(h, a), as = atan2f(h, a - D);  // the horns' angles round the moon's middle and round the shadow's
    const int N = 10;
    for (int k = 0; k < N; k++) {
        const float t[2] = { (float)k / (float)N, fminf(1.0f, ((float)k + 1.25f) / (float)N) };
        float p[2][2], q[2][2];
        for (int e = 0; e < 2; e++) {
            const float m = am + (6.2831853f - 2.0f * am) * t[e], s = as + (6.2831853f - 2.0f * as) * t[e];
            const float pu = R * cosf(m), pv = R * sinf(m), qu = D + r * cosf(s), qv = r * sinf(s);
            p[e][0] = cx + pu * ux + pv * vx;              // on the moon's edge
            p[e][1] = cy + pu * uy + pv * vy;
            q[e][0] = cx + qu * ux + qv * vx;              // on the shadow's
            q[e][1] = cy + qu * uy + qv * vy;
        }
        float xy[8];
        int n = 0;
        xy[n++] = p[0][0];
        xy[n++] = p[0][1];
        xy[n++] = p[1][0];
        xy[n++] = p[1][1];
        if (k < N - 1) {                               // the last strip ends on a horn
            xy[n++] = q[1][0];
            xy[n++] = q[1][1];
        }
        if (k > 0) {                                   // and the first begins on one
            xy[n++] = q[0][0];
            xy[n++] = q[0][1];
        }
        gfx_poly(cv, xy, n / 2, c, 255);
    }
}

static void ic_clock(canvas_t *cv, float cx, float cy)
{
    gfx_ring(cv, cx, cy, 7.5f, IC_W, C_PRIM, 235);
    ic(cv, cx, cy, cx, cy - 5.0f, P_AMBER);
    ic(cv, cx, cy, cx + 3.8f, cy + 1.5f, P_AMBER);
}

static void ic_gauge(canvas_t *cv, float cx, float cy, uint32_t needle)   // a barometer's face
{
    gfx_arc(cv, cx, cy + 3.0f, 7.5f, 270.0f, 450.0f, IC_W, C_PRIM, 235);
    ic(cv, cx - 7.5f, cy + 3.0f, cx - 5.5f, cy + 3.0f, C_PRIM);
    ic(cv, cx + 5.5f, cy + 3.0f, cx + 7.5f, cy + 3.0f, C_PRIM);
    ic(cv, cx, cy - 4.5f, cx, cy - 2.5f, C_PRIM);
    ic(cv, cx, cy + 3.0f, cx + 4.2f, cy - 2.2f, needle);
    gfx_disc(cv, cx, cy + 3.0f, 1.6f, needle, 255);
}

static void ic_ruler(canvas_t *cv, float cx, float cy, uint32_t ticks)
{
    ic_box(cv, cx - 8.5f, cy - 3.5f, cx + 8.5f, cy + 3.5f, C_PRIM);
    for (int k = 0; k < 4; k++) {
        const float x = cx - 5.0f + 3.5f * (float)k;
        ic(cv, x, cy - 3.5f, x, cy - (k & 1 ? 0.5f : 1.5f), ticks);
    }
}

static void ic_bolt(canvas_t *cv, float cx, float cy, uint32_t c)
{
    gfx_tri(cv, cx + 2.5f, cy - 8.0f, cx - 4.0f, cy + 1.0f, cx + 1.0f, cy + 1.0f, c, 255);
    gfx_tri(cv, cx - 1.0f, cy - 1.0f, cx + 4.0f, cy - 1.0f, cx - 2.5f, cy + 8.0f, c, 255);
}

static void ic_wifi(canvas_t *cv, float cx, float cy, uint32_t c)
{
    for (int k = 1; k <= 3; k++) gfx_arc(cv, cx, cy + 5.0f, 3.2f * (float)k, 315.0f, 405.0f, IC_W, c, 235);
    gfx_disc(cv, cx, cy + 5.0f, 1.5f, c, 255);
}

static void ic_card(canvas_t *cv, float cx, float cy)   // a plane's label
{
    ic_box(cv, cx - 8.0f, cy - 6.0f, cx + 8.0f, cy + 6.0f, C_PRIM);
}

#if UI_EVENTS
// an LED event's own colour, as the look's button lights in it
static uint32_t event_colour(int ev)
{
    uint8_t rgb[3];
    light_screen_rgb(ev, rgb);
    return RGB(rgb[0], rgb[1], rgb[2]);
}
#endif

// the icon of row i round (cx, cy); 0: none, the name stays where it was
static int row_icon(const ui_t *u, canvas_t *cv, int i, float cx, float cy)
{
    const uint32_t c = C_PRIM, hi = C_FOCUS;
    switch (i) {
    /* VIEW */
    case S_RANGE:                                      // the scope's rings, home in the middle
        gfx_ring(cv, cx, cy, 8.0f, IC_W, c, 235);
        gfx_ring(cv, cx, cy, 4.5f, IC_W, c, 170);
        gfx_disc(cv, cx, cy, 2.0f, P_GREEN, 255);
        return 1;
    case S_UP:                                         // a compass needle, north red
        gfx_ring(cv, cx, cy, 8.0f, IC_W, c, 120);
        gfx_tri(cv, cx, cy - 7.5f, cx - 3.2f, cy, cx + 3.2f, cy, P_RED, 255);
        gfx_tri(cv, cx, cy + 7.5f, cx - 3.2f, cy, cx + 3.2f, cy, c, 170);
        return 1;
    case S_FLIP:                                       // the glass, an arrow each way through it
        ic_box(cv, cx - 7.0f, cy - 6.0f, cx + 7.0f, cy + 6.0f, c);
        ic(cv, cx, cy - 3.5f, cx, cy + 3.5f, P_BLUE);
        gfx_tri(cv, cx, cy - 4.5f, cx - 2.5f, cy - 1.5f, cx + 2.5f, cy - 1.5f, P_BLUE, 255);
        gfx_tri(cv, cx, cy + 4.5f, cx - 2.5f, cy + 1.5f, cx + 2.5f, cy + 1.5f, P_BLUE, 255);
        return 1;
    case S_BACKLIGHT:                                  // a sun
        ic_sun(cv, cx, cy, P_AMBER, 8);
        return 1;
    case S_NIGHT:                                      // a moon lit on the left, a star
        ic_moon(cv, cx, cy, P_VIOLET);
        gfx_disc(cv, cx + 6.5f, cy - 5.5f, 1.1f, P_AMBER, 255);
        return 1;
#if RADAR_BL_GPIO6
    case S_DIMMING:                                    // a sun half out
        ic_sun(cv, cx, cy, P_AMBER, 4);
        ic(cv, cx - 8.0f, cy + 8.0f, cx + 8.0f, cy - 8.0f, c);
        return 1;
#endif
#if RADAR_BIG
    case S_DESKMAP:                                    // the glass, the sun and the moon on it
        ic_box(cv, cx - 8.0f, cy - 6.0f, cx + 8.0f, cy + 6.0f, c);
        gfx_disc(cv, cx - 3.5f, cy, 2.4f, P_AMBER, 255);
        gfx_disc(cv, cx + 3.5f, cy, 2.4f, P_VIOLET, 255);
        return 1;
#endif
    case S_LABELS:                                     // a plane, its line, its card
        gfx_disc(cv, cx - 6.0f, cy + 5.5f, 2.0f, P_GREEN, 255);
        ic(cv, cx - 4.5f, cy + 4.0f, cx - 1.5f, cy + 1.0f, c);
        ic_box(cv, cx - 1.5f, cy - 7.0f, cx + 8.0f, cy + 1.0f, c);
        ic(cv, cx + 1.0f, cy - 3.0f, cx + 5.5f, cy - 3.0f, hi);
        return 1;
    case S_THEME:                                      // a wheel of the themes' own colours
        for (int k = 0; k < UI_THEMES; k++) {
            const float a0 = (float)k * (360.0f / UI_THEMES) + 4.0f;
            gfx_arc(cv, cx, cy, 6.0f, a0, a0 + 360.0f / UI_THEMES - 8.0f, 3.2f, UI_THEME[k].prim, 255);
        }
        gfx_disc(cv, cx, cy, 1.6f, hi, 255);
        return 1;
    case S_LOOK:                                       // an eye
        gfx_arc(cv, cx, cy + 6.5f, 10.0f, 310.0f, 410.0f, IC_W, c, 235);
        gfx_arc(cv, cx, cy - 6.5f, 10.0f, 130.0f, 230.0f, IC_W, c, 235);
        gfx_disc(cv, cx, cy, 2.6f, P_BLUE, 255);
        return 1;
    case S_TURN_WX:                                    // a cloud, the sun behind it
        gfx_arc(cv, cx + 4.0f, cy - 4.0f, 3.2f, 270.0f, 450.0f, IC_W, P_AMBER, 255);
        ic_cloud(cv, cx, cy, P_BLUE);
        return 1;
    case S_TURN_LOOK:                                  // a clock
    case S_CLOCK:
        ic_clock(cv, cx, cy);
        return 1;
    case S_MAP: {                                      // a folded map, a pin on it
        static const int8_t P[8][2] = { { -8, -6 }, { -3, -8 }, { 3, -6 }, { 8, -8 }, { 8, 6 }, { 3, 8 }, { -3, 6 }, { -8, 8 } };
        for (int k = 0; k < 8; k++) {
            const int n = (k + 1) % 8;
            ic(cv, cx + P[k][0], cy + P[k][1], cx + P[n][0], cy + P[n][1], c);
        }
        ic(cv, cx - 3.0f, cy - 8.0f, cx - 3.0f, cy + 6.0f, c);
        ic(cv, cx + 3.0f, cy - 6.0f, cx + 3.0f, cy + 8.0f, c);
        gfx_disc(cv, cx, cy - 1.0f, 2.2f, P_RED, 255);
        return 1;
    }
    case S_NAMES:                                      // a place's pin and its name
        gfx_ring(cv, cx - 4.5f, cy - 3.0f, 3.0f, IC_W, P_RED, 255);
        gfx_tri(cv, cx - 7.3f, cy - 1.6f, cx - 1.7f, cy - 1.6f, cx - 4.5f, cy + 6.0f, P_RED, 255);
        ic(cv, cx + 1.5f, cy - 3.0f, cx + 8.5f, cy - 3.0f, c);
        ic(cv, cx + 1.5f, cy + 1.5f, cx + 6.5f, cy + 1.5f, c);
        return 1;
    case S_CARDS:                                      // the map's lines, a label's card over them, seen through
        ic(cv, cx - 9.0f, cy + 6.0f, cx + 3.0f, cy - 9.0f, P_BLUE);
        ic(cv, cx - 3.0f, cy + 9.0f, cx + 9.0f, cy - 6.0f, P_BLUE);
        gfx_fill(cv, (int)cx - 7, (int)cy - 4, 15, 9, C_BG0, u->opt.cards ? 110 : 255);
        ic_box(cv, cx - 7.5f, cy - 4.5f, cx + 7.5f, cy + 4.5f, c);
        ic(cv, cx - 4.0f, cy, cx + 3.5f, cy, hi);
        return 1;
    case S_FRAMES:                                     // a corner with its cut, burning or plain
        if (!u->opt.frames) gfx_glow(cv, cx - 4.0f, cy - 4.0f, 6.0f, c, 120);
        ic(cv, cx - 7.0f, cy + 8.0f, cx - 7.0f, cy - 1.0f, u->opt.frames ? c : hi);
        ic(cv, cx - 7.0f, cy - 1.0f, cx - 1.0f, cy - 7.0f, u->opt.frames ? c : hi);
        ic(cv, cx - 1.0f, cy - 7.0f, cx + 8.0f, cy - 7.0f, u->opt.frames ? c : hi);
        return 1;
    case S_TOUCH:                                      // the alignment's cross
        gfx_ring(cv, cx, cy, 5.5f, IC_W, c, 235);
        ic(cv, cx - 9.0f, cy, cx + 9.0f, cy, P_VIOLET);
        ic(cv, cx, cy - 9.0f, cx, cy + 9.0f, P_VIOLET);
        return 1;
    /* UNITS */
    case S_DIST:                                       // a ruler
        ic_ruler(cv, cx, cy, P_BLUE);
        return 1;
    case S_ALT:                                        // up from the ground
        ic(cv, cx - 8.0f, cy + 7.5f, cx + 8.0f, cy + 7.5f, c);
        ic(cv, cx, cy + 6.0f, cx, cy - 5.0f, P_VIOLET);
        gfx_tri(cv, cx, cy - 8.5f, cx - 3.5f, cy - 3.5f, cx + 3.5f, cy - 3.5f, P_VIOLET, 255);
        return 1;
    case S_SPEED:                                      // a speedometer
        ic_gauge(cv, cx, cy, P_VIOLET);
        return 1;
    case S_TEMP:                                       // a thermometer
        ic(cv, cx - 2.2f, cy - 6.0f, cx - 2.2f, cy + 3.0f, c);
        ic(cv, cx + 2.2f, cy - 6.0f, cx + 2.2f, cy + 3.0f, c);
        gfx_arc(cv, cx, cy - 6.0f, 2.2f, 270.0f, 450.0f, IC_W, c, 235);
        ic(cv, cx, cy + 3.0f, cx, cy - 2.5f, P_RED);
        gfx_disc(cv, cx, cy + 5.2f, 3.2f, P_RED, 255);
        return 1;
    case S_PRES:                                       // a barometer
        ic_gauge(cv, cx, cy, P_BLUE);
        return 1;
    case S_WIND:                                       // the wind's lines, curled
        ic(cv, cx - 8.0f, cy - 4.0f, cx + 3.0f, cy - 4.0f, P_BLUE);
        gfx_arc(cv, cx + 3.0f, cy - 6.5f, 2.5f, 180.0f, 450.0f, IC_W, P_BLUE, 235);
        ic(cv, cx - 8.0f, cy + 0.5f, cx + 6.0f, cy + 0.5f, c);
        ic(cv, cx - 8.0f, cy + 5.0f, cx + 1.0f, cy + 5.0f, P_BLUE);
        gfx_arc(cv, cx + 1.0f, cy + 7.5f, 2.5f, 0.0f, 90.0f, IC_W, P_BLUE, 235);
        return 1;
    case S_RAIN:                                       // three drops
        for (int k = 0; k < 3; k++) {
            const float x = cx - 5.5f + 5.5f * (float)k, y = cy + (k == 1 ? 2.5f : -1.5f);
            gfx_tri(cv, x, y - 5.5f, x - 2.2f, y + 0.5f, x + 2.2f, y + 0.5f, P_BLUE, 255);
            gfx_disc(cv, x, y + 1.0f, 2.2f, P_BLUE, 255);
        }
        return 1;
    /* RADAR */
    case S_FL_LO:                                      // a line, the planes under it gone
        ic(cv, cx - 8.5f, cy - 0.5f, cx + 8.5f, cy - 0.5f, P_AMBER);
        ic_plane(cv, cx, cy - 6.0f, 90.0f, 0.5f, c);
        ic(cv, cx - 3.5f, cy + 3.5f, cx, cy + 7.0f, C_DIM);
        ic(cv, cx, cy + 7.0f, cx + 3.5f, cy + 3.5f, C_DIM);
        return 1;
    case S_FL_HI:                                      // a line, the planes over it gone
        ic(cv, cx - 8.5f, cy + 0.5f, cx + 8.5f, cy + 0.5f, P_AMBER);
        ic_plane(cv, cx, cy + 6.0f, 90.0f, 0.5f, c);
        ic(cv, cx - 3.5f, cy - 3.5f, cx, cy - 7.0f, C_DIM);
        ic(cv, cx, cy - 7.0f, cx + 3.5f, cy - 3.5f, C_DIM);
        return 1;
    case S_TYPE:                                       // a label with the type in it
        ic_card(cv, cx, cy);
        micro_text(cv, (int)cx - micro_width("737", 1) / 2, (int)cy - 2, "737", P_VIOLET, 255, 1);
        return 1;
    case S_BLOCK:                                      // a label, climbing
        ic_card(cv, cx, cy);
        gfx_tri(cv, cx - 3.5f, cy - 3.5f, cx - 6.0f, cy + 2.5f, cx - 1.0f, cy + 2.5f, P_GREEN, 255);
        ic(cv, cx + 1.0f, cy - 1.0f, cx + 5.5f, cy - 1.0f, c);
        ic(cv, cx + 1.0f, cy + 2.5f, cx + 4.0f, cy + 2.5f, c);
        return 1;
    case S_AUTOPILOT:                                  // a label, the height it is set to
        ic_card(cv, cx, cy);
        ic(cv, cx - 5.0f, cy - 3.0f, cx - 2.0f, cy, P_AMBER);
        ic(cv, cx - 2.0f, cy, cx - 5.0f, cy + 3.0f, P_AMBER);
        ic(cv, cx + 0.5f, cy, cx + 5.5f, cy, c);
        return 1;
    case S_VECTORS:                                    // a plane and the line ahead of it
        ic_plane(cv, cx - 3.5f, cy + 3.5f, 45.0f, 0.55f, c);
        ic(cv, cx - 0.5f, cy + 0.5f, cx + 8.0f, cy - 8.0f, P_GREEN);
        return 1;
    case S_SWEEP:                                      // the scope, the beam and the glow behind it, fading
        gfx_ring(cv, cx, cy, 7.5f, IC_W, c, 235);
        gfx_tri(cv, cx, cy, cx - 4.6f, cy - 4.6f, cx, cy - 6.5f, P_BLUE, 120);  // two pieces, not arcs: an arc's
        gfx_tri(cv, cx, cy, cx, cy - 6.5f, cx + 4.6f, cy - 4.6f, P_BLUE, 230);  // pieces overlap, its alpha piles up
        ic(cv, cx, cy, cx + 5.3f, cy - 5.3f, hi);
        return 1;
    case S_BEAMSPD:                                    // the scope, its beam, and how far it went a moment ago
        gfx_ring(cv, cx, cy, 7.5f, IC_W, c, 235);
        gfx_arc(cv, cx, cy, 4.5f, -60.0f, 45.0f, 1.2f, P_BLUE, 200);
        ic(cv, cx, cy, cx + 5.3f, cy - 5.3f, hi);
        return 1;
    case S_BEAM:                                       // the scope and its beam
        gfx_ring(cv, cx, cy, 7.5f, IC_W, c, 235);
        gfx_arc(cv, cx, cy, 4.5f, 0.0f, 45.0f, 3.0f, P_BLUE, 110);
        ic(cv, cx, cy, cx + 5.3f, cy - 5.3f, P_BLUE);
        gfx_disc(cv, cx, cy, 1.4f, hi, 255);
        return 1;
    case S_LOST:                                       // a plane gone dim, where it was
        ic_plane(cv, cx + 2.5f, cy - 2.5f, 45.0f, 0.55f, C_DIM);
        gfx_disc(cv, cx - 3.5f, cy + 3.5f, 1.1f, P_VIOLET, 255);
        gfx_disc(cv, cx - 6.5f, cy + 6.5f, 1.1f, P_VIOLET, 180);
        return 1;
    case S_CONFLICT:                                   // two planes closing, the red line between
        ic(cv, cx - 6.0f, cy + 5.0f, cx + 6.0f, cy - 5.0f, P_RED);
        ic_plane(cv, cx - 6.0f, cy + 5.0f, 45.0f, 0.42f, c);
        ic_plane(cv, cx + 6.0f, cy - 5.0f, 225.0f, 0.42f, c);
        return 1;
    /* DATA */
    case S_GROUND:                                     // a plane on the ground
        ic(cv, cx - 9.0f, cy + 6.5f, cx + 9.0f, cy + 6.5f, P_AMBER);
        ic_plane(cv, cx, cy - 0.5f, 90.0f, 0.62f, c);
        return 1;
    case S_WATCH:                                      // a plane in the sights
        gfx_ring(cv, cx, cy, 8.0f, IC_W, P_AMBER, 235);
        ic_plane(cv, cx, cy, 45.0f, 0.5f, c);
        return 1;
    case S_SOURCE:                                     // a receiver's mast and what it hears
        ic(cv, cx, cy + 8.0f, cx, cy - 1.0f, c);
        gfx_disc(cv, cx, cy - 2.5f, 1.8f, hi, 255);
        gfx_arc(cv, cx, cy - 2.5f, 4.5f, 50.0f, 130.0f, IC_W, P_BLUE, 235);
        gfx_arc(cv, cx, cy - 2.5f, 4.5f, 230.0f, 310.0f, IC_W, P_BLUE, 235);
        gfx_arc(cv, cx, cy - 2.5f, 7.8f, 55.0f, 125.0f, IC_W, P_BLUE, 180);
        gfx_arc(cv, cx, cy - 2.5f, 7.8f, 235.0f, 305.0f, IC_W, P_BLUE, 180);
        return 1;
    case S_SERVER:                                     // two servers, each lit
        ic_box(cv, cx - 7.5f, cy - 7.5f, cx + 7.5f, cy - 1.0f, c);
        ic_box(cv, cx - 7.5f, cy + 1.0f, cx + 7.5f, cy + 7.5f, c);
        gfx_disc(cv, cx + 4.0f, cy - 4.2f, 1.3f, P_GREEN, 255);
        gfx_disc(cv, cx + 4.0f, cy + 4.2f, 1.3f, P_GREEN, 255);
        return 1;
    case S_HOME:                                       // a house
        ic(cv, cx - 8.5f, cy - 0.5f, cx, cy - 8.0f, c);
        ic(cv, cx, cy - 8.0f, cx + 8.5f, cy - 0.5f, c);
        ic(cv, cx - 6.0f, cy - 2.0f, cx - 6.0f, cy + 7.5f, c);
        ic(cv, cx + 6.0f, cy - 2.0f, cx + 6.0f, cy + 7.5f, c);
        ic(cv, cx - 6.0f, cy + 7.5f, cx + 6.0f, cy + 7.5f, c);
        gfx_fill(cv, (int)cx - 1, (int)cy + 2, 3, 5, P_GREEN, 255);
        return 1;
#if DESK_SQUARE
    case S_SHIPS:                                      // a ship on the water
        ic(cv, cx - 8.5f, cy + 1.0f, cx + 8.5f, cy + 1.0f, c);
        ic(cv, cx - 8.5f, cy + 1.0f, cx - 5.5f, cy + 5.5f, c);
        ic(cv, cx + 8.5f, cy + 1.0f, cx + 5.5f, cy + 5.5f, c);
        ic(cv, cx - 5.5f, cy + 5.5f, cx + 5.5f, cy + 5.5f, c);
        ic_box(cv, cx - 4.0f, cy - 4.0f, cx + 2.0f, cy + 1.0f, c);
        ic(cv, cx - 1.0f, cy - 8.5f, cx - 1.0f, cy - 4.0f, c);
        gfx_line(cv, cx - 8.5f, cy + 8.5f, cx + 8.5f, cy + 8.5f, IC_W, P_BLUE, 235);
        return 1;
#endif
    case S_WIFI:
        ic_wifi(cv, cx, cy, P_BLUE);
        return 1;
    case S_HELP:                                       // the Earth, a dot for this board
        gfx_ring(cv, cx, cy, 7.5f, IC_W, c, 235);
        ic(cv, cx - 7.5f, cy, cx + 7.5f, cy, c);
        gfx_arc(cv, cx + 6.0f, cy, 9.6f, 218.0f, 322.0f, IC_W, c, 200);
        gfx_arc(cv, cx - 6.0f, cy, 9.6f, 38.0f, 142.0f, IC_W, c, 200);
        gfx_disc(cv, cx + 3.5f, cy - 3.5f, 2.0f, P_GREEN, 255);
        return 1;
    case S_WX_STORM:                                   // lightning
        ic_bolt(cv, cx, cy, P_AMBER);
        return 1;
    case S_WX_PRESSURE:                                // the barometer, its needle red
        ic_gauge(cv, cx, cy, P_RED);
        return 1;
    case S_WX_AIR:                                     // the air's lines
        ic(cv, cx - 8.0f, cy - 4.0f, cx + 6.0f, cy - 4.0f, P_GREEN);
        ic(cv, cx - 5.0f, cy + 0.5f, cx + 8.0f, cy + 0.5f, c);
        ic(cv, cx - 8.0f, cy + 5.0f, cx + 4.0f, cy + 5.0f, P_GREEN);
        return 1;
    case S_WX_RADIATION:                               // the trefoil
        for (int k = 0; k < 3; k++) {
            const float a = (float)k * 120.0f;
            gfx_arc(cv, cx, cy, 5.4f, a - 30.0f, a + 30.0f, 4.4f, P_AMBER, 255);
        }
        gfx_disc(cv, cx, cy, 1.6f, P_AMBER, 255);
        return 1;
    case S_ABOUT:                                      // i
        gfx_ring(cv, cx, cy, 7.5f, IC_W, c, 235);
        gfx_disc(cv, cx, cy - 3.6f, 1.3f, P_BLUE, 255);
        ic(cv, cx, cy - 0.5f, cx, cy + 4.5f, P_BLUE);
        return 1;
#if UI_EVENTS
    /* LED: the events in their own colours */
    case S_LED_SOS: {                                  // a warning
        const uint32_t e = event_colour(LIGHT_SOS);
        ic(cv, cx, cy - 7.5f, cx - 8.0f, cy + 6.5f, e);
        ic(cv, cx - 8.0f, cy + 6.5f, cx + 8.0f, cy + 6.5f, e);
        ic(cv, cx + 8.0f, cy + 6.5f, cx, cy - 7.5f, e);
        ic(cv, cx, cy - 2.5f, cx, cy + 1.5f, hi);
        gfx_disc(cv, cx, cy + 4.0f, 1.0f, hi, 255);
        return 1;
    }
    case S_LED_RANGE:                                  // a watched plane comes into the ring
        gfx_ring(cv, cx, cy, 8.0f, IC_W, event_colour(LIGHT_RANGE), 255);
        ic_plane(cv, cx, cy, 45.0f, 0.5f, c);
        return 1;
    case S_LED_UP:                                     // off the ground
        ic(cv, cx - 9.0f, cy + 7.0f, cx + 1.0f, cy + 7.0f, c);
        ic_plane(cv, cx + 1.5f, cy - 1.5f, 55.0f, 0.55f, event_colour(LIGHT_UP));
        return 1;
    case S_LED_DOWN:                                   // down onto it
        ic(cv, cx - 1.0f, cy + 7.0f, cx + 9.0f, cy + 7.0f, c);
        ic_plane(cv, cx - 1.5f, cy - 1.5f, 125.0f, 0.55f, event_colour(LIGHT_DOWN));
        return 1;
    case S_LED_NEAR:                                   // any plane near home
        gfx_ring(cv, cx, cy, 8.0f, IC_W, c, 170);
        gfx_ring(cv, cx, cy, 4.0f, IC_W, c, 235);
        ic_plane(cv, cx + 3.0f, cy - 3.0f, 225.0f, 0.42f, event_colour(LIGHT_NEAR));
        return 1;
    case S_LED_NEAR_KM:                                // how near: a ruler
        ic_ruler(cv, cx, cy, event_colour(LIGHT_NEAR));
        return 1;
    case S_LED_NODATA:                                 // the WiFi, crossed out
        ic_wifi(cv, cx, cy, c);
        ic(cv, cx - 7.5f, cy - 7.5f, cx + 7.5f, cy + 7.5f, event_colour(LIGHT_NODATA));
        return 1;
    case S_LED_WEATHER:                                // a cloud, its bolt
        ic_cloud(cv, cx, cy - 2.5f, c);
        gfx_tri(cv, cx + 1.0f, cy + 1.5f, cx - 2.5f, cy + 6.0f, cx + 0.5f, cy + 6.0f, event_colour(LIGHT_WEATHER), 255);
        gfx_tri(cv, cx - 0.5f, cy + 5.0f, cx + 2.5f, cy + 5.0f, cx - 1.5f, cy + 9.0f, event_colour(LIGHT_WEATHER), 255);
        return 1;
    case S_LED_SCREEN:                                 // the glass, its look's button lit
        ic_box(cv, cx - 8.0f, cy - 6.0f, cx + 8.0f, cy + 6.0f, c);
        gfx_fill(cv, (int)cx + 1, (int)cy - 4, 6, 3, P_AMBER, 255);
        return 1;
    case S_LED_LEVEL:                                  // the LED, bright
        gfx_ring(cv, cx, cy - 2.0f, 4.2f, IC_W, P_AMBER, 255);
        gfx_disc(cv, cx, cy - 2.0f, 2.0f, P_AMBER, 255);
        ic(cv, cx - 2.0f, cy + 2.5f, cx - 2.0f, cy + 8.0f, c);
        ic(cv, cx + 2.0f, cy + 2.5f, cx + 2.0f, cy + 8.0f, c);
        ic(cv, cx - 7.5f, cy - 2.0f, cx - 6.0f, cy - 2.0f, P_AMBER);
        ic(cv, cx + 6.0f, cy - 2.0f, cx + 7.5f, cy - 2.0f, P_AMBER);
        return 1;
    case S_LED_HOLD:                                   // an hourglass
        ic(cv, cx - 6.0f, cy - 7.5f, cx + 6.0f, cy - 7.5f, c);
        ic(cv, cx - 6.0f, cy + 7.5f, cx + 6.0f, cy + 7.5f, c);
        ic(cv, cx - 5.0f, cy - 7.5f, cx + 5.0f, cy + 7.5f, c);
        ic(cv, cx + 5.0f, cy - 7.5f, cx - 5.0f, cy + 7.5f, c);
        gfx_tri(cv, cx, cy + 1.5f, cx - 3.6f, cy + 6.5f, cx + 3.6f, cy + 6.5f, P_VIOLET, 255);
        return 1;
    case S_LED_TEST:                                   // red, green, blue
        gfx_disc(cv, cx - 5.5f, cy + 2.5f, 2.8f, P_RED, 255);
        gfx_disc(cv, cx, cy - 3.5f, 2.8f, P_GREEN, 255);
        gfx_disc(cv, cx + 5.5f, cy + 2.5f, 2.8f, P_BLUE, 255);
        return 1;
#if RADAR_LED_RED_PIN
    case S_LED_RED:                                    // a chip's pin, red
        ic_box(cv, cx - 5.0f, cy - 6.5f, cx + 5.0f, cy + 6.5f, c);
        for (int k = 0; k < 3; k++) {
            const float y = cy - 4.0f + 4.0f * (float)k;
            ic(cv, cx - 8.5f, y, cx - 5.0f, y, c);
            ic(cv, cx + 5.0f, y, cx + 8.5f, y, c);
        }
        gfx_disc(cv, cx, cy, 2.0f, P_RED, 255);
        return 1;
#endif
#endif
    default:
        return 0;
    }
}

/* a switch's word says its state: ON in the palette's green, or in the colour the row is about (an LED event's,
 * a little lighter so the blue reads on the dark), OFF dim, both a size up. the box as every button's: its
 * corners are cut, a fill would not sit in them. a share (a light's %) gets a bar along its foot, as full */
static void state_button(canvas_t *cv, int x, int y, int w, int h, const char *v, int pressed, uint32_t lit)
{
    const size_t n = strlen(v);
    const int on = !strcmp(v, "ON"), off = !strcmp(v, "OFF"), pct = n > 1 && v[n - 1] == '%' ? atoi(v) : 0;
    if (pressed || (!on && !off)) {
        button_font(cv, x, y, w, h, v, pressed ? 2 : 0, &FONT_SMALL);
    } else {
        button_font(cv, x, y, w, h, "", 0, &FONT_SMALL);
        const uint32_t col = on ? (lit ? gfx_mix(lit, RGB(255, 255, 255), 50) : P_GREEN) : C_DIM;
        font_text(cv, &FONT_MEDIUM, x + (w - font_width(&FONT_MEDIUM, v)) / 2, y + (h - FONT_LINE_H(&FONT_MEDIUM)) / 2, v, col,
                  on ? 255 : 190);
    }
    if (pct > 0 && !pressed) {
        const int bw = w - 16, fill = bw * (pct > 100 ? 100 : pct) / 100;
        gfx_fill(cv, x + 8, y + h - 6, bw, 2, C_QUIET, 220);
        gfx_fill(cv, x + 8, y + h - 6, fill, 2, C_FOCUS, 255);
    }
}
#endif

static void small_key(ui_t *u, canvas_t *cv, int x, int y, int hit, int plus)
{
    int pressed = ui_pressing(u) && u->t_hit == hit;
    chamfer_box(cv, x, y, SB_W, SK_H, pressed ? C_PRIM : C_PANEL, pressed ? 150 : 170, pressed ? C_FOCUS : C_PRIM, 210);
    float cx = x + SB_W / 2.0f, cy = y + SK_H / 2.0f;
    uint32_t c = pressed ? C_FOCUS : SET_ICONS ? (plus ? P_RED : P_BLUE) : C_PRIM;   // more red, less blue
    gfx_line(cv, cx - 7, cy, cx + 7, cy, 2.4f, c, 255);
    if (plus) gfx_line(cv, cx, cy - 7, cx, cy + 7, 2.4f, c, 255);
}

void setup_draw(ui_t *u, canvas_t *cv)
{
#if RADAR_BIG
    bigset_draw(u, cv);
    return;
#endif
    const int y1 = BAR_Y - 3;
    canvas_t lc;
    if (gfx_sub(cv, LIST_Y0, y1, &lc)) {
        char v[32], d[112];
        for (int k = 0, i; (i = row_at(u, k)) >= 0; k++) {
            int y = row_y(u, k);
            if (!gfx_touches(&lc, y, y + ROW_H)) continue;
            gfx_hline(&lc, PG_L + 6, PG_R - 7, y + ROW_H - 1, C_QUIET, 90);
#if SET_ICONS
            const int ix = row_icon(u, &lc, i, (float)(PG_L + 18), (float)y + ROW_H / 2.0f - 1.0f) ? IC_X : 0;
#else
            const int ix = 0;
#endif
            font_text(&lc, RADAR_ROUND ? &FONT_SMALL : &FONT_MEDIUM, PG_L + 10 + ix, y + 4, ROWS[i].label,
                      ROWS[i].kind == K_INFO ? C_DIM : C_PRIM, 255);
            const char *desc = ROWS[i].desc;
            if (i == S_HOME) {
                if (u->cfg.place[0]) snprintf(d, sizeof d, "%s%s%s, %.3f %.3f", u->cfg.place, u->cfg.country[0] ? ", " : "",
                                              u->cfg.country, (double)u->cfg.lat, (double)u->cfg.lon);
                else snprintf(d, sizeof d, UI_WIFI_PAGE ? "%.4f %.4f" : "%.4f %.4f, from the site", (double)u->cfg.lat,
                              (double)u->cfg.lon);
                desc = d;
#if DESK_SQUARE
            } else if (i == S_SHIPS) {                  // home, with the planes; or its own point
                const sea_at_t *a = &u->sea_at;
                if (!a->own) snprintf(d, sizeof d, "round home, with the planes");
                else if (a->place[0]) snprintf(d, sizeof d, "%s%s%s, %.3f %.3f", a->place, a->country[0] ? ", " : "", a->country,
                                               (double)a->lat, (double)a->lon);
                else snprintf(d, sizeof d, "%.4f %.4f", (double)a->lat, (double)a->lon);
                desc = d;
#endif
            } else if (i == S_WIFI) {
                if (!u->net.configured) snprintf(d, sizeof d, UI_WIFI_PAGE ? "not set: SET UP, or from the site" : "not set: send it from the site");
                else snprintf(d, sizeof d, "%s, %s", u->net.ssid, u->net.wifi ? u->net.ip : "not connected");
                desc = d;
            } else if (i == S_WATCH) {                  // what the planes on it are doing
                const watchlist_t *w = &u->watch;
                if (!w->n) snprintf(d, sizeof d, UI_WIFI_PAGE ? "planes to follow: none" : "from the site");
                else snprintf(d, sizeof d, RADAR_ROUND ? "%d: %d flying, %d near" : "%d set, %d flying, %d in range", w->n,
                              watch_count(w, WATCH_AIR), watch_near(w));   // the round glass has a short row
                desc = d;
            } else if (i == S_ABOUT) {                  // the version, and what the site has
                const char *v = ui_version ? ui_version : "?";
                int n = !u->newest[0] ? snprintf(d, sizeof d, "version %s", v)
                      : ui_update(u) ? snprintf(d, sizeof d, "version %s, %s on the site", v, u->newest)
                      : snprintf(d, sizeof d, "version %s, the newest", v);
                if (!RADAR_HAS_TOUCH && n > 0 && n < (int)sizeof d)   // no ABOUT to open: the key here
                    snprintf(d + n, sizeof d - (size_t)n, ", FR24 key %s", u->net.has_key ? "stored" : "none");
                desc = d;
            }
            value_text(u, i, v, sizeof v);
#if RADAR_ROUND
            /* the round glass: no room for what a row does. under the name: a number's value,
             * or what an information row says */
            const char *under = ROWS[i].kind == K_NUM ? v : ROWS[i].kind == K_INFO ? desc : NULL;
            if (under) font_text_clip(&lc, &FONT_SMALL, PG_L + 10, y + 17, under, ROWS[i].kind == K_NUM ? C_FOCUS : C_DIM, 240,
                                      ROWS[i].kind == K_INFO ? PG_R - PG_L - 20 : SB_X - PG_L - 14);
#else
            font_text_clip(&lc, &FONT_SMALL, 10 + ix, y + 22, desc, C_DIM, 235, (ROWS[i].kind == K_INFO ? GFX_W - 20 : SB_X - 16) - ix);
            if (ROWS[i].kind == K_NUM) font_text(&lc, &FONT_MEDIUM, SB_X - 8 - font_width(&FONT_MEDIUM, v), y + 6, v, C_FOCUS, 250);
#endif
            if (ROWS[i].kind == K_NUM) {
                small_key(u, &lc, SB_X, y + SK_Y, HIT_SDEC + i, 0);
                small_key(u, &lc, SB_X + SB_W + 4, y + SK_Y, HIT_SINC + i, 1);
            } else if (ROWS[i].kind == K_BTN) {
                /* a switch that is on is lit: ON and OFF in the same box read as nothing happened */
                int pressed = ui_pressing(u) && u->t_hit == HIT_SBTN + i, on = !strcmp(v, "ON");
#if SET_ICONS
                (void)on;
                uint32_t lit = 0;                      // an LED event's row: ON in the event's own colour
#if UI_EVENTS
                if (led_event(i) >= 0) lit = event_colour(led_event(i));
#endif
                state_button(&lc, SB_X, y + SK_Y, 2 * SB_W + 4, SK_H, v, pressed, lit);
#else
                button_font(&lc, SB_X, y + SK_Y, 2 * SB_W + 4, SK_H, v, pressed ? 2 : on, &FONT_SMALL);
#endif
            }
        }
        int total = setup_rows(u) * ROW_H, view = y1 - LIST_Y0;
        if (total > view) {                            // a tab that fits has no scroll bar
            int th = view * view / total, ty = LIST_Y0 + (view - th) * u->setup_scroll / (total - view);
            gfx_fill(&lc, PG_R - 3, ty, 2, th, C_QUIET, 200);
        }
    }
    page_header(cv, "SETUP", RADAR_ROUND ? NULL : "DRAG TO SCROLL", C_FOCUS);
    static const char *const L[] = { "VIEW", "DATA",
#if !RADAR_ROUND
                                     "UNITS", "RADAR",
#endif
#if UI_EVENTS && !RADAR_ROUND
                                     RADAR_HAS_LED ? "LED" : "ALARM",   /* the events, lit on the screen alone */
#endif
                                     "BACK" };
    bar(u, cv, L, TABS + 1, u->setup_tab);
}

void setup_open_radar(ui_t *u)
{
    u->view = VIEW_SETUP;
#if RADAR_BIG
    bigset_at(u, u->cfg.look == LOOK_WEATHER ? BT_UNITS : BT_RADAR, -1);   // the big face's weather: its units
#else
    u->setup_tab = T_RADAR;
    u->setup_scroll = 0;
#endif
}

void setup_open_screen(ui_t *u)
{
    u->view = VIEW_SETUP;
#if RADAR_BIG
    bigset_at(u, BT_SCREEN, -1);
#else
    u->setup_tab = T_VIEW;
    u->setup_scroll = 0;
#endif
}

/* SET YOUR HOME on the desk (ui_desk.c): the home's keyboard at once. FIND or CANCEL land on DATA with the HOME row in
 * the middle of the list, to see what was found; its BACK goes on to the desk (u->desk.ret) */
static void open_at_row(ui_t *u, int row)
{
    u->view = VIEW_SETUP;
#if RADAR_BIG
    bigset_at(u, bt_of(row, NULL), row);
    return;
#endif
    u->setup_tab = T_DATA;
    int k = 0;
    for (int i = 0; i < row; i++) k += ROWS[i].tab == T_DATA;
    const int view = BAR_Y - 3 - LIST_Y0, maxs = setup_rows(u) * ROW_H - view, want = k * ROW_H - (view - ROW_H) / 2;
    u->setup_scroll = maxs <= 0 || want < 0 ? 0 : want > maxs ? maxs : want;
}

void setup_open_home(ui_t *u)
{
    open_at_row(u, S_HOME);
    home_open(u);
}

/* the big face's SHIPS: its gear goes to where SHIPS looks (the mock's settings.html?tab=data&row=ships_at). BACK goes back
 * to SHIPS, the scope's sea_on kept */
#if DESK_SQUARE
void setup_open_ships(ui_t *u) { open_at_row(u, S_SHIPS); }
#else
void setup_open_ships(ui_t *u) { open_at_row(u, S_HOME); }
#endif

/* the big face's WIFI SCAN: its gear goes to the board's own network (the mock's settings.html?tab=data&row=wifi). BACK
 * goes back to WIFI SCAN (ui_desk.c, desk.ret 4) */
void setup_open_wifi(ui_t *u) { open_at_row(u, S_WIFI); }

// a step of ten flight levels. HIGHEST's "no limit" is above its top, LOWEST's under its bottom
static int16_t fl_step(int fl, int dir, int high)
{
    int v = fl ? fl : high ? SCOPE_FL_MAX + 10 : 0;
    v += dir * 10;
    if (v > SCOPE_FL_MAX) return (int16_t)(high ? 0 : SCOPE_FL_MAX);
    if (v < 10) return (int16_t)(high ? 10 : 0);
    return (int16_t)v;
}

void setup_act(ui_t *u, int hit, int longp, ui_cmd_t *cmd)
{
#if RADAR_BIG
    if (bigset_act(u, hit, longp, cmd)) return;
#endif
    if (hit >= HIT_BAR && hit < HIT_BAR + TABS) {     // a tab, from its top
        u->setup_tab = hit - HIT_BAR;
        u->setup_scroll = 0;
        return;
    }
    if (hit == HIT_BAR + TABS) { if (!longp) u->view = VIEW_MAIN; return; }
    int i, dir = 0;
    if (hit >= HIT_SBTN) i = hit - HIT_SBTN;
    else if (hit >= HIT_SINC) { i = hit - HIT_SINC; dir = 1; }
    else if (hit >= HIT_SDEC) { i = hit - HIT_SDEC; dir = -1; }
    else return;
    if (i < 0 || i >= S_ROWS || longp) return;
    fr_cfg_t *c = &u->cfg;
    switch (i) {
    case S_RANGE:
        c->range = range_step(c, dir);
        cmd->refetch = 1;
        break;
    case S_GROUND:                                     // the fetch task takes them out of the sky
        c->ground ^= 1;
        cmd->refetch = 1;
        break;
    case S_DIST: {                                     // the scope keeps about its size in the new unit
        float km = range_km(c);
        c->dist_unit = (uint8_t)((c->dist_unit + 1) % 3);
        c->range = range_snap(c, km / unit_km(c->dist_unit));
        cmd->refetch = 1;
        break;
    }
    case S_ALT:    c->alt_unit ^= 1; break;
    case S_SPEED:  u->opt.speed_unit = (uint8_t)((u->opt.speed_unit + 1) % SPEED_UNITS); cmd->opt = 1; return;
    case S_TEMP: case S_PRES: case S_WIND: case S_RAIN:   // the next unit, AUTO after the last: its own setting, not fr_cfg_t
        wx_unit_next(u, WXU_TEMP + (i - S_TEMP));
        cmd->units = 1;
        return;
    case S_UP:     c->up =(int16_t)(((c->up + dir * 15) % 360 + 360) % 360); break;
    case S_FLIP:
        c->flip ^= 1;
        toast(u, c->flip ? "SCREEN FLIPPED" : "SCREEN NORMAL");
        break;
    case S_BACKLIGHT:                                  // the next step down, from the dimmest back to full
        u->backlight = (uint8_t)((u->backlight + 1) % UI_BACKLIGHTS);
        cmd->backlight = 1;                            // its own setting, not fr_cfg_t
        return;
    case S_NIGHT:                                      // off, then the steps under full, then off again
        u->night = (uint8_t)((u->night + 1) % UI_BACKLIGHTS);
        cmd->night = 1;
        return;
#if RADAR_BL_GPIO6
    case S_DIMMING:                                    // the mod's PWM on GPIO 6, or the expander's on and off alone
        u->bl_pwm ^= 1;
        cmd->bl_pwm = 1;
        toast(u, u->bl_pwm ? "DIMMING ON GPIO 6" : "DIMMING THE PICTURE");
        return;
#endif
#if RADAR_BIG
    case S_DESKMAP:                                    // the desk's next background has it
        u->big.look = (uint8_t)((u->big.look + 1) % BIGLS);
        cmd->desk_light = 1;
        return;
#endif
    case S_LABELS: c->labels ^= 1; break;
    case S_THEME:
        c->theme = (uint8_t)((u->theme + 1) % UI_THEMES);
        ui_set_theme(u, c->theme);
        break;
    case S_LOOK:   c->look = (uint8_t)((c->look + 1) % LOOKS); u->wx_page = WXP_DIAL; cmd->refetch = 1; break;
    case S_TURN_WX:                                    // a step of its minutes, held at OFF and at the longest
    case S_TURN_LOOK:
        if (i == S_TURN_WX) u->turn_wx = (uint8_t)ui_turn_step(u->turn_wx, dir, 1);
        else u->turn_look = (uint8_t)ui_turn_step(u->turn_look, dir, 0);
        cmd->turns = 1;                                // their own setting, not fr_cfg_t
        return;
    case S_MAP:    c->map ^= 1; break;
    case S_NAMES:                                      // the next one, SOFT after BOLD: its own setting, not fr_cfg_t
        u->names = (uint8_t)((u->names + 1) % NAMES_STYLES);
        cmd->names = 1;
        return;
    case S_FL_LO:                                      // the two never cross
        u->opt.fl_lo = fl_step(u->opt.fl_lo, dir, 0);
        if (u->opt.fl_hi && u->opt.fl_lo > u->opt.fl_hi) u->opt.fl_lo = u->opt.fl_hi;
        cmd->opt = 1;
        return;
    case S_FL_HI:
        u->opt.fl_hi = fl_step(u->opt.fl_hi, dir, 1);
        if (u->opt.fl_hi && u->opt.fl_lo > u->opt.fl_hi) u->opt.fl_hi = u->opt.fl_lo;
        cmd->opt = 1;
        return;
    case S_TYPE:      u->opt.type ^= 1; cmd->opt = 1; return;
    case S_CARDS:     u->opt.cards ^= 1; cmd->opt = 1; return;
    case S_FRAMES:    u->opt.frames ^= 1; cmd->opt = 1; return;
    case S_BLOCK:     u->opt.block ^= 1; cmd->opt = 1; return;
    case S_AUTOPILOT: u->opt.autopilot ^= 1; cmd->opt = 1; return;
    case S_VECTORS:   u->opt.vectors ^= 1; cmd->opt = 1; return;
    case S_SWEEP: {
#if RADAR_BIG   /* the big face's: OFF, SOFT, MEDIUM, CLASSIC, brighter each press. DIM, set before 0.19, goes on to SOFT */
        static const uint8_t NEXT[SWEEPS] = { SWEEP_MEDIUM, SWEEP_FULL, SWEEP_FULL, SWEEP_CLASSIC, SWEEP_OFF };
        u->opt.sweep = NEXT[u->opt.sweep < SWEEPS ? u->opt.sweep : 0];
#else           /* FULL, DIM, OFF; the big face's two are FULL here */
        u->opt.sweep = (uint8_t)(u->opt.sweep >= SWEEP_OFF ? SWEEP_FULL : u->opt.sweep + 1);
#endif
        cmd->opt = 1;
        return;
    }
    case S_BEAMSPD:   u->opt.beam_speed = (uint8_t)((u->opt.beam_speed + 1) % BEAM_SPEEDS); cmd->opt = 1; return;
    case S_BEAM:      u->opt.beam_step ^= 1; cmd->opt = 1; return;
    case S_CLOCK:     u->opt.clock ^= 1; cmd->opt = 1; return;
    case S_LOST:      u->opt.lost ^= 1; cmd->opt = 1; return;
    case S_CONFLICT:  u->opt.conflict ^= 1; cmd->opt = 1; return;
    case S_SOURCE:
        if (c->source == SRC_FREE && !u->net.has_key) { toast(u, "NO FR24 KEY: SEND IT FROM THE SITE"); return; }
        c->source = c->source == SRC_FREE ? SRC_FR24 : SRC_FREE;
        cmd->refetch = 1;
        break;
    case S_SERVER: c->server = (uint8_t)((c->server + 1) % FREE_SERVERS); cmd->refetch = 1; break;
    case S_TOUCH:
        if (RADAR_BIG && !touch_asked(u)) {            // asked first: the next press starts it
            u->cal_ask = u->now | 1u;
            return;
        }
        ui_start_calibration(u);
        return;
    case S_WIFI:   wifi_open(u, cmd); return;
    case S_HOME:   home_open(u); return;
#if DESK_SQUARE && UI_WIFI_PAGE
    case S_SHIPS:  ships_open(u); return;   // the keyboard: not on paper
#endif
    case S_WATCH:  watch_open(u); return;
    case S_HELP:                                       // asked or not, a tap is an answer
        u->help = u->help == 1 ? 2 : 1;
        toast(u, u->help == 1 ? "COUNTED: THANK YOU" : "NOT COUNTED");
        cmd->help = 1;
        return;
    case S_WX_STORM: case S_WX_PRESSURE: case S_WX_AIR: case S_WX_RADIATION:
        u->alerts ^= (uint8_t)(1u << (i - S_WX_STORM));
        cmd->alerts = 1;                               // its own setting, not fr_cfg_t
        return;
    case S_ABOUT:  about_open(u); return;
#if UI_EVENTS
    case S_LED_SOS: case S_LED_RANGE: case S_LED_UP: case S_LED_DOWN: case S_LED_NEAR: case S_LED_NODATA: case S_LED_WEATHER:
        u->light.on[led_event(i)] ^= 1;
        cmd->light = 1;                                // the LED's own settings, not fr_cfg_t
        return;
    case S_LED_SCREEN:                                 // kept by itself, not in the LED's blob: one flashed back keeps that
        u->screen_alarm ^= 1;
        cmd->screen_alarm = 1;
        return;
    case S_LED_NEAR_KM: u->light.near = (uint8_t)((u->light.near + 1) % LIGHT_NEARS); cmd->light = 1; return;
    case S_LED_LEVEL: u->light.level = (uint8_t)((u->light.level + 1) % LIGHT_LEVELS); cmd->light = 1; cmd->light_test = 1; return;
    case S_LED_HOLD:  u->light.hold = (uint8_t)((u->light.hold + 1) % LIGHT_HOLDS); cmd->light = 1; return;
    case S_LED_TEST:
        cmd->light_test = 1;
        toast(u, "LED: RED, GREEN, BLUE");
        return;
#if RADAR_LED_RED_PIN
    case S_LED_RED:                                    // the other pin, and the test shows if it is red now
        u->light.red = (uint8_t)((u->light.red + 1) % LIGHT_REDS);
        cmd->light = 1;
        cmd->light_test = 1;
        toast(u, "LED: RED, GREEN, BLUE");
        return;
#endif
#endif
    default: return;
    }
    cmd->cfg = 1;
}

/* --- touch alignment --- */

void cal_draw(ui_t *u, canvas_t *cv)
{
    char buf[32];
    int s = u->cal_step < CAL_POINTS ? u->cal_step : CAL_POINTS - 1;
    float x = (float)CAL_PT[s][0], y = (float)CAL_PT[s][1];
    float f = (float)(u->now % 1000u) / 1000.0f;
    gfx_ring(cv, x, y, 6.0f + 14.0f * f, 1.2f, C_FOCUS, (int)(200 * (1.0f - f)));
    gfx_line(cv, x - 14, y, x + 14, y, 1.2f, C_FOCUS, 240);
    gfx_line(cv, x, y - 14, x, y + 14, 1.2f, C_FOCUS, 240);
    gfx_ring(cv, x, y, 6.0f, 1.2f, C_PRIM, 240);
    if (u->t_down) gfx_disc(cv, x, y, 5.0f, C_FOCUS, 200);
    int ty = CAL_PT[s][1] <= GFX_H / 2 ? GFX_H / 2 + 26 : GFX_H / 2 - 66;
    const char *t1 = "TOUCH ALIGNMENT";
    micro_text(cv, GFX_W / 2 - micro_width(t1, 2) / 2, ty, t1, C_FOCUS, 250, 2);
    const char *t2 = "PRESS AND HOLD THE CENTRE OF THE CROSS";
    micro_text(cv, GFX_W / 2 - micro_width(t2, 1) / 2, ty + 20, t2, C_DIM, 235, 1);
    snprintf(buf, sizeof buf, "POINT %d OF %d", s + 1, CAL_POINTS);
    micro_text(cv, GFX_W / 2 - micro_width(buf, 1) / 2, ty + 34, buf, C_PRIM, 240, 1);
    if (ui_screen_name) {
        /* a board sold with different screens: this page is the first thing after flashing,
         * the place to say how to pick the other ones */
        const char *t4 = "SCREEN WRONG? PRESS BOOT";
        micro_text(cv, GFX_W / 2 - micro_width(t4, 1) / 2, ty + 48, t4, C_PRIM, 240, 1);
        char t5[48];
        snprintf(t5, sizeof t5, "NOW %s   HOLD BOOT: SKIP", ui_screen_name);
        micro_text(cv, GFX_W / 2 - micro_width(t5, 1) / 2, ty + 57, t5, C_QUIET, 230, 1);
    }
#if RADAR_HAS_BUTTON
    else {
        const char *t4 = "BOOT BUTTON: SKIP";
        micro_text(cv, GFX_W / 2 - micro_width(t4, 1) / 2, ty + 48, t4, C_QUIET, 230, 1);
    }
#endif
}

#if RADAR_BIG
/* --- the big face's SET (0.19), its mock's (radar-big-mock, settings.js): its six tabs down the left, each a window
 * with its picture, its name and what it holds now; the picked tab's rows in the middle, a glass panel each with its
 * icon, its name, what it does and its keys; at the right a window of the picked row: what it does, drawn, and its
 * words or its - and + under it. the top line: SETUP and the tab, home's clock, BACK to the page SET came from, the way
 * home. a direct page: drawn whole each frame, in the glass's own pixels. the values and what a key does are the rows'
 * own above (value_text, setup_act): only the look is new --- */

static const char *const BT_NAME[BTABS] = { "SCREEN", "RADAR", "PLANES", "UNITS", "ALARM", "DATA" };
#define HIT_SET_BACK (HIT_BAR + 9)                     /* BACK. the tabs are HIT_BAR + 0..5 */
#define HIT_SET_OPT  HIT_BTN                           /* + a word under the window */
#define SET_OPTS     8                                 /* the most words a row says: BACKLIGHT's 6 */

static struct {
    int   ready, top, foot, tab_h, tab_gap, row_h, row_gap, r;
    box_t rail, list, pv, pic, home, setup;
} L;

static void bs_lay(void)
{
    if (L.ready) return;
    L.top = uu(44);
    L.foot = BH - uu(8);
    L.rail = (box_t){ uu(8), L.top, uu(156), L.foot - L.top };
    L.tab_gap = uu(6);
    L.tab_h = (L.rail.h - L.tab_gap * (BTABS - 1)) / BTABS;
    L.pv = (box_t){ BW - uu(8) - uu(236), L.top, uu(236), L.foot - L.top };
    L.list = (box_t){ L.rail.x + L.rail.w + uu(8), L.top, 0, L.foot - L.top };
    L.list.w = L.pv.x - uu(8) - L.list.x;
    L.row_h = uu(56);
    L.row_gap = uu(5);
    L.pic = (box_t){ L.pv.x + uu(10), L.pv.y + uu(36), L.pv.w - uu(20), 0 };
    L.r = L.pic.w / 2 - uu(6);                         // the small scope's radius: the window's width
    L.pic.h = 2 * L.r + uu(6) + uu(10) + uu(40);       // the scope and a plane's strip under it; the other pictures as high
    L.home = (box_t){ BW - uu(52), uu(4), uu(46), uu(38) };   // where the other big pages have their way home
    L.setup = (box_t){ uu(8), uu(6), tw(&FONT_SMALL, "SETUP", T_SPACED) + uu(30), uu(30) };
    L.ready = 1;
}

static box_t back_box(void)
{
    const int w = tw(&FONT_SMALL, "BACK", T_SPACED) + uu(24);
    return (box_t){ L.home.x - uu(8) - w, L.home.y, w, L.home.h };
}

static int from_page(const ui_t *u)                    /* SET came from a page, not the desk: BACK goes back there */
{
#if UI_DESK
    return u->desk.ret != 2;
#else
    (void)u;
    return 1;
#endif
}

static int pressing(const ui_t *u, int hit) { return ui_pressing(u) && u->t_hit == hit; }
static int content_h(int t)
{
    const int n = brows(t);
    return n ? n * (L.row_h + L.row_gap) - L.row_gap : 0;
}
static int over(int t) { return content_h(t) > L.list.h; }
static int scroll_g(const ui_t *u) { return (int)lroundf((float)u->setup_scroll * GFX_SCALE_F); }   /* the drag's, on the glass */

int bigset_max(const ui_t *u)
{
    bs_lay();
    const int m = content_h(bt_tab(u)) - L.list.h;
    return m > 0 ? (int)ceilf((float)m / GFX_SCALE_F) : 0;
}

static box_t tab_box(int k)                            /* where tab k stands: after those before it that have rows here */
{
    int at = 0;
    for (int t = 0; t < k; t++) {
        at += brows(t) > 0;
    }
    return (box_t){ L.rail.x, L.rail.y + at * (L.tab_h + L.tab_gap), L.rail.w, L.tab_h };
}

static box_t row_box(const ui_t *u, int t, int k)
{
    return (box_t){ L.list.x, L.list.y + k * (L.row_h + L.row_gap) - scroll_g(u), L.list.w - (over(t) ? uu(10) : 0), L.row_h };
}

// the row the window shows: the one picked if it is in the tab shown, else the tab's first
static int picked(const ui_t *u)
{
    const int t = bt_tab(u);
    for (int k = 0, i; (i = brow(t, k)) >= 0; k++) if (i == u->setup_pick) return i;
    return brow(t, 0);
}

static int scroll_clamp(const ui_t *u, int glass)      /* a scroll on the glass, as the drag keeps it */
{
    const int m = bigset_max(u), s = (int)lroundf((float)glass / GFX_SCALE_F);
    return s < 0 ? 0 : s > m ? m : s;
}

static void bigset_at(ui_t *u, int t, int row)
{
    bs_lay();
    u->setup_tab = t;
    u->setup_pick = row >= 0 ? row : brow(t, 0);
    u->setup_scroll = 0;
    if (row < 0) return;
    int k = 0;
    bt_of(row, &k);
    u->setup_scroll = scroll_clamp(u, k * (L.row_h + L.row_gap) - (L.list.h - L.row_h) / 2);   // in the middle
}

static void pick_row(ui_t *u, int k)                   /* a tap on a row: the window is its, and all of it in view */
{
    const int i = brow(bt_tab(u), k);
    if (i < 0) return;
    u->setup_pick = i;
    const int top = k * (L.row_h + L.row_gap), s = scroll_g(u);
    if (top < s) u->setup_scroll = scroll_clamp(u, top);
    else if (top + L.row_h > s + L.list.h) u->setup_scroll = scroll_clamp(u, top + L.row_h - L.list.h + 1);
}

/* --- the rows' words --- */

static int is_act(int i)                               /* a row whose key opens a page */
{
    switch (i) {
    case S_TOUCH: case S_WATCH: case S_WIFI: case S_HOME: case S_ABOUT:
#if DESK_SQUARE
    case S_SHIPS:
#endif
#if UI_EVENTS
    case S_LED_TEST:
#endif
        return 1;
    default:
        return 0;
    }
}

/* a key's word in its colour: ON green or in its event's own, OFF dim (the small faces' state_button) */
static uint32_t word_col(int i, const char *s)
{
    if (!strcmp(s, "OFF") || !strcmp(s, "HIDE")) return C_DIM;
    if (!strcmp(s, "ON") || !strcmp(s, "SHOW")) {
#if UI_EVENTS
        if (led_event(i) >= 0) return mixc(event_colour(led_event(i)), RGB(255, 255, 255), 0.15f);
#endif
        return P_GREEN;
    }
    return is_act(i) ? C_PRIM : C_FOCUS;
}

/* the words a switch says, in the order its key goes through them: word k into b. back: how many, 0 for a row that
 * opens a page or is a number */
static int opt_word(const ui_t *u, int i, int k, char *b, int sz)
{
    static const char *const ONOFF[2] = { "ON", "OFF" };
    const char *const *w = ONOFF;
    int n = 2;
    b[0] = 0;
    switch (i) {
    case S_GROUND: { static const char *const W[2] = { "SHOW", "HIDE" }; w = W; break; }
    case S_ALT:    { static const char *const W[2] = { "FT", "M" }; w = W; break; }
    case S_FLIP:   { static const char *const W[2] = { "NORMAL", "FLIPPED" }; w = W; break; }
    case S_LABELS: { static const char *const W[2] = { "ALL", "PICKED" }; w = W; break; }
    case S_CARDS:  { static const char *const W[2] = { "SOLID", "CLEAR" }; w = W; break; }
    case S_FRAMES: { static const char *const W[2] = { "GLOW", "PLAIN" }; w = W; break; }
    case S_SOURCE: { static const char *const W[2] = { "FREE", "FR24" }; w = W; break; }
#if RADAR_BL_GPIO6
    case S_DIMMING: { static const char *const W[2] = { "GPIO 6", "PICTURE" }; w = W; break; }
#endif
#if RADAR_BIG
    case S_DESKMAP: w = DESKMAP_NAME; n = BIGLS; break;
#endif
    case S_NAMES:  { static const char *const W[3] = { "SOFT", "THIN", "BOLD" }; w = W; n = 3; break; }
    case S_SWEEP:  { static const char *const W[4] = { "OFF", "SOFT", "MEDIUM", "CLASSIC" }; w = W; n = 4; break; }
    case S_BEAMSPD: { static const char *const W[BEAM_SPEEDS] = { "FAST", "MEDIUM", "SLOW" }; w = W; n = BEAM_SPEEDS; break; }
    case S_TEMP:   { static const char *const W[TEMP_UNITS] = { "AUTO", "\xC2\xB0" "C", "\xC2\xB0" "F" }; w = W; n = TEMP_UNITS; break; }
    case S_PRES:   { static const char *const W[PRES_UNITS] = { "AUTO", "HPA", "MMHG", "INHG" }; w = W; n = PRES_UNITS; break; }
    case S_WIND:   { static const char *const W[WIND_UNITS] = { "AUTO", "KM/H", "M/S", "MPH", "KT" }; w = W; n = WIND_UNITS; break; }
    case S_RAIN:   { static const char *const W[RAIN_UNITS] = { "AUTO", "MM", "IN" }; w = W; n = RAIN_UNITS; break; }
#if UI_EVENTS
    case S_LED_LEVEL: { static const char *const W[LIGHT_LEVELS] = { "LOW", "MID", "HIGH" }; w = W; n = LIGHT_LEVELS; break; }
    case S_LED_HOLD:  { static const char *const W[LIGHT_HOLDS] = { "TOUCH", "10 S", "WHILE" }; w = W; n = LIGHT_HOLDS; break; }
    case S_LED_NEAR_KM:
        if (k >= 0 && k < LIGHT_NEARS) {
            light_cfg_t c = u->light;
            c.near = (uint8_t)k;
            snprintf(b, (size_t)sz, "%d %s", light_near_units(&c), unit_name(u->cfg.dist_unit));
        }
        return LIGHT_NEARS;
#if RADAR_LED_RED_PIN
    case S_LED_RED:
        if (k >= 0 && k < LIGHT_REDS) {
            light_cfg_t c = u->light;
            c.red = (uint8_t)k;
            snprintf(b, (size_t)sz, "GPIO %d", light_red_gpio(&c));
        }
        return LIGHT_REDS;
#endif
#endif
    case S_DIST:
        if (k >= 0 && k < 3) snprintf(b, (size_t)sz, "%s", unit_name(k));
        return 3;
    case S_SPEED:
        if (k >= 0 && k < SPEED_UNITS) snprintf(b, (size_t)sz, "%s", speed_name(k));
        return SPEED_UNITS;
    case S_THEME:
        if (k >= 0 && k < UI_THEMES) snprintf(b, (size_t)sz, "%s", UI_THEME[k].name);
        return UI_THEMES;
    case S_LOOK:
        if (k >= 0 && k < LOOKS) snprintf(b, (size_t)sz, "%s", LOOK_NAME[k]);
        return LOOKS;
    case S_SERVER:
        if (k >= 0 && k < FREE_SERVERS) snprintf(b, (size_t)sz, "%s", SERVER_NAME[k]);
        return FREE_SERVERS;
    case S_BACKLIGHT:
    case S_NIGHT:
        if (k >= 0 && k < UI_BACKLIGHTS) {
            if (i == S_NIGHT && !k) snprintf(b, (size_t)sz, "OFF");
            else snprintf(b, (size_t)sz, "%d%%", ui_backlight_pct(k));
        }
        return UI_BACKLIGHTS;
    case S_MAP: case S_TYPE: case S_BLOCK: case S_AUTOPILOT: case S_VECTORS: case S_BEAM: case S_CLOCK: case S_LOST:
    case S_CONFLICT: case S_HELP: case S_WX_STORM: case S_WX_PRESSURE: case S_WX_AIR: case S_WX_RADIATION:
#if UI_EVENTS
    case S_LED_SOS: case S_LED_RANGE: case S_LED_UP: case S_LED_DOWN: case S_LED_NEAR: case S_LED_NODATA: case S_LED_WEATHER:
    case S_LED_SCREEN:
#endif
        break;
    default:
        return 0;
    }
    if (k >= 0 && k < n) snprintf(b, (size_t)sz, "%s", w[k]);
    return n;
}

static int opt_on(const ui_t *u, int i, int k, const char *w)   /* the word k is what the row says now */
{
    if (i >= S_TEMP && i <= S_RAIN) {                  // AUTO says its unit too: by the step, not the word
        const uint8_t set[4] = { u->units.temp, u->units.pres, u->units.wind, u->units.rain };
        return set[i - S_TEMP] == k;
    }
    char v[32];
    value_text(u, i, v, sizeof v);
    return !strcmp(v, w);
}

/* a word under the window: the row's key pressed till it says it, as a finger on it would. a few presses at most */
static void set_opt(ui_t *u, int i, int k, ui_cmd_t *cmd)
{
    char w[24];
    const int n = opt_word(u, i, k, w, sizeof w);
    if (k >= n) return;
    for (int g = 0; g <= n && !opt_on(u, i, k, w); g++) setup_act(u, HIT_SBTN + i, 0, cmd);
}

/* under a row's name: what it does, or what it holds (setup_draw's words) */
static void desc_of(const ui_t *u, int i, char *d, int sz)
{
    snprintf(d, (size_t)sz, "%s", ROWS[i].desc);
    switch (i) {
    case S_HOME:
        if (u->cfg.place[0]) snprintf(d, (size_t)sz, "%s%s%s, %.3f %.3f", u->cfg.place, u->cfg.country[0] ? ", " : "", u->cfg.country,
                                      (double)u->cfg.lat, (double)u->cfg.lon);
        else snprintf(d, (size_t)sz, "%.4f %.4f", (double)u->cfg.lat, (double)u->cfg.lon);
        break;
#if DESK_SQUARE
    case S_SHIPS: {
        const sea_at_t *a = &u->sea_at;
        if (!a->own) snprintf(d, (size_t)sz, "round home, with the planes");
        else if (a->place[0]) snprintf(d, (size_t)sz, "%s%s%s, %.3f %.3f", a->place, a->country[0] ? ", " : "", a->country,
                                       (double)a->lat, (double)a->lon);
        else snprintf(d, (size_t)sz, "%.4f %.4f", (double)a->lat, (double)a->lon);
        break;
    }
#endif
    case S_WIFI:
        if (!u->net.configured) snprintf(d, (size_t)sz, "not set: SET UP, or from the site");
        else snprintf(d, (size_t)sz, "%s%s%s", u->net.ssid, u->net.ssid[0] ? ", " : "", u->net.wifi ? "connected" : "not connected");
        break;
    case S_WATCH:
        if (!u->watch.n) snprintf(d, (size_t)sz, "planes to follow: none");
        else snprintf(d, (size_t)sz, "%d set, %d flying, %d in range", u->watch.n, watch_count(&u->watch, WATCH_AIR), watch_near(&u->watch));
        break;
    case S_ABOUT: {
        const char *v = ui_version ? ui_version : "?";
        if (!u->newest[0]) snprintf(d, (size_t)sz, "version %s", v);
        else if (ui_update(u)) snprintf(d, (size_t)sz, "version %s, %s on the site", v, u->newest);
        else snprintf(d, (size_t)sz, "version %s, the newest", v);
        break;
    }
    default:
        break;
    }
}

/* the words that fit in room, the last ones cut and a dot after them (the mock's fit) */
static void fit(const font_t *f, const char *s, int room, int fl, char *out, int cap)
{
    snprintf(out, (size_t)cap, "%s", s);
    if (tw(f, out, fl) <= room) return;
    int n = (int)strlen(out);
    const int dot = tw(f, ".", fl);
    while (n > 1) {
        n--;
        while (n > 0 && ((unsigned char)out[n] & 0xC0) == 0x80) n--;   // back a whole letter
        out[n] = 0;
        if (tw(f, out, fl) + dot <= room) break;
    }
    while (n > 0 && out[n - 1] == ' ') out[--n] = 0;
    if (n + 1 < cap) {
        out[n] = '.';
        out[n + 1] = 0;
    }
}

/* the summary under a tab's name: what it holds now */
static void summary(const ui_t *u, int t, char *b, int sz)
{
    char x[32], y[32], z[32];
    switch (t) {
    case BT_SCREEN:
        value_text(u, S_THEME, x, sizeof x);
        value_text(u, S_BACKLIGHT, y, sizeof y);
        if (RADAR_WEB) {                               // the twin has no light of its own
            snprintf(b, (size_t)sz, "%s", x);
        } else {
            snprintf(b, (size_t)sz, "%s %s", x, y);
        }
        break;
    case BT_RADAR:
        value_text(u, S_RANGE, x, sizeof x);
        value_text(u, S_UP, y, sizeof y);
        snprintf(b, (size_t)sz, "%s, %s", x, u->cfg.up ? y : "N UP");
        break;
    case BT_PLANES:
#if RADAR_TUBE
        // the tube writes its labels its own way (its windows' SET): here whether any plane is left out
        snprintf(b, (size_t)sz, "%s", u->opt.fl_lo || u->opt.fl_hi || !u->cfg.ground ? "SOME HIDDEN" : "ALL SHOWN");
#else
        value_text(u, S_LABELS, x, sizeof x);
        snprintf(b, (size_t)sz, "%s%s", x, u->opt.vectors ? ", VECTORS" : "");
#endif
        break;
    case BT_UNITS: {
        value_text(u, S_ALT, y, sizeof y);
        value_text(u, S_TEMP, z, sizeof z);
        const char *tz = strncmp(z, "AUTO ", 5) ? z : z + 5;
        snprintf(b, (size_t)sz, "%s %s %s", unit_name(u->cfg.dist_unit), y, tz);
        break;
    }
    case BT_ALARM: {                                   // the events and the warnings that are on
        int on = 0, all = 0;
        for (int k = 0, i; (i = brow(t, k)) >= 0; k++) {
            int counts = i >= S_WX_STORM && i <= S_WX_RADIATION;
#if UI_EVENTS
            counts |= led_event(i) >= 0;
#endif
            if (!counts) continue;
            value_text(u, i, x, sizeof x);
            all++;
            on += !strcmp(x, "ON");
        }
        snprintf(b, (size_t)sz, "%d OF %d ON", on, all);
        break;
    }
    default:
        value_text(u, S_SOURCE, x, sizeof x);
        value_text(u, S_SERVER, y, sizeof y);
        snprintf(b, (size_t)sz, "%s %s", x, y);
        break;
    }
}

/* --- its shapes: the desk's (2026-12-23, his "the settings over the desk, see-through"): its plates the desk's round
 * glass, see-through over the picture as the desk's windows are; its keys round; ON and OFF a switch --- */

static uint32_t s_bs_op = 256u;                        /* the plates' paint: 158 of 256 over the picture, as the desk's windows */
#define BS_WIN_R uu(18)                                /* the window's corners: the desk's windows' */
#define BS_TAB_R uu(14)                                /* a tab's */
#define BS_ROW_R uu(12)                                /* a row's */
#define BS_KEY_R uu(7)                                 /* a key's: the desk's and the tube's */

/* a plate of the desk's glass */
static void plate(canvas_t *cv, const box_t *b, int r, int lit_up)
{
    big_round_glass(cv, b->x, b->y, b->w, b->h, r, lit_up, 0, 0, s_bs_op);
}

static void key_glass(canvas_t *cv, const box_t *b, int lit_up)
{
    big_round_glass(cv, b->x, b->y, b->w, b->h, BS_KEY_R, lit_up, 0, 0, s_bs_op);
}

/* a box with its corners round r: its inside fc of fa (of 256), a line wd wide inside its edge lc of la. one pass, the
 * edge smooth by how far each pixel's middle stands from it */
static void rbox(canvas_t *cv, float x, float y, float w, float h, float r, uint32_t fc, int fa, float wd, uint32_t lc, int la)
{
    if (!gfx_touches(cv, (int)y - 1, (int)(y + h) + 1)) {
        return;
    }
    r = fminf(r, fminf(w, h) * 0.5f);
    const float mx = x + w * 0.5f, my = y + h * 0.5f, hx = w * 0.5f - r, hy = h * 0.5f - r;
    const int line = la > 0 && wd > 0.0f;
    /* a pixel deeper in than this, across and down, gets the fill alone and no line: a row's middle that deep is done without
     * the sums. on the 7" a box's sums at each pixel, calls to fminf and fmaxf among them, were a sixth of SET's time */
    const float deep = r - (line ? wd : 0.0f) - 1.0f;
    const int px0 = imx((int)floorf(x), 0), px1 = imn((int)ceilf(x + w), GFX_PW);
    for (int py = imx((int)floorf(y), cv->y0); py < imn((int)ceilf(y + h), cv->y0 + cv->h); py++) {
        uint32_t *row = cv->px + (py - cv->y0) * GFX_PW;
        const float qy = fabsf((float)py + 0.5f - my) - hy, oy = qy > 0.0f ? qy : 0.0f;
        int s0 = 1, s1 = 0;                            // the row's deep pixels: none yet
        if (qy <= deep) {
            const float l = hx + (qy <= 0.0f ? deep : 0.0f);   // how far from the middle across: in a corner's rows, the straight part's
            if (l > 0.0f) {
                s0 = (int)ceilf(mx - l - 0.5f) + 1;    // a pixel short at each end, for the floats' sake: those go the long way
                s1 = (int)floorf(mx + l - 0.5f) - 1;
            }
        }
        for (int px = px0; px < px1; px++) {
            if (px >= s0 && px <= s1) {
                row[px] = (fa > 0 ? blend(row[px], fc, (uint32_t)fa) : row[px]) | GFX_OPAQUE;
                continue;
            }
            const float qx = fabsf((float)px + 0.5f - mx) - hx, ox = qx > 0.0f ? qx : 0.0f, m = qx > qy ? qx : qy;
            const float len = ox > 0.0f && oy > 0.0f ? ui_root(ox * ox + oy * oy) : ox + oy;   // a root round the corners only
            const float d = len + (m < 0.0f ? m : 0.0f) - r;   // from the edge, inside below 0
            const float in = clampf(0.5f - d, 0.0f, 1.0f);
            if (in <= 0.0f) {
                continue;
            }
            uint32_t p = row[px];
            if (fa > 0) {
                p = blend(p, fc, (uint32_t)(in * (float)fa));
            }
            if (line) {
                const float e0 = 0.5f - d, e1 = d + wd + 0.5f;
                const float on = clampf(e0 < e1 ? e0 : e1, 0.0f, 1.0f);
                if (on > 0.0f) {
                    p = blend(p, lc, (uint32_t)(on * (float)la));
                }
            }
            row[px] = p | GFX_OPAQUE;
        }
    }
}

/* the words under the window: a key each, the one it says now lit, a bar of the theme's light under its word */
static void chip_w(canvas_t *cv, const box_t *b, const char *s, int lit_up, int pressed)
{
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    key_glass(cv, b, lit_up || pressed);
    txt(cv, &FONT_SMALL, s, (float)b->x + (float)b->w / 2.0f, (float)b->y + (float)b->h / 2.0f + 5.2f * BS,
        lit_up || pressed ? C_FOCUS : C_PRIM, 255, T_CENTRE, T_SPACED);
    if (lit_up) {
        fill(cv, b->x + b->w / 2 - uu(8), b->y + b->h - uu(5), uu(16), imx(1, uu(2)), C_PRIM, 255);
    }
}

/* a key: its word in the middle, in the colour it says. a share (a light's %) has a bar along its foot */
static void bkey(canvas_t *cv, const box_t *b, const char *s, uint32_t col, int pressed, const font_t *f)
{
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    key_glass(cv, b, pressed);
    const float dy = (f == &FONT_MEDIUM ? 7.4f : 5.3f) * BS;
    txt(cv, f, s, (float)b->x + (float)b->w / 2.0f, (float)b->y + (float)b->h / 2.0f + dy, pressed ? C_FOCUS : col, 255, T_CENTRE, 0);
    const size_t n = strlen(s);
    if (n > 1 && s[n - 1] == '%') {
        const int p = imn(atoi(s), 100);
        fill(cv, b->x + uu(6), b->y + b->h - uu(5), imx(1, (b->w - uu(12)) * p / 100), imx(1, uu(1.5f)), col, al(0.85f));
    }
}

/* a key that opens a page: its word, then the way on */
static void act_key(canvas_t *cv, const box_t *b, const char *s, int pressed)
{
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    key_glass(cv, b, pressed);
    const uint32_t c = pressed ? C_FOCUS : C_PRIM;
    const float cy = (float)b->y + (float)b->h / 2.0f, ax = (float)(b->x + b->w - uu(13)), a = 4.0f * BS, w = lw(1.6f);
    txt(cv, &FONT_SMALL, s, (float)b->x + (float)(b->w - uu(14)) / 2.0f, cy + 5.3f * BS, c, 255, T_CENTRE, 0);
    gfx_line(cv, ax - a * 0.5f, cy - a, ax + a * 0.5f, cy, w, c, 255);
    gfx_line(cv, ax + a * 0.5f, cy, ax - a * 0.5f, cy + a, w, c, 255);
}

/* ON and OFF as a switch: its track lit in the row's own colour when on, the knob at that end */
static void switch_key(canvas_t *cv, const box_t *b, int on, uint32_t col, int pressed)
{
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    const float h = (float)uu(24), w = (float)uu(44), x = (float)b->x + ((float)b->w - w) / 2.0f, y = (float)b->y + ((float)b->h - h) / 2.0f;
    if (on) {
        rbox(cv, x, y, w, h, h / 2.0f, mixc(C_BG0, col, 0.5f), 240, lw(1.5f), col, 255);
    } else {
        rbox(cv, x, y, w, h, h / 2.0f, C_BG0, 200, lw(1.5f), C_QUIET, 230);
    }
    const float kr = h / 2.0f - (float)uu(4) + (pressed ? 1.0f : 0.0f), kx = on ? x + w - h / 2.0f : x + h / 2.0f, ky = y + h / 2.0f;
    gfx_disc(cv, kx, ky + 1.0f, kr + 0.5f, C_BG0, 140);   // its shadow
    gfx_disc(cv, kx, ky, kr, on ? C_FOCUS : C_DIM, 255);
}

/* a row that is ON or OFF, SHOW or HIDE: a switch. 1 on, 0 off, -1 none (a level, a name, a page) */
static int switch_of(const ui_t *u, int i)
{
    if (ROWS[i].kind != K_BTN || is_act(i)) return -1;
    char a[24], b[24], v[32];
    if (opt_word(u, i, 0, a, sizeof a) != 2) return -1;
    opt_word(u, i, 1, b, sizeof b);
    if (!(!strcmp(a, "ON") && !strcmp(b, "OFF")) && !(!strcmp(a, "SHOW") && !strcmp(b, "HIDE"))) return -1;
    value_text(u, i, v, sizeof v);
    return !strcmp(v, a);
}

/* - and +, the signs in lines */
static void sign_key(canvas_t *cv, const box_t *b, int plus, int pressed)
{
    if (!gfx_touches(cv, b->y - 1, b->y + b->h + 1)) return;
    key_glass(cv, b, pressed);
    const float cx = (float)b->x + (float)b->w / 2.0f, cy = (float)b->y + (float)b->h / 2.0f, s = 6.0f * BS, w = lw(2.0f);
    const uint32_t c = pressed ? C_FOCUS : C_PRIM;
    gfx_line(cv, cx - s, cy, cx + s, cy, w, c, 255);
    if (plus) gfx_line(cv, cx, cy - s, cx, cy + s, w, c, 255);
}

/* a row's icon (row_icon above), drawn in the layout's pixels as the small faces have it: half as big again on the glass */
static void row_icon_at(const ui_t *u, const canvas_t *cv, int i, float gx, float gy)
{
    canvas_t ly = *cv;
    ly.glass = 0;
    const float S = GFX_SCALE_F, h = (S - 1.0f) / 2.0f;
    row_icon(u, &ly, i, (gx - h) / S, (gy - h) / S);
}

/* the owl's face alone, its eyes in their colour (0: the radar's): owl_at's, and the ALARM tab's (tab_live) */
static void owl_face(canvas_t *cv, float x, float y, float r, uint32_t eyes)
{
    gfx_disc(cv, x, y + (float)uu(2), r - (float)uu(2), C_GLASS, 255);
    gfx_ring(cv, x, y + (float)uu(2), r - (float)uu(2), lw(1.5f), C_PRIM, al(0.9f));
    for (int s = -1; s <= 1; s += 2) {
        const float k = (float)s;
        gfx_tri(cv, x + k * r * 0.35f, y - r * 0.74f, x + k * r * 0.7f, y - r * 1.12f, x + k * r * 0.76f, y - r * 0.6f, C_LOW, 255);
        const float ex = x + k * r * 0.36f, ey = y - r * 0.03f;
        gfx_disc(cv, ex, ey, r * 0.32f, C_LOW, 255);
        gfx_disc(cv, ex, ey, r * 0.24f, C_FOCUS, 255);
        gfx_disc(cv, ex, ey, r * 0.16f, eyes ? eyes : C_PRIM, 255);
        gfx_disc(cv, ex, ey, r * 0.09f, C_BG0, 255);
    }
    gfx_tri(cv, x - r * 0.12f, y + r * 0.26f, x + r * 0.12f, y + r * 0.26f, x, y + r * 0.47f, C_LOW, 255);
}

/* the owl at home, its eyes lit in the colour of what happened (the desk's) */
static void owl_at(canvas_t *cv, float x, float y, float r, uint32_t glow, uint32_t eyes)
{
    if (glow) {
        gfx_ring(cv, x, y, r + (float)uu(14), lw(9.0f), glow, al(0.16f));
        gfx_ring(cv, x, y, r + (float)uu(14), lw(3.0f), glow, 255);
    } else {
        dash_ring(cv, x, y, r + (float)uu(14), (float)uu(3), (float)uu(4), C_QUIET, al(0.8f));
    }
    owl_face(cv, x, y, r, eyes);
}

static void home_mark(canvas_t *cv, float x, float y)  /* home, as the scope has it */
{
    const float P[14] = { x, y - uu(5), x + uu(4.5f), y, x + uu(3), y, x + uu(3), y + uu(4), x - uu(3), y + uu(4), x - uu(3), y,
                          x - uu(4.5f), y };
    gfx_poly(cv, P, 7, C_HOME, 255);
}

/* a value big: its figures in the large letters (they have no others), what follows in the medium ones, the two
 * centred together on mid */
static void big_value(canvas_t *cv, const char *s, float mid, float y, uint32_t c)
{
    char head[24];
    int n = 0;
    while (s[n] && n < (int)sizeof head - 1 && strchr("0123456789.,-+%:/", s[n])) {
        head[n] = s[n];
        n++;
    }
    head[n] = 0;
    const char *tail = s + n;
    while (*tail == ' ') tail++;
    if (!n) {                                          // no figures: the medium letters only
        txt(cv, &FONT_MEDIUM, s, mid, y, c, 255, T_CENTRE, 0);
        return;
    }
    const int gap = *tail ? uu(6) : 0, wh = tw(&FONT_LARGE, head, 0), wt = *tail ? tw(&FONT_MEDIUM, tail, 0) : 0;
    const float x = mid - (float)(wh + gap + wt) / 2.0f;
    txt(cv, &FONT_LARGE, head, x, y, c, 255, T_LEFT, 0);
    if (*tail) txt(cv, &FONT_MEDIUM, tail, x + (float)(wh + gap), y, c, 255, T_LEFT, 0);
}

/* --- the tabs' pictures: lines, a size up and glowing, the theme's colour and its amber. drawn in a box of 48 --- */

static void gline(canvas_t *cv, float x0, float y0, float x1, float y1, float w, uint32_t c)
{
    gfx_line(cv, x0, y0, x1, y1, w * 3.0f, c, al(0.14f));
    gfx_line(cv, x0, y0, x1, y1, w, c, 255);
}

/* an arc (compass degrees, d0 < d1) in pieces of 15 degrees at most, each piece's end turned from the last by a product:
 * gfx_arc's piece of 4 degrees and its two sines each, on each of the 7"'s strips of 4 rows, were most of SET's frame */
static void iarc(canvas_t *cv, float x, float y, float r, float d0, float d1, float w, uint32_t c, int a)
{
    if (!gfx_touches(cv, (int)(y - r - w - 2.0f), (int)(y + r + w + 2.0f))) return;
    const int n = imx(2, (int)ceilf((d1 - d0) / 15.0f));
    const float st = (d1 - d0) / (float)n * D2R, cs = cosf(st), sn = sinf(st);
    float s = sinf(d0 * D2R), k = cosf(d0 * D2R), px = x + r * s, py = y - r * k;
    for (int i = 0; i < n; i++) {
        const float s1 = s * cs + k * sn, k1 = k * cs - s * sn;   // the angle on by st
        s = s1;
        k = k1;
        const float qx = x + r * s, qy = y - r * k;
        if (gfx_touches(cv, (int)(fminf(py, qy) - w - 2.0f), (int)(fmaxf(py, qy) + w + 2.0f))) gfx_line(cv, px, py, qx, qy, w, c, a);
        px = qx;
        py = qy;
    }
}

static void garc(canvas_t *cv, float x, float y, float r, float d0, float d1, float w, uint32_t c)
{
    iarc(cv, x, y, r, d0, d1, w * 3.0f, c, al(0.14f));
    iarc(cv, x, y, r, d0, d1, w, c, 255);
}

static void gring(canvas_t *cv, float x, float y, float r, float w, uint32_t c)
{
    gfx_ring(cv, x, y, r, w * 3.0f, c, al(0.14f));
    gfx_ring(cv, x, y, r, w, c, 255);
}

static void tab_icon(canvas_t *cv, int t, int x, int y, int s, int lit_up)
{
    if (!gfx_touches(cv, y - 6, y + s + 6)) return;
    const float k = (float)s / 48.0f, w = fmaxf(1.5f, 2.0f * k);
    const uint32_t c = lit_up ? C_PRIM : mixc(C_PRIM, C_BG0, 0.2f), a = C_LOW;
#define IPX(v) ((float)x + (float)(v) * k)
#define IPY(v) ((float)y + (float)(v) * k)
    switch (t) {
    case BT_SCREEN:                                    // the glass on its foot, the sun and the moon on it
        gline(cv, IPX(5), IPY(8), IPX(43), IPY(8), w, c);
        gline(cv, IPX(43), IPY(8), IPX(43), IPY(34), w, c);
        gline(cv, IPX(43), IPY(34), IPX(5), IPY(34), w, c);
        gline(cv, IPX(5), IPY(34), IPX(5), IPY(8), w, c);
        gline(cv, IPX(24), IPY(34), IPX(24), IPY(40), w, c);
        gline(cv, IPX(15), IPY(41), IPX(33), IPY(41), w, c);
        garc(cv, IPX(30), IPY(21), 5.5f * k, 201.6f, 338.4f, w, c);
        garc(cv, IPX(33), IPY(21), 4.5f * k, 189.0f, 351.0f, w, c);
        gfx_ring(cv, IPX(16), IPY(21), 3.5f * k, w, a, 255);
        for (int r = 0; r < 8; r++) {
            const float an = (float)r * 0.7853982f;
            gline(cv, IPX(16 + cosf(an) * 6.0f), IPY(21 + sinf(an) * 6.0f), IPX(16 + cosf(an) * 8.5f), IPY(21 + sinf(an) * 8.5f), w, a);
        }
        break;
    case BT_RADAR:                                     // the scope, its rings, the beam and a plane in it
        for (int s2 = 0; s2 < 8; s2++) {
            const float d0 = (-12.3f + (float)s2 * 7.16f) * D2R, d1 = (-12.3f + (float)(s2 + 1) * 7.16f) * D2R;
            gfx_tri(cv, IPX(24), IPY(24), IPX(24 + sinf(d0) * 19.0f), IPY(24 - cosf(d0) * 19.0f), IPX(24 + sinf(d1) * 19.0f),
                    IPY(24 - cosf(d1) * 19.0f), c, al(0.05f + 0.4f * (float)(s2 + 1) / 8.0f));
        }
        gring(cv, IPX(24), IPY(24), 19.0f * k, w, c);
        gring(cv, IPX(24), IPY(24), 11.0f * k, w, c);
        gline(cv, IPX(24), IPY(24), IPX(37.4f), IPY(10.6f), w, c);
        gfx_disc(cv, IPX(31), IPY(15), 2.6f * k, a, 255);
        break;
    case BT_PLANES:                                    // a plane, its line to its card
        silhouette(cv, KIND_JET, IPX(15), IPY(31), 45.0f, 1.25f * k, c, 255);
        gline(cv, IPX(22), IPY(24), IPX(27), IPY(19), w, c);
        gline(cv, IPX(27), IPY(6), IPX(43), IPY(6), w, c);
        gline(cv, IPX(43), IPY(6), IPX(43), IPY(19), w, c);
        gline(cv, IPX(43), IPY(19), IPX(27), IPY(19), w, c);
        gline(cv, IPX(27), IPY(19), IPX(27), IPY(6), w, c);
        gline(cv, IPX(30.5f), IPY(10.5f), IPX(39.5f), IPY(10.5f), w, a);
        gline(cv, IPX(30.5f), IPY(14.5f), IPX(36), IPY(14.5f), w, a);
        break;
    case BT_UNITS:                                     // a ruler, a thermometer standing on it
        gline(cv, IPX(5), IPY(30), IPX(43), IPY(30), w, c);
        gline(cv, IPX(43), IPY(30), IPX(43), IPY(40), w, c);
        gline(cv, IPX(43), IPY(40), IPX(5), IPY(40), w, c);
        gline(cv, IPX(5), IPY(40), IPX(5), IPY(30), w, c);
        for (int i = 0; i < 7; i++) gline(cv, IPX(10 + i * 5), IPY(30), IPX(10 + i * 5), IPY(i % 2 ? 34 : 36), w, c);
        gline(cv, IPX(14), IPY(24), IPX(14), IPY(8), w, c);
        garc(cv, IPX(17), IPY(8), 3.0f * k, 270.0f, 450.0f, w, c);
        gline(cv, IPX(20), IPY(8), IPX(20), IPY(24), w, c);
        gline(cv, IPX(17), IPY(23), IPX(17), IPY(13), w, a);
        gfx_ring(cv, IPX(31), IPY(13), 3.5f * k, w, a, 255);
        break;
    case BT_ALARM:                                     // a bell, ringing
        garc(cv, IPX(24), IPY(21), 10.0f * k, 270.0f, 450.0f, w, c);
        gline(cv, IPX(14), IPY(21), IPX(12), IPY(33), w, c);
        gline(cv, IPX(34), IPY(21), IPX(36), IPY(33), w, c);
        gline(cv, IPX(12), IPY(33), IPX(36), IPY(33), w, c);
        gline(cv, IPX(24), IPY(11), IPX(24), IPY(7), w, c);
        garc(cv, IPX(24), IPY(37), 3.0f * k, 90.0f, 270.0f, w, a);
        garc(cv, IPX(24), IPY(22), 17.0f * k, 54.0f, 111.6f, w, a);
        garc(cv, IPX(24), IPY(22), 17.0f * k, 248.4f, 306.0f, w, a);
        break;
    default:                                           // DATA: the WiFi's waves over a house
        for (int r = 1; r <= 3; r++) garc(cv, IPX(24), IPY(24), 6.0f * (float)r * k, 315.0f, 405.0f, w, c);
        gline(cv, IPX(15), IPY(37), IPX(24), IPY(29), w, a);
        gline(cv, IPX(24), IPY(29), IPX(33), IPY(37), w, a);
        gline(cv, IPX(18), IPY(35), IPX(18), IPY(44), w, a);
        gline(cv, IPX(18), IPY(44), IPX(30), IPY(44), w, a);
        gline(cv, IPX(30), IPY(44), IPX(30), IPY(35), w, a);
        break;
    }
#undef IPX
#undef IPY
}

/* --- the tabs' pictures as small windows of the board itself (2026-12-23, his "ours, beautiful like that"): no icon
 * of a thing, the thing as this board has it now. where there is nothing to show yet, the tab's lines above --- */

/* RADAR's: its scope small, still: the rings, the beam and the light behind it, the planes it has round home now */
static void live_scope(ui_t *u, canvas_t *cv, float cx, float cy, float r)
{
    const fr_cfg_t *c = &u->cfg;
    gfx_disc(cv, cx, cy, r, C_BG0, 255);
    for (int s = 0; s < 12; s++) {                     // the light behind the beam, fading
        const float a0 = (float)(s * 5) * D2R, a1 = (float)(s * 5 + 5) * D2R;
        gfx_tri(cv, cx, cy, cx + sinf(a0) * r, cy - cosf(a0) * r, cx + sinf(a1) * r, cy - cosf(a1) * r, C_PRIM, al(0.32f * (float)(s + 1) / 12.0f));
    }
    gfx_line(cv, cx, cy, cx + sinf(60.0f * D2R) * r, cy - cosf(60.0f * D2R) * r, lw(1.2f), C_FOCUS, al(0.85f));
    dash_ring(cv, cx, cy, r / 2.0f, lw(1.5f), lw(2.5f), C_PRIM, al(0.45f));
    gfx_ring(cv, cx, cy, r, lw(1.2f), C_PRIM, al(0.85f));
    const float rk = range_km(c), up = (float)c->up, dr = fmaxf(1.0f, r * 0.07f);
    int n = 0;
    for (int k = 0; k < u->n_order && n < 40; k++) {
        const plane_t *p = &u->snap.p[u->order[k]];
        if (!in_band(u, p)) continue;
        float brg;
        const float d = from_home(u, p, &brg);
        if (d > rk) continue;
        const float a = (brg - up) * D2R;
        gfx_disc(cv, cx + sinf(a) * d / rk * r * 0.94f, cy - cosf(a) * d / rk * r * 0.94f, dr, n ? C_FOCUS : C_LOW, 255);   // the nearest amber
        n++;
    }
    gfx_disc(cv, cx, cy, dr, C_HOME, 255);
}

/* a light with its glow: a plane's, the data's lamp */
static void lamp(canvas_t *cv, float x, float y, float r, uint32_t c)
{
    gfx_disc(cv, x, y, r * 2.2f, c, al(0.22f));
    gfx_disc(cv, x, y, r, c, 255);
}

/* PLANES': one over the city by night, by its lights as a plane is seen then, its line down to the ground as the desk
 * draws it */
static void live_plane(canvas_t *cv, float x, float y, float s)
{
    const float k = s / 48.0f, cx = x + s * 0.5f, py = y + s * 0.36f, sz = 1.7f * k, ss = 9.0f * sz;
    uint32_t seed = 7u;
    for (int i = 0; i < 26; i++) {                     // the city's lights below
        seed = seed * 1103515245u + 12345u;
        const float lx = x + s * 0.1f + (float)((seed >> 8) % 1000u) / 1000.0f * s * 0.8f;
        seed = seed * 1103515245u + 12345u;
        const float ly = y + s * 0.74f + (float)((seed >> 8) % 1000u) / 1000.0f * s * 0.16f;
        gfx_disc(cv, lx, ly, 0.75f * k, C_LOW, al(0.8f));
    }
    gfx_line(cv, cx, py + ss * 0.2f, cx, y + s * 0.82f, lw(1.0f), C_PRIM, al(0.55f));
    gfx_ring(cv, cx, y + s * 0.84f, 2.2f * k, lw(1.0f), C_PRIM, al(0.6f));
    silhouette(cv, KIND_JET, cx, py, 0.0f, sz, C_FOCUS, 255);
    lamp(cv, cx - 0.98f * ss, py + 0.32f * ss, 1.2f * k, RGB(255, 60, 60));    // red on the left wingtip
    lamp(cv, cx + 0.98f * ss, py + 0.32f * ss, 1.2f * k, RGB(60, 255, 110));   // green on the right
    lamp(cv, cx, py + 0.98f * ss, 1.1f * k, RGB(255, 255, 255));               // white at the tail
}

/* UNITS': the weather's dial small, the heat now in the units chosen. 0: no weather yet */
static int live_weather(const ui_t *u, canvas_t *cv, float cx, float cy, float r)
{
    if (!u->wx) return 0;
    gfx_disc(cv, cx, cy, r, C_BG0, 255);
    for (int i = 0; i < 12; i++) {                     // the dial's hours
        const float a = (float)(i * 30) * D2R;
        gfx_line(cv, cx + sinf(a) * r * 0.82f, cy - cosf(a) * r * 0.82f, cx + sinf(a) * r * 0.95f, cy - cosf(a) * r * 0.95f, lw(1.0f), C_PRIM,
                 i % 3 ? al(0.4f) : al(0.85f));
    }
    gfx_ring(cv, cx, cy, r, lw(1.2f), C_PRIM, al(0.85f));
    char t[16];
    deg_text(u, u->wx->now_t10, t, sizeof t);
    const font_t *f = tw(&FONT_MEDIUM, t, 0) <= (int)(r * 1.45f) ? &FONT_MEDIUM : &FONT_SMALL;
    txt(cv, f, t, cx, cy + (f == &FONT_MEDIUM ? 7.4f : 5.3f) * BS, C_FOCUS, 255, T_CENTRE, 0);
    return 1;
}

/* ALARM's: the owl, its ring lit in the colour of what lights now, its eyes too */
static void live_owl(const ui_t *u, canvas_t *cv, float cx, float cy, float s)
{
    uint32_t glow = 0;
#if UI_EVENTS
    if (u->alarm) glow = event_colour(u->alarm - 1);
#else
    (void)u;
#endif
    const float r = s * 0.27f, rr = r + s * 0.14f;
    if (glow) {
        gfx_ring(cv, cx, cy, rr, lw(5.0f), glow, al(0.18f));
        gfx_ring(cv, cx, cy, rr, lw(2.0f), glow, 255);
    } else {
        dash_ring(cv, cx, cy, rr, lw(2.0f), lw(3.0f), C_QUIET, al(0.8f));
    }
    owl_face(cv, cx, cy, r, glow);
}

/* DATA's: the WiFi's four bars as the desk counts them, and the planes' data lamp: green it answers, amber it says wait
 * or no, red no answer came, dim not asked yet */
static void live_signal(const ui_t *u, canvas_t *cv, float x, float y, float s)
{
    const int8_t rs = u->net.rssi;
    const int bars = !u->net.wifi ? 0 : !rs ? 3 : rs >= -55 ? 4 : rs >= -65 ? 3 : rs >= -75 ? 2 : 1;
    const float bw = s * 0.11f, gap = s * 0.07f, x0 = x + s * 0.2f, base = y + s * 0.8f;
    for (int i = 0; i < 4; i++) {
        const float h = s * (0.18f + 0.13f * (float)i), bx = x0 + (float)i * (bw + gap);
        fill(cv, (int)lroundf(bx), (int)lroundf(base - h), (int)lroundf(bw), (int)lroundf(h), i < bars ? C_PRIM : C_QUIET, i < bars ? 255 : al(0.45f));
    }
    const nsrc_t *a = &u->net.src[NSRC_LOL], *b = &u->net.src[NSRC_FI], *q = b->at > a->at ? b : a;
    const uint32_t c = !u->net.wifi || !q->at ? C_QUIET : q->http == 200 ? P_GREEN : q->http == 0 ? C_ALARM : C_LOW;
    lamp(cv, x + s * 0.27f, y + s * 0.3f, s * 0.06f, c);
}

/* a tab's window: its dark glass, round, its edge lit with the tab, what it shows inside */
static void tab_live(ui_t *u, canvas_t *cv, int t, int x, int y, int s, int lit_up)
{
    if (!gfx_touches(cv, y - 6, y + s + 6)) return;
    const float fx = (float)x, fy = (float)y, fs = (float)s, cx = fx + fs / 2.0f, cy = fy + fs / 2.0f, rr = fs * 0.21f;
    rbox(cv, fx, fy, fs, fs, rr, C_BG0, 240, 0.0f, 0, 0);
    int shown = 1;
    switch (t) {
    case BT_SCREEN: shown = bigdesk_thumb(u, cv, x, y, s, (int)lroundf(rr)); break;
    case BT_RADAR:  live_scope(u, cv, cx, cy, fs * 0.42f); break;
    case BT_PLANES: live_plane(cv, fx, fy, fs); break;
    case BT_UNITS:  shown = live_weather(u, cv, cx, cy, fs * 0.42f); break;
    case BT_ALARM:  live_owl(u, cv, cx, cy + fs * 0.03f, fs); break;
    default:        live_signal(u, cv, fx, fy, fs); break;
    }
    if (!shown) tab_icon(cv, t, x, y, s, lit_up);
    rbox(cv, fx, fy, fs, fs, rr, 0, 0, lw(1.0f), lit_up ? C_PRIM : C_QUIET, lit_up ? 210 : 150);
}

/* --- the top line, the tabs, the rows --- */

/* the way home: the desk's key with the house on it */
static void home_key(canvas_t *cv, const box_t *b, int pressed)
{
    key_glass(cv, b, pressed);
    const float x = (float)b->x, y = (float)b->y, w = lw(1.6f);
    const uint32_t c = pressed ? C_FOCUS : C_PRIM;
    gfx_line(cv, x + uu(12), y + uu(20), x + uu(23), y + uu(9), w, c, 255);
    gfx_line(cv, x + uu(23), y + uu(9), x + uu(34), y + uu(20), w, c, 255);
    gfx_line(cv, x + uu(15), y + uu(17), x + uu(15), y + uu(29), w, c, 255);
    gfx_line(cv, x + uu(15), y + uu(29), x + uu(31), y + uu(29), w, c, 255);
    gfx_line(cv, x + uu(31), y + uu(29), x + uu(31), y + uu(17), w, c, 255);
}

/* as the desk's top line: SETUP where it says its place, then the tab; the clock and the way home at the right. what the
 * board has to say for its few seconds stands here too, where the eye starts, never over a row */
static void top_line(ui_t *u, canvas_t *cv, int t)
{
    if (!gfx_touches(cv, 0, L.top)) return;
    const int nx = uu(14);
    const int nw = txt(cv, &FONT_MEDIUM, "SETUP", (float)nx, (float)uu(28), ink2(), 255, T_LEFT, T_SHADOW);
    char s[48];
    snprintf(s, sizeof s, "%s%s", BT_NAME[t], over(t) ? ": DRAG TO SCROLL" : "");
    const int sx = nx + nw + uu(12);
    home_key(cv, &L.home, pressing(u, HIT_DESK_HOME));
    int right = L.home.x - uu(10);
    if (from_page(u)) {
        const box_t b = back_box();
        const int p = pressing(u, HIT_SET_BACK);
        key_glass(cv, &b, p);
        txt(cv, &FONT_SMALL, "BACK", (float)b.x + (float)b.w / 2.0f, (float)b.y + (float)b.h / 2.0f + 5.2f * BS, p ? C_FOCUS : C_PRIM, 255, T_CENTRE,
            T_SPACED);
        right = b.x - uu(10);
    }
    txt(cv, &FONT_MEDIUM, u->big.clock, (float)right, (float)uu(24), ink2(), 255, T_RIGHT, T_SHADOW);
    int cw = tw(&FONT_MEDIUM, u->big.clock, 0);
    if (u->net.utc) {
        char d[24];
        date_of(u->net.utc, u->wx ? u->wx->utc_min * 60 : 0, d, sizeof d);
        txt(cv, &FONT_TINY, d, (float)right, (float)uu(37), C_DIM, 255, T_RIGHT, T_SHADOW);
        cw = imx(cw, tw(&FONT_TINY, d, 0));
    }
    const int x1 = right - cw - uu(14), sw = tw(&FONT_SMALL, s, T_SPACED);
    if (ui_until(u->toast_until, u->now) && u->toast[0]) {
        const int w = tw(&FONT_SMALL, u->toast, 0) + uu(28);
        int x0 = sx + sw + uu(14);
        if (w > x1 - x0) {                             // no room after the tab's name: in its place
            x0 = sx - uu(4);
        } else {
            txt(cv, &FONT_SMALL, s, (float)sx, (float)uu(27), C_DIM, 255, T_LEFT, T_SPACED | T_SHADOW);
        }
        const box_t b = { x0 + imx(0, x1 - x0 - w) / 2, uu(8), imn(w, x1 - x0), uu(28) };
        key_glass(cv, &b, 1);
        txt(cv, &FONT_SMALL, u->toast, (float)b.x + (float)b.w / 2.0f, (float)b.y + (float)b.h / 2.0f + 5.3f * BS, C_FOCUS, 255, T_CENTRE, 0);
        return;
    }
    txt(cv, &FONT_SMALL, s, (float)sx, (float)uu(27), C_DIM, 255, T_LEFT, T_SPACED | T_SHADOW);
}

static void rail(ui_t *u, canvas_t *cv, int t)
{
    const int is = imn(uu(48), L.tab_h - uu(14));
    for (int k = 0; k < BTABS; k++) {
        const box_t b = tab_box(k);
        if (!brows(k) || !gfx_touches(cv, b.y - 4, b.y + b.h + 4)) continue;
        const int lit_up = k == t || pressing(u, HIT_BAR + k);
        plate(cv, &b, BS_TAB_R, lit_up);
        tab_live(u, cv, k, b.x + uu(8), b.y + (b.h - is) / 2, is, lit_up);
        const int tx = b.x + uu(8) + is + uu(10), mid = b.y + b.h / 2;
        if (gfx_touches(cv, mid - uu(16), mid + uu(4)))
            txt(cv, &FONT_SMALL, BT_NAME[k], (float)tx, (float)(mid - uu(1)), lit_up ? C_FOCUS : C_PRIM, 255, T_LEFT, T_BOLD | T_SPACED);
        if (gfx_touches(cv, mid + uu(4), mid + uu(19))) {   // what it holds: its rows' words, worked out on its strips alone
            char s[112], f[112];                      // its words, each up to 31: room for all (format-truncation)
            summary(u, k, s, sizeof s);
            fit(&FONT_TINY, s, b.x + b.w - uu(6) - tx, 0, f, sizeof f);
            txt(cv, &FONT_TINY, f, (float)tx, (float)(mid + uu(15)), lit_up ? C_LOW : C_DIM, 255, T_LEFT, 0);
        }
    }
}

/* a row's keys: a number's -, its value and + in k[0..2]; a switch's, a word's or a page's key in k[0] */
static void row_keys(const ui_t *u, int i, const box_t *b, box_t *k)
{
    const int kh = uu(25), ky = b->y + uu(5), x1 = b->x + b->w - uu(8);
    k[0] = k[1] = k[2] = (box_t){ 0, 0, 0, 0 };
    if (ROWS[i].kind == K_NUM) {
        const int kw = uu(28), vw = uu(76);
        k[0] = (box_t){ x1 - kw * 2 - vw, ky, kw, kh };
        k[1] = (box_t){ x1 - kw - vw, ky, vw, kh };
        k[2] = (box_t){ x1 - kw, ky, kw, kh };
        return;
    }
    if (ROWS[i].kind != K_BTN) return;
    if (switch_of(u, i) >= 0) {                        // a switch: its track, and room round it for a finger
        k[0] = (box_t){ x1 - uu(52), ky, uu(52), kh };
        return;
    }
    char v[32];
    value_text(u, i, v, sizeof v);
    const int kw = is_act(i) ? tw(&FONT_SMALL, v, 0) + uu(34) : imx(uu(64), tw(&FONT_SMALL, v, 0) + uu(20));
    k[0] = (box_t){ x1 - kw, ky, kw, kh };
}

static void rows_draw(ui_t *u, canvas_t *cv, int t, int pick)
{
    canvas_t lc;
    if (gfx_sub(cv, L.list.y, L.list.y + L.list.h - 1, &lc)) {
        for (int k = 0, i; (i = brow(t, k)) >= 0; k++) {
            const box_t b = row_box(u, t, k);
            if (!gfx_touches(&lc, b.y - 1, b.y + b.h + 1)) continue;
            const int lit_up = i == pick;
            plate(&lc, &b, BS_ROW_R, lit_up);
            const int my = b.y + b.h / 2;
            if (gfx_touches(&lc, my - uu(18), my + uu(18))) row_icon_at(u, &lc, i, (float)(b.x + uu(22)), (float)my);
            const int tx = b.x + uu(44);
            if (gfx_touches(&lc, b.y + uu(8), b.y + uu(27)))
                txt(&lc, &FONT_SMALL, ROWS[i].label, (float)tx, (float)(b.y + uu(22)), lit_up ? C_FOCUS : C_PRIM, 255, T_LEFT, T_BOLD | T_SPACED);
            if (gfx_touches(&lc, b.y + uu(30), b.y + uu(49))) {   // what it does: worked out on its own strips alone
                char d[112], f[112];
                desc_of(u, i, d, sizeof d);
                fit(&FONT_SMALL, d, b.x + b.w - uu(10) - tx, 0, f, sizeof f);
                txt(&lc, &FONT_SMALL, f, (float)tx, (float)(b.y + uu(44)), C_DIM, 255, T_LEFT, 0);
            }
            if (!gfx_touches(&lc, b.y + uu(4), b.y + uu(31))) continue;   // its keys
            char v[32];
            value_text(u, i, v, sizeof v);
            box_t kb[3];
            row_keys(u, i, &b, kb);
            if (ROWS[i].kind == K_NUM) {
                sign_key(&lc, &kb[0], 0, pressing(u, HIT_SDEC + i));
                sign_key(&lc, &kb[2], 1, pressing(u, HIT_SINC + i));
                txt(&lc, &FONT_SMALL, v, (float)kb[1].x + (float)kb[1].w / 2.0f, (float)kb[1].y + (float)kb[1].h / 2.0f + 5.3f * BS, word_col(i, v), 255,
                    T_CENTRE, 0);
            } else if (ROWS[i].kind == K_BTN) {
                const int sw = switch_of(u, i);
                if (sw >= 0) {
                    switch_key(&lc, &kb[0], sw, word_col(i, "ON"), pressing(u, HIT_SBTN + i));
                } else if (is_act(i)) {
                    act_key(&lc, &kb[0], v, pressing(u, HIT_SBTN + i));
                } else {
                    bkey(&lc, &kb[0], v, word_col(i, v), pressing(u, HIT_SBTN + i), &FONT_SMALL);
                }
            }
        }
    }
    if (over(t)) {                                     // where the list is, along its right edge
        const int x = L.list.x + L.list.w - uu(4), all = content_h(t), m = all - L.list.h;
        rbox(cv, (float)x - 0.5f, (float)L.list.y, (float)imx(1, uu(2)), (float)L.list.h, (float)uu(1), C_QUIET, 90, 0.0f, 0, 0);
        const int h = imx(uu(24), L.list.h * L.list.h / all), s = imn(scroll_g(u), m);
        rbox(cv, (float)(x - 1), (float)(L.list.y + (L.list.h - h) * s / imx(1, m)), (float)imx(2, uu(4)), (float)h, (float)uu(2), C_PRIM, 230, 0.0f, 0,
             0);
    }
}

/* --- the window: what the picked row does --- */

static const plane_t *nearest(const ui_t *u)          /* the nearest plane the scope shows */
{
    const float rk = range_km(&u->cfg);
    for (int k = 0; k < u->n_order; k++) {
        const plane_t *p = &u->snap.p[u->order[k]];
        if (in_band(u, p) && from_home(u, p, NULL) <= rk * 1.02f) return p;
    }
    return NULL;
}

/* the small scope's planes, where each one is: worked out once a frame, not on each of the 7"'s strips of 4 rows (48 planes
 * on each were a fourth of the frame). one for each core: the second one draws strips of the same frame beside the first */
#define SC_PLANES 64
static struct {
    int      ok, n, hidden;
    uint32_t now;
    float    rk, up;
    struct { float x, y; uint8_t i; } p[SC_PLANES];   /* the nearest first, as u->order */
} SC[2];

static void scope_view(ui_t *u, canvas_t *cv)
{
    const fr_cfg_t *c = &u->cfg;
    const float cx = (float)L.pic.x + (float)L.pic.w / 2.0f, cy = (float)(L.pic.y + uu(6) + L.r), r = (float)L.r, up = (float)c->up;
    gfx_disc(cv, cx, cy, r, C_BG0, al(0.92f));
    // the weather's look: the scope gives way to its dial. not on the big face: the weather is its own window there,
    // SET's RADAR and PLANES are the radar's (the look stays the weather's after that window, and the dial showed here)
    if (c->look == LOOK_WEATHER && !RADAR_BIG) {
        gfx_ring(cv, cx, cy, r, lw(1.2f), C_PRIM, al(0.7f));
        row_icon_at(u, cv, S_TURN_WX, cx, cy - (float)uu(28));
        char t[16];
        if (u->wx) deg_text(u, u->wx->now_t10, t, sizeof t);
        else snprintf(t, sizeof t, "--");
        big_value(cv, t, cx, cy + (float)uu(30), C_FOCUS);
        txt(cv, &FONT_TINY, "THE WEATHER", cx, cy + (float)uu(52), C_DIM, 255, T_CENTRE, T_SPACED);
        return;
    }
    const int sw = u->opt.sweep;
    if (sw != SWEEP_OFF) {                             // the beam and the glow behind it, brighter each SWEEP
        const float kk = sw == SWEEP_DIM ? 0.35f : 0.45f + 0.28f * (float)sweep_bright(sw);
        const float b = (float)(u->now % 4000u) / 4000.0f * 360.0f;
        for (int s = 0; s < 12; s++) {
            const float a0 = (b - 60.0f + (float)s * 5.0f) * D2R, a1 = (b - 60.0f + (float)(s + 1) * 5.0f) * D2R;
            gfx_tri(cv, cx, cy, cx + sinf(a0) * r, cy - cosf(a0) * r, cx + sinf(a1) * r, cy - cosf(a1) * r, C_PRIM,
                    al(0.3f * kk * (float)(s + 1) / 12.0f));
        }
        gfx_line(cv, cx, cy, cx + sinf(b * D2R) * r, cy - cosf(b * D2R) * r, lw(1.2f), C_FOCUS, al(0.8f * kk));
    }
    dash_ring(cv, cx, cy, r / 2.0f, (float)uu(2), (float)uu(4), C_PRIM, al(0.45f));
    gfx_ring(cv, cx, cy, r, lw(1.2f), C_PRIM, al(0.8f));
    char s[32];
    value_text(u, S_RANGE, s, sizeof s);
    txt(cv, &FONT_TINY, s, cx + 0.7071f * r - (float)uu(2), cy + 0.7071f * r - (float)uu(4), C_PRIM, 255, T_RIGHT, T_SHADOW);
    const float n = -up * D2R;
    txt(cv, &FONT_TINY, "N", cx + sinf(n) * (r - (float)uu(9)), cy - cosf(n) * (r - (float)uu(9)) + 3.7f * BS, c->up ? C_LOW : C_PRIM, 255,
        T_CENTRE, T_BOLD | T_SHADOW);
    home_mark(cv, cx, cy);
    const float rk = range_km(c);
    const plane_t *near = NULL;
    float nx = 0, ny = 0;
    const int me = cv->helper ? 1 : 0;
    if (!SC[me].ok || SC[me].now != u->now || SC[me].rk != rk || SC[me].up != up) {
        int n = 0, hid = 0;
        for (int k = 0; k < u->n_order; k++) {
            const plane_t *p = &u->snap.p[u->order[k]];
            if (!in_band(u, p)) {
                hid++;
                continue;
            }
            float brg;
            const float d = from_home(u, p, &brg);
            if (d > rk * 1.02f || n >= SC_PLANES) continue;
            const float a = (brg - up) * D2R;
            SC[me].p[n].x = cx + sinf(a) * d / rk * r;
            SC[me].p[n].y = cy - cosf(a) * d / rk * r;
            SC[me].p[n].i = u->order[k];
            n++;
        }
        SC[me].n = n;
        SC[me].hidden = hid;
        SC[me].now = u->now;
        SC[me].rk = rk;
        SC[me].up = up;
        SC[me].ok = 1;
    }
    const int hidden = SC[me].hidden;
    for (int j = 0; j < SC[me].n; j++) {
        const plane_t *p = &u->snap.p[SC[me].p[j].i];
        const float px = SC[me].p[j].x, py = SC[me].p[j].y;
        if (!near) {
            near = p;
            nx = px;
            ny = py;
        }
        if (!gfx_touches(cv, (int)(py - r / 3.0f) - uu(12), (int)(py + r / 3.0f) + uu(12))) continue;   // nor its line ahead
        const uint32_t col = alt_colour(u, p);
        const int pa = u->opt.lost && plane_lost(u, p) ? al(0.35f) : 255;
        if (u->opt.vectors && !p->ground && p->has_spd) {   // a minute ahead, a third of the scope at most
            const float len = fminf(r / 3.0f, p->gs * 1.852f / 60.0f * r / rk), ta = (p->track - up) * D2R;
            gfx_line(cv, px, py, px + sinf(ta) * len, py - cosf(ta) * len, lw(1.2f), col, pa * 3 / 4);
        }
        silhouette(cv, p->kind, px, py, p->track - up, 1.15f * BS, col, pa);
    }
    if (near && gfx_touches(cv, (int)ny - uu(60), (int)ny + uu(60))) {   // the nearest one's label, where it covers the least
        char l1[16], l2[16];
        snprintf(l1, sizeof l1, "%s", near->flight[0] ? near->flight : near->reg);
        if (u->opt.type && near->type[0]) snprintf(l2, sizeof l2, "%s", near->type);
        else fmt_alt(u, near, l2, sizeof l2, 1);
        const int w = imx(tw(&FONT_TINY, l1, 0), tw(&FONT_TINY, l2, 0)) + uu(6), h = 2 * FONT_TINY.line_h + uu(2);
        const int tries[4][2] = { { uu(8), -uu(8) - h }, { -uu(8) - w, -uu(8) - h }, { uu(8), uu(8) }, { -uu(8) - w, uu(8) } };
        int bx = (int)nx + tries[0][0], by = (int)ny + tries[0][1];
        for (int j = 0; j < 4; j++) {
            const int x0 = (int)nx + tries[j][0], y0 = (int)ny + tries[j][1];
            int in = 1;
            for (int q = 0; q < 4; q++) {
                const float qx = (float)(q & 1 ? x0 + w : x0) - cx, qy = (float)(q & 2 ? y0 + h : y0) - cy;
                if (qx * qx + qy * qy > (r - 2.0f) * (r - 2.0f)) in = 0;
            }
            if (in) {
                bx = x0;
                by = y0;
                break;
            }
        }
        fill(cv, bx, by, w, h, C_BG0, u->opt.cards ? al(0.3f) : al(0.85f));
        txt(cv, &FONT_TINY, l1, (float)(bx + uu(3)), (float)(by + FONT_TINY.ascent + 1), C_FOCUS, 255, T_LEFT, 0);
        txt(cv, &FONT_TINY, l2, (float)(bx + uu(3)), (float)(by + FONT_TINY.line_h + FONT_TINY.ascent + 1), alt_colour(u, near), 255, T_LEFT, 0);
        const float ex = (float)(bx < nx ? bx + w : bx), ey = (float)(by < ny ? by + h : by);
        gfx_line(cv, nx + (ex > nx ? 3.0f : -3.0f) * BS, ny + (ey > ny ? 3.0f : -3.0f) * BS, ex, ey, 1.0f, alt_colour(u, near), al(0.6f));
    }
    if (u->opt.clock && u->net.utc) {
        char z[16];
        hhmm(u->net.utc, 0, z, sizeof z);
        strncat(z, "Z", sizeof z - strlen(z) - 1);
        txt(cv, &FONT_SMALL, z, (float)(L.pic.x + uu(2)), (float)(L.pic.y + uu(14)), C_FOCUS, 255, T_LEFT, T_SHADOW);
    }
    if (hidden) {
        char z[24];
        snprintf(z, sizeof z, "%d HIDDEN", hidden);
        txt(cv, &FONT_TINY, z, (float)(L.pic.x + L.pic.w - uu(2)), (float)(L.pic.y + uu(12)), C_LOW, 255, T_RIGHT, T_SPACED | T_SHADOW);
    }
    // under the scope, the nearest plane's strip, as the radar lists it
    const int sy = (int)(cy + r) + uu(10), sh = uu(40);
    const box_t sbox = { L.pic.x, sy, L.pic.w, sh };
    plate(cv, &sbox, uu(10), 0);
    const float base = (float)sy + (float)sh / 2.0f + 5.3f * BS;
    if (!near) {
        txt(cv, &FONT_SMALL, "NOTHING IN RANGE", (float)L.pic.x + (float)L.pic.w / 2.0f, base, C_DIM, 255, T_CENTRE, 0);
        return;
    }
    char a[16], b[16];
    if (u->opt.type && near->type[0]) snprintf(a, sizeof a, "%s", near->type);
    else fmt_alt(u, near, a, sizeof a, 1);
    if (near->has_spd) fmt_speed(u, near->gs, b, sizeof b); else snprintf(b, sizeof b, "--");
    txt(cv, &FONT_SMALL, near->flight[0] ? near->flight : near->reg, (float)(L.pic.x + uu(10)), base, C_FOCUS, 255, T_LEFT, T_BOLD);
    txt(cv, &FONT_SMALL, a, (float)L.pic.x + (float)L.pic.w * 0.44f, base, alt_colour(u, near), 255, T_LEFT, 0);
    txt(cv, &FONT_SMALL, b, (float)(L.pic.x + L.pic.w - uu(10)), base, C_DIM, 255, T_RIGHT, 0);
}

/* SCREEN's: the desk, small, as the row would make it: its four windows round as the desk has them, the owl at the top
 * and its two keys under it, the clock at the right (bigdesk_layout) */
static void mini_desk(canvas_t *cv, int x, int y, int w, int h, int flip)
{
    for (int r = 0; r < h; r++) fill(cv, x, y + r, w, 1, mixc(C_BG0, C_BG1, (float)r / (float)h), 255);
    const float k = (float)w / (float)BW;
    box_t win[4], chip[2], owl;
    bigdesk_layout(win, chip, &owl);
    for (int j = 0; j < 6; j++) {
        box_t b = j < 4 ? win[j] : chip[j - 4];
        if (flip) {
            b.x = BW - b.x - b.w;
            b.y = BH - b.y - b.h;
        }
        const float bx = (float)x + (float)b.x * k, by = (float)y + (float)b.y * k, bw = (float)b.w * k, bh = (float)b.h * k;
        rbox(cv, bx, by, bw, bh, (float)(j < 4 ? uu(18) : uu(7)) * k + 1.0f, C_BG0, 180, 1.0f, C_PRIM, j < 4 ? 180 : 130);
        if (j < 4) {
            fill(cv, (int)lroundf(bx + (float)uu(14) * k), (int)lroundf(by + (float)uu(16) * k), imx(2, (int)lroundf((float)uu(60) * k)), 1, C_PRIM,
                 al(0.7f));
        }
    }
    const float ox = (float)x + ((float)owl.x + (float)owl.w / 2.0f) * k, oy0 = (float)owl.y + (float)owl.h / 2.0f;
    const float oy = (float)y + (flip ? (float)BH - oy0 : oy0) * k, orr = (float)owl.w / 2.0f * k;
    // the desk's owl, small: its two rings and its face, the ALARM tab's (a disc with two dots read as a yellow ball)
    gfx_disc(cv, ox, oy, orr * 1.47f, C_BG0, 204);    // the desk's r + 16 and r + 10, in its owl's radius
    gfx_ring(cv, ox, oy, orr * 1.29f, 1.0f, C_PRIM, 217);
    gfx_ring(cv, ox, oy, orr * 1.47f, 1.0f, C_LOW, 230);
    owl_face(cv, ox, oy, orr, 0);
    if (flip) fill(cv, x + uu(4), y + h - uu(9), uu(16), uu(6), C_LOW, 255);   // the clock's corner, where it goes
    else fill(cv, x + w - uu(20), y + uu(3), uu(16), uu(6), C_LOW, 255);
    rbox(cv, (float)(x - 1), (float)(y - 1), (float)(w + 2), (float)(h + 2), (float)uu(6), 0, 0, 1.0f, C_QUIET, 230);
}

/* COLOURS' swatch of theme k under the little desk (screen_view), where a finger takes it as the key under the window
 * (bigset_hit): it went there first */
static box_t swatch_box(int k)
{
    const int w = L.pic.w, below = L.pic.y + uu(4) + w * BH / BW + uu(18);   // screen_view's below
    const int gap = uu(6), slots = UI_THEMES > 5 ? UI_THEMES : 5, sw = (w - gap * (slots - 1)) / slots;   // as big as five
    const int x0 = L.pic.x + (slots - UI_THEMES) * (sw + gap) / 2;      // fewer (the 7"'s three): in the middle
    return (box_t){ x0 + k * (sw + gap), below, sw, sw };
}

static void screen_view(ui_t *u, canvas_t *cv, int i)
{
    const int w = L.pic.w, h = w * BH / BW, x = L.pic.x, y = L.pic.y + uu(4);
    mini_desk(cv, x, y, w, h, i == S_FLIP && u->cfg.flip);
    const int below = y + h + uu(18);
    const float mid = (float)x + (float)w / 2.0f;
    char v[32];
    value_text(u, i, v, sizeof v);
    switch (i) {
    case S_BACKLIGHT: {                                // the glass as bright as the light behind it
        const int p = ui_backlight_pct(u->backlight);
        fill(cv, x, y, w, h, RGB(0, 0, 0), al(1.0f - powf((float)p / 100.0f, 0.45f)));
        big_value(cv, v, mid, (float)(below + uu(30)), C_FOCUS);
        txt(cv, &FONT_TINY, "THE LIGHT BEHIND THE GLASS", mid, (float)(below + uu(54)), C_DIM, 255, T_CENTRE, T_SPACED);
        break;
    }
    case S_NIGHT: {                                    // by day as BACKLIGHT says, from dusk dimmer
        if (u->night) fill(cv, x + w / 2, y, w - w / 2, h, RGB(0, 0, 0), al(1.0f - powf((float)ui_backlight_pct(u->night) / 100.0f, 0.45f)));
        fill(cv, x + w / 2, y, 1, h, C_LOW, al(0.9f));
        txt(cv, &FONT_TINY, "DAY", (float)(x + uu(6)), (float)(y + h - uu(6)), C_FOCUS, 255, T_LEFT, T_SPACED | T_SHADOW);
        txt(cv, &FONT_TINY, "NIGHT", (float)(x + w - uu(6)), (float)(y + h - uu(6)), C_FOCUS, 255, T_RIGHT, T_SPACED | T_SHADOW);
        row_icon_at(u, cv, S_NIGHT, (float)(x + uu(22)), (float)(below + uu(14)));
        txt(cv, &FONT_MEDIUM, v, (float)(x + uu(44)), (float)(below + uu(21)), word_col(i, v), 255, T_LEFT, 0);
        txt(cv, &FONT_SMALL, "FROM DUSK TILL DAWN", mid, (float)(below + uu(52)), C_DIM, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, "AT HOME", mid, (float)(below + uu(70)), C_QUIET, 255, T_CENTRE, T_SPACED);
        break;
    }
#if RADAR_BL_GPIO6
    case S_DIMMING: {                                  // the light in steps, or only on and off
        const float y0 = (float)(below + uu(10)), y1 = (float)(below + uu(40)), l = lw(1.6f);
        const uint32_t c = u->bl_pwm ? P_GREEN : C_DIM;
        if (u->bl_pwm) {
            for (int px = x + uu(6); px < x + w - uu(10); px += uu(14)) {
                gfx_line(cv, (float)px, y1, (float)px, y0, l, c, 255);
                gfx_line(cv, (float)px, y0, (float)(px + uu(6)), y0, l, c, 255);
                gfx_line(cv, (float)(px + uu(6)), y0, (float)(px + uu(6)), y1, l, c, 255);
                gfx_line(cv, (float)(px + uu(6)), y1, (float)(px + uu(14)), y1, l, c, 255);
            }
        } else {
            gfx_line(cv, (float)(x + uu(6)), y1, (float)(x + uu(40)), y1, l, c, 255);
            gfx_line(cv, (float)(x + uu(40)), y1, (float)(x + uu(40)), y0, l, c, 255);
            gfx_line(cv, (float)(x + uu(40)), y0, (float)(x + w - uu(6)), y0, l, c, 255);
        }
        txt(cv, &FONT_SMALL, u->bl_pwm ? "GPIO 6: THE LIGHT" : "THE PICTURE DARKER", mid, (float)(below + uu(66)), C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, u->bl_pwm ? "THE BACKLIGHT MOD" : "NO MOD NEEDED", mid, (float)(below + uu(84)), C_QUIET, 255, T_CENTRE, T_SPACED);
        break;
    }
#endif
    case S_DESKMAP:                                    // the light on the desk's own map: a 3D map from the site has its own
        txt(cv, &FONT_MEDIUM, v, mid, (float)(below + uu(22)), C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, u->big.look == BIGL_AUTO ? "AS THE SUN STANDS AT HOME" : "WHATEVER THE HOUR", mid, (float)(below + uu(44)), C_DIM, 255, T_CENTRE, T_SPACED);
        if (bigdesk_pictured(u)) txt(cv, &FONT_TINY, "THE 3D MAP HAS ITS OWN", mid, (float)(below + uu(62)), C_LOW, 255, T_CENTRE, T_SPACED);
        break;
    case S_FLIP:
        txt(cv, &FONT_MEDIUM, v, mid, (float)(below + uu(22)), C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, u->cfg.flip ? "FOR A GLASS HUNG UPSIDE DOWN" : "AS IT CAME", mid, (float)(below + uu(44)), C_DIM, 255, T_CENTRE, T_SPACED);
        break;
    case S_THEME: {                                    // each in its own colours
        const int sw = swatch_box(0).w;
        for (int k = 0; k < UI_THEMES; k++) {
            const theme_t *th = &UI_THEME[k];
            const box_t s = swatch_box(k);
            const int sx = s.x, sy = s.y;
            rbox(cv, (float)sx, (float)sy, (float)sw, (float)sw, (float)uu(7), mixc(th->bg1, th->bg0, 0.5f), 256, 1.0f, mixc(th->prim, th->bg0, 0.5f), 200);
            gfx_ring(cv, (float)sx + (float)sw / 2.0f, (float)sy + (float)sw / 2.0f, (float)sw * 0.3f, 1.0f, th->prim, 255);
            gfx_disc(cv, (float)sx + (float)sw * 0.66f, (float)sy + (float)sw * 0.36f, (float)uu(2.5f), th->low, 255);
            if (k == u->theme) {
                rbox(cv, (float)(sx - 3), (float)(sy - 3), (float)(sw + 6), (float)(sw + 6), (float)uu(9), 0, 0, lw(2.0f), C_FOCUS, 255);
            }
        }
        txt(cv, &FONT_TINY, "THE WHOLE BOARD TAKES IT", mid, (float)(below + sw + uu(20)), C_DIM, 255, T_CENTRE, T_SPACED);
        break;
    }
    case S_FRAMES: {                                   // a window's corner, close
        const float cx = (float)(x + uu(30)), cy = (float)(below + uu(14));
        const float P[4][2] = { { cx, cy + (float)uu(60) }, { cx, cy + (float)uu(20) }, { cx + (float)uu(20), cy }, { cx + (float)uu(150), cy } };
        for (int k = 0; k < 3; k++) {
            if (!u->opt.frames) {
                gfx_line(cv, P[k][0], P[k][1], P[k + 1][0], P[k + 1][1], lw(10.0f), C_LOW, al(0.12f));
                gfx_line(cv, P[k][0], P[k][1], P[k + 1][0], P[k + 1][1], lw(5.0f), C_LOW, al(0.25f));
            }
            gfx_line(cv, P[k][0], P[k][1], P[k + 1][0], P[k + 1][1], lw(2.5f), C_LOW, 255);
        }
        txt(cv, &FONT_SMALL, u->opt.frames ? "A LINE, NO GLOW" : "THE LIT ONES BURN", cx + (float)uu(16), cy + (float)uu(42), C_FOCUS, 255, T_LEFT, 0);
        break;
    }
    default: {                                         // TOUCH: the crosses
        static const float F[4][2] = { { 0.12f, 0.18f }, { 0.88f, 0.18f }, { 0.12f, 0.82f }, { 0.88f, 0.82f } };
        for (int k = 0; k < 4; k++) {
            const float cx = (float)x + F[k][0] * (float)w, cy = (float)y + F[k][1] * (float)h, d = (float)uu(8);
            gfx_line(cv, cx - d, cy, cx + d, cy, lw(1.5f), C_LOW, 255);
            gfx_line(cv, cx, cy - d, cx, cy + d, lw(1.5f), C_LOW, 255);
        }
        if (touch_asked(u)) {                          // the press before START: what comes
            txt(cv, &FONT_SMALL, "READY TO ALIGN?", mid, (float)(below + uu(22)), C_FOCUS, 255, T_CENTRE, 0);
            txt(cv, &FONT_TINY, "START, THEN EACH CROSS", mid, (float)(below + uu(42)), C_DIM, 255, T_CENTRE, T_SPACED);
        } else {
            txt(cv, &FONT_SMALL, "TAP EACH CROSS", mid, (float)(below + uu(22)), C_FOCUS, 255, T_CENTRE, 0);
        }
        break;
    }
    }
}

/* UNITS': home's weather and the nearest plane, in the units picked */
static void unit_value(const ui_t *u, int i, char *b, int sz)
{
    const weather_t *w = u->wx;
    const plane_t *p = nearest(u);
    snprintf(b, (size_t)sz, "--");
    switch (i) {
    case S_DIST:
        if (p) dist_text(u, from_home(u, p, NULL), b, sz);
        break;
    case S_ALT:
        if (p && p->has_alt) fmt_alt(u, p, b, sz, 0);
        break;
    case S_SPEED:
        if (p && p->has_spd) fmt_speed(u, p->gs, b, sz);
        break;
    case S_TEMP:
        if (w) {
            if (wx_unit(u, WXU_TEMP) == TEMP_F) snprintf(b, (size_t)sz, "%.1f \xC2\xB0" "F", (double)((float)w->now_t10 * 0.18f + 32.0f));
            else snprintf(b, (size_t)sz, "%.1f \xC2\xB0" "C", (double)((float)w->now_t10 * 0.1f));
        }
        break;
    case S_PRES:
        if (w && w->now_hpa10) {
            const float hpa = (float)w->now_hpa10 * 0.1f;
            const int pu = wx_unit(u, WXU_PRES);
            if (pu == PRES_MMHG) snprintf(b, (size_t)sz, "%d MMHG", (int)lroundf(hpa * expf(-(float)w->elev / 8434.0f) * 0.750062f));   // at home's height
            else if (pu == PRES_INHG) snprintf(b, (size_t)sz, "%.2f INHG", (double)(hpa * 0.02953f));
            else snprintf(b, (size_t)sz, "%d HPA", (int)lroundf(hpa));
        }
        break;
    case S_WIND:
        if (w) {
            const int wu = wx_unit(u, WXU_WIND);
            const float k = (float)w->wind_kmh;
            if (wu == WIND_MS) snprintf(b, (size_t)sz, "%.1f M/S", (double)(k / 3.6f));
            else if (wu == WIND_MPH) snprintf(b, (size_t)sz, "%d MPH", (int)lroundf(k / 1.609344f));
            else if (wu == WIND_KN) snprintf(b, (size_t)sz, "%d KT", (int)lroundf(k / 1.852f));
            else snprintf(b, (size_t)sz, "%d KM/H", (int)k);
        }
        break;
    default:
        if (w) {
            const float mm = (float)w->hour[0].rain10 * 0.1f;
            if (wx_unit(u, WXU_RAIN) == RAIN_IN) snprintf(b, (size_t)sz, "%.2f IN", (double)(mm / 25.4f));
            else snprintf(b, (size_t)sz, "%.1f MM", (double)mm);
        }
        break;
    }
}

static void units_view(ui_t *u, canvas_t *cv, int i)
{
    const float mid = (float)L.pic.x + (float)L.pic.w / 2.0f;
    if (gfx_touches(cv, L.pic.y + uu(8), L.pic.y + uu(44))) row_icon_at(u, cv, i, mid, (float)(L.pic.y + uu(26)));
    char v[32], what[48];
    if (gfx_touches(cv, L.pic.y + uu(50), L.pic.y + uu(90))) {
        unit_value(u, i, v, sizeof v);
        big_value(cv, v, mid, (float)(L.pic.y + uu(82)), C_FOCUS);
    }
    if (!gfx_touches(cv, L.pic.y + uu(92), L.pic.y + L.pic.h)) return;
    const plane_t *p = nearest(u);
    const char *fl = p ? (p->flight[0] ? p->flight : p->reg) : "";
    if (i == S_DIST) snprintf(what, sizeof what, p ? "TO %s" : "THE NEAREST PLANE", fl);
    else if (i == S_ALT || i == S_SPEED) snprintf(what, sizeof what, p ? "%s FLIES AT" : "THE NEAREST PLANE", fl);
    else if (i == S_RAIN) snprintf(what, sizeof what, "THIS HOUR");
    else snprintf(what, sizeof what, "AT HOME NOW");
    if (i >= S_TEMP && i <= S_RAIN) {
        const uint8_t set[4] = { u->units.temp, u->units.pres, u->units.wind, u->units.rain };
        if (!set[i - S_TEMP]) strncat(what, ", AUTO", sizeof what - strlen(what) - 1);
    }
    txt(cv, &FONT_TINY, what, mid, (float)(L.pic.y + uu(102)), C_DIM, 255, T_CENTRE, T_SPACED);
    int y = L.pic.y + uu(132);
    for (int k = 0, j; (j = brow(BT_UNITS, k)) >= 0 && y <= L.pic.y + L.pic.h - uu(4); k++, y += uu(17)) {   // the seven as they read now
        if (!gfx_touches(cv, y - uu(14), y + uu(5))) continue;
        const int lit_up = j == i;
        unit_value(u, j, v, sizeof v);
        txt(cv, &FONT_TINY, ROWS[j].label, (float)(L.pic.x + uu(4)), (float)y, lit_up ? C_LOW : C_DIM, 255, T_LEFT, T_SPACED);
        txt(cv, &FONT_SMALL, v, (float)(L.pic.x + L.pic.w - uu(4)), (float)y, lit_up ? C_FOCUS : C_PRIM, 255, T_RIGHT, 0);
    }
}

/* ALARM's: the owl at home, lit in the event's colour */
static void alarm_view(ui_t *u, canvas_t *cv, int i)
{
    const float mid = (float)L.pic.x + (float)L.pic.w / 2.0f, oy = (float)(L.pic.y + uu(84)), r = (float)uu(42);
    const float w1 = oy + r + (float)uu(54), w2 = w1 + (float)uu(18);
    char v[32];
    value_text(u, i, v, sizeof v);
    const int on = !strcmp(v, "ON"), alert = i >= S_WX_STORM && i <= S_WX_RADIATION;
    int ev = -1, scr = 1;
    uint32_t ec = C_LOW;
#if UI_EVENTS
    scr = RADAR_TUBE || u->screen_alarm;               // the tube's side lamp lights whatever ON SCREEN says (main.c)
    ev = alert ? LIGHT_WEATHER : led_event(i);
    if (ev >= 0) ec = event_colour(ev);
    if (i == S_LED_NEAR_KM) {                          // the ring ANY NEAR lights inside
        for (int j = LIGHT_NEARS - 1; j >= 0; j--) {
            const float rr = r + (float)uu(16) + (float)(j * uu(11));
            if (j == u->light.near) gfx_ring(cv, mid, oy, rr, lw(2.0f), event_colour(LIGHT_NEAR), 255);
            else dash_ring(cv, mid, oy, rr, (float)uu(2), (float)uu(4), C_QUIET, al(0.5f));
        }
        owl_at(cv, mid, oy, r, 0, 0);
        txt(cv, &FONT_MEDIUM, v, mid, w1, C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, "ROUND HOME", mid, w2, C_DIM, 255, T_CENTRE, T_SPACED);
        return;
    }
    if (i == S_LED_HOLD) {
        static const char *const MORE[LIGHT_HOLDS] = { "A MINUTE AT MOST", "THEN OUT", "THEN OUT BY ITSELF" };
        owl_at(cv, mid, oy, r, event_colour(LIGHT_SOS), event_colour(LIGHT_SOS));
        txt(cv, &FONT_MEDIUM, v, mid, w1, C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, MORE[u->light.hold < LIGHT_HOLDS ? u->light.hold : 0], mid, w2, C_DIM, 255, T_CENTRE, T_SPACED);
        return;
    }
    if (i == S_LED_SCREEN) {
        owl_at(cv, mid, oy, r, scr ? event_colour(LIGHT_RANGE) : 0, scr ? event_colour(LIGHT_RANGE) : 0);
        txt(cv, &FONT_MEDIUM, scr ? "THE OWL LIGHTS" : "THE SCREEN STAYS", mid, w1, C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, "IN THE EVENT'S COLOUR", mid, w2, C_DIM, 255, T_CENTRE, T_SPACED);
        return;
    }
#endif
    if (ev < 0 && !alert) {                            // the LED's own: its light, its test, its pin
        owl_at(cv, mid, oy, r, 0, 0);
        txt(cv, &FONT_MEDIUM, v, mid, w1, C_FOCUS, 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, "THE LED ON THE BACK", mid, w2, C_DIM, 255, T_CENTRE, T_SPACED);
        return;
    }
    static const char *const WORD[7] = { "RED", "GREEN", "BLUE", "CYAN", "WHITE", "AMBER", "YELLOW" };   /* LIGHT_* order */
    const int lit_up = on && scr;
    owl_at(cv, mid, oy, r, lit_up ? ec : 0, lit_up ? ec : 0);
    row_icon_at(u, cv, i, (float)(L.pic.x + uu(16)), (float)(L.pic.y + uu(16)));
    txt(cv, &FONT_MEDIUM, !on ? "OFF" : alert ? "A WEATHER WARNING" : ev >= 0 && ev < 7 ? WORD[ev] : "ON", mid, w1, on ? ec : C_DIM, 255,
        T_CENTRE, 0);
    txt(cv, &FONT_TINY, on && !scr ? "ON SCREEN IS OFF" : RADAR_TUBE ? "ON THE SIDE PANEL" : "ON THE OWL", mid, w2, C_DIM, 255, T_CENTRE,
        T_SPACED);
}

/* DATA's: where the board's data comes from */
static void lines3(canvas_t *cv, float mid, int y0, const char *a, uint32_t ca, const char *b, uint32_t cb, const char *c)
{
    char f[64];
    fit(&FONT_MEDIUM, a, L.pic.w - uu(4), 0, f, sizeof f);
    txt(cv, &FONT_MEDIUM, f, mid, (float)y0, ca, 255, T_CENTRE, 0);
    if (b && b[0]) {
        fit(&FONT_SMALL, b, L.pic.w - uu(4), 0, f, sizeof f);
        txt(cv, &FONT_SMALL, f, mid, (float)(y0 + uu(22)), cb, 255, T_CENTRE, 0);
    }
    if (c && c[0]) txt(cv, &FONT_TINY, c, mid, (float)(y0 + uu(44)), C_DIM, 255, T_CENTRE, T_SPACED);
}

static void two_panels(canvas_t *cv, const char *const name[2], const char *const say[2], const uint32_t sc[2], int lit_k)
{
    const int bh = uu(64);
    for (int k = 0; k < 2; k++) {
        const box_t b = { L.pic.x, L.pic.y + uu(8) + k * (bh + uu(10)), L.pic.w, bh };
        plate(cv, &b, BS_ROW_R, k == lit_k);
        txt(cv, &FONT_MEDIUM, name[k], (float)(b.x + uu(12)), (float)(b.y + uu(26)), k == lit_k ? C_FOCUS : C_PRIM, 255, T_LEFT, T_BOLD);
        txt(cv, &FONT_SMALL, say[k], (float)(b.x + uu(12)), (float)(b.y + uu(48)), sc[k], 255, T_LEFT, 0);
    }
}

static void data_view(ui_t *u, canvas_t *cv, int i)
{
    const float mid = (float)L.pic.x + (float)L.pic.w / 2.0f;
    const int ty = L.pic.y + uu(132);                  // the words' first line clear of the pictures over it: at 116 COUNT
                                                       // ME's NOT COUNTED met the Earth, HOME's name ran into its ring
    char a[96], b[48];                                 // a town of 47, its country of 31
    switch (i) {
    case S_WIFI: {
        const float cy = (float)(L.pic.y + uu(66));
        for (int k = 1; k <= 3; k++) gfx_arc(cv, mid, cy, (float)(uu(13) * k), 315.0f, 405.0f, lw(3.0f), C_PRIM, 255);
        gfx_disc(cv, mid, cy, (float)uu(3.5f), C_PRIM, 255);
        lines3(cv, mid, ty, !u->net.configured ? "NOT SET" : u->net.ssid[0] ? u->net.ssid : "WIFI", C_FOCUS, !u->net.configured ? "" : u->net.wifi ? "CONNECTED" : "NOT CONNECTED",
               u->net.wifi ? P_GREEN : C_LOW, u->net.configured ? "CHANGE: THE KEYBOARD" : "SET UP: THE KEYBOARD");
        break;
    }
    case S_HOME: {                                     // home, the scope's rings round it
        const float cy = (float)(L.pic.y + uu(60)), r = (float)uu(48);
        gfx_disc(cv, mid, cy, r, C_BG0, al(0.9f));
        dash_ring(cv, mid, cy, r / 2.0f, (float)uu(2), (float)uu(4), C_PRIM, al(0.45f));
        gfx_ring(cv, mid, cy, r, lw(1.2f), C_PRIM, al(0.8f));
        home_mark(cv, mid, cy);
        char p[48];
        caps(u->cfg.place[0] ? u->cfg.place : "HOME", p, sizeof p);
        snprintf(a, sizeof a, "%s%s%s", p, u->cfg.country[0] ? ", " : "", u->cfg.country);
        snprintf(b, sizeof b, "%.3f %.3f", (double)u->cfg.lat, (double)u->cfg.lon);
        lines3(cv, mid, ty, a, C_FOCUS, b, C_DIM, "FIND: THE KEYBOARD");
        break;
    }
#if DESK_SQUARE
    case S_SHIPS: {                                    // a container ship under way, side on: its boxes in their colours
        const float cx = mid, wy = (float)(L.pic.y + uu(84));   // the water's line
        const float hull[8] = { cx - uu(72), wy - uu(10), cx + uu(76), wy - uu(13), cx + uu(64), wy, cx - uu(70), wy };   // the deck rising to the raked bow
        gfx_poly(cv, hull, 4, C_PRIM, 255);
        static const uint8_t box_hue[14] = { 0, 2, 1, 3, 2, 0, 1, 1, 3, 0, 2, 1, 0, 3 };   // two high, from the bridge to the bow
        const uint32_t hues[4] = { P_AMBER, P_BLUE, P_GREEN, P_RED };
        for (int s = 0; s < 7; s++) {
            for (int t = 0; t < 2; t++) {
                gfx_fill(cv, (int)cx - uu(30) + s * uu(12), (int)wy - uu(18) - t * uu(8), uu(11), uu(7), hues[box_hue[2 * s + t]], al(0.85f));
            }
        }
        gfx_fill(cv, (int)cx - uu(62), (int)wy - uu(36), uu(22), uu(27), C_PRIM, 255);   // the bridge at the stern, its wings
        gfx_fill(cv, (int)cx - uu(66), (int)wy - uu(39), uu(30), uu(3), C_PRIM, 255);
        for (int w = 0; w < 4; w++) {                  // its windows
            gfx_fill(cv, (int)cx - uu(59) + w * uu(5), (int)wy - uu(33), uu(3), uu(3), C_BG0, 255);
        }
        const float funnel[8] = { cx - uu(56), wy - uu(39), cx - uu(46), wy - uu(39), cx - uu(47), wy - uu(49), cx - uu(55), wy - uu(49) };
        gfx_poly(cv, funnel, 4, C_LOW, 255);
        gfx_line(cv, cx - uu(92), wy + 1.0f, cx + uu(92), wy + 1.0f, lw(1.4f), P_BLUE, al(0.85f));   // the water, quieter under it
        for (int w = 1; w <= 2; w++) {
            const float y = wy + (float)(w * uu(6));
            dash(cv, cx - uu(86) + (float)(w * uu(8)), y, cx + uu(86) - (float)(w * uu(8)), y, (float)uu(6), (float)uu(5), 1.0f, P_BLUE,
                 al(0.6f - 0.2f * (float)w));
        }
        const sea_at_t *s = &u->sea_at;
        if (s->own) {
            char p[48];
            caps(s->place[0] ? s->place : "ITS OWN POINT", p, sizeof p);
            snprintf(a, sizeof a, "%s%s%s", p, s->country[0] ? ", " : "", s->country);
            snprintf(b, sizeof b, "%.3f %.3f", (double)s->lat, (double)s->lon);
        } else {
            snprintf(a, sizeof a, "ROUND HOME");
            snprintf(b, sizeof b, "WITH THE PLANES");
        }
        lines3(cv, mid, ty, a, C_FOCUS, b, C_DIM, s->own ? "OR HOME, WITH THE PLANES" : "OR A PORT: THE KEYBOARD");
        break;
    }
#endif
    case S_SOURCE: {                                   // the two, the one used lit
        static const char *const N[2] = { "FREE", "FR24" };
        const char *say[2] = { "ADSB.LOL, ADSB.FI", u->net.has_key ? "THE KEY IS STORED" : "NO KEY ON THIS BOARD" };
        const uint32_t sc[2] = { C_DIM, u->net.has_key ? P_GREEN : C_LOW };
        two_panels(cv, N, say, sc, u->cfg.source == SRC_FR24);
        txt(cv, &FONT_TINY, "THE KEY COMES FROM THE SITE", mid, (float)(L.pic.y + uu(8) + 2 * uu(64) + uu(10) + uu(26)), C_DIM, 255, T_CENTRE, T_SPACED);
        break;
    }
    case S_SERVER: {
        const char *n[2] = { SERVER_NAME[0], FREE_SERVERS > 1 ? SERVER_NAME[1] : "" };
        const int f = u->cfg.server < FREE_SERVERS ? u->cfg.server : 0;
        const char *say[2] = { f == 0 ? "ASKED FIRST" : "BACKS IT UP", f == 1 ? "ASKED FIRST" : "BACKS IT UP" };
        const uint32_t sc[2] = { f == 0 ? P_GREEN : C_DIM, f == 1 ? P_GREEN : C_DIM };
        two_panels(cv, n, say, sc, f);
        break;
    }
    case S_HELP: {                                     // the Earth, a dot for this board
        const float cy = (float)(L.pic.y + uu(60)), r = (float)uu(40);
        gfx_ring(cv, mid, cy, r, lw(1.5f), C_PRIM, 255);
        gfx_arc(cv, mid + r * 0.9f, cy, r * 0.9f, 220.0f, 320.0f, lw(1.2f), C_PRIM, al(0.6f));
        gfx_arc(cv, mid - r * 0.9f, cy, r * 0.9f, 40.0f, 140.0f, lw(1.2f), C_PRIM, al(0.6f));
        gfx_line(cv, mid - r, cy, mid + r, cy, lw(1.2f), C_PRIM, al(0.6f));
        gfx_disc(cv, mid + r * 0.3f, cy - r * 0.35f, (float)uu(4), u->help == 1 ? P_GREEN : C_LOW, 255);
        lines3(cv, mid, ty, u->help == 1 ? "COUNTED" : "NOT COUNTED", u->help == 1 ? P_GREEN : C_DIM, "A DOT ON THE SITE'S MAP", C_DIM,
               "THE COUNTRY AND THE BOARD");
        break;
    }
    default: {                                         // ABOUT
        owl_at(cv, mid, (float)(L.pic.y + uu(64)), (float)uu(34), 0, 0);
        const int y = L.pic.y + uu(140);
        txt(cv, &FONT_SMALL, "OWLOS FLIGHT RADAR", mid, (float)y, C_FOCUS, 255, T_CENTRE, T_BOLD);
        txt(cv, &FONT_MEDIUM, ui_version ? ui_version : "?", mid, (float)(y + uu(26)), C_PRIM, 255, T_CENTRE, 0);
        if (u->newest[0]) {
            if (ui_update(u)) snprintf(a, sizeof a, "%s ON THE SITE", u->newest);
            else snprintf(a, sizeof a, "THE NEWEST");
            txt(cv, &FONT_TINY, a, mid, (float)(y + uu(46)), ui_update(u) ? C_LOW : P_GREEN, 255, T_CENTRE, T_SPACED);
        }
        break;
    }
    }
}

/* the window's foot: a number's - and +, a row that opens a page its key, a switch each word it says. back: how many, their
 * boxes, their taps and their words. one block on the golden line of the room the picture leaves, 0.618 of it over them:
 * 16 under the picture with the rest empty under them, they hung in the air */
static int under(const ui_t *u, int i, box_t *b, int *hit, char w[][24])
{
    const int x0 = L.pv.x + uu(10), x1 = L.pv.x + L.pv.w - uu(10), h = uu(28), gap = uu(6);
    int n, tall = h;                                   // laid out from 0 down, then moved to their place
    if (ROWS[i].kind == K_NUM) {
        b[0] = (box_t){ x0, 0, uu(44), h };
        b[1] = (box_t){ x1 - uu(44), 0, uu(44), h };
        hit[0] = HIT_SDEC + i;
        hit[1] = HIT_SINC + i;
        n = 2;
        tall = h + uu(24);                             // HELD, THE KEYS RUN under them (under_draw)
    } else if (ROWS[i].kind != K_BTN) {
        return 0;
    } else {
        n = is_act(i) ? 0 : opt_word(u, i, 0, w[0], 24);
        if (n <= 0 || n > SET_OPTS) {                  // one key: its page, or the next word
            value_text(u, i, w[0], 24);
            b[0] = (box_t){ x0, 0, x1 - x0, h };
            hit[0] = HIT_SBTN + i;
            n = 1;
        } else {
            const int column = i == S_THEME && UI_THEMES <= 3;   // the 7"'s three colours one under another, the window wide
            int x = x0, y = 0;
            for (int k = 0; k < n; k++) {
                if (k) opt_word(u, i, k, w[k], 24);
                const int bw = column ? x1 - x0 : tw(&FONT_SMALL, w[k], T_SPACED) + uu(16);
                if (x + bw > x1 && x > x0) {
                    x = x0;
                    y += h + gap;
                }
                b[k] = (box_t){ x, y, bw, h };
                hit[k] = HIT_SET_OPT + k;
                x += bw + gap;
            }
            tall = y + h;
        }
    }
    const int top = L.pic.y + L.pic.h, room = L.pv.y + L.pv.h - top - tall;
    const int y0 = top + (room > 0 ? (int)lroundf((float)room * 0.618f) : 0);
    for (int k = 0; k < n; k++) {
        b[k].y += y0;
    }
    return n;
}

static void under_draw(ui_t *u, canvas_t *cv, int i)
{
    if (!gfx_touches(cv, L.pic.y + L.pic.h, L.pv.y + L.pv.h)) return;   // its words worked out on its own strips alone
    box_t b[SET_OPTS];
    int hit[SET_OPTS];
    char w[SET_OPTS][24];
    const int n = under(u, i, b, hit, w);
    if (ROWS[i].kind == K_NUM) {
        char v[32];
        value_text(u, i, v, sizeof v);
        sign_key(cv, &b[0], 0, pressing(u, hit[0]));
        sign_key(cv, &b[1], 1, pressing(u, hit[1]));
        const float mid = (float)(b[0].x + b[1].x + b[1].w) / 2.0f;
        txt(cv, &FONT_MEDIUM, v, mid, (float)b[0].y + (float)b[0].h / 2.0f + 7.4f * BS, word_col(i, v), 255, T_CENTRE, 0);
        txt(cv, &FONT_TINY, "HELD, THE KEYS RUN", mid, (float)(b[0].y + b[0].h + uu(24)), C_QUIET, 255, T_CENTRE, T_SPACED);
        return;
    }
    if (n == 1 && hit[0] == HIT_SBTN + i) {
        if (is_act(i)) {
            act_key(cv, &b[0], w[0], pressing(u, hit[0]));
        } else {
            bkey(cv, &b[0], w[0], word_col(i, w[0]), pressing(u, hit[0]), &FONT_SMALL);
        }
        return;
    }
    for (int k = 0; k < n; k++) chip_w(cv, &b[k], w[k], opt_on(u, i, k, w[k]), pressing(u, hit[k]));
}

#if RADAR_OVERLAY
int ui_set_live(const ui_t *u)
{
    const int t = bt_tab(u);
    return u->view == VIEW_SETUP && (t == BT_RADAR || t == BT_PLANES) && u->opt.sweep != SWEEP_OFF;
}

int ui_set_owl(const ui_t *u) { return u->view == VIEW_SETUP && bt_tab(u) == BT_ALARM; }
#endif

static void window_draw(ui_t *u, canvas_t *cv, int t, int i)
{
    plate(cv, &L.pv, BS_WIN_R, 0);
    const int x = L.pv.x + uu(12), y = L.pv.y + uu(22);
    if (gfx_touches(cv, y - uu(16), y + uu(6))) {      // its title, as the desk's windows have it: the mark, the name, its word
        gfx_disc(cv, (float)x + (float)uu(4), (float)(y - uu(6)), (float)uu(3.5f), C_PRIM, 255);
        const int nw = txt(cv, &FONT_SMALL, ROWS[i].label, (float)(x + uu(16)), (float)y, C_PRIM, 255, T_LEFT, T_BOLD | T_SPACED);
        if (!is_act(i) && ROWS[i].kind != K_INFO) {
            char v[32];
            value_text(u, i, v, sizeof v);
            const int vx = x + uu(16) + nw + uu(8);
            if (tw(&FONT_SMALL, v, T_SPACED) <= L.pv.x + L.pv.w - uu(14) - vx)
                txt(cv, &FONT_SMALL, v, (float)vx, (float)y, word_col(i, v), 255, T_LEFT, T_SPACED);
        }
    }
    canvas_t pc;
    if (gfx_sub(cv, L.pic.y, L.pic.y + L.pic.h - 1, &pc)) {
        switch (t) {
        case BT_RADAR:
        case BT_PLANES: scope_view(u, &pc); break;
        case BT_SCREEN: screen_view(u, &pc, i); break;
        case BT_UNITS:  units_view(u, &pc, i); break;
        case BT_ALARM:  alarm_view(u, &pc, i); break;
        default:        data_view(u, &pc, i); break;
        }
    }
    under_draw(u, cv, i);
}

static void bigset_draw(ui_t *u, canvas_t *cv)
{
    bs_lay();
    canvas_t g = *cv;
    g.glass = 1;
    if (bigdesk_frost_ground(u, &g)) {                // over the desk's picture, frosted: the plates see-through, as its windows
        s_bs_op = bigdesk_glass_op();                  // a day's darker, as the desk's windows
    } else {
        big_ground(&g);
        s_bs_op = 256u;
    }
    ui_lap(u, cv, 0);                                  // the firmware's "ms a frame": background the ground, disc the tabs,
    const int t = bt_tab(u), i = picked(u);            // compass the rows, planes the window, panel the top line
    rail(u, &g, t);
    ui_lap(u, cv, 1);
    rows_draw(u, &g, t, i);
    ui_lap(u, cv, 2);
    if (i >= 0) window_draw(u, &g, t, i);
    ui_lap(u, cv, 3);
    top_line(u, &g, t);
    ui_lap(u, cv, 4);
}

/* --- taps: the layout's pixels as the touch has them, on the glass's --- */

static int bigset_hit(const ui_t *u, int x, int y)
{
    bs_lay();
    const int gx = (int)GFX_PX((float)x), gy = (int)GFX_PX((float)y), t = bt_tab(u);
    if (big_in(&L.home, gx, gy, uu(4))) return HIT_DESK_HOME;
    if (from_page(u)) {
        const box_t b = back_box();
        if (big_in(&b, gx, gy, uu(4))) return HIT_SET_BACK;
    }
    for (int k = 0; k < BTABS; k++) {
        const box_t b = tab_box(k);
        if (brows(k) && big_in(&b, gx, gy, uu(2))) return HIT_BAR + k;
    }
    if (big_in(&L.list, gx, gy, 0)) {
        for (int k = 0, i; (i = brow(t, k)) >= 0; k++) {
            const box_t b = row_box(u, t, k);
            if (!big_in(&b, gx, gy, uu(2))) continue;
            box_t kb[3];
            row_keys(u, i, &b, kb);
            if (ROWS[i].kind == K_NUM) {
                if (big_in(&kb[0], gx, gy, uu(3))) return HIT_SDEC + i;
                if (big_in(&kb[2], gx, gy, uu(3))) return HIT_SINC + i;
            } else if (ROWS[i].kind == K_BTN && big_in(&kb[0], gx, gy, uu(3))) {
                return HIT_SBTN + i;
            }
            return HIT_ROW + k;
        }
        return HIT_NONE;
    }
    const int i = picked(u);
    if (i < 0) return HIT_NONE;
    box_t b[SET_OPTS];
    int hit[SET_OPTS];
    char w[SET_OPTS][24];
    const int n = under(u, i, b, hit, w);
    for (int k = 0; k < n; k++) if (big_in(&b[k], gx, gy, uu(3))) return hit[k];
    if (i == S_THEME) {                                // the swatches in the picture: the keys under it
        for (int k = 0; k < UI_THEMES; k++) {
            const box_t s = swatch_box(k);
            if (big_in(&s, gx, gy, uu(3))) return HIT_SET_OPT + k;
        }
    }
    return HIT_NONE;
}

/* 1: done here. a row's own keys, and the window's - and + and its page's key, go on to setup_act's switch, the row
 * picked first */
static int bigset_act(ui_t *u, int hit, int longp, ui_cmd_t *cmd)
{
    bs_lay();
    if (hit >= HIT_SDEC && hit < HIT_NET) {
        const int i = hit >= HIT_SBTN ? hit - HIT_SBTN : hit >= HIT_SINC ? hit - HIT_SINC : hit - HIT_SDEC;
        if (!longp && i >= 0 && i < S_ROWS) u->setup_pick = i;
        return 0;
    }
    if (longp) return 1;
#if UI_DESK
    if (hit == HIT_DESK_HOME) {
        desk_home(u);
        return 1;
    }
#endif
    if (hit == HIT_SET_BACK) {                         // the desk sends it on to where SET came from (ui_desk.c, desk.ret)
        u->view = VIEW_MAIN;
        return 1;
    }
    if (hit >= HIT_BAR && hit < HIT_BAR + BTABS) {
        bigset_at(u, hit - HIT_BAR, -1);
        return 1;
    }
    if (hit >= HIT_ROW && hit < HIT_ROW + BT_MAX) {
        pick_row(u, hit - HIT_ROW);
        return 1;
    }
    if (hit >= HIT_SET_OPT && hit < HIT_SET_OPT + SET_OPTS) {
        const int i = picked(u);
        if (i >= 0) set_opt(u, i, hit - HIT_SET_OPT, cmd);
        return 1;
    }
    return 1;
}
#endif

#if RADAR_TUBE
#include "tube_facts.h"
#include <string.h>
/* --- the tube's SET (firmware/main/tube.c): its first page is the look, the tube's own; the pages after it hold the rows of
 * this file that are about what its window shows, laid out for the side (tube_side.h side_set_t). the desk's gear has them
 * too, in its six tabs (BT_ROWS), with the board's own. a press goes through setup_act's switch, as on the old SET --- */
#define TS_PAGES 3                                     /* the most a window has after the look's */
static const int8_t TUBE_ROWS[ONS][TS_PAGES][SIDE_ASKS] = {       /* to the first -1. the planes' third: the side's lamp */
    { { S_DIST, S_ALT, S_SPEED, S_FL_LO, S_FL_HI }, { S_GROUND, S_WATCH, -1 },
      { S_LED_SOS, S_LED_RANGE, S_LED_NEAR_KM, S_LED_NODATA, S_LED_HOLD } },
    { { S_SHIPS, -1 }, { -1 }, { -1 } },
    { { S_RAIN, S_WX_STORM, S_WX_PRESSURE, S_WX_AIR, S_WX_RADIATION }, { -1 }, { -1 } },
    { { -1 }, { -1 }, { -1 } },
    { { -1 }, { -1 }, { -1 } },
};

int tube_set_pages(int on)
{
    int n = 1;
    while (on >= 0 && on < ONS && n <= TS_PAGES && TUBE_ROWS[on][n - 1][0] >= 0) {
        n++;
    }
    return n;
}

static int tube_row(int on, int page, int row)          /* its row of the old SET, -1 none */
{
    if (on < 0 || on >= ONS || page < 1 || page > TS_PAGES || row < 0 || row >= SIDE_ASKS) {
        return -1;
    }
    for (int k = 0; k < row; k++) {
        if (TUBE_ROWS[on][page - 1][k] < 0) {
            return -1;
        }
    }
    return TUBE_ROWS[on][page - 1][row];
}

static void ask_pick(side_ask_t *a, const char *name, const char *w0, const char *w1, const char *w2, int lit)
{
    a->kind = ASK_PICK;
    a->lit = (uint8_t)lit;
    snprintf(a->name, sizeof a->name, "%s", name);
    snprintf(a->word[0], sizeof a->word[0], "%s", w0);
    snprintf(a->word[1], sizeof a->word[1], "%s", w1);
    snprintf(a->word[2], sizeof a->word[2], "%s", w2);
}

static void ascii_caps(const char *from, char *to, int sz)       /* capitals, of what the side's letters have */
{
    int n = 0;
    for (; *from && n < sz - 1; from++) {
        const char c = *from;
        if (c >= ' ' && c < 127) {
            to[n++] = (char)(c >= 'a' && c <= 'z' ? c - 32 : c);
        }
    }
    to[n] = 0;
}

static void height_said(const ui_t *u, int fl, char *b, int sz)  /* FL100, 5000 FT, 1524 M; ANY: no limit */
{
    char h[10];
    if (!fl) {
        snprintf(b, (size_t)sz, "ANY");
        return;
    }
    fmt_height(u, fl * 100, h, sizeof h);
    snprintf(b, (size_t)sz, "%s%s", h, h[0] == 'F' ? "" : u->cfg.alt_unit == ALT_M ? " M" : " FT");
}

static const char *watch_said(const watch_t *w)
{
    return w->near ? "IN RANGE" : w->state == WATCH_AIR ? "FLYING" : w->state == WATCH_GROUND ? "ON GROUND" : w->state == WATCH_GONE ? "NOT HEARD" : "LOOKING";
}

void tube_set_page(const ui_t *u, int on, int page, side_set_t *s)
{
    static const char *const ALERT[4][2] = { { "STORM", "GUSTS, THUNDER" }, { "PRESSURE", "FAST CHANGE" }, { "AIR", "POOR OR WORSE" }, { "RADIATION", "ABOVE NORMAL" } };
    const fr_cfg_t *c = &u->cfg;
    for (int k = 0; k < SIDE_ASKS; k++) {
        const int i = tube_row(on, page, k);
        side_ask_t *a = &s->a[k];
        if (i < 0) {
            break;
        }
        switch (i) {
        case S_DIST:
            ask_pick(a, "DISTANCE", "KM", "NM", "MI", 1 << (c->dist_unit < 3 ? c->dist_unit : 0));
            break;
        case S_ALT:
            ask_pick(a, "ALTITUDE", "FEET", "METRES", "", c->alt_unit == ALT_M ? 2 : 1);
            break;
        case S_SPEED:
            ask_pick(a, "SPEED", "KNOTS", "KM/H", "MPH", 1 << (u->opt.speed_unit < SPEED_UNITS ? u->opt.speed_unit : SPEED_KT));
            break;
        case S_GROUND:
            ask_pick(a, "ON THE GROUND", "SHOWN", "HIDDEN", "", c->ground ? 1 : 2);
            break;
        case S_FL_LO:
        case S_FL_HI: {                                /* a rocker: lit where a step changes it */
            const int fl = i == S_FL_LO ? u->opt.fl_lo : u->opt.fl_hi, high = i == S_FL_HI;
            a->kind = ASK_STEP;
            a->lit = (uint8_t)((fl_step(fl, -1, high) != fl ? 1 : 0) | (fl_step(fl, 1, high) != fl ? 2 : 0));
            snprintf(a->name, sizeof a->name, "%s", high ? "HIGHEST" : "LOWEST");
            height_said(u, fl, a->say, sizeof a->say);
            break;
        }
        case S_RAIN:
            ask_pick(a, "RAIN", "MM", "INCHES", "", wx_unit(u, WXU_RAIN) == RAIN_IN ? 2 : 1);
            snprintf(a->note, sizeof a->note, "%s", u->units.rain ? "" : "BY COUNTRY");
            break;
        case S_WX_STORM:
        case S_WX_PRESSURE:
        case S_WX_AIR:
        case S_WX_RADIATION:
            ask_pick(a, ALERT[i - S_WX_STORM][0], "ON", "OFF", "", u->alerts >> (i - S_WX_STORM) & 1 ? 1 : 2);
            snprintf(a->note, sizeof a->note, "%s", ALERT[i - S_WX_STORM][1]);
            break;
        case S_WATCH: {                                /* and the list under it */
            const int n = u->watch.n < SIDE_NL ? u->watch.n : SIDE_NL;
            a->kind = ASK_KEY;
            snprintf(a->name, sizeof a->name, "WATCH");
            snprintf(a->note, sizeof a->note, "FLIGHTS TO FOLLOW");
            snprintf(a->word[0], sizeof a->word[0], "%s", n ? "CHANGE" : "SET UP");
            if (n) {
                snprintf(a->say, sizeof a->say, "%c FLIGHT%s", '0' + n, n == 1 ? "" : "S");     // n is up to SIDE_NL
            } else {
                snprintf(a->say, sizeof a->say, "NONE YET");
            }
            s->list = 1;
            s->nl = n;
            for (int w = 0; w < n; w++) {
                ascii_caps(u->watch.w[w].id, s->l[w].name, sizeof s->l[w].name);
                snprintf(s->l[w].say, sizeof s->l[w].say, "%s", watch_said(&u->watch.w[w]));
                s->l[w].lit = u->watch.w[w].near != 0;
            }
            snprintf(s->none[0], sizeof s->none[0], "NOTHING WATCHED YET");
            snprintf(s->none[1], sizeof s->none[1], "CALLSIGNS: EZY12AB");
            snprintf(s->none[2], sizeof s->none[2], "REGISTRATIONS: G-EUPT");
            break;
        }
        case S_SHIPS:
            a->kind = ASK_KEY;
            snprintf(a->name, sizeof a->name, "SHIPS AT");
            snprintf(a->word[0], sizeof a->word[0], "CHANGE");
            if (!u->sea_at.own) {
                snprintf(a->say, sizeof a->say, "HOME");
            } else if (u->sea_at.place[0]) {
                ascii_caps(u->sea_at.place, a->say, sizeof a->say);
            } else {
                snprintf(a->say, sizeof a->say, "%.2f %.2f", (double)u->sea_at.lat, (double)u->sea_at.lon);
            }
            break;
        case S_LED_SOS:                                /* what lights the side's lamp (light.h, the LED's settings) */
        case S_LED_NODATA: {
            const int sos = i == S_LED_SOS;
            ask_pick(a, sos ? "SOS" : "NO DATA", "ON", "OFF", "", u->light.on[sos ? LIGHT_SOS : LIGHT_NODATA] ? 1 : 2);
            snprintf(a->note, sizeof a->note, "%s", sos ? "7500 7600 7700" : "");
            break;
        }
        case S_LED_RANGE:                              /* a watched one comes, takes off, lands: each by itself */
            ask_pick(a, "A WATCHED PLANE", "IN VIEW", "TAKEOFF", "LANDING",
                     (u->light.on[LIGHT_RANGE] ? 1 : 0) | (u->light.on[LIGHT_UP] ? 2 : 0) | (u->light.on[LIGHT_DOWN] ? 4 : 0));
            break;
        case S_LED_NEAR_KM: {                          /* a rocker: off, then 1 2 5 10 of the distance unit */
            const int near = u->light.on[LIGHT_NEAR] != 0;
            a->kind = ASK_STEP;
            a->lit = (uint8_t)((near ? 1 : 0) | (!near || u->light.near < LIGHT_NEARS - 1 ? 2 : 0));
            snprintf(a->name, sizeof a->name, "ANY PLANE NEAR");
            if (near) {
                snprintf(a->say, sizeof a->say, "%d %s", light_near_units(&u->light), unit_name(c->dist_unit));
            } else {
                snprintf(a->say, sizeof a->say, "OFF");
            }
            break;
        }
        case S_LED_HOLD:
            ask_pick(a, "LAMP STAYS TILL", "A TAP", "10 S", "IT ENDS", 1 << (u->light.hold < LIGHT_HOLDS ? u->light.hold : 0));
            break;
        default:
            break;
        }
    }
}

void tube_set_press(ui_t *u, int on, int page, int row, int k, ui_cmd_t *cmd)
{
    const int i = tube_row(on, page, row);
    fr_cfg_t *c = &u->cfg;
    switch (i) {
    case S_DIST:                                       /* the scope keeps about its size in the new unit */
        if (k != c->dist_unit && k < 3) {
            const float km = range_km(c);
            c->dist_unit = (uint8_t)k;
            c->range = range_snap(c, km / unit_km(c->dist_unit));
            cmd->refetch = 1;
            cmd->cfg = 1;
        }
        return;
    case S_ALT:
        c->alt_unit = (uint8_t)(k ? ALT_M : ALT_FT);
        cmd->cfg = 1;
        return;
    case S_SPEED:
        if (k >= 0 && k < SPEED_UNITS) {
            u->opt.speed_unit = (uint8_t)k;
            cmd->opt = 1;
        }
        return;
    case S_GROUND:
        if ((k == 0) != (c->ground != 0)) {
            setup_act(u, HIT_SBTN + i, 0, cmd);
        }
        return;
    case S_FL_LO:
    case S_FL_HI:
        setup_act(u, (k ? HIT_SINC : HIT_SDEC) + i, 0, cmd);
        return;
    case S_RAIN:                                       /* this one; pressed again the country's own, as the others */
        u->units.rain = (uint8_t)(u->units.rain == k + 1 ? RAIN_AUTO : k + 1);
        cmd->units = 1;
        return;
    case S_WX_STORM:
    case S_WX_PRESSURE:
    case S_WX_AIR:
    case S_WX_RADIATION:
        if ((u->alerts >> (i - S_WX_STORM) & 1) != (k == 0)) {
            setup_act(u, HIT_SBTN + i, 0, cmd);
        }
        return;
    case S_WATCH:
    case S_SHIPS:                                      /* the keyboard, and from it back to this window */
        setup_act(u, HIT_SBTN + i, 0, cmd);
        u->kb_back = u->view == VIEW_KEYS;
        return;
    case S_LED_SOS:                                    /* the LED's settings: kept as SET's LED rows keep them */
    case S_LED_NODATA:
        u->light.on[i == S_LED_SOS ? LIGHT_SOS : LIGHT_NODATA] = (uint8_t)(k == 0);
        cmd->light = 1;
        return;
    case S_LED_RANGE:
        if (k < 3) {
            u->light.on[k == 0 ? LIGHT_RANGE : k == 1 ? LIGHT_UP : LIGHT_DOWN] ^= 1;
            cmd->light = 1;
        }
        return;
    case S_LED_NEAR_KM:                                /* more: on at the nearest, then farther; less: back, then off */
        if (k && !u->light.on[LIGHT_NEAR]) {
            u->light.on[LIGHT_NEAR] = 1;
            u->light.near = 0;
        } else if (k && u->light.near < LIGHT_NEARS - 1) {
            u->light.near++;
        } else if (!k && u->light.on[LIGHT_NEAR] && u->light.near > 0) {
            u->light.near--;
        } else if (!k) {
            u->light.on[LIGHT_NEAR] = 0;
        }
        cmd->light = 1;
        return;
    case S_LED_HOLD:
        if (k < LIGHT_HOLDS) {
            u->light.hold = (uint8_t)k;
            cmd->light = 1;
        }
        return;
    default:
        return;
    }
}
#endif
