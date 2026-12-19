/* the other pages: the list of flights, setup, the touch alignment */
#include "ui_int.h"
#include <stdlib.h>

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
            snprintf(buf, sizeof buf, p->has_spd ? "%d KT" : "--", (int)lroundf(p->gs));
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

enum { S_RANGE, S_GROUND, S_WATCH, S_DIST, S_ALT, S_TEMP, S_PRES, S_WIND, S_RAIN,   /* the weather's units in WXU_* order */
       S_UP, S_FLIP, S_BACKLIGHT, S_NIGHT,
#if RADAR_BL_GPIO6
       S_DIMMING,                                     /* the Waveshare 7's backlight mod (config.h) */
#endif
       S_LABELS, S_THEME, S_LOOK, S_TURN_WX, S_TURN_LOOK, S_MAP, S_NAMES, S_CARDS, S_FRAMES,
       S_FL_LO, S_FL_HI, S_TYPE, S_BLOCK, S_AUTOPILOT, S_VECTORS, S_SWEEP, S_BEAM, S_CLOCK, S_LOST, S_CONFLICT,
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
    { "RANGE",       "or drag inside the scope",     K_NUM, T_VIEW },
    { "ON GROUND",   "planes parked or taxiing",     K_BTN, T_DATA },
    { "WATCH",       "",                             UI_WIFI_PAGE ? K_BTN : K_INFO, T_DATA },   /* planes to follow */
    { "DISTANCE",    "km, nautical miles or miles",  K_BTN, T_UNITS },
    { "ALTITUDE",    "feet or metres",               K_BTN, T_UNITS },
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
    { "DIMMING",     "needs the GPIO 6 backlight mod", K_BTN, T_VIEW },   /* issue #15: on/off till set */
#endif
    { "LABELS",      "names beside the planes",      K_BTN, T_VIEW },
    { "COLOURS",     "five colour themes",           K_BTN, T_VIEW },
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

static void value_text(const ui_t *u, int i, char *b, int sz)
{
    const fr_cfg_t *c = &u->cfg;
    b[0] = 0;
    switch (i) {
    case S_RANGE:  fmt_dist(u, range_km(c), b, sz); break;
    case S_GROUND: snprintf(b, (size_t)sz, c->ground ? "SHOW" : "HIDE"); break;
    case S_DIST:   snprintf(b, (size_t)sz, "%s", unit_name(c->dist_unit)); break;
    case S_ALT:    snprintf(b, (size_t)sz, c->alt_unit ? "M" : "FT"); break;
    case S_TEMP: case S_PRES: case S_WIND: case S_RAIN: wx_unit_text(u, WXU_TEMP + (i - S_TEMP), b, sz); break;
    case S_UP:     if (c->up) snprintf(b, (size_t)sz, "%03d\xC2\xB0", c->up); else snprintf(b, (size_t)sz, "NORTH"); break;
    case S_FLIP:   snprintf(b, (size_t)sz, c->flip ? "FLIPPED" : "NORMAL"); break;
    case S_BACKLIGHT: snprintf(b, (size_t)sz, "%d%%", ui_backlight_pct(u->backlight)); break;
    case S_NIGHT:
        if (u->night) snprintf(b, (size_t)sz, "%d%%", ui_backlight_pct(u->night));
        else snprintf(b, (size_t)sz, "OFF");
        break;
#if RADAR_BL_GPIO6
    case S_DIMMING: snprintf(b, (size_t)sz, u->bl_pwm ? "GPIO 6" : "OFF"); break;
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
    case S_BEAM:      snprintf(b, (size_t)sz, u->opt.beam_step ? "ON" : "OFF"); break;
    case S_CLOCK:     snprintf(b, (size_t)sz, u->opt.clock ? "ON" : "OFF"); break;
    case S_LOST:      snprintf(b, (size_t)sz, u->opt.lost ? "ON" : "OFF"); break;
    case S_CONFLICT:  snprintf(b, (size_t)sz, u->opt.conflict ? "ON" : "OFF"); break;
    case S_SOURCE: snprintf(b, (size_t)sz, c->source == SRC_FR24 ? "FR24" : "FREE"); break;
    case S_SERVER: snprintf(b, (size_t)sz, "%s", SERVER_NAME[c->server < FREE_SERVERS ? c->server : 0]); break;
    case S_TOUCH:  snprintf(b, (size_t)sz, "ALIGN"); break;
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
        gfx_arc(cv, cx, cy, 7.5f, 150.0f, 390.0f, IC_W, P_VIOLET, 255);
        gfx_arc(cv, cx + 3.4f, cy, 6.0f, 158.0f, 382.0f, IC_W, P_VIOLET, 210);
        gfx_disc(cv, cx + 6.5f, cy - 5.5f, 1.1f, P_AMBER, 255);
        return 1;
#if RADAR_BL_GPIO6
    case S_DIMMING:                                    // a sun half out
        ic_sun(cv, cx, cy, P_AMBER, 4);
        ic(cv, cx - 8.0f, cy + 8.0f, cx + 8.0f, cy - 8.0f, c);
        return 1;
#endif
    case S_LABELS:                                     // a plane, its line, its card
        gfx_disc(cv, cx - 6.0f, cy + 5.5f, 2.0f, P_GREEN, 255);
        ic(cv, cx - 4.5f, cy + 4.0f, cx - 1.5f, cy + 1.0f, c);
        ic_box(cv, cx - 1.5f, cy - 7.0f, cx + 8.0f, cy + 1.0f, c);
        ic(cv, cx + 1.0f, cy - 3.0f, cx + 5.5f, cy - 3.0f, hi);
        return 1;
    case S_THEME:                                      // a wheel of the five themes' own colours
        for (int k = 0; k < UI_THEMES; k++) {
            const float a0 = (float)k * 72.0f + 4.0f;
            gfx_arc(cv, cx, cy, 6.0f, a0, a0 + 64.0f, 3.2f, UI_THEME[k].prim, 255);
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
    u->setup_tab = RADAR_BIG && u->cfg.look == LOOK_WEATHER ? T_UNITS : T_RADAR;   // the big face's weather: its units
    u->setup_scroll = 0;
}

/* SET YOUR HOME on the desk (ui_desk.c): the home's keyboard at once. FIND or CANCEL land on DATA with the HOME row in
 * the middle of the list, to see what was found; its BACK goes on to the desk (u->desk.ret) */
void setup_open_home(ui_t *u)
{
    u->view = VIEW_SETUP;
    u->setup_tab = T_DATA;
    int k = 0;
    for (int i = 0; i < S_HOME; i++) k += ROWS[i].tab == T_DATA;
    const int view = BAR_Y - 3 - LIST_Y0, maxs = setup_rows(u) * ROW_H - view, want = k * ROW_H - (view - ROW_H) / 2;
    u->setup_scroll = maxs <= 0 || want < 0 ? 0 : want > maxs ? maxs : want;
    home_open(u);
}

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
        c->range = range_step(c->range, dir);
        cmd->refetch = 1;
        break;
    case S_GROUND:                                     // the fetch task takes them out of the sky
        c->ground ^= 1;
        cmd->refetch = 1;
        break;
    case S_DIST: {                                     // the scope keeps about its size in the new unit
        float km = range_km(c);
        c->dist_unit = (uint8_t)((c->dist_unit + 1) % 3);
        c->range = range_snap(km / unit_km(c->dist_unit));
        cmd->refetch = 1;
        break;
    }
    case S_ALT:    c->alt_unit ^= 1; break;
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
        toast(u, u->bl_pwm ? "DIMMING ON GPIO 6" : "DIMMING OFF");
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
    case S_TOUCH:  ui_start_calibration(u); return;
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
