/*
 * twin - the flight radar in a web page: core/ as it is, the same files as the firmware and the PC
 * preview, built for WebAssembly (BUILD.BAT). the page's canvas is the screen, its pointer the
 * finger, and it fetches the map's tiles itself: this file only hands things across.
 * the 5" layout, 800x480. a demo sky till a board is connected, then the board's planes: it sends
 * them over the serial port in the free networks' own words, this reads them with sky_read.
 * the WEATHER look's forecast the page asks Open-Meteo for, with the questions the board asks, and this
 * reads the answers with the board's own reader (wx_parse.c)
 * the 4.2" e-paper (display 5) too: its own screen in its 4 greys, as the PC preview prints it. it has
 * keys and no touch, so the pointer is not its finger here either
 * the desk boards' desk too (UI_DESK): it opens on the radar, as before, and a board that has the desk says which
 * app it is on (OWLOS APP), its servers' lines (OWLOS NET) and its ships (OWLOS SEA): the twin goes there and draws
 * them. a tap here that opens another app, the page tells the board
 * the 7" (RADAR_TUBE) has its tube: its RADAR, its SHIPS and the apps' pages are drawn by firmware/main/tube.c itself,
 * on the board web/tube_web.c makes of the page, and the page fetches its map's tiles
 * the site's panel of controls round the picture (site/cockpit/) turns and asks it too: at the end of this file
 */
#include <emscripten.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "ui_int.h"
#include "demo.h"
#include "map.h"
#include "wx_parse.h"
#include "astro.h"
#include "sun.h"
#if RADAR_EPAPER
#include "paper.h"
#endif
#if RADAR_TUBE
#include "tube.h"
#include "tube_web.h"
#endif

#define STRIP 48
#define ANSWER_MS 5000u                                /* an answer every 5 s, like the board asks */

static ui_t       s_ui;
static sky_t      s_sky;
static demo_t     s_demo;
static char       s_json[32768];
static uint32_t   s_answered;
static int        s_board;                             /* a board is connected: the planes are its */
static sky_reader_t s_rd;
static int        s_planes;                            /* in the answer coming in */
static int        s_changed;                           /* what a finger here changed: TWIN_* */
static uint32_t   s_sel_told;                          /* the picked plane the board knows of */
static uint8_t    s_picked_told;                       /* and the picks by a hand here it was told of (ui_t.picked) */

enum { TWIN_CFG = 1, TWIN_SEL = 2, TWIN_PAGE = 4, TWIN_APP = 8, TWIN_SIDE = 16, TWIN_AIR = 32, TWIN_SHIP = 64 };
#if RADAR_BIG
enum { DESK_BARE = 1, DESK_LIGHT = 2 };
static int        s_desk_here;                         /* which of the big desk's own were changed here since the board said them */
#endif
#if RADAR_TUBE
static tube_own_t s_own_told;                          /* the windows' own as the board said them, or was told of them */
static int        s_own_here;                          /* one of them but the pages was changed here since the board said them */
#endif
#if DESK_SQUARE
static air_t      s_air;                               /* what the board hears for its WIFI SCAN (OWLOS AIR) */
static int        s_air_said;                          /* it said it */
static air_at_t   s_air_told;                          /* where the board has that window's picture */
#endif
#if UI_DESK
static int        s_app_told;                          /* the app the board said, or was told of: ui_app_now's */
#endif
#if DESK_SQUARE
static sea_t      s_seas[2];                           /* the ships, two tables as the board keeps them: one slides to the other */
static int        s_sea_cur = -1;                      /* the one shown, -1 none */
static sea_reader_t s_srd;
static int        s_ships;                             /* in the answer coming in */
static uint8_t    s_sea_demo;
static uint32_t   s_ship;                              /* the ship picked, a hand's here or the board's: its line may not be here yet */
static uint32_t   s_ship_shown;                        /* the one picked as the last picture left it */
#endif
static uint32_t   s_utc;                               /* the page's UTC seconds, the last frame's */
static uint8_t    s_page_told;                         /* the WEATHER look's page the board was told */
static weather_t  s_wx;                                /* the forecast for the WEATHER look, s_ui.wx once read */
static uint32_t   s_strip[GFX_PW * STRIP];
static uint32_t   s_rgba[GFX_PW * GFX_PH];             /* bytes R G B A, what a canvas wants */
#if RADAR_EPAPER
static uint8_t    s_paper[PAPER_STRIDE * GFX_H];       /* the e-paper's 4 greys, 2 bits a pixel, as epd.c gets them */
static uint8_t    s_glass[PAPER_STRIDE * GFX_H];       /* and what stands on the glass (twin_print) */
static uint8_t    s_keys[4];                           /* keys pressed, their third of the strip to be printed black first */
static int        s_keys_n, s_keys_shown;
static uint32_t   s_seen_at, s_whole_at;               /* when it was last looked at, and printed whole. 0 never */
enum { PRINT_NONE, PRINT_TOP, PRINT_WHOLE };
#define PAPER_LOOK_MS  5000u                           /* epd.c disp_frame_ms */
#define PAPER_WHOLE_MS (10u * 60000u)                  /* FULL_EVERY_US, FULL_GAP_US and GREY_DEBT_MAX of it */
#define PAPER_GAP_MS   (3u * 60000u)
#define PAPER_DEBT     8000
#endif

static map_t      s_map;
static map_plan_t s_plan;
static int        s_making;                            /* the page is fetching this plan's tiles */
#if RADAR_TUBE
#define TUBE_TILES 24                                  /* the most the page fetches for the tube at a time */
#define TUBE_LOOK_MS 5000u                             /* the board's fetch task looks for missing tiles about as often */
static tile_id_t  s_tube_ask[TUBE_TILES];              /* the tiles being fetched: the tube's map's (tube.c tube_tiles) */
static int        s_tube_n;
static int        s_tube_came;                         /* some came: the tube is to take them */
static uint32_t   s_tube_looked;                       /* when tube_tiles last looked, the page's ms */
#endif

static void answer(uint32_t now)
{
    int n = demo_json(&s_demo, s_ui.cfg.lat, s_ui.cfg.lon, range_km(&s_ui.cfg), now, s_json, sizeof s_json);
    sky_read_begin(&s_rd, &s_sky, 0, now);
    sky_read(&s_rd, s_json, n);
    sky_read_end(&s_rd, &s_sky);
    sky_forget(&s_sky, now);
    s_answered = now;
}

static void say_where(const char *server)
{
    snprintf(s_ui.net.server, sizeof s_ui.net.server, "%s", server);
}

EMSCRIPTEN_KEEPALIVE int twin_width(void) { return GFX_PW; }
EMSCRIPTEN_KEEPALIVE int twin_height(void) { return GFX_PH; }

EMSCRIPTEN_KEEPALIVE int twin_init(uint32_t now)
{
    if (!ui_init(&s_ui, now)) {
        return 0;
    }
    fr_cfg_t c = s_ui.cfg;
    snprintf(c.place, sizeof c.place, "DEMO SKY");
    ui_set_cfg(&s_ui, &c);
    ui_version = FLIGHT_VERSION;
#if RADAR_TUBE
    static _Alignas(64) uint32_t a[GFX_PW * 16], b[GFX_PW * 4];     /* the room main.c lends it: its TOP_ROWS, the 7"'s DISP_STRIP */
    tube_begin(a, sizeof a, b, sizeof b);
    s_ui.map = tube_map();                             /* the board's one map, the tube's */
#else
    s_ui.map = &s_map;
#endif
    s_ui.net.configured = s_ui.net.wifi = 1;           // the status line says what the planes are: DEMO
#if UI_DESK
    s_ui.desk.demo_home = 1;                           // no board: New York is the demo's, not someone's home to set
#endif
    snprintf(s_ui.net.ssid, sizeof s_ui.net.ssid, "PAGE");
    snprintf(s_ui.net.server, sizeof s_ui.net.server, "DEMO");
    sky_init(&s_sky, c.lat, c.lon);
    demo_init(&s_demo, range_km(&c), 82);
    answer(now);
#if UI_DESK
    s_ui.view = VIEW_MAIN;                             // the radar first: a board with the desk says where it is
    s_app_told = ui_app_now(&s_ui);
#endif
#if RADAR_TUBE
    tube_own(&s_ui, &s_own_told);                      // as it starts: no hand changed anything yet
#endif
    return 1;
}

#if DESK_SQUARE
// a table read: it takes over from the one shown, each ship sliding from where it was drawn (as main.c's sea_service)
static int sea_took(sea_t *s, uint32_t now, int demo)
{
    const int n = sea_read_end(&s_srd);
    if (n < 0) {
        return n;
    }
    s->demo = (uint8_t)demo;
    sea_glide(s, !demo && s_sea_cur >= 0 ? &s_seas[s_sea_cur] : NULL, now);
    s_sea_cur = s == &s_seas[0] ? 0 : 1;
    s_ui.sea = s;
    return n;
}

// no board: SHIPS made up round home, as a board without WiFi makes them (sea_demo_json)
static void sea_demo(uint32_t now)
{
    static char buf[SEA_DEMO_BYTES];
    static uint32_t at;
    if (s_board || !s_ui.sea_on || (at && now - at < SEA_DEMO_MS)) {
        return;
    }
    at = now | 1u;
    const int n = sea_demo_json(buf, sizeof buf, s_ui.cfg.lat, s_ui.cfg.lon, range_km(&s_ui.cfg), now);
    sea_t *s = &s_seas[s_sea_cur == 0 ? 1 : 0];
    sea_read_begin(&s_srd, s, s_ui.cfg.lat, s_ui.cfg.lon, now, 0);
    sea_read(&s_srd, buf, n);
    sea_took(s, now, 1);
}
#endif

#if DESK_SQUARE
static void ship_go(uint32_t mmsi)                     // this one from now on, 0 none
{
#if RADAR_TUBE
    tube_ship_pick(&s_ui, mmsi);
#else
    s_ui.sea_sel = mmsi;
#endif
}

// picked or let go since the last picture, by anything but the picture itself: that lets go of one it has no ship for
static void ship_since(void)
{
    if (s_ui.sea_sel != s_ship_shown) {
        s_ship = s_ship_shown = s_ui.sea_sel;
    }
}

static void ship_hand(uint32_t was)                    // after a finger or a key here: the board is to be told
{
    if (s_ui.sea_sel != was) {
        ship_since();
        s_changed |= TWIN_SHIP;
    }
}

// before a picture: the board's ship, once its line is here (it says its pick before its ships, and only the nearest of them)
static void ship_here(void)
{
    ship_since();
    if (s_board && s_ship && !s_ui.sea_sel && SEA_ON(&s_ui)) {
        s_ui.sea_sel = s_ship;
        ship_go(sea_picked(&s_ui) ? s_ship : 0);
    }
}
#endif

/* what changed here that the board is to be told: the plane picked, the app open */
static void told(void)
{
    if (s_ui.sel != s_sel_told || (s_ui.sel && s_ui.picked != s_picked_told)) {   // the same plane picked again by a hand:
        s_sel_told = s_ui.sel;                         // told too, the board follows a person's pick, not its watch list's
        s_changed |= TWIN_SEL;
    }
    s_picked_told = s_ui.picked;
#if UI_DESK
    const int app = ui_app_now(&s_ui);
    if (app < UI_APPS && app != s_app_told) {          // a tap here opened the desk or another app: the board too
        s_app_told = app;
        s_changed |= TWIN_APP;
    }
#endif
#if RADAR_TUBE
    tube_own_t own;
    tube_own(&s_ui, &own);
    const int differ = tube_own_differ(&own, &s_own_told);     // PAGE pressed here, or a row of a window's SET: the board too
    s_changed |= (differ & TUBE_PAGES ? TWIN_SIDE : 0) | (differ & TUBE_REST ? TWIN_CFG : 0);
    s_own_here |= differ & TUBE_REST;
    s_own_told = own;
#endif
#if DESK_SQUARE
    const air_at_t at = air_at(&s_ui);
    if (s_ui.air && memcmp(&at, &s_air_told, sizeof at)) {     // WIFI SCAN's page turned here, or a network picked
        s_air_told = at;
        s_changed |= TWIN_AIR;
    }
#endif
}

#if RADAR_TUBE
static void panel_rgba(const uint16_t *p)              // the panel's RGB565, in the bytes a canvas wants
{
    if (!p) {
        return;
    }
    static uint32_t red[32], green[64], blue[32];      // looked up: worked out a pixel it was a third of the picture's time
    if (!red[0]) {
        for (uint32_t i = 0; i < 32; i++) {
            red[i] = 0xFF000000u | i * 255u / 31u;
            blue[i] = (i * 255u / 31u) << 16;
        }
        for (uint32_t i = 0; i < 64; i++) {
            green[i] = (i * 255u / 63u) << 8;
        }
    }
    for (int i = 0; i < GFX_PW * GFX_PH; i++) {
        const uint32_t c = p[i];
        s_rgba[i] = red[c >> 11] | green[c >> 5 & 63u] | blue[c & 31u];
    }
}
#endif

/* a frame. down, x, y: the pointer on the canvas, in the glass's pixels: a sample every frame, with
 * a finger or without, as on the board. the answer is the bytes of the picture */
EMSCRIPTEN_KEEPALIVE uint8_t *twin_frame(uint32_t now, uint32_t utc, int down, int x, int y)
{
    if (!s_board && now - s_answered >= ANSWER_MS) {
        answer(now);
    }
    s_ui.net.utc = utc;
    s_utc = utc;
#if DESK_SQUARE
    sea_demo(now);
    s_ui.air = s_air_said && s_ui.view == VIEW_AIR ? &s_air : NULL;
    if (s_ui.air) {
        air_tick(&s_air, now);
    }
#endif
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    s_sky.keep = s_ui.sel;                             // the picked plane stays on the list, however far: the board's too
    s_ui.snap = s_sky;
#if DESK_SQUARE
    const uint32_t ship = s_ui.sea_sel;
#endif
    int tube_took = 0;                                 // the 7"'s tube has the finger first, as on the board (main.c)
#if RADAR_TUBE
    tube_took = tube_touch(&s_ui, &cmd, down, x, y, now);
#endif
    if (!RADAR_EPAPER && !tube_took) {                 // the e-paper has keys, not a touch: a finger does nothing there
        ui_touch(&s_ui, down, x * GFX_W / GFX_PW, y * GFX_H / GFX_PH, 0, 0, now, &cmd);
    }
    if (cmd.cfg || cmd.opt || cmd.bare || cmd.names || cmd.desk_bare || cmd.desk_light) {
        s_changed |= TWIN_CFG;
    }
#if RADAR_BIG
    s_desk_here |= (cmd.desk_bare ? DESK_BARE : 0) | (cmd.desk_light ? DESK_LIGHT : 0);
#endif
#if DESK_SQUARE
    ship_hand(ship);
    ship_here();
#endif
    if (s_ui.wx_page != s_page_told) {                 // a tap on the dial or the graph turned the page: the board too
        s_page_told = s_ui.wx_page;
        s_changed |= TWIN_PAGE;
    }
    s_ui.net.fetched = s_answered;
#if RADAR_TUBE
    if (tube_on() && tube_web_ahead()) {               // the tube's last picture is still to come on the board's glass
        told();
        return (uint8_t *)s_rgba;
    }
    if (tube_frame(&s_ui, now, 0) > 0) {               // the tube drew it, all of the glass (main.c: no layers then)
        s_ship_shown = s_ui.sea_sel;
        told();
        panel_rgba(tube_web_picture());
        return (uint8_t *)s_rgba;
    }
#endif
    ui_frame(&s_ui, now);
#if DESK_SQUARE
    s_ship_shown = s_ui.sea_sel;
#endif
    told();
    for (int y0 = 0; y0 < GFX_PH; y0 += STRIP) {
        canvas_t cv = { s_strip, y0, y0 + STRIP <= GFX_PH ? STRIP : GFX_PH - y0, 0 };
        ui_strip(&s_ui, &cv);
        uint32_t *to = s_rgba + y0 * GFX_PW;
#if RADAR_EPAPER
        paper_pack(&cv, s_paper);                      // the strip in its inks, as the panel gets it (paper_inks)
        for (int r = 0; r < cv.h; r++) {
            const uint8_t *row = s_paper + (y0 + r) * PAPER_STRIDE;
            for (int px = 0; px < GFX_PW; px++) {
                const uint32_t g = PAPER_LEVEL[row[px >> 2] >> (6 - 2 * (px & 3)) & 3];   // the glass's own grey
                to[r * GFX_PW + px] = 0xFF000000u | g << 16 | g << 8 | g;
            }
        }
        continue;
#endif
        for (int i = 0; i < GFX_PW * cv.h; i++) {
            const uint32_t p = s_strip[i];             // 0x00RRGGBB, and in the bytes of a word it is the other way
            to[i] = 0xFF000000u | (p & 0x00FF00u) | (p >> 16 & 0xFFu) | (p & 0xFFu) << 16;
        }
    }
    return (uint8_t *)s_rgba;
}

/* --- a board: what it says of itself (OWLOS GET) and its planes (OWLOS SKY ON, sky_out in main.c) --- */

EMSCRIPTEN_KEEPALIVE void twin_board(int on)
{
    const int came = on != s_board;                    // a board come or gone, not one saying its settings again (CFG)
    s_board = on;
#if UI_DESK
    s_ui.desk.demo_home = !on;                         // a board's own New York is its SET YOUR HOME, as on its glass
#endif
    if (came) {
        /* its planes from its next SKY, or the made-up ones, round home: a plane it followed is let go. not on every CFG:
         * the sky emptied there let the picked plane go here, and the board with it (OWLOS PICK 0) */
        s_ui.fol_on = 0;
        s_sky.n = 0;
        sky_home(&s_sky, s_ui.cfg.lat, s_ui.cfg.lon);
#if DESK_SQUARE
        s_air_said = 0;
        s_ui.sea = NULL;                               // its ships, or the made-up ones
        s_sea_cur = -1;
        s_ui.sea_sel = s_ship = s_ship_shown = 0;
#endif
    }
#if UI_DESK
    memset(s_ui.net.src, 0, sizeof s_ui.net.src);      // the desk's lines are the board's, or none
#endif
    if (!on) {                                         // the demo again, and it says so
        fr_cfg_t c = s_ui.cfg;
        snprintf(c.place, sizeof c.place, "DEMO SKY");
        ui_set_cfg(&s_ui, &c);
        say_where("DEMO");
    }
}

// how the board shows it. a new home starts a new sky, and a new map follows by itself. a finger on
// the page wins: what it is doing goes to the board when it lifts
EMSCRIPTEN_KEEPALIVE void twin_cfg(double lat, double lon, const char *place, const char *country, double range,
                                   int up, int theme, int look, int map, int ground, int dist_unit, int alt_unit, int labels)
{
    if (s_ui.t_down) {
        return;
    }
    fr_cfg_t c = s_ui.cfg;
    const int moved = c.lat != (float)lat || c.lon != (float)lon;
    c.lat = (float)lat;
    c.lon = (float)lon;
    snprintf(c.place, sizeof c.place, "%s", place);
    snprintf(c.country, sizeof c.country, "%s", country);
    c.range = (float)range;
    c.up = (int16_t)up;
    c.theme = (uint8_t)theme;
    c.look = (uint8_t)look;
    c.map = (uint8_t)map;
    c.ground = (uint8_t)ground;
    c.dist_unit = (uint8_t)dist_unit;
    c.alt_unit = (uint8_t)alt_unit;
    c.labels = (uint8_t)labels;
    ui_set_cfg(&s_ui, &c);
#if UI_DESK
    s_app_told = ui_app_now(&s_ui);                    // another look from the board: not told back to it
#endif
    if (moved) {
        s_ui.fol_on = 0;                               // another home: a plane followed is let go there too
        sky_init(&s_sky, c.lat, c.lon);
    }
}

/* OWLOS MID: the board's middle, round a plane it follows (ui_follow), or home again (on 0). the board works it out,
 * the twin goes there: its planes placed round it, its map made there */
EMSCRIPTEN_KEEPALIVE void twin_follow(int on, double lat, double lon)
{
    if (on ? s_ui.fol_on && s_ui.fol_lat == (float)lat && s_ui.fol_lon == (float)lon : !s_ui.fol_on) {
        return;                                        // said again, to a page come back: as it is (its planes' slides kept)
    }
    s_ui.fol_on = (uint8_t)(on != 0);
    s_ui.fol_lat = on ? (float)lat : s_ui.cfg.lat;
    s_ui.fol_lon = on ? (float)lon : s_ui.cfg.lon;
    sky_home(&s_sky, s_ui.fol_lat, s_ui.fol_lon);
}

/* --- the desk: the app the board is on, its servers' lines, its ships --- */

// OWLOS APP DESK, RADAR, SKY ...: the board is there now. an app this twin has not: nothing
EMSCRIPTEN_KEEPALIVE void twin_app(const char *word)
{
#if UI_DESK
    const int app = ui_app_of(word, (int)strlen(word));
    if (app >= UI_APPS) {
        return;
    }
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    ui_app_go(&s_ui, &cmd, app);
    s_app_told = ui_app_now(&s_ui);
#else
    (void)word;
#endif
}

// the app a tap here opened (TWIN_APP), the word the board takes
EMSCRIPTEN_KEEPALIVE const char *twin_app_word(void)
{
#if UI_DESK
    return ui_app_word(s_app_told);
#else
    return "";
#endif
}

#if DESK_SQUARE
// a line's next numbers, and the line past them. how many there were
static int numbers(const char **line, long *v, int most)
{
    int n = 0;
    for (; n < most; n++) {
        char *e;
        v[n] = strtol(*line, &e, 10);
        if (e == *line) {
            break;
        }
        *line = e;
    }
    return n;
}
#endif

#if RADAR_TUBE
static void own_go(const tube_own_t *own, uint32_t now)
{
    tube_own_go(&s_ui, own, now);
    tube_own(&s_ui, &s_own_told);
}
#endif

/* the 7"'s windows' own (tube.h tube_own_t), from the CFG line: their SETs, where the side is away, the way SKY faces, MAP's */
EMSCRIPTEN_KEEPALIVE void twin_tube(uint32_t now, int look, int labels, int lines, int rings, int beam, int behind, int away, int sky_show,
                                    int dome_up, int map_ships, int map_light)
{
#if RADAR_TUBE
    tube_own_t own;
    tube_own(&s_ui, &own);
    own.set.look = (uint8_t)look;
    own.set.labels = (uint8_t)labels;
    own.set.lines = (uint8_t)lines;
    own.set.rings = (uint8_t)rings;
    own.set.speed = (uint8_t)beam;
    own.set.behind = (uint8_t)behind;
    own.set.away = (uint8_t)away;
    own.set.sky_show = (uint8_t)sky_show;
    own.dome_up = (int16_t)dome_up;
    own.map_ships = (uint8_t)map_ships;
    own.map_light = (uint8_t)map_light;
    own_go(&own, now);
    s_own_here = 0;
#else
    (void)now;
    (void)look;
    (void)labels;
    (void)lines;
    (void)rings;
    (void)beam;
    (void)behind;
    (void)away;
    (void)sky_show;
    (void)dome_up;
    (void)map_ships;
    (void)map_light;
#endif
}

// OWLOS SIDE: the page the 7"'s side is on in each of its windows, as the board has them
EMSCRIPTEN_KEEPALIVE void twin_side(uint32_t now, const char *line)
{
#if RADAR_TUBE
    long v[4];
    if (numbers(&line, v, 4) < 4 || (v[0] | v[1] | v[2] | v[3]) & ~127L) {
        return;
    }
    tube_own_t own;
    tube_own(&s_ui, &own);
    own.set.page = (uint8_t)v[0];
    own.set.page_wx = (uint8_t)v[1];
    own.set.page_air = (uint8_t)v[2];
    own.set.page_sky = (uint8_t)v[3];
    own_go(&own, now);
#else
    (void)now;
    (void)line;
#endif
}

// and as they are here (TWIN_SIDE), the numbers the board takes. "" no such side
EMSCRIPTEN_KEEPALIVE const char *twin_side_pages(void)
{
    static char b[20];
#if RADAR_TUBE
    const tube_set_t *s = &s_own_told.set;
    snprintf(b, sizeof b, "%d %d %d %d", s->page, s->page_wx, s->page_air, s->page_sky);
#endif
    return b;
}

#if DESK_SQUARE
static void air_mac(uint8_t *mac, long id)             // no address comes over the cable: the number stands for it. 0 none
{
    memset(mac, 0, 6);
    mac[0] = id ? 2 : 0;
    mac[4] = (uint8_t)(id >> 8);
    mac[5] = (uint8_t)id;
}

static void air_net(const long v[12], const char *name, uint32_t now)
{
    air_t *a = &s_air;
    air_net_t *n = NULL;
    if (v[0] < 1 || v[0] > 65535 || v[1] < 1 || v[1] > AIR_CH || v[2] < -1 || v[2] > 1 || v[3] < AIR_OPEN || v[3] > AIR_WPA3 || v[4] < 0 || v[4] > 9) {
        return;
    }
    for (int i = 0; i < a->nets && !n; i++) {
        n = a->net[i].id == v[0] ? &a->net[i] : NULL;
    }
    if (!n && a->nets < AIR_NETS) {                    // new here
        a->order[a->nets] = a->nets;
        n = &a->net[a->nets++];
        n->id = 0;
    }
    if (!n) {                                          // full: in the place of the one not heard the longest, never the picked or its own
        for (int i = 0; i < a->nets; i++) {
            const int stays = a->net[i].id == s_ui.air_sel || !memcmp(a->net[i].bssid, a->mine, sizeof a->mine);
            n = !stays && (!n || (int32_t)(a->net[i].last - n->last) < 0) ? &a->net[i] : n;
        }
    }
    if (n->id != v[0]) {
        memset(n, 0, sizeof *n);
        memset(n->hist, AIR_NONE, sizeof n->hist);
        n->id = (uint16_t)v[0];
        air_mac(n->bssid, v[0]);
    }
    n->ch = (uint8_t)v[1];
    n->side = (int8_t)v[2];
    n->sec = (uint8_t)v[3];
    n->gen = (uint8_t)v[4];
    n->devices = (int16_t)v[5];
    n->load = (int16_t)v[6];
    n->level = (float)v[7] / 10.0f;
    n->slow = (float)v[8] / 10.0f;
    n->share = (float)v[9] / 1000.0f;
    n->first = now - (uint32_t)v[10];
    n->last = now - (uint32_t)v[11];
    snprintf(n->ssid, sizeof n->ssid, "%s", name);
}
#endif

/* OWLOS AIR: what the board hears for its WIFI SCAN, a line of it (main.c air_step says which there are) */
EMSCRIPTEN_KEEPALIVE void twin_air(uint32_t now, const char *line)
{
#if DESK_SQUARE
    air_t *a = &s_air;
    long v[4 + 2 * AIR_CH];
    const char *p = line + (strlen(line) < 4 ? strlen(line) : 4);
    if (!strncmp(line, "NEW ", 4)) {
        air_begin(a, now);
        a->began = now - (numbers(&p, v, 1) ? (uint32_t)v[0] : 0);
        s_air_said = 1;
        s_ui.air_sel = s_ui.air_find = 0;              // the board says next where it is
        s_air_told = air_at(&s_ui);
    } else if (!strncmp(line, "ROW ", 4) && numbers(&p, v, AIR_CH) == AIR_CH) {
        for (int c = 1; c <= AIR_CH; c++) {
            a->busy[c] = (float)v[c - 1] / 255.0f;
        }
        air_round(a);
    } else if (!strncmp(line, "NET ", 4) && numbers(&p, v, 12) == 12) {
        air_net(v, *p == ' ' ? p + 1 : p, now);
    } else if (!strncmp(line, "NOW ", 4) && numbers(&p, v, 4 + 2 * AIR_CH) == 4 + 2 * AIR_CH) {
        a->ch = (uint8_t)v[0];
        a->frames = (uint32_t)v[2];
        air_mac(a->mine, v[3]);
        for (int c = 1; c <= AIR_CH; c++) {
            const long *q = &v[2 + 2 * c];
            a->known[c] = q[0] >= 0;
            a->heard[c] = q[0] >= 0 ? (float)q[0] / 1000.0f : 0.0f;
            a->busy[c] = (float)q[1] / 1000.0f;
        }
        if (v[1]) {
            air_round(a);
        }
    } else if (!strncmp(line, "AT ", 3)) {
        p = line + 3;
        if (numbers(&p, v, 4) == 4) {
            const air_at_t at = { (uint16_t)v[0], (uint16_t)v[1], (uint16_t)v[2], (uint16_t)v[3] };
            const air_t *was = s_ui.air;
            s_ui.air = s_air_said ? a : NULL;
            air_at_go(&s_ui, &at);
            s_ui.air = was;
            s_air_told = air_at(&s_ui);
        }
    }
#else
    (void)now;
    (void)line;
#endif
}

// and where its picture is here (TWIN_AIR), the numbers the board takes
EMSCRIPTEN_KEEPALIVE const char *twin_air_at(void)
{
    static char b[28];
#if DESK_SQUARE
    snprintf(b, sizeof b, "%d %d %d %d", s_air_told.page, s_air_told.find, s_air_told.ch, s_air_told.id);
#endif
    return b;
}

// OWLOS FOCUS n: the e-paper's desk, the card its dial is on (ui_desk.c A_*), framed here too
EMSCRIPTEN_KEEPALIVE void twin_focus(int app)
{
#if UI_DESK && RADAR_EPAPER
    if (app >= 0 && app < UI_APPS) {
        s_ui.desk.focus = (uint8_t)app;
    }
#else
    (void)app;
#endif
}

/* OWLOS NET's numbers, past the words: the WiFi, the bytes, and each server's last question and answer as how long
 * ago, placed on this clock (now). main.c say_net writes them */
EMSCRIPTEN_KEEPALIVE void twin_net(uint32_t now, const char *line)
{
#if UI_DESK
    long v[6 + NSRCS * 4];
    int n = 0;
    const char *p = line;
    while (n < (int)(sizeof v / sizeof v[0])) {
        char *e;
        const long x = strtol(p, &e, 10);
        if (e == p) {
            break;
        }
        v[n++] = x;
        p = e;
    }
    if (n < 6) {
        return;
    }
    net_t *t = &s_ui.net;
    t->wifi = (uint8_t)(v[0] != 0);
    t->configured = (uint8_t)(v[1] != 0);
    t->demo = (uint8_t)(v[2] != 0);
    t->rssi = (int8_t)v[3];
    t->bytes_in = (uint32_t)v[4];
    t->bytes_out = (uint32_t)v[5];
    for (int i = 0; i < NSRCS && 6 + i * 4 + 3 < n; i++) {
        const long *q = &v[6 + i * 4];
        nsrc_t *d = &t->src[i];
        d->http = (int16_t)q[0];
        d->ms = (uint16_t)q[1];
        d->asked = q[2] < 0 ? 0 : (now - (uint32_t)q[2]) | 1u;   // 0 is never
        d->at = q[3] < 0 ? 0 : (now - (uint32_t)q[3]) | 1u;
    }
#else
    (void)now;
    (void)line;
#endif
}

/* where SHIPS looks, from the CFG line: ships_lat, ships_lon, its names (own 1), or round home (own 0) */
EMSCRIPTEN_KEEPALIVE void twin_sea_at(int own, double lat, double lon, const char *place, const char *country)
{
#if DESK_SQUARE
    sea_at_t a;
    memset(&a, 0, sizeof a);
    a.own = (uint8_t)(own != 0);
    if (a.own) {
        a.lat = (float)lat;
        a.lon = (float)lon;
        snprintf(a.place, sizeof a.place, "%s", place ? place : "");
        snprintf(a.country, sizeof a.country, "%s", country ? country : "");
    }
    s_ui.sea_at = a;
#else
    (void)own;
    (void)lat;
    (void)lon;
    (void)place;
    (void)country;
#endif
}

/* OWLOS SEA BEGIN <demo> <lat> <lon>, a SHIP each, SEA END: the board's ships round the point they were asked round,
 * read with its own reader */
EMSCRIPTEN_KEEPALIVE void twin_sea_begin(uint32_t now, int demo, double lat, double lon)
{
#if DESK_SQUARE
    static const char HEAD[] = "{\"features\":[";
    sea_t *s = &s_seas[s_sea_cur == 0 ? 1 : 0];
    sea_read_begin(&s_srd, s, (float)lat, (float)lon, now, s_utc);
    sea_read(&s_srd, HEAD, (int)sizeof HEAD - 1);
    s_ships = 0;
    s_sea_demo = (uint8_t)(demo != 0);
#else
    (void)now;
    (void)demo;
    (void)lat;
    (void)lon;
#endif
}

EMSCRIPTEN_KEEPALIVE void twin_sea_ship(const char *json)
{
#if DESK_SQUARE
    if (s_ships++) {
        sea_read(&s_srd, ",", 1);
    }
    sea_read(&s_srd, json, (int)strlen(json));
#else
    (void)json;
#endif
}

EMSCRIPTEN_KEEPALIVE int twin_sea_end(uint32_t now)
{
#if DESK_SQUARE
    sea_read(&s_srd, "]}", 2);
    return sea_took(s_srd.s, now, s_sea_demo);
#else
    (void)now;
    return -1;
#endif
}

// what a finger here changed since the last time the page asked: TWIN_*
EMSCRIPTEN_KEEPALIVE int twin_changed(void)
{
    int c = s_changed;
    s_changed = 0;
    return c;
}

#if RADAR_BIG
static const char *desk_says(char *b, size_t room, int which)   // one of the big desk's own, as SET has it
{
    snprintf(b, room, "\"%s\":%d", which == DESK_BARE ? "desk_bare" : "desk_light", which == DESK_BARE ? s_ui.big.bare : s_ui.big.look);
    return b;
}
#endif

// the same settings the other way: the JSON for OWLOS SET
EMSCRIPTEN_KEEPALIVE const char *twin_set_json(void)
{
    static char b[640];
    const fr_cfg_t *c = &s_ui.cfg;
    const scope_opt_t *o = &s_ui.opt;
    snprintf(b, sizeof b, "{\"up\":%d,\"theme\":%d,\"look\":%d,\"map\":%d,\"ground\":%d,\"range\":%.2f,\"dist_unit\":%d,\"alt_unit\":%d,"
                          "\"labels\":%d,\"vectors\":%d,\"beam_step\":%d,\"clock\":%d,\"block\":%d,\"autopilot\":%d,\"lost\":%d,"
                          "\"conflict\":%d,\"type\":%d,\"cards\":%d,\"sweep\":%d,\"frames\":%d,\"fl_lo\":%d,\"fl_hi\":%d,\"bare\":%d,\"names\":%d,\"speed_unit\":%d}",
             c->up, c->theme, c->look, c->map, c->ground, (double)c->range, c->dist_unit, c->alt_unit, c->labels,
             o->vectors, o->beam_step, o->clock, o->block, o->autopilot, o->lost, o->conflict, o->type, o->cards, o->sweep,
             o->frames, o->fl_lo, o->fl_hi, s_ui.bare, s_ui.names, o->speed_unit);
#if RADAR_BIG
    char one[24];                                      // each only when it was changed here: one just changed on the board would be put back
    if (s_desk_here & DESK_BARE) {
        snprintf(b + strlen(b) - 1, sizeof b - strlen(b) + 1, ",%s}", desk_says(one, sizeof one, DESK_BARE));
    }
    if (s_desk_here & DESK_LIGHT) {
        snprintf(b + strlen(b) - 1, sizeof b - strlen(b) + 1, ",%s}", desk_says(one, sizeof one, DESK_LIGHT));
    }
#endif
#if RADAR_TUBE
    if (s_own_here) {                                  // the same with these
        const size_t n = strlen(b) - 1;                // over its }
        tube_own_t own;
        tube_own(&s_ui, &own);
        const int w = tube_own_json(&own, b + n, sizeof b - n - 1);
        snprintf(b + n + w, sizeof b - n - (size_t)w, "}");
    }
#endif
    return b;
}

/* the board took this line of twin_set_json's: the windows' and the desk's own as they are now were in it, so the next line
 * leaves them out again. one changed since is not in it, and goes with the next */
EMSCRIPTEN_KEEPALIVE void twin_set_taken(const char *json)
{
#if RADAR_BIG
    char one[24];
    if (strstr(json, desk_says(one, sizeof one, DESK_BARE))) {
        s_desk_here &= ~DESK_BARE;
    }
    if (strstr(json, desk_says(one, sizeof one, DESK_LIGHT))) {
        s_desk_here &= ~DESK_LIGHT;
    }
#endif
#if RADAR_TUBE
    char b[320];
    tube_own_t own;
    tube_own(&s_ui, &own);
    const int w = tube_own_json(&own, b, sizeof b);
    if (w > 0 && w < (int)sizeof b && strstr(json, b)) {
        s_own_here = 0;
    }
#endif
    (void)json;
}

// the map's names on the dark looks, NAMES_* (core/ui.h), as the board keeps them: SET's MAP NAMES, the console
EMSCRIPTEN_KEEPALIVE void twin_names(int style)
{
    s_ui.names = (uint8_t)(style >= 0 && style < NAMES_STYLES ? style : NAMES_SOFT);
}

// the radar and the weather without their panel (the three dots), as the board keeps it. a finger on the page wins, as above
EMSCRIPTEN_KEEPALIVE void twin_bare(int bare)
{
    if (!s_ui.t_down) {
        s_ui.bare = (uint8_t)(bare == 1);
    }
}

// the big desk without its windows (a tap on its map), as the board keeps it. a finger on the page wins, as above
EMSCRIPTEN_KEEPALIVE void twin_desk_bare(int bare)
{
#if RADAR_BIG
    if (!s_ui.t_down) {
        s_ui.big.bare = (uint8_t)(bare == 1);
        s_desk_here &= ~DESK_BARE;
    }
#else
    (void)bare;
#endif
}

// the light on the big desk's own map (SET's DESK MAP, core/ui.h BIGL_*), as the board keeps it. a finger wins, as above
EMSCRIPTEN_KEEPALIVE void twin_desk_light(int light)
{
#if RADAR_BIG
    if (!s_ui.t_down && light >= 0 && light < BIGLS) {
        s_ui.big.look = (uint8_t)light;
        s_desk_here &= ~DESK_LIGHT;
    }
#else
    (void)light;
#endif
}

/* --- the weather: the board's units, home's country and the warnings it shows, as it says them (OWLOS GET);
 * the forecast the page fetches; the WEATHER look's page --- */

EMSCRIPTEN_KEEPALIVE void twin_units(int temp, int pres, int wind, int rain, const char *cc)
{
    s_ui.units = (wx_units_t){ (uint8_t)(temp >= 0 && temp < TEMP_UNITS ? temp : 0), (uint8_t)(pres >= 0 && pres < PRES_UNITS ? pres : 0),
                               (uint8_t)(wind >= 0 && wind < WIND_UNITS ? wind : 0), (uint8_t)(rain >= 0 && rain < RAIN_UNITS ? rain : 0) };
    snprintf(s_ui.home_cc, sizeof s_ui.home_cc, "%s", cc ? cc : "");
}

EMSCRIPTEN_KEEPALIVE void twin_alerts(int mask)
{
    s_ui.alerts = (uint8_t)(mask & WXA_ALL);
}

// 1: the WEATHER look is up, and the page asks Open-Meteo for it (only then: a page left on the radar asks nothing)
EMSCRIPTEN_KEEPALIVE int twin_wants_weather(void)
{
#if UI_DESK
    if (s_ui.view == VIEW_DESK || s_ui.view == VIEW_SKY) {   // the desk's WEATHER tile and SKY's clouds show it too
        return 1;
    }
#endif
    return s_ui.cfg.look == LOOK_WEATHER;
}

// the question for the forecast (0), the air (1) or the day before (2), for home rounded as the board rounds it
EMSCRIPTEN_KEEPALIVE const char *twin_wx_url(int which)
{
    static char url[512];
    const float lat = roundf(s_ui.cfg.lat * 10.0f) / 10.0f, lon = roundf(s_ui.cfg.lon * 10.0f) / 10.0f;
    if (which == 0) wx_url_forecast(url, sizeof url, lat, lon);
    else if (which == 1) wx_url_air(url, sizeof url, lat, lon);
    else wx_url_past(url, sizeof url, lat, lon);
    return url;
}

// the answers, read as the board reads them. "" for the air or the day before that did not come. 1: the forecast was read
EMSCRIPTEN_KEEPALIVE int twin_weather(const char *forecast, const char *air, const char *past)
{
    weather_t w;
    if (!forecast || !wx_parse_forecast(forecast, &w)) {
        return 0;
    }
    if (air && air[0]) {
        wx_parse_air(air, &w);
    }
    if (!(past && past[0] && wx_parse_past(past, &w)) && s_ui.wx) {   // as the board: the last answer's, moved on
        wx_past_from(&w, s_ui.wx);
    }
    s_wx = w;
    s_ui.wx = &s_wx;
    return 1;
}

// the WEATHER look's page: 0 the dial, 1 the pressure, 2 the temperature. from the page's chips, so not told back
EMSCRIPTEN_KEEPALIVE void twin_wxpage(int page)
{
    if (page >= 0 && page < WX_PAGES) {
        s_ui.wx_page = s_page_told = (uint8_t)page;
    }
}

EMSCRIPTEN_KEEPALIVE int twin_wx_page(void) { return s_ui.wx_page; }

EMSCRIPTEN_KEEPALIVE uint32_t twin_sel(void) { return s_ui.sel; }

// picked on the board, 0: let go
EMSCRIPTEN_KEEPALIVE void twin_pick(uint32_t icao)
{
    s_ui.sel = s_sel_told = icao;
}

EMSCRIPTEN_KEEPALIVE void twin_opt(int vectors, int beam_step, int clock, int block, int autopilot, int lost, int conflict,
                                   int fl_lo, int fl_hi, int type, int cards, int sweep, int frames, int speed_unit)
{
    scope_opt_t *o = &s_ui.opt;
    o->vectors = (uint8_t)vectors;
    o->beam_step = (uint8_t)beam_step;
    o->clock = (uint8_t)clock;
    o->block = (uint8_t)block;
    o->autopilot = (uint8_t)autopilot;
    o->lost = (uint8_t)lost;
    o->conflict = (uint8_t)conflict;
    o->fl_lo = (int16_t)fl_lo;
    o->fl_hi = (int16_t)fl_hi;
    o->type = (uint8_t)(type != 0);                    // a board before 0.17 does not say: off
    o->cards = (uint8_t)(cards != 0);                  // CLEAR (issue #20); a board before 0.17 does not say: SOLID
    o->sweep = (uint8_t)(sweep > 0 && sweep < SWEEPS ? sweep : SWEEP_FULL);   // DIM, OFF (issue #14); none said: FULL
    o->frames = (uint8_t)(frames == 1);                // PLAIN (issue #21); a board before 0.18.5 does not say: GLOW
    o->speed_unit = (uint8_t)(speed_unit > 0 && speed_unit < SPEED_UNITS ? speed_unit : SPEED_KT);   // none said: knots
}

EMSCRIPTEN_KEEPALIVE void twin_sky_begin(uint32_t now, const char *server)
{
    static const char HEAD[] = "{\"ac\":[";
    say_where(server);
    sky_read_begin(&s_rd, &s_sky, 0, now);
    /* the board's planes come in the free networks' words, from FR24 too: what it says its server is
     * tells their pace, so the planes here are flown on as long as on the board */
    s_rd.fr24_pace = !strcmp(server, "FLIGHTRADAR24");
    sky_read(&s_rd, HEAD, (int)sizeof HEAD - 1);
    s_planes = 0;
}

EMSCRIPTEN_KEEPALIVE void twin_sky_plane(const char *json)
{
    if (s_planes++) {
        sky_read(&s_rd, ",", 1);
    }
    sky_read(&s_rd, json, (int)strlen(json));
}

EMSCRIPTEN_KEEPALIVE int twin_sky_end(uint32_t now, int total)
{
    char tail[32];
    int n = snprintf(tail, sizeof tail, "],\"total\":%d}", total);
    sky_read(&s_rd, tail, n);
    if (!s_planes && s_sky.n) {                        // the board has let the last of them go, by its own clock: here too, at
        s_sky.n = 0;                                   // once. its server may say nothing: no answer just now is claimed
        return 0;
    }
    s_rd.now = now;
    int read = sky_read_end(&s_rd, &s_sky);
    sky_forget(&s_sky, now);
    s_answered = now;
    return read;
}

/* --- the map: the page asks, while a finger is off, whether a new one is wanted. it fetches the
 * tiles, hands each over, and says when that is all. made here with the firmware's own reader --- */

EMSCRIPTEN_KEEPALIVE int twin_map_wanted(void)
{
#if RADAR_TUBE
    /* the 7": its tube's map wants them (tube.c tube_tiles, asked as the board's fetch task asks it: when it says so, when
     * some came, and every few seconds), and the page fetches them */
    const uint32_t now = (uint32_t)emscripten_get_now();
    if (s_making) {
        return 0;
    }
    if (tube_map_asks() || s_tube_came || now - s_tube_looked >= TUBE_LOOK_MS) {
        s_tube_came = 0;
        s_tube_looked = now;
        tube_tiles(99, 0);
    }
    s_tube_n = tube_web_ask(s_tube_ask, TUBE_TILES);
    s_making = s_tube_n > 0;
    return s_tube_n;
#else
    const fr_cfg_t *c = &s_ui.cfg;
    if (s_making || s_ui.t_down || !c->map) {
        return 0;
    }
    const float kpx = ui_ground_kpx(c);
    const float lat = s_ui.fol_on ? s_ui.fol_lat : c->lat;   // round a plane the board follows: the ground there
    const float lon = s_ui.fol_on ? s_ui.fol_lon : c->lon;
    int w, h, disc;
    ui_ground_size(c, &w, &h, &disc);
    if (s_map.ready && s_map.lat == lat && s_map.lon == lon && s_map.kpx == kpx && s_map.w == w && s_map.h == h) {
        return 0;
    }
    map_plan(&s_plan, lat, lon, kpx, w, h, disc);
    if (!map_alloc(&s_map, w, h, disc)) {
        return 0;
    }
    map_begin(&s_map);
    s_making = 1;
    return s_plan.ntiles;
#endif
}

// the tile's address, "" past the poles
EMSCRIPTEN_KEEPALIVE const char *twin_map_url(int k)
{
    static char url[96];
#if RADAR_TUBE
    if (k < 0 || k >= s_tube_n || !map_url(&s_tube_ask[k], url, sizeof url)) {
        return "";
    }
#else
    if (k < 0 || k >= s_plan.ntiles || !map_url(&s_plan.tiles[k], url, sizeof url)) {
        return "";
    }
#endif
    return url;
}

typedef struct { const uint8_t *p; int left; } bytes_t;

static int bytes_read(void *ctx, uint8_t *buf, int cap)
{
    bytes_t *b = ctx;
    int n = b->left < cap ? b->left : cap;
    memcpy(buf, b->p, (size_t)n);
    b->p += n;
    b->left -= n;
    return n;
}

EMSCRIPTEN_KEEPALIVE int twin_map_tile(int k, const uint8_t *png, int len)
{
#if RADAR_TUBE
    if (k >= 0 && k < s_tube_n) {                      // kept as it came: the tube reads it as it makes its map
        tube_web_came(&s_tube_ask[k], png, len);
    }
    return 1;
#else
    bytes_t b = { png, len };
    return map_tile(&s_map, &s_plan, k, bytes_read, &b) == PNG_OK;
#endif
}

EMSCRIPTEN_KEEPALIVE void twin_map_end(void)
{
#if RADAR_TUBE
    s_tube_came = tube_web_end();
#else
    map_end(&s_map, &s_plan);
#endif
    s_making = 0;
}

#if RADAR_BIG
static uint32_t *s_desk_pic;                           /* twin_desk_picture's own copy, never let go: the desk draws from it */
static uint32_t *s_desk_frost;
static bigcam_t  s_desk_cam;
#endif
#if RADAR_DESK3D
/* the small boards' (ui_smalldesk.c): the site's picture and its camera, here unpacked; the board unpacks as it draws
 * (firmware/main/deskpic_small.c) */
static uint32_t  *s_desk_pic;
static bigcam_t   s_desk_cam;
static smallpic_t s_small;
static void desk_colours(uint32_t pal[256]) { memcpy(pal, s_desk_pic, 256 * sizeof(uint32_t)); }
static int desk_block(int b, uint8_t *to)
{
    const int n = GFX_PW * GFX_PH - b * 4096, want = n < 4096 ? n : 4096;
    memcpy(to, (const uint8_t *)(s_desk_pic + 256) + b * 4096, (size_t)want);
    return want;
}
#endif

/* the desk's picture, on the big face (firmware/main/deskpic.c) and on the small boards: the one the site sent the board, or keeps from then
 * (site/desk-kept.js), as the board unpacks it: 256 colours 0x00RRGGBB, then w * h numbers into them (the site's
 * map/js/deskpic.js unpackFrame). lat, lon: the home it was made for, the desk shows it only while home is that one, as
 * the board's. day: drawn by day. pic NULL: the desk's own map again. 1 if it went under the desk */
EMSCRIPTEN_KEEPALIVE int twin_desk_picture(const uint8_t *pic, int w, int h, double lat, double lon, int day)
{
#if RADAR_BIG
    bigdesk_picture(NULL, NULL, 0.0f, 0.0f, 0);
    bigdesk_camera(NULL);                              // the old camera is not this picture's: no planes till its own
    if (!pic) {
        return 1;
    }
    if (!bigdesk_fits(w, h)) {
        return 0;                                      // another glass's
    }
    const size_t n = 256 * sizeof(uint32_t) + (size_t)w * (size_t)h;
    if (!s_desk_pic) {
        s_desk_pic = malloc(n);                        // the glass's size: the same for every picture
        s_desk_frost = malloc((size_t)bigdesk_frost_size() * sizeof(uint32_t));
    }
    if (!s_desk_pic || !s_desk_frost) {
        return 0;
    }
    memcpy(s_desk_pic, pic, n);
    bigdesk_frost(s_desk_pic, s_desk_frost);
    bigdesk_picture(s_desk_pic, s_desk_frost, (float)lat, (float)lon, day);
    return 1;
#elif RADAR_DESK3D
    smalldesk_picture(NULL);
    if (!pic) {
        return 1;
    }
    const size_t n = 256 * sizeof(uint32_t) + (size_t)GFX_PW * GFX_PH;
    if (w != GFX_PW || h != GFX_PH || (!s_desk_pic && !(s_desk_pic = malloc(n)))) {
        return 0;
    }
    memcpy(s_desk_pic, pic, n);
    s_small = (smallpic_t){ .colours = desk_colours, .block = desk_block, .lat = (float)lat, .lon = (float)lon, .day = day };
    smalldesk_picture(&s_small);
    return 1;
#else
    (void)pic;
    (void)w;
    (void)h;
    (void)lat;
    (void)lon;
    (void)day;
    return 0;                                          // no desk with a picture
#endif
}

/* the camera the picture was drawn with and the ground under it, as the board takes them (OWLOS DESKCAM, DESKGND), so
 * its planes stand on it: m projection times view, 16 numbers as three.js has them; per_km the scene's units a km; y
 * n * n heights in thousandths of the scene's unit, row by row from z0. m NULL: no planes on the picture */
EMSCRIPTEN_KEEPALIVE void twin_desk_camera(const float *m, double per_km, int n, double x0, double z0, double step,
                                           const int16_t *y)
{
#if RADAR_BIG
    bigdesk_camera(NULL);
    if (!m || !y || n < 2 || n > BIGCAM_N || !(step > 0.0)) {
        return;
    }
    memcpy(s_desk_cam.m, m, sizeof s_desk_cam.m);
    s_desk_cam.per_km = per_km > 0.0 ? (float)per_km : 1.0f;   // none: zoom 13's, a unit a km, as the board takes it
    s_desk_cam.n = n;
    s_desk_cam.x0 = (float)x0;
    s_desk_cam.z0 = (float)z0;
    s_desk_cam.step = (float)step;
    memcpy(s_desk_cam.y, y, (size_t)n * (size_t)n * sizeof(int16_t));
    bigdesk_camera(&s_desk_cam);
#elif RADAR_DESK3D
    if (!m || !y || n < 2 || n > BIGCAM_N || !(step > 0.0) || !s_small.block) {
        return;
    }
    memcpy(s_desk_cam.y, y, (size_t)n * (size_t)n * sizeof(int16_t));
    memcpy(s_small.m, m, sizeof s_small.m);
    s_small.per_km = per_km > 0.0 ? (float)per_km : 1.0f;
    s_small.x0 = (float)x0;
    s_small.z0 = (float)z0;
    s_small.step = (float)step;
    s_small.n = n;
    s_small.y = s_desk_cam.y;
    smalldesk_picture(&s_small);
#else
    (void)m;
    (void)per_km;
    (void)n;
    (void)x0;
    (void)z0;
    (void)step;
    (void)y;
#endif
}

/* --- the panel of controls the site puts round the picture (site/cockpit/): what it asks besides. what a hand on it sets
 * the page tells the board itself, so none of it counts as changed here --- */

/* what the settings (twin_set_json) do not say of its windows: the app it is on, whether MAP is light and has the ships on it,
 * the ship picked, the light on the big desk's map and whether its little windows are out. the 7": its windows' own, its side out or not, the way SKY faces, what lights its side, the units, the
 * flights it watches. the e-paper: what it prints and gathers, what its keys mean. a twin that says {} has no windows */
EMSCRIPTEN_KEEPALIVE const char *twin_panel(uint32_t now)
{
    static char b[960];
    int n = snprintf(b, sizeof b, "{");
#if UI_DESK
    n += snprintf(b + n, sizeof b - (size_t)n, "\"app\":\"%s\",\"light\":%d", ui_app_word(ui_app_now(&s_ui)), s_ui.map_light);
#endif
#if DESK_SQUARE
    n += snprintf(b + n, sizeof b - (size_t)n, ",\"ship\":%u", (unsigned)s_ui.sea_sel);
#if RADAR_BIG
    n += snprintf(b + n, sizeof b - (size_t)n, ",\"desk\":%d,\"tiles\":%d,\"pictured\":%d", s_ui.big.look, !s_ui.big.bare, bigdesk_pictured(&s_ui));
#endif
#if RADAR_TUBE
    n += snprintf(b + n, sizeof b - (size_t)n, ",\"ships\":%d", s_ui.map_ships);
#else
    n += snprintf(b + n, sizeof b - (size_t)n, ",\"ships\":%d", s_ui.sea_on != 0);
#endif
#endif
#if RADAR_TUBE
    tube_own_t own;
    tube_own(&s_ui, &own);
    int lamp = 0;
    for (int i = 0; i < LIGHT_EVENTS; i++) {
        lamp |= (s_ui.light.on[i] != 0) << i;
    }
    n += snprintf(b + n, sizeof b - (size_t)n,
                  ",\"look\":%d,\"labels\":%d,\"lines\":%d,\"rings\":%d,\"beam\":%d,\"behind\":%d,\"away\":%d,\"bit\":%d,\"sky\":%d,\"dome\":%d,"
                  "\"lamp\":%d,\"near\":%d,\"hold\":%d,\"alerts\":%d,\"wxpage\":%d,\"units\":[%d,%d,%d,%d]",
                  own.set.look, own.set.labels, own.set.lines, own.set.rings, own.set.speed, own.set.behind, own.set.away, tube_side_bit(),
                  own.set.sky_show, own.dome_up, lamp, s_ui.light.near, s_ui.light.hold, s_ui.alerts, s_ui.wx_page,
                  s_ui.units.temp, s_ui.units.pres, s_ui.units.wind, s_ui.units.rain);
#endif
#if RADAR_EPAPER
    n += snprintf(b + n, sizeof b - (size_t)n, ",\"page\":%d,\"waits\":%d,\"seen\":%u,\"whole\":%u,\"keys\":[", s_ui.wx_page,
                  s_keys_n + (s_ui.pend_kind != 0), (unsigned)(now - s_seen_at), (unsigned)(now - s_whole_at));
    for (int i = 0; i < 5; i++) {
        n += snprintf(b + n, sizeof b - (size_t)n, "%s\"%s\"", i ? "," : "", paper_key_word(&s_ui, i));
    }
    n += snprintf(b + n, sizeof b - (size_t)n, "]");
#else
    (void)now;
#endif
#if RADAR_TUBE || RADAR_EPAPER
    n += snprintf(b + n, sizeof b - (size_t)n, ",\"watch\":[");
    for (int i = 0; i < s_ui.watch.n && n < (int)sizeof b - 40; i++) {
        n += snprintf(b + n, sizeof b - (size_t)n, "%s\"%s\"", i ? "," : "", s_ui.watch.w[i].id);
    }
    n += snprintf(b + n, sizeof b - (size_t)n, "]");
#endif
    snprintf(b + n, sizeof b - (size_t)n, "}");
    return b;
}

#if DESK_SQUARE
// a ship, as picked on SHIPS, on the panel or on the board (OWLOS SEASEL). 0: let go
EMSCRIPTEN_KEEPALIVE void twin_ship(uint32_t mmsi)
{
    ship_go(mmsi);
    s_ship = s_ship_shown = mmsi;
}

// and the one picked here (TWIN_SHIP), or on the board with its line not here yet
EMSCRIPTEN_KEEPALIVE uint32_t twin_ship_now(void)
{
    ship_since();
    return s_ship;
}
#endif

/* what its WIFI SCAN has heard: how busy each channel is, per cent, -1 not listened to yet; how many networks there are, the
 * channel of the board's own and the quietest one, 0 not known. no network's name goes out this way */
EMSCRIPTEN_KEEPALIVE const char *twin_air_now(void)
{
    static char b[160];
    int n = snprintf(b, sizeof b, "{\"busy\":[");
#if DESK_SQUARE
    const air_t *a = &s_air;
    for (int c = 1; c <= AIR_CH; c++) {
        n += snprintf(b + n, sizeof b - (size_t)n, "%s%d", c > 1 ? "," : "", a->known[c] ? (int)(a->busy[c] * 100.0f + 0.5f) : -1);
    }
    const air_net_t *mine = air_mine(a);
    snprintf(b + n, sizeof b - (size_t)n, "],\"nets\":%d,\"mine\":%d,\"quiet\":%d}", a->nets, mine ? mine->ch : 0, air_quietest(a));
#else
    snprintf(b + n, sizeof b - (size_t)n, "],\"nets\":0,\"mine\":0,\"quiet\":0}");
#endif
    return b;
}

#if RADAR_TUBE || RADAR_EPAPER
// WATCH, as the board has it
EMSCRIPTEN_KEEPALIVE void twin_watch(const char *list) { watch_set(&s_ui.watch, list); }
#endif

#if RADAR_TUBE
/* what lights the side's lamp: a bit an event (light.h LIGHT_*), near 0..3 as HOW NEAR's steps, how long it stays */
EMSCRIPTEN_KEEPALIVE void twin_light(int events, int near, int hold)
{
    for (int i = 0; i < LIGHT_EVENTS; i++) {
        s_ui.light.on[i] = (uint8_t)(events >> i & 1);
    }
    s_ui.light.near = (uint8_t)near;
    s_ui.light.hold = (uint8_t)hold;
}
#endif

/* the sky over home now, by the board's own astronomy: how high the sun is, the moon's phase, and in how many seconds each
 * of the two next rises and sets. 0: not today */
EMSCRIPTEN_KEEPALIVE const char *twin_heavens(uint32_t utc)
{
    static char b[200];
    const float lat = s_ui.cfg.lat, lon = s_ui.cfg.lon;
    float high, az;
    sun_place(lat, lon, utc, &high, &az);
    const double d = astro_day(utc);
    astro_body_t sun, moon;
    astro_body(AST_SUN, d, &sun);
    astro_body(AST_MOON, d, &moon);
    snprintf(b, sizeof b, "{\"sun\":%.2f,\"phase\":%.4f,\"rise\":%d,\"set\":%d,\"moonrise\":%d,\"moonset\":%d}",
             (double)high, (double)astro_moon_phase(&sun, &moon),
             (int)astro_cross(AST_SUN, utc, lat, lon, -0.833f, 1), (int)astro_cross(AST_SUN, utc, lat, lon, -0.833f, 0),
             (int)astro_cross(AST_MOON, utc, lat, lon, 0.125f, 1), (int)astro_cross(AST_MOON, utc, lat, lon, 0.125f, 0));
    return b;
}

#if RADAR_EPAPER
/* --- the e-paper as it prints: looked at when a key or a setting came and every 5 s, printed only where it differs, whole
 * now and then. the board's own steps (firmware/main/main.c paper_due and its loop, epd.c disp_frame_end) --- */

static int look_due(uint32_t now, int pressed)
{
    static uint32_t at;                                // when something was pressed: looked at a quarter of a second after it
    if (pressed) {
        at = now | 1u;
    }
    if (at && now - at >= 250u) {
        at = 0;
        s_seen_at = now;
        return 1;
    }
    if (!s_seen_at || now - s_seen_at >= PAPER_LOOK_MS) {
        s_seen_at = now | 1u;
        return 1;
    }
    return 0;
}

static void key_did(const ui_cmd_t *cmd)
{
    if (cmd->cfg || cmd->opt || cmd->bare || cmd->names || cmd->watch) {
        s_changed |= TWIN_CFG;
    }
}

// what the panel does with the new picture: nothing, only the black and the white that moved, or all of it with its greys
static int printed(uint32_t now)
{
    static uint8_t top[sizeof s_glass];
    int flips = 0, debt = 0;
    for (size_t i = 0; i < sizeof s_glass; i++) {
        uint8_t a = s_paper[i], b = s_glass[i], out = 0;
        for (int k = 0; k < 4; k++, a <<= 2, b <<= 2) {
            const int want = a >> 6, has = b >> 6, flip = (want >= 2) != (has >= 2), after = flip ? (want >= 2 ? 3 : 0) : has;
            flips += flip;
            debt += after != want;
            out = (uint8_t)(out << 2 | after);
        }
        top[i] = out;
    }
    if (!s_whole_at || paper_new_sheet || now - s_whole_at >= PAPER_WHOLE_MS || (debt > PAPER_DEBT && now - s_whole_at >= PAPER_GAP_MS)) {
        paper_new_sheet = 0;
        memcpy(s_glass, s_paper, sizeof s_glass);
        s_whole_at = now | 1u;
        return PRINT_WHOLE;
    }
    if (!flips) {
        return PRINT_NONE;
    }
    memcpy(s_glass, top, sizeof s_glass);
    return PRINT_TOP;
}

// a key (ui.h KEY_*), as if pressed on the board: the page of a radar with no board on it
EMSCRIPTEN_KEEPALIVE void twin_key(int key, uint32_t now)
{
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    if (!ui_key_pend(&s_ui, key, now, &cmd)) {
        if (s_keys_n < (int)sizeof s_keys) {
            s_keys[s_keys_n++] = (uint8_t)key;
        }
        s_keys_shown = 0;
        ui_key_wait(&s_ui, key);
    }
    look_due(now, 1);
    key_did(&cmd);
}

// something was set: looked at in a quarter of a second, not in five
EMSCRIPTEN_KEEPALIVE void twin_due(uint32_t now) { look_due(now, 1); }

/* what the board does between two prints. 0 nothing, 1 it prints what moved, 2 all of it: the picture then by twin_glass */
EMSCRIPTEN_KEEPALIVE int twin_print(uint32_t now, uint32_t utc)
{
    ui_cmd_t cmd;
    memset(&cmd, 0, sizeof cmd);
    if (!s_board && now - s_answered >= ANSWER_MS) {
        answer(now);
    }
    sea_demo(now);
    const uint32_t ship = s_ui.sea_sel;
    if (s_keys_n && s_keys_shown) {                    // their third was printed black: now what they ask for
        for (int i = 0; i < s_keys_n; i++) {
            ui_key(&s_ui, s_keys[i], &cmd);
        }
        s_keys_n = s_keys_shown = 0;
        paper_new_sheet = 1;
        look_due(now, 1);
    }
    if (ui_pend_due(&s_ui, now)) {
        ui_pend_take(&s_ui, &cmd);
        look_due(now, 1);
    }
    key_did(&cmd);
    ship_hand(ship);
    if (s_ui.wx_page != s_page_told) {
        s_page_told = s_ui.wx_page;
        s_changed |= TWIN_PAGE;
    }
    told();
    if (!look_due(now, 0)) {
        return PRINT_NONE;
    }
    s_ui.net.utc = utc;
    s_utc = utc;
    s_ui.net.fetched = s_answered;
    s_ui.air = s_air_said && s_ui.view == VIEW_AIR ? &s_air : NULL;
    if (s_ui.air) {
        air_tick(&s_air, now);
    }
    s_sky.keep = s_ui.sel;
    s_ui.snap = s_sky;
    ship_here();
    ui_frame(&s_ui, now);
    s_ship_shown = s_ui.sea_sel;
    told();
    if (paper_hold) {
        look_due(now, 1);
    }
    if ((paper_hold && s_whole_at) || paper_still) {   // the first sheet does not wait for its map: the glass is empty
        return PRINT_NONE;
    }
    for (int y0 = 0; y0 < GFX_PH; y0 += STRIP) {
        canvas_t cv = { s_strip, y0, y0 + STRIP <= GFX_PH ? STRIP : GFX_PH - y0, 0 };
        ui_strip(&s_ui, &cv);
        paper_pack(&cv, s_paper);
    }
    s_keys_shown = s_keys_n != 0;
    return printed(now);
}

// the glass after the last print, in the bytes a canvas wants
EMSCRIPTEN_KEEPALIVE uint8_t *twin_glass(void)
{
    for (int y = 0; y < GFX_PH; y++) {
        const uint8_t *row = s_glass + y * PAPER_STRIDE;
        for (int x = 0; x < GFX_PW; x++) {
            const uint32_t g = PAPER_LEVEL[row[x >> 2] >> (6 - 2 * (x & 3)) & 3];
            s_rgba[y * GFX_PW + x] = 0xFF000000u | g << 16 | g << 8 | g;
        }
    }
    return (uint8_t *)s_rgba;
}
#endif
