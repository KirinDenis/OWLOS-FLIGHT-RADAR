// ui internals, shared by ui.c, ui_scope.c and ui_pages.c
#pragma once
#include "ui.h"
#include "font.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* --- themes: the WiFi radar's five. every colour has one meaning, the same in all five ---
 * prim   the instrument: rings, rim, the high middle of the sky
 * quiet  the instrument, quieter: ticks, grid, frames
 * focus  what you read first: north, the picked plane, the highest planes (cruise)
 * dim    secondary text, planes on the ground
 * low    planes under 10 000 ft: climbing out, coming in to land
 * alarm  emergency squawks (7500 7600 7700) and errors
 * home   the pin on home, and nothing else: so it differs from theme to theme */
typedef struct {
    const char *name;
    uint32_t bg0, bg1, glass, panel;
    uint32_t prim, quiet, focus, dim;
    uint32_t low, alarm, home;
} theme_t;

extern const theme_t UI_THEME[UI_THEMES];
extern const theme_t *TH;
extern uint8_t FRAMES_PLAIN;   /* SET's FRAMES PLAIN this frame (scope_opt_t frames): the buttons and corners in thin lines */

#define C_BG0    (TH->bg0)
#define C_BG1    (TH->bg1)
#define C_GLASS  (TH->glass)
#define C_PANEL  (TH->panel)
#define C_PRIM   (TH->prim)
#define C_QUIET  (TH->quiet)
#define C_FOCUS  (TH->focus)
#define C_DIM    (TH->dim)
#define C_LOW    (TH->low)
#define C_ALARM  (TH->alarm)
#define C_HOME   (TH->home)

/* the site's palette (site/stats.js CHIP_COLOUR) fitted to the board, the same on every theme: each hue the site's,
 * all of one lightness (OKLCH L 0.75, a little under the themes' own colours, so no accent outshines the writing),
 * the site's chroma as far as sRGB holds it. the site's pink is a red here and its amber nearer gold: at one
 * lightness pink and red were one colour, and amber and red near it. every pair 16 or more apart (OKLab x 100),
 * each 8.4:1 or more on the themes' grounds. the accents of SET's icons, its + and -, a switch that is on */
#define P_BLUE   RGB(64, 188, 242)
#define P_AMBER  RGB(221, 163, 3)
#define P_GREEN  RGB(68, 203, 120)
#define P_VIOLET RGB(186, 151, 255)
#define P_RED    RGB(255, 130, 136)

/* --- layout: the scope on the left, the panel on the right, like the WiFi radar, sized from the
 * screen. 320x240: scope at 114,120 r 108, panel at 228, 91 wide. 480x320: 154,160 r 148, panel
 * at 308, 171 wide. the round glass has no room for a panel: the scope is all of it --- */
#if RADAR_ROUND
#define SR       (GFX_W / 2 - 12)
#define SCX      (GFX_W / 2)
#define PX       GFX_W        /* no panel */
#define PW       0
#else
#define SR       (GFX_H / 2 - 12) /* the rim: ticks go in from it */
#define SCX      (SR + 6)
#define PX       (2 * SCX)    /* panel */
#if RADAR_EPAPER && UI_DESK
/* the 4.2" e-paper with the desk: SKY's and WIFI SCAN's colour pages, printed in greys, stop short of the keys' strip */
#define PW       (GFX_W - PX - 1 - PAPER_KEYS_W)
#else
#define PW       (GFX_W - PX - 1)
#endif
#endif
#define SCY      (GFX_H / 2)
#define RL       (SR - 12)    /* the compass letters and numbers, in the band between rim and ring */
#define PR       (SR - 20)    /* the range ring: range_km lands here */
#define RQ       (SR + 6)     /* the disc and its glow fit in this radius */
/* the same on the glass (config.h), for what is drawn pixel by pixel there: the disc, the map */
#define G_SR     GFX_Z(SR)
#define G_PR     GFX_Z(PR)
#define G_RQ     GFX_Z(RQ)
#define G_SCX    GFX_Z(SCX)
#define G_SCY    GFX_Z(SCY)
#define TX       (PX + 6)
#define TX2      (PX + PW - 5)
#define BTN_Y    (GFX_H - 38)
#define BTN_H    32
/* a glass under 200 rows: the 1.9" HW-656's 170. no touch there, so the weather's panel has no buttons and its
 * rows go down to the foot (ui_weather.c) */
#define GLASS_SHORT (GFX_H < 200)
#define BTN_W    ((PW - 13) / 3)
/* the panel's buttons on the desk boards with no plane picked: two, LIST and SET, as wide as the three together.
 * the colours went to SET and to the desk's owl */
#define BTN2_W   ((3 * BTN_W + 3) / 2)
/* the look's button: top right of the scope, or of the square map. with touch an arrow at each end, each half a
 * way round the looks (ui.c look_button): 14 wider, to the left, so the seven-letter names keep their size. the
 * scaled screens write the name in a smooth font whose letters stand wider than the pixel font's: 18 there */
#define LOOK_ARROW (RADAR_HAS_TOUCH ? (GFX_SCALED ? 9 : 7) : 0)
#define LOOK_W   (62 + 2 * LOOK_ARROW)
#define LOOK_H   20
#define LOOK_Y   2
#define DOTS_W   24           /* three dots, the panel in and out: the square map's, the radar's on a wide panel */
/* the panel's letters go with its width, not with one board or another: the 2.8"'s 91 pixels take the
 * small ones, the wide panels (the 3.5" and the RPi LCD, the 4.3", the 5" and 7", the Tab5: 171 to 260)
 * the next size up and more in a row. its rows go with the height too (ui_scope.c) */
#define PANEL_WIDE (PW >= 150)

/* setup and list: the whole screen. on the round glass the corners are not there, so the pages
 * keep to the square inside the circle (PG_L..PG_R), rows are shorter and say less */
#if RADAR_ROUND
#define HEAD_H   38           /* the title sits low, where the glass is wide enough */
#define PG_L     36
#define PG_R     (GFX_W - 36)
#define ROW_H    32
#define LIST_Y0  (HEAD_H + 2)
#define LIST_Y1  (GFX_H - 44)
#define BAR_Y    (GFX_H - 42)
#define BAR_H    24
#define BAR_L    64
#define BAR_R    (GFX_W - 64)
#else
#define HEAD_H   18
#define PG_L     0
#define PG_R     GFX_W
#define ROW_H    40
#define LIST_Y0  (HEAD_H + 2)
#define LIST_Y1  (GFX_H - 38)
#define BAR_Y    (GFX_H - 34)
#define BAR_H    31
#define BAR_L    0
#define BAR_R    GFX_W
#endif
#define LIST_ROW 22
#define LIST_HEAD (RADAR_ROUND ? 0 : 14)   /* the list's column names over its rows: its rows start under them */

enum {
    HIT_NONE, HIT_SCOPE, HIT_ROWNEAR, HIT_PANEL, HIT_LOOK, HIT_DOTS,
    HIT_WIFI,                      /* the demo card's SET UP WIFI */
    HIT_NEWS,                      /* the note that the site has a newer version: ABOUT */
    HIT_GEAR,                      /* the radar's options */
    HIT_ALERT,                     /* a weather warning's chip: the WEATHER look */
    HIT_BTN = 10,                  /* + panel button index */
    HIT_BAR = 20,                  /* + bottom bar button index */
    HIT_WXPAGE = 30,               /* the WEATHER look's dial or graph: its next page */
    HIT_LOOK_BACK = 31,            /* the look's button, its left half: the look before. HIT_LOOK, the right half: the next */
    HIT_ROW = 40,                  /* + list row */
    HIT_SDEC = 100, HIT_SINC = 172, HIT_SBTN = 244,  /* setup rows: 72 at most (S_ROWS, ui_pages.c) */
    HIT_NET = 316,                 /* + a network on the WiFi page */
    HIT_KEY = 340                  /* + a key of the keyboard, 40 of them: under HIT_DESK */
};

// which of the panel's buttons x is on: of two (BTN2_W), the second and third's numbers; or of three
static inline int btn_hit(int x, int two)
{
    const int b = (x - (TX - 3)) / ((two ? BTN2_W : BTN_W) + 3);
    return b >= 0 && b < 3 - two ? HIT_BTN + b + two : HIT_NONE;
}

/* the WiFi page with its keyboard: square screens with touch. the round glass is too small for
 * a keyboard and the RPi LCD has no touch: the site sends the WiFi there */
#ifndef RADAR_WEB
#define RADAR_WEB 0                                    /* web/: the screen in a page, the board has the WiFi */
#endif
#if RADAR_WEB && RADAR_EPAPER
/* what the board's keys mean now, as the strip at the glass's edge says it: 0 MENU, 1 the dial up, 2 pressed, 3 down, 4 EXIT.
 * "" nothing. the site's panel says it beside its own keys (web/twin.c) */
const char *paper_key_word(const ui_t *u, int key);
#endif
#define UI_WIFI_PAGE (RADAR_HAS_TOUCH && !RADAR_ROUND && !RADAR_WEB)
/* the LED's events lit on the screen (ui_t.alarm): every board's own screen but paper, whose picture cannot
 * blink, and the site's radar, which has no events of its own. SET has the events' rows where the LED or the
 * screen shows them: LED's tab, ALARM's where there is no LED, the round's under DATA. the 7"'s radar on the site
 * has them too: it is the 7"'s SET, its side's lamp rows the board's own (tube_set_page) */
#define UI_SCREEN_ALARM (!RADAR_EPAPER && !RADAR_WEB)
#define UI_EVENTS (RADAR_HAS_LED || UI_SCREEN_ALARM || (RADAR_WEB && RADAR_TUBE))

#define D2R (3.14159265f / 180.0f)
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
/* a square root worked out where it is wanted (tube_left.c's, for the big face's plates too): the library's sqrtf is
 * two calls away, in the PSRAM the code runs from, and that waits on the panel's reading of it. this is the library's
 * own way (newlib, __ieee754_sqrtf), so the same to the bit */
#ifdef ESP_PLATFORM
static inline float ui_root(float x)
{
    float a = x, r, t2, t3, t4, t5, t6, t7;
    __asm__("sqrt0.s   %[t2], %[a]\n\t"
            "const.s   %[t3], 0\n\t"
            "maddn.s   %[t3], %[t2], %[t2]\n\t"
            "nexp01.s  %[t4], %[a]\n\t"
            "const.s   %[r], 3\n\t"
            "addexp.s  %[t4], %[r]\n\t"
            "maddn.s   %[r], %[t3], %[t4]\n\t"
            "nexp01.s  %[t3], %[a]\n\t"
            "neg.s     %[t5], %[t3]\n\t"
            "maddn.s   %[t2], %[r], %[t2]\n\t"
            "const.s   %[r], 0\n\t"
            "const.s   %[t6], 0\n\t"
            "const.s   %[t7], 0\n\t"
            "maddn.s   %[r], %[t5], %[t2]\n\t"
            "maddn.s   %[t6], %[t2], %[t4]\n\t"
            "const.s   %[t4], 3\n\t"
            "maddn.s   %[t7], %[t4], %[t2]\n\t"
            "maddn.s   %[t3], %[r], %[r]\n\t"
            "maddn.s   %[t4], %[t6], %[t2]\n\t"
            "neg.s     %[t2], %[t7]\n\t"
            "maddn.s   %[r], %[t3], %[t2]\n\t"
            "maddn.s   %[t7], %[t4], %[t7]\n\t"
            "mksadj.s  %[t2], %[a]\n\t"
            "nexp01.s  %[a], %[a]\n\t"
            "maddn.s   %[a], %[r], %[r]\n\t"
            "neg.s     %[t3], %[t7]\n\t"
            "addexpm.s %[r], %[t2]\n\t"
            "addexp.s  %[t3], %[t2]\n\t"
            "divn.s    %[r], %[a], %[t3]"
            : [r] "=&f"(r), [a] "+f"(a), [t2] "=&f"(t2), [t3] "=&f"(t3), [t4] "=&f"(t4), [t5] "=&f"(t5), [t6] "=&f"(t6), [t7] "=&f"(t7));
    return r;
}
#else
static inline float ui_root(float x) { return sqrtf(x); }
#endif
static inline float wrap360(float a) { a = fmodf(a, 360.0f); return a < 0 ? a + 360.0f : a; }
/* the sweep goes round once in this: SET's BEAM SPEED. 6 s up to 0.19, quick to watch, but a person reading the planes
 * wants it slower (the en-route radars take 10 to 12 s a turn): MEDIUM unless set */
static inline uint32_t beam_turn_ms(const ui_t *u)
{
    static const uint32_t MS[BEAM_SPEEDS] = { 6000u, 12000u, 20000u };
    return MS[u->opt.beam_speed < BEAM_SPEEDS ? u->opt.beam_speed : BEAM_MEDIUM];
}

/* ranges: a finger zooms to any value, letting go snaps to the nearest of these, +/- step along
 * them, BOOT jumps through the short list */
float range_snap(const fr_cfg_t *c, float v);
float range_step(const fr_cfg_t *c, int dir);        /* from the one there is */
extern const char *const SERVER_NAME[FREE_SERVERS];
extern const char *const LOOK_NAME[LOOKS];
int ui_look_after(int look);                         /* MENU's next look: paper skips the flat MAP */
int ui_look_before(int look);                        /* and EXIT's, the one before */
/* the flat looks on a square screen: a map over the whole left side, north up, no compass round
 * it. the round glass keeps its disc in every look */
static inline int square_look(const ui_t *u) { return !RADAR_ROUND && u->cfg.look != LOOK_RADAR && u->cfg.look != LOOK_WEATHER; }
static inline int view_up(const ui_t *u) { return square_look(u) ? 0 : u->cfg.up; }   /* what is at the top */
/* the desk's SHIPS (ui_sea.c): the ships on the radar's scope in place of the planes, or on the map (map_ships) */
#if DESK_SQUARE
#define SEA_ON(u) ((u)->sea_on && (u)->cfg.look != LOOK_WEATHER)   /* the looks take turns: the weather for its minutes, then the ships again */
#define SEA_SEL(u) ((u)->sea_sel)
/* SHIPS at a point of its own (sea_at_t): the scope's middle is there, its map, its lines and its name. else home */
#define SEA_AWAY(u) (SEA_ON(u) && (u)->sea_at.own)
#else
#define SEA_ON(u) 0
#define SEA_SEL(u) 0u
#define SEA_AWAY(u) 0
#endif
/* the scope's middle: round a plane followed (ui_follow), SHIPS' own point, or home */
const char *follow_name(const ui_t *u);
static inline float mid_lat(const ui_t *u)
{
    if (u->fol_on) return u->fol_lat;
#if UI_DESK
    if (SEA_AWAY(u)) return u->sea_at.lat;
#endif
    return u->cfg.lat;
}
static inline float mid_lon(const ui_t *u)
{
    if (u->fol_on) return u->fol_lon;
#if UI_DESK
    if (SEA_AWAY(u)) return u->sea_at.lon;
#endif
    return u->cfg.lon;
}
static inline const char *mid_place(const ui_t *u)
{
    if (u->fol_on) return follow_name(u);              // round the plane followed: its name
#if UI_DESK
    if (SEA_AWAY(u)) return u->sea_at.place;
#endif
    return u->cfg.place;
}
static inline const char *mid_country(const ui_t *u)
{
    if (u->fol_on) return "";
#if UI_DESK
    if (SEA_AWAY(u)) return u->sea_at.country;
#endif
    return u->cfg.country;
}
/* the square map fills the screen, home in its middle. the panel slides in over its right side
 * from the three dots, and by itself while a plane is picked, and home goes to the middle of what it
 * leaves, as the radar's scope does (issue #14: up to 0.16 it stayed under the panel's edge, and a
 * plane picked at the left edge now slides off it, a dart there). the radar has the panel beside the
 * scope; its three dots, in the panel's corner, take it away and the scope goes to the middle of
 * the screen. a picked plane brings it back for as long as it is picked. the weather's dots are the
 * radar's, kept the same way: without the panel its dial stands in the middle, now's numbers round it.
 * paper's map (ui_paper.c) has no panel: the sheet stays whole and home in its middle, a plane picked or not.
 * with one, its planes went to the panel's middle and off the printed map, and right of it to darts. paper's radar
 * has its column always (ui_paper.c rd_column), no drawer to put it in: its scope stays left of it, though an app
 * opened from the desk comes bare (ui_open_look) */
static inline int panel_shown(const ui_t *u)
{
    if (u->t_panel) return u->t_panel - 1;          /* a finger turns or zooms: nothing moves under it till it lifts */
    if (u->cfg.look == LOOK_WEATHER) return !RADAR_ROUND && (RADAR_BIG || !u->bare);   /* the big face: its column always */
    return square_look(u) ? !RADAR_EPAPER && (u->panel_open || u->sel || SEA_SEL(u))
                          : RADAR_ROUND || RADAR_EPAPER || !u->bare || u->sel || SEA_SEL(u);
}
static inline int view_cx(const ui_t *u) { return !panel_shown(u) ? GFX_W / 2 : SCX; }
static inline int view_right(const ui_t *u) { return !panel_shown(u) ? GFX_W : PX - 2; }
/* a point of the screen on the flat map, a few pixels in from its edges and the panel's */
static inline int on_square(const ui_t *u, float sx, float sy) { return sx >= 4 && sx < view_right(u) - 4 && sy >= 4 && sy < GFX_H - 4; }
/* the scope's middle on the glass: G_SCX beside the panel, else moved by the layout's pixels in the
 * glass's, rounded (GFX_Z alone floors, 3/4 of a pixel off on the 5"). the disc and the grid behind it */
static inline int scope_glass_cx(const ui_t *u) { return G_SCX + (GFX_Z(2 * (view_cx(u) - SCX)) + 1) / 2; }
/* the radar's three dots: the top right of the screen, the corner of the panel or where it was */
#define RDOTS_W (PANEL_WIDE ? DOTS_W : 18)    /* the 2.8"'s panel is narrow: its title needs the room */
#define RDOTS_X (GFX_W - 6 - RDOTS_W)
static inline int look_w(const ui_t *u) { return square_look(u) || u->cfg.look == LOOK_WEATHER ? LOOK_W : LOOK_W - 10; }   /* the radar's corner is narrower */
static inline int look_x(const ui_t *u)
{
    if (square_look(u)) return view_right(u) - 6 - DOTS_W - 4 - LOOK_W;
    return panel_shown(u) ? PX - 9 - look_w(u) : RDOTS_X - 4 - look_w(u);
}

/* helpers (ui.c) */
void ui_lap(ui_t *u, const canvas_t *cv, int layer);  /* timing of the layers, see ui_t.prof */
void chamfer_box(canvas_t *cv, int x, int y, int w, int h, uint32_t fill, int fill_a, uint32_t line, int line_a);
void button(canvas_t *cv, int x, int y, int w, int h, const char *label, int state);   /* 0 normal, 1 lit, 2 pressed */
void button_font(canvas_t *cv, int x, int y, int w, int h, const char *label, int state, const font_t *f);
/* the look's button with its two arrows, and which half x is in (HIT_LOOK_BACK or HIT_LOOK). paper: the light map's */
void look_button(const ui_t *u, canvas_t *cv, const char *name, int paper);
int  look_hit(const ui_t *u, int x);
/* what an alarm (ui_t.alarm) lights now, a face and its letters, the look's button and the round glass's rim. 0: none */
int  alarm_colours(const ui_t *u, int paper, uint32_t *fill, uint32_t *ink);
void alarm_face(canvas_t *cv, int x, int y, int w, int h, const char *label, int paper, uint32_t fill, uint32_t ink);
/* the classic look: things on the light map are light, rounded, inked dark */
#define CL_PAPER RGB(250, 250, 247)
#define CL_RIM   RGB(176, 181, 190)
#define CL_INK   RGB(38, 44, 60)
#define CL_EDGE  RGB(16, 20, 30)      /* round what stands on it, a plane or a ship: their light colours vanish otherwise */
#define CL_DIM   RGB(92, 99, 116)
#define CL_BLUE  RGB(32, 88, 186)
#define CL_ALARM RGB(196, 36, 44)
void round_box(canvas_t *cv, int x, int y, int w, int h, int r, uint32_t c, int a);
void paper_card(canvas_t *cv, int x, int y, int w, int h);
/* a plane's or a ship's label: its card, and the inks on it: the name, the second line, where the autopilot takes it, up or
 * down, and the line to the mark */
typedef struct { uint32_t name, dim, more, arrow, line; int line_a; } label_ink_t;
label_ink_t label_card(const ui_t *u, canvas_t *cv, int x, int y, int w, uint32_t col, int picked);
void map_button(canvas_t *cv, int x, int y, int w, int h, const char *label, int state);
void bar(ui_t *u, canvas_t *cv, const char *const *labels, int n, int lit);
int  bar_hit(int x, int y, int n);
void page_header(canvas_t *cv, const char *title, const char *right, uint32_t col);
void draw_background(canvas_t *cv, int grid_to);  /* its grid up to this pixel of the glass. 0: just the gradient, for pages of text */
void toast(ui_t *u, const char *s);
int  in_box(int x, int y, int bx, int by, int bw, int bh);
const plane_t *sel_plane(const ui_t *u);
/* a plane's km and bearing from home: the sky's own while its middle is home; worked out from home while a plane is
 * followed, the sky's middle then round it. brg may be NULL */
float from_home(const ui_t *u, const plane_t *p, float *brg);
int watched(const ui_t *u, const plane_t *p);         /* on the watch list */
uint32_t alt_colour(const ui_t *u, const plane_t *p);
void fmt_alt(const ui_t *u, const plane_t *p, char *buf, int sz, int short_form);
void fmt_label(const ui_t *u, const plane_t *p, char *buf, int sz);   /* the label's second line: height or type */
const char *airline_name(const char *flight);        /* DLH4AB: LUFTHANSA; NULL none known (airlines.c) */
void fmt_height(const ui_t *u, int feet, char *buf, int sz);   /* in short: FL350, 4200, or metres */
void fmt_dist(const ui_t *u, float km, char *buf, int sz);
void fmt_speed(const ui_t *u, float kt, char *buf, int sz);    /* in SET's SPEED, with its name: 450 KT */
void sky_status(const ui_t *u, char *buf, int sz, int *bad);   /* where the planes come from and how fresh (ui_scope.c) */
const char *compass8(float deg);

/* the scope and the panel (ui_scope.c) */
int  scope_init(void);                               /* its tables, 0 = no memory */
#define ROUND_MENU_MS 5000u                          /* round glass: the HUE LIST SET row stays this long */
#if RADAR_ROUND
/* the round glass: the card of the picked plane and the HUE LIST SET row, both under home */
#define CARD_W   150
#define CARD_Y   (SCY + 22)
#define CARD_H   56
#define MENU_W   44
#define MENU_Y   (SCY + 34)
#define MENU_H   26
#define MENU_N   4            /* HUE, the look, LIST, SET */
static inline int menu_x(int i) { return SCX - (MENU_N * MENU_W + (MENU_N - 1) * 4) / 2 + i * (MENU_W + 4); }
#endif
void boot_banner(ui_t *u, canvas_t *cv);            /* the first seconds: the name, and which screen */
void boot_card(const ui_t *u, canvas_t *cv, int cx); /* which screen alone, its middle at cx */
void scope_frame(ui_t *u);
void main_draw(ui_t *u, canvas_t *cv);

/* the scope's own that the desk's SHIPS (ui_sea.c) draws with too (ui_scope.c) */
typedef struct { int x, y, w, h; } box_t;
#define LABEL_W (HUD_BIG ? 84 : 60)
#define LABEL_H (HUD_BIG ? 26 : 18)
#define LABEL_DY (HUD_BIG ? 16 : 11)            /* its second line, under the name */
#define LABEL_F (HUD_BIG ? &FONT_MEDIUM : &FONT_SMALL) /* a plane's name on its label */
float k_px(const ui_t *u);                          /* pixels a km */
void  to_screen(const ui_t *u, float x, float y, float *sx, float *sy);   /* km east/north of home -> the screen */
float screen_ang(const ui_t *u, float brg);         /* a compass bearing -> the angle on the screen */
int   in_view(const ui_t *u, float sx, float sy);
int   home_xy(const ui_t *u, float *sx, float *sy);   /* home on the screen: the middle, or where it is while a plane is followed. 0: off what shows */
int   overlap(box_t a, box_t b);
int   clip_circle(float cx, float *ax, float *ay, float *bx, float *by, float r);
int   card_a(const ui_t *u, int clear);             /* a label card's alpha: the options' CARDS */
#define SCOPE_BOXES 14                              /* the most scope_boxes gives */
int   scope_boxes(const ui_t *u, box_t *used);   /* what labels keep off: corners, ring numbers, buttons */
#define SCOPE_USED ((SKY_MAX > SEA_MAX ? SKY_MAX : SEA_MAX) * 2 + SCOPE_BOXES)
extern box_t scope_used[SCOPE_USED];   /* that and the labels so far, as they are placed: the planes' or the ships', in turn */
void  home_coords(const ui_t *u, char *buf, int sz);
#if !RADAR_ROUND
/* the panel: its letters go with its width (PANEL_WIDE), its rows with the height: a wide panel on the
 * 4.3"'s 272 rows takes them shorter, so all a plane says still fits */
#define WIDE_ROW (GFX_H >= 320 ? 20 : 17)      /* a row of the nearest planes */
#define WIDE_PROW (GFX_H >= 320 ? 19 : 17)     /* a row of what the picked plane says */
/* the nearest planes. a wide panel: a row of the bigger letters, with each one's height (and its
 * type, where there is room for it) between its name and how far it is, under a line that says which
 * column is what */
#define NEAR_Y0 (PANEL_WIDE ? 89 : 72)
#define NEAR_H  (PANEL_WIDE ? WIDE_ROW : 15)
#define NEAR_N  (PANEL_WIDE ? (BTN_Y - 4 - NEAR_Y0) / NEAR_H : 6 + (GFX_H - 240) / NEAR_H)   /* a taller screen lists more */
#define NEAR_TYPE (TX2 - TX >= 200)            /* the type fits in too */
#define NEAR_DIST_R TX2                         /* the columns' right edges */
#define NEAR_ALT_R  (TX2 - 36)
#define NEAR_TYPE_X (TX2 - 102)
/* the picked plane's rows: on a wide panel the bigger letters */
#define PROW_H    (PANEL_WIDE ? WIDE_PROW : 13)
#define PROW_KEY  (PANEL_WIDE ? 36 : 20)
void  panel_title(const ui_t *u, canvas_t *cv, const char *title, const char *right);
int   panel_row(canvas_t *cv, int y, const char *key, const char *value, uint32_t c);   /* a row: its key and value; the y under it */
void  fit_words(const font_t *f, const char *s, int w, char *out, int sz);
#endif
#if DESK_SQUARE
/* the desk's SHIPS (ui_sea.c), hooked into the scope's frame, drawing, panel and taps */
void sea_frame(ui_t *u);                            /* once a frame, for scope_frame: where they are, their labels */
void sea_draw(ui_t *u, canvas_t *cv);               /* in the scope, in place of the planes */
void sea_panel(ui_t *u, canvas_t *cv);              /* the panel: the nearest, or the picked one's card */
int  sea_hit(const ui_t *u, int x, int y);          /* the panel's rows and buttons, for main_hit. HIT_NONE: not its own */
int  sea_act(ui_t *u, int hit, int x, int y);       /* a tap on the main page: 1 it was the ships' */
int  sea_pick(const ui_t *u, int x, int y);         /* the ship under a finger, its index, -1 none */
void sea_status(const ui_t *u, char *buf, int sz, int *bad);   /* the corner's line: whose, how fresh */
const char *const *sea_legend(void);                /* the four colours' names, as the height legend */
const vessel_t *sea_picked(const ui_t *u);          /* the picked ship, NULL none */
int  sea_count(const ui_t *u);                      /* the ships in the scope's range, for the desk's tile */
const char *sea_name(const vessel_t *v, char *buf, int sz);   /* its name, or its radio's number */
void sea_line(const vessel_t *v, char *buf, int sz);          /* how fast it goes, or that it does not and why */
int  sea_ships(const ui_t *u);                      /* how many of sea_order are ships: the buoys come after */
#if RADAR_EPAPER
void sea_paper(ui_t *u, canvas_t *cv);              /* the printed radar's ships, black on white (ui_paper.c) */
void sea_step(ui_t *u);                             /* the dial pressed: the nearest ship, then the next */
int  paper_free_x(const ui_t *u, int y0, int y1);   /* ui_paper.c: where the printed radar's column may start */
#endif
/* RADAR and MAP with SHIPS round home: the ships faint under the planes, and on SHIPS the planes under the ships */
const sea_t *sea_here(const ui_t *u);               /* the ships, if they were asked round the scope's middle, else NULL */
const sea_t *sea_under(const ui_t *u);              /* the ones to stand under the planes: round home, and not old */
void sea_ghost_frame(ui_t *u);                      /* once a frame, for scope_frame: where the ships stand */
void sea_ghosts(ui_t *u, canvas_t *cv);             /* under the planes */
/* the faint layer, the ships under the planes or the planes under the ships: dark on the light map, dim is light there */
static inline uint32_t ghost_col(const ui_t *u) { return u->cfg.look == LOOK_CLASSIC ? CL_INK : C_DIM; }
void ships_open(ui_t *u);                           /* SET's SHIPS AT: the keyboard, for SHIPS' own point */
#endif
#if UI_DESK
/* the desk's SKY (ui_dome.c): a page of its own, the sky over home as a round chart, and a panel (the round glass: a card) */
#define DOME_LIST_Y0 (PANEL_WIDE ? 78 : 67)          /* its panel's list of what is up now: the first row, a row */
#define DOME_LIST_H  (PANEL_WIDE ? WIDE_ROW : 15)
void civil_date(int64_t days, int *y, int *m, int *d);   /* the calendar's day from the days since 1970 */
void dome_frame(ui_t *u);                           /* once a frame: shown, the sky worked out now and then; else let go */
void dome_draw(ui_t *u, canvas_t *cv);
int  dome_hit(const ui_t *u, int x, int y);
int  dome_turns(int x, int y);                      /* a finger put down here turns the dome */
void dome_act(ui_t *u, int hit, int x, int y);
#endif
#if DESK_SQUARE
/* the desk's WIFI SCAN (ui_air.c): the air round the board, a picture and a panel */
void bracket(canvas_t *cv, float x, float y, float sx, float sy);   /* a view's corner (ui_scope.c), sx, sy: the way its arms go */
void air_page_frame(ui_t *u);                       /* once a frame: shown, the picture laid out; else let go */
void air_page_draw(ui_t *u, canvas_t *cv);
int  air_page_hit(const ui_t *u, int x, int y);
void air_page_act(ui_t *u, int hit, int x, int y);
int  air_list_max(const ui_t *u);                   /* how far its LIST scrolls */
#endif
int  range_can_step(const ui_t *u, int dir);          /* the dial's short list (ui.c) goes on nearer (-1) or further (1) */
#if RADAR_EPAPER
/* the e-paper's own main screen (ui_paper.c): the CLASSIC look as a printed chart, the weather's first page */
int  paper_shown(const ui_t *u);                     /* this frame is the paper's own */
void paper_frame(ui_t *u);                           /* once a frame, after scope_frame: labels, the sheet's news */
void paper_draw(ui_t *u, canvas_t *cv);              /* a strip of it */
#if UI_DESK
void paper_keys(ui_t *u, canvas_t *cv);              /* the keys' strip beside a colour page printed in greys */
#endif
#endif
#if RADAR_OVERLAY
void main_top(ui_t *u, canvas_t *cv);
#define LAYER_BG  (cv->layer == UI_LAYER_BG)    /* drawing the frame in memory: no moving things */
#define LAYER_TOP (cv->layer == UI_LAYER_TOP)   /* drawing the moving things alone */
#else
#define LAYER_BG  0
#define LAYER_TOP 0
#endif
int  main_hit(const ui_t *u, int x, int y);
void panel_dots(ui_t *u, canvas_t *cv, int x, int y, int w);   /* the three dots: the panel in and out */
int  scope_pick(const ui_t *u, int x, int y);      /* plane index or -1 */
void silhouette(canvas_t *cv, int kind, float x, float y, float heading, float size, uint32_t c, int a);
void silhouette_on(canvas_t *cv, int kind, float x, float y, const float *ax, float heading, float size, uint32_t c, int a);

/* the other pages (ui_pages.c) */
void list_draw(ui_t *u, canvas_t *cv);
int  list_hit(const ui_t *u, int x, int y);
void setup_draw(ui_t *u, canvas_t *cv);
int  setup_hit(const ui_t *u, int x, int y);
int  setup_rows(const ui_t *u);                      /* in the tab shown */
int  setup_repeats(int hit);
void setup_act(ui_t *u, int hit, int longp, ui_cmd_t *cmd);
void setup_open_radar(ui_t *u);                      /* the gear: SET at the radar's tab */
void setup_open_ships(ui_t *u);                      /* the big face's SHIPS' gear: SET's DATA, its SHIPS AT row in sight */
void setup_open_screen(ui_t *u);                     /* the big face's SKY's gear: SET at its first tab, the screen's */
void setup_open_wifi(ui_t *u);                       /* the big face's WIFI SCAN's gear: SET's DATA, its WIFI row in sight */
void setup_open_home(ui_t *u);                       /* SET YOUR HOME on the desk: the home's keyboard, then SET's DATA */
void cal_draw(ui_t *u, canvas_t *cv);

/* the WEATHER look (ui_weather.c): the next 24 hours on the dial, the pressure and the temperature behind it */
void weather_frame(ui_t *u);                         /* each frame, before the strips: the dial just up, its tables, the frame's things */
void weather_draw(ui_t *u, canvas_t *cv);            /* a strip: reads the tables only, on either core */
void weather_close(void);                            /* another look: its tables go back to the heap */
extern const char *const WX_PAGE_NAME[WX_PAGES];     /* what the toast says when a page comes */
void next_wx_page(ui_t *u);                          /* a tap on the dial or the graph, or BOOT: the next page */
void step_wx_page(ui_t *u, int d);                   /* the page after (d 1) or before (d -1): the paper's dial */
/* the colour dial with the printed dial's column beside it in place of the panel (ui_weather.c wx_hud): the 480x320
 * and the 320x240 screens */
#define WX_HUD (RADAR_DISPLAY == DISPLAY_ST7796_480x320 || RADAR_DISPLAY == DISPLAY_ILI9486_480x320 || \
                RADAR_DISPLAY == DISPLAY_FNK0104N_480x320 || \
                RADAR_DISPLAY == DISPLAY_ILI9341_320x240 || RADAR_DISPLAY == DISPLAY_ES3C28P_320x240 || \
                RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240 || RADAR_DISPLAY == DISPLAY_CROWADV28_320x240 || \
                RADAR_DISPLAY == DISPLAY_2432S032_320x240 || RADAR_DISPLAY == DISPLAY_ILI9488S3_480x320 || \
                RADAR_DISPLAY == DISPLAY_WT32S3_320x240 || RADAR_DISPLAY == DISPLAY_CORES3_320x240)
#if RADAR_EPAPER
int  weather_sheet_up(const ui_t *u);                /* the weather's first page is the printed dial (paper_style 1) */
int  weather_paper_page(const ui_t *u);              /* the weather is the paper's own, all three pages (the 4.2"'s) */
uint32_t weather_stamp(const ui_t *u);               /* what the printed weather shows: the forecast and the hour. 0: none */
void weather_paper(ui_t *u, canvas_t *cv);           /* a strip of it */
void weather_paper_pic(canvas_t *cv, int kind, int night, float cx, float cy, float s);   /* its picture of a kind of weather, on white */
#endif
enum { WXU_TEMP, WXU_PRES, WXU_WIND, WXU_RAIN };     /* the weather's units, SET's UNITS rows */
int  wx_unit(const ui_t *u, int which);              /* the one in use: the setting, or home's country's (ui.h TEMP_* ...) */
void wx_unit_text(const ui_t *u, int which, char *b, int sz);   /* SET's value: KM/H, or AUTO KM/H */
void wx_unit_next(ui_t *u, int which);               /* SET's tap: the next one, AUTO after the last */

/* the WiFi page and the keyboard (ui_wifi.c) */
#if UI_WIFI_PAGE
void wifi_open(ui_t *u, ui_cmd_t *cmd);            /* the networks, and look for them again */
void wifi_draw(ui_t *u, canvas_t *cv);
int  wifi_hit(const ui_t *u, int x, int y);
int  wifi_rows(const ui_t *u);
void wifi_act(ui_t *u, int hit, ui_cmd_t *cmd);
void home_open(ui_t *u);                             /* the keyboard, for a new home */
void watch_open(ui_t *u);                            /* the keyboard, for the watch list */
void keys_draw(ui_t *u, canvas_t *cv);
int  keys_hit(const ui_t *u, int x, int y);
int  keys_repeats(const ui_t *u, int hit);           /* the key that rubs out goes on while held */
void keys_act(ui_t *u, int hit, ui_cmd_t *cmd);
#else
/* no WiFi page here: nothing that can be reached calls these, and ui_wifi.c builds none of its own */
static inline void wifi_open(ui_t *u, ui_cmd_t *cmd) { (void)u; (void)cmd; }
static inline void wifi_draw(ui_t *u, canvas_t *cv) { (void)u; (void)cv; }
static inline int  wifi_hit(const ui_t *u, int x, int y) { (void)u; (void)x; (void)y; return HIT_NONE; }
static inline int  wifi_rows(const ui_t *u) { (void)u; return 0; }
static inline void wifi_act(ui_t *u, int hit, ui_cmd_t *cmd) { (void)u; (void)hit; (void)cmd; }
static inline void home_open(ui_t *u) { (void)u; }
static inline void watch_open(ui_t *u) { (void)u; }
static inline void keys_draw(ui_t *u, canvas_t *cv) { (void)u; (void)cv; }
static inline int  keys_hit(const ui_t *u, int x, int y) { (void)u; (void)x; (void)y; return HIT_NONE; }
static inline int  keys_repeats(const ui_t *u, int hit) { (void)u; (void)hit; return 0; }
static inline void keys_act(ui_t *u, int hit, ui_cmd_t *cmd) { (void)u; (void)hit; (void)cmd; }
#endif
#define NET_H (GFX_H >= 320 ? 38 : 30)                /* a network's row */
#define KB_Y0 (HEAD_H + (GFX_H >= 320 ? 50 : 42))     /* the keyboard's first row of keys */
#define KB_RH ((BAR_Y - 4 - KB_Y0) / 4)               /* a row's height, four rows */
#define KB_CW (GFX_W / 10)                             /* a key's width, ten a row */
#if !RADAR_ROUND
/* the demo card under home, and its SET UP WIFI (ui_scope.c) */
typedef struct { int x, y, w, h, bx, by, bw, bh, sc; } demo_box_t;
demo_box_t demo_box(const ui_t *u);
#endif

/* ABOUT and the note on the main screen that the site has a newer version (ui_about.c) */
void about_open(ui_t *u);                            /* from the view shown, BACK goes back there */
void about_draw(ui_t *u, canvas_t *cv);
int  about_hit(const ui_t *u, int x, int y);
void about_act(ui_t *u, int hit);
typedef struct { int x, y, w, h; } note_box_t;
int  update_note_box(const ui_t *u, note_box_t *b);  /* where the note is now, 0: not shown */
void update_note(ui_t *u, canvas_t *cv);             /* the radar panel's title, else a card */
void update_text(const ui_t *u, char *buf, int sz, int short_form);   /* NEW VERSION 0.4, short NEW 0.4 */

/* the weather's warnings on every look: their words and colours (ui_weather.c), the chip in the
 * corner the note has (ui_scope.c; the note moves under it). the WEATHER look says them in its panel */
const char *alert_word(const wx_alert_t *a, int k);   /* STORM, THUNDER, PRESSURE, AIR, RADIATION */
void alert_said(const wx_alert_t *a, int k, char *b, int sz);   /* what the toast says when it comes */
uint32_t alert_colour(int level);                     /* amber, red */
int  alert_box(const ui_t *u, note_box_t *b);         /* where the chip is now, 0: not shown */
void alert_chip(ui_t *u, canvas_t *cv);

#define CAL_POINTS 5
extern int CAL_PT[CAL_POINTS][2];

/* the weather's small pictures (ui_weather.c), the desktop's weather icon and its sky draw them too. t the
 * weather's clock in seconds, 0 a picture that stands still */
void sun_pic(canvas_t *cv, float cx, float cy, float r, float t, int a);
void moon_pic(canvas_t *cv, float cx, float cy, float r, float phase, int a);
static inline float moon_side(const ui_t *u, float phase) { return u->cfg.lat < 0 ? 1.0f - phase : phase; }   /* south of the equator a growing moon is lit on the left */
void wx_pic(canvas_t *cv, int kind, int night, float cx, float cy, float s, float t, int a);
uint32_t wx_sky_colour(float el);                    /* the sky with the sun el degrees up, as the WEATHER dial's ring */
float moon_phase(uint32_t utc);                      /* 0 new, 0.5 full */

/* the OWLOS desktop (ui_desk.c): UI_DESK, the boards it is on, is in ui.h */
#define HIT_DESK      400                            /* + the desktop's own (ui_desk.c), under HIT_DESK_HOME */
#define HIT_DESK_HOME 499                            /* the way home, on an app's screen */
#define HIT_DESK_MAP  461                            /* the big desk's map, a tap past all on it (BIG_H_MAP): held, as on nothing */
#define HIT_MAP_STYLE 498                            /* the map's DARK and LIGHT, beside the way home */
#define HIT_MAP_SHIPS 497                            /* the map's planes and ships, left of it */
#if UI_DESK
/* an app's window on the desk boards: the way home a button in the top right corner, where a window's close is,
 * over the panel's corner when it is out; no look button, the desk's tiles are the looks; the panel a drawer, only
 * its tab showing, three dots in the middle of the right edge, or of the drawer's edge while it is out. the dots
 * are small, the finger's room is not: a wide band down the edge (ui_scope.c drawer_hit) */
#define DESK_HOME_W (GFX_H >= 320 ? 36 : 26)
#define DESK_HOME_H (GFX_H >= 320 ? 28 : 22)
#define DESK_HOME_X (GFX_W - 2 - DESK_HOME_W)
#define DESK_HOME_Y 2
#define DESK_HOME_ZX (DESK_HOME_X - 10)              /* a tap goes home from the corner, not only from the button */
#define DESK_HOME_ZY (DESK_HOME_Y + DESK_HOME_H + 16)
#define DRAWER_W (GFX_H >= 320 ? 12 : 10)
#define DRAWER_H (GFX_H >= 320 ? 60 : 46)
#define DRAWER_Y ((GFX_H - DRAWER_H) / 2)
#define DRAWER_FAT (GFX_H >= 320 ? 40 : 30)          /* the band a tap opens it from, in from the right edge */
#define UNDER_TR (DESK_HOME_Y + DESK_HOME_H + (GFX_H >= 320 ? 8 : 6))   /* north's row, top right under the way home, clear of its glow */
/* the panel out has no tab: it sat across the scope's edge (issue #21). a tap on the panel shows its close, a button
 * the way home's size left of it, for CLOSE_SHOW_MS; the panel away, its tab at the screen's edge brings it back */
#define CLOSE_SHOW_MS 4000
#define CLOSE_X (DESK_HOME_ZX - 4 - DESK_HOME_W)   /* where the map's first button is without the panel */
#define CLOSE_H (PANEL_WIDE ? DESK_HOME_H : 16)    /* the 2.8"'s narrow panel: clear of the count under it */
static inline int close_shown(const ui_t *u)
{
    return RADAR_HAS_TOUCH && !RADAR_ROUND && u->view == VIEW_MAIN && panel_shown(u) && !u->sel && !SEA_SEL(u) &&
           ui_until(u->close_until, u->now);
}
/* where a panel's title row ends: before the way home, or before the close while it shows. a title too long for
 * what is left (the 2.8"'s narrow panel) gives way to the close those seconds */
static inline int title_room_end(const ui_t *u) { return close_shown(u) ? CLOSE_X - 4 : DESK_HOME_X - 4; }
static inline int title_gives_way(const ui_t *u, int x1) { return close_shown(u) && x1 > CLOSE_X - 4; }
/* out, it sits across the drawer's edge up to where the drawer's words start (TX): off the scope's E and the
 * dial's words that run in under it */
static inline int drawer_x(const ui_t *u) { return panel_shown(u) ? TX - DRAWER_W : GFX_W - DRAWER_W; }
#if DESK_SQUARE
void drawer_tab(ui_t *u, canvas_t *cv);              /* the drawer's tab (ui_scope.c) */
int  drawer_hit(const ui_t *u, int x, int y);        /* 1: the tab is there and under x, y */
void list_set_buttons(ui_t *u, canvas_t *cv);        /* the panel's two buttons, LIST and SET (ui_scope.c) */
#else
static inline int  drawer_hit(const ui_t *u, int x, int y) { (void)u; (void)x; (void)y; return 0; }   /* the round glass: no panel */
#endif
void ui_open_look(ui_t *u, ui_cmd_t *cmd, int look); /* the radar's screen in that look (ui.c) */
void ui_open_sea(ui_t *u, ui_cmd_t *cmd);           /* the radar's scope with the ships round home on it (ui.c) */
int  desk_covering(const ui_t *u);                   /* an app opening: the desk is drawn once more, its tile pressed */
void desk_frame(ui_t *u);                            /* once a frame, before the strips */
void desk_draw(ui_t *u, canvas_t *cv);               /* a strip: reads what desk_frame worked out */
int  desk_hit(const ui_t *u, int x, int y);
void desk_act(ui_t *u, int hit, ui_cmd_t *cmd);
void desk_tab(ui_t *u, canvas_t *cv);                /* the way home, over an app's screen */
void desk_close(ui_t *u, canvas_t *cv);              /* and the panel's close beside it, a while after a tap on the panel */
void up_text(uint32_t ms, int long_form, char *out, int sz);   /* the time up: 3:13 or 1D2H, long 3 H 13 MIN */
void bytes_text(uint32_t b, char *out, int sz);                /* bytes in a word: 512B, 1.5K, 17.5M */
int  desk_tab_hit(const ui_t *u, int x, int y);      /* 1: the tab is there and under x, y */
/* the map's two buttons, left of the way home: its DARK and LIGHT, and left of that its planes and ships */
void desk_map_buttons(ui_t *u, canvas_t *cv);
int  desk_map_hit(const ui_t *u, int x, int y);      /* HIT_MAP_STYLE, HIT_MAP_SHIPS, HIT_NONE: neither there or under x, y */
int  desk_map_left(const ui_t *u);                   /* where they start: a label keeps off them */
void desk_map_style(ui_t *u, ui_cmd_t *cmd);         /* a tap: the map light if dark, dark if light */
void desk_map_ships(ui_t *u, ui_cmd_t *cmd);         /* a tap: the ships on it if the planes, the planes if the ships */
void desk_home(ui_t *u);                             /* back to the desk */
void desk_open(ui_t *u, ui_cmd_t *cmd, int app);     /* an app opens: its tile tapped, or the paper's card pressed */
#if RADAR_EPAPER || RADAR_DESK3D
const char *desk_app_name(int app);
#endif
#if RADAR_EPAPER
/* the desk printed, the 4.2" e-paper's own (ui_desk.c, its end): ui_paper.c prints it with the keys' strip beside it */
void desk_paper(ui_t *u, canvas_t *cv);              /* a strip of it */
int  desk_paper_step(const ui_t *u, int d);          /* the app d cards on from the dial's, in the order they are read */
int  dome_key(ui_t *u, int key);                     /* SKY's dial and keys (ui_dome.c): 0 not its key */
const char *dome_key_word(const ui_t *u, int key);   /* what each says on the keys' strip, NULL nothing */
int  air_key(ui_t *u, int key);                      /* WIFI SCAN's (ui_air.c) */
const char *air_key_word(const ui_t *u, int key);
#endif
/* the windows speak as the desk does: a button the desk's dark glass in a glowing frame, its two cut corners (top
 * left, bottom right) burning as the tiles' do. state 0 up, 1 lit, 2 pressed. the gear the desk's, a hole through it
 * in the colour under it */
void desk_box(canvas_t *cv, float x, float y, float w, float h, int state);
void desk_key(canvas_t *cv, float x, float y, float w, float h, int state);   /* a keyboard key: a lighter edge */
void desk_gear(canvas_t *cv, float x, float y, float r, uint32_t c, uint32_t under);
void desk_house(canvas_t *cv, float cx, float cy, float r, uint32_t c);   /* the way home's sign, r its half width */
uint32_t desk_glass(int state);                      /* the glass of a box in that state, for what goes over it */
#if RADAR_BIG
/* the big face's desk (ui_bigdesk.c): ui_desk.c's own drawing, layout and taps give way to it on the S3 boards of 800x480
 * and more. the rest of ui_desk.c (what each server is doing, the dashes, the owl's eyes, the apps opening) stays */
void bigdesk_frame(ui_t *u);                         /* once a frame, at the end of desk_frame */
void bigdesk_draw(ui_t *u, canvas_t *cv);            /* a strip: the background's layer, or all of the desk */
void bigdesk_top(ui_t *u, canvas_t *cv);             /* a strip of its moving layer (RADAR_OVERLAY) */
int  bigdesk_hit(const ui_t *u, int x, int y);       /* x, y the layout's, as the touch has them */
int  bigdesk_act(ui_t *u, int hit, ui_cmd_t *cmd);   /* 1: one of its own, done (the panels away, or back) */
int  bigdesk_pictured(const ui_t *u);                  /* 1: a kept picture of this home is under the desk, not its own map */
int  bigdesk_frost_ground(const ui_t *u, canvas_t *cv);   /* SET's ground: the desk's picture frosted. 0: none */
uint32_t bigdesk_glass_op(void);                       /* the windows' glass over the picture, of 256: darker over a day's */
int  bigdesk_thumb(const ui_t *u, canvas_t *cv, int x, int y, int s, int r);   /* SET's SCREEN tab: the picture small */
void bigdesk_layout(box_t win[4], box_t chip[2], box_t *owl);   /* the desk's boxes, for SET's small picture of it */
void bigdesk_aim(int app, float *dx, float *dy);     /* which way the owl looks at an app's window, a unit vector */
#if RADAR_OVERLAY
void bigdesk_top_info(const ui_t *u, ui_top_t *t);
#endif
/* ui_desk.c's apps (A_*) and taps (H_*) the big desk answers with: the same numbers, ui_desk.c checks they are */
enum { DESK_A_RADAR, DESK_A_SKY, DESK_A_WEATHER, DESK_A_SHIPS, DESK_A_SCAN, DESK_A_MAP };
#define DESK_H_APP  0
#define DESK_H_GEAR 11
#define DESK_H_HOME 12
#define DESK_H_HUB  10                               /* the owl: its card, THIS BOARD */
#define DESK_H_CARD 40                               /* a tap past the card: it goes */
#define DESK_H_THEME 41                              /* + the colour's number: one of the card's (UI_THEMES) */
#define BIG_H_PANELS 60                              /* the card's key: the windows put away, or back */
#define BIG_H_MAP    (HIT_DESK_MAP - HIT_DESK)       /* a tap on the map, past all on it: the same */
#endif
#define HUD_BIG (GFX_H >= 320)                       /* the 3.5": the pixel font too small there, see hud_text */
#else
#define UNDER_TR (LOOK_Y + LOOK_H + 4)               /* north's row, top right under the look's button */
static inline int desk_covering(const ui_t *u) { (void)u; return 0; }
static inline void desk_frame(ui_t *u) { (void)u; }
static inline int  desk_tab_hit(const ui_t *u, int x, int y) { (void)u; (void)x; (void)y; return 0; }
static inline int  desk_map_hit(const ui_t *u, int x, int y) { (void)u; (void)x; (void)y; return HIT_NONE; }
static inline int  drawer_hit(const ui_t *u, int x, int y) { (void)u; (void)x; (void)y; return 0; }
#define HUD_BIG 0
#endif

/* the big face's radar (ui_bigradar.c): the radar's look on the S3 boards of 800x480 and more, in place of this file's
 * scope and panel. its weather: ui_weather.c's dial with a column of its own, its SKY ui_dome.c's dome where the radar
 * has the scope, with a column of its own too; its SHIPS (ui_bigsea.c) the radar's scope with the ships on it. the maps
 * keep theirs for now */
/* its radar, SHIPS and a picked plane's instruments (ui_bigradar.c, ui_bigsea.c, ui_bigsix.c) are not on the tube's
 * board: the tube draws its apps, and when it cannot the desk stays (firmware/main/tube.c) */
#define BIG_OWN (RADAR_BIG && !RADAR_TUBE)
#if RADAR_BIG
static inline int big_radar(const ui_t *u) { return u->view == VIEW_MAIN && u->cfg.look == LOOK_RADAR && !u->sea_on; }
static inline int big_weather(const ui_t *u) { return u->view == VIEW_MAIN && u->cfg.look == LOOK_WEATHER; }
static inline int big_sky(const ui_t *u) { return u->view == VIEW_SKY; }
static inline int big_ships(const ui_t *u) { return DESK_SQUARE && u->view == VIEW_MAIN && u->cfg.look == LOOK_RADAR && u->sea_on; }
static inline int big_scope(const ui_t *u) { return u->view == VIEW_MAIN && u->cfg.look == LOOK_RADAR; }   /* the radar's, or SHIPS' */
static inline int big_air(const ui_t *u) { return DESK_SQUARE && u->view == VIEW_AIR; }   /* WIFI SCAN (ui_air.c): its column, its way home */
static inline int big_set(const ui_t *u) { return u->view == VIEW_SETUP; }   /* SET (ui_pages.c): its tabs, its window, its way home */
int  bigset_max(const ui_t *u);                      /* how far its rows scroll, the layout's pixels as the drag counts them */
int  bigwx_hit(const ui_t *u, int x, int y);         /* its taps (ui_weather.c): home, the gear, the chip, the dial's pages */
#define BIGR_R   (GFX_PH / 2 - (28 * GFX_PH + 240) / 480)   /* its range ring on the glass: the mock's H / 2 - u(28), the bezel round it */
#define BIGR_CX  ((GFX_PH + (16 * GFX_PH + 240) / 480) / 2)   /* the radar's middle across, the glass's: as far from the screen's edge
                                                      * as from the column. SHIPS' is BIGR_LC's, y the same */
#define BIGR_LC  (((float)GFX_PH / 2.0f - (GFX_SCALE_F - 1.0f) * 0.5f) / GFX_SCALE_F)   /* its middle, x and y, the layout's */
#define BIGR_LCX (((float)BIGR_CX - (GFX_SCALE_F - 1.0f) * 0.5f) / GFX_SCALE_F)   /* the radar's middle across, the layout's */
#define BIGR_LR  ((float)BIGR_R / GFX_SCALE_F)
#define HIT_SIDE 32                                  /* the column or a corner: the side view's plane nearest, or none picked */
#define HIT_BIGR_BEAM 33                             /* the radar's corner keys: the beam's look, the next */
#define HIT_BIGR_LESS 34                             /* the range a step nearer */
#define HIT_BIGR_MORE 35                             /* the range a step farther */
void bigradar_frame(ui_t *u);                        /* once a frame while it is up: the planes on the scope, the strips' order */
void bigradar_draw(ui_t *u, canvas_t *cv);           /* a strip: the background's layer, or all of it */
int  bigradar_hit(const ui_t *u, int x, int y);      /* x, y the layout's, as the touch has them */
int  bigradar_act(ui_t *u, int hit, int x, int y);   /* 1: one of its own, done (a plane picked or let go) */
/* its instruments (ui_bigsix.c): a picked plane's six, where the side view was */
void bigsix_lay(int x, int y, int w);                /* the room in the column, glass pixels */
void bigsix_box(int *x, int *y, int *w, int *h);     /* where the panel is */
void bigsix_step(ui_t *u, const plane_t *p);         /* once a frame: the needles eased */
void bigsix_still(const ui_t *u, canvas_t *cv, const plane_t *p);   /* the plate, the faces, the lights: the background */
void bigsix_moving(const ui_t *u, canvas_t *cv);     /* the needles, the ball, the card, the drums */
#if RADAR_OVERLAY
void bigradar_top(ui_t *u, canvas_t *cv);            /* a strip of its moving layer */
void bigradar_top_info(const ui_t *u, ui_top_t *t);
#endif
void bigsea_frame(ui_t *u);                          /* once a frame while SHIPS is up: the ships on the scope, the strips' order */
void bigsea_draw(ui_t *u, canvas_t *cv);             /* a strip: the background's layer, or all of it */
int  bigsea_hit(const ui_t *u, int x, int y);        /* x, y the layout's, as the touch has them */
int  bigsea_act(ui_t *u, int hit, int x, int y);     /* 1: one of its own, done (a ship picked or let go, NEXT, X) */
#if RADAR_OVERLAY
void bigsea_top(ui_t *u, canvas_t *cv);              /* a strip of its moving layer */
void bigsea_top_info(const ui_t *u, ui_top_t *t);
#endif
/* where a finger on the scope turns or zooms it, the layout's pixels: its middle and the range ring */
static inline float touch_cx(const ui_t *u) { return big_radar(u) ? BIGR_LCX : big_scope(u) ? BIGR_LC : (float)view_cx(u); }
static inline float touch_cy(const ui_t *u) { return big_scope(u) ? BIGR_LC : (float)SCY; }
static inline float touch_pr(const ui_t *u) { return big_scope(u) ? BIGR_LR : (float)PR; }
#else
#define BIGR_R  0
#define BIGR_LC 0.0f
#define BIGR_LCX 0.0f
static inline int big_radar(const ui_t *u) { (void)u; return 0; }
static inline int big_weather(const ui_t *u) { (void)u; return 0; }
static inline int big_sky(const ui_t *u) { (void)u; return 0; }
static inline int big_ships(const ui_t *u) { (void)u; return 0; }
static inline int big_scope(const ui_t *u) { (void)u; return 0; }
static inline int big_air(const ui_t *u) { (void)u; return 0; }
static inline int big_set(const ui_t *u) { (void)u; return 0; }
static inline float touch_cx(const ui_t *u) { return (float)view_cx(u); }
static inline float touch_cy(const ui_t *u) { (void)u; return (float)SCY; }
static inline float touch_pr(const ui_t *u) { (void)u; return (float)PR; }
#endif
/* SKY's dome's middle, the layout's pixels: where a finger turns it round (ui_dome.c, ui.c) */
#define SKY_CX (RADAR_BIG ? BIGR_LC : (float)SCX)
#define SKY_CY (RADAR_BIG ? BIGR_LC : (float)SCY)
int in_band(const ui_t *u, const plane_t *p);       /* within SET's LOWEST and HIGHEST (ui_scope.c) */
int plane_lost(const ui_t *u, const plane_t *p);    /* no position for a while: where it is, a guess */

/* a finger on something: drawn pressed. on the desk boards also a tap so quick that no frame came between its press
 * and its lift (a frame there takes 100 ms and more): what it hit shows pressed for a moment after, as a button
 * answers a finger (ui_touch sets t_flash) */
static inline int ui_pressing(const ui_t *u)
{
#if UI_DESK
    if (!u->t_down) return u->t_flash && (int32_t)(u->now - u->t_flash) < 0;
#endif
    return u->t_down && !u->t_moved;
}

/* the HUD's small words on an app's screen: the 3x5 pixel font; on the desk's 3.5" (its pixels finer, the pixel font
 * hard to read there) the smooth small one, as the desk's. y is where the pixel font's top would be: the smooth one
 * on the same middle. not in this strip: nothing drawn and 0 back, no letters looked up for nothing */
#define HUD_ROW (HUD_BIG ? 12 : 7)                   /* a line of them under another */
#define HUD_H   (HUD_BIG ? 10 : 6)                   /* how tall a line of them stands */
static inline int hud_width(const char *s) { return HUD_BIG ? font_width(&FONT_SMALL, s) : micro_width(s, 1); }
static inline int hud_text(canvas_t *cv, int x, int y, const char *s, uint32_t c, int a)
{
    if (!HUD_BIG) return micro_text(cv, x, y, s, c, a, 1);
    if (!gfx_touches(cv, y - 3, y + 8)) return 0;
    return font_text(cv, &FONT_SMALL, x, y - 3, s, c, a);
}
