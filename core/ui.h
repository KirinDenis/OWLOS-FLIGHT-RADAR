/* ui - the screen and the touch.
 * ui_frame lays out once per frame, ui_strip draws strip by strip (the WiFi radar's renderer).
 * the UI only reads the sky; what it changes comes back in ui_cmd_t, the caller applies it.
 * secrets (WiFi password, the FR24 key) never come here: the screen only learns whether they
 * are set. the one way in is the WiFi page: a password typed there is handed to the firmware
 * with ui_cmd_t.wifi, and the firmware wipes the screen's copy */
#pragma once
#include <stddef.h>
#include "sky.h"
#include "gfx.h"
#include "map.h"
#include "watch.h"
#include "light.h"
#include "weather.h"
#include "sea.h"
#include "air.h"

enum { VIEW_MAIN, VIEW_LIST, VIEW_SETUP, VIEW_CAL, VIEW_WIFI, VIEW_KEYS, VIEW_ABOUT,   /* WIFI: the networks, KEYS: the password */
       VIEW_DESK,                /* the OWLOS desktop, the apps round the board (ui_desk.c) */
       VIEW_SKY,                 /* the desk's SKY: the sky over home now (ui_dome.c) */
       VIEW_AIR };               /* the desk's WIFI SCAN: the networks round the board and how busy the air is (ui_air.c) */
enum { KB_PASS, KB_HOME, KB_WATCH, KB_SHIPS };     /* what the keyboard types. KB_SHIPS: SHIPS' own point */
#if RADAR_TUBE
#define UI_THEMES 3                                /* the 7": its radars' three colours, the whole board in one (ui.c) */
#else
#define UI_THEMES 5
#endif

enum { SRC_FREE, SRC_FR24 };                       /* where the planes come from */
enum { FREE_ADSB_LOL, FREE_ADSB_FI, FREE_SERVERS };           /* open, no key: airplanes.live and adsb.one closed to strangers */
enum { DIST_KM, DIST_NM, DIST_MI };
enum { ALT_FT, ALT_M };
enum { SPEED_KT, SPEED_KMH, SPEED_MPH, SPEED_UNITS };
/* the beam over the ground, the flat map, the map in its own colours, the next 24 hours' weather on the dial */
enum { LOOK_RADAR, LOOK_MAP, LOOK_CLASSIC, LOOK_WEATHER, LOOKS };
/* the WEATHER look's pages, a tap on the dial or the graph (or BOOT) to the next: the day on the dial, the
 * pressure a day back and a day on, the temperature and the rain by the hour */
enum { WXP_DIAL, WXP_PRESSURE, WXP_TEMP, WX_PAGES };
/* the map's names on the dark looks: a letter's soft edge (map.h M_SOFT) at half the letter's light, at a
 * quarter, or as bright as the letter. light on dark reads fatter than dark on light, and the tiles' names
 * and the screens differ: what reads best is the eye's to say. the classic look draws them as the tiles do */
enum { NAMES_SOFT, NAMES_THIN, NAMES_BOLD, NAMES_STYLES };
/* SET's WEATHER FOR and LOOK FOR, in minutes (ui_turn): the weather and the person's own look take turns by
 * themselves. WEATHER FOR 0 is off. only the steps of ui_turn_step are kept or taken from the console */
#define TURN_LOOK_DEFAULT 3
/* the weather's units, SET's UNITS tab: 0 each the home country's own (the US's Fahrenheit, inches and mph,
 * the millimetres of mercury east of Poland...), else one of these. the pressure in hPa and inHg is at the
 * sea's level as forecasts give it, in mmHg at home's height as a barometer there reads */
enum { TEMP_AUTO, TEMP_C, TEMP_F, TEMP_UNITS };
enum { PRES_AUTO, PRES_HPA, PRES_MMHG, PRES_INHG, PRES_UNITS };
enum { WIND_AUTO, WIND_KMH, WIND_MS, WIND_MPH, WIND_KN, WIND_UNITS };
enum { RAIN_AUTO, RAIN_MM, RAIN_IN, RAIN_UNITS };
typedef struct { uint8_t temp, pres, wind, rain; } wx_units_t;
#define RANGE_MIN 2.0f                             /* the radius of the scope, in the distance unit */
#define RANGE_MAX 250.0f

/* settings the screen shows and changes. saved by the firmware */
typedef struct {
    uint16_t version;
    uint8_t  source;       /* SRC_* */
    uint8_t  server;       /* FREE_*: the first one tried, the others take over when it fails */
    uint8_t  dist_unit, alt_unit;
    uint8_t  flip;         /* the screen is mounted upside down */
    uint8_t  theme;
    uint8_t  labels;       /* 0 every plane, 1 only the picked one */
    uint8_t  look;         /* LOOK_* */
    uint8_t  map;          /* 1: OpenStreetMap under the scope, the board downloads it */
    int16_t  up;           /* compass direction at the top of the screen, degrees. 0 = north up */
    float    lat, lon;     /* home */
    char     place[40];    /* home's town and */
    char     country[32];  /* its country: from the site, or the board asks OpenStreetMap */
    float    range;        /* radius of the scope in the distance unit: zoomed by a finger, any value */
    uint8_t  ground;       /* 1: planes on the ground shown, 0: left out (a home next to an airport) */
} fr_cfg_t;

#define FR_CFG_VERSION 4
/* where a new board looks till it gets a home: New York's harbour, 5 km round it. ships and planes at any hour, and the 24
 * ships a board keeps fill the map there. it was Trencin up to 0.17, which has no sea */
#define FIRST_LAT   40.67f
#define FIRST_LON   (-74.05f)
#define FIRST_RANGE 5.0f
void fr_cfg_defaults(fr_cfg_t *c);
/* c has another home than was: the first one's 5 km are the harbour's, a home of the person's own starts at 50 */
void fr_cfg_moved(const fr_cfg_t *was, fr_cfg_t *c);

/* the radar look's options, all off until someone turns them on: the gear under the scope, the
 * site. kept by themselves like the LED's, so an older firmware flashed back finds fr_cfg_t as it left it */
#define SCOPE_OPT_VERSION 1
#define SCOPE_FL_MAX 450   /* LOWEST and HIGHEST go up to here */
typedef struct {
    uint8_t  version;
    uint8_t  vectors;      /* a line ahead of every plane: which way and how fast */
    uint8_t  beam_step;    /* a plane moves only when the beam goes over it, as on a real scope */
    uint8_t  clock;        /* the time in UTC */
    uint8_t  block;        /* the label says climbing or coming down, and the speed in tens of knots. on the maps too
                            * since 0.17, as TYPE and AUTOPILOT (issue #14) */
    uint8_t  autopilot;    /* the label says the height set on the autopilot */
    uint8_t  lost;         /* a plane with no fresh position is marked */
    uint8_t  conflict;     /* two planes closing on each other go red */
    int16_t  fl_lo, fl_hi; /* only planes between these, hundreds of feet. 0: no limit */
    /* kept under keys of their own (store.c), the blob above as an older firmware reads it: */
    uint8_t  type;         /* the label's second line is the plane's type, B738, not its height (issue #12) */
    uint8_t  cards;        /* SET's CARDS: 0 SOLID, the writing on the map on solid cards; 1 CLEAR, the map seen
                            * through them as up to 0.16.1 (issue #20) */
    uint8_t  sweep;        /* SET's SWEEP, the radar's beam: SWEEP_FULL as up to 0.16, DIM or OFF (issue #14). the big face's
                            * MEDIUM and CLASSIC too, FULL its SOFT (0.19) */
    uint8_t  frames;       /* SET's FRAMES, the desk boards' buttons and the screen's corners: 0 GLOW, their cuts
                            * burning as 0.18 came; 1 PLAIN, thin lines as up to 0.17 (issue #21) */
    uint8_t  beam_speed;   /* SET's BEAM SPEED, BEAM_*: how long the beam takes to go round (ui_int.h beam_turn_ms) */
    uint8_t  speed_unit;   /* SET's SPEED, SPEED_*: what a plane's speed is said in, knots till set, wherever ALTITUDE's metres
                            * go. the instruments, the 7"'s labels and the ships keep their knots, as their feet */
} scope_opt_t;
enum { BEAM_FAST, BEAM_MEDIUM, BEAM_SLOW, BEAM_SPEEDS };   /* BEAM SPEED: 6 s a turn as up to 0.19, 12, 20 */
enum { SWEEP_FULL, SWEEP_DIM, SWEEP_OFF, SWEEP_MEDIUM, SWEEP_CLASSIC, SWEEPS };   /* the last two the big face's: FULL elsewhere */
#define SWEEP_DIM_K 96     /* DIM: the beam's light, the glow behind it and the ground it lights, in 1/256 */
#define SCOPE_OPT_KEPT offsetof(scope_opt_t, type)   /* the "scope" blob: up to here */
void scope_opt_defaults(scope_opt_t *o);
float range_km(const fr_cfg_t *c);                 /* the radius of the scope */
float range_said(const fr_cfg_t *c);               /* and as the words have it */
#if RADAR_TUBE
/* the 7": one map for the whole board, a tile's pixel a pixel (tube.c tube_map). the desk, MAP, the planes' radar and the
 * ships' all show it, so there is one scale, the range's: the zoom whose lens of MAP_LENS pixels is the nearest to it */
#define MAP_LENS 224
float map_px_km(float lat, int z);                 /* a pixel of that zoom, in km */
float map_lens_km(float lat, int z);               /* the lens's radius there */
int   map_zoom_near(float lat, float range, float unit);
int   map_zoom_fits(float lat, int z, float unit); /* a range there is */
#define UI_TUBE(u) ((u)->tube)
#else
#define UI_TUBE(u) 0
#endif
float unit_km(int dist_unit);                      /* km in one of DIST_* */
const char *unit_name(int dist_unit);              /* KM, NM or MI */
float speed_in(int speed_unit, float kt);          /* knots in one of SPEED_* */
const char *speed_name(int speed_unit);            /* KT, KM/H or MPH */

/* a network the board heard when it looked round */
typedef struct {
    char    ssid[33];
    int8_t  rssi;          /* dBm */
    uint8_t open;          /* no password */
    uint8_t kept;          /* the board remembers it: a tap joins it */
} ap_t;

#define UI_APS 16
enum { AIRP_BUSY, AIRP_WAVES, AIRP_LIST, AIR_PAGES };   /* WIFI SCAN's pages, BUSY the first it opens on */
enum { SCAN_NONE, SCAN_RUNNING, SCAN_DONE, SCAN_FAILED };
enum { WHY_NONE, WHY_NOT_FOUND, WHY_PASSWORD };      /* why the network that is set is not up */

/* the desktop's lines to the data (ui_desk.c): each server the board asks, how its last question went. the
 * firmware's net.c keeps them, by the host asked */
enum { NSRC_LOL, NSRC_FI, NSRC_METEO, NSRC_OSM, NSRC_SITE, NSRC_SEA, NSRCS };   /* SEA: Open Waters, the ships */
typedef struct {
    int16_t  http;         /* the last answer's HTTP status, 0: none came */
    uint16_t ms;           /* how long it took */
    uint32_t asked;        /* our ms clock when the last question went, 0: never */
    uint32_t at;           /* and when its answer came (or did not), 0: never */
} nsrc_t;

/* how the network is doing, for the status line and the setup page */
typedef struct {
    nsrc_t   src[NSRCS];   /* the desktop's lines */
    uint32_t bytes_in, bytes_out;   /* the answers' bodies and the questions, since power on */
    int8_t   rssi;         /* dBm of the network it is on, 0: not known */
    uint32_t ram_free, ram_least;   /* the board's own memory free now, and the least it has had since power on. 0: not said */
    uint8_t  configured;   /* a WiFi network is set, from the site or the WiFi page */
    uint8_t  wifi;         /* connected */
    uint8_t  has_key;      /* an FR24 key is stored */
    uint8_t  demo;         /* no WiFi set, or it is not there: the demo sky is up */
    char     ssid[33];     /* the one it is on or is trying, of those it remembers */
    char     ip[16];
    char     server[24];   /* who answered last */
    int      http;         /* last HTTP status, 0 none */
    uint32_t fetched;      /* ms of the last answer */
    uint32_t utc;          /* seconds since 1970, 0: the board does not know the time */
    uint8_t  why;          /* WHY_* */
    uint8_t  scan;         /* SCAN_*: the WiFi page asked the board to look round */
    uint8_t  n_aps;
    ap_t     aps[UI_APS];  /* what it found, strongest first, each name once */
} net_t;

// affine map, raw touch chip numbers -> screen pixels
typedef struct { float a, b, c, d, e, f; } touch_cal_t;

typedef struct {
    uint8_t cfg;           /* u->cfg changed: use it now, save it a little later */
    uint8_t save_cal;
    uint8_t refetch;       /* range, source or home changed: ask the server now */
    uint8_t scan;          /* the WiFi page opened: look for networks */
    uint8_t wifi;          /* join ui_t.wifi_ssid with ui_t.wifi_pass, then wipe the password */
    uint8_t home;          /* a new home: ui_t.home_text is a town, a postcode or "lat lon" */
    uint8_t watch;         /* a new watch list: ui_t.watch_text */
    uint8_t light;         /* ui_t.light changed: use it, keep it */
    uint8_t opt;           /* ui_t.opt changed: use it, keep it */
    uint8_t light_test;    /* the LED's red, green, blue */
    uint8_t help;          /* ui_t.help changed: use it, keep it */
    uint8_t bare;          /* ui_t.bare changed: keep it */
    uint8_t backlight;     /* ui_t.backlight changed: use it, keep it */
    uint8_t night;         /* ui_t.night changed: use it, keep it */
    uint8_t bl_pwm;        /* ui_t.bl_pwm changed: use it, keep it */
    uint8_t alerts;        /* ui_t.alerts changed: keep it */
    uint8_t units;         /* ui_t.units changed: keep it */
    uint8_t names;         /* ui_t.names changed: keep it */
    uint8_t turns;         /* ui_t.turn_wx or turn_look changed: keep them */
    uint8_t screen_alarm;  /* ui_t.screen_alarm changed: keep it */
    uint8_t ships;         /* SET's SHIPS AT: ui_t.home_text is where, as for home. "": round home again */
    uint8_t dome_up;       /* SKY's dome turned: keep ui_t.dome_up */
    uint8_t desk_bare;     /* the big desk's HIDE PANELS: keep ui_t.big.bare */
    uint8_t desk_light;    /* the big desk's light, SET's DESK MAP: keep ui_t.big.look */
} ui_cmd_t;

#define TRAIL_GAP INT16_MIN       /* a trail point off the scope: the trail breaks there */

typedef struct {
    int16_t x, y;          /* where the plane is drawn now */
    int16_t vx, vy;        /* the end of its speed line, opt.vectors. the same as x, y: none */
    uint8_t alert;         /* opt.conflict: 1 + the index of the plane it is closing on, 0 none */
    uint8_t vis;           /* 1 inside the scope, 2 on the rim (outside the range) */
    int16_t lx, ly, lw;    /* its label, lw = 0: none */
    uint8_t tn;            /* its trail on the screen, 1/8 px, worked out once a frame: a strip */
    int16_t ty0, ty1;      /* only draws the pieces in it. ty0..ty1 the rows it covers */
    int16_t tx8[TRAIL_N], ty8[TRAIL_N];
} spot_t;

/* the OWLOS desktop (ui_desk.c): the board in the middle, its apps in tiles round it, the servers each one
 * lives on in its tile. every square touch board: the ones drawn whole by strips, and the 5", 7" and 10"
 * boards, the layout half as big again or more (GFX_SCALED), with or without the moving layer. and the 4.2"
 * e-paper, printed (ui_desk.c, its end): the dial goes from card to card, a press opens one. the round ones too, a
 * watch's face: the owl in the middle, three apps round it as a chronograph's dials. the 5.79" e-paper keeps the
 * radar as its first screen. the site's twin (web/) has the desk too, and opens on the radar: a board that has the
 * desk says which app it is on (OWLOS APP), and the twin goes there */
#define UI_DESK (RADAR_HAS_TOUCH || RADAR_DISPLAY == DISPLAY_EPD_400x300)
/* the square glass's desk: its windows, the way home in their corner and the panel a drawer at their side, and the
 * three apps laid out for them, SKY, SHIPS and WIFI SCAN (ui_dome.c, ui_sea.c, ui_air.c). the round glass has RADAR,
 * WEATHER and MAP, the looks it had already, and the way home in its row of buttons */
#define DESK_SQUARE (UI_DESK && !RADAR_ROUND)

#if RADAR_BIG
/* the big face's desk (ui_bigdesk.c): what it shows this frame, worked out once by bigdesk_frame, read by the strips. in
 * ui_t and not in the file's own: the boards with the moving layer draw the desk's background on the other core from
 * a copy of ui_t, while the next frame is worked out */
enum { BIGL_AUTO, BIGL_DAY, BIGL_EVENING, BIGL_NIGHT, BIGLS };   /* SET's DESK MAP: the light on the desk's own map */
#define BIG_NEAR  3
#define BIG_STARS 80
#define BIG_LINES 40
/* a ship's mark on the big desk, worked out once a second (ui_bigdesk.c ships_frame) for the background to draw */
typedef struct {
    float    x, y, a;              /* where on the glass; its bow there, radians from up, clockwise; -1: it says none */
    float    k;                    /* its size: 1 at home's distance over the picture, 1 on SHIPS' scope */
    uint8_t  col;                  /* 0 C_DIM, 1 C_LOW, 2 C_PRIM, 3 C_FOCUS as what it carries; 4 C_ALARM, a call for help */
    uint8_t  moving;
    uint8_t  sog;                  /* tenths of a knot, to 25.5: its wake over the picture */
} bigmark_t;
/* a plane on the desk's picture, worked out once a frame (ui_bigdesk.c planes_frame) for the moving layer's bands */
typedef struct {
    float    x, y, gx, gy;         /* on the glass, and the ground under it there, for its line down */
    float    ax[4], k;             /* its axes there, as the camera sees it (ui_bigdesk.c plane_axes); its size, 1 at home's distance */
    uint32_t col;                  /* its height's colour */
    int      lx, ly;               /* its words' box's corner, when they are shown */
    int      x0, x1, y0, y1;       /* the glass it touches, its words with it: its columns and its rows */
    uint8_t  kind, over, words_on; /* its silhouette; over the picture's ground: a line down; its words shown */
    char     words[24];
} bigplane_t;
#define BIG_CARD_ROWS 7                /* the owl's card's rows, as ui_desk.c's CARD_ROWS */
typedef struct {
    uint8_t  look;                 /* BIGL_*: SET's DESK MAP */
    uint8_t  sky;                  /* the clock is known, and so the sun, the moon and the stars */
    uint8_t  bars, blink, home_hint, map;   /* the WiFi's bars; the owl's eyes shut; still the first home; a map to show */
    float    el, az;               /* the sun from home, degrees, as DESK MAP has it (DAY its noon, NIGHT half past ten) */
    float    day, lamps, stars, glow, tw;   /* what it does to the desk: the day's look, the roads' lights, the stars, the low
                                       sun's warmth, the dusk's blue (as the site's map has them) */
    float    sky_el, sky_az, sky_day, sky_glow, sky_stars;   /* the real sun's, whatever DESK MAP says: SKY's dome */
    float    moon_el, moon_az, moon_ph;
    uint8_t  moon_lit;             /* percent */
    uint32_t pal[16], shore;       /* the map's kinds in this light (map.h M_*), and where the water meets the land */
    uint32_t sea_pal[16];          /* the same for SHIPS' map: its night roads amber, the desk's white */
    uint32_t edge, ring;           /* the glass's edges round the map, the rings round home */
    uint8_t  edge_a;               /* how much of the edge's colour at the corners */
    char     place[28];            /* home's town, or SET YOUR HOME */
    char     clock[16], date[16];
    char     words[2][16];         /* the version, the board: the time up and the bytes are ABOUT's */
    char     state[4][24];         /* each window's word beside its name: RADAR, WEATHER, SKY, SHIPS */
    uint32_t state_c[4];           /* in its source's colour */
    uint8_t  press;                /* 1 + the app under the finger (ui_desk.c A_*), 0 none */
    /* RADAR: the nearest three beside its scope */
    float    range;                /* km to its ring */
    uint8_t  nn;
    char     near_f[BIG_NEAR][12], near_d[BIG_NEAR][12];
    uint32_t near_c[BIG_NEAR];
    /* WEATHER: today round the dial, midnight at its foot */
    uint8_t  has_wx;
    int16_t  t10[24];              /* by the home's hour, INT16_MIN: not known */
    int16_t  lo10, hi10;
    uint8_t  lo_h, hi_h;
    float    rise_h, set_h, now_h; /* the sun up and down, and now, hours of the home's clock */
    uint8_t  cl[24], rain[24];     /* by the home's hour: the clouds, %, and the rain, tenths of a mm to 25.5 */
    int8_t   skye[72];             /* the sun's height round the dial, degrees, a third of an hour a piece from midnight */
    uint8_t  wx_kind;              /* the weather now (weather.h WX_*): its picture in the dial's middle */
    char     now_t[16], feels[16], wind[16], wind_k[12], pres[12], pres_k[8];
    /* SKY: the dome from below, north up and east on the left */
    char     sunset[12], sunrise[12], third_k[8], third_v[16];
    uint8_t  ns, nl;
    int16_t  sx[BIG_STARS], sy[BIG_STARS];   /* where each star up stands, 1/4096 of the dome's radius from its middle */
    uint8_t  sa[BIG_STARS];
    int16_t  lx[BIG_LINES][4];     /* the best known figures' lines, the same way */
    /* SHIPS: where it looks, and its scope's numbers: the ships out to the range, how many under way, the nearest */
    char     ships_at[24];
    uint8_t  ships_here;           /* its table answered round where it looks: the title says the place */
    uint8_t  nship, nmove;
    char     ship_d[12];
    /* the ships' marks, SHIPS' scope's and the picture's (the farthest first), worked out once a second and drawn with
     * the background: a ship moves a pixel in seconds. each band of the moving layer working them out again took 60% of
     * the 7"'s core, for the picture's (measured 2026-12-23) */
    uint8_t  nsm, npm;
    uint32_t ships_ms;             /* when: again a second later, or at once when the picture or the range is another */
    const void *ships_pic;
    float    ships_range;
    bigmark_t sm[SEA_MAX], pm[SEA_MAX];
    uint8_t  npl;                  /* the picture's planes the same way, the farthest first */
    bigplane_t pl[SKY_MAX];
    /* the owl's card, THIS BOARD (ui_desk.c card_of), while it is up: its rows for the moving layer. bare: the windows
     * put away from its key, the picture and the owl alone till the key brings them back (or the board starts again) */
    uint8_t  card_n, bare;
    char     card_k[BIG_CARD_ROWS][16], card_v[BIG_CARD_ROWS][28];
    uint32_t card_c[BIG_CARD_ROWS];
    /* the desk's picture (a test, firmware/main/deskpic.c): 256 colours 0x00RRGGBB, then BW * BH numbers into them, the
     * site's 3D map of home as the browser drew it. NULL: the desk's own map */
    const uint32_t *pic;
    const uint32_t *pic_pal;       /* its 256 colours as the desk shows them: pic's own, on the 7" in the board's colour */
    const uint32_t *frost;         /* the picture frosted (bigdesk_frost), what the windows' glass shows of it */
} bigdesk_t;

/* the big face's radar (ui_bigradar.c): the planes on its scope and their labels, placed once a frame by bigradar_frame for
 * the moving layer, and the order of the strips beside it, kept a while. in ui_t, as the desk's: the background is drawn
 * from a copy of it */
#define BIGR_SPOTS  24             /* the planes on the scope with a place worked out, the nearest */
#define BIGR_STRIPS 8
typedef struct {
    uint32_t icao;
    float    x, y, head;           /* where it is on the glass, which way its nose points there */
    int16_t  lx, ly, lw;           /* its label's box, lw 0: none, no room for it */
    uint8_t  i;                    /* its place in ui_t.snap this frame */
} bigspot_t;
typedef struct {                   /* the picked plane's instruments (ui_bigsix.c): what they show, eased as instruments follow */
    uint32_t icao, at;             /* whose, and when they were last eased (0: not yet) */
    float    ias, mach, alt, vs, hdg, pitch, roll, turn;
    uint32_t ball_at, card_at;     /* when the ball and the card were last made again: on the moving layer a while after */
} bigsix_t;
typedef struct {
    uint8_t   n;
    bigspot_t s[BIGR_SPOTS];
    uint8_t   nkeep;
    uint32_t  keep[SKY_MAX];       /* the strips' planes, the nearest first, sorted again every 3 s: rows that jump cannot be read */
    uint32_t  kept_at;
    uint32_t  turned_at;           /* when a finger last turned the compass: the moving layer has it a while after, until the
                                    * background has it again (0: never) */
    uint32_t  sel_icao, sel_at;    /* the plane picked, and when: the brackets close in on it from then */
    bigsix_t  six;
} bigradar_t;
/* its SHIPS (ui_bigsea.c): the strips' ships kept a while, as the radar's planes; the ships' places on the scope are
 * worked out once a frame for the moving layer, and kept with it */
typedef struct {
    uint8_t   nkeep;
    uint32_t  keep[SEA_MAX];       /* the strips' ships by their MMSI, the nearest first, sorted again every 3 s */
    uint32_t  kept_at;
    uint32_t  turned_at;           /* when a finger last turned the compass, as the radar's */
} bigsea_t;
#endif

/* a ship on the scope this frame (ui_sea.c), the desk boards' SHIPS */
typedef struct {
    int16_t x, y;          /* where it is drawn now */
    int16_t vx, vy;        /* the end of its speed line: the same as x, y none */
    int16_t lx, ly, lw;    /* its label, lw = 0: none */
    uint8_t vis;           /* 1 inside the scope, 0 not drawn */
} sea_spot_t;

typedef struct {
    uint32_t now, boot;    /* boot: when ui_init ran */
    sky_t    snap;         /* copy of the sky for this frame */
    fr_cfg_t cfg;
    scope_opt_t opt;
    net_t    net;
    int      view, theme;
    uint32_t sel;          /* the picked plane's address, 0 none */
    /* the picked plane followed past the rim: the scope's middle is round it (ui_follow says where; the firmware moves
     * the sky's home there and asks round it, the twin hears it from the board). 0: the middle is home */
    uint8_t  fol_on;
    float    fol_lat, fol_lon;
    uint8_t  picked;       /* a pick by a hand (a tap, a row, a key), counted: the same plane again too. the firmware tells
                            * a person's pick from the one its watch list made (follow in main.c) */
    spot_t   spot[SKY_MAX];
    uint8_t  order[SKY_MAX];   /* nearest first */
    int      n_order;
    float    beam;         /* the sweep, degrees */
    int      list_scroll, setup_scroll;
    int      setup_tab;    /* SET's tab: how it looks, what it shows and where from, the LED */
    int      setup_pick;   /* the big face's SET (0.19): the row its window shows, ui_pages.c S_* */
    /* touch */
    int      t_down, t_x0, t_y0, t_x, t_y, t_moved, t_long, t_ns, t_hit, t_reps, t_rpt, t_scroll0;
    uint32_t t_since, t_rep;
    int      t_far;        /* readings in a row the finger was past the slop: a drag starts at the second */
    uint32_t t_flash;      /* the desk boards: a tap too quick for any frame to show it pressed shows t_hit after, till then */
    int      t_turn;       /* the finger turns the map (1, on the rim) or zooms it (2, inside) */
    uint8_t  t_panel;      /* 1 + whether the panel was shown when that began: the scope stays put under the finger, 0 none */
    float    t_a0, t_r0, t_up0, t_range0;
    int16_t  t_sx[16], t_sy[16];
    /* (chipguyhere) momentum: a list let go while it moves goes on by itself, slowing (ui_frame steps it) */
    uint8_t  fling;        /* 1 while the list coasts */
    uint8_t  t_caught;     /* this press stopped a coasting list: it is not a tap, a long press or a repeat */
    int16_t  fl_y;         /* while dragging: the finger's last y that moved */
    uint32_t fl_at;        /* while dragging: when it moved; while coasting: the last step */
    float    fl_v;         /* the scroll's speed, layout pixels a ms (+: further down the list) */
    float    fl_pos;       /* while coasting: the scroll, unrounded */
    /* touch alignment */
    touch_cal_t cal;
    int      cal_step;
    float    cal_raw[5][2];
    int16_t  cal_sx[48], cal_sy[48];
    int      cal_n;
    float    cal_err;
    int      cal_wait;
    uint32_t cal_ask;      /* the big face's ALIGN asked then, 0 not asked (ui_pages.c touch_asked) */
    int      cal_back;     /* the view the alignment goes back to: SET when it came from there */
    uint32_t toast_until;
    char     toast[40];
    uint32_t menu_until;   /* round glass: the HUE LIST SET row shows till then */
    uint8_t  panel_open;   /* the square map: the panel slid in over it (the three dots) */
    uint32_t close_until;  /* the desk boards: the panel's close shows beside the way home till then, after a tap on the panel */
    uint8_t  bare;         /* the radar without its panel, the scope in the middle (its three dots). the firmware keeps it */
    uint8_t  backlight;    /* the screen's light, a step of UI_BACKLIGHTS, 0 the brightest. SET's BACKLIGHT, the firmware keeps it */
    uint8_t  night;        /* SET's NIGHT: 0 off, else the step the light goes down to while the sun is down at home */
    uint8_t  bl_pwm;       /* SET's DIMMING, the Waveshare 7's mod: the light dims by PWM on GPIO 6 (config.h RADAR_BL_GPIO6) */
#if RADAR_DIM_PICTURE
    uint16_t dim_k;        /* else the picture is drawn darker, k of 256 (gfx.h gfx_k). here a page sees that it changed */
#endif
    /* the WiFi page and its keyboard. the keyboard types the home and the watch list too */
    int      wifi_scroll;
    char     wifi_ssid[33];
    char     wifi_pass[65];    /* while it is typed. ui_cmd_t.wifi hands it over */
    char     home_text[64];    /* a town, a postcode or "lat lon". ui_cmd_t.home hands it over */
    char     watch_text[WATCH_TEXT];   /* the watch list being typed. ui_cmd_t.watch hands it over */
    uint8_t  kb_mode;          /* KB_PASS, KB_HOME, KB_WATCH, KB_SHIPS: what the keyboard types */
    uint8_t  kb_back;          /* it was opened from the tube's SET (the end of ui_pages.c): put away, it goes back to that window */
    watchlist_t watch;         /* the firmware's list, copied in like net: for SET */
    light_cfg_t light;         /* what lights the LED on the back (core/light.h), SET's LED rows */
    uint8_t  help;             /* counted on the site's map of boards: 0 never asked, 1 yes, 2 no. SET's COUNT ME */
    char     newest[12];       /* the version the site has, "": not heard yet. the firmware copies it in like net */
    int      about_back;       /* the view ABOUT goes back to */
    uint8_t  kb_page;          /* 0 small letters, 1 capitals, 2 signs */
    uint8_t  kb_show;          /* the password in clear, not dots */
    uint32_t kb_typed;         /* when the last letter came: it shows a moment before it turns to a dot */
    const map_t *map;      /* the ground under the scope, NULL: none */
    const weather_t *wx;   /* the forecast for the WEATHER look, NULL: none yet */
#if UI_DESK
    /* the desk's SHIPS (ui_sea.c): the radar's scope with the ships round home on it in place of the planes */
    const sea_t *sea;      /* the ships, NULL: none yet. the firmware hands them over like wx */
    uint8_t  sea_on;       /* the scope shows the ships */
#if RADAR_TUBE
    uint8_t  tube;         /* the scope is the firmware's tube.c: nothing of it is worked out here */
    const weather_t *sea_wx;   /* SHIPS at a point of its own: the forecast there, NULL: none yet */
#endif
    uint32_t sea_sel;      /* the picked ship's MMSI, 0 none */
    uint16_t dome_sel;     /* the desk's SKY: the picked one, 1 + AST_*, or a star, 1 + AST_N + its number in STAR. 0 none */
    int16_t  dome_up;      /* and the compass direction at the top of its dome, 0..359, 0 north: a finger on the dome
                              turns it. the firmware keeps it */
    uint8_t  dome_page;    /* and its panel: 0 what is up now, 1 the sun's day, 2 the moon's */
#if RADAR_ROUND
    uint8_t  dome_card;    /* the round glass has no panel: its page shown as a card under the middle, 0 not */
#endif
    const air_t *air;      /* the desk's WIFI SCAN: what the radio has heard, NULL while it is not on the screen */
    uint16_t air_sel;      /* the picked network, its air_net_t.id. 0 none */
    uint8_t  air_page;     /* AIRP_* */
    uint8_t  air_find;     /* the picked one is looked for: how loud it is, big, all over the page */
    uint8_t  air_ch;       /* WAVES: the channel a finger asked about, 0 none */
    int      air_scroll;   /* LIST: this many pixels down */
    uint8_t  map_light;    /* the desk's MAP light (the CLASSIC look) or dark (the MAP look): the last of the two shown,
                              what the MAP tile opens. the firmware keeps it */
    uint8_t  map_ships;    /* and what stands on it: 0 the planes, the ships faint under them, 1 the ships, the planes under
                              (sea_on on the map's look). its button turns it, the MAP tile opens it. the firmware keeps it */
    sea_spot_t sea_spot[SEA_MAX];  /* on RADAR and MAP the same, for the ships standing faint under the planes */
    uint8_t  sea_order[SEA_MAX];   /* nearest first, the ships before the buoys */
    int      sea_n;
    sea_at_t sea_at;       /* where SHIPS looks: home, or its own point. the firmware keeps it */
    int16_t  ghost_x[SKY_MAX], ghost_y[SKY_MAX];   /* SHIPS round home: each plane standing faint under the ships,
                                                      ghost_x INT16_MIN: not on the scope */
#endif
    uint8_t  wx_page;      /* the WEATHER look's page shown, WXP_*: the dial each time the look comes */
    uint8_t  alerts;      /* the weather's warnings shown on every look, 1 << WXA_* (weather.h): SET's DATA tab,
                              all of them at first. the firmware keeps it */
    wx_units_t units;      /* the weather's units, SET's UNITS tab: 0 each home's country's own. the firmware keeps it */
    uint8_t  names;        /* NAMES_*: the map's names on the dark looks, SET's MAP NAMES. the firmware keeps it */
    uint8_t  turn_wx, turn_look;   /* SET's WEATHER FOR and LOOK FOR, minutes, 0 off (the weather's). the firmware keeps them */
    uint8_t  turn_back;    /* ui_turn: the look the weather goes back to, the last one that was not the weather */
    uint8_t  turn_was;     /* the look it counts for: another one, by any hand, starts the count again */
    uint32_t turn_at;      /* when the count started, 0: start it again */
    char     home_cc[3];   /* home's country, its two small letters, "" not known: the firmware copies it in like net */
    wx_alert_t alert;      /* the warnings now: ui_frame works them out of wx each frame */
    uint8_t  alert_was[WXA_KINDS];   /* their levels the frame before */
    uint8_t  alert_new;    /* the kinds that came or got worse this frame (1 << WXA_*): the firmware lights the LED */
    /* the LED's events on the screen too (an owner's idea: the CYDs' LED is on the back, out of sight). the look's
     * button lights in the event's colour, the round glass's rim; paper and the site's radar show none */
    uint8_t  started;      /* the first UI_SCREEN_PICK_MS after power on are over, latched by ui_frame: tested as
                              now < 8000 they came back with the ms clock's wrap every 49.7 days, BOOT then
                              switched and kept another LCD profile (the 2026-11-27 review) */
    uint8_t  screen_alarm; /* SET's ON SCREEN, 1 at first. the firmware keeps it */
    uint8_t  alarm;        /* what lights now: LIGHT_* + 1, in the lit part of its blink; 0 none. ui_alarm, each frame */
    uint8_t  alarm_lit;    /* the tube's lamp: LIGHT_* + 1 while it lasts, steady; 0 none. the firmware, each frame */
    uint32_t prof[6];      /* us spent a layer, summed till the firmware logs them: background, disc,
                              compass, planes, panel, the rest */
    uint8_t  key_last;     /* the e-paper's key pressed (KEY_*) and when, till ui_key takes it: its third of */
    uint32_t key_at;       /* the keys' strip prints black (ui_paper.c), 0 none */
    /* the e-paper's dial and MENU gathered (ui_key_pend): what they ask for, shown in their third of the strip,
     * taken after PEND_MS of quiet. kind 0: nothing gathered */
    uint8_t  pend_kind, pend_key, pend_page, pend_look;
    float    pend_range;
    uint32_t pend_at;
    /* the OWLOS desktop (ui_desk.c): what moves on it, each for something that happened */
    struct {
        uint32_t shown;            /* when it came up: the first sweep of the beam from here. 0: not yet */
        uint32_t trans_at;         /* an app opening, its tile still to be shown pressed, or the desk just back: since. 0 none */
        int8_t   trans_app;        /* the app, -1 the desk just back */
        uint8_t  ret;              /* a page opened from the desk goes back to it, not to the radar (2); SET from the big SKY to it (3) */
        uint8_t  card;             /* a card over it: 0 none, else DESK_CARD_* (ui_desk.c) */
        uint8_t  card_i;           /* which plane, source */
        uint8_t  focus;            /* the e-paper: the card its dial is on (ui_desk.c A_*) */
        uint8_t  demo_home;        /* the page's demo, no board (web/twin.c): its home is no one's, so no SET YOUR HOME */
        uint32_t card_icao;
        uint32_t asked[NSRCS], at[NSRCS];   /* the last seen, to see a question go and an answer come */
        struct { uint8_t line; int8_t dir; uint32_t t0; } pulse[8];   /* a dash along a line: out 1, back -1, failed 0. t0 0: free */
        uint32_t lit_app[6], lit_hub, lit_planes;   /* when it last got something: it glows a moment */
        float    ex, ey;           /* the owl's eyes, where they look now */
        float    etx, ety;         /* and where they turn to, till look_until */
        uint32_t look_until, blink_at;
    } desk;
#if RADAR_BIG
    bigdesk_t big;                 /* the big face's desk. its map is ui_t.map, made for it while it is up (bigdesk_ground) */
    bigradar_t bigr;               /* and its radar */
    bigsea_t bigs;                 /* and its SHIPS */
#endif
} ui_t;

/* a deadline in the 32-bit milliseconds still ahead. 0 is none: ui_frame lets a passed one go at once,
 * or 24.8 days on the clock would wrap round to it and read it as ahead again, a toast back for good */
static inline int ui_until(uint32_t until, uint32_t now) { return until && (int32_t)(until - now) > 0; }

/* the screen's light in SET's BACKLIGHT steps, as a percent: the firmware turns the glass to it where
 * it can (config.h RADAR_HAS_DIM). each step about half the one before, which the eye sees as even.
 * 5 and 2 at the end for a dark room (issue #15: 10% at night still too bright): new steps go at the
 * end, a step kept in flash stays the same light. a board whose light goes out under a step keeps its own floor in
 * its driver: the Waveshare 7's goes out at 1% and 2%, lcd_wave7.c BL_LOWEST */
#define UI_BACKLIGHTS 6
static inline int ui_backlight_pct(int step)
{
    static const uint8_t PCT[UI_BACKLIGHTS] = { 100, 50, 25, 10, 5, 2 };
    return PCT[step >= 0 && step < UI_BACKLIGHTS ? step : 0];
}

int  ui_init(ui_t *u, uint32_t now);
void ui_set_cfg(ui_t *u, const fr_cfg_t *c);
// copy the sky and the net state into u->snap / u->net before this
void ui_frame(ui_t *u, uint32_t now);
void ui_strip(ui_t *u, canvas_t *cv);
#if RADAR_OVERLAY
/* (chipguyhere) which rectangles of the page can differ between the states a and b (layout pixels,
 * x1 / y1 not included; ui_wifi.c): how many were put in r[] (max at least 8), 0 none, -1 all of it */
typedef struct { int16_t x0, y0, x1, y1; } ui_rect_t;
int ui_dirty_rects(const ui_t *a, const ui_t *b, ui_rect_t *r, int max);
/* (chipguyhere) a page that scrolls (the plane list, the setup, the networks): its viewport (layout rows
 * y0 .. y1 - 1, what gfx_sub clips its rows to), where it is scrolled to, how far it goes, and columns inside
 * the viewport that do not scroll with it (the setup's scroll bar, bx0 .. bx1 - 1; none if equal). 0: this
 * page does not scroll, or it all fits. ui_scrolled: the same page drawn scrolled to s (a copy of the ui) */
typedef struct { int y0, y1, scroll, max, bx0, bx1; } ui_scroll_t;
int  ui_scroll_info(const ui_t *u, ui_scroll_t *s);
void ui_scrolled(ui_t *u, int s);
/* (chipguyhere) what the page shows pressed under the finger (a button, a row), 0 nothing: the scope
 * under a finger is not a press (it turns or zooms) */
int  ui_pressed(const ui_t *u);
#if RADAR_BIG
int  ui_set_live(const ui_t *u);       // SET is up with the small radar in its window, its beam turning (ui_pages.c)
int  ui_set_owl(const ui_t *u);        // or with the owl, in the colour of the alarm that lights now
#endif
#endif
#if RADAR_OVERLAY
/* the boards that put the moving things over the frame as the panel is fed (config.h): ui_strip
 * draws the layer the canvas says (canvas_t.layer). BG leaves out the planes, the sweep and the compass
 * ring; ui_top_strip draws just those on a canvas of nothing (gfx.h GFX_ALPHA). a field of the canvas,
 * not a global: the two layers are drawn on different cores at once */
enum { UI_LAYER_ALL, UI_LAYER_BG, UI_LAYER_TOP };
void ui_top_strip(ui_t *u, canvas_t *cv);
/* what the display driver needs to add the sweep itself, in the glass's pixels, and where the
 * moving layer stops on the right (the square map's panel slides in over it) */
typedef struct {
    int      beam;          /* the sweep turns: the radar look on the main page */
    int      cx, cy, r;     /* its middle and the range ring's radius */
    uint32_t prim, focus;   /* the theme's colours for its trail and its edge, 0x00RRGGBB */
    uint32_t turn_ms;       /* once round in this */
    int      bright;        /* the big face's SWEEP: 1 MEDIUM, 2 CLASSIC, the trail and the edge brighter (0.19). 0 as before */
    int      clip_x;        /* the layer is cut off from here rightwards */
    int      any;           /* 0: nothing moves on this page */
    int      holes;         /* popups over the scope (the DEMO card, a toast, the update note): nothing moving shows */
    int      hx0[4], hy0[4], hx1[4], hy1[4];   /* in them, glass pixels, x1 and y1 past the end */
    int      x0, y0, x1, y1;   /* where it can be, glass pixels, x1 and y1 past the end: no need to look elsewhere */
    int      ring_only;     /* a finger turns the compass: the layer is the ring alone, made every frame */
    int      fade;          /* the big face's SWEEP MEDIUM and CLASSIC: the scope faint away from the beam, lit as it passes:
                             * (8 - fade) / 8 of its light there (ovl_beam_t's). 0: never faint */
    uint32_t glass;         /* what it fades towards: the scope's glass, 0x00RRGGBB */
    int      floor;         /* and a floor over it: what is faint goes out first (ovl_beam_t's). 0: none */
} ui_top_t;
void ui_top_info(const ui_t *u, ui_top_t *t);
#endif
#if RADAR_BIG
/* the big face's desk has a map of home under it all, the whole glass at the tiles' own size of zoom 12, home under the
 * owl: what the firmware plans ui_t.map as while the desk is up (ui_bigdesk.c) */
void bigdesk_ground(const fr_cfg_t *c, float *kpx, int *w, int *h);
/* the desk's picture under it all in place of its map (bigdesk_t.pic), or NULL for the map again; kept, not copied.
 * bigdesk_fits: whether a picture w x h is this glass's size */
/* the desk's picture and its frost, made for home at lat, lon: shown only while home is that one. NULL: none. day: the
 * site drew it by day: its own colours, under darker glass; else the night's, on the 7" in the board's colour */
void bigdesk_picture(const uint32_t *pic, const uint32_t *frost, float lat, float lon, int day);
/* the picture as the windows' glass shows it, frosted: an eighth of it each way, a cell the mean of its 8 x 8,
 * softened twice more. bigdesk_frost makes it from the picture into room for bigdesk_frost_size() colours, once a
 * picture, before both are handed to bigdesk_picture */
int  bigdesk_frost_size(void);
void bigdesk_frost(const uint32_t *pic, uint32_t *frost);
int bigdesk_fits(int w, int h);
void bigdesk_thumb_give(void);                         /* SET's small picture of it: its memory given back (the 7"'s tube) */
#endif
#if RADAR_BIG || RADAR_DESK3D
/* the camera the picture was drawn with, the browser's three.js (deskpic.c), so the planes stand on it where they are: a
 * point of the scene, x km east and z km south of home, y up in the site's heights (site/map/js/map.js shown), goes
 * onto the glass by m. under the planes the ground's heights, a grid round home. NULL: no planes on the picture */
#define BIGCAM_N 97                 /* some 1 km a step at the site's zoom 11: an island's hill hides the ships behind it */
typedef struct {
    float   m[16];                  /* projection times view, column by column as three.js keeps it */
    float   x0, z0, step;           /* the grid's first point and its step, in the scene's units */
    float   per_km;                 /* the scene's units a km: the site's perKm, 1 at zoom 13 (its map.js) */
    int     n;                      /* n x n points, n at most BIGCAM_N */
    int16_t y[BIGCAM_N * BIGCAM_N]; /* the ground there, thousandths of the scene's unit, row by row from z0 */
} bigcam_t;
#endif
#if RADAR_DESK3D
/* the small boards' desk picture (ui_smalldesk.c): the site's, as it lies packed in the flash (firmware/main/
 * deskpic_small.c) or as the twin has it. nothing of it is copied: what it points to stays while it is up */
typedef struct {
    void  (*colours)(uint32_t pal[256]);           /* its colours, 0x00RRGGBB, those past its last 0 */
    int   (*block)(int b, uint8_t *to);            /* its pixels' numbers from b * 4096 on, row by row, 4096 of them (the
                                                      last block fewer) into to. 0: it does not unpack. both cores ask */
    float   lat, lon;                              /* the home it was made for: shown only while home is that one */
    int     day;                                   /* drawn by day: its own colours, under darker glass */
    float   m[16], x0, z0, step, per_km;           /* the camera and its ground, as bigcam_t's */
    int     n;                                     /* 0: its camera has not come, no planes on it */
    const int16_t *y;
} smallpic_t;
void smalldesk_picture(const smallpic_t *p);       /* under the desk from now on, NULL: the desk's own floor. kept, not copied */
int  smalldesk_pictured(const ui_t *u);            /* 1: a picture of this home is under it */
#endif
#if RADAR_BIG
void bigdesk_camera(const bigcam_t *cam);
/* a test's: 1 the picture's planes on the background as well, where a shot of the glass has them (OWLOS DESKPIC SHOTS) */
void bigdesk_planes_shot(int on);
#endif

void ui_touch(ui_t *u, int down, int x, int y, int rx, int ry, uint32_t now, ui_cmd_t *cmd);
void ui_button(ui_t *u, int ev, ui_cmd_t *cmd);     /* BOOT: 1 short, 2 long */
/* the keys of the e-paper boards (firmware/main/keys.c): the dial up, down and pressed, MENU and EXIT */
enum { KEY_NONE, KEY_UP, KEY_DOWN, KEY_OK, KEY_OK_LONG, KEY_MENU, KEY_MENU_LONG, KEY_BACK };
void ui_key(ui_t *u, int key, ui_cmd_t *cmd);
/* paper: a key pressed, not yet taken: its third of the keys' strip prints black in the next picture, then the
 * firmware gives it to ui_key and prints the screen whole (main.c) */
void ui_key_wait(ui_t *u, int key);
/* paper: the dial (the range, or the weather's page), MENU and EXIT (the look after, the look before) are not taken
 * at once: each press moves what is asked for, its third of the strip says it, and after PEND_MS with no press the
 * firmware takes it, one print for them all ("stopped for two seconds, it is applied"); asked back to where it was,
 * nothing. ui_key_pend: 1 gathered (a different kind before it taken first, into cmd), 0 a key for ui_key_wait.
 * ui_pend_take: 1 it changed the screen */
enum { PEND_NONE, PEND_RANGE, PEND_PAGE, PEND_LOOK };
#define PEND_MS 2000u
int  ui_key_pend(ui_t *u, int key, uint32_t now, ui_cmd_t *cmd);
int  ui_pend_take(ui_t *u, ui_cmd_t *cmd);
/* the picked plane followed: where the scope's middle should be now. 0: home (none picked, or the demo sky). 1: lat lon,
 * the middle it has while the plane is within 0.9 of the range of it, at the edge; past that half the range ahead of
 * the plane along its track, so a board's map (slow to make) is made again only every few minutes */
int  ui_follow(const ui_t *u, uint32_t now, float *lat, float *lon);
/* SET's WEATHER FOR and LOOK FOR: the weather and the person's own look take turns. once a frame, after the
 * finger, BOOT and the keys; busy: one of them came this frame. 1: it turned the look (cmd->cfg says so too) */
int  ui_turn(ui_t *u, uint32_t now, int busy, ui_cmd_t *cmd);
/* the next step of WEATHER FOR (wx 1) or LOOK FOR (wx 0) from minutes m, dir -1 or 1, held at the ends;
 * dir 0: m itself if it is a step, -1 if not */
int  ui_turn_step(int m, int dir, int wx);
/* the firmware's, each frame: the event the LED shows (light_shown, -1 none). ON SCREEN off, paper or the site's
 * radar: nothing lights */
void ui_alarm(ui_t *u, int ev);
static inline int ui_pend_due(const ui_t *u, uint32_t now) { return u->pend_kind && now - u->pend_at >= PEND_MS; }
void ui_start_calibration(ui_t *u);
/* the app on the screen, for the site's twin to show the same one: the board says it (OWLOS APP, main.c), the twin
 * follows (web/twin.c), and a tap on the twin opens it on the board too. the desk boards only (UI_DESK, ui_desk.c) */
#define UI_APPS 6                                   /* RADAR, SKY, WEATHER, SHIPS, SCAN, MAP: ui_desk.c's A_* */
int  ui_app_now(const ui_t *u);                     /* -1 the desk, 0.. an app, UI_APPS none of them (a settings page) */
const char *ui_app_word(int app);                   /* DESK, RADAR, SKY, WEATHER, SHIPS, SCAN, MAP; "" none */
int  ui_app_of(const char *word, int len);          /* back from the word, UI_APPS: not one */
/* WIFI SCAN's page (AIRP_*), the network picked on it (0 none), looked for or not, WAVES' channel (0 none): the board and the
 * site's twin keep them the same (OWLOS AIR AT) */
typedef struct { uint16_t page, find, ch, id; } air_at_t;
air_at_t air_at(const ui_t *u);
void air_at_go(ui_t *u, const air_at_t *at);
void ui_app_go(ui_t *u, ui_cmd_t *cmd, int app);    /* the desk or an app, as a tap on its tile. there already: nothing */
/* where the board starts: the app it was on (issue #21, and the desk's rule from its first day: the radar picked, the
 * board restarted, the radar again). 0 the desk, 1 + the app, START_PANEL added while its panel is out (the nearest
 * planes beside the scope, the list people call it); -1 when there is nothing to keep (SET, ABOUT, the WiFi pages,
 * the crosses, an app opening). the firmware keeps it once it settles and gives it back at power on. a board on its
 * first home starts on the desk, where SET YOUR HOME is */
#define START_PANEL 0x80
int  ui_start_now(const ui_t *u);
void ui_start_at(ui_t *u, ui_cmd_t *cmd, int start);
void ui_set_theme(ui_t *u, int theme);
void touch_apply(const touch_cal_t *c, int rx, int ry, int *x, int *y);

/* the ground the screen wants for these settings (map.h): its size in texels, whether only the
 * disc of it, texels a km */
void  ui_ground_size(const fr_cfg_t *c, int *w, int *h, int *disc);
float ui_ground_kpx(const fr_cfg_t *c);
#if RADAR_TUBE
void  ui_ground_middle(const ui_t *u, float *lat, float *lon);     /* what the map on the screen lies round */
#endif

/* boards sold with different screens (the 2.8" CYD): the firmware sets the one it started,
 * the screen then says in the first seconds and on the touch alignment page that BOOT picks
 * the next one. NULL where there is only one */
extern const char *ui_screen_name;
/* a microsecond clock for prof[], set by the firmware. NULL: nothing is timed */
extern uint32_t (*ui_clock_us)(void);
/* this firmware's version, the first "## " line of CHANGES.md, set by the firmware. NULL: none */
extern const char *ui_version;
extern int ui_beta;                                  /* a beta build ("(beta)" on that line): ABOUT says BETA */
int ui_version_cmp(const char *a, const char *b);   /* <0 a is older, 0 the same, >0 newer: 0.9 < 0.10 */
int ui_update(const ui_t *u);                       /* the site has a newer one than this */
#define UI_SCREEN_PICK_MS 8000u            /* BOOT picks the screen this long after power on */
