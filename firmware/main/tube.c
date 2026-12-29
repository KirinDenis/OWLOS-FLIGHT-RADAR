/* the radar as a tube on the 7" (config.h RADAR_TUBE), see tube.h.
 *
 * every pixel of the lens is worked out again each picture: how long ago the beam passed it (its bearing against the
 * beam's), the light it kept since (the phosphor's afterglow), the ground's echo there (the map's kind of ground: water
 * gives none, towns the most), the receiver's grain, new at each pass of the beam, and the echoes of the planes, left
 * where they were when the beam found them. 16 bit colour is dithered, so the long fades have no steps.
 *
 * SHIPS is the same tube with the ships of sea.h on it (s_sea): a ship has a plane's place in the list, its hull, its line
 * ahead in minutes; the water dark and the coast bright. whichever the lens shows, the others stand faint behind them.
 *
 * WEATHER and WIFI SCAN have no lens: a page of theirs stands in its place (tube_page.h), s_kind says which it is. the
 * frames, the pace of the pictures, the side, the keys and the settings are the same.
 *
 * whole pictures, drawn by both cores straight into the panel's frames, three in turn; nothing is put over them, so the
 * moving layer (ovl.c) is empty meanwhile and its memory is the tube's. who does what:
 *   the ui task   a picture a pass (tube_frame): the planes moved on, core 0's half of the drawing, the frame put up
 *   "tube"        core 1's half
 *   "side"        the right side (core/tube_side.c), into a picture of its own; the cores copy what changed
 *   "ground" x2   the map: the kept tiles into the one map, and from it the ground's echo; a page's drawing
 *   the fetch task downloads the tiles there are not yet (tube_tiles)
 * the map is one for the whole board, at the one scale the range key has chosen: the planes, the ships and the desk all have
 * it, each in its own light (s_cls, tube_map). it is taken when the board starts and never given back
 * what is worked out each pixel is in the internal RAM: read from the PSRAM, while the panel's DMA reads it too, it took
 * two thirds of the drawing. it lies in the strips' buffers, which nobody needs while the tube has the screen */
#include "tube.h"

#if RADAR_TUBE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "freertos/idf_additions.h"
#include "esp_attr.h"
#include "esp_cpu.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_private/gdma.h"
#include "hal/dma_types.h"
#include "display.h"
#include "font.h"
#include "map.h"
#include "net.h"
#include "ovl.h"
#include "png_decode.h"
#include "store.h"
#include "tiles.h"
#include "tube_air.h"
#include "tube_facts.h"
#include "tube_left.h"
#include "tube_page.h"
#include "tube_sky.h"
#include "tube_wx.h"

static const char *TAG = "tube";
#ifndef RADAR_WEB
#define RADAR_WEB 0                    // the site's page builds this file too, for the 7"'s twin (web/tube_web.c): 1 there
#endif

#define PW   GFX_PW
#define PH   GFX_PH
#define RAD  MAP_LENS                  // the lens's radius: the screen's height, a margin of 16 each side
_Static_assert(PW == 800 && PH == 480 && SIDE_X + SIDE_W == PW && SIDE_STRIDE == PW, "the tube is drawn for the 7\"");

/* --- the look --- */
typedef struct {
    int turn_ms;                       // a turn of the beam: set by the speed (a hold), not by the look
    int tau;                           // the afterglow, ms: a light falls to a third in it
    int echo, floor, grain, twinkle, outside, beam, rings, dither, colour, blur, labels;
    int digital;                       // 1: the small screens' radar, not a phosphor
    int marks;                         // 1: the range rings and a line every 30 degrees are the beam's own, and fade as the rest
} look_t;

/* the afterglows are the times the looks had in degrees when he saw them: 200 and 90 degrees of a 4 s turn, 140 of a
 * 5 s one */
static const look_t TUBES[3] = {
    // a tube: a long afterglow, the ground dark till the beam lights it, strong sparks
    { .turn_ms = 4000, .tau = 2200, .echo = 110, .floor = 0, .grain = 35, .twinkle = 55, .outside = 16, .beam = 55,
      .rings = 35, .dither = 1, .colour = 0, .blur = 2, .labels = 1, .marks = 1 },
    // the digital one: all steady, the map sharp, the planes silhouettes; the beam a soft light over it
    { .turn_ms = 4000, .tau = 1000, .echo = 90, .floor = 30, .grain = 0, .twinkle = 30, .outside = 22, .beam = 45,
      .rings = 80, .dither = 1, .colour = 0, .blur = 2, .labels = 1, .digital = 1 },
    // soft: a softer ground, more of the beam's own light, weak sparks
    { .turn_ms = 4000, .tau = 1950, .echo = 100, .floor = 14, .grain = 12, .twinkle = 45, .outside = 22, .beam = 70,
      .rings = 30, .dither = 1, .colour = 0, .blur = 3, .labels = 1 },
};
static look_t s_look;

/* the beam's speed, apart from the look: a look taken keeps it. the fast beam has a phosphor of its own, as a ship's
 * fast scope had: a short afterglow, the look's halved, so the whole lens does not glow */
static const int SWEEP_MS[3] = { 8000, 4000, 2000 };
static const int SWEEP_GLOW[3] = { 100, 100, 50 };   // the look's afterglow, % at this speed
static volatile int s_sweep = 1;       // 0 slow, 1 medium, 2 fast

// the afterglow now, ms: the look's, by the phosphor of the beam's speed
static int glow_ms(void)
{
    const int t = s_look.tau * SWEEP_GLOW[s_sweep] / 100;
    return t < 50 ? 50 : t;
}
/* the colour, apart from the look too: the board's (ui.c's three themes, tube_frame), the same in all the windows */
enum { AMBER, EMERALD, SCIFI, COLOURS };           // two phosphors of the real scopes, and a glow of its own
static int    s_colour = AMBER;
static int    s_preset = 1;            // the look: 1..3
/* what the planes and the scope have written on them, apart from the look too */
static volatile int s_show_labels = 1, s_show_lines = 1, s_show_rings = 1;
static volatile int s_behind = 1;      // the ships behind the planes, the planes behind the ships: 0 none, 1 faint, 2 clear
static volatile int s_kind;            // what the glass has at its left: ON_*
static volatile int s_map;             // the left is MAP's: the map over all of it, no beam (map_of); s_kind is then the side's
static volatile int s_sea;             // what the lens shows: 0 the planes, 1 the ships
static const sea_t *s_tab;             // the ships' table in this picture, NULL: none yet, or the lens shows the planes
static volatile int s_side_gen = 1;    // the side's colours: other ones since
static volatile int s_side_set;        // SET is open
static volatile int s_set_page;        // and its page: 0 the look's, then the window's own (tube_set_pages)
static int          s_set_again;       // the keyboard was opened from SET: ON_* + 1, its window opens SET again on the way back
static volatile int s_page;            // the side's page: PG_*
static volatile int s_pressed;         // the key under the finger
static int       s_sel = -1;           // the plane picked, its place in s_pl, -1 none
static int       s_found = -1;         // the one the beam found, shown for a while
static int64_t   s_found_at;
static CORE_BIG uint16_t s_side_new[SIDE_CELLS];      // the side's cells: how often each has changed
static CORE_BIG uint16_t s_side_has[3][SIDE_CELLS];   // and the count each frame has it at
static int       s_side_take;          // the cores take them in turn
static uint16_t *s_pan;                // the side as it stands: the right of s_out

static int       s_raw[3];             // the frame holds another page's picture: all of it is painted first
static volatile int s_on;              // the tube has the screen
static volatile int s_mk_stop;         // it is leaving: a map being made is given up

/* --- the place: home at a zoom, or the point SHIPS looks at --- */
static int    s_z;                     // 0: none yet
static float  s_at_lat, s_at_lon;      // it
static double s_wx, s_wy;              // it in the world's pixels at s_z
static float  s_kmpx;                  // a pixel, in km
static int    s_cx, s_cy;              // the lens's middle on the screen

static double merc_y(double lat, double w)
{
    const double f = lat * M_PI / 180.0;
    return (1.0 - log(tan(f) + 1.0 / cos(f)) / M_PI) / 2.0 * w;
}

static float place_in(float lat, float lon, int z, double *wx, double *wy)       // a pixel there, in km
{
    const double w = 256.0 * (double)(1u << z);
    *wx = ((double)lon + 180.0) / 360.0 * w;
    *wy = merc_y((double)lat, w);
    return map_px_km(lat, z);
}

static void place_at(int z)
{
    s_z = z;
    s_kmpx = place_in(s_at_lat, s_at_lon, z, &s_wx, &s_wy);
}

/* --- what the light is worked out from: a node every other pixel of every other row over the lens's square, each with
 * its echo, its coast and its bearing from the lens's middle. the pixels between the nodes take their mean --- */
#define NB    (RAD + 4)                // the nodes across the lens's square, and down it
#define BAND  16                       // the rows a core draws at a time
static uint8_t  s_order[PH / BAND];    // the bands with lens in them, the middle ones first
static int      s_nband;
static int      s_take;                // the next of them to draw: either core takes it
#define AN_N  (NB / 8 + 2)             // a node row's bearings kept: every 8th node's; between them they go straight
#define NEARN 52                       // round the middle, where straight would bend: each node's own
static uint8_t  *s_nd;                 // NB x NB: a node's echo / 2, the bit 7 set on a coast
#define GRAIN_N 2048
static uint8_t  *s_grain;              // the nodes' own noise: a row takes NB of it, each row from another place
static uint16_t *s_an;                 // AN_N a node row: the bearing, 1/65536 of a turn, clockwise from north
static uint16_t *s_near;               // NEARN x NEARN nodes' own, from node (s_nu0, s_nw0)
static int       s_bx0, s_by0;         // node (0, 0)'s pixel: both even
static int       s_nu0, s_nw0;
/* the map, north up, a pixel a pixel, home at (SCX, SCY): as wide as the desk, and high enough round the lens for the
 * corners of the glass's left part, however it is turned */
#define SW   800
#define SH   704
#define SCX  400
#define SCY  352
#define CLS_ROW (SW / 2)               // the bytes of its row: 4 bits a pixel, as core/map.h has them, the left one's the lower
// its echo, softened: one of two pixels by two. (0, 0) of it are the map's pixels 1 and 2 of the rows 0 and 1, as the cells below are
#define EW   (SW / 2)
#define EH   (SH / 2)
/* and for the nodes a cell every two pixels of it, the lens's middle in the middle: the echo / 2, the bit 7 set where a
 * coast is. small enough for the cache: taken from the big one the nodes turned three times as slow */
#define CELLS 256
static uint8_t  *s_src;                // CELLS x CELLS
static uint16_t  s_up;                 // the bearing at the top of the screen, 1/65536 of a turn
static float     s_uc = 1.0f, s_us;    // its cosine and sine
static uint16_t  s_up_want;      // where the finger wants it
static int       s_turning;           // a finger turns it
static int       s_nd_old;             // the nodes' echo is of another turn or map: taken again in the next picture
#define OUT_ROWS 8
#define OUT_N    (PH / OUT_ROWS)
static int       s_out_take = OUT_N;   // the next rows of the outside to paint; OUT_N: all painted
static uint16_t  s_out_up;             // the turn they are painted at
static CORE_BIG uint16_t s_outv[256];          // the outside's light by its echo
static int64_t   s_spare_until;        // the cores paint the outside till then
/* the digital look's ground: each kind's light, the small screens' (their core/ui_scope.c). north up in tiles of 8 x 8, a
 * cache line each, so it can be walked in any direction; and as the lens stands on the screen, row after row */
#define DW     480                     // across and down, the lens's middle in the middle
#define DT     (DW / 8 + 1)            // the tiles across: an odd number, or a walk down the map meets the same few places of
                                       // the cache again and again (64 of them: 64 ms a picture at some turns)
#define DM_SIZE (DT * (DW / 8) * 64)
#define DM_AT(x, y) ((((y) >> 3) * DT + ((x) >> 3)) << 6 | ((y) & 7) << 3 | ((x) & 7))
#define LW     (2 * NB)
static uint8_t  *s_dm;                 // DW x DW, in tiles: DM_AT
static CORE_BIG uint16_t s_dmx[DW];            // a column's part of DM_AT, and a row's: a turn asks for each pixel's
static CORE_BIG uint32_t s_dmy[DW];
static uint8_t  *s_lens;               // LW x LW, from the pixel (s_bx0, s_by0)
/* MAP's ground (s_map): made as the digital look's, brighter and with the names, wide enough for all of the glass's left at
 * any turn, home in its middle. there is one of it: the tiles are read in it while it is made, and the glass meanwhile shows
 * the one it had, s_mg, the ground as the glass stands, a pixel a pixel, which each picture is drawn from */
#define DMW      SW                    // across: all of the map, for all of the glass with the side away, home 400 from its ends
#define DMH      SH                    // and down: turned a quarter the glass's ends are 48 pixels past it, ground with no map
#define DTM      (DMW / 8 + 1)         // odd, as DT
#define DMM_SIZE (DTM * (DMH / 8) * 64)
#define DMM_AT(x, y) ((((y) >> 3) * DTM + ((x) >> 3)) << 6 | ((y) & 7) << 3 | ((x) & 7))
#define MAP_GLOW (DMW / 2 * (DMH / 2) + DMW / 2)       // the big roads' glow while it is made: a pixel two by two, and a line of it
#define MGW      SIDE_X                // the left's width
#define MAP_X    (SIDE_X / 2)          // home on MAP: in the middle of the left
#define MAP_XA   (PW / 2)              // and with the side away: in the middle of the glass
#define MG_ROW   (PW * 2)              // s_mg from row to row: in the left of s_out's rows, which MAP leaves unused
_Static_assert(DMW % 8 == 0 && DMH % 8 == 0 && PW <= SIDE_X * 2, "MAP's ground in whole tiles; the glass's clear of the side's picture");
static uint8_t  *s_mg;                 // s_mw x PH, MG_ROW from row to row
static int       s_mw = MGW;           // MAP's width on the glass: the left's, or all of it with the side away
static int       s_mg_cx = MAP_X, s_mg_w = MGW;    // home on s_mg, and its width, as it was taken
static float     s_mg_kmpx;            // the range and the turn it was taken at; 0: none
static uint16_t  s_mg_up;
static int       s_mg_old = 1;         // MAP's ground is new: taken again
static int       s_mg_mode;            // this picture's: 0 as it is, 1 taken again from MAP's ground, 2 as it was, turned and scaled
static uint8_t  *s_glow;               // MAP's: MAP_GLOW, in the lens's room
/* CLASSIC, MAP's other look (cfg.look): the light paper map in OpenStreetMap's own colours, as the small boards paint it
 * (core/ui_scope.c ground_paint). its ground keeps a kind where the dark one keeps a light: PAPER_AT on a kind, the coast and
 * home their own, 9 where no map is, as there. what is drawn over it is mixed into its colour (paper_mix): the labels dark in
 * a light halo, as the map's own names are; the leaders, the trails and the rings dark */
enum { PAPER_COAST = 1, PAPER_HOME = 2, PAPER_AT = 16 };
#define PAPER_LANDS (1 << M_LAND | 1 << M_WOOD | 1 << M_GREEN | 1 << M_URBAN | 1 << M_BUILDING)    // what water by them is a coast
#define C565(r, g, b) (uint16_t)(((r) * 31 + 127) / 255 << 11 | ((g) * 63 + 127) / 255 << 5 | ((b) * 31 + 127) / 255)
#define PAPER_HALO C565(250, 250, 247)         // round a label's letters
#define PAPER_INK  C565(38, 44, 60)            // the letters, the lines
#define PAPER_RING C565(84, 92, 110)           // the range rings
static const uint16_t PAPER_RGB[32] = {
    [9] = C565(236, 233, 226), [PAPER_COAST] = C565(110, 160, 196), [PAPER_HOME] = C565(200, 30, 150),
    [PAPER_AT + M_LAND] = C565(242, 239, 233), [PAPER_AT + M_WATER] = C565(170, 211, 223), [PAPER_AT + M_WOOD] = C565(173, 209, 158),
    [PAPER_AT + M_GREEN] = C565(205, 235, 176), [PAPER_AT + M_URBAN] = C565(224, 223, 223), [PAPER_AT + M_BUILDING] = C565(217, 208, 201),
    [PAPER_AT + M_ROAD] = C565(255, 255, 255), [PAPER_AT + M_MAJOR] = C565(252, 214, 164), [PAPER_AT + M_MOTOR] = C565(232, 146, 162),
    [PAPER_AT + M_RAIL] = C565(112, 112, 112), [PAPER_AT + M_BORDER] = C565(172, 70, 172), [PAPER_AT + M_TEXT] = C565(40, 40, 40),
    [PAPER_AT + M_AERO] = C565(187, 187, 204), [PAPER_AT + M_HALO] = C565(246, 245, 241), [PAPER_AT + M_SOFT] = C565(40, 40, 40),
    [PAPER_AT + M_NONE] = C565(236, 233, 226),
};
/* and as dark as the picture is drawn (gfx.h gfx_k): the table, the halo, the letters, the rings. s_dim is the tube's own of it,
 * taken between two pictures with the colours made by it (look_take) */
static DRAM_ATTR uint16_t s_paper[32], s_paper_halo, s_paper_ink, s_paper_ring;
static int       s_dim = 256;

static uint16_t dim565(uint16_t c)
{
    const int r = ((c >> 11) * s_dim + 128) >> 8, g = ((c >> 5 & 63) * s_dim + 128) >> 8, b = ((c & 31) * s_dim + 128) >> 8;
    return (uint16_t)(r << 11 | g << 5 | b);
}

static void paper_make(void)
{
    for (int i = 0; i < 32; i++) {
        s_paper[i] = dim565(PAPER_RGB[i]);
    }
    s_paper_halo = dim565(PAPER_HALO);
    s_paper_ink = dim565(PAPER_INK);
    s_paper_ring = dim565(PAPER_RING);
}
static int       s_classic;            // the person's look is CLASSIC: MAP's map is made for it (made_want), drawn as made (s_made)

static inline __attribute__((always_inline)) uint16_t paper_mix(uint32_t o, uint32_t ink, uint32_t a)    // ink over o, a of 32
{
    const uint32_t M = 0x07E0F81F;
    o = (o | o << 16) & M;
    ink = (ink | ink << 16) & M;
    o = ((o * (32 - a) + ink * a) >> 5) & M;
    return (uint16_t)(o | o >> 16);
}
/* the side put away by its tab (tube_set_t away, a bit each window): the picture has all of the glass, MAP the map over it,
 * a page the glass's middle with its own dark round it. a plane picked brings the side out and let go it goes again; out for
 * a pick MAP's home stays where it was, unless the plane would be under the side. what is picked on a page does not: its
 * picture shows it */
enum { AWAY_RADAR = 1, AWAY_SHIPS = 2, AWAY_MAP = 4, AWAY_WEATHER = 8, AWAY_AIR = 16, AWAY_SKY = 32, AWAY_ALL = 63 };
static volatile int s_side_out = 1;    // the side is on the glass now: the side's task looks too
static int       s_tab_on;             // this window has the tab: its side can go away
static int       s_map_hx = MAP_X;     // home on MAP while the side is out
/* the lens: its middle in the left's middle with the side out, in the glass's with it away. there its strips begin LENS_SX0
 * into the glass (s_sx0), and a core's row of light in s_rows is taken from there too */
#define LENS_X   247                   // 0.618 of the width, the lens in its middle
#define LENS_XA  401                   // odd as 247 is: the ground made for the one is the other's; the outside's 800 fit the glass
#define LENS_SX0 160
static int       s_sx0;                // the strips' first column on the glass
#define PAGE_XA  (LENS_XA - LENS_X)    // a page's left on the glass with the side away: its middle, SKY's dome, where the lens's is
/* the tab: a key of the side's look with three dots (tube_side.c side_tab), on the golden line while the side is out and at
 * the glass's edge while it is away; lit while pressed. the finger's room round it is wider (tab_hit) */
#define TAB_W  18
#define TAB_H  76
#define TAB_Y  ((PH - TAB_H) / 2)
#define TAB_X(out) ((out) ? SIDE_X - TAB_W : PW - TAB_W)
#define K_TAB  K_END                   // its key, past the side's own
_Static_assert((TAB_X(1) & 3) == (TAB_X(0) & 3), "the tab's dither is the same at either place");
_Static_assert(TAB_Y % 2 == 0 && TAB_H % 2 == 0, "the tab's rows are pairs of the lens's outside's");
_Static_assert(DOME_X == LENS_X && TAB_X(1) + TAB_W <= LEFT_W && TAB_X(0) >= PAGE_XA + LEFT_W, "a page's tab: at the left's edge, or right of it");
static uint32_t *s_tabpx;              // TAB_W x TAB_H: a pixel's colour | how much of it is over the picture, of 32, << 16
static int       s_tab_made = -1;      // as it was made: pressed or not; -1 to be made, in the look's colours
static int       s_tab_no;             // made so often: a page's frames have it put on again (tab_page)

/* a row of the tab over a row of the picture, o at its first pixel: each of its pixels mixed in by how much it covers */
static inline __attribute__((always_inline)) void tab_over(uint16_t *o, const uint32_t *tp)
{
    const uint32_t M = 0x07E0F81F;
    for (int i = 0; i < TAB_W; i++) {
        const uint32_t a = tp[i] >> 16;
        uint32_t u = o[i], c = tp[i] & 0xFFFFu;
        u = (u | u << 16) & M;
        c = (c | c << 16) & M;
        u = ((u * (32 - a) + c * a) >> 5) & M;
        o[i] = (uint16_t)(u | u >> 16);
    }
}
#define FINE_ROWS 8
#define FINE_N    (LW / FINE_ROWS)
#define FINE_NM   (PH / FINE_ROWS)     // MAP's: as many as it has; set to it, either is done
_Static_assert(FINE_NM >= FINE_N, "MAP's rows are the more");
static int       s_fine_take = FINE_NM; // the next rows of the lens to take again between the map's pixels, once it stands turned
static int       s_fine_due;
/* a pixel of the rings or the rim in a word: its column | how much of it, 0..31, << 10 | the rim << 15 | its bearing << 16 */
#define LIT_X(w)   ((int)((w) & 1023))
#define LIT_V(w)   ((int)(((w) >> 10) & 31))
#define LIT_RIM    0x8000u
#define MAX_LIT 12000
static uint32_t *s_lit;                // the rings' and the rim's pixels in the lens, row after row
static uint16_t *s_lit0;               // PH + 1: where each row's start in s_lit
static uint16_t *s_out;                // the picture outside the lens, still
static uint8_t  *s_cls;                // the ground's kind, SW x SH: the map itself, there as long as the board is on
static uint8_t  *s_e;                  // the echo, softened, EW x EH
static int16_t  *s_xa, *s_xb;          // the lens's pixels on each row (none: xa > xb)
#define NFB 3
static uint16_t *s_buf[NFB];           // the panel's frames
/* the glass turned over (SET SCREEN), as it was when the tube came: all is drawn the right way up, and only what is written to
 * a frame goes the other way round, pixel i (y * PW + x) to PW * PH - 1 - i */
static int       s_turned;
static inline int on_frame(int i) { return s_turned ? PW * PH - 1 - i : i; }
static void run_to(uint16_t *fb, int i, const uint16_t *from, int n)            // a run of a frame's pixels, and to the PSRAM
{
    frame_run(fb, i, from, n, s_turned);
    disp_tube_written(fb + (s_turned ? PW * PH - i - n : i), (size_t)n * 2);
}

// the ground's echo by its kind: water gives none, runways little (they are flat), towns the most
// from the sea the land is one thing, and the harbours on it
static const uint8_t ECHO[2][16] = {
    { [M_LAND] = 38, [M_WATER] = 0, [M_WOOD] = 95, [M_GREEN] = 55, [M_URBAN] = 140, [M_BUILDING] = 205,
      [M_ROAD] = 115, [M_MAJOR] = 165, [M_MOTOR] = 195, [M_RAIL] = 135, [M_BORDER] = 38, [M_TEXT] = 38,
      [M_AERO] = 14, [M_HALO] = 38, [M_SOFT] = 38, [M_NONE] = 0 },
    { [M_LAND] = 62, [M_WATER] = 0, [M_WOOD] = 78, [M_GREEN] = 66, [M_URBAN] = 105, [M_BUILDING] = 140,
      [M_ROAD] = 70, [M_MAJOR] = 82, [M_MOTOR] = 90, [M_RAIL] = 74, [M_BORDER] = 62, [M_TEXT] = 62,
      [M_AERO] = 50, [M_HALO] = 62, [M_SOFT] = 62, [M_NONE] = 0 },
};

typedef struct { const uint8_t *p; uint32_t len, at; } memsrc_t;
typedef struct { int sx0, sy0; uint8_t cls[256]; uint32_t last_rgb; int last_cls; } dec_t;

static int mem_read(void *ctx, uint8_t *buf, int cap)
{
    memsrc_t *m = ctx;
    uint32_t n = m->len - m->at;
    if (n > (uint32_t)cap) {
        n = (uint32_t)cap;
    }
    memcpy(buf, m->p + m->at, n);
    m->at += n;
    return (int)n;
}

static int dec_head(void *ctx, const png_info_t *in)
{
    dec_t *c = ctx;
    if (in->w != 256 || in->h != 256) {
        return 0;
    }
    for (int i = 0; i < in->npal; i++) {
        c->cls[i] = (uint8_t)map_class(in->pal[i][0], in->pal[i][1], in->pal[i][2]);
    }
    c->last_rgb = 0xFFFFFFFFu;
    return 1;
}

static void dec_row(void *ctx, const png_info_t *in, int y, const uint8_t *row)
{
    dec_t *c = ctx;
    const int sy = c->sy0 + y;
    if (sy < 0 || sy >= SH) {
        return;
    }
    uint8_t *to = s_cls + sy * CLS_ROW;
    int left = 0;
    for (int x = 0; x < 256; x++) {
        const int sx = c->sx0 + x;                     // even with x: a byte is one tile's, whoever reads the other
        if (sx < 0 || sx >= SW) {
            continue;
        }
        const uint8_t *px = row + x * in->bpp;
        int k;
        if (in->type == 3) {
            k = c->cls[px[0]];
        } else {
            int r, g, b;
            if (in->type < 2 || in->type == 4) {
                r = g = b = px[0];
            } else {
                r = px[0];
                g = px[1];
                b = px[2];
            }
            const uint32_t rgb = (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
            if (rgb != c->last_rgb) {
                c->last_rgb = rgb;
                c->last_cls = map_class(r, g, b);
            }
            k = c->last_cls;
        }
        if (sx & 1) {
            to[sx >> 1] = (uint8_t)(k << 4 | left);
        } else {
            left = k;
        }
    }
}

static void lens_middle(void)
{
    s_cx = s_map ? (s_side_out ? s_map_hx : MAP_XA) : s_side_out ? LENS_X : LENS_XA;   // MAP's home, or the lens's, in the left or the glass
    s_cy = PH / 2;
}

static uint16_t bearing16(float fx, float fy)
{
    float a = atan2f(fx, -fy);
    if (a < 0) {
        a += 2.0f * (float)M_PI;
    }
    return (uint16_t)(int)(a * (65536.0f / (2.0f * (float)M_PI)));
}

static float cover(float d, float half) { const float c = 1.0f - fabsf(d) / half; return c < 0 ? 0 : c; }

/* the tables the light is worked out with, and the node rows of the band each core is at: in the strips' buffers */
#define PAST_N 2048                    // by how far the beam has gone past: so many steps a turn
#define PAST(d) ((d) >> 5)
typedef struct {
    uint16_t col[16][1024];            // the colour of each light (0..1023), dithered, for each of 16 places in a 4x4
    struct {
        uint16_t pers;                 // a lit pixel's light by how far the beam has gone past it, Q8
        uint16_t beam;                 // the beam's own light, 0..1023
        uint16_t pe;                   // pers times the echo's gain, Q8
        uint16_t coast;                // a coast's light
    } past[PAST_N];
    uint8_t  tw[256];                  // the ground's twinkle: what of its echo a pass leaves, Q8 (256: all)
    uint16_t ga[256];                  // a speck of grain's light, before it fades
    uint16_t fl[128];                  // the ground always lit, by echo / 2
} lut_t;
#define ROW_W 480                      // the lens's pixels, from the strips' first column (s_sx0)
typedef struct {
    int16_t node[2][BAND / 2 + 1][NB + 1];             // a band's node rows, each core's; one more column, its last
    int16_t extra[2][ROW_W];           // the rings', the rim's and the planes' light on a row's pixels: 0 between rows
    int16_t lit_x[2][ROW_W];           // the pixels of the row with some
} rows_t;
static lut_t  *s_L;
static rows_t *s_rows;
static size_t  s_L_room, s_rows_room;  // the buffers' sizes: all of them 0 again when the tube leaves
#define s_col     (s_L->col)
#define s_tw      (s_L->tw)
#define s_ga      (s_L->ga)
#define s_fl      (s_L->fl)

/* --- the map: the tiles round home into the ground's kinds, once for a place and a zoom, and from them the ground as
 * the look wants it. it takes the two workers a second or so, beside the picture: till then the old map stands in, taken
 * at the new range's scale. tiles that came since are put in, and the ground is made again. where one has not come yet the
 * map is the old one's, larger or smaller (map_over): on slow WiFi there were holes the shape of the tiles, for a minute --- */
typedef struct { int z, blur, glow, odd, sea, map; double wx, wy; float kmpx; uint32_t came; } made_t;   // no gaps: compared as bytes. map: MAP's, 2 CLASSIC's
static made_t       s_made, s_doing;   // the map shown; the one being made
static volatile int s_making;          // 1 the workers are at it, 2 it is ready
static float        s_map_k = 1.0f;    // the map's pixels a pixel of the screen: not 1 while an old map stands in
static uint8_t     *s_dm2, *s_src2;    // where the new one goes
#if RADAR_WEB
#define s_mk_n 1                       // in the page one, which makes it all at once (makers_go)
#else
#define s_mk_n 2                       // how many make it
#endif
static int          s_mk_at, s_mk_left, s_mk_wait[4];
static int          s_mk_new;          // it has tiles the last one had not
static int64_t      s_mk_from;
static SemaphoreHandle_t s_mk_go[2];
static uint32_t     s_in_cls;          // which tiles s_cls has, a bit each as map_grid counts them
static int          s_lent;            // and under those that have not come it has another zoom's, of the same place
static float        s_over_k;          // to do before the tiles: the old one's pixels in one of the new's; -1 another place, 0 nothing
static made_t       s_cls_of;          // the place and the zoom it is of
static float        s_cls_lat, s_cls_lon;
static volatile int s_cls_whole;       // all the kept tiles there were are in it
static int          s_mk_alone;        // only the map is made: the lens is not on the glass
static uint8_t     *s_mk_room;         // what reading the tiles takes: then from the heap

/* what the fetch task is asked for, and what it said. under s_ask_mux */
typedef struct { uint32_t id; int z; double wx, wy; } ask_t;           // z 0: nothing
static portMUX_TYPE s_ask_mux = portMUX_INITIALIZER_UNLOCKED;
static ask_t        s_ask;
static tile_id_t    s_bad[4];          // kept tiles that would not read: the fetch task drops them
static int          s_nbad;
static volatile uint32_t s_came;       // counts the times tiles came for the place asked for
static volatile int s_tiles_kept;      // some of its tiles are kept: there is a map to make
static volatile int s_refused;         // home's country is one no map is asked for
static int          s_miss;            // the desk's map wants tiles there are not: the fetch task is to be woken

// the map's left edge and its top in the world's pixels. the left even: the two pixels of a byte are one tile's
static int edge_x(double wx) { return 2 * (int)lround(wx * 0.5) - SCX; }
static int edge_y(double wy) { return (int)lround(wy) - SCY; }

#define TILES_MOST 20                  // SW by SH touches 5 by 4 of them at the most
static void map_grid(double wx, double wy, int *tx0, int *ty0, int *nx, int *ny)
{
    const int ox = edge_x(wx), oy = edge_y(wy);
    *tx0 = (int)floor(ox / 256.0);
    *ty0 = (int)floor(oy / 256.0);
    *nx = (int)floor((ox + SW - 1) / 256.0) - *tx0 + 1;
    *ny = (int)floor((oy + SH - 1) / 256.0) - *ty0 + 1;
}

// the tiles of a place, the middle's first
static int tiles_of(const ask_t *a, tile_id_t *t)
{
    int tx0, ty0, nx, ny, n = 0;
    float far[TILES_MOST];
    map_grid(a->wx, a->wy, &tx0, &ty0, &nx, &ny);
    for (int k = 0; k < nx * ny && n < TILES_MOST; k++) {
        const tile_id_t id = { a->z, tx0 + k % nx, ty0 + k / nx };
        const float dx = (float)((id.x + 0.5) * 256.0 - a->wx), dy = (float)((id.y + 0.5) * 256.0 - a->wy), d = dx * dx + dy * dy;
        if (id.y < 0 || id.y >= 1 << a->z) {
            continue;
        }
        int i = n++;
        for (; i > 0 && far[i - 1] > d; i--) {
            far[i] = far[i - 1];
            t[i] = t[i - 1];
        }
        far[i] = d;
        t[i] = id;
    }
    return n;
}

static made_t made_want(void)
{
    made_t w;
    memset(&w, 0, sizeof w);
    w.z = s_z;
    w.wx = s_wx;
    w.wy = s_wy;
    w.kmpx = s_kmpx;
    w.blur = s_look.blur;
    w.glow = s_look.colour == SCIFI && !s_sea && !(s_map && s_classic);
    w.odd = s_cx & 1;
    w.sea = s_sea;
    w.map = s_map ? 1 + s_classic : 0;
    w.came = s_came;
    return w;
}

static void mk_meet(int k)                             // all the makers here before any goes on
{
    __atomic_fetch_add(&s_mk_wait[k], 1, __ATOMIC_ACQ_REL);
    while (__atomic_load_n(&s_mk_wait[k], __ATOMIC_ACQUIRE) < s_mk_n) {
        vTaskDelay(1);
    }
}

static void map_decode(int part)
{
    /* what reading takes, 32 KB of a PNG's window and the file, lies where the new ground comes after it: from the heap it
     * was some 180 KB for the two, just when the planes and the ships come in */
    enum { MINE = DM_SIZE / 2, WINDOW = 32768 };
    uint8_t *const window = (s_mk_alone ? s_mk_room : s_dm2) + part * MINE, *const file = window + WINDOW;
    const int ox = edge_x(s_doing.wx), oy = edge_y(s_doing.wy);
    int tx0, ty0, nx, ny;
    map_grid(s_doing.wx, s_doing.wy, &tx0, &ty0, &nx, &ny);
    for (;;) {
        const int t = __atomic_fetch_add(&s_mk_at, 1, __ATOMIC_RELAXED);
        if (t >= nx * ny || s_mk_stop) {
            break;
        }
        if (s_in_cls >> t & 1) {                       // it is there from the last time
            continue;
        }
        const tile_id_t id = { s_doing.z, tx0 + t % nx, ty0 + t / nx };
        dec_t d;
        d.sx0 = id.x * 256 - ox;
        d.sy0 = id.y * 256 - oy;
        uint32_t len = 0;
        uint8_t *png = tiles_copy(&id, file, MINE - WINDOW, &len);
        if (!png) {
            continue;
        }
        memsrc_t m = { png, len, 0 };
        const int r = png_decode_with(mem_read, &m, dec_head, dec_row, &d, window, WINDOW);
        if (png != file) {
            free(png);
        }
        if (r == PNG_OK) {
            __atomic_fetch_or(&s_in_cls, 1u << t, __ATOMIC_RELAXED);
        } else if (r == PNG_BAD) {
            portENTER_CRITICAL(&s_ask_mux);
            if (s_nbad < 4) {
                s_bad[s_nbad++] = id;
            }
            portEXIT_CRITICAL(&s_ask_mux);
        }
    }
}

/* what lies round a letter, a pixel each way: M_HALO, as core/map.c's halos have it for the other boards. the desk and MAP write
 * the names light on dark, and without it each stood in a hole with a glow round it. no letter is made here, so the two
 * makers may be at it side by side, and it may be done again when more tiles have come */
static void map_halos(int part)
{
    static CORE_BIG uint8_t letter[2][3][SW];
    uint8_t (*const l)[SW] = letter[part];
    const int from = part * SH / s_mk_n, to = (part + 1) * SH / s_mk_n;
    for (int y = from - 1; y <= to; y++) {
        uint8_t *in = l[(y + 3) % 3];
        memset(in, 0, SW);
        if (y >= 0 && y < SH) {
            const uint8_t *c = s_cls + y * CLS_ROW;
            for (int x = 0; x < SW; x += 2) {
                const int a = c[x >> 1] & 15, b = c[x >> 1] >> 4;
                in[x] = a == M_TEXT || a == M_SOFT;
                in[x + 1] = b == M_TEXT || b == M_SOFT;
            }
        }
        if (y <= from) {
            continue;
        }
        const uint8_t *mid = l[(y + 2) % 3];           // row y - 1, all three round it there
        uint8_t *c = s_cls + (y - 1) * CLS_ROW;
        int was = 0, now = l[0][0] | l[1][0] | l[2][0];
        for (int x = 0; x < SW; x++) {
            const int next = x + 1 < SW ? l[0][x + 1] | l[1][x + 1] | l[2][x + 1] : 0;
            if ((was | now | next) && !mid[x]) {
                const int up = x & 1 ? 4 : 0, k = c[x >> 1] >> up & 15;
                if (k != M_NONE) {
                    c[x >> 1] = (uint8_t)((c[x >> 1] & ~(15 << up)) | M_HALO << up);
                }
            }
            was = now;
            now = next;
        }
    }
}

/* the map's rows as the lens reads them, a byte a pixel, without the names: a radar writes none, and turned they could not
 * be read. where a letter is, the ground left of it goes on. a few rows are kept, a maker goes down the map */
typedef struct { int at[8]; uint8_t row[8][SW + 4]; } rows8_t;      // two more at each end: MAP's ground reaches the map's
static CORE_BIG rows8_t s_rows8[2];

static rows8_t *rows8(int k)
{
    for (int i = 0; i < 8; i++) {
        s_rows8[k].at[i] = -1;
    }
    return &s_rows8[k];
}

static const uint8_t *cls_row(rows8_t *w, int y)
{
    uint8_t *r = w->row[y & 7] + 2;
    if (w->at[y & 7] == y) {
        return r;
    }
    w->at[y & 7] = y;
    const uint8_t *c = s_cls + y * CLS_ROW;
    uint8_t last = M_LAND;
    for (int x = 0; x < SW; x++) {
        const uint8_t k = (uint8_t)(x & 1 ? c[x >> 1] >> 4 : c[x >> 1] & 15);
        r[x] = k;
        if (k == M_TEXT || k == M_SOFT || k == M_HALO || k == M_BORDER) {
            r[x] = last;
        } else if (k <= M_BUILDING) {                  // a field, a town: not a road, it would be a bar across the name
            last = k == M_BUILDING ? M_URBAN : k;
        }
    }
    r[-2] = r[-1] = r[0];                              // past the map's ends as at them
    r[SW] = r[SW + 1] = r[SW - 1];
    return r;
}

static const uint8_t *cls_rowc(rows8_t *w, int y) { return cls_row(w, y < 0 ? 0 : y > SH - 1 ? SH - 1 : y); }    // MAP's reach the map's edge

/* the map there is taken over to another zoom of the same place, in place: the new one's tiles are read over it. larger, a pixel
 * is taken from nearer home, so from the ends in; smaller from further out, so from home out: none is taken from where the
 * new one is already. without the names: they would be twice as big, or not to be read */
static void map_over(float k)          // k: the old one's pixels in one of the new's
{
    if (k < 0) {                                       // another place: nothing of it stays
        memset(s_cls, M_NONE << 4 | M_NONE, CLS_ROW * SH);
        return;
    }
    rows8_t *const w = rows8(0);
    const int step = (int)lroundf(k * 4096.0f), x0 = (SCX << 12) + (int)lroundf((0.5f - (float)SCX) * k * 4096.0f);
    for (int n = 0; n < SH; n++) {
        const int i = k < 1.0f ? n >> 1 : SCY - 1 - (n >> 1), y = n & 1 ? SH - 1 - i : i;       // a row over home, one under it
        const int from = (int)floorf((float)SCY + ((float)(y - SCY) + 0.5f) * k);
        uint8_t *c = s_cls + y * CLS_ROW;
        if ((unsigned)from >= SH) {
            memset(c, M_NONE << 4 | M_NONE, CLS_ROW);
            continue;
        }
        const uint8_t *r = cls_row(w, from);
        for (int x = 0, at = x0; x < SW; x += 2, at += 2 * step) {
            const int a = at >> 12, b = (at + step) >> 12;
            c[x >> 1] = (uint8_t)(((unsigned)a < SW ? r[a] : M_NONE) | ((unsigned)b < SW ? r[b] : M_NONE) << 4);
        }
    }
}

static int raw_at(int x, int y)        // a pixel's kind as the map has it, its names too; M_NONE past it
{
    return (unsigned)x < SW && (unsigned)y < SH ? s_cls[y * CLS_ROW + (x >> 1)] >> (x & 1 ? 4 : 0) & 15 : M_NONE;
}

/* MAP's: the line a pixel of the map (x, y) is of goes on out of the 17 x 17 square round it: followed from it through its
 * own kind, it comes to the square's edge. a peak's little triangle, which the tiles draw in a brown nearest a motorway's,
 * does not, however near the next one stands. the walk's marks are the maker's, on its stack: a walk's number in them */
enum { WALK_REACH = 8, WALK_SIDE = 2 * WALK_REACH + 1 };
typedef struct { uint16_t seen[WALK_SIDE * WALK_SIDE], todo[WALK_SIDE * WALK_SIDE], gen; } walk_t;
static int line_goes_on(walk_t *wk, int x, int y, int k)
{
    if (++wk->gen == 0) {                              // the marks of 65535 walks before: cleared
        memset(wk->seen, 0, sizeof wk->seen);
        wk->gen = 1;
    }
    int n = 0;
    wk->todo[n++] = WALK_REACH * WALK_SIDE + WALK_REACH;
    wk->seen[WALK_REACH * WALK_SIDE + WALK_REACH] = wk->gen;
    while (n) {
        const int at = wk->todo[--n], i = at % WALK_SIDE, j = at / WALK_SIDE;
        if (i == 0 || j == 0 || i == WALK_SIDE - 1 || j == WALK_SIDE - 1) {
            return 1;
        }
        for (int dj = -1; dj <= 1; dj++) {
            for (int di = -1; di <= 1; di++) {
                const int q = (j + dj) * WALK_SIDE + i + di;
                if (wk->seen[q] != wk->gen && raw_at(x + i + di - WALK_REACH, y + j + dj - WALK_REACH) == k) {
                    wk->seen[q] = wk->gen;
                    wk->todo[n++] = (uint16_t)q;
                }
            }
        }
    }
    return 0;
}

/* the ground's echo, softened as the look wants, and its coasts */
#define ROWS_MOST 8
static void echo_make(void)
{
    /* softened by 1 2 1 both ways, two or three times: across each row as it comes, its pixels then in twos; down in one go
     * with the rows of twos, so 1 5 10 10 5 1 or 1 7 21 35 35 21 7 1 of them */
    static CORE_BIG uint8_t  row[SW];
    static CORE_BIG uint16_t twos[ROWS_MOST][EW];
    static const uint8_t DOWN[4][ROWS_MOST] = { { 1, 1 }, { 1, 3, 3, 1 }, { 1, 5, 10, 10, 5, 1 }, { 1, 7, 21, 35, 35, 21, 7, 1 } };
    const int p = s_doing.blur < 0 ? 0 : s_doing.blur > 3 ? 3 : s_doing.blur, n = 2 * p + 2, half = 1 << (2 * p + 1);
    rows8_t *const w = rows8(0);
    for (int y = -p, Y = 0; Y < EH && !s_mk_stop; y++) {
        const uint8_t *c = cls_row(w, y < 0 ? 0 : y > SH - 1 ? SH - 1 : y);
        for (int x = 0; x < SW; x++) {
            row[x] = ECHO[s_doing.sea][c[x] & 15];
        }
        for (int k = 0; k < p; k++) {
            int a = row[0], b = row[0];
            for (int x = 0; x < SW; x++) {
                const int d = row[x < SW - 1 ? x + 1 : x];
                row[x] = (uint8_t)((a + 2 * b + d + 2) >> 2);
                a = b;
                b = d;
            }
        }
        uint16_t *to = twos[(y + p) % n];
        for (int x = 0; x < EW; x++) {
            to[x] = (uint16_t)(row[2 * x + 1] + row[2 * x + 2 < SW ? 2 * x + 2 : SW - 1]);
        }
        if (y != 2 * Y + 1 + p) {                      // not all of its rows yet
            continue;
        }
        uint8_t *o = s_e + Y++ * EW;
        for (int x = 0; x < EW; x++) {
            int e = half;
            for (int k = 0; k < n; k++) {
                e += twos[(y + p + 1 + k) % n][x] * DOWN[p][k];
            }
            o[x] = (uint8_t)(e >> (2 * p + 2));
        }
    }
    for (int j = 0; j < CELLS && !s_mk_stop; j++) {                  // north up a cell falls on a node: the middle's odd pixel kept in mind
        for (int i = 0; i < CELLS; i++) {
            const int e = s_e[(SCY / 2 + j - CELLS / 2) * EW + SCX / 2 + i - CELLS / 2];
            int coast = 0;
            for (int q = 0; q < 4; q++) {
                const int x = SCX + 2 * (i - CELLS / 2) + s_doing.odd + (q & 1), y = SCY + 2 * (j - CELLS / 2) + (s_cy & 1) + (q >> 1);
                const uint8_t *c = cls_row(w, y) + x;
                if (*c == M_WATER) {
                    const uint8_t n4[4] = { c[-1], c[1], cls_row(w, y - 1)[x], cls_row(w, y + 1)[x] };
                    for (int k = 0; k < 4; k++) {
                        coast |= n4[k] != M_WATER && n4[k] != M_NONE;
                    }
                }
            }
            s_src2[j * CELLS + i] = (uint8_t)(e >> 1 | (coast ? 0x80 : 0));
        }
    }
}

/* the digital look's ground from the kinds: the towns brighter than the land and the roads than the towns, each as wide
 * as it is; the water dark, its edge outlined. the fields and towns evened out over five pixels, the roads and the water
 * left out of it: the tiles' towns are speckled. and the compass's cross, so it turns with the ground. from the sea: the
 * land a quiet field, only its big roads on it, its edge the brightest thing there */
#define GW (DW / 2)                     // the roads' glow: one of two pixels by two
static void glow_line(uint8_t *p, int step, uint8_t *tmp, int n)    // the mean of five of the n along a row or a column
{
    int sum = 0;
    for (int i = 0; i < n; i++) {
        tmp[i] = p[i * step];
    }
    for (int i = -2; i < 2; i++) {
        sum += tmp[i < 0 ? 0 : i];
    }
    for (int i = 0; i < n; i++) {
        sum += tmp[i + 2 < n ? i + 2 : n - 1];
        p[i * step] = (uint8_t)(sum / 5);
        sum -= tmp[i - 2 < 0 ? 0 : i - 2];
    }
}

static void ground_make(void)
{
    static const uint8_t AREAS[2][16] = {
        { [M_LAND] = 24, [M_WOOD] = 38, [M_GREEN] = 32, [M_URBAN] = 50, [M_BUILDING] = 58, [M_BORDER] = 24 },
        { [M_LAND] = 30, [M_WOOD] = 34, [M_GREEN] = 32, [M_URBAN] = 42, [M_BUILDING] = 46, [M_BORDER] = 30, [M_ROAD] = 36, [M_RAIL] = 36, [M_AERO] = 36 },
    };
    static const uint8_t LINES[2][16] = {
        { [M_ROAD] = 70, [M_MAJOR] = 112, [M_MOTOR] = 150, [M_RAIL] = 80, [M_AERO] = 140 },
        { [M_MAJOR] = 52, [M_MOTOR] = 60 },
    };
    /* MAP's: the map is what is looked at there, so it is brighter, and it has the names (M_TEXT, M_SOFT and the M_HALO round
     * them), which the radars leave out */
    static const uint8_t MAP_AREAS[2][16] = {
        { [M_LAND] = 30, [M_WOOD] = 40, [M_GREEN] = 36, [M_URBAN] = 60, [M_BUILDING] = 70, [M_BORDER] = 30 },
        { [M_LAND] = 34, [M_WOOD] = 38, [M_GREEN] = 36, [M_URBAN] = 46, [M_BUILDING] = 50, [M_BORDER] = 34, [M_ROAD] = 40, [M_RAIL] = 40, [M_AERO] = 40 },
    };
    static const uint8_t MAP_LINES[2][16] = {
        { [M_ROAD] = 95, [M_MAJOR] = 140, [M_MOTOR] = 185, [M_RAIL] = 105, [M_AERO] = 170 },
        { [M_MAJOR] = 70, [M_MOTOR] = 82 },
    };
    const int map = s_doing.map, dw = map ? DMW : DW, dh = map ? DMH : DW, gw = dw / 2, gh = dh / 2;
    const uint8_t *AREA = (map ? MAP_AREAS : AREAS)[s_doing.sea], *LINE = (map ? MAP_LINES : LINES)[s_doing.sea];
    const int edge = map ? (s_doing.sea ? 200 : 150) : s_doing.sea ? 185 : 96;
    const int X0 = SCX - dw / 2, Y0 = SCY - dh / 2;    // the lens's square in the map, or MAP's: all of it
    rows8_t *const w = rows8(1);
    walk_t walk = { 0 };                               // MAP's line walks: 1.2 KB of the maker's 8 KB stack
    if (map == 2) {                                    // CLASSIC: each pixel its kind, the names in it; the coast and home their own
        for (int y = 0; y < dh && !s_mk_stop; y++) {
            int last = M_LAND;
            for (int x = 0; x < dw; x++) {
                int k = raw_at(X0 + x, Y0 + y);
                const int ax = abs(2 * x + 1 - dw) >> 1, ay = abs(2 * y + 1 - dh) >> 1;
                if (k == M_MOTOR && !line_goes_on(&walk, X0 + x, Y0 + y, k)) {
                    k = last;                          // a peak's mark, no road: the ground left of it goes on, as under a name
                } else if (k <= M_BUILDING) {
                    last = k;
                }
                int v = k == M_NONE ? 9 : PAPER_AT + k;
                if (k == M_WATER && ((1 << raw_at(X0 + x - 1, Y0 + y) | 1 << raw_at(X0 + x + 1, Y0 + y) | 1 << raw_at(X0 + x, Y0 + y - 1) |
                                      1 << raw_at(X0 + x, Y0 + y + 1)) & PAPER_LANDS)) {
                    v = PAPER_COAST;                   // as map_rim has it: a deeper blue
                }
                if ((ax == 0 && ay > 9 && ay < 34) || (ay == 0 && ax > 9 && ax < 34)) {
                    v = PAPER_HOME;                    // the dark one's cross, in the small boards' pin's colour
                }
                s_dm2[DMM_AT(x, y)] = (uint8_t)v;
            }
        }
        return;
    }
    // sci-fi: the light of the big roads spreads round them. MAP's in the echo's room: it has no echo
    _Static_assert(MAP_GLOW >= DMW / 2 * (DMH / 2) + (DMW > DMH ? DMW : DMH) / 2, "MAP's glow and a line of it");
    uint8_t *glow = !s_doing.glow ? NULL : map ? s_glow : heap_caps_calloc(GW * GW + GW, 1, MALLOC_CAP_SPIRAM);
    if (glow) {
        if (map) {
            memset(glow, 0, MAP_GLOW);
        }
        for (int y = 0; y < dh; y++) {
            const uint8_t *c = cls_rowc(w, Y0 + y) + X0;
            for (int x = 0; x < dw; x++) {
                const int k = c[x];
                glow[(y >> 1) * gw + (x >> 1)] += k == M_MOTOR || k == M_AERO ? 63 : k == M_MAJOR ? 50 : k == M_ROAD ? 10 : 0;
            }
        }
        for (int pass = 0; pass < 2 && !s_mk_stop; pass++) {
            for (int i = 0; i < gh; i++) {
                glow_line(glow + i * gw, 1, glow + gw * gh, gw);
            }
            for (int i = 0; i < gw; i++) {
                glow_line(glow + i, gw, glow + gw * gh, gh);
            }
        }
    }
    for (int i = 0; i < dw && !map; i++) {             // MAP's places are reckoned (DMM_AT): no tables of its own
        s_dmx[i] = (uint16_t)DM_AT(i, 0);
        s_dmy[i] = (uint32_t)DM_AT(0, i);
    }
    // five rows' sums of each column, for the mean of five by five: how much ground, and how many pixels of it
    uint16_t *col = heap_caps_calloc(dw + 4, sizeof *col, MALLOC_CAP_SPIRAM);
    uint8_t *cnt = heap_caps_calloc(dw + 4, 1, MALLOC_CAP_SPIRAM);
    if (!col || !cnt) {
        heap_caps_free(col);
        heap_caps_free(cnt);
        if (!map) {
            heap_caps_free(glow);
        }
        return;
    }
    for (int y = -2; y < 2; y++) {
        const uint8_t *c = cls_rowc(w, Y0 + y) + X0 - 2;
        for (int x = 0; x < dw + 4; x++) {
            col[x] = (uint16_t)(col[x] + AREA[c[x]]);
            cnt[x] = (uint8_t)(cnt[x] + (AREA[c[x]] > 0));
        }
    }
    for (int y = 0; y < dh && !s_mk_stop; y++) {
        const uint8_t *in2 = cls_rowc(w, Y0 + y + 2) + X0, *go3 = cls_rowc(w, Y0 + y - 3) + X0, *c = cls_rowc(w, Y0 + y) + X0;
        const uint8_t *near[3] = { cls_rowc(w, Y0 + y - 1) + X0, c, cls_rowc(w, Y0 + y + 1) + X0 };
        for (int x = 0; x < dw + 4; x++) {
            const int in = AREA[in2[x - 2]], go = y ? AREA[go3[x - 2]] : 0;
            col[x] = (uint16_t)(col[x] + in - go);
            cnt[x] = (uint8_t)(cnt[x] + (in > 0) - (go > 0));
        }
        int sum = col[0] + col[1] + col[2] + col[3], num = cnt[0] + cnt[1] + cnt[2] + cnt[3];
        for (int x = 0; x < dw; x++) {
            sum += col[x + 4] - (x ? col[x - 1] : 0);
            num += cnt[x + 4] - (x ? cnt[x - 1] : 0);
            const int k = c[x];
            int v = LINE[k];
            if (v) {                                   // a speck, not a road: less than two of the eight round it are one
                int n = 0;
                for (int j = -1; j <= 1; j++) {
                    for (int i = -1; i <= 1; i++) {
                        n += LINE[near[j + 1][x + i]] > 0;
                    }
                }
                v = n < 3 ? 0 : v;
                v = v && map && k == M_MOTOR && !line_goes_on(&walk, X0 + x, Y0 + y, k) ? 0 : v;      // MAP's: a mark on its own, a peak's
            }
            if (k == M_WATER) {
                const uint8_t n4[4] = { c[x - 1], c[x + 1], near[0][x], near[2][x] };
                for (int q = 0; q < 4; q++) {
                    v = n4[q] != M_WATER && n4[q] != M_NONE ? edge : v;
                }
            } else if (!v) {
                v = num ? sum / num : 0;
            }
            const int ax = abs(2 * x + 1 - dw) >> 1, ay = abs(2 * y + 1 - dh) >> 1;      // MAP's cross only marks home
            v += map ? ((ax == 0 && ay > 9 && ay < 34) || (ay == 0 && ax > 9 && ax < 34) ? 60 : 0) : (ax == 0 && ay > 9) || (ay == 0 && ax > 9) ? 18 : 0;
            v += glow ? glow[(y >> 1) * gw + (x >> 1)] * 3 / 4 : 0;
            if (map) {                                 // the names, light on dark, as the tiles have them
                const int raw = s_cls[(Y0 + y) * CLS_ROW + ((X0 + x) >> 1)] >> ((X0 + x) & 1 ? 4 : 0) & 15;
                v = raw == M_TEXT ? 200 : raw == M_SOFT ? 110 : raw == M_HALO ? v / 3 : v;
                const int l = 9 + v * 230 / 256;
                s_dm2[DMM_AT(x, y)] = (uint8_t)(l > 255 ? 255 : l);
            } else {
                s_dm2[DM_AT(x, y)] = (uint8_t)(9 + v * 150 / 256);      // its light, of 1023, by four: the glass's and its own
            }
        }
    }
    heap_caps_free(col);
    heap_caps_free(cnt);
    if (!map) {
        heap_caps_free(glow);
    }
}

/* a maker's share of a map: the tiles between them, then one the echo, the other the ground */
static void make_part(int part)
{
    if (s_mk_new) {
        if (part == 0 && s_over_k != 0.0f) {           // given up or not: s_cls is of the new zoom from here on
            map_over(s_over_k);
            s_over_k = 0.0f;
        }
        mk_meet(2);
        map_decode(part);
        mk_meet(0);
        map_halos(part);
        mk_meet(1);
        s_cls_whole = !s_mk_stop;
    }
    if (part == 0 && !s_mk_alone && !s_doing.map) {    // MAP has no echo: no beam, no outside
        echo_make();
    }
    if (part == s_mk_n - 1 && !s_mk_alone) {
        ground_make();
    }
    if (__atomic_sub_fetch(&s_mk_left, 1, __ATOMIC_ACQ_REL) == 0) {
        s_making = 2;
    }
}

static void make_task(void *arg)
{
    const int part = (int)(intptr_t)arg;
    for (;;) {
        xSemaphoreTake(s_mk_go[part], portMAX_DELAY);
        if (page_busy()) {
            page_make(part);
        } else {
            make_part(part);
        }
    }
}

/* the makers woken, each to its part. the page has no tasks: there its one maker makes the map now, or the two parts of a
 * page's picture are made one after the other */
static void makers_go(void)
{
#if RADAR_WEB
    if (page_busy()) {
        page_make(0);
        page_make(1);
    } else {
        make_part(0);
    }
#else
    xSemaphoreGive(s_mk_go[0]);
    xSemaphoreGive(s_mk_go[1]);
#endif
}

static CORE_BIG map_t s_view;          // the map as core/map.h has one, the desk's part of it
static int map_there(float lat, float lon)             // something to make a map of: tiles kept, or another zoom's of the same place
{
    return s_tiles_kept || ((s_in_cls || s_lent) && s_cls_lat == lat && s_cls_lon == lon);
}

static void make_begin(const made_t *w, float lat, float lon)
{
    s_doing = *w;
    const int moved = s_cls_of.z != s_doing.z || s_cls_of.wx != s_doing.wx || s_cls_of.wy != s_doing.wy;
    s_mk_new = moved || s_cls_of.came != s_doing.came || !s_cls_whole;         // not whole: it was given up in the middle
    if (moved) {
        const int had = (s_in_cls || s_lent) && s_cls_lat == lat && s_cls_lon == lon && s_cls_of.kmpx > 0;
        s_over_k = had ? s_doing.kmpx / s_cls_of.kmpx : -1.0f;
        s_lent = had;
        s_in_cls = 0;
        s_view.ready = 0;
    }
    s_cls_whole = s_mk_new ? 0 : s_cls_whole;
    s_cls_of = s_doing;
    s_cls_lat = lat;
    s_cls_lon = lon;
    memset(s_mk_wait, 0, sizeof s_mk_wait);
    s_mk_at = 0;
    s_mk_left = s_mk_n;
    s_mk_from = esp_timer_get_time();
    s_making = 1;
    makers_go();
}

static uint32_t s_made_ms;             // how long the last map took, for the log
static void make_take(void)                            // the new map in the old one's place
{
    uint8_t *t = s_dm;
    s_dm = s_dm2;
    s_dm2 = t;
    t = s_src;
    s_src = s_src2;
    s_src2 = t;
    s_made = s_doing;
    s_making = 0;
    s_map_k = s_kmpx / s_made.kmpx;
    s_nd_old = 1;
    s_fine_take = FINE_NM;
    s_fine_due = 1;
    s_out_up = s_up;
    s_out_take = s_map ? OUT_N : 0;                    // the outside after it, as the cores have time; MAP has none
    s_mg_old = 1;
    s_made_ms = (uint32_t)((esp_timer_get_time() - s_mk_from) / 1000);
}

/* rows of the lens taken again at rest: between the map's pixels, so a road lies smooth at any turn */
static void fine_rows(int from, int n)
{
    const int c = (int)lroundf(s_uc * 256.0f * 64.0f), sn = (int)lroundf(s_us * 256.0f * 64.0f);      // 1/16384 pixel
    for (int y = s_by0 + from; y < s_by0 + from + n; y++) {
        if (y < 0 || y >= PH || s_xa[y] > s_xb[y]) {
            continue;
        }
        const float fx = (float)(s_xa[y] - s_cx) + 0.5f, fy = (float)(y - s_cy) + 0.5f;
        int mx = (int)lroundf(((float)(DW / 2) - 0.5f + fx * s_uc - fy * s_us) * 16384.0f);
        int my = (int)lroundf(((float)(DW / 2) - 0.5f + fx * s_us + fy * s_uc) * 16384.0f);
        uint8_t *o = s_lens + (y - s_by0) * LW - s_bx0;
        for (int x = s_xa[y]; x <= s_xb[y]; x++, mx += c, my += sn) {
            const int ix = mx >> 14, iy = my >> 14, u = (mx >> 6) & 255, v = (my >> 6) & 255;
            const int a = s_dm[DM_AT(ix, iy)] * (256 - u) + s_dm[DM_AT(ix + 1, iy)] * u;
            const int b = s_dm[DM_AT(ix, iy + 1)] * (256 - u) + s_dm[DM_AT(ix + 1, iy + 1)] * u;
            o[x] = (uint8_t)((a * (256 - v) + b * v) >> 16);
        }
    }
}

/* MAP's rows taken again at rest, between its ground's pixels, as fine_rows does the lens's. not where it is turned a quarter:
 * the same pixels there */
static void mg_fine(int from, int n)
{
    const int c = (int)lroundf(s_uc * 256.0f * 64.0f), sn = (int)lroundf(s_us * 256.0f * 64.0f);      // 1/16384 pixel
    for (int y = from; y < from + n && y < PH; y++) {
        const float fx = (float)(0 - s_cx) + 0.5f, fy = (float)(y - s_cy) + 0.5f;
        int mx = (int)lroundf(((float)(DMW / 2) - 0.5f + fx * s_uc - fy * s_us) * 16384.0f);
        int my = (int)lroundf(((float)(DMH / 2) - 0.5f + fx * s_us + fy * s_uc) * 16384.0f);
        uint8_t *o = s_mg + y * MG_ROW;
        for (int x = 0; x < s_mw; x++, mx += c, my += sn) {
            const int ix = mx >> 14, iy = my >> 14, u = (mx >> 6) & 255, v = (my >> 6) & 255;
            if ((unsigned)ix >= DMW - 1 || (unsigned)iy >= DMH - 1) {
                continue;                              // past it: as the nearest has it
            }
            const int a = s_dm[DMM_AT(ix, iy)] * (256 - u) + s_dm[DMM_AT(ix + 1, iy)] * u;
            const int b = s_dm[DMM_AT(ix, iy + 1)] * (256 - u) + s_dm[DMM_AT(ix + 1, iy + 1)] * u;
            o[x] = (uint8_t)((a * (256 - v) + b * v) >> 16);
        }
    }
}

/* the range rings and the rim. the rings stand at whole distances, as a radar's marks do: the smallest of the usual
 * steps that gives no more than three */
static float s_ring[3], s_ring_n[3];   // each one's pixels from the middle, its distance in the person's unit
static int   s_nring;
static float s_unit = 1.852f;          // that unit, km
static const char *s_unit_word = "NM";
static int   s_rings_old = 1;                          // to be made again whatever they stand at: their memory was lent out
static void rings_make(void)
{
    static int marks = -1;
    static float kmpx, unit;
    if (!s_rings_old && marks == s_look.marks && kmpx == s_kmpx && unit == s_unit) {
        return;
    }
    s_rings_old = 0;
    unit = s_unit;
    marks = s_look.marks;
    kmpx = s_kmpx;
    float ring[3] = { 0 };
    int nr = 0;
    {
        static const float STEP[] = { 0.5f, 1, 2, 5, 10, 20, 50, 100, 200, 500 };
        const float nm = s_unit / s_kmpx, most = RAD - 16.0f;          // a mile or a km in pixels; clear of the rim
        int k = 0;
        while (k < 9 && STEP[k] * nm * 4.0f <= most) {
            k++;
        }
        for (nr = 0; nr < 3 && STEP[k] * nm * (float)(nr + 1) <= most; nr++) {
            ring[nr] = STEP[k] * nm * (float)(nr + 1);
            s_ring[nr] = ring[nr];
            s_ring_n[nr] = STEP[k] * (float)(nr + 1);
        }
        s_nring = nr;
    }
    int n = 0;
    for (int y = 0; y < PH; y++) {
        const float fy = (float)y + 0.5f - (float)s_cy;
        s_lit0[y] = (uint16_t)n;
        for (int x = s_xa[y]; x <= s_xb[y] && n < MAX_LIT; x++) {
            const float fx = (float)x + 0.5f - (float)s_cx, r2 = fx * fx + fy * fy;
            int v = 0, rim = 0;
            for (int k = 0; k < nr; k++) {
                if (r2 > (ring[k] - 1.0f) * (ring[k] - 1.0f) && r2 < (ring[k] + 1.0f) * (ring[k] + 1.0f)) {
                    v = (int)(cover(sqrtf(r2) - ring[k], 1.0f) * (marks ? 31.9f : 25.0f));
                }
            }
            if (!s_map && r2 > (RAD - 2.1f) * (RAD - 2.1f)) {       // MAP has no rim
                v = (int)(cover(sqrtf(r2) - ((float)RAD - 0.8f), 1.3f) * 31.9f);
                rim = 1;
            }
            if (v) {
                s_lit[n++] = (uint32_t)x | (uint32_t)v << 10 | (rim ? LIT_RIM : 0) | (uint32_t)bearing16(fx, fy) << 16;
            }
        }
    }
    s_lit0[PH] = (uint16_t)n;
}

static uint32_t hashed(uint32_t h)
{
    h = (h ^ h >> 16) * 0x7feb352du;
    return (h ^ h >> 15) * 0x846ca68bu;
}

/* the lens's shape on the screen: its rows, its nodes' bearings and noise, its bands. made as the tube opens */
static void lens_make(void)
{
    for (int y = 0; y < PH; y++) {
        const float fy = (float)y + 0.5f - (float)s_cy;
        if (s_map) {                                   // MAP: all of the left
            s_xa[y] = 0;
            s_xb[y] = (int16_t)(s_mw - 1);
        } else if (fabsf(fy) < RAD) {
            const float half = sqrtf((float)(RAD * RAD) - fy * fy);
            int xa = (int)ceilf((float)s_cx - half - 0.5f), xb = (int)floorf((float)s_cx + half - 0.5f);
            s_xa[y] = (int16_t)(xa < 0 ? 0 : xa);
            s_xb[y] = (int16_t)(xb > PW - 1 ? PW - 1 : xb);
        } else {
            s_xa[y] = 1;
            s_xb[y] = 0;
        }
    }
    s_bx0 = (s_cx - RAD - 2) & ~1;
    s_by0 = (s_cy - RAD - 2) & ~1;
    s_bx0 = s_bx0 < 0 ? 0 : s_bx0;
    s_by0 = s_by0 < 0 ? 0 : s_by0;
    for (int w = 0; w < NB && !s_map; w++) {           // MAP has no nodes: no beam
        const int y = s_by0 + 2 * w;
        for (int k = 0; k < AN_N; k++) {
            s_an[w * AN_N + k] = bearing16((float)(s_bx0 + 16 * k) + 0.5f - (float)s_cx, (float)y + 0.5f - (float)s_cy);
        }
    }
    for (int i = 0; i < GRAIN_N + NB; i++) {
        s_grain[i] = (uint8_t)(hashed((uint32_t)i) >> 24);
    }
    if (!s_map) {
        memset(s_nd, 0, NB * NB);
    }
    s_nband = 0;
    for (int b = 0; b < PH / BAND; b++) {
        if (s_xa[b * BAND] <= s_xb[b * BAND] || s_xa[b * BAND + BAND - 1] <= s_xb[b * BAND + BAND - 1]) {
            s_order[s_nband++] = (uint8_t)b;
        }
    }
    for (int i = 1; i < s_nband; i++) {                // by the distance of their middles from the lens's
        const uint8_t b = s_order[i];
        const int db = abs(b * BAND + BAND / 2 - s_cy);
        int j = i;
        while (j > 0 && abs(s_order[j - 1] * BAND + BAND / 2 - s_cy) > db) {
            s_order[j] = s_order[j - 1];
            j--;
        }
        s_order[j] = b;
    }
    s_nu0 = (s_cx - s_bx0) / 2 - NEARN / 2;
    s_nw0 = (s_cy - s_by0) / 2 - NEARN / 2;
    for (int j = 0; j < NEARN && !s_map; j++) {
        for (int i = 0; i < NEARN; i++) {
            s_near[j * NEARN + i] = bearing16((float)(s_bx0 + 2 * (s_nu0 + i)) + 0.5f - (float)s_cx,
                                              (float)(s_by0 + 2 * (s_nw0 + j)) + 0.5f - (float)s_cy);
        }
    }
}

/* OpenStreetMap's name wherever its map shows, as the other faces have it (core/ui_scope.c attribution): its licence
 * asks for it. in the glass's lower left, on a plate: on RADAR and SHIPS in the dim map round the lens (out_rows), as
 * bright as the rim's E S W; on MAP as its own names are (draw_map). one byte a letter, as lab_text looks them up */
static const char OSM_NAME[] = "\xA9 OpenStreetMap";
#define CR_N   ((int)sizeof OSM_NAME - 1)
#define CR_X0  4                       // the plate: 2 round the letters, each 8 wide (lab_text)
#define CR_W   (CR_N * 8 + 4)
#define CR_H   16                      // FONT_LABEL's line, 14, and a row over and under it
#define CR_Y0  (PH - CR_H - 2)
static const glyph_t *s_cr_g[CR_N];
static int            s_cr_found;

static void credit_find(void)          // its letters, once, before the cores draw it (arena_take)
{
    for (int i = 0; i < CR_N && !s_cr_found; i++) {
        for (int k = 0; k < FONT_LABEL.count && !s_cr_g[i]; k++) {
            s_cr_g[i] = FONT_LABEL.glyphs[k].cp == (uint8_t)OSM_NAME[i] ? &FONT_LABEL.glyphs[k] : NULL;
        }
    }
    s_cr_found = 1;
}

static int credit_cov(int x, int y)    // 0..15 at a pixel of the glass in the plate
{
    const int px = x - CR_X0 - 2, i = px >> 3;
    const glyph_t *g = px >= 0 && i < CR_N ? s_cr_g[i] : NULL;
    if (!g) {
        return 0;
    }
    const int c = px - (i << 3) - g->xo, r = y - CR_Y0 - 1 - g->yo;
    if ((unsigned)c >= g->w || (unsigned)r >= g->h) {
        return 0;
    }
    const uint8_t *b = FONT_LABEL.bitmap + g->off + r * ((g->w + 1) / 2);
    return (c & 1) ? b[c >> 1] & 15 : b[c >> 1] >> 4;
}

static void __attribute__((noinline)) credit_row(uint8_t *g, int y, int classic)   // MAP's row y, a copy
{
    for (int x = CR_X0; x < CR_X0 + CR_W; x++) {
        const int c = credit_cov(x, y);
        if (classic) {                                 // the ink on the paper's halo: kinds are not blended
            g[x] = (uint8_t)(PAPER_AT + (c >= 6 ? M_TEXT : M_HALO));
        } else {                                       // light on the dark, as ground_make's names (200), the ground a third
            const int t = c * 200 / 15, lv = g[x] / 3;
            g[x] = (uint8_t)(t > lv ? t : lv);
        }
    }
}

/* the outside of the lens, rows y0..y1 (both even), at the turn s_out_up: the map dim, a shade round the rim; two pixels
 * by two take one echo, it is soft and dark. into the still picture and the panel's frames that have it already */
static void out_rows(int y0, int y1)
{
    const float an = (float)s_out_up * (2.0f * (float)M_PI / 65536.0f);
    const int cr = s_made.z && !s_map, clt = 9 * s_look.rings;     // a map round the lens: its name on it (credit_cov)
    const int c = (int)lroundf(cosf(an) * 65536.0f), sn = (int)lroundf(sinf(an) * 65536.0f);
    const int reach = (RAD + 10) * (RAD + 10);
    for (int y = y0; y < y1; y += 2) {
        const int fy = y + 1 - s_cy;
        int sx = (SCX << 16) + (1 - s_cx) * c - fy * sn, sy = (SCY << 16) + (1 - s_cx) * sn + fy * c;
        const int lens = s_xa[y] <= s_xb[y] || s_xa[y + 1] <= s_xb[y + 1];
        const int in0 = lens ? (s_cx - s_xa[y] > s_cx - s_xa[y + 1] && s_xa[y] <= s_xb[y] ? s_xa[y] : s_xa[y + 1]) : PW;
        const int xe = s_side_out ? SIDE_X : PW;      // the side's picture right of it, or none
        for (int x = 0; x < xe; x += 2, sx += 2 * c, sy += 2 * sn) {
            if (lens && x > in0 + 2 && x < 2 * s_cx - in0 - 6) {
                const int go = (2 * s_cx - in0 - 6 - x + 1) / 2;   // over the lens at once
                x += 2 * (go - 1);
                sx += 2 * c * (go - 1);
                sy += 2 * sn * (go - 1);
                continue;
            }
            const int px = sx >> 16, py = sy >> 16;
            int v = 0;
            if (px >= 0 && px < SW && py >= 0 && py < SH) {
                v = s_outv[s_e[(py >> 1) * EW + ((px ? px - 1 : 0) >> 1)]];
                if (s_out_up) {                        // where the kept map ends it fades, no edge
                    int m = px < SW - 1 - px ? px : SW - 1 - px;
                    m = py < m ? py : m;
                    m = SH - 1 - py < m ? SH - 1 - py : m;
                    v = m < 32 ? (v * m) >> 5 : v;
                }
            }
            if (s_side_out && x > SIDE_X - 32) {          // it goes out before the side's words begin
                v = (v * (SIDE_X - x) + SIDE_GROUND * (x + 32 - SIDE_X)) >> 5;
            }
            const int fx = x + 1 - s_cx, r2 = fx * fx + fy * fy;
            if (r2 < reach) {
                const float sh = (sqrtf((float)r2) - RAD) / 10.0f;
                v = sh > 0 ? (int)((float)v * sh) : 0;
            }
            const int on_cr = cr && x + 1 >= CR_X0 && x < CR_X0 + CR_W && y + 1 >= CR_Y0 && y < CR_Y0 + CR_H;
            for (int j = 0; j < 2; j++) {
                for (int i = 0; i < 2; i++) {
                    if (x + i < s_xa[y + j] || x + i > s_xb[y + j]) {
                        int lv = v;
                        if (on_cr && (unsigned)(x + i - CR_X0) < CR_W && (unsigned)(y + j - CR_Y0) < CR_H) {
                            const int t = credit_cov(x + i, y + j) * clt / 15;
                            lv = t > v / 3 ? t : v / 3;        // the plate: the dim map darker under the letters
                        }
                        s_out[(y + j) * PW + x + i] = s_col[((y + j) & 3) << 2 | ((x + i) & 3)][lv];
                    }
                }
            }
        }
        for (int j = 0; j < 2 && s_tab_on; j++) {      // the side's tab on it, where it is
            if ((unsigned)(y + j - TAB_Y) < TAB_H) {
                tab_over(s_out + (y + j) * PW + TAB_X(s_side_out), s_tabpx + (y + j - TAB_Y) * TAB_W);
            }
        }
        for (int j = 0; j < 2; j++) {
            const int r = (y + j) * PW, in = s_xa[y + j] <= s_xb[y + j];
            const int a = in ? s_xa[y + j] : xe, b = in ? s_xb[y + j] + 1 : xe;
            for (int f = 0; f < NFB; f++) {
                if (!s_raw[f]) {
                    run_to(s_buf[f], r, s_out + r, a);
                    if (b < xe) {
                        run_to(s_buf[f], r + b, s_out + r + b, xe - b);
                    }
                }
            }
        }
    }
}

/* the scale round the rim at a turn: a tick every 10 degrees, longer at 30, the letters N E S W upright. worked out once
 * into a list of pixels; the last four turns' lists are kept, so each frame can take off the one it has */
#define MAX_SC 1400
typedef struct { uint32_t at; uint16_t c; } scpx_t;
static struct { scpx_t *px; int n, gen; uint16_t up; } s_sc[4];
static int s_sc_at;                    // the newest of them
static int s_scale[NFB];               // which each frame has, -1 none
static int s_scale_gen;                // counts the looks: its light changes with them

static void sc_put(int x, int y, int v)
{
    if (v > 30 && x >= 0 && x < PW && y >= 0 && y < PH && s_sc[s_sc_at].n < MAX_SC) {
        s_sc[s_sc_at].px[s_sc[s_sc_at].n++] = (scpx_t){ (uint32_t)(y * PW + x), s_col[(y & 3) << 2 | (x & 3)][v > 1023 ? 1023 : v] };
    }
}

static void scale_make(uint16_t up)
{
    s_sc_at = (s_sc_at + 1) & 3;
    s_sc[s_sc_at].n = 0;
    s_sc[s_sc_at].up = up;
    s_sc[s_sc_at].gen = s_scale_gen;
    for (int k = 0; k < 36; k++) {
        const float a = (float)k * (float)M_PI / 18.0f - (float)up * (2.0f * (float)M_PI / 65536.0f);
        const float sa = sinf(a), ca = cosf(a);
        if (k % 9 == 0) {
            const glyph_t *g = NULL;
            for (int i = 0; i < FONT_LABEL.count && !g; i++) {
                g = FONT_LABEL.glyphs[i].cp == (uint8_t)"NESW"[k / 9] ? &FONT_LABEL.glyphs[i] : NULL;
            }
            const int gx = (int)lroundf((float)s_cx + sa * (RAD + 11.0f) - (float)g->w * 0.5f);
            const int gy = (int)lroundf((float)s_cy - ca * (RAD + 11.0f) - (float)g->h * 0.5f);
            const int lt = (k ? 9 : 19) * s_look.rings;
            const uint8_t *b = FONT_LABEL.bitmap + g->off;
            for (int r = 0; r < g->h; r++, b += (g->w + 1) / 2) {
                for (int i = 0; i < g->w; i++) {
                    sc_put(gx + i, gy + r, ((i & 1) ? b[i >> 1] & 15 : b[i >> 1] >> 4) * lt / 15);
                }
            }
            continue;
        }
        const float r0 = RAD + 4.0f, r1 = r0 + (k % 3 ? 6.0f : 11.0f), lt = (k % 3 ? 3.75f : 5.75f) * (float)s_look.rings;
        const int first = s_sc[s_sc_at].n;
        const int steep = fabsf(ca) > fabsf(sa);       // more down than across: three pixels of each row, else of each column
        const float m = steep ? -ca : sa, o = steep ? sa : -ca, mid = (float)(steep ? s_cy : s_cx), oth = (float)(steep ? s_cx : s_cy);
        const float m0 = m * r0, m1 = m * r1;
        const int from = (int)floorf(mid + (m0 < m1 ? m0 : m1) - 1.5f), to = (int)ceilf(mid + (m0 > m1 ? m0 : m1) + 1.5f);
        for (int p = from; p <= to; p++) {
            const float fm = (float)p + 0.5f - mid, on = fm * o / m;
            const int q0 = (int)floorf(oth + on) - 1;
            for (int q = q0; q <= q0 + 2; q++) {
                const float fo = (float)q + 0.5f - oth, along = fm * m + fo * o;
                if (along >= r0 && along < r1) {
                    sc_put(steep ? q : p, steep ? p : q, (int)(cover((fo - on) * m, 0.9f) * lt));
                }
            }
        }
        scpx_t *px = s_sc[s_sc_at].px;                 // in the memory's order: a cache line is written back once
        for (int i = first + 1; i < s_sc[s_sc_at].n; i++) {
            const scpx_t v = px[i];
            int j = i;
            while (j > first && px[j - 1].at > v.at) {
                px[j] = px[j - 1];
                j--;
            }
            px[j] = v;
        }
    }
}

/* a list on a frame, or off it (the still picture back); only what falls on rows y0..y1. then its lines to the PSRAM */
static void scale_put(int f, int k, int y0, int y1, int on)
{
    uint16_t *fb = s_buf[f];
    const scpx_t *p = s_sc[k].px, *end = p + s_sc[k].n;
    const uint32_t a = (uint32_t)(y0 * PW), b = (uint32_t)(y1 * PW);
    uint32_t line = UINT32_MAX;
    for (; p < end; p++) {
        if (p->at < a || p->at >= b) {
            continue;
        }
        const uint32_t q = (uint32_t)on_frame((int)p->at);
        if (q >> 5 != line) {                          // 32 pixels, a cache line
            if (line != UINT32_MAX) {
                disp_tube_written(fb + (line << 5), 64);
            }
            line = q >> 5;
        }
        fb[q] = on ? p->c : s_out[p->at];
    }
    if (line != UINT32_MAX) {
        disp_tube_written(fb + (line << 5), 64);
    }
}

/* no ground: another home, the map turned off, or none asked for there */
static void ground_none(void)
{
    if (s_map) {                                       // MAP's two
        memset(s_dm, 9, DMM_SIZE);
        for (int y = 0; y < PH; y++) {
            memset(s_mg + y * MG_ROW, 9, PW);
        }
        s_mg_old = 1;
        s_mg_kmpx = 0.0f;
    } else {
        memset(s_e, 0, EW * EH);
        memset(s_src, 0, CELLS * CELLS);
        memset(s_dm, 9, DM_SIZE);
        memset(s_lens, 9, LW * LW);
    }
    memset(&s_made, 0, sizeof s_made);
    s_map_k = 1.0f;
    s_nd_old = 1;
    s_out_up = s_up;
    s_out_take = s_map ? OUT_N : 0;
}

/* the scale on the frame being drawn, if it has another: one of the two cores does it, beside the lens's bands */
static int s_scale_job;
static void scale_now(int f)
{
    if (s_sc[s_sc_at].up != s_up || s_sc[s_sc_at].gen != s_scale_gen) {
        scale_make(s_up);
    }
    if (s_scale[f] != s_sc_at) {
        if (s_scale[f] >= 0) {
            scale_put(f, s_scale[f], 0, PH, 0);
        }
        scale_put(f, s_sc_at, 0, PH, 1);
        s_scale[f] = s_sc_at;
    }
}

static void scene_make(void)
{
    for (int i = 0; i < 256; i++) {
        const int v = (int)((float)i * (float)s_look.outside * 0.04f);
        s_outv[i] = (uint16_t)(v > 1023 ? 1023 : v);
    }
    s_nd_old = 1;
    s_scale_gen++;
    if (s_making != 1) {
        s_out_up = s_up;
        s_out_take = s_map ? OUT_N : 0;                // painted by the cores as they have time; MAP has no outside
    }
    rings_make();
}

/* --- the lights: how a lit pixel fades, the beam's own light, the colours --- */

static void frame_luts(void)
{
    const int eg = s_look.echo * 7;                    // 100%: 700, Q8
    const int cl = s_look.rings * 2;
    for (int i = 0; i < PAST_N; i++) {
        const int p = s_L->past[i].pers;
        s_L->past[i].pe = (uint16_t)((p * eg) >> 8);
        s_L->past[i].coast = (uint16_t)(((s_sea ? 290 : 150) * (cl + (p >> 2))) >> 8);
    }
    const int tk = s_look.twinkle * 256 / 100;
    const int gk = 1 + s_look.grain / 12;
    for (int i = 0; i < 256; i++) {
        const int t = 256 - ((i * tk) >> 8);
        s_tw[i] = (uint8_t)(t > 255 ? 255 : t);
        s_ga[i] = (uint16_t)(i * gk);
    }
    for (int i = 0; i < 128; i++) {
        s_fl[i] = (uint16_t)((i * 2 * s_look.floor * 2) >> 8);
    }
}
/* a plane's echo: a short arc across the beam, as long as the beam is wide there. its light by the way from the arc's
 * line, and by the way along it past 2 pixels short of its end; 1/8 pixel steps, Q8 */
#define ARC_N 24
static uint8_t  s_arc_r[ARC_N], s_arc_t[ARC_N];

static const float RAMP[COLOURS][6][4] = {   // light 0..1, red, green, blue
    { { 0, 2, 2, 1 }, { 0.1f, 40, 17, 0 }, { 0.35f, 152, 74, 4 }, { 0.65f, 242, 152, 32 }, { 0.85f, 255, 212, 112 }, { 1, 255, 246, 218 } },
    { { 0, 0, 3, 2 }, { 0.1f, 2, 38, 20 }, { 0.35f, 14, 136, 74 }, { 0.65f, 70, 230, 138 }, { 0.85f, 168, 255, 202 }, { 1, 230, 255, 240 } },
    { { 0, 0, 2, 5 }, { 0.1f, 0, 20, 48 }, { 0.35f, 0, 102, 136 }, { 0.65f, 24, 226, 190 }, { 0.85f, 140, 255, 226 }, { 1, 232, 255, 248 } },
};
/* the digital look's: the dark, the glass, the quiet and the main colour, white; and its planes' by the height: low, under
 * 25 000 ft, above. amber, emerald, the sci-fi glow (blue in the depth, green
 * where it is bright) */
static const float DIG_AT[5] = { 0, 0.14f, 0.42f, 0.72f, 1 };
static const struct { uint8_t ramp[5][3], plane[3][3]; } DIG[COLOURS] = {
    { { { 8, 4, 0 }, { 56, 38, 8 }, { 152, 107, 23 }, { 255, 180, 40 }, { 255, 244, 214 } },
      { { 110, 215, 255 }, { 255, 206, 92 }, { 255, 244, 214 } } },
    { { { 0, 8, 4 }, { 5, 46, 26 }, { 20, 130, 72 }, { 46, 232, 126 }, { 220, 255, 234 } },
      { { 255, 196, 76 }, { 152, 255, 188 }, { 232, 255, 242 } } },
    { { { 0, 5, 18 }, { 0, 34, 70 }, { 0, 128, 152 }, { 24, 240, 196 }, { 224, 255, 246 } },
      { { 255, 190, 80 }, { 150, 255, 220 }, { 236, 255, 250 } } },
};
static const uint8_t BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

/* the phosphor's two fades, both times: the afterglow (the look's T) and the flash right behind the beam */
#define FLASH_MS        28             // the pixels' flash: 2.5 degrees of a 4 s turn
#define FLASH_PLANE_MS  33             // the planes' echoes': 3 degrees of a 4 s turn

/* how a lit pixel fades, by how far the beam has gone past it. the fade is a time, so the table is made again when the
 * beam's speed changes: on a faster beam the same afterglow reaches further round. two products, no expf: it is made
 * between two pictures */
static void make_fade(void)
{
    const float ms_deg = (float)s_look.turn_ms / 360.0f;           // ms a degree of the beam's turn
    const float k = 360.0f / (float)PAST_N;                               // degrees a step of the table
    const float tau = (float)glow_ms() / ms_deg;                   // the afterglow, in degrees at this speed
    const float flash = (float)FLASH_MS / ms_deg;
    const float ra = expf(-k / tau), rb = expf(-k / flash);
    float a = expf(-0.5f * k / tau), b = expf(-0.5f * k / flash);  // at the middle of the table's first step
    for (int i = 0; i < PAST_N; i++) {
        s_L->past[i].pers = (uint16_t)(256.0f * (0.8f * a + 0.4f * b) + 0.5f);
        a = a < 1e-6f ? 0.0f : a * ra;                              // kept off the denormals
        b = b < 1e-6f ? 0.0f : b * rb;
    }
}

static uint8_t  s_hue[3][3];           // the planes' colours by their height, as dark as the picture is
static void make_luts(void)
{
    paper_make();
    make_fade();
    for (int i = 0; i < PAST_N; i++) {
        const float deg = ((float)i + 0.5f) * (360.0f / (float)PAST_N);
        const float e = 1.0f - deg / 95.0f;
        const float b = s_look.digital ? (e > 0.0f ? (float)s_look.beam * 3.2f * e * e : 0.0f)   // 95 degrees of soft trail
                                       : (float)s_look.beam / 100.0f * (260.0f * expf(-deg / 1.0f) + 180.0f * expf(-deg / 4.0f));   // the beam's own width: an angle
        s_L->past[i].beam = (uint16_t)(b > 1023.0f ? 1023 : lroundf(b));
    }
    const int c = s_look.colour >= 0 && s_look.colour < COLOURS ? s_look.colour : 0;
    for (int v = 0; v < 1024; v++) {
        const float t = (float)v / 1023.0f;
        int k = 0;
        while (k < 4 && t > RAMP[c][k + 1][0]) {
            k++;
        }
        const float f = (t - RAMP[c][k][0]) / (RAMP[c][k + 1][0] - RAMP[c][k][0]);
        int q = 0;
        while (q < 3 && t > DIG_AT[q + 1]) {
            q++;
        }
        const float fq = (t - DIG_AT[q]) / (DIG_AT[q + 1] - DIG_AT[q]);
        float rgb[3];
        for (int j = 0; j < 3; j++) {
            rgb[j] = RAMP[c][k][j + 1] + (RAMP[c][k + 1][j + 1] - RAMP[c][k][j + 1]) * f;
            if (s_look.digital) {
                rgb[j] = DIG[c].ramp[q][j] + (float)(DIG[c].ramp[q + 1][j] - DIG[c].ramp[q][j]) * fq;
            }
            rgb[j] *= (float)s_dim / 256.0f;           // before the dither: smooth in the dark too
        }
        for (int p = 0; p < 16; p++) {
            const float th = s_look.dither ? ((float)BAYER[p] + 0.5f) / 16.0f : 0.5f;
            int r5 = (int)(rgb[0] * 31.0f / 255.0f + th), g6 = (int)(rgb[1] * 63.0f / 255.0f + th), b5 = (int)(rgb[2] * 31.0f / 255.0f + th);
            r5 = r5 > 31 ? 31 : r5;
            g6 = g6 > 63 ? 63 : g6;
            b5 = b5 > 31 ? 31 : b5;
            s_col[p][v] = (uint16_t)(r5 << 11 | g6 << 5 | b5);
        }
    }
    for (int i = 0; i < 9; i++) {
        s_hue[i / 3][i % 3] = (uint8_t)((DIG[c].plane[i / 3][i % 3] * s_dim + 128) >> 8);
    }
    for (int i = 0; i < ARC_N; i++) {
        const float d = (float)i / 8.0f, e = 1.0f - d / 3.0f;
        s_arc_r[i] = (uint8_t)lroundf(255.0f * expf(-d * d / (2.0f * 1.0f * 1.0f)));
        s_arc_t[i] = (uint8_t)lroundf(255.0f * e * e * (3.0f - 2.0f * e));
    }
}

/* --- the planes: the nearest of the sky's, each in a place of its own; an echo left where each was when the beam
 * found it --- */
#define NPL   24
#define LBW   100                      // a label and the rim round it, at the most: twelve letters
#define LBH   34
#define LPX   2200                     // its pixels, at the most
#define NHIT  8
#define SPR_R 23                       // a silhouette's picture: its reach from the middle, the light round it too
#define SPR_W (2 * SPR_R + 1)
typedef struct {
    uint32_t icao;                     // whose place it is: a plane's address, a ship's radio number (MMSI). 0 nobody's
    int      idx;                      // where the sky has it now (ui_t snap), or the sea (s_tab); -1: it left, its echoes and its label go out
    float    x, y, vx, vy;             // pixels from the lens's middle, north up; pixels a second
    uint32_t hit[NHIT];                // the beam's turn when it found it, absolute
    float    mx[NHIT], my[NHIT];       // where it was then, as x and y
    int16_t  hx[NHIT], hy[NHIT];       // that on the screen, as it is turned now
    int16_t  tx[NHIT], ty[NHIT], hl[NHIT];   // the arc's way (across the beam) and half its length, 1/128
    int      nh;
    char     l1[16], l2[24];           // its label: the flight; the height and the speed. a ship's: its name; its speed
    uint32_t *lpx;                     // its letters' pixels, row after row, as s_tx has them, x from the label's corner
    uint16_t lrow[LBH + 1];            // where each row's start in lpx
    int      made;                     // they are made
    int      lab;                      // where its label should stand: 1 + the place in PLACE, 0 none
    float    ox, oy, wx, wy;           // the label's corner from the plane: where it is, where it goes
    uint8_t  la;                       // how much of it is seen, 0..16
    int16_t  ax, ay;                   // the plane on the screen, as it flies on: between the beam's passes too
    int      alt;                      // hundreds of feet
    uint8_t  shape, hue;               // its silhouette, SH_*; its colour of the look's three
    uint8_t  mark;                     // a buoy: no label, no dart, and the beam does not find it
    uint8_t  still;                    // it goes nowhere: no line ahead of it, no trail
    float    sz;                       // the silhouette's size: its nose from its middle, pixels
    float    echo;                     // how strong its echo is: 1 a plane's
    float    nose, way;                // where it points and where it goes, radians from north: a ship's two are not the same
    // the digital look's own:
    uint8_t  in;                       // it is in the lens
    uint8_t  halo;                     // the light round it, 0..31: the beam has just been over it
    float    head, course;             // nose and way on the screen, as it is turned
    float    spr_head, spr_sz;         // how its picture was made; spr_made 0: none yet
    uint8_t  spr_made, spr_shape;
    uint16_t *spr;                     // SPR_W x SPR_W: the plane's cover, the dark rim's, the light's, five bits each
    int16_t  dot_x[NFB], dot_y[NFB];   // its grey dot outside the lens, in each frame
    uint8_t  dot[NFB];
} tplane_t;

static CORE_BIG tplane_t s_pl[NPL];
static volatile int s_relabel;         // the labels to be made again: a look, a map, a key

static void place_free(tplane_t *p)    // its lists and the dots still on the frames stay
{
    const int k = (int)(p - s_pl);
    p->icao = 0;
    p->idx = -1;
    p->nh = p->lab = p->made = 0;
    p->la = p->in = p->spr_made = 0;
    s_sel = s_sel == k ? -1 : s_sel;
    s_found = s_found == k ? -1 : s_found;
    s_relabel = 1;
}

static void label_is(tplane_t *p, const char *l1, const char *l2)
{
    if (strcmp(l1, p->l1) || strcmp(l2, p->l2)) {
        strcpy(p->l1, l1);
        strcpy(p->l2, l2);
        p->made = 0;
        s_relabel = 1;
    }
}

static uint8_t hue_of(int alt) { return (uint8_t)(alt < 100 ? 0 : alt < 250 ? 1 : 2); }      // by hundreds of feet

static void plane_facts(tplane_t *p, const plane_t *q)   // its label's words, its silhouette
{
    static const struct { uint8_t shape; float s; } SIL[3] = { { SH_JET, 13.0f }, { SH_JET, 16.0f }, { SH_PROPELLER, 11.0f } };
    char l1[sizeof p->l1], l2[sizeof p->l2];
    tube_name(q, l1, 9);                               // a label is eight letters wide
    const int kt = (int)(q->gs / 10.0f) % 100;
    p->alt = q->has_alt && !q->ground ? (int)lroundf((float)q->alt / 100.0f) : 0;
    p->alt = p->alt < 0 ? 0 : p->alt > 999 ? 999 : p->alt;
    if (q->ground) {
        snprintf(l2, sizeof l2, "GND %02d", kt);
    } else if (q->has_alt) {
        snprintf(l2, sizeof l2, "%03d %02d", p->alt, kt);
    } else {
        snprintf(l2, sizeof l2, "--- %02d", kt);
    }
    const int k = tube_shape(q);
    p->shape = SIL[k].shape;
    p->sz = SIL[k].s;
    p->hue = hue_of(p->alt);
    p->mark = p->still = 0;
    p->echo = 1.0f;
    label_is(p, l1, l2);
}

/* how long its hull is drawn, half of it, pixels: by its length so that it can be seen, and as it is once the range shows
 * it larger than that */
static float hull_size(const vessel_t *v)
{
    const float len = v->has & SEA_DIM ? (float)v->len : 60.0f, real = len * 0.0005f / s_kmpx;
    const float seen = len < 25 ? 6.5f : len < 90 ? 8.5f : len < 200 ? 11.0f : 13.0f;
    return real <= seen ? seen : real > 18.0f ? 18.0f : real;
}

static int hull_shape(const vessel_t *v) { return v->kind != SEAK_VESSEL || vessel_head(v) < 0 ? SH_BUOY : SH_HULL; }    // it did not say where it points

static void ship_facts(tplane_t *p, const vessel_t *v)
{
    char l1[sizeof p->l1], l2[sizeof p->l2] = "";
    tube_ship_name(v, l1, 13);
    p->still = !vessel_moving(v);
    p->mark = v->kind == SEAK_ATON;
    p->alt = 0;
    p->shape = (uint8_t)hull_shape(v);
    p->sz = p->mark ? 4.5f : p->shape == SH_BUOY ? 7.0f : hull_size(v);
    p->hue = (uint8_t)tube_ship_hue(v);
    p->echo = p->mark ? 0.45f : 0.7f + (v->has & SEA_DIM ? fminf((float)v->len, 300.0f) / 600.0f : 0.1f);
    if (!p->still) {
        snprintf(l2, sizeof l2, "%.1f KN", (double)v->sog10 * 0.1);
    }
    label_is(p, l1, l2);
}

/* the two tables alike, the sky's and the sea's (NULL: the sky's): how many, whose, where now (km east and north of the
 * middle), and if it is to be seen at all: 0 not, 2 only after all the others */
static int tab_n(const ui_t *u, const sea_t *sea) { return sea ? sea->n : u->snap.n; }
static uint32_t tab_id(const ui_t *u, const sea_t *sea, int i) { return sea ? sea->v[i].mmsi : u->snap.p[i].icao; }

static int tab_find(const ui_t *u, const sea_t *sea, int at, uint32_t id)      // where it is now, it was at `at`; -1: it left
{
    const int n = tab_n(u, sea);
    if (at < 0 || (at < n && tab_id(u, sea, at) == id)) {
        return at;
    }
    for (int i = 0; i < n; i++) {
        if (tab_id(u, sea, i) == id) {
            return i;
        }
    }
    return -1;
}

static int tab_at(const ui_t *u, const sea_t *sea, int i, uint32_t now, float *x, float *y)
{
    if (sea) {
        vessel_now(sea, &sea->v[i], now, x, y);
        return sea->v[i].kind == SEAK_ATON ? 2 : 1;
    }
    plane_now(&u->snap, &u->snap.p[i], now, x, y);
    return tube_shows(u, &u->snap.p[i]);
}

/* the nearest of a table within so many km into ord, the first the nearest: how many. sel is the first of all, however far */
#define NTAB (SEA_MAX > SKY_MAX ? SEA_MAX : SKY_MAX)
static int nearest(const ui_t *u, const sea_t *sea, uint32_t now, float most, uint32_t sel, int *ord, int cap)
{
    static CORE_BIG float far[NTAB];                   // cap: NTAB at the most
    int n = 0;
    for (int i = 0; i < tab_n(u, sea); i++) {
        float x, y;
        const int seen = tab_at(u, sea, i, now, &x, &y);
        float d = x * x + y * y;
        if (sel && tab_id(u, sea, i) == sel) {
            d = -1.0f;
        } else if (d > most * most || !seen) {
            continue;
        } else if (seen == 2) {
            d += most * most;
        }
        int at = n < cap ? n : cap;
        for (; at > 0 && far[at - 1] > d; at--) {
            if (at < cap) {
                far[at] = far[at - 1];
                ord[at] = ord[at - 1];
            }
        }
        if (at < cap) {
            far[at] = d;
            ord[at] = i;
            n += n < cap;
        }
    }
    return n;
}

/* the sky as it was answered last, or the sea, into the places: the nearest to the middle that are on the glass, and the
 * picked one however far. one that left keeps its place till its echoes are out, unless the place is wanted */
/* which ships of the table have a place on the lens: not the nearest, those lie at one quay on top of each other, but as many
 * as stand apart. those that sail first, then the longest, wide apart at first, then closer; the three nearest, the picked
 * one and a distress beacon always. one that has a place keeps it a little more easily: no coming and going */
typedef struct { int i; float x, y, key; uint8_t kind, has, taken; } cand_t;
enum { CD_MUST, CD_SAILS, CD_LIES, CD_PAST };          // past the rim: a dart, for those that sail
static CORE_BIG cand_t s_cand[SEA_MAX];

static int ships_add(int kind, float gap, int m, int *ord, int n, int cap)
{
    for (int i = 0; i < m && n < cap; i++) {
        cand_t *c = &s_cand[i];
        if (c->kind != kind || c->taken) {
            continue;
        }
        const float g = c->has ? gap * 0.7f : gap;
        int clear = 1;
        for (int k = 0; k < m && clear; k++) {
            const cand_t *o = &s_cand[k];
            clear = !o->taken || (c->x - o->x) * (c->x - o->x) + (c->y - o->y) * (c->y - o->y) >= g * g;
        }
        if (clear) {
            c->taken = 1;
            ord[n++] = c->i;
        }
    }
    return n;
}

static void to_screen(float mx, float my, float *x, float *y);

/* a place on the glass, x y pixels from the lens's middle, is in what it shows by m pixels: the lens, or MAP's left */
static int in_view(float x, float y, float m)
{
    if (!s_map) {
        return x * x + y * y < ((float)RAD - m) * ((float)RAD - m);
    }
    x += (float)s_cx;
    y += (float)s_cy;
    return x >= m && x < (float)(s_mw - 4) - m && y >= m && y < (float)PH - m;
}

static float map_corner(void)          // MAP's glass, or all of it, from home to its farthest corner, in pixels
{
    const int w = s_cx > s_mw - s_cx ? s_cx : s_mw - s_cx;
    return sqrtf((float)(w * w + PH / 2 * (PH / 2)));
}

static float view_reach(void)          // how far round home planes and ships are taken: past the lens's rim, or to MAP's corners
{
    const float c = s_map || !s_side_out ? map_corner() + 8.0f : 0.0f;        // the lens's with the side away: the glass's corners
    return c > RAD * 1.7f ? c : RAD * 1.7f;
}

static int seen_at(float mx, float my)                  // MAP's: a place on the map, pixels east and south of home, is on it
{
    float x, y;
    to_screen(mx, my, &x, &y);
    return in_view(x, y, 0.0f);
}

static int ships_choose(const ui_t *u, uint32_t now, uint32_t sel, int *ord)
{
    static CORE_BIG int all[SEA_MAX];
    static const float GAP[3] = { 30.0f, 18.0f, 9.0f };            // pixels
    const int in_reach = nearest(u, s_tab, now, view_reach() * s_kmpx, sel, all, SEA_MAX);
    int near = 0, m = 0, n = 0;
    for (int k = 0; k < in_reach; k++) {
        const vessel_t *v = &s_tab->v[all[k]];
        const int picked = sel && v->mmsi == sel, sails = vessel_moving(v), buoy = v->kind == SEAK_ATON;
        cand_t c = { all[k], 0, 0, 0, 0, 0, 0 };
        tab_at(u, s_tab, all[k], now, &c.x, &c.y);
        c.x /= s_kmpx;
        c.y /= s_kmpx;
        for (int q = 0; q < NPL && !c.has; q++) {
            c.has = s_pl[q].icao == v->mmsi && s_pl[q].idx >= 0;
        }
        near += !picked;
        c.kind = v->kind == SEAK_SAR || picked || (near <= 3 && !buoy) ? CD_MUST :
                 (s_map ? !seen_at(c.x, -c.y) : c.x * c.x + c.y * c.y >= (float)(RAD * RAD)) ? CD_PAST : sails ? CD_SAILS : CD_LIES;
        if (c.kind == CD_PAST && !sails) {
            continue;
        }
        c.key = c.kind != CD_LIES ? (float)k : buoy ? 1000.0f + (float)k : v->has & SEA_DIM ? -(float)v->len : 0.0f;
        c.key -= c.has ? 3.0f + fabsf(c.key) * 0.2f : 0.0f;
        int i = m++;                                   // the small keys first
        for (; i > 0 && s_cand[i - 1].key > c.key; i--) {
            s_cand[i] = s_cand[i - 1];
        }
        s_cand[i] = c;
    }
    n = ships_add(CD_MUST, 0.0f, m, ord, n, NPL);
    for (int g = 0; g < 3; g++) {
        n = ships_add(CD_SAILS, GAP[g], m, ord, n, NPL * 2 / 3);
    }
    for (int g = 0; g < 3; g++) {
        n = ships_add(CD_LIES, GAP[g], m, ord, n, NPL - 4);
    }
    n = ships_add(CD_SAILS, GAP[2], m, ord, n, NPL - 4);
    return ships_add(CD_PAST, GAP[1], m, ord, n, NPL);
}

static void planes_sync(const ui_t *u, uint32_t now)
{
    int ord[NPL], n = 0;
    const uint32_t sel = s_sea ? u->sea_sel : u->sel;
    if (!s_sea) {
        n = nearest(u, NULL, now, view_reach() * s_kmpx, sel, ord, NPL);
    } else if (s_tab) {
        n = ships_choose(u, now, sel, ord);
    }
    for (int k = 0; k < NPL; k++) {
        s_pl[k].idx = -1;
    }
    for (int i = 0; i < n; i++) {
        for (int k = 0; k < NPL; k++) {
            if (s_pl[k].icao == tab_id(u, s_tab, ord[i])) {
                s_pl[k].idx = ord[i];
                ord[i] = -1;
                break;
            }
        }
    }
    for (int i = 0; i < n; i++) {
        if (ord[i] < 0) {
            continue;
        }
        int at = -1;                                   // a free place, else one whose plane has left
        for (int k = 0; k < NPL; k++) {
            if (s_pl[k].idx < 0 && (at < 0 || (!s_pl[k].icao && s_pl[at].icao))) {
                at = k;
            }
        }
        if (at < 0) {
            break;
        }
        place_free(&s_pl[at]);
        s_pl[at].icao = tab_id(u, s_tab, ord[i]);
        s_pl[at].idx = ord[i];
    }
    s_sel = -1;
    for (int k = 0; k < NPL; k++) {
        if (s_pl[k].idx >= 0) {
            if (s_tab) {
                ship_facts(&s_pl[k], &s_tab->v[s_pl[k].idx]);
            } else {
                plane_facts(&s_pl[k], &u->snap.p[s_pl[k].idx]);
            }
            s_sel = sel && s_pl[k].icao == sel ? k : s_sel;
        }
    }
}

// where a plane is now, or a ship, as its table guesses it on between two answers
static void plane_fly(const ui_t *u, tplane_t *p, uint32_t now, float dt)
{
    p->idx = s_sea && !s_tab ? -1 : tab_find(u, s_tab, p->idx, p->icao);
    if (p->idx < 0) {
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        return;
    }
    float east, north, kt;
    tab_at(u, s_tab, p->idx, now, &east, &north);
    p->x = east / s_kmpx;
    p->y = -north / s_kmpx;
    if (s_tab) {
        const vessel_t *v = &s_tab->v[p->idx];
        const float head = fmaxf(vessel_head(v), 0);
        kt = vessel_moving(v) ? (float)v->sog10 * 0.1f : 0.0f;
        p->nose = head * (float)M_PI / 180.0f;
        p->way = v->has & SEA_COG && kt > 0 ? (float)v->cog10 * 0.1f * (float)M_PI / 180.0f : p->nose;
    } else {
        const plane_t *q = &u->snap.p[p->idx];
        kt = q->gs;
        p->nose = p->way = plane_track(&u->snap, q, now) * (float)M_PI / 180.0f;
    }
    p->vx = sinf(p->way) * kt * 0.000514444f / s_kmpx;
    p->vy = -cosf(p->way) * kt * 0.000514444f / s_kmpx;
}

static void to_screen(float mx, float my, float *x, float *y)   // both from the lens's middle
{
    *x = mx * s_uc + my * s_us;
    *y = my * s_uc - mx * s_us;
}

static void hit_place(tplane_t *p, int h)               // an echo's place on the screen, its arc across the beam there
{
    float x, y;
    to_screen(p->mx[h], p->my[h], &x, &y);
    const float r = sqrtf(x * x + y * y) + 1e-3f, half = r * 0.035f;   // a beam 4 degrees wide; near the middle still an arc
    p->hx[h] = (int16_t)lroundf((float)s_cx + x - 0.5f);
    p->hy[h] = (int16_t)lroundf((float)s_cy + y - 0.5f);
    p->tx[h] = (int16_t)lroundf(-y / r * 128.0f);
    p->ty[h] = (int16_t)lroundf(x / r * 128.0f);
    p->hl[h] = (int16_t)lroundf((half < 3.5f ? 3.5f : half) * 128.0f);
}

/* --- the silhouettes: a shape's outline as the way to its edge, worked out once on a grid; from it a plane's picture at
 * any size and heading: the plane, its dark rim and the light round it --- */
#define SDF_N    64
#define SDF_S    1.8f                  // the grid's reach, in the shape's units; the value: 127 a unit
static int8_t  *s_sdf[SHAPES];         // SDF_N x SDF_N each
// the outline's right half, nose up, a unit each side: a jet, a propeller plane (the radar's core/ui_bigradar.c), a hull, a buoy
static const float SHAPE[SHAPES][10][2] = {
    { { 0, -1 }, { .11f, -.78f }, { .11f, -.22f }, { .95f, .18f }, { .95f, .32f }, { .11f, .14f }, { .09f, .66f }, { .36f, .86f },
      { .36f, .98f }, { 0, .9f } },
    { { 0, -1 }, { .1f, -.9f }, { .1f, -.42f }, { 1, -.42f }, { 1, -.16f }, { .1f, -.16f }, { .07f, .62f }, { .4f, .66f },
      { .4f, .86f }, { 0, .82f } },
    { { 0, -1 }, { .1f, -.82f }, { .19f, -.58f }, { .24f, -.25f }, { .24f, .25f }, { .24f, .72f }, { .23f, .85f }, { .2f, .96f },
      { .1f, 1 }, { 0, 1 } },
    { { 0, -.62f }, { .1f, -.52f }, { .2f, -.42f }, { .4f, -.22f }, { .62f, 0 }, { .4f, .22f }, { .2f, .42f }, { .1f, .52f },
      { .05f, .57f }, { 0, .62f } },
};

static void sdf_make(void)
{
    for (int k = 0; k < SHAPES; k++) {
        for (int j = 0; j < SDF_N; j++) {
            for (int i = 0; i < SDF_N; i++) {
                const float x = fabsf(((float)i + 0.5f) * (2.0f * SDF_S / SDF_N) - SDF_S), y = ((float)j + 0.5f) * (2.0f * SDF_S / SDF_N) - SDF_S;
                float best = 9.0f;
                int in = 0;
                for (int e = 0; e < 9; e++) {          // both halves alike: the right one's edges do
                    const float ax = SHAPE[k][e][0], ay = SHAPE[k][e][1], bx = SHAPE[k][e + 1][0], by = SHAPE[k][e + 1][1];
                    const float ex = bx - ax, ey = by - ay;
                    float t = ((x - ax) * ex + (y - ay) * ey) / (ex * ex + ey * ey);
                    t = t < 0 ? 0 : t > 1 ? 1 : t;
                    const float dx = x - ax - ex * t, dy = y - ay - ey * t, d = dx * dx + dy * dy;
                    best = d < best ? d : best;
                    if ((ay > y) != (by > y) && x < ax + (y - ay) * ex / ey) {
                        in ^= 1;
                    }
                }
                const float d = sqrtf(best) * (in ? -127.0f : 127.0f);
                s_sdf[k][j * SDF_N + i] = (int8_t)lroundf(d > 127 ? 127 : d < -127 ? -127 : d);
            }
        }
    }
}

static void spr_make(tplane_t *p)
{
    const float sz = p->sz, k = (float)SDF_N / (2.0f * SDF_S * sz);     // grid steps a pixel
    uint16_t of[256];                                       // what a pixel gets by its way to the edge
    for (int i = 0; i < 256; i++) {
        const float d = (float)(i - 128) * sz / 127.0f;            // pixels
        const float ink = 0.5f - d, rim = 2.1f - d, li = d > 0 ? 1.0f - d / 7.0f : 1.0f;
        const int a = (int)lroundf(31.0f * (ink < 0 ? 0 : ink > 1 ? 1 : ink)), b = (int)lroundf(31.0f * (rim < 0 ? 0 : rim > 1 ? 1 : rim));
        const int l = li > 0 ? (int)lroundf(31.0f * li * li) : 0;
        of[i] = (uint16_t)(a | b << 5 | l << 10);
    }
    const float c = cosf(p->head) * k, n = sinf(p->head) * k;
    const int dgx = (int)lroundf(c * 256.0f), dgy = (int)lroundf(-n * 256.0f);
    const int8_t *g = s_sdf[p->shape];
    memset(p->spr, 0, SPR_W * SPR_W * 2);
    for (int j = 0; j < SPR_W; j++) {
        const int dy = j - SPR_R, half = (int)sqrtf((float)(SPR_R * SPR_R - dy * dy));
        int gx = (int)lroundf(((float)-half * c + (float)dy * n + SDF_N / 2 - 0.5f) * 256.0f);
        int gy = (int)lroundf(((float)half * n + (float)dy * c + SDF_N / 2 - 0.5f) * 256.0f);
        uint16_t *o = p->spr + j * SPR_W + SPR_R;
        for (int i = -half; i <= half; i++, gx += dgx, gy += dgy) {
            const int ix = gx >> 8, iy = gy >> 8;
            if ((unsigned)ix < SDF_N - 1 && (unsigned)iy < SDF_N - 1) {
                const int8_t *q = g + iy * SDF_N + ix;
                const int u = gx & 255, v = gy & 255;
                const int d = ((q[0] * (256 - u) + q[1] * u) * (256 - v) + (q[SDF_N] * (256 - u) + q[SDF_N + 1] * u) * v) >> 16;
                o[i] = of[d + 128];
            }
        }
    }
    p->spr_head = p->head;
    p->spr_sz = sz;
    p->spr_shape = p->shape;
    p->spr_made = 1;
}

/* where the planes stand now; 1: one of them has moved a pixel, or come in or gone out */
static int dig_place(void)
{
    int moved = 0;
    for (int k = 0; k < NPL; k++) {
        tplane_t *p = &s_pl[k];
        float x, y;
        to_screen(p->x, p->y, &x, &y);
        const int in = p->idx >= 0 && in_view(x, y, 4.0f);
        moved |= in != p->in;
        x += (float)s_cx - 0.5f;
        y += (float)s_cy - 0.5f;
        if (in && (!p->in || fabsf(x - (float)p->ax) > 0.6f || fabsf(y - (float)p->ay) > 0.6f)) {
            p->ax = (int16_t)lroundf(x);
            p->ay = (int16_t)lroundf(y);
            moved = 1;
        }
        p->in = (uint8_t)in;
        p->head = p->nose - (float)s_up * (2.0f * (float)M_PI / 65536.0f);
        p->course = p->way - (float)s_up * (2.0f * (float)M_PI / 65536.0f);
    }
    return moved;
}

/* the pictures that are out by most made again: a few between two pictures of the screen, so a turn costs little at a time */
static void sprites_step(int most)
{
    for (; most > 0; most--) {
        tplane_t *worst = NULL;
        float by = 0.014f;                             // 0.8 degrees
        for (int k = 0; k < NPL; k++) {
            tplane_t *p = &s_pl[k];
            const float d = !p->spr_made ? 9.0f : p->spr_shape != p->shape || fabsf(p->spr_sz - p->sz) > 0.3f ? 8.0f :
                            fabsf(remainderf(p->head - p->spr_head, 2.0f * (float)M_PI));
            if (p->in && d > by) {
                by = d;
                worst = p;
            }
        }
        if (!worst) {
            return;
        }
        spr_make(worst);
    }
}

typedef struct { int16_t x, y; uint16_t amp; int16_t tx, ty, hl; int8_t bw, bh; } blip_t;   // bw, bh: half its box
#define MAX_BLIPS (NPL * NHIT)
static blip_t   *s_blip;               // MAX_BLIPS
static int    s_nblip;

/* --- the planes' labels, as a controller's scope writes them: drawn by the computer, so they do not fade with the
 * echoes. only the echo waits for the beam: a label goes on with its plane, a pixel at a time, or each pass of the beam
 * made it jump. it stands only where it covers no other label and no other plane; those that stand keep their place while
 * they can, and one that must change its side glides there. a label's pixels are in its plane's list, the thin lines' in
 * one of their own, row after row */
/* a pixel in a word: its column | the text's own light, 0..1023, << 12 | how much of the ground stays, 0..64, << 24 */
#define MAX_LAB  15                    // twelve planes' and the rings' numbers
#define LAB_H    27                    // two lines
#define LAB_LINE 13
#define LAB_L    720                   // the text's light, of 1023
static uint32_t *s_tx;
#define MAX_LED  5200
#define MAX_TX   MAX_LED
static struct { uint32_t w; int16_t y; } *s_led;           // the leaders' pixels, the first over the last
static int       s_nled;
static uint16_t *s_tx0;                // PH + 1
static int       s_ntx;
static uint8_t  *s_lcov;               // a label's coverage while it is made: LBW x LBH
static const int8_t PLACE[6][2] = { { 1, -1 }, { 1, 1 }, { -1, -1 }, { -1, 1 }, { 1, 0 }, { -1, 0 } };   // from the plane

static uint32_t tx_word(int x, int light, int cov, int dim)
{
    return (uint32_t)x | (uint32_t)((light * cov) >> 8) << 12 | (uint32_t)(64 - (dim >> 2)) << 24;
}

static void led_put(int x, int y, int cov)
{
    if (cov >= 24 && s_nled < MAX_LED && y >= 0 && y < PH && x >= s_xa[y] && x <= s_xb[y]) {
        s_led[s_nled].w = tx_word(x, s_look.digital ? 900 : LAB_L, cov, cov);
        s_led[s_nled++].y = (int16_t)y;
    }
}

static void lab_text(const char *t, int x, int y)
{
    for (; *t; t++) {
        const glyph_t *g = NULL;
        for (int k = 0; k < FONT_LABEL.count && !g; k++) {
            g = FONT_LABEL.glyphs[k].cp == (uint8_t)*t ? &FONT_LABEL.glyphs[k] : NULL;
        }
        if (g) {
            const uint8_t *b = FONT_LABEL.bitmap + g->off;
            for (int r = 0; r < g->h; r++, b += (g->w + 1) / 2) {
                for (int c = 0; c < g->w; c++) {
                    const int v = ((c & 1) ? b[c >> 1] & 15 : b[c >> 1] >> 4) * 17;
                    const int px = x + g->xo + c, py = y + g->yo + r;
                    if (v && px >= 0 && px < LBW && py >= 0 && py < LBH) {
                        s_lcov[py * LBW + px] = (uint8_t)v;
                    }
                }
            }
        }
        x += 8;                                        // the font's figures and letters are each as wide; a space too
    }
}

static void lab_make(tplane_t *p, int bw)
{
    int n = 0;
    memset(s_lcov, 0, LBW * LBH);
    lab_text(p->l1, 2, 2);
    lab_text(p->l2, 2, 2 + LAB_LINE);
    for (int y = 0; y < LBH; y++) {
        p->lrow[y] = (uint16_t)n;
        for (int x = 0; x < bw + 4; x++) {
            const uint8_t *c = s_lcov + y * LBW + x;
            int m = *c;                                // the ground put out a pixel round the letters: no box, a rim
            for (int yy = y ? -1 : 0; yy <= (y < LBH - 1 ? 1 : 0); yy++) {
                for (int xx = x ? -1 : 0; xx <= 1; xx++) {
                    m = c[yy * LBW + xx] > m ? c[yy * LBW + xx] : m;
                }
            }
            int light = LAB_L;
            if (s_look.digital) {                      // the map under it is bright: a rim two pixels wide, the flight whitest
                int far = 0;
                for (int yy = y > 1 ? -2 : -y; yy <= (y < LBH - 2 ? 2 : LBH - 1 - y); yy++) {
                    for (int xx = x > 1 ? -2 : -x; xx <= 2; xx++) {
                        far = c[yy * LBW + xx] > far ? c[yy * LBW + xx] : far;
                    }
                }
                m = far * 3 / 4 > m ? far * 3 / 4 : m;
                light = y <= LAB_LINE ? 1020 : 800;
            } else {
                m = m * 3 / 4 > *c ? m * 3 / 4 : *c;
            }
            if (m >= 40 && n < LPX) {
                p->lpx[n++] = tx_word(x, light, *c, m);
            }
        }
    }
    p->lrow[LBH] = (uint16_t)n;
    p->made = 1;
}

static void leader(const tplane_t *p, int bx, int by, int bw)   // as much of it seen as of its label
{
    const float most = 110.0f * (float)p->la / 16.0f;
    // the leader: from the arc's edge to the label's nearest side, thin and dimmer
    const float x0 = p->ax, y0 = p->ay, clear = s_look.digital ? p->sz + 4.0f : 9.0f;
    const float x1 = x0 < bx ? bx - 3 : bx + bw + 2, y1 = by + LAB_LINE - 1;
    const float dx = x1 - x0, dy = y1 - y0, ln = sqrtf(dx * dx + dy * dy);
    const int steep = fabsf(dy) > fabsf(dx), n = (int)(steep ? fabsf(dy) : fabsf(dx));
    for (int i = 0; i <= n && n; i++) {
        const float f = (float)i / (float)n;
        if (f * ln < clear) {
            continue;
        }
        const float x = x0 + dx * f, y = y0 + dy * f, a = steep ? x : y, fr = a - floorf(a);
        const int c0 = (int)(most * (1.0f - fr)), c1 = (int)(most * fr), at = (int)floorf(a);
        led_put(steep ? at : (int)lroundf(x), steep ? (int)lroundf(y) : at, c0);
        led_put(steep ? at + 1 : (int)lroundf(x), steep ? (int)lroundf(y) : at + 1, c1);
    }
}

static void trail(const tplane_t *p)                    // where it came from: a line behind it, going out
{
    const float s = p->sz, dx = -sinf(p->course), dy = cosf(p->course);
    const int steep = fabsf(dy) > fabsf(dx);
    const float step = 1.0f / (steep ? fabsf(dy) : fabsf(dx));
    for (float r = s + 3.0f; r < s + 36.0f; r += step) {
        const float x = (float)p->ax + dx * r, y = (float)p->ay + dy * r, a = steep ? x : y, fr = a - floorf(a);
        const float l = 230.0f * (1.0f - (r - s - 3.0f) / 33.0f);
        const int at = (int)floorf(a);
        led_put(steep ? at : (int)lroundf(x), steep ? (int)lroundf(y) : at, (int)(l * (1.0f - fr)));
        led_put(steep ? at + 1 : (int)lroundf(x), steep ? (int)lroundf(y) : at + 1, (int)(l * fr));
    }
}

// the way it goes in a time that depends on the range, so that the lines are as long on each
static float ahead_px(const tplane_t *p)
{
    static const int T[2][7] = { { 5, 10, 15, 30, 60, 120, 300 }, { 60, 180, 360, 720, 1200, 2400, 3600 } };
    const float fast = s_sea ? 0.0103f : 0.25f;        // a jet's 250 m/s, a ship's 20 knots
    int t = T[s_sea][0];
    for (int k = 1; k < 7; k++) {
        t = fast / s_kmpx * (float)T[s_sea][k] <= 85.0f ? T[s_sea][k] : t;
    }
    return sqrtf(p->vx * p->vx + p->vy * p->vy) * (float)t;
}

static CORE_BIG struct { int16_t x, y, a; const tplane_t *p; } s_dlab[NPL + 3];   // the labels seen: drawn from their planes' lists
static int s_ndlab;

static int lab_fresh(const tplane_t *p, uint32_t bnow)  // found by the beam in the last turn and a quarter
{
    if (s_look.digital || !p->in) {
        return p->in;
    }
    return p->nh > 0 && bnow - p->hit[p->nh - 1] < 81920u;
}

static CORE_BIG tplane_t s_ringlab[3];            // the rings' numbers: labels of no plane

static void ring_round(const tplane_t *p)               // the picked plane: a thin ring round it
{
    const float r = s_look.digital ? fmaxf(21.0f, p->sz + 5.0f) : 13.0f;
    const int n = (int)r + 2;
    for (int y = -n; y <= n; y++) {
        for (int x = -n; x <= n; x++) {
            const float d2 = (float)(x * x + y * y);
            if (d2 > (r - 1.3f) * (r - 1.3f) && d2 < (r + 1.3f) * (r + 1.3f)) {
                led_put(p->ax + x, p->ay + y, (int)(cover(sqrtf(d2) - r, 1.3f) * 240.0f));
            }
        }
    }
}

static int label_wide(const tplane_t *p)
{
    const int l1 = (int)strlen(p->l1), l2 = (int)strlen(p->l2);
    return (l1 > l2 ? l1 : l2) * 8;
}

static int label_ok(const tplane_t *p, int bx, int by, int bw, const int16_t (*box)[4], int nb, uint32_t bnow)
{
    for (int c = 0; c < 4; c++) {                      // all of it in the lens
        const int dx = (c & 1 ? bx + bw : bx) - s_cx, dy = (c & 2 ? by + LAB_H : by) - s_cy;
        if (!in_view((float)dx, (float)dy, 5.0f)) {
            return 0;
        }
    }
    for (int b = 0; b < nb; b++) {
        if (bx <= box[b][2] + 4 && bx + bw + 4 >= box[b][0] && by <= box[b][3] + 2 && by + LAB_H + 2 >= box[b][1]) {
            return 0;
        }
    }
    const int far = s_look.digital ? 13 : 6;
    for (int k = 0; k < NPL; k++) {
        const tplane_t *z = &s_pl[k];
        if (z != p && lab_fresh(z, bnow) && z->ax >= bx - far && z->ax <= bx + bw + far && z->ay >= by - far && z->ay <= by + LAB_H + far) {
            return 0;
        }
    }
    return 1;
}

/* --- the others behind them: the ships round home behind the planes, the planes over the sea behind the ships. silhouettes in
 * the lamp's own colour, small and faint, no names and no echoes, the ground put out round each: the roads are of that
 * colour too. each one's pixels are made when it turns --- */
#define NGH    24
#define GH_PX  340
#define GH_R   13                      // the reach of one, pixels
typedef struct {
    uint32_t id;                       // whose: as a place's. 0 nobody's
    int      idx;                      // where its table has it, -1: not wanted now
    int16_t  x, y;                     // on the screen
    uint8_t  in, shape, made, made_shape;
    float    head, sz, made_head, made_sz;
    int      n;
    struct { int8_t x, y; uint8_t k, rim; } px[GH_PX];
} ghost_t;
static CORE_BIG ghost_t s_gh[NGH];
static const sea_t *s_under;           // the ships behind the planes in this picture, NULL: none
static int          s_over;            // the planes are behind the ships

static void ghosts_sync(const ui_t *u, uint32_t now)   // which: the nearest that are in the lens, no two on one spot
{
    static CORE_BIG int all[NTAB];
    int ord[NGH], n = 0;
    float at[NGH][2];
    const int m = s_under || s_over ? nearest(u, s_under, now, ((s_map ? map_corner() : (float)RAD) + 4.0f) * s_kmpx, 0, all, NTAB) : 0;
    for (int i = 0; i < m && n < NGH; i++) {
        float x, y;
        int clear = tab_at(u, s_under, all[i], now, &x, &y) == 1;
        x /= s_kmpx;
        y /= s_kmpx;
        for (int k = 0; k < n && clear; k++) {
            clear = (x - at[k][0]) * (x - at[k][0]) + (y - at[k][1]) * (y - at[k][1]) >= 14.0f * 14.0f;
        }
        if (clear) {
            at[n][0] = x;
            at[n][1] = y;
            ord[n++] = all[i];
        }
    }
    for (int k = 0; k < NGH; k++) {
        s_gh[k].idx = -1;
    }
    for (int pass = 0; pass < 2; pass++) {             // those that have a place, then the new ones
        for (int i = 0; i < n; i++) {
            const uint32_t id = ord[i] < 0 ? 0 : tab_id(u, s_under, ord[i]);
            for (int k = 0; k < NGH && id; k++) {
                if (s_gh[k].idx < 0 && (pass || s_gh[k].id == id)) {
                    s_gh[k].made = s_gh[k].id == id && s_gh[k].made;
                    s_gh[k].id = id;
                    s_gh[k].idx = ord[i];
                    ord[i] = -1;
                    break;
                }
            }
        }
    }
}

static int ghosts_place(const ui_t *u, uint32_t now)   // where they stand now; 1: one has moved, or come or gone
{
    static const float SIZE[3] = { 8.0f, 10.0f, 7.0f };
    int moved = 0;
    for (int k = 0; k < NGH; k++) {
        ghost_t *g = &s_gh[k];
        float east = 0, north = 0, x = 0, y = 0, a;
        g->idx = s_under || s_over ? tab_find(u, s_under, g->idx, g->id) : -1;
        int in = g->idx >= 0 && tab_at(u, s_under, g->idx, now, &east, &north) == 1;         // no buoys behind the planes
        if (in) {
            to_screen(east / s_kmpx, -north / s_kmpx, &x, &y);
            in = in_view(x, y, 6.0f);
        }
        moved |= in != g->in;
        g->in = (uint8_t)in;
        if (!in) {
            continue;
        }
        x += (float)s_cx - 0.5f;
        y += (float)s_cy - 0.5f;
        if (fabsf(x - (float)g->x) > 0.6f || fabsf(y - (float)g->y) > 0.6f) {
            g->x = (int16_t)lroundf(x);
            g->y = (int16_t)lroundf(y);
            moved = 1;
        }
        if (s_under) {
            const vessel_t *v = &s_under->v[g->idx];
            a = fmaxf(vessel_head(v), 0);
            g->shape = (uint8_t)hull_shape(v);
            g->sz = g->shape == SH_BUOY ? 5.0f : fminf(hull_size(v) * 0.8f, 10.0f);
        } else {
            const int s = tube_shape(&u->snap.p[g->idx]);
            a = plane_track(&u->snap, &u->snap.p[g->idx], now);
            g->shape = s == 2 ? SH_PROPELLER : SH_JET;
            g->sz = SIZE[s];
        }
        g->head = a * (float)M_PI / 180.0f - (float)s_up * (2.0f * (float)M_PI / 65536.0f);
    }
    return moved;
}

static void ghost_make(ghost_t *g)
{
    const float k = (float)SDF_N / (2.0f * SDF_S * g->sz), c = cosf(g->head) * k, s = sinf(g->head) * k;
    const int8_t *f = s_sdf[g->shape];
    g->n = 0;
    for (int y = -GH_R; y <= GH_R; y++) {
        for (int x = -GH_R; x <= GH_R; x++) {
            const float gx = (float)x * c + (float)y * s + SDF_N / 2 - 0.5f, gy = (float)y * c - (float)x * s + SDF_N / 2 - 0.5f;
            const int ix = (int)gx, iy = (int)gy;
            if (gx < 0 || gy < 0 || ix >= SDF_N - 1 || iy >= SDF_N - 1) {
                continue;
            }
            const int8_t *q = f + iy * SDF_N + ix;
            const float u = gx - (float)ix, v = gy - (float)iy;
            const float d = (((float)q[0] * (1 - u) + (float)q[1] * u) * (1 - v) + ((float)q[SDF_N] * (1 - u) + (float)q[SDF_N + 1] * u) * v) * g->sz / 127.0f;
            const int in = (int)((0.5f - d) * 255.0f), rim = (int)((2.6f - d) * 200.0f);
            if (rim >= 40 && g->n < GH_PX) {
                g->px[g->n].x = (int8_t)x;
                g->px[g->n].y = (int8_t)y;
                g->px[g->n].k = (uint8_t)(in < 0 ? 0 : in > 255 ? 255 : in);
                g->px[g->n++].rim = (uint8_t)(rim > 200 ? 200 : rim);
            }
        }
    }
    g->made = 1;
    g->made_head = g->head;
    g->made_sz = g->sz;
    g->made_shape = g->shape;
}

static int ghosts_step(int most)                       // the pictures that are out made again, a few at a time; 1: some were
{
    int done = 0;
    for (int k = 0; k < NGH && done < most; k++) {
        ghost_t *g = &s_gh[k];
        if (g->in && (!g->made || g->made_shape != g->shape || fabsf(g->made_sz - g->sz) > 0.3f ||
                      fabsf(remainderf(g->head - g->made_head, 2.0f * (float)M_PI)) > 0.05f)) {
            ghost_make(g);
            done++;
        }
    }
    return done;
}

/* the WiFi gone, and not only for a moment (a join again takes seconds): NO WIFI on a lit plate over every window's picture, low
 * in its middle, and in the side's corner. the planes half as bright: they only go on the way they went. the plate is put on
 * each picture when all under it is there, in whole cache lines; gone, the frames are painted anew */
#define LOST_MS  10000u
#define PLATE_W  160
#define PLATE_H  34
#define PLATE_Y  (PH - 62)
_Static_assert(PLATE_W % 32 == 0 && PW % 32 == 0, "the plate is whole cache lines, turned over too");
static CORE_BIG uint16_t s_plate[PLATE_H * PLATE_W];
static int      s_lost, s_plate_k = -1;                // on; and how bright the plate was made
static uint32_t s_lost_at;                             // since when there is none, 0: there is

static void ghosts_put(void)
{
    static const int LIGHT[3][2] = { { 230, 420 }, { 470, 760 }, { 330, 620 } };       // the planes' ground is a bright one
    const int light = LIGHT[!s_look.digital ? 0 : s_sea ? 2 : 1][s_behind > 1] >> s_lost, dark = s_behind > 1 ? 256 : 190;
    for (int k = 0; k < NGH; k++) {
        const ghost_t *g = &s_gh[k];
        for (int i = 0; i < g->n && g->in && g->made; i++) {
            const int x = g->x + g->px[i].x, y = g->y + g->px[i].y;
            if (s_nled < MAX_LED && y >= 0 && y < PH && x >= s_xa[y] && x <= s_xb[y]) {
                const int rim = (g->px[i].rim * dark) >> 8;
                s_led[s_nled].w = tx_word(x, light, g->px[i].k, g->px[i].k > rim ? g->px[i].k : rim);
                s_led[s_nled++].y = (int16_t)y;
            }
        }
    }
}

static int ghosts_in(void)             // for the log
{
    int n = 0;
    for (int k = 0; k < NGH; k++) {
        n += s_gh[k].in;
    }
    return n;
}

static int s_lab_moves;                // a label is on its way, or coming or going: again in the next picture

static void labels_make(uint32_t bnow)
{
    s_nled = 0;
    s_ndlab = 0;
    int16_t box[MAX_LAB][4];
    int nb = 0;
    for (int k = 0; k < s_nring && s_show_rings; k++) {    // each ring's distance under it, right of the north line
        tplane_t *p = &s_ringlab[k];
        char t[16];
        if (k == s_nring - 1) {
            snprintf(t, sizeof t, "%g %s", (double)s_ring_n[k], s_unit_word);
        } else {
            snprintf(t, sizeof t, "%g", (double)s_ring_n[k]);
        }
        if (strcmp(t, p->l1)) {
            strcpy(p->l1, t);
            p->made = 0;
        }
        const int bw = label_wide(p);
        if (!p->made) {
            lab_make(p, bw);
        }
        box[nb][0] = (int16_t)(s_cx + 5);
        box[nb][1] = (int16_t)(s_cy - (int)s_ring[k] + 2);
        box[nb][2] = (int16_t)(box[nb][0] + bw);
        box[nb][3] = (int16_t)(box[nb][1] + LAB_LINE);
        s_dlab[s_ndlab].x = (int16_t)(box[nb][0] - 2);
        s_dlab[s_ndlab].y = (int16_t)(box[nb++][1] - 2);
        s_dlab[s_ndlab].a = 16;
        s_dlab[s_ndlab++].p = p;
    }
    int ord[NPL], key[NPL], n = 0;                     // those that have a label first, then from the middle out
    for (int k = 0; k < NPL; k++) {
        const tplane_t *p = &s_pl[k];
        if (!lab_fresh(p, bnow) || p->mark) {
            s_pl[k].lab = 0;
            continue;
        }
        const int dx = p->ax - s_cx, dy = p->ay - s_cy;             // the ships that lie still after those that go, the picked one first
        const int d = dx * dx + dy * dy + (p->lab ? 0 : 1 << 20) + (p->still ? 1 << 19 : 0) - (k == s_sel ? 1 << 22 : 0);
        int i = n++;
        for (; i > 0 && key[i - 1] > d; i--) {
            key[i] = key[i - 1];
            ord[i] = ord[i - 1];
        }
        key[i] = d;
        ord[i] = k;
    }
    for (int i = 0; i < n; i++) {
        tplane_t *p = &s_pl[ord[i]];
        const int was = p->lab, hx = p->ax, hy = p->ay, bw = label_wide(p), off = s_look.digital ? 22 : 19;
        const float line = s_look.digital && s_show_lines && !p->still ? ahead_px(p) : 0.0f, lx = sinf(p->course), ly = -cosf(p->course);
        if (s_look.digital && !p->still) {
            trail(p);
        }
        if (ord[i] == s_sel) {
            ring_round(p);
        }
        p->lab = 0;
        /* the place it had first, then the six; with a line ahead of the plane, clear of it at first, then anywhere */
        for (int t = was ? 0 : 1; s_look.labels && t < (line > 0 ? 14 : 7) && !p->lab && nb < MAX_LAB; t++) {
            if (t == 7 && !was) {
                continue;
            }
            const int q = t % 7 ? t % 7 - 1 : was - 1;
            const int bx = PLACE[q][0] > 0 ? hx + off : hx - off - bw, by = hy - LAB_H / 2 + PLACE[q][1] * 20;
            int ok = 1;
            for (float r = p->sz; r < line && r < 110.0f && t < 7 && ok; r += 5.0f) {
                const float x = (float)hx + lx * r, y = (float)hy + ly * r;
                ok = x < (float)(bx - 3) || x > (float)(bx + bw + 3) || y < (float)(by - 2) || y > (float)(by + LAB_H + 2);
            }
            if (ok && label_ok(p, bx, by, bw, box, nb, bnow)) {
                box[nb][0] = (int16_t)bx;
                box[nb][1] = (int16_t)by;
                box[nb][2] = (int16_t)(bx + bw);
                box[nb++][3] = (int16_t)(by + LAB_H);
                p->lab = q + 1;
                p->wx = (float)(bx - hx);
                p->wy = (float)(by - hy);
                if (!p->la) {                          // it comes where it belongs
                    p->ox = p->wx;
                    p->oy = p->wy;
                }
            }
        }
    }
    s_lab_moves = 0;
    for (int k = 0; k < NPL; k++) {                    // each a step on its way, and its brightness one
        tplane_t *p = &s_pl[k];
        p->la = (uint8_t)(p->lab ? (p->la < 16 ? p->la + 1 : 16) : p->la ? p->la - 1 : 0);
        if (!p->la) {
            continue;
        }
        const float dx = p->wx - p->ox, dy = p->wy - p->oy;
        const int there = fabsf(dx) < 0.6f && fabsf(dy) < 0.6f;
        p->ox = there ? p->wx : p->ox + dx * 0.11f;
        p->oy = there ? p->wy : p->oy + dy * 0.11f;
        s_lab_moves |= !there || p->la != (p->lab ? 16 : 0);
        const int bw = label_wide(p), bx = p->ax + (int)lroundf(p->ox), by = p->ay + (int)lroundf(p->oy);
        if (!p->made) {
            lab_make(p, bw);
        }
        leader(p, bx, by, bw);
        s_dlab[s_ndlab].x = (int16_t)(bx - 2);
        s_dlab[s_ndlab].y = (int16_t)(by - 2);
        s_dlab[s_ndlab].a = p->la;
        s_dlab[s_ndlab++].p = p;
    }
    ghosts_put();                                      // the last: under all of these
    memset(s_tx0, 0, (PH + 1) * sizeof *s_tx0);                    // the lines into rows: how many each has, then put in from its end down
    for (int i = 0; i < s_nled; i++) {
        s_tx0[s_led[i].y + 1]++;
    }
    for (int y = 0; y < PH; y++) {
        s_tx0[y + 1] = (uint16_t)(s_tx0[y + 1] + s_tx0[y]);
    }
    s_ntx = s_tx0[PH];
    for (int i = 0; i < s_nled; i++) {
        s_tx[--s_tx0[s_led[i].y + 1]] = s_led[i].w;
    }
    for (int y = 0; y < PH; y++) {
        s_tx0[y] = s_tx0[y + 1];
    }
    s_tx0[PH] = (uint16_t)s_ntx;
}

static volatile uint32_t s_frame_no;   // the pictures drawn so far

static void planes_step(const ui_t *u, uint32_t now_ms, float dt, uint32_t bprev, uint32_t bnow)
{
    s_nblip = 0;
    int again = s_lab_moves;
    const uint32_t step = bnow - bprev;
    const float ms_deg = (float)s_look.turn_ms / 360.0f;           // the fades are times: in degrees at this speed
    const float tau = (float)glow_ms() * 2.2f / ms_deg;            // an echo is strong and stays longer than the ground: a trail
    const float flash = (float)FLASH_PLANE_MS / ms_deg;
    for (int k = 0; k < NPL; k++) {
        tplane_t *p = &s_pl[k];
        if (!p->icao) {
            continue;
        }
        again |= p->lab && !lab_fresh(p, bnow);
        plane_fly(u, p, now_ms, dt);
        if (p->idx < 0 && !p->la && (!p->nh || bnow - p->hit[p->nh - 1] > 3u * 65536u)) {      // it left, and nothing of it is seen
            place_free(p);
            continue;
        }
        const float r = sqrtf(p->x * p->x + p->y * p->y);
        if (p->idx >= 0 && r < RAD - 3 && step < 65536u) {
            float x, y;
            to_screen(p->x, p->y, &x, &y);
            const uint16_t d = (uint16_t)(bearing16(x, y) - (uint16_t)bprev);
            if (d < step) {                            // the beam went over it this frame: the oldest echo goes
                if (p->nh == NHIT) {
                    memmove(&p->hit[0], &p->hit[1], (NHIT - 1) * sizeof p->hit[0]);
                    memmove(&p->mx[0], &p->mx[1], (NHIT - 1) * sizeof p->mx[0]);
                    memmove(&p->my[0], &p->my[1], (NHIT - 1) * sizeof p->my[0]);
                    memmove(&p->hx[0], &p->hx[1], (NHIT - 1) * sizeof p->hx[0]);
                    memmove(&p->hy[0], &p->hy[1], (NHIT - 1) * sizeof p->hy[0]);
                    memmove(&p->tx[0], &p->tx[1], (NHIT - 1) * sizeof p->tx[0]);
                    memmove(&p->ty[0], &p->ty[1], (NHIT - 1) * sizeof p->ty[0]);
                    memmove(&p->hl[0], &p->hl[1], (NHIT - 1) * sizeof p->hl[0]);
                    p->nh--;
                }
                const int at = p->nh++;
                p->hit[at] = bprev + d;
                p->mx[at] = p->x;
                p->my[at] = p->y;
                hit_place(p, at);
                again = 1;
                const int64_t now = esp_timer_get_time();
                if (!p->mark && (s_found < 0 || now - s_found_at > (s_page == PG_GAUGES ? 20000000 : 4500000))) {   // long enough to read the one before
                    s_found = k;
                    s_found_at = now;
                }
            }
        }
        if (s_look.digital) {                          // steady: only the light round it follows the beam
            float x, y;
            to_screen(p->x, p->y, &x, &y);
            const float e = 1.0f - (float)(uint16_t)((uint16_t)bnow - bearing16(x, y)) * (360.0f / 65536.0f) / 110.0f;
            p->halo = (uint8_t)(s_map ? (s_made.map == 2 ? 0.0f : 8.0f) : 5.0f + (e > 0 ? 17.0f * e * e : 0.0f));   // MAP: steady. CLASSIC: none
            continue;
        }
        for (int h = 0; h < p->nh; h++) {
            const float deg = (float)(bnow - p->hit[h]) * (360.0f / 65536.0f);
            const float a = (s_lost ? 512.0f : 1023.0f) * p->echo * (0.85f * expf(-deg / tau) + 0.35f * expf(-deg / flash));
            if (a >= 16.0f && s_nblip < MAX_BLIPS) {
                const int tx = p->tx[h], ty = p->ty[h], hl = p->hl[h];
                s_blip[s_nblip++] = (blip_t){ p->hx[h], p->hy[h], (uint16_t)(a > 1300.0f ? 1300 : a), (int16_t)tx, (int16_t)ty,
                                              (int16_t)hl, (int8_t)((abs(tx) * (hl + 128) + abs(ty) * 384) / 16384 + 1),
                                              (int8_t)((abs(ty) * (hl + 128) + abs(tx) * 384) / 16384 + 1) };
            }
        }
    }
    again |= s_relabel;                                // asked for from outside, or by a plane at another height
    s_relabel = 0;
    again |= (again || !(s_frame_no & 3)) && dig_place();
    if (s_look.digital) {
        sprites_step(2);
    }
    again |= !(s_frame_no & 3) && ghosts_place(u, now_ms);
    again |= ghosts_step(2);
    if (again) {
        labels_make(bnow);
    }
}

/* --- the lens's rows on their way to the frame ---
 * drawn straight into it, a third of the drawing was waiting: the cache reads every line out of the PSRAM before it is
 * written over, while the panel reads there too. so four rows at a time are drawn in the internal RAM and go by DMA, each
 * core's own channel, while it draws the next four. what the cache holds of the frames there is never written: only the
 * ends of a row, less than a cache line each, go by hand, the scale beside them is in the same lines */
#define STR_W 512                      // the lens's columns, and all of MAP's left
#define STR_H 4
#define STR_PX (STR_H * STR_W)         // a half's pixels: four rows of 512, or two of all of the glass (MAP with the side away)
_Static_assert(LENS_XA - RAD > LENS_SX0 && LENS_XA + RAD < LENS_SX0 + STR_W && LENS_SX0 % 32 == 0, "the lens with the side away in a strip's rows, begun on a cache line");
typedef struct {
    uint16_t px[2][STR_PX];            // one half is drawn while the other goes
    dma_descriptor_t tx[2][STR_H], rx[2][STR_H];
    int half;                          // being drawn
    volatile dma_descriptor_t *last;   // the last of the rows on their way, NULL: none
} strip_t;
static strip_t *s_strip[2];            // a core's own; in the internal RAM
static int      s_sw = STR_W, s_sh = STR_H;        // its rows now, how wide and how many: the internal RAM has no room for wider
static gdma_channel_handle_t s_dma_tx[2], s_dma_rx[2];

static int strip_dma(void)             // once: the two channels, set as the display library sets its own
{
    for (int c = 0; c < 2; c++) {
        gdma_channel_alloc_config_t tc = { .direction = GDMA_CHANNEL_DIRECTION_TX, .flags.reserve_sibling = 1 };
        if (gdma_new_ahb_channel(&tc, &s_dma_tx[c]) != ESP_OK) {
            return 0;
        }
        gdma_channel_alloc_config_t rc = { .direction = GDMA_CHANNEL_DIRECTION_RX, .sibling_chan = s_dma_tx[c] };
        if (gdma_new_ahb_channel(&rc, &s_dma_rx[c]) != ESP_OK) {
            return 0;
        }
        gdma_trigger_t from = GDMA_MAKE_TRIGGER(GDMA_TRIG_PERIPH_M2M, 0);
        uint32_t mask = 0;
        if (gdma_get_free_m2m_trig_id_mask(s_dma_tx[c], &mask) == ESP_OK && mask) {
            from.instance_id = __builtin_ctz(mask);
        }
        const gdma_strategy_config_t plain = { 0 };
        const gdma_transfer_config_t by = { .max_data_burst_size = 64, .access_ext_mem = true };
        if (gdma_connect(s_dma_rx[c], from) != ESP_OK || gdma_connect(s_dma_tx[c], from) != ESP_OK ||
            gdma_apply_strategy(s_dma_tx[c], &plain) != ESP_OK || gdma_apply_strategy(s_dma_rx[c], &plain) != ESP_OK ||
            gdma_config_transfer(s_dma_tx[c], &by) != ESP_OK || gdma_config_transfer(s_dma_rx[c], &by) != ESP_OK) {
            return 0;
        }
    }
    return 1;
}

static void IRAM_ATTR strip_wait(strip_t *S)   // the rows sent before are there: the DMA gives its last descriptor back
{
    const uint32_t from = esp_cpu_get_cycle_count();
    while (S->last && S->last->dw0.owner == DMA_DESCRIPTOR_BUFFER_OWNER_DMA && esp_cpu_get_cycle_count() - from < 240u * 2000u) {
    }
    S->last = NULL;
}

/* a strip's row the other way round in place, pixel x to sw - 1 - x: xa .. xb - 1 and where they go. two pixels a word:
 * word i is word sw / 2 - 1 - i with its halves swapped */
static inline __attribute__((always_inline)) void turn_row(uint16_t *px, int xa, int xb, int sw)
{
    typedef uint32_t __attribute__((may_alias)) word_t;
    _Static_assert(STR_W % 2 == 0 && PW % 2 == 0 && (PW - STR_W) % 32 == 0, "a strip's rows are whole words, turned on a cache line");
    word_t *w = (word_t *)(void *)px;
    for (int i = (xa < sw - xb ? xa : sw - xb) >> 1, j = sw / 2 - 1 - i; i < j; i++, j--) {
        const uint32_t a = w[i], b = w[j];
        w[i] = b >> 16 | b << 16;
        w[j] = a >> 16 | a << 16;
    }
}

static void __attribute__((noinline)) IRAM_ATTR strip_send(int core, uint16_t *fb, int y0)
{
    strip_t *S = s_strip[core];
    const int h = S->half, sw = s_sw, x0 = s_sx0;     // its rows begin x0 into the glass's
    int n = 0;
    for (int r = 0; r < s_sh; r++) {
        int xa = s_xa[y0 + r] - x0, xb = s_xb[y0 + r] + 1 - x0;
        uint16_t *px = S->px[h] + r * sw, *to = fb + (y0 + r) * PW + x0;
        if (xa >= xb) {
            continue;
        }
        if (s_turned) {                                // the row back to front: its pixel x is then the frame's PW - x0 - sw + x
            turn_row(px, xa, xb, sw);                  // of the row PH - 1 - y, a cache line's start still one
            to = fb + (PH - 1 - (y0 + r)) * PW + (PW - x0 - sw);
            const int was = xa;
            xa = sw - xb;
            xb = sw - was;
        }
        int a = (xa + 31) & ~31, b = xb & ~31;
        if (a < b) {
            const uint32_t bytes = (uint32_t)(b - a) * 2;
            dma_descriptor_t *t = &S->tx[h][n], *w = &S->rx[h][n];
            t->dw0 = (typeof(t->dw0)){ .size = bytes, .length = bytes, .owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA };
            w->dw0 = (typeof(w->dw0)){ .size = bytes, .owner = DMA_DESCRIPTOR_BUFFER_OWNER_DMA };
            t->buffer = px + a;
            w->buffer = to + a;
            t->next = w->next = NULL;
            if (n) {
                S->tx[h][n - 1].next = t;
                S->rx[h][n - 1].next = w;
            }
            n++;
        } else {
            a = b = xb;                                // a short row: all of it by hand
        }
        if (xa < a) {
            memcpy(to + xa, px + xa, (size_t)(a - xa) * 2);
            disp_tube_written(to + xa, (size_t)(a - xa) * 2);
        }
        if (b < xb) {
            memcpy(to + b, px + b, (size_t)(xb - b) * 2);
            disp_tube_written(to + b, (size_t)(xb - b) * 2);
        }
    }
    strip_wait(S);
    if (n) {
        /* the panel's fill first. its copies into the bounce buffers share the GDMA, round-robin, with these channels: MAP's
         * left, all of it each picture, made the fill late some 600 times a second (bands of an older picture on the glass) */
        disp_tube_pace();
        S->tx[h][n - 1].dw0.suc_eof = 1;
        S->last = &S->rx[h][n - 1];
        gdma_start(s_dma_rx[core], (intptr_t)S->rx[h]);
        gdma_start(s_dma_tx[core], (intptr_t)S->tx[h]);
        S->half = !h;
    }
}

/* the picture turned to a bearing at the top: the echoes go round with the ground, and so the beam passed each when it
 * passed the bearing it has now. the nodes take their echo again, the labels are set again */
static void turn_to(uint16_t up, uint32_t bnow)
{
    s_up = up;
    s_uc = cosf((float)up * (2.0f * (float)M_PI / 65536.0f));
    s_us = sinf((float)up * (2.0f * (float)M_PI / 65536.0f));
    for (int k = 0; k < NPL; k++) {
        tplane_t *p = &s_pl[k];
        for (int h = 0; h < p->nh; h++) {
            float x, y;
            to_screen(p->mx[h], p->my[h], &x, &y);
            const uint32_t turns = (bnow - p->hit[h]) >> 16;
            p->hit[h] = bnow - ((uint16_t)((uint16_t)bnow - bearing16(x, y)) | turns << 16);
            hit_place(p, h);
        }
    }
    s_nd_old = 1;
    s_fine_take = FINE_NM;
    s_fine_due = 1;
    s_relabel = 1;
}

/* the planes past the rim, or the ships: a dart on it for each, its tip the way that one is, as on the small boards' radar. over the
 * lens, under it and left of it the glass has no room for their dots. the nearer the plane, the brighter; the beam lights
 * it as it goes by, and it dims to a light that stays. the picked plane's is there however far that is */
#define DART_L   12.0f                 // from its tip to its base
#define DART_W   5.5f                  // half its base
#define DART_FAR 1.6f                  // no dart for a plane past so many of the lens's radii
#define DART_BOX 8                     // half the box it lies in
typedef struct { float x, y, ox, oy; int amp, lit; uint32_t ink; int k; } dart_t;     // its middle, the way out, its light in both looks
static dart_t s_dart[NPL];
static int    s_ndart;

static uint32_t s_dig_col[3];          // the planes' colours by their height, a pixel's fields apart: red and blue low, green high

static void lost_say(side_status_t *st)
{
    if (s_lost) {
        snprintf(st->say, sizeof st->say, "NO WIFI");
        st->off = 1;
    }
}

static void darts_make(uint32_t bnow)
{
    s_ndart = 0;
    if (s_map) {                                       // MAP's left has no rim
        return;
    }
    for (int k = 0; k < NPL; k++) {
        const tplane_t *p = &s_pl[k];
        float x, y;
        to_screen(p->x, p->y, &x, &y);
        const float r = sqrtf(x * x + y * y);
        if (p->idx < 0 || p->mark || r < RAD - 4 || (r > DART_FAR * RAD && k != s_sel)) {
            continue;
        }
        const float far = (r / RAD - 1.0f) / (DART_FAR - 1.0f), near = far < 0 ? 1.0f : far > 1.0f ? 0 : 1.0f - far;
        const float e = 1.0f - (float)(uint16_t)((uint16_t)bnow - bearing16(x, y)) * (360.0f / 65536.0f) / 110.0f;
        const float flash = e > 0 ? e * e : 0;
        dart_t *d = &s_dart[s_ndart++];
        d->k = k;
        d->ox = x / r;
        d->oy = y / r;
        d->x = (float)s_cx - 0.5f + d->ox * (RAD - 3.0f - DART_L * 0.5f);
        d->y = (float)s_cy - 0.5f + d->oy * (RAD - 3.0f - DART_L * 0.5f);
        d->amp = k == s_sel ? 900 : (int)((150.0f + 170.0f * near) * (1.0f + 1.2f * flash));
        d->lit = k == s_sel ? 32 : (int)(10.0f + 12.0f * near + 10.0f * flash);
        d->ink = s_dig_col[p->hue];
    }
}

static inline __attribute__((always_inline)) float dart_in(const dart_t *d, float dx, float dy)   // how far inside its edge, pixels
{
    const float on = dx * d->ox + dy * d->oy, off = fabsf(dx * d->oy - dy * d->ox), back = on + DART_L * 0.5f;
    const float side = ((DART_L * 0.5f - on) * (DART_W / DART_L) - off) * 0.909f;      // 0.909: L by the side's length
    return back < side ? back : side;
}

// the planes outside the lens: a small grey dot each, put back to the still picture where it was in that frame
static void dot_written(uint16_t *fb, int cx, int cy)
{
    for (int y = cy - 1; y <= cy + 1; y++) {
        if (y >= 0 && y < PH && cx >= 1 && cx < PW - 1) {
            const int i = y * PW + cx - 1;
            disp_tube_written(fb + (s_turned ? PW * PH - i - 3 : i), 6);
        }
    }
}

static void planes_outside(int f)
{
    if (s_map) {                                       // all of MAP's left is the map: no outside
        return;
    }
    uint16_t *fb = s_buf[f];
    for (int k = 0; k < NPL; k++) {
        tplane_t *p = &s_pl[k];
        if (p->dot[f]) {
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    const int x = p->dot_x[f] + dx, y = p->dot_y[f] + dy;
                    if (x >= 0 && x < PW && y >= 0 && y < PH && (x < s_xa[y] || x > s_xb[y])) {
                        fb[on_frame(y * PW + x)] = s_out[y * PW + x];
                    }
                }
            }
            dot_written(fb, p->dot_x[f], p->dot_y[f]);
            p->dot[f] = 0;
        }
        if (p->idx < 0 || p->mark) {
            continue;
        }
        float dx, dy;
        to_screen(p->x, p->y, &dx, &dy);
        const int cx = (int)lroundf((float)s_cx + dx - 0.5f), cy = (int)lroundf((float)s_cy + dy - 0.5f);
        const int tx = s_tab_on ? TAB_X(s_side_out) : PW;
        if (dx * dx + dy * dy < (float)((RAD + 19) * (RAD + 19)) || cx < 1 || cx >= (s_side_out ? SIDE_X : PW) - 12 || cy < 1 || cy >= PH - 1 ||
            (cx > tx - 3 && cy > TAB_Y - 3 && cy < TAB_Y + TAB_H + 2)) {
            continue;
        }
        for (int yy = -1; yy <= 1; yy++) {
            for (int xx = -1; xx <= 1; xx++) {
                const int x = cx + xx, y = cy + yy;
                if (x >= s_xa[y] && x <= s_xb[y]) {
                    continue;
                }
                const int g = ((xx == 0 && yy == 0) ? 20 : (xx == 0 || yy == 0) ? 14 : 9) * s_dim >> 8;      // grey, 5 bit
                fb[on_frame(y * PW + x)] = (uint16_t)(g << 11 | (g * 2) << 5 | g);
            }
        }
        dot_written(fb, cx, cy);
        p->dot_x[f] = (int16_t)cx;
        p->dot_y[f] = (int16_t)cy;
        p->dot[f] = 1;
    }
}

/* --- the frame: drawn by both cores, a band of 16 rows each in turn --- */
static uint32_t          s_babs;       // this frame's beam: turns << 16 | its bearing
static int               s_back;       // the frame being drawn
static int               s_shown;
static SemaphoreHandle_t s_go, s_done;               // core 1's half: asked for, drawn
static uint32_t          s_core_us[2];

static uint32_t          s_step;       // the beam's way since the frame before, 1/65536 of a turn

typedef struct {
    const lut_t *L; uint32_t babs; uint16_t bl; int dens, cl, step, core, slope;
    int turn, x0, y0, c, s;            // the nodes' echo taken again: node (0, 0)'s cell and the way of one, 1/65536
    int far;                           // the lens reaches past the map standing in
} sh_t;

/* the light: every other pixel of every other row (a node) worked out, the pixels between the nodes their mean; the
 * rings, the rim and the planes' echoes then on each pixel. the light is soft, a speck of grain two pixels across
 * reads as one; the work is a quarter. a node row's nodes cover the rows next to it, the ones that take their mean */
/* a node row's light: the bearings first, each node's into nv; then the light, in place. its echo lit as long ago as
 * the beam passed it, the grain new at each pass, the beam's own light; the node's noise byte r and the pass n make
 * its twinkle and its grain, each pass another of them. in one loop with the bearings' anchors the values to hand
 * would not fit the registers: 90 instructions a node */
static void IRAM_ATTR node_row(const sh_t *K, int w, int ulo, int uhi, int16_t *restrict nv)
{
    if (K->turn) {                                     // two cores may do a row each: the same values
        uint8_t *to = s_nd + w * NB;
        const uint8_t *src = s_src;
        const int du = K->c, dv = K->s;
        int x = K->x0 - w * dv + ulo * du, y = K->y0 + w * du + ulo * dv;
        for (int u = ulo; u <= uhi && K->far; u++) {
            const int in = (unsigned)(x >> 16) < CELLS && (unsigned)(y >> 16) < CELLS;
            to[u] = in ? src[(y >> 16) * CELLS + (x >> 16)] : 0;
            x += du;
            y += dv;
        }
        for (int u = ulo; u <= uhi && !K->far; u++) {
            to[u] = src[(y >> 16) * CELLS + (x >> 16)];
            x += du;
            y += dv;
        }
    }
    const uint8_t *nd = s_nd + w * NB;
    uint32_t gh = (uint32_t)w * 0x7feb352du;
    gh = (gh ^ gh >> 15) * 0x846ca68bu;
    const uint8_t *gr = s_grain + (gh >> 21);          // of GRAIN_N
    const uint16_t *an = s_an + w * AN_N;
    const int near_rows = (unsigned)(w - s_nw0) < (unsigned)NEARN;
    const uint16_t *nr = s_near + (near_rows ? (w - s_nw0) * NEARN : 0) - s_nu0;
    for (int u = ulo; u <= uhi; u++) {
        if (near_rows && u >= s_nu0 && u < s_nu0 + NEARN) {
            nv[u] = (int16_t)nr[u];
        } else {
            const int k = u >> 3;
            const int a0 = an[k];
            const int st = (int)(int16_t)(uint16_t)(an[k + 1] - a0);   // over the 8 nodes
            nv[u] = (int16_t)(a0 + (((u & 7) * st) >> 3));
        }
    }
    {
        const uint16_t bl = K->bl;
        const uint32_t babs = K->babs;
        const int dens = K->dens, step = K->step, core = K->core, slope = K->slope;
        const uint8_t *tw = K->L->tw;
        const uint16_t *ga = K->L->ga, *fl = K->L->fl;
        const typeof(K->L->past[0]) *past = K->L->past;
        for (int u = ulo; u <= uhi; u++) {
            const uint32_t px = nd[u];
            const uint16_t d = (uint16_t)(bl - (uint16_t)nv[u]);
            const uint32_t n = (babs - d) >> 16;       // the pass of the beam that lit it last
            const uint32_t r = gr[u];
            const int e7 = (int)(px & 127);
            const typeof(past[0]) *t = &past[PAST(d)];
            int val = ((((e7 * tw[(r + n * 97u) & 255]) >> 7) * t->pe) >> 8) + fl[e7] + t->beam;
            if ((int)((r * 5u + n * 61u) & 255) < dens) {
                val += (ga[(r ^ (n * 29u)) & 255] * t->pers) >> 8;
            }
            if (px & 0x80) {
                val += t->coast;
            }
            if (d < step) {                            // swept since the last frame: the beam's trace, as the eye keeps it
                val += core - (int)(((uint32_t)d * (uint32_t)slope) >> 16);
            }
            nv[u] = (int16_t)val;
        }
    }
    nv[uhi + 1] = nv[uhi];                             // the pixel right of the last node takes it whole
}

#define CLAMP_L(l) ((l) > 1023 ? 1023 : (l) < 0 ? 0 : (l))
/* a pixel's light from the nodes: on a node's column the mean of the node rows above and below it (on a node row the
 * node itself), between two columns the mean of four. u2: the pixel's column from node (0, 0)'s */
static inline __attribute__((always_inline)) int light_at(const int16_t *n0, const int16_t *n1, int u2)
{
    const int i = u2 >> 1;
    return (u2 & 1) ? (n0[i] + n1[i] + n0[i + 1] + n1[i + 1]) >> 2 : (n0[i] + n1[i]) >> 1;
}

static void __attribute__((noinline)) IRAM_ATTR draw_half(int core, const sh_t *K)
{
    uint16_t *fb = s_buf[s_back];
    const int lk = s_look.rings * 2;
    int16_t *ex = s_rows->extra[core] - s_sx0, *lx = s_rows->lit_x[core];      // ex by the glass's columns, from the strips' first
    const int marks = s_look.marks, rings = s_show_rings;
    struct { float bs, bc, ibc, amp; } ray[12];          // the bearing lines with light left: one age all along a line
    int nray = 0;
    for (int k = 0; k < 12 && marks && s_show_lines; k++) {
        const uint16_t at = (uint16_t)(k * 65536 / 12 - s_up);
        const float a = (float)at * (2.0f * (float)M_PI / 65536.0f);
        const int amp = (K->L->past[PAST((uint16_t)(K->bl - at))].pers * lk * (k % 3 ? 19 : 27)) >> 10;
        if (amp >= 5) {
            const float bc = cosf(a);
            ray[nray].bs = sinf(a);
            ray[nray].bc = bc;
            ray[nray].ibc = fabsf(bc) < 0.004f ? 0.0f : 1.0f / bc;     // 0: it lies along the rows
            ray[nray++].amp = (float)amp;
        }
    }
    for (;;) {
        const int t = __atomic_fetch_add(&s_take, 1, __ATOMIC_RELAXED);
        if (t >= s_nband) {
            break;
        }
        const int y0 = s_order[t] * BAND;
        int any = 0;
        for (int j = 0; j <= BAND / 2; j++) {
            int y = y0 + 2 * j;
            y = y > PH - 2 ? PH - 2 : y;
            const int w = (y - s_by0) >> 1;
            if (w < 0 || w >= NB) {
                continue;
            }
            int lo = PW, hi = -1;
            for (int r = y - 1; r <= y + 1; r++) {
                if (r < 0 || r >= PH || s_xa[r] > s_xb[r]) {
                    continue;
                }
                const int a = s_xa[r] & ~1, b = (s_xb[r] + 1) & ~1;
                lo = a < lo ? a : lo;
                hi = b > hi ? b : hi;
            }
            if (lo <= hi) {
                int ulo = (lo - s_bx0) >> 1, uhi = (hi - s_bx0) >> 1;
                ulo = ulo < 0 ? 0 : ulo;
                uhi = uhi > NB - 2 ? NB - 2 : uhi;
                node_row(K, w, ulo, uhi, s_rows->node[core][j]);
                any = 1;
            }
        }
        if (!any) {
            continue;
        }
        const int y1 = y0 + BAND < PH ? y0 + BAND : PH;
        uint8_t near_b[MAX_BLIPS];
        int nnear = 0;
        for (int b = 0; b < s_nblip; b++) {
            if (s_blip[b].y + s_blip[b].bh >= y0 && s_blip[b].y - s_blip[b].bh < y1) {
                near_b[nnear++] = (uint8_t)b;
            }
        }
        for (int y = y0; y < y1; y++) {
            if (!(y & 3) && y > y0) {
                strip_send(core, fb, y - 4);
            }
            const int xa = s_xa[y], xb = s_xb[y];
            if (xa > xb) {
                continue;
            }
            const int j = (y - y0) >> 1;
            const int16_t *n0 = s_rows->node[core][j];
            const int16_t *n1 = (y & 1) ? s_rows->node[core][j + 1] : n0;
            uint16_t *o = s_strip[core]->px[s_strip[core]->half] + (y & 3) * STR_W - s_sx0;     // by the glass's columns
            const int py = (y & 3) << 2;
            const uint16_t *cp[4];
            for (int p = 0; p < 4; p++) {
                cp[p] = K->L->col[py | p];
            }
            /* the light and its colour in one pass: four pixels at a time from a node column on, each of the four
             * places in the dither's row its own table */
            int x = xa;
            for (; x <= xb && (x & 3); x++) {
                o[x] = cp[x & 3][CLAMP_L(light_at(n0, n1, x - s_bx0))];
            }
            const uint16_t *c0 = cp[0], *c1 = cp[1], *c2 = cp[2], *c3 = cp[3];
            for (; x + 3 <= xb; x += 4) {
                const int i = (x - s_bx0) >> 1;          // x a multiple of 4 and node (0, 0)'s even: a node's column
                const int a0 = n0[i] + n1[i], a1 = n0[i + 1] + n1[i + 1], a2 = n0[i + 2] + n1[i + 2];
                const int l0 = a0 >> 1, l1 = (a0 + a1) >> 2, l2 = a1 >> 1, l3 = (a1 + a2) >> 2;
                o[x] = c0[CLAMP_L(l0)];
                o[x + 1] = c1[CLAMP_L(l1)];
                o[x + 2] = c2[CLAMP_L(l2)];
                o[x + 3] = c3[CLAMP_L(l3)];
            }
            for (; x <= xb; x++) {
                o[x] = cp[x & 3][CLAMP_L(light_at(n0, n1, x - s_bx0))];
            }
            /* the rings, the rim and the planes' echoes added where they are, and those pixels coloured again. each
             * pixel listed once: when its extra light goes from none to some */
            int nl = 0;
            for (int k = s_lit0[y]; k < s_lit0[y + 1]; k++) {
                const uint32_t w = s_lit[k];
                const int px = LIT_X(w);
                int add = (LIT_V(w) * lk) >> 5;
                if (!rings && !(w & LIT_RIM)) {
                    continue;
                }
                if (marks && !(w & LIT_RIM)) {         // as long ago as the beam passed it
                    add = (LIT_V(w) * lk * K->L->past[PAST((uint16_t)(K->bl - (uint16_t)(w >> 16)))].pers) >> 10;
                }
                if (add > 0) {
                    if (!ex[px]) {
                        lx[nl++] = (int16_t)px;
                    }
                    ex[px] = (int16_t)(ex[px] + add);
                }
            }
            const float ry = (float)(y - s_cy) + 0.5f;
            for (int k = 0; k < nray; k++) {
                const float bs = ray[k].bs, bc = ray[k].bc, al = -ry * ray[k].ibc;    // how far along it crosses the row
                float l0, l1;
                if (ray[k].ibc != 0.0f) {
                    if (al < 8.0f || al > RAD + 2.0f) {
                        continue;
                    }
                    const float wide = fabsf(ray[k].ibc) + 0.5f;
                    l0 = (float)s_cx + al * bs - wide - 0.5f;
                    l1 = (float)s_cx + al * bs + wide;
                } else {
                    if (fabsf(ry) >= 1.0f) {
                        continue;
                    }
                    l0 = bs > 0 ? (float)s_cx : (float)xa;
                    l1 = bs > 0 ? (float)xb : (float)s_cx;
                }
                const int a = l0 < (float)xa ? xa : (int)l0, b = l1 > (float)xb ? xb : (int)l1;
                const float rx = (float)(a - s_cx) + 0.5f;
                float off = rx * bc + ry * bs, on = rx * bs - ry * bc;
                for (int px = a; px <= b; px++, off += bc, on += bs) {
                    const float c = 1.0f - fabsf(off);
                    if (c <= 0.0f || on < 10.0f) {
                        continue;
                    }
                    const int add = (int)(ray[k].amp * c * (on < 30.0f ? (on - 10.0f) * 0.05f : 1.0f));    // not a blot in the middle
                    if (add > 0) {
                        if (!ex[px]) {
                            lx[nl++] = (int16_t)px;
                        }
                        ex[px] = (int16_t)(ex[px] + add);
                    }
                }
            }
            for (int q = 0; q < nnear; q++) {
                const blip_t *b = &s_blip[near_b[q]];
                const int dy = y - b->y, tx = b->tx, ty = b->ty, bw = b->bw;
                if (dy < -b->bh || dy > b->bh) {
                    continue;
                }
                int across = -bw * ty - dy * tx - ty, along = -bw * tx + dy * ty - tx;   // 1/128 pixel
                const int hl = b->hl;
                for (int dx = -bw; dx <= bw; dx++) {
                    across += ty;
                    along += tx;
                    const int off = abs(across) >> 4;   // from the arc's line, 1/8 pixel
                    if (off >= ARC_N) {
                        continue;
                    }
                    int end = ((abs(along) - hl) >> 4) + 16;
                    if (end >= ARC_N) {
                        continue;
                    }
                    end = end < 0 ? 0 : end;
                    const int px = b->x + dx, add = (int)(((uint32_t)b->amp * s_arc_r[off] * s_arc_t[end]) >> 16);
                    if (px >= xa && px <= xb && add > 0) {
                        if (!ex[px]) {
                            lx[nl++] = (int16_t)px;
                        }
                        ex[px] = (int16_t)(ex[px] + add);
                    }
                }
            }
            for (int q = 0; q < s_ndart; q++) {        // the darts on the rim
                const dart_t *d = &s_dart[q];
                const float dy = (float)y - d->y;
                if (fabsf(dy) > (float)DART_BOX) {
                    continue;
                }
                const int a = (int)d->x - DART_BOX, b = (int)d->x + DART_BOX + 1;
                for (int px = a < xa ? xa : a; px <= b && px <= xb; px++) {
                    const float c = dart_in(d, (float)px - d->x, dy) + 0.5f;
                    const int add = c <= 0 ? 0 : (int)((c > 1.0f ? 1.0f : c) * (float)d->amp);
                    if (add > 0) {
                        if (!ex[px]) {
                            lx[nl++] = (int16_t)px;
                        }
                        ex[px] = (int16_t)(ex[px] + add);
                    }
                }
            }
            for (int k = 0; k < nl; k++) {
                const int px = lx[k];
                o[px] = cp[px & 3][CLAMP_L(light_at(n0, n1, px - s_bx0) + ex[px])];
                ex[px] = 0;
            }
            for (int k = s_tx0[y]; k < s_tx0[y + 1]; k++) {        // the labels over all of it
                const uint32_t w = s_tx[k];
                const int px = (int)(w & 0xFFF), l = n0[(px - s_bx0) >> 1];   // the node's own light: it is put out mostly
                const int v = (((l < 0 ? 0 : l) * (int)(w >> 24)) >> 6) + (int)((w >> 12) & 0xFFF);
                o[px] = cp[px & 3][v > 1023 ? 1023 : v];
            }
            for (int i = 0; i < s_ndlab; i++) {
                const int r = y - s_dlab[i].y;
                if (r < 0 || r >= LBH) {
                    continue;
                }
                const tplane_t *p = s_dlab[i].p;
                const uint32_t *w = p->lpx + p->lrow[r], *end = p->lpx + p->lrow[r + 1];
                const int seen = s_dlab[i].a;
                for (; w < end; w++) {
                    const int px = s_dlab[i].x + (int)(*w & 0xFFF);
                    if (px < xa || px > xb) {
                        continue;
                    }
                    const int l = n0[(px - s_bx0) >> 1], stay = 1024 - (64 - (int)(*w >> 24)) * seen;
                    const int v = (((l < 0 ? 0 : l > 1023 ? 1023 : l) * stay) >> 10) + (((int)((*w >> 12) & 0xFFF) * seen) >> 4);
                    o[px] = cp[px & 3][v > 1023 ? 1023 : v];
                }
            }
        }
        strip_send(core, fb, y1 - 4);
    }
}

/* --- the digital look --- */

/* a node row's light of the beam alone: the bearings, then the trail and what was swept since the last picture */
#define TRAIL16  17400                 // the trail's end, 95 degrees, 1/65536 of a turn
static void IRAM_ATTR beam_row(const sh_t *K, int w, int ulo, int uhi, int16_t *restrict nv)
{
    const uint16_t *an = s_an + w * AN_N;
    const int n0 = s_nu0, own = (unsigned)(w - s_nw0) < (unsigned)NEARN;
    const uint16_t *nr = s_near + (own ? (w - s_nw0) * NEARN : 0) - n0;
    const uint16_t bl = K->bl;
    const int step = K->step, core = K->core, slope = K->slope;
    const typeof(K->L->past[0]) *past = K->L->past;
    for (int u = ulo; u <= uhi;) {
        const int k = u >> 3, q0 = u & 7, a0 = an[k], st = (int)(int16_t)(uint16_t)(an[k + 1] - a0);
        const int end = k * 8 + 7 < uhi ? k * 8 + 7 : uhi, mine = own && k * 8 + 7 >= n0 && k * 8 < n0 + NEARN;
        if (!mine && (uint16_t)(bl - a0) > TRAIL16 && (uint16_t)(bl - an[k + 1]) > TRAIL16) {
            for (; u <= end; u++) {                    // the trail is not here
                nv[u] = 0;
            }
            continue;
        }
        for (int q = q0; u <= end; u++, q++) {
            const int a = mine && u >= n0 && u < n0 + NEARN ? nr[u] : a0 + ((q * st) >> 3);
            const uint16_t d = (uint16_t)(bl - (uint16_t)a);
            int val = past[PAST(d)].beam;
            if (d < step) {
                val += core - (int)(((uint32_t)d * (uint32_t)slope) >> 16);
            }
            nv[u] = (int16_t)val;
        }
    }
    nv[uhi + 1] = nv[uhi];
}

// a pixel's light: the glass, the ground, more of it where the beam has just been, and the beam's own
#define DIG_L(t, b) (((b) << 2) + (t) + (((b) * (t) * 5) >> 8))

static void __attribute__((noinline)) IRAM_ATTR draw_digital(int core, const sh_t *K)
{
    uint16_t *fb = s_buf[s_back];
    const int lk = s_look.rings * 2;
    const int rings = s_show_rings, lines = s_show_lines;
    const float ba = (float)K->bl * (2.0f * (float)M_PI / 65536.0f), bs = sinf(ba), bc = cosf(ba);
    for (;;) {
        const int t = __atomic_fetch_add(&s_take, 1, __ATOMIC_RELAXED);
        if (t >= s_nband) {
            break;
        }
        const int y0 = s_order[t] * BAND, y1 = y0 + BAND < PH ? y0 + BAND : PH;
        for (int j = 0; j <= BAND / 2; j++) {
            int y = y0 + 2 * j;
            y = y > PH - 2 ? PH - 2 : y;
            const int w = (y - s_by0) >> 1;
            if (w < 0 || w >= NB) {
                continue;
            }
            int lo = PW, hi = -1;
            for (int r = y - 1; r <= y + 1; r++) {
                if (r >= 0 && r < PH && s_xa[r] <= s_xb[r]) {
                    lo = (s_xa[r] & ~1) < lo ? s_xa[r] & ~1 : lo;
                    hi = ((s_xb[r] + 1) & ~1) > hi ? (s_xb[r] + 1) & ~1 : hi;
                }
            }
            if (lo <= hi) {
                int ulo = (lo - s_bx0) >> 1, uhi = (hi - s_bx0) >> 1;
                beam_row(K, w, ulo < 0 ? 0 : ulo, uhi > NB - 2 ? NB - 2 : uhi, s_rows->node[core][j]);
            }
        }
        struct { float x, y, dx, dy, idy, from, to; uint32_t ink; } line[NPL];   // the lines ahead that cross the band
        int nline = 0;
        for (int k = 0; k < NPL && lines; k++) {
            const tplane_t *p = &s_pl[k];
            const float dx = sinf(p->course), dy = -cosf(p->course), from = p->sz + 4.0f, to = ahead_px(p);
            const float ya = (float)p->ay + dy * from, yb = (float)p->ay + dy * to;
            if (p->in && to > from && (ya < yb ? ya : yb) < (float)y1 + 2.0f && (ya > yb ? ya : yb) > (float)y0 - 2.0f) {
                line[nline].x = (float)p->ax;
                line[nline].y = (float)p->ay;
                line[nline].dx = dx;
                line[nline].dy = dy;
                line[nline].idy = fabsf(dy) < 0.02f ? 0.0f : 1.0f / dy;            // 0: it lies along the rows
                line[nline].from = from;
                line[nline].to = to;
                line[nline++].ink = s_dig_col[p->hue];
            }
        }
        uint8_t near_p[NPL];
        int nnear = 0;
        for (int k = 0; k < NPL; k++) {
            if (s_pl[k].in && s_pl[k].spr_made && s_pl[k].ay + SPR_R >= y0 && s_pl[k].ay - SPR_R < y1) {
                near_p[nnear++] = (uint8_t)k;
            }
        }
        for (int y = y0; y < y1; y++) {
            if (!(y & 3) && y > y0) {
                strip_send(core, fb, y - 4);
            }
            const int xa = s_xa[y], xb = s_xb[y];
            if (xa > xb) {
                continue;
            }
            uint8_t *g = s_lens + (y - s_by0) * LW - s_bx0;
            if (K->turn) {                             // the ground under the row as it is turned now
                const int rx = xa - s_cx, ry = y - s_cy, c = K->c, sn = K->s;
                int mx = (DW / 2 << 16) + rx * c - ry * sn + ((c - sn) >> 1), my = (DW / 2 << 16) + rx * sn + ry * c + ((sn + c) >> 1);
                const uint8_t *m = s_dm;
                const uint16_t *tx = s_dmx;
                const uint32_t *ty = s_dmy;
                for (int x = xa; x <= xb && K->far; x++, mx += c, my += sn) {
                    g[x] = (unsigned)(mx >> 16) < DW && (unsigned)(my >> 16) < DW ? m[tx[mx >> 16] + ty[my >> 16]] : 9;
                }
                for (int x = xa; x <= xb && !K->far; x++, mx += c, my += sn) {
                    g[x] = m[tx[mx >> 16] + ty[my >> 16]];
                }
            }
            const int j = (y - y0) >> 1;
            const int16_t *n0 = s_rows->node[core][j], *n1 = (y & 1) ? s_rows->node[core][j + 1] : n0;
            uint16_t *o = s_strip[core]->px[s_strip[core]->half] + (y & 3) * STR_W - s_sx0;     // by the glass's columns
            const uint16_t *cp[4];
            for (int p = 0; p < 4; p++) {
                cp[p] = K->L->col[(y & 3) << 2 | p];
            }
            int x = xa;
            for (; x <= xb && (x & 3); x++) {
                const int tr = light_at(n0, n1, x - s_bx0);
                o[x] = cp[x & 3][CLAMP_L(DIG_L(tr, g[x]))];
            }
            const uint16_t *c0 = cp[0], *c1 = cp[1], *c2 = cp[2], *c3 = cp[3];
            for (; x + 3 <= xb; x += 4) {
                const int i = (x - s_bx0) >> 1;
                const int a0 = n0[i] + n1[i], a1 = n0[i + 1] + n1[i + 1], a2 = n0[i + 2] + n1[i + 2];
                if (!(a0 | a1 | a2)) {                 // no beam here: the ground as it is
                    o[x] = c0[g[x] * 4];
                    o[x + 1] = c1[g[x + 1] * 4];
                    o[x + 2] = c2[g[x + 2] * 4];
                    o[x + 3] = c3[g[x + 3] * 4];
                    continue;
                }
                const int t0 = a0 >> 1, t1 = (a0 + a1) >> 2, t2 = a1 >> 1, t3 = (a1 + a2) >> 2;
                const int l0 = DIG_L(t0, g[x]), l1 = DIG_L(t1, g[x + 1]), l2 = DIG_L(t2, g[x + 2]), l3 = DIG_L(t3, g[x + 3]);
                o[x] = c0[l0 > 1023 ? 1023 : l0];
                o[x + 1] = c1[l1 > 1023 ? 1023 : l1];
                o[x + 2] = c2[l2 > 1023 ? 1023 : l2];
                o[x + 3] = c3[l3 > 1023 ? 1023 : l3];
            }
            for (; x <= xb; x++) {
                const int tr = light_at(n0, n1, x - s_bx0);
                o[x] = cp[x & 3][CLAMP_L(DIG_L(tr, g[x]))];
            }
            for (int k = s_lit0[y]; k < s_lit0[y + 1]; k++) {      // the rings and the rim
                if (!rings && !(s_lit[k] & LIT_RIM)) {
                    continue;
                }
                const int px = LIT_X(s_lit[k]), l = DIG_L(light_at(n0, n1, px - s_bx0), g[px]) + ((LIT_V(s_lit[k]) * lk) >> 5);
                o[px] = cp[px & 3][CLAMP_L(l)];
            }
            {                                          // the beam's edge: a line from the middle, two pixels wide
                const int flat = fabsf(bc) < 0.004f;   // it lies along the row, or misses it
                const float dy = (float)(y - s_cy) + 0.5f, wide = !flat ? 1.6f / fabsf(bc) : fabsf(dy) < 3.0f ? 999.0f : -9.0f;
                const float at = !flat ? -dy * bs / bc : 0.0f;
                float l0 = (float)s_cx + at - wide - 0.5f, l1 = (float)s_cx + at + wide + 0.5f;
                l0 = l0 < (float)xa ? (float)xa : l0;
                l1 = l1 > (float)xb ? (float)xb : l1;
                for (int px = (int)l0; px <= (int)l1; px++) {
                    const float dx = (float)(px - s_cx) + 0.5f, off = 1.6f - fabsf(dx * bc + dy * bs), al = dx * bs - dy * bc;
                    if (off > 0.0f && al > 1.0f) {
                        const int l = DIG_L(light_at(n0, n1, px - s_bx0), g[px]) + (int)(620.0f * (off > 1.0f ? 1.0f : off));
                        o[px] = cp[px & 3][CLAMP_L(l)];
                    }
                }
            }
            for (int k = 0; k < nline; k++) {          // where each plane is going: a thin line in its colour, a dark rim
                const float ry = (float)y - line[k].y, bs = line[k].dx, dy = line[k].dy;
                float l0, l1;
                if (line[k].idy != 0.0f) {
                    const float al = ry * line[k].idy, wide = 2.4f * fabsf(line[k].idy);
                    if (al < line[k].from - wide || al > line[k].to + wide) {
                        continue;
                    }
                    l0 = line[k].x + al * bs - wide;
                    l1 = line[k].x + al * bs + wide + 1.0f;
                } else {
                    l0 = line[k].x + (bs > 0 ? line[k].from : -line[k].to);
                    l1 = line[k].x + (bs > 0 ? line[k].to : -line[k].from) + 1.0f;
                }
                const int a = l0 < (float)xa ? xa : (int)l0, b = l1 > (float)xb ? xb : (int)l1;
                const float rx = (float)a - line[k].x;
                float off = rx * dy - ry * bs, on = rx * bs + ry * dy;
                const uint32_t M = 0x07E0F81F, ink = line[k].ink;
                for (int px = a; px <= b; px++, off += dy, on += bs) {
                    const float f = fabsf(off);
                    if (f >= 2.3f || on < line[k].from || on > line[k].to) {
                        continue;
                    }
                    const uint32_t c = f < 1.1f ? (uint32_t)((1.1f - f) * 29.0f) : 0, d = f < 1.3f ? 20 : (uint32_t)((2.3f - f) * 20.0f);
                    uint32_t u = o[px];
                    u = (u | u << 16) & M;
                    u = ((u * (32 - d)) >> 5) & M;
                    u = ((u * (32 - c) + ink * c) >> 5) & M;
                    o[px] = (uint16_t)(u | u >> 16);
                }
            }
            for (int q = 0; q < s_ndart; q++) {        // the darts on the rim, a dark edge round each
                const dart_t *d = &s_dart[q];
                const float dy = (float)y - d->y;
                if (fabsf(dy) > (float)DART_BOX) {
                    continue;
                }
                const uint32_t M = 0x07E0F81F;
                const int a = (int)d->x - DART_BOX, b = (int)d->x + DART_BOX + 1;
                for (int px = a < xa ? xa : a; px <= b && px <= xb; px++) {
                    const float in = dart_in(d, (float)px - d->x, dy), c = in + 0.5f, e = in + 1.8f;
                    if (e <= 0) {
                        continue;
                    }
                    const uint32_t dark = (uint32_t)((e > 1.0f ? 1.0f : e) * 20.0f);
                    const uint32_t lit = c <= 0 ? 0 : (uint32_t)((c > 1.0f ? 1.0f : c) * (float)d->lit);
                    uint32_t u = o[px];
                    u = (u | u << 16) & M;
                    u = ((u * (32 - dark)) >> 5) & M;
                    u = ((u * (32 - lit) + d->ink * lit) >> 5) & M;
                    o[px] = (uint16_t)(u | u >> 16);
                }
            }
            for (int k = s_tx0[y]; k < s_tx0[y + 1]; k++) {        // the labels, the leaders, the trails
                const uint32_t w = s_tx[k];
                const int px = (int)(w & 0xFFF), l = DIG_L(light_at(n0, n1, px - s_bx0), g[px]);
                const int v = (((l > 1023 ? 1023 : l) * (int)(w >> 24)) >> 6) + (int)((w >> 12) & 0xFFF);
                o[px] = cp[px & 3][v > 1023 ? 1023 : v];
            }
            for (int i = 0; i < s_ndlab; i++) {
                const int r = y - s_dlab[i].y;
                if (r < 0 || r >= LBH) {
                    continue;
                }
                const tplane_t *p = s_dlab[i].p;
                const uint32_t *w = p->lpx + p->lrow[r], *end = p->lpx + p->lrow[r + 1];
                const int seen = s_dlab[i].a;
                for (; w < end; w++) {
                    const int px = s_dlab[i].x + (int)(*w & 0xFFF);
                    if (px < xa || px > xb) {
                        continue;
                    }
                    const int l = DIG_L(light_at(n0, n1, px - s_bx0), g[px]), stay = 1024 - (64 - (int)(*w >> 24)) * seen;
                    const int v = (((l > 1023 ? 1023 : l) * stay) >> 10) + (((int)((*w >> 12) & 0xFFF) * seen) >> 4);
                    o[px] = cp[px & 3][v > 1023 ? 1023 : v];
                }
            }
            for (int q = 0; q < nnear; q++) {          // the planes over all of it
                const tplane_t *p = &s_pl[near_p[q]];
                const int r = y - p->ay + SPR_R;
                if (r < 0 || r >= SPR_W) {
                    continue;
                }
                const uint16_t *sp = p->spr + r * SPR_W - (p->ax - SPR_R);
                const uint32_t M = 0x07E0F81F, ink = s_dig_col[p->hue];
                const int a = p->ax - SPR_R < xa ? xa : p->ax - SPR_R, b = p->ax + SPR_R > xb ? xb : p->ax + SPR_R;
                const uint32_t halo = p->halo;
                for (int px = a; px <= b; px++) {
                    const uint32_t w = sp[px];
                    if (!w) {
                        continue;
                    }
                    uint32_t u = o[px];
                    u = (u | u << 16) & M;
                    const uint32_t h = ((w >> 10) * halo) >> 5, d = (w >> 5) & 31, k = (w & 31) + ((w >> 4) & 1);
                    u = ((u * (32 - h) + ink * h) >> 5) & M;
                    u = ((u * (32 - d)) >> 5) & M;
                    u = ((u * (32 - k) + ink * k) >> 5) & M;
                    o[px] = (uint16_t)(u | u >> 16);
                }
            }
        }
        strip_send(core, fb, y1 - 4);
    }
}

/* --- MAP: the map over all of the left, steady, no beam; on it what the digital look has on its ground. the ground is s_mg,
 * as the glass stands: taken again from MAP's own when that is new or the glass has turned, and while a new one is being made
 * or the range is another, the one it had turned and scaled to how the glass stands now (s_mg_mode) --- */
_Static_assert(sizeof(((rows_t *)0)->extra[0]) >= PW && 2 * PW <= STR_PX, "a row of MAP's ground fits a core's row, two in a strip's half");
static void __attribute__((noinline)) IRAM_ATTR draw_map(int core, const sh_t *K)
{
    uint16_t *fb = s_buf[s_back];
    const int lk = s_look.rings * 2;
    const int rings = s_show_rings, lines = s_show_lines, mode = s_mg_mode, kc = K->c, ks = K->s;
    const int mw = s_mw, sw = s_sw, sh = s_sh, fade = s_side_out, tab = s_tab_on, tx = TAB_X(s_side_out), classic = s_made.map == 2;
    uint8_t *const tmp = (uint8_t *)(void *)s_rows->extra[core];
    const int crm = s_made.z != 0;                     // a map: its name on it (credit_row)
    for (;;) {
        const int t = __atomic_fetch_add(&s_take, 1, __ATOMIC_RELAXED);
        if (t >= s_nband) {
            break;
        }
        const int y0 = s_order[t] * BAND, y1 = y0 + BAND < PH ? y0 + BAND : PH;
        struct { float x, y, dx, dy, idy, from, to; uint32_t ink; } line[NPL];   // the lines ahead that cross the band
        int nline = 0;
        for (int k = 0; k < NPL && lines; k++) {
            const tplane_t *p = &s_pl[k];
            const float dx = sinf(p->course), dy = -cosf(p->course), from = p->sz + 4.0f, to = ahead_px(p);
            const float ya = (float)p->ay + dy * from, yb = (float)p->ay + dy * to;
            if (p->in && to > from && (ya < yb ? ya : yb) < (float)y1 + 2.0f && (ya > yb ? ya : yb) > (float)y0 - 2.0f) {
                line[nline].x = (float)p->ax;
                line[nline].y = (float)p->ay;
                line[nline].dx = dx;
                line[nline].dy = dy;
                line[nline].idy = fabsf(dy) < 0.02f ? 0.0f : 1.0f / dy;            // 0: it lies along the rows
                line[nline].from = from;
                line[nline].to = to;
                line[nline++].ink = s_dig_col[p->hue];
            }
        }
        uint8_t near_p[NPL];
        int nnear = 0;
        for (int k = 0; k < NPL; k++) {
            if (s_pl[k].in && s_pl[k].spr_made && s_pl[k].ay + SPR_R >= y0 && s_pl[k].ay - SPR_R < y1) {
                near_p[nnear++] = (uint8_t)k;
            }
        }
        for (int y = y0; y < y1; y++) {
            if (!(y & (sh - 1)) && y > y0) {
                strip_send(core, fb, y - sh);
            }
            uint8_t *g = s_mg + y * MG_ROW;
            const int gx = -s_cx, gy = y - s_cy;
            if (mode == 1) {                           // the ground under the row as the glass stands, into s_mg
                int mx = (DMW / 2 << 16) + gx * kc - gy * ks + ((kc - ks) >> 1), my = (DMH / 2 << 16) + gx * ks + gy * kc + ((ks + kc) >> 1);
                for (int x = 0; x < mw; x++, mx += kc, my += ks) {
                    g[x] = (unsigned)(mx >> 16) < DMW && (unsigned)(my >> 16) < DMH ? s_dm[DMM_AT(mx >> 16, my >> 16)] : 9;
                }
            } else if (mode == 2) {                    // as it stood, turned and scaled to how the glass stands now: home where it had it
                const unsigned ow = (unsigned)s_mg_w;
                int mx = (s_mg_cx << 16) + gx * kc - gy * ks + ((kc - ks) >> 1), my = (s_cy << 16) + gx * ks + gy * kc + ((ks + kc) >> 1);
                for (int x = 0; x < mw; x++, mx += kc, my += ks) {
                    tmp[x] = (unsigned)(mx >> 16) < ow && (unsigned)(my >> 16) < PH ? s_mg[(my >> 16) * MG_ROW + (mx >> 16)] : 9;
                }
                g = tmp;
            }
            if (crm && (unsigned)(y - CR_Y0) < CR_H) {        // the name's rows: on a copy, s_mg is what mode 2 turns
                if (g != tmp) {
                    memcpy(tmp, g, (size_t)mw);
                }
                credit_row(tmp, y, classic);
                g = tmp;
            }
            uint16_t *o = s_strip[core]->px[s_strip[core]->half] + (y & (sh - 1)) * sw;
            const uint16_t *cp[4];
            for (int p = 0; p < 4; p++) {
                cp[p] = K->L->col[(y & 3) << 2 | p];
            }
            const uint16_t *c0 = cp[0], *c1 = cp[1], *c2 = cp[2], *c3 = cp[3];
            int x = 0;
            for (; x < mw && classic; x++) {           // CLASSIC: each kind its colour, sharp to the side's edge
                o[x] = s_paper[g[x] & 31];
            }
            for (; x < mw - (fade ? 32 : 0); x += 4) {
                o[x] = c0[g[x] * 4];
                o[x + 1] = c1[g[x + 1] * 4];
                o[x + 2] = c2[g[x + 2] * 4];
                o[x + 3] = c3[g[x + 3] * 4];
            }
            for (; x < mw; x++) {                      // beside the side it goes out before its words begin, as the radar's outside does
                o[x] = cp[x & 3][((g[x] << 2) * (mw - x) + SIDE_GROUND * (x + 32 - mw)) >> 5];
            }
            for (int k = s_lit0[y]; k < s_lit0[y + 1] && rings; k++) {      // the rings
                const int px = LIT_X(s_lit[k]), v = (LIT_V(s_lit[k]) * lk) >> 5, l = (g[px] << 2) + v;
                o[px] = classic ? paper_mix(o[px], s_paper_ring, v > 255 ? 32 : (uint32_t)v >> 3) : cp[px & 3][CLAMP_L(l)];      // CLASSIC's darker
            }
            for (int k = 0; k < nline; k++) {          // where each plane is going: a thin line in its colour, a dark rim
                const float ry = (float)y - line[k].y, bs = line[k].dx, dy = line[k].dy;
                float l0, l1;
                if (line[k].idy != 0.0f) {
                    const float al = ry * line[k].idy, wide = 2.4f * fabsf(line[k].idy);
                    if (al < line[k].from - wide || al > line[k].to + wide) {
                        continue;
                    }
                    l0 = line[k].x + al * bs - wide;
                    l1 = line[k].x + al * bs + wide + 1.0f;
                } else {
                    l0 = line[k].x + (bs > 0 ? line[k].from : -line[k].to);
                    l1 = line[k].x + (bs > 0 ? line[k].to : -line[k].from) + 1.0f;
                }
                const int a = l0 < 0.0f ? 0 : (int)l0, b = l1 > (float)(mw - 1) ? mw - 1 : (int)l1;
                const float rx = (float)a - line[k].x;
                float off = rx * dy - ry * bs, on = rx * bs + ry * dy;
                const uint32_t M = 0x07E0F81F, ink = line[k].ink;
                for (int px = a; px <= b; px++, off += dy, on += bs) {
                    const float f = fabsf(off);
                    if (f >= 2.3f || on < line[k].from || on > line[k].to) {
                        continue;
                    }
                    const uint32_t c = f < 1.1f ? (uint32_t)((1.1f - f) * 29.0f) : 0, d = f < 1.3f ? 20 : (uint32_t)((2.3f - f) * 20.0f);
                    uint32_t u = o[px];
                    u = (u | u << 16) & M;
                    u = ((u * (32 - d)) >> 5) & M;
                    u = ((u * (32 - c) + ink * c) >> 5) & M;
                    o[px] = (uint16_t)(u | u >> 16);
                }
            }
            for (int k = s_tx0[y]; k < s_tx0[y + 1]; k++) {        // the labels, the leaders, the trails
                const uint32_t w = s_tx[k];
                const int px = (int)(w & 0xFFF);
                if (px >= mw) {                        // laid out before the side came out: past MAP's width now
                    continue;
                }
                const int l = g[px] << 2, t = (int)((w >> 12) & 0xFFF);
                const int v = ((l * (int)(w >> 24)) >> 6) + t;
                if (classic) {                         // where the dark ones put the ground out, a light halo; their light, ink
                    o[px] = paper_mix(paper_mix(o[px], s_paper_halo, (64 - (w >> 24)) >> 1), s_paper_ink, t > 511 ? 32 : (uint32_t)t >> 4);
                } else {
                    o[px] = cp[px & 3][v > 1023 ? 1023 : v];
                }
            }
            for (int i = 0; i < s_ndlab; i++) {
                const int r = y - s_dlab[i].y;
                if (r < 0 || r >= LBH) {
                    continue;
                }
                const tplane_t *p = s_dlab[i].p;
                const uint32_t *w = p->lpx + p->lrow[r], *end = p->lpx + p->lrow[r + 1];
                const int seen = s_dlab[i].a;
                for (; w < end; w++) {
                    const int px = s_dlab[i].x + (int)(*w & 0xFFF);
                    if (px < 0 || px >= mw) {
                        continue;
                    }
                    const int l = g[px] << 2, t = (int)((*w >> 12) & 0xFFF), stay = 1024 - (64 - (int)(*w >> 24)) * seen;
                    const int v = ((l * stay) >> 10) + ((t * seen) >> 4);
                    if (classic) {                     // as the lines' above: dark in a light halo, as much as it is seen
                        o[px] = paper_mix(paper_mix(o[px], s_paper_halo, (uint32_t)(1024 - stay) >> 5), s_paper_ink,
                                          t * seen > 8191 ? 32 : (uint32_t)(t * seen) >> 8);
                    } else {
                        o[px] = cp[px & 3][v > 1023 ? 1023 : v];
                    }
                }
            }
            for (int q = 0; q < nnear; q++) {          // the planes over all of it
                const tplane_t *p = &s_pl[near_p[q]];
                const int r = y - p->ay + SPR_R;
                if (r < 0 || r >= SPR_W) {
                    continue;
                }
                const uint16_t *sp = p->spr + r * SPR_W - (p->ax - SPR_R);
                const uint32_t M = 0x07E0F81F, ink = s_dig_col[p->hue];
                const int a = p->ax - SPR_R < 0 ? 0 : p->ax - SPR_R, b = p->ax + SPR_R > mw - 1 ? mw - 1 : p->ax + SPR_R;
                const uint32_t halo = p->halo;
                for (int px = a; px <= b; px++) {
                    const uint32_t w = sp[px];
                    if (!w) {
                        continue;
                    }
                    uint32_t u = o[px];
                    u = (u | u << 16) & M;
                    const uint32_t h = ((w >> 10) * halo) >> 5, d = (w >> 5) & 31, k = (w & 31) + ((w >> 4) & 1);
                    u = ((u * (32 - h) + ink * h) >> 5) & M;
                    u = ((u * (32 - d)) >> 5) & M;
                    u = ((u * (32 - k) + ink * k) >> 5) & M;
                    o[px] = (uint16_t)(u | u >> 16);
                }
            }
            if (tab && (unsigned)(y - TAB_Y) < TAB_H) {        // the side's tab over all of it
                tab_over(o + tx, s_tabpx + (y - TAB_Y) * TAB_W);
            }
        }
        strip_send(core, fb, y1 - sh);
    }
}

/* in the internal RAM, and kept a function of its own: folded into draw_task it ran from the PSRAM, three times as slow */
static void __attribute__((noinline)) IRAM_ATTR draw_rows(int core)
{
    sh_t K;
    K.L = s_L;
    K.babs = s_babs;
    K.bl = (uint16_t)K.babs;
    K.cl = s_look.rings * 2;
    K.dens = s_look.grain / 2;                         // specks of grain in 256
    K.step = (int)s_step;
    K.core = s_look.beam * 3;
    K.slope = K.step > 0 ? (int)(((uint32_t)K.core << 15) / (uint32_t)K.step) : 0;
    K.turn = s_nd_old;
    if (s_map) {                                       // MAP's ground: from how it stood, or from its own (s_mg_mode)
        float uc = s_uc, us = s_us, k = 1.0f;
        if (s_mg_mode == 2) {
            const float a = (float)(uint16_t)(s_up - s_mg_up) * (2.0f * (float)M_PI / 65536.0f);
            uc = cosf(a);
            us = sinf(a);
            k = s_kmpx / s_mg_kmpx;
        }
        K.c = (int)lroundf(uc * k * 65536.0f);
        K.s = (int)lroundf(us * k * 65536.0f);
        draw_map(core, &K);
        return;
    }
    const float mk = s_map_k;
    K.far = mk > 1.001f;
    K.c = (int)lroundf(s_uc * mk * 65536.0f);
    K.s = (int)lroundf(s_us * mk * 65536.0f);
    const float fx = (float)(s_bx0 - s_cx + 1), fy = (float)(s_by0 - s_cy + 1);   // a node's middle: it is two pixels across
    K.x0 = (CELLS / 2 << 16) + (int)lroundf(((fx * s_uc - fy * s_us) * mk - (float)(s_cx & 1)) * 32768.0f);
    K.y0 = (CELLS / 2 << 16) + (int)lroundf(((fx * s_us + fy * s_uc) * mk - (float)(s_cy & 1)) * 32768.0f);
    if (s_look.digital) {
        draw_digital(core, &K);
    } else {
        draw_half(core, &K);
    }
}

/* the side where it changed, all of it: the three frames go round, and a frame shown with less than the one before it
 * would show the needles going back and forth */
static void side_copy(int f)
{
    for (;;) {
        const int j = __atomic_fetch_add(&s_side_take, 1, __ATOMIC_RELAXED);
        if (j >= SIDE_CELLS / SIDE_ACROSS) {
            return;
        }
        uint16_t *has = s_side_has[f] + j * SIDE_ACROSS;
        int from = -1;                                 // a run of cells side by side goes together
        for (int i = 0; i <= SIDE_ACROSS; i++) {
            const uint16_t g = i < SIDE_ACROSS ? __atomic_load_n(&s_side_new[j * SIDE_ACROSS + i], __ATOMIC_ACQUIRE) : 0;
            if (i < SIDE_ACROSS && g != has[i]) {
                has[i] = g;
                from = from < 0 ? i : from;
            } else if (from >= 0) {
                const size_t w = (size_t)((i - from) * SIDE_CELL_W * 2);
                for (int y = j * SIDE_CELL_H; y < (j + 1) * SIDE_CELL_H; y++) {
                    run_to(s_buf[f], y * PW + SIDE_X + from * SIDE_CELL_W, s_pan + y * SIDE_STRIDE + from * SIDE_CELL_W, (int)(w / 2));
                }
                from = -1;
            }
        }
    }
}

// a core's share of a picture: the lens's bands, the side's rows, and what of the ground is due while there is time
static void share(int core)
{
    const int64_t t = esp_timer_get_time();
    if (__atomic_exchange_n(&s_scale_job, 0, __ATOMIC_RELAXED) && !s_map) {    // MAP has no rim
        scale_now(s_back);
    }
    draw_rows(core);
    if (s_side_out) {                                  // away: the picture is in its place
        side_copy(s_back);
    }
    s_core_us[core] = (uint32_t)(esp_timer_get_time() - t);
    const int fine = !s_map || (!s_mg_mode && !s_making), most = s_map ? FINE_NM : FINE_N;    // MAP's: its ground there, still
    while (!s_nd_old && s_look.digital && fine && __atomic_load_n(&s_fine_take, __ATOMIC_RELAXED) < most && esp_timer_get_time() < s_spare_until) {
        const int k = __atomic_fetch_add(&s_fine_take, 1, __ATOMIC_RELAXED);
        if (k < most && s_map) {
            mg_fine(k * FINE_ROWS, FINE_ROWS);
        } else if (k < most) {
            fine_rows(k * FINE_ROWS, FINE_ROWS);
        }
    }
    for (int n = core; __atomic_load_n(&s_out_take, __ATOMIC_RELAXED) < OUT_N; n++) {   // the outside: core 1 some always
        if (n != 1 && esp_timer_get_time() > s_spare_until) {
            break;
        }
        const int k = __atomic_fetch_add(&s_out_take, 1, __ATOMIC_RELAXED);
        if (k < OUT_N) {
            out_rows(k * OUT_ROWS, (k + 1) * OUT_ROWS);
        }
    }
}

static int paged(void) { return s_kind >= ON_WEATHER; }            // a page in the lens's place
static int s_sky_show = SHOW_NAMES | SHOW_FIGURES | SHOW_RINGS;     // what SKY's dome has on it

/* a page with the side away stands in the glass's middle (page_place), the page's own dark round it: painted when a frame
 * has something else there, and the tab on it. with the side out the tab is over the left's edge: put on again whenever the
 * left may have been written under it, from the still picture, so never over itself */
static uint16_t  s_dark[4][4];         // the dark as the left's still picture has it (left_dark)
static int       s_bare[NFB];          // a frame to have the dark again
static int       s_tab_has[NFB];       // the tab each frame has (s_tab_no)
static uint16_t  s_dark_row[2][PAGE_XA + 4];       // a core's row of the dark

static void page_dark(int core, int f, int y0, int y1)
{
    uint16_t *const row = s_dark_row[core];
    const int x1 = PAGE_XA + LEFT_W;
    _Static_assert((PAGE_XA & 3) + PW - PAGE_XA - LEFT_W <= PAGE_XA + 4, "the right's dark from the same row");
    for (int y = y0; y < y1; y++) {
        for (int x = 0; x < PAGE_XA + 4; x++) {
            row[x] = s_dark[y & 3][(x - PAGE_XA) & 3];             // its dither goes on as the left's
        }
        run_to(s_buf[f], y * PW, row, PAGE_XA);
        run_to(s_buf[f], y * PW + x1, row + (PAGE_XA & 3), PW - x1);
    }
}

static void tab_page(int f, int y0, int y1)          // its rows of y0 .. y1 - 1, over what is under them
{
    const int x = TAB_X(s_side_out), lx = x - (s_side_out ? 0 : PAGE_XA);
    const uint16_t *still = page_still();
    for (int y = y0 > TAB_Y ? y0 : TAB_Y; y < y1 && y < TAB_Y + TAB_H; y++) {
        uint16_t row[TAB_W];
        for (int k = 0; k < TAB_W; k++) {
            row[k] = s_side_out ? still[y * LEFT_W + lx + k] : s_dark[y & 3][(lx + k) & 3];
        }
        tab_over(row, s_tabpx + (y - TAB_Y) * TAB_W);
        run_to(s_buf[f], y * PW + x, row, TAB_W);
    }
}

static void page_share(int core)
{
    const int64_t t = esp_timer_get_time();
    const int f = s_back, y0 = core ? PH / 2 : 0, y1 = y0 + PH / 2, bare = s_bare[f];
    if (bare) {
        page_dark(core, f, y0, y1);
    }
    const int wrote = page_half(core, f);
    if (s_tab_on && ((wrote && s_side_out) || bare || s_tab_has[f] != s_tab_no)) {
        tab_page(f, y0, y1);
    }
    if (s_side_out) {                                  // away: the dark is in its place
        side_copy(f);
    }
    s_core_us[core] = (uint32_t)(esp_timer_get_time() - t);
}

static void draw_task(void *arg)       // core 1's
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_go, portMAX_DELAY);
        if (paged()) {
            page_share(1);
        } else {
            share(1);
        }
        xSemaphoreGive(s_done);
    }
}

/* --- the settings, the range, the keys and the finger: the ui task's --- */
static tube_set_t s_set;
static uint32_t   s_set_at;            // changed then, saved a few seconds after; 0 no
static int        s_apply = 1;         // a look to take: 1..3
static int        s_colour_want = -1, s_sweep_want = -1;
static int        s_facts_due;         // the side's words at once, not at the next second

static float unit_of(const ui_t *u) { return unit_km(u->cfg.dist_unit); }
static int   seen_unit(const ui_t *u) { return s_sea ? DIST_NM : u->cfg.dist_unit; }          // what the lens is measured in: at sea it is miles

static void middle_of(const ui_t *u, float *lat, float *lon)       // the lens's
{
    *lat = u->cfg.lat;
    *lon = u->cfg.lon;
    if (s_sea) {
        tube_sea_middle(u, lat, lon);
    }
}

// the lens's radius at a zoom, in the person's unit
static float zoom_range(const ui_t *u, int z)
{
    float lat, lon;
    middle_of(u, &lat, &lon);
    return map_lens_km(lat, z) / unit_of(u);
}

static int zoom_fits(const ui_t *u, int z)
{
    float lat, lon;
    middle_of(u, &lat, &lon);
    return map_zoom_fits(lat, z, unit_of(u));
}

static int zoom_for(const ui_t *u)
{
    float lat, lon;
    middle_of(u, &lat, &lon);
    return map_zoom_near(lat, u->cfg.range, unit_of(u));
}

float tube_lens_km(const fr_cfg_t *c, float lat) { return map_lens_km(lat, map_zoom_near(lat, c->range, unit_km(c->dist_unit))); }

/* how far east and north of home MAP's left reaches at the turn the settings have: its MGW x PH turned (all of the glass
 * with the side away), a twentieth more for what comes in, and home's rounding */
void tube_map_km(const fr_cfg_t *c, float lat, float *km_e, float *km_n)
{
    const float k = tube_lens_km(c, lat) / (float)RAD, a = (float)c->up * ((float)M_PI / 180.0f);
    const float hw = (float)((s_set.away & AWAY_MAP ? PW : MGW) / 2), hh = (float)(PH / 2), ca = fabsf(cosf(a)), sa = fabsf(sinf(a));
    *km_e = k * (hw * ca + hh * sa) * 1.05f + 1.5f;
    *km_n = k * (hw * sa + hh * ca) * 1.05f + 1.5f;
}

/* the fetch task's: the setting, not the picture, so a plane picked asks for nothing anew. 1.57 with the side out, 2.08 away */
float tube_map_far(void)
{
    const float w = (float)(s_set.away & AWAY_MAP ? MAP_XA : MAP_X), h = (float)(PH / 2);
    return sqrtf(w * w + h * h) / (float)RAD + 0.03f;
}

float tube_lens_far(void)
{
    const float w = (float)LENS_XA, h = (float)(PH / 2);
    return s_set.away & AWAY_RADAR ? sqrtf(w * w + h * h) / (float)RAD + 0.03f : 1.6f;
}

static uint32_t s_ask_at;              // the range was changed then: the sky and the tiles asked for when the finger rests

static void range_step(ui_t *u, ui_cmd_t *cmd, int way, uint32_t t)
{
    const int z = zoom_for(u) + way;
    if (!zoom_fits(u, z)) {
        return;
    }
    const float r = zoom_range(u, z);
    u->cfg.range = r >= 10.0f ? roundf(r) : roundf(r * 10.0f) / 10.0f;
    cmd->cfg = 1;
    s_ask_at = t | 1u;
}

static uint8_t *page_kept(void)        // the side's page is each one's own; the planes and the ships share theirs
{
    return s_kind == ON_WEATHER ? &s_set.page_wx : s_kind == ON_AIR ? &s_set.page_air : s_kind == ON_SKY ? &s_set.page_sky : &s_set.page;
}

static void set_changed(uint32_t t) { s_set_at = t | 1u; }

static int away_bit(void)              // this window's in tube_set_t away
{
    return s_map ? AWAY_MAP : s_kind == ON_SHIPS ? AWAY_SHIPS : s_kind == ON_WEATHER ? AWAY_WEATHER : s_kind == ON_AIR ? AWAY_AIR :
           s_kind == ON_SKY ? AWAY_SKY : AWAY_RADAR;
}

static void set_note(void)             // as it stands, the look and the colour asked for just now too
{
    s_set.look = (uint8_t)((s_apply ? s_apply : s_preset) - 1);
    s_set.colour = (uint8_t)(s_colour_want >= 0 ? s_colour_want : s_colour);
    s_set.labels = (uint8_t)(s_show_labels != 0);
    s_set.lines = (uint8_t)(s_show_lines != 0);
    s_set.rings = (uint8_t)(s_show_rings != 0);
    s_set.speed = (uint8_t)(s_sweep_want >= 0 ? s_sweep_want : s_sweep);
    s_set.behind = (uint8_t)s_behind;
    s_set.sky_show = (uint8_t)s_sky_show;
}

static void set_keep(void)             // what changed
{
    if (!s_set_at) {
        return;
    }
    s_set_at = 0;
    set_note();
    *page_kept() = (uint8_t)s_page;
    store_save_tube(&s_set);
}

static void pick(ui_t *u, int k)       // this one shown from now on, -1 the one the beam finds
{
    s_sel = k;
    if (s_sea) {
        u->sea_sel = k >= 0 ? s_pl[k].icao : 0;
        return;
    }
    u->sel = k >= 0 ? s_pl[k].icao : 0;
    u->picked++;                       // by a hand, not by the watch list
}

static int s_near_k[3], s_nnear3;      // the list's planes, which they are

/* --- a page's own keys: the rocker goes through the pictures at the left --- */
static uint16_t s_near_id[3];          // the networks' numbers of the side's list

static int left_which(const ui_t *u, int *of)
{
    if (s_kind == ON_SKY) {                            // SKY's goes down what is up
        return tube_dome_at(u, of);
    }
    *of = s_kind == ON_AIR ? AIR_PAGES + 1 : 2;
    return s_kind != ON_AIR ? u->wx_page != WXP_DIAL : u->air_find && u->air_sel ? AIR_PAGES : u->air_page;
}

static void left_step(ui_t *u, int way)
{
    if (s_kind == ON_SKY) {
        tube_dome_step(u, way);
        return;
    }
    int of, k = left_which(u, &of);
    k = (k + way + of) % of;
    if (s_kind == ON_WEATHER) {
        u->wx_page = k ? WXP_PRESSURE : WXP_DIAL;
        return;
    }
    u->air_find = k == AIR_PAGES;
    if (u->air_find && !u->air_sel) {                  // no one picked: the loudest is looked for
        u->air_sel = u->air && u->air->nets ? u->air->net[u->air->order[0]].id : 0;
    }
    if (k < AIR_PAGES) {
        u->air_page = (uint8_t)k;
        u->air_ch = 0;
        u->air_scroll = 0;
    }
}

static void net_pick(ui_t *u, uint16_t id)             // this one, or let go where it was
{
    u->air_sel = id != u->air_sel ? id : 0;
    u->air_find = u->air_find && u->air_sel;
}

/* a key does its work when the finger comes down, not when it leaves: on this glass that is what feels quick */
static void key_do(ui_t *u, ui_cmd_t *cmd, int k, uint32_t t)
{
    if (k == K_TAB) {                                  // the side away, or out and kept: a plane picked goes with it away
        if (s_side_out) {
            s_set.away |= (uint8_t)away_bit();
            if (!paged() && (s_sea ? u->sea_sel : u->sel)) {         // a page's pick stays: its picture shows it
                pick(u, -1);
            }
        } else {
            s_set.away &= (uint8_t)~away_bit();
        }
        set_changed(t);
    } else if (k == K_HOME) {
        s_side_set = 0;
        ui_app_go(u, cmd, -1);
    } else if (k == K_PAGE && s_side_set && tube_set_pages(s_kind) > 1) {        // SET's next page
        s_set_page = (s_set_page + 1) % tube_set_pages(s_kind);
    } else if (k == K_PAGE) {                          // out of SET back to the page, else the next one
        s_page = s_side_set ? s_page : (s_page + 1) % PAGES;
        s_side_set = 0;
        set_changed(t);
    } else if ((k == K_LESS || k == K_MORE) && paged()) {
        left_step(u, k == K_LESS ? -1 : 1);
    } else if (k == K_LESS || k == K_MORE) {
        range_step(u, cmd, k == K_LESS ? 1 : -1, t);
    } else if (k == K_SET) {
        s_side_set = !s_side_set;
        s_set_page = 0;
    } else if (paged() && k >= K_CARD && k < K_SEG) {  // the network shown, or one of the list
        const int i = k - K_ROW;
        if (s_kind == ON_AIR && s_page == PG_PLANE) {
            net_pick(u, i >= 0 ? s_near_id[i] : u->air_sel ? u->air_sel : s_near_id[0]);
        } else if (s_kind == ON_SKY && s_page == PG_PLANE && i >= 0) {
            if (s_near_id[i]) {
                tube_dome_pick(u, s_near_id[i] - 1);
            }
        } else if (s_kind == ON_SKY && s_page == PG_PLANE) {           // the one shown held, or let go
            if (u->dome_sel) {
                tube_dome_pick(u, -1);
            } else {
                tube_dome_step(u, 0);
            }
        }
    } else if (k == K_CARD) {                          // the plane on the card held, or let go
        if (s_page == PG_PLANE) {
            pick(u, s_sel >= 0 ? -1 : s_found);
        }
    } else if (k >= K_ROW && k < K_ROW + 3) {
        if (k - K_ROW < s_nnear3) {
            pick(u, s_near_k[k - K_ROW] == s_sel ? -1 : s_near_k[k - K_ROW]);
        }
    } else if (k >= K_SEG && k < K_END && s_set_page) {        // SET's pages of the window's own: the core's rows
        tube_set_press(u, s_kind, s_set_page, (k - K_SEG) / 4, (k - K_SEG) % 4, cmd);
        s_set_again = u->kb_back ? s_kind + 1 : 0;
    } else if (k >= K_SEG && k < K_END) {              // SET's rows, the look's
        const int row = (k - K_SEG) / 4 - s_map, i = (k - K_SEG) % 4;      // MAP's a row down: its look first
        if (row < 0) {                                 // MAP's look: the dark map or CLASSIC, kept as the site's choice is
            if (i < 2 && i != (u->cfg.look == LOOK_CLASSIC)) {
                u->cfg.look = (uint8_t)(i ? LOOK_CLASSIC : LOOK_MAP);
                u->map_light = (uint8_t)i;             // and the desk's MAP opens it
                cmd->cfg = 1;
            }
        } else if (s_map && row == 0) {                // MAP's: the planes on it or the ships, as its old button had it
            if (i < 2 && i != (u->sea_on != 0)) {
                u->sea_on = u->map_ships = (uint8_t)i;
                u->sel = 0;                            // the one picked goes with what it was one of
                u->sea_sel = 0;
                cmd->refetch = 1;                      // asked for at once
            }
        } else if (s_map && row == 2) {
            s_behind = i;
        } else if (row == 0) {                         // the colour is the board's (tube_frame), no window's own
            s_apply = i + 1;
        } else if (s_kind == ON_SKY && row == 1) {     // its names, its figures, its rings
            s_sky_show ^= 1 << i;
            skyleft_show(s_sky_show);
        } else if (s_kind == ON_SKY) {                 // the way the person faces at the bottom, as a star chart is held
            u->dome_up = (int16_t)((i * 90 + 180) % 360);
            skyleft_turn(0, (float)u->dome_up);
            cmd->dome_up = 1;
        } else if (paged()) {
            tube_unit_key(u, row - 1, i);              // the weather's: this unit, or the country's own again
            cmd->units = 1;
        } else if (row == 1 && i == 0) {
            s_look.labels = s_show_labels = !s_show_labels;
        } else if (row == 1 && i == 1) {
            s_show_lines = !s_show_lines;
        } else if (row == 1) {
            s_show_rings = !s_show_rings;
        } else if (row == 2) {
            s_sweep_want = i;
        } else {
            s_behind = i;
        }
        set_changed(t);
    }
    s_relabel = 1;
    s_facts_due = 1;
}

static int tab_hit(int x, int y)       // the finger's room round the tab: wider than it, over the glass's edge or the side's
{
    const int x0 = TAB_X(s_side_out), left = s_side_out && !s_map ? LENS_X + RAD + 16 : x0 - 24;     // the lens's: right of its rim
    _Static_assert(LENS_X + RAD + 16 <= TAB_X(1), "the lens's rim left of the tab");
    return s_tab_on && y >= TAB_Y - 44 && y < TAB_Y + TAB_H + 44 && x >= left && x < x0 + TAB_W + (s_side_out ? 6 : 0);
}

static void lens_tap(ui_t *u, int x, int y)            // the plane nearest the finger, or the one whose dart is, or none
{
    int best = -1, d2 = 36 * 36;
    for (int k = 0; k < NPL; k++) {
        const tplane_t *p = &s_pl[k];
        const int dx = p->ax - x, dy = p->ay - y;
        if (p->idx >= 0 && p->in && !p->mark && (s_look.digital || p->nh > 0) && dx * dx + dy * dy < d2) {
            d2 = dx * dx + dy * dy;
            best = k;
        }
    }
    for (int q = 0; q < s_ndart; q++) {
        const int dx = (int)s_dart[q].x - x, dy = (int)s_dart[q].y - y;
        if (dx * dx + dy * dy < d2) {
            d2 = dx * dx + dy * dy;
            best = s_dart[q].k;
        }
    }
    pick(u, best);
    s_relabel = 1;
    s_facts_due = 1;
}

/* SET's page as it is now: the look's, its answers lit here, or one of the window's own (the core's) */
static void set_facts(const ui_t *u, side_set_t *g)
{
    memset(g, 0, sizeof *g);
    s_set_page = s_set_page < tube_set_pages(s_kind) ? s_set_page : 0;
    if (s_set_page) {
        tube_set_page(u, s_kind, s_set_page, g);
        return;
    }
    if (s_map) {                                       // MAP's: its look, what is on it, what it shows, what is behind them
        side_set_map(g, s_sea);
        g->a[0].lit = (uint8_t)(1 << (u->cfg.look == LOOK_CLASSIC));
        g->a[1].lit = (uint8_t)(1 << s_sea);
        g->a[2].lit = (uint8_t)((s_show_labels ? 1 : 0) | (s_show_lines ? 2 : 0) | (s_show_rings ? 4 : 0));
        g->a[3].lit = (uint8_t)(1 << s_behind);
        return;
    }
    side_set_look(g, s_kind);
    g->a[0].lit = (uint8_t)(1 << ((s_apply ? s_apply : s_preset) - 1));
    if (s_kind == ON_SKY) {
        g->a[1].lit = (uint8_t)s_sky_show;
        g->a[2].lit = (uint8_t)(u->dome_up % 90 == 0 ? 1 << ((u->dome_up / 90 + 2) % 4) : 0);
    } else if (s_kind == ON_WEATHER) {
        for (int row = 1; row < 4; row++) {
            g->a[row].lit = (uint8_t)(1 << tube_unit(u, row - 1));
            snprintf(g->a[row].note, sizeof g->a[row].note, "%s", tube_unit_set(u, row - 1) ? "" : "BY COUNTRY");
        }
    } else if (s_kind != ON_AIR) {
        g->a[1].lit = (uint8_t)((s_show_labels ? 1 : 0) | (s_show_lines ? 2 : 0) | (s_show_rings ? 4 : 0));
        g->a[2].lit = (uint8_t)(1 << (s_sweep_want >= 0 ? s_sweep_want : s_sweep));
        g->a[3].lit = (uint8_t)(1 << s_behind);
    }
}

/* --- the side's words: made on the ui task, which has the sky, once a second and when a key was pressed; the side's task
 * takes them and draws what changed. under s_fa_lock, held for a copy --- */
typedef struct {
    side_status_t  st;
    side_card_t    ca;
    side_list_t    li;
    side_keys_t    ke;
    side_set_t     se;
    side_gauges_t  ga;
    side_heights_t hi;
    side_sky_t     sk;
    side_weather_t we;
    side_ship_t    sh;                 // while the lens shows the ships, in place of ga and hi
    side_sizes_t   sz;
    side_now_t     no;                 // the weather's, which has sk and we too
    side_station_t wx;
    side_days_t    da;
    side_net_t     ne;                 // WIFI SCAN's
    side_radio_t   ra;
    side_channels_t ch;
    side_talk_t    ta;
    side_all_t     al;
    side_star_t    ss;                 // SKY's
    side_heavens_t hv;
    side_night_t   ni;
    int            on;                 // ON_*
    int            shown;              // which plane they are about
} facts_t;
static CORE_BIG facts_t  s_fa;
static SemaphoreHandle_t s_fa_lock;
static CORE_BIG int      s_high_k[SIDE_NH];            // the heights' planes, which they are
static uint32_t          s_size_id[SIDE_NZ];           // and the sizes' ships, their radios' numbers
static int               s_resync;                     // the places are to be given again at once

static void high_tap(ui_t *u, int x, int y)            // the plane nearest the finger there, or none
{
    int best = -1, d2 = 40 * 40;
    if (s_sea) {                                       // the ship whose row it is
        const int i = side_size_at(y);                 // it may have no place on the lens yet: planes_sync gives it one
        const uint32_t id = i >= 0 && i < s_fa.sz.n ? s_size_id[i] : 0;
        u->sea_sel = id != u->sea_sel ? id : 0;
        s_resync = 1;
        return;
    }
    for (int i = 0; i < s_fa.hi.n; i++) {
        int px, py;
        side_height_at(&s_fa.hi.p[i], &px, &py);
        px += SIDE_SHIFT;                              // on the glass, where glass_row put it
        const int d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d < d2 && s_pl[s_high_k[i]].idx >= 0) {
            d2 = d;
            best = s_high_k[i];
        }
    }
    pick(u, best);
}

/* a finger put down on the rim and dragged round turns the picture with it; let go within 4 degrees of north it goes to
 * north up. this glass's touch now and then reports no finger for a moment while one is held: a lift counts only when no
 * finger came back for LIFT_MS */
#define LIFT_MS 90
static int      s_down, s_rim, s_key, s_turn_on, s_x0, s_y0;
static float    s_a0;
static uint16_t s_up0;
static uint32_t s_lift_at;             // a lift seen and not counted yet, 0 none
static int      s_deaf;                // the finger that opened the tube, or left it, is still down: nobody's
static int      s_dragged, s_scroll0;  // WIFI SCAN's list goes with the finger
static float    s_sky_up0, s_sky_up;   // SKY's dome: where it was when the finger began to turn it, where it is

static int side_page(void)             // the side's page or the SET of what is at the left
{
    return !s_side_set ? s_page : s_kind == ON_WEATHER ? PG_SET_WX : s_kind == ON_AIR ? PG_SET_AIR : s_kind == ON_SKY ? PG_SET_SKY : PG_SET;
}

static void left_tap(ui_t *u, int x, int y)            // the weather: its other picture; the WiFi and the sky: what is under the finger
{
    if (s_kind == ON_WEATHER) {
        left_step(u, 1);
    } else if (s_kind == ON_SKY) {
        tube_dome_tap(u, x, y);
    } else {
        tube_net_tap(u, x, y);
    }
    s_facts_due = 1;
}

int tube_touch(ui_t *u, ui_cmd_t *cmd, int down, int x, int y, uint32_t t)
{
    if (!s_on && !s_deaf) {
        return 0;
    }
    if (s_deaf) {
        if (down) {
            s_lift_at = 0;
        } else if (!s_lift_at) {
            s_lift_at = t | 1u;
        } else if (t - s_lift_at >= LIFT_MS) {
            s_deaf = 0;
            s_lift_at = 0;
        }
        return 1;
    }
    if (s_ask_at && t - s_ask_at > 700u) {
        s_ask_at = 0;
        cmd->refetch = 1;
    }
    if (down) {
        const float dx = (float)(x - s_cx), dy = (float)(s_cy - y), a = atan2f(dx, dy);
        s_lift_at = 0;
        if (!s_down) {
            const float r = sqrtf(dx * dx + dy * dy);
            s_down = 1;
            s_turn_on = 0;
            s_x0 = x;
            s_y0 = y;
            s_key = tab_hit(x, y) ? K_TAB : s_side_out ? side_hit(x, y, side_page(), &s_fa.se) : K_NONE;
            s_rim = !s_key && !s_map && r < RAD + 45 && (paged() ? s_kind == ON_SKY && r > RAD * 0.25f : r > RAD * 0.78f);     // SKY's turns from anywhere on it
            s_dragged = 0;
            s_scroll0 = u->air_scroll;
            if (s_key) {
                s_pressed = s_key;
                if (s_key == K_CARD && s_page == PG_HEIGHTS && !s_side_set && !paged()) {
                    high_tap(u, x, y);
                } else if (s_key == K_CARD && s_page == PG_HEIGHTS && !s_side_set && s_kind == ON_SKY && side_night_at(y) >= 0) {
                    tube_dome_pick(u, side_night_at(y));      // a row of the night
                }
                key_do(u, cmd, s_key, t);
            }
        } else if (s_rim && !s_turn_on && abs(x - s_x0) + abs(y - s_y0) > 8) {
            s_turn_on = 1;                             // from here on, so it does not jump
            s_turning = !paged();
            s_a0 = a;
            s_up0 = s_up_want;
            s_sky_up0 = s_sky_up = (float)u->dome_up;
        } else if (s_turn_on && paged()) {             // the dome goes round with the finger: east is at the left of it
            s_sky_up = fmodf(s_sky_up0 + (a - s_a0) * (180.0f / (float)M_PI) + 720.0f, 360.0f);
            skyleft_turn(1, s_sky_up);
        } else if (s_turn_on) {
            s_up_want = (uint16_t)(s_up0 - (int)lroundf((a - s_a0) * (65536.0f / (2.0f * (float)M_PI))));
        } else if (s_kind == ON_AIR && !s_key && u->air_page == AIRP_LIST && !u->air_find && (s_dragged || abs(y - s_y0) > 9)) {
            const int most = tube_list_most(u), at = s_scroll0 - (int)lroundf((float)(y - s_y0) / GFX_SCALE_F);     // the list after the finger
            s_dragged = 1;
            u->air_scroll = at < 0 ? 0 : at > most ? most : at;
        }
        return 1;
    }
    if (s_down && !s_lift_at) {
        s_lift_at = t | 1u;
    } else if (s_down && t - s_lift_at >= LIFT_MS) {
        s_down = 0;
        s_lift_at = 0;
        if (s_turn_on && paged()) {                    // let go within 4 degrees of north: north up
            const int up = (int)lroundf(s_sky_up) % 360;
            s_turn_on = 0;
            u->dome_up = (int16_t)(up <= 4 || up >= 356 ? 0 : up);
            skyleft_turn(0, (float)u->dome_up);
            cmd->dome_up = 1;
        } else if (s_turn_on) {
            if (abs((int16_t)s_up_want) < 65536 * 4 / 360) {
                s_up_want = 0;
            }
            s_turning = s_turn_on = 0;
            u->cfg.up = (int16_t)((s_up_want * 360 + 32768) / 65536 % 360);
            cmd->cfg = 1;
        } else if (s_key) {
            s_pressed = 0;
        } else if (paged() && s_x0 < (s_side_out ? SIDE_X : PW)) {
            const int x = s_x0 - (s_side_out ? 0 : PAGE_XA);         // the left's own pixels: with the side away it is in the middle
            if (!s_dragged && (s_kind == ON_WEATHER || (x >= 0 && x < LEFT_W))) {          // the weather's other picture from anywhere
                left_tap(u, x, s_y0);
            }
        } else if (s_x0 < (s_side_out ? SIDE_X : PW)) {
            lens_tap(u, s_x0, s_y0);
        }
    }
    return 1;
}

static void side_plane_of(const ui_t *u, side_plane_t *to, int k)
{
    const tplane_t *p = &s_pl[k];
    memset(to, 0, sizeof *to);
    if (s_tab) {
        const vessel_t *v = &s_tab->v[p->idx];
        to->ship = 1;
        tube_ship_name(v, to->flight, sizeof to->flight);
        tube_ship_what(v, to->what, sizeof to->what);
        to->alt = v->has & SEA_DIM ? v->len : 0;
        to->kt = vessel_moving(v) ? v->sog10 : 0;
    } else {
        const plane_t *q = &u->snap.p[p->idx];
        tube_name(q, to->flight, 12);
        tube_what(q, to->what, sizeof to->what);
        const float ft = q->has_alt && !q->ground ? (float)q->alt : 0.0f;
        to->alt = u->cfg.alt_unit == ALT_M ? (int)lroundf(ft * 0.03048f) * 10 : (int)lroundf(ft / 100.0f) * 100;
        to->kt = (int)lroundf(speed_in(u->opt.speed_unit, q->gs));
    }
    to->far10 = (int)lroundf(sqrtf(p->x * p->x + p->y * p->y) * s_kmpx * 10.0f / unit_km(seen_unit(u)));
    const int a = (int)lroundf((p->nose / (2.0f * (float)M_PI) - (float)s_up / 65536.0f) * 120.0f);
    to->head = (a % 120 + 120) % 120 * 3;              // by three degrees: a turn does not draw it at each step
    to->shape = p->shape;
    to->hue = p->hue;
}

// how many ships the lens has, those without a place on it too
static int ships_in(const ui_t *u, uint32_t now)
{
    if (s_tab && s_tab->lens_km > 0 && fabsf(s_tab->lens_km / ((float)RAD * s_kmpx) - 1.0f) < 0.03f) {
        return s_tab->in_lens;                         // the answer had more than the table holds
    }
    int n = 0;
    for (int i = 0; s_tab && i < s_tab->n; i++) {
        float x, y;
        tab_at(u, s_tab, i, now, &x, &y);
        n += s_tab->v[i].kind != SEAK_ATON && x * x + y * y < (float)(RAD * RAD) * s_kmpx * s_kmpx;
    }
    return n;
}

// the ships of the lens that said how long they are: the longest first, and the one the pages are about always there
static void sizes_of(const ui_t *u, side_sizes_t *z, uint32_t lit, uint32_t now)
{
    static CORE_BIG int ord[SEA_MAX];
    int n = 0, at = -1;
    memset(z, 0, sizeof *z);
    for (int k = 0; s_tab && k < s_tab->n; k++) {
        const vessel_t *v = &s_tab->v[k];
        float x, y;
        tab_at(u, s_tab, k, now, &x, &y);
        if (v->kind == SEAK_ATON || !(v->has & SEA_DIM) || x * x + y * y >= (float)(RAD * RAD) * s_kmpx * s_kmpx) {
            continue;
        }
        int i = n++;
        for (; i > 0 && s_tab->v[ord[i - 1]].len < v->len; i--) {
            ord[i] = ord[i - 1];
        }
        ord[i] = k;
    }
    for (int i = 0; i < n; i++) {
        at = lit && s_tab->v[ord[i]].mmsi == lit ? i : at;
    }
    if (at >= SIDE_NZ) {
        ord[SIDE_NZ - 1] = ord[at];                    // smaller than the rest: the last
    }
    z->n = n < SIDE_NZ ? n : SIDE_NZ;
    for (int i = 0; i < z->n; i++) {
        const vessel_t *v = &s_tab->v[ord[i]];
        tube_ship_name(v, z->p[i].name, sizeof z->p[i].name);
        z->p[i].len = (float)v->len;
        z->p[i].draught = v->has & SEA_DRAUGHT ? (float)v->draught10 * 0.1f : 0.0f;
        z->p[i].kind = (uint8_t)tube_ship_kind(v);
        z->p[i].lit = lit && v->mmsi == lit;
        s_size_id[i] = v->mmsi;
    }
}

static void heights_of(const ui_t *u, side_heights_t *h, int lit)
{
    memset(h, 0, sizeof *h);
    h->left = (int)lroundf((float)s_up * 360.0f / 65536.0f) - 90;
    for (int k = 0; k < NPL && h->n < SIDE_NH; k++) {
        const tplane_t *p = &s_pl[k];
        if (!p->in || p->idx < 0) {
            continue;
        }
        const plane_t *q = &u->snap.p[p->idx];
        side_high_t *to = &h->p[h->n];
        s_high_k[h->n++] = k;
        tube_name(q, to->flight, sizeof to->flight);
        to->x = s_map ? (float)p->ax / (float)s_mw : (float)(p->ax - s_cx) / (2.0f * RAD) + 0.5f;
        to->alt = p->alt * 100;
        to->vs = (int)lroundf((float)q->vrate / 100.0f) * 100;
        to->right = sinf(p->head) >= 0;
        to->lit = k == lit;
        to->shape = p->shape;
        to->hue = p->hue;
    }
}

static int in_lens(void)
{
    int n = 0;
    for (int k = 0; k < NPL; k++) {
        n += s_pl[k].idx >= 0 && !s_pl[k].mark && (s_map ? seen_at(s_pl[k].x, s_pl[k].y) : s_pl[k].x * s_pl[k].x + s_pl[k].y * s_pl[k].y < (float)((RAD - 3) * (RAD - 3)));
    }
    return n;
}

static void facts_make(const ui_t *u, uint32_t now)
{
    static uint32_t at;
    static int      shown = -2;
    int k = s_sel >= 0 ? s_sel : s_found;
    k = k >= 0 && s_pl[k].idx < 0 ? -1 : k;
    const int turned = s_turning || s_up != s_up_want;
    const int all = s_facts_due || k != shown || now - at >= (turned ? 250u : 1000u);
    if ((!all && s_page != PG_GAUGES) || !xSemaphoreTake(s_fa_lock, 0)) {      // the side is copying them: the next picture
        return;
    }
    s_fa.on = s_kind;
    if (s_sea) {
        tube_ship(s_tab, k >= 0 && s_tab ? &s_tab->v[s_pl[k].idx] : NULL, now, &s_fa.sh);
    } else {
        tube_gauges(u, k >= 0 ? &u->snap.p[s_pl[k].idx] : NULL, now, &s_fa.ga);
    }
    if (all) {
        s_facts_due = 0;
        shown = k;
        at = now;
        s_fa.shown = k;
        tube_status(u, s_tab, s_sea ? ships_in(u, now) : in_lens(), &s_fa.st);
        lost_say(&s_fa.st);
        tube_sky(u, &s_fa.sk);
        tube_weather(u, &s_fa.we);
        if (!s_sea) {
            heights_of(u, &s_fa.hi, k);
        } else {
            sizes_of(u, &s_fa.sz, k >= 0 ? s_pl[k].icao : 0, now);
        }

        side_card_t *c = &s_fa.ca;
        memset(c, 0, sizeof *c);
        c->have = k >= 0;
        c->picked = s_sel >= 0;
        snprintf(c->high, sizeof c->high, s_sea || u->cfg.alt_unit == ALT_M ? "METRES" : "FEET");
        snprintf(c->fast, sizeof c->fast, "%s", s_sea || u->opt.speed_unit == SPEED_KT ? "KNOTS" : speed_name(u->opt.speed_unit));
        snprintf(c->far, sizeof c->far, "%s", unit_name(seen_unit(u)));
        if (k >= 0) {
            side_plane_of(u, &c->p, k);
        }
        float d[3] = { 0 };
        s_nnear3 = 0;
        for (int q = 0; q < NPL; q++) {
            const tplane_t *p = &s_pl[q];
            if (p->idx < 0 || p->mark) {
                continue;
            }
            const float r2 = p->x * p->x + p->y * p->y;
            int i = s_nnear3;
            for (; i > 0 && r2 < d[i - 1]; i--) {
                if (i < 3) {
                    d[i] = d[i - 1];
                    s_near_k[i] = s_near_k[i - 1];
                }
            }
            if (i < 3) {
                d[i] = r2;
                s_near_k[i] = q;
                s_nnear3 += s_nnear3 < 3;
            }
        }
        side_list_t *l = &s_fa.li;
        memset(l, 0, sizeof *l);
        snprintf(l->high, sizeof l->high, "%s", s_sea ? "KNOTS" : c->high);
        memcpy(l->far, c->far, sizeof l->far);
        if (s_tab) {                                   // whose receivers heard them: their terms want it said
            tube_sea_via(s_tab, k >= 0 ? &s_tab->v[s_pl[k].idx] : NULL, l->via, sizeof l->via);
        }
        l->n = s_nnear3;
        l->lit = -1;
        for (int i = 0; i < s_nnear3; i++) {
            side_plane_of(u, &l->p[i], s_near_k[i]);
            l->lit = s_near_k[i] == k ? i : l->lit;
        }

        side_keys_t *e = &s_fa.ke;
        memset(e, 0, sizeof *e);
        const int z = zoom_for(u);
        e->range = (int)lroundf(zoom_range(u, z) * unit_of(u) / unit_km(seen_unit(u)));
        e->less = zoom_fits(u, z + 1);
        e->more = zoom_fits(u, z - 1);
        memcpy(e->far, c->far, sizeof e->far);
        set_facts(u, &s_fa.se);
    }
    xSemaphoreGive(s_fa_lock);
}

// the same for a page in the lens's place
static void page_facts(const ui_t *u, uint32_t now)
{
    static const char *const WX[2] = { "DIAL", "GRAPHS" }, *const AIR[AIR_PAGES + 1] = { "BUSY", "WAVES", "LIST", "FIND" };
    static uint32_t at;
    const int all = s_facts_due || now - at >= 1000u;
    if ((!all && !(s_kind == ON_AIR && s_page == PG_GAUGES)) || !xSemaphoreTake(s_fa_lock, 0)) {
        return;
    }
    s_fa.on = s_kind;
    if (s_kind == ON_AIR) {
        tube_radio(u, &s_fa.ra);
    }
    if (all) {
        s_facts_due = 0;
        at = now;
        tube_status(u, NULL, 0, &s_fa.st);
        lost_say(&s_fa.st);
        if (s_kind == ON_AIR) {
            tube_net(u, s_near_id, &s_fa.ne);
            tube_channels(u, &s_fa.ch);
            tube_talk(u, &s_fa.ta);
            tube_all(u, &s_fa.al);
        } else if (s_kind == ON_SKY) {
            tube_star(u, s_near_id, &s_fa.ss);
            tube_heavens(u, &s_fa.hv);
            tube_night(u, &s_fa.ni);
        } else {
            tube_now(u, &s_fa.no);
            tube_station(u, &s_fa.wx);
            tube_days(u, &s_fa.da);
            tube_sky(u, &s_fa.sk);
            tube_weather(u, &s_fa.we);
        }
        side_keys_t *e = &s_fa.ke;
        memset(e, 0, sizeof *e);
        e->which = left_which(u, &e->of);
        snprintf(e->word, sizeof e->word, "%s", s_kind == ON_SKY ? "PICK" : s_kind == ON_AIR ? AIR[e->which] : WX[e->which]);
        set_facts(u, &s_fa.se);
    }
    xSemaphoreGive(s_fa_lock);
}

/* --- the side's task: each part drawn again when it changed --- */
static volatile int s_paging;          // a page is being made
static volatile int s_side_idle = 1;   // it is not at the tube's memory
static volatile int s_side_ready;      // the page is there since the tube opened

/* no more than this a picture: the cores copy what is new since a frame's last turn, three pictures' worth. a new page goes
 * whole: the pictures are at half their pace then and have the time */
#define SIDE_A_PICTURE 60
static void side_pace(int cells)
{
    static uint32_t at;
    static int had;
    if (s_frame_no != at) {
        at = s_frame_no;
        had = 0;
    }
    had += cells;
    // in the page the side is drawn whole between two pictures: nothing to wait for there
    while (!RADAR_WEB && had >= SIDE_A_PICTURE && s_frame_no == at && !s_paging && s_on && (s_side_out || s_map)) {    // going away: at once
        vTaskDelay(1);
    }
}

static void side_rest(TickType_t ticks)                // the side lets the others on; in the page it is a pass of the frame's
{
#if RADAR_WEB
    (void)ticks;
#else
    vTaskDelay(ticks);
#endif
}

/* round and round on the board. in the page one pass each time it is called (tube_frame, others_turn), so what it keeps from
 * one pass to the next is static */
static void side_task(void *arg)
{
    (void)arg;
    static CORE_BIG facts_t fa, was;
    static int64_t needles_at, press_at;
    static uint32_t needles_no;
    static int press, was_page = -1, was_gen = -1;
    do {
        if (!s_on || (!s_side_out && !s_map)) {        // no tube, or the side away: the lens's outside or a page's dark in its place
            s_side_idle = 1;
            was_page = -1;
            press = 0;
            side_rest(pdMS_TO_TICKS(10));
            continue;
        }
        s_side_idle = 0;
        if (!s_on || (!s_side_out && !s_map)) {        // it left just now, or went: not before the ui task has seen that
            continue;
        }
        side_rest(pdMS_TO_TICKS(was_page < 0 ? 1 : s_page == PG_GAUGES && !s_side_set ? 5 : 20));
        const int64_t now = esp_timer_get_time();
        if (s_pressed) {                               // a short tap's light is seen too
            press = s_pressed;
            press_at = now;
        } else if (now - press_at > 140000) {
            press = 0;
        }
        xSemaphoreTake(s_fa_lock, portMAX_DELAY);
        fa = s_fa;
        xSemaphoreGive(s_fa_lock);
        const int gen = (s_side_gen * 2 + s_look.digital) * ONS + fa.on, page = side_page(), wx = fa.on == ON_WEATHER, air = fa.on == ON_AIR, sky = fa.on == ON_SKY;
        const side_env_t env = { (const uint16_t (*)[1024])s_col, { s_sdf[0], s_sdf[1], s_sdf[2], s_sdf[3] },
                                 s_look.digital ? (const uint8_t (*)[3])s_hue : NULL, s_pan, s_side_new, side_pace, s_dim };

        const int fresh = page != was_page || gen != was_gen;
        s_paging = fresh;                              // the pictures at half their pace: the time is for the page
        if (was_page < 0) {
            memset(&was, 255, sizeof was);
        } else if (fresh) {                            // another page, or other colours: all of it again
            memset(&was.ca, 255, sizeof was.ca);
            memset(&was.li, 255, sizeof was.li);
            memset(&was.se, 255, sizeof was.se);
            memset(&was.hi, 255, sizeof was.hi);
            memset(&was.sk, 255, sizeof was.sk);
            memset(&was.we, 255, sizeof was.we);
            memset(&was.sz, 255, sizeof was.sz);
            memset(&was.no, 255, sizeof was.no);
            memset(&was.da, 255, sizeof was.da);
            memset(&was.ne, 255, sizeof was.ne);
            memset(&was.ch, 255, sizeof was.ch);
            memset(&was.ta, 255, sizeof was.ta);
            memset(&was.al, 255, sizeof was.al);
            memset(&was.ss, 255, sizeof was.ss);
            memset(&was.ni, 255, sizeof was.ni);
        }
        was_page = page;
        was_gen = gen;
        fa.st.gen = fa.ca.gen = fa.li.gen = fa.ke.gen = fa.se.gen = fa.hi.gen = fa.sk.gen = fa.we.gen = fa.sz.gen = gen;
        fa.no.gen = fa.da.gen = fa.ne.gen = fa.ch.gen = fa.ta.gen = fa.al.gen = fa.ss.gen = fa.ni.gen = gen;
        fa.ss.ready = sky && side_night_ahead(&fa.ni, 0);             // a body's times are there once the days are reckoned
        const int sets = s_side_set ? tube_set_pages(fa.on) : 1;      // SET's lamps where it has pages of its own
        fa.ke.page = sets > 1 ? s_set_page : s_page;
        fa.ke.pages = sets > 1 ? sets : PAGES;
        fa.ke.set = s_side_set;
        fa.ke.pressed = press >= K_PAGE && press <= K_SET ? press : 0;
        fa.st.pressed = press == K_HOME ? press : 0;
        fa.li.pressed = fa.ne.pressed = fa.ss.pressed = press >= K_ROW && press < K_ROW + 3 ? press : 0;
        fa.se.pressed = press >= K_SEG && press < K_END ? press : 0;
// a part drawn again when its facts are others
#define PART(p, draw) if (memcmp(&fa.p, &was.p, sizeof fa.p)) { was.p = fa.p; draw(&env, &fa.p); }
        PART(ke, side_keys)
        if (page == PG_PLANE && wx) {
            PART(no, side_now)
        } else if (page == PG_PLANE && air) {
            PART(ne, side_net)
        } else if (page == PG_PLANE && sky) {
            PART(ss, side_star)
        } else if (page == PG_PLANE) {
            PART(ca, side_card)
            PART(li, side_list)
        } else if (page == PG_GAUGES) {
            const uint32_t pic = s_frame_no;           // every other picture: even steps
            if (fresh || pic - needles_no >= 2) {
                const float gone = (float)(now - needles_at) / 1e6f, dt = gone > 0.2f ? 0.2f : gone;
                if (wx) {
                    side_station(&env, &fa.wx, dt, fresh);
                } else if (air) {
                    side_radio(&env, &fa.ra, dt, fresh);
                } else if (sky) {
                    side_heavens(&env, &fa.hv, dt, fresh);
                } else if (fa.on == ON_SHIPS) {
                    side_ship(&env, &fa.sh, dt, fresh);
                } else {
                    side_gauges(&env, &fa.ga, dt, fresh);
                }
                needles_at = now;
                needles_no = pic;
            }
        } else if (page == PG_HEIGHTS && wx) {
            PART(da, side_days)
        } else if (page == PG_HEIGHTS && air) {
            PART(ch, side_channels)
        } else if (page == PG_HEIGHTS && sky) {
            PART(ni, side_night)
        } else if (page == PG_HEIGHTS && fa.on == ON_SHIPS) {
            PART(sz, side_sizes)
        } else if (page == PG_HEIGHTS) {
            PART(hi, side_heights)
        } else if (page == PG_SKY && air) {
            PART(ta, side_talk)
        } else if (page == PG_SKY && sky) {
            PART(ni, side_sun)
        } else if (page == PG_SKY) {
            PART(sk, side_sky)
        } else if (page == PG_WEATHER && air) {
            PART(al, side_all)
        } else if (page == PG_WEATHER && sky) {
            PART(ni, side_moon)
        } else if (page == PG_WEATHER) {
            PART(we, side_weather)
        } else {
            PART(se, side_set)
        }
        PART(st, side_status)
#undef PART
        if (fresh) {
            const uint32_t no = s_frame_no;
            s_side_ready = 1;
            for (int k = 0; k < 200 && s_frame_no - no < 4 && s_on && (s_side_out || s_map); k++) {     // all three frames have it
                side_rest(1);
            }
            s_paging = 0;
        }
        if (page != PG_GAUGES) {                       // made ahead, a little at a time: the page is there at once
            if (wx) {
                side_station_ahead(&env, &fa.wx, 16);
            } else if (air) {
                side_radio_ahead(&env, fa.ra.lamps, 16);
            } else if (sky) {
                side_heavens_ahead(&env, fa.hv.lamps, 16);
            } else if (fa.on == ON_SHIPS) {
                side_ship_ahead(&env, 16);
            } else {
                side_gauges_ahead(&env, 16);
            }
        }
        if (sky) {                                     // the days ahead, a step at a time: some 2 ms each
            side_night_ahead(&fa.ni, 2);
        } else if (page != PG_SKY && !air) {
            side_sky_ahead(&fa.sk, 2);
        }
    } while (!RADAR_WEB);
}

/* the ui task waits a tick for the others. the page has no tasks: the side's pass is made here while it waits */
static void others_turn(void)
{
#if RADAR_WEB
    side_task(NULL);
#endif
    vTaskDelay(1);
}

/* --- the tiles: the fetch task's --- */
static uint32_t s_get_id, s_get_at;    // the ask they are fetched for, and when the last ones were given to the map
static int      s_get_told;            // how many

static void tiles_came(int got)
{
    s_get_told = got;
    s_get_at = (uint32_t)(esp_timer_get_time() / 1000);
    s_tiles_kept = 1;
    s_came++;
}

/* before each tile: on slow WiFi one takes a second. those of a range left already are not fetched to the end, the next one
 * waited for them, and what has come is on the map every two seconds, not all of it at the end (the 7", 2026-12-28) */
static int tiles_next(int got)
{
    if (s_ask.id != s_get_id) {
        return 0;
    }
    if (got > s_get_told && (uint32_t)(esp_timer_get_time() / 1000) - s_get_at >= 2000u) {
        tiles_came(got);
    }
    return 1;
}

static int tiles_round(int most, int refused)          // 1: another place was asked for meanwhile
{
    static uint32_t tried, tried_at;                   // a round that did not bring them all: again 15 s on
    static tile_id_t t[TILES_MOST], bad[4];
    s_refused = refused;
    portENTER_CRITICAL(&s_ask_mux);
    const ask_t a = s_ask;
    const int nb = s_nbad;
    memcpy(bad, s_bad, sizeof bad);
    s_nbad = 0;
    portEXIT_CRITICAL(&s_ask_mux);
    if ((s_on && paged()) || refused || !a.z) {
        return 0;
    }
    for (int k = 0; k < nb; k++) {
        ESP_LOGW(TAG, "a kept tile not readable: dropped, asked for again");
        tiles_drop(&bad[k]);
    }
    const uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
    const int n = tiles_of(&a, t);
    int miss = 0;
    for (int k = 0; k < n; k++) {
        if (!tiles_have(&t[k])) {
            t[miss++] = t[k];
        }
    }
    // the page's tiles come while it fetches them and the next round takes them (web/tube_web.c): there it waits for no round
    if (!miss || !net_up() || (!RADAR_WEB && tried == a.id && now - tried_at < 15000u)) {
        return 0;
    }
    miss = miss < most ? miss : most;
    s_get_id = a.id;
    s_get_at = now;
    s_get_told = 0;
    const int got = tiles_fetch(t, miss, tiles_next);
    const int left = s_ask.id != a.id;
    if (got > s_get_told && !left) {
        tiles_came(got);
    }
    tried = got < miss ? a.id : 0;
    tried_at = (uint32_t)(esp_timer_get_time() / 1000);
    ESP_LOGI(TAG, "zoom %d: %d of the %d tiles asked for came, %d kept before%s", a.z, got, miss, n - miss, left ? ", another range asked for" : "");
    return left;
}

void tube_tiles(int most, int refused)
{
    for (int k = 0; k < 4 && tiles_round(most, refused); k++) {    // a knob turned on and on does not hold the planes back for good
    }
}

// the place and the zoom as they are now asked for, and what is kept of them looked at
static int ask_tiles(int z, double wx, double wy)      // 1: some are not there yet
{
    static tile_id_t t[TILES_MOST];
    portENTER_CRITICAL(&s_ask_mux);
    s_ask.id++;
    s_ask.z = z;
    s_ask.wx = wx;
    s_ask.wy = wy;
    const ask_t a = s_ask;
    portEXIT_CRITICAL(&s_ask_mux);
    const int n = tiles_of(&a, t);
    int have = 0;
    for (int k = 0; k < n; k++) {
        have += tiles_have(&t[k]);
    }
    s_tiles_kept = have > 0;
    return have < n;
}

/* --- its memory --- */
#define CACHE_LINE 64
#define UP64(n) (((size_t)(n) + CACHE_LINE - 1) & ~(size_t)(CACHE_LINE - 1))

static uint16_t *s_third;              // the panel's third frame
static scpx_t   *s_scpx;
static void     *s_page_room;
static int arena_take(void)            // the moving layer's: the pictures' big pieces
{
    uint8_t *at = ovl_lend();
    if (!at) {
        return 0;
    }
    credit_find();
    if (paged()) {
        s_third = (uint16_t *)at;
        s_out = (uint16_t *)(at + UP64(PW * PH * 2));
        s_pan = s_out + SIDE_X;
        s_page_room = at + 2 * UP64(PW * PH * 2);
        s_tabpx = (uint32_t *)(void *)((uint8_t *)s_page_room + UP64(page_room()));
        s_tab_made = -1;
        if (2 * UP64(PW * PH * 2) + UP64(page_room()) + UP64(TAB_W * TAB_H * sizeof *s_tabpx) <= OVL_ARENA) {
            return 1;
        }
        ESP_LOGE(TAG, "the page wants %u bytes: more than the layer has", (unsigned)page_room());
        ovl_back();
        return 0;
    }
    uint32_t *lpx;
    uint16_t *spr;
#define PIECE(p, n) (p) = (void *)at, at += UP64(n)
    PIECE(s_third, PW * PH * 2);
    PIECE(s_out, PW * PH * 2);
    PIECE(s_e, EW * EH);
    PIECE(lpx, (NPL + 3) * LPX * sizeof *lpx);
    PIECE(spr, NPL * SPR_W * SPR_W * sizeof *spr);
    if (s_map) {                                       // MAP: its ground, all of the map, and its roads' glow in the lens's room; the
        uint8_t *const room = at;                      // ground as the glass stands in the left of s_out's rows, which MAP leaves unused
        PIECE(s_dm, DMM_SIZE);
        PIECE(s_glow, MAP_GLOW);
        s_mg = (uint8_t *)(void *)s_out;
        s_dm2 = s_dm;
        s_lens = s_src = s_src2 = s_nd = NULL;
        at = room + 2 * UP64(DM_SIZE) + UP64(LW * LW) + 2 * UP64(CELLS * CELLS) + UP64(NB * NB);
        _Static_assert(UP64(DMM_SIZE) + UP64(MAP_GLOW) <= 2 * UP64(DM_SIZE) + UP64(LW * LW) + 2 * UP64(CELLS * CELLS) + UP64(NB * NB),
                       "MAP's ground is in the lens's room");
    } else {
        PIECE(s_dm, DM_SIZE);
        PIECE(s_dm2, DM_SIZE);
        PIECE(s_lens, LW * LW);
        PIECE(s_src, CELLS * CELLS);
        PIECE(s_src2, CELLS * CELLS);
        PIECE(s_nd, NB * NB);
        s_mg = s_glow = NULL;
    }
    PIECE(s_lcov, LBW * LBH);
    PIECE(s_lit, MAX_LIT * sizeof *s_lit);
    PIECE(s_tx, MAX_TX * sizeof *s_tx);
    PIECE(s_led, MAX_LED * sizeof *s_led);
    PIECE(s_scpx, 4 * MAX_SC * sizeof *s_scpx);
    PIECE(s_tabpx, TAB_W * TAB_H * sizeof *s_tabpx);
#undef PIECE
    _Static_assert(2 * UP64(PW * PH * 2) + UP64(EW * EH) + UP64((NPL + 3) * LPX * sizeof *lpx) + UP64(NPL * SPR_W * SPR_W * sizeof *spr) + 2 * UP64(DM_SIZE) + UP64(LW * LW) + 2 * UP64(CELLS * CELLS) + UP64(NB * NB) +
                   UP64(LBW * LBH) + UP64(MAX_LIT * sizeof *s_lit) + UP64(MAX_TX * sizeof *s_tx) + UP64(MAX_LED * sizeof *s_led) +
                   UP64(4 * MAX_SC * sizeof *s_scpx) + UP64(TAB_W * TAB_H * sizeof *s_tabpx) <= OVL_ARENA, "more than the layer has");
    s_tab_made = -1;
    s_pan = s_out + SIDE_X;
    for (int k = 0; k < 4; k++) {
        s_sc[k].px = s_scpx + k * MAX_SC;
    }
    for (int k = 0; k < NPL; k++) {
        s_pl[k].lpx = lpx + k * LPX;
        s_pl[k].spr = spr + k * SPR_W * SPR_W;
    }
    memset(spr, 0, NPL * SPR_W * SPR_W * sizeof *spr);
    for (int k = 0; k < 3; k++) {
        s_ringlab[k].lpx = lpx + (NPL + k) * LPX;
    }
    return 1;
}

/* the side's own room, from the PSRAM's heap while the tube has the screen: the other pages have it after */
#define HEAPS 2
static void *s_heap[HEAPS];
static uint32_t s_short_at;            // since when there was no memory for the tube, 0: there was
/* what every node and every row asks for: in the internal RAM, as long as that leaves the WiFi enough. out of the PSRAM,
 * which the panel reads too, the tables cost each core 1.5 ms a picture */
#define FASTS 4
#define FAST_LEAVES (24u * 1024u)
static void *s_fast[FASTS];
static void heap_give(void)
{
    side_begin(NULL, NULL);
    for (int k = 0; k < HEAPS; k++) {
        free(s_heap[k]);
        s_heap[k] = NULL;
    }
    for (int k = 0; k < FASTS; k++) {
        free(s_fast[k]);
        s_fast[k] = NULL;
    }
}

static int heap_take(void)
{
    bigdesk_thumb_give();                              // enter: the background is not being drawn, and the pages are this task's
    static const size_t BYTES[HEAPS] = { SIDE_ROOM, SIDE_SIX_ROOM };
    static const size_t FAST[FASTS] = { sizeof(strip_t), sizeof(strip_t), NB * AN_N * 2, NEARN * NEARN * 2 + 2 * (PH + 1) * sizeof(uint16_t) + 2 * PH * sizeof(int16_t) +
                                        MAX_BLIPS * sizeof(blip_t) + GRAIN_N + NB };
    for (int k = 0; k < HEAPS; k++) {
        s_heap[k] = heap_caps_malloc(BYTES[k], MALLOC_CAP_SPIRAM);
        if (!s_heap[k]) {
            if (!s_short_at) {                         // said once, not at each of the tries after it
                ESP_LOGW(TAG, "no memory for the tube yet: %u bytes wanted, %u free, %u in one piece", (unsigned)BYTES[k],
                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
            }
            heap_give();
            return 0;
        }
    }
    if (paged()) {                                     // a page has no lens
        side_begin(s_heap[0], s_heap[1]);
        return 1;
    }
    for (int k = 0; k < FASTS; k++) {
        const int strip = k < 2, room = strip || heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > FAST[k] + FAST_LEAVES;
        s_fast[k] = room ? heap_caps_calloc(1, FAST[k], strip ? MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA : MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : NULL;
        if (!s_fast[k] && !strip) {
            s_fast[k] = heap_caps_calloc(1, FAST[k], MALLOC_CAP_SPIRAM);
        }
        if (!s_fast[k]) {
            if (!s_short_at) {                         // the strips are the RAM's, the tables the PSRAM's when the RAM is short
                ESP_LOGE(TAG, "no memory for the lens's %s: %u bytes wanted, RAM %u free, %u in one piece, PSRAM %u, %u", strip ? "rows" : "tables", (unsigned)FAST[k],
                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                         (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
            }
            heap_give();
            return 0;
        }
    }
    s_strip[0] = s_fast[0];
    s_strip[1] = s_fast[1];
    s_an = s_fast[2];
    s_blip = s_fast[3];                                // the widest first: each lies on its own width
    s_near = (uint16_t *)(s_blip + MAX_BLIPS);
    s_lit0 = s_near + NEARN * NEARN;
    s_tx0 = s_lit0 + PH + 1;
    s_xa = (int16_t *)(s_tx0 + PH + 1);
    s_xb = s_xa + PH;
    s_grain = (uint8_t *)(s_xb + PH);
    side_begin(s_heap[0], s_heap[1]);
    for (int k = 0; k < 4; k++) {
        s_sc[k].n = 0;
        s_sc[k].gen = -1;
    }
    return 1;
}

/* --- the pictures, one after another --- */
static int      s_have;                // its tasks are there
static int      s_broken;              // the desk stays (back_home): 1 the tube cannot be here at all, 2 its memory did not come, till the desk is up
static int      s_remake, s_rebuild, s_refade;
static uint32_t s_beam;                // the beam: turns << 16 | its bearing
static uint32_t s_due_prev;            // the panel frame the last picture is first shown in
static uint32_t s_left_at[NFB];        // the panel frame from which a frame is free again
static int      s_left_prev;           // the frame shown before the one shown now
static uint32_t s_held = 1, s_calm, s_lates, s_seen;   // the panel frames a picture: as few as come in time
static uint32_t s_ema;                 // the slower core's time, smoothed
static uint32_t s_settle;              // pictures after a start or a new map: their lateness not held against the pace
static int      s_at_up = -1;          // cfg.up as it was seen last
static int      s_ground;              // there is a map to show here
static struct { uint32_t n, late, us0, us1, most, plan, plan_most, maps, labels; int64_t from; } s_log;

static void side_paint(int f)          // the frame has none of the side
{
    for (int c = 0; c < SIDE_CELLS; c++) {
        s_side_has[f][c] = (uint16_t)(s_side_new[c] - 1);
    }
}

static void frame_paint(int f)         // the still picture over whatever the frame has: MAP has none, it draws all of its width
{
    for (int y = 0; y < PH && !s_map; y++) {
        frame_run(s_buf[f], y * PW, s_out + y * PW, s_side_out ? LEFT_W : PW, s_turned);    // the lens's outside on all of it, the side away
    }
    if (!s_map) {
        disp_tube_written(s_buf[f], PW * PH * 2);
    }
    s_scale[f] = -1;
    for (int k = 0; k < NPL; k++) {
        s_pl[k].dot[f] = 0;
    }
    if (s_side_out) {                                  // away: the picture has its place
        side_paint(f);
    }
    s_raw[f] = 0;
}

static void tab_make(int on)           // the tab in the look's colours
{
    const side_env_t e = { .col = (const uint16_t (*)[1024])s_col, .hue = s_look.digital ? (const uint8_t (*)[3])s_hue : NULL, .k = s_dim };
    side_tab(&e, s_tabpx, TAB_W, TAB_H, TAB_X(1), TAB_Y, on);
    s_tab_made = on;
    s_tab_no++;
}

static void lost_take(const ui_t *u, uint32_t now)     // between two pictures: is there a WiFi
{
    const uint32_t t = now | 1u;                       // both times by it: s_lost_at is never 0 then, and never ahead of the other
    if (u->net.wifi || !u->net.configured) {
        s_lost_at = 0;
    } else if (!s_lost_at) {
        s_lost_at = t;
    }
    const int lost = s_lost_at && t - s_lost_at >= LOST_MS;
    if (lost != s_lost) {
        s_lost = lost;
        s_facts_due = s_relabel = 1;                   // the corner's word; the planes behind are written with the labels
        for (int k = 0; k < NFB; k++) {
            s_raw[k] = 1;
        }
    }
    if (s_lost && s_plate_k != (int)gfx_k) {
        s_plate_k = (int)gfx_k;
        side_plate(s_plate, PLATE_W, PLATE_H, "NO WIFI", s_plate_k);
    }
}

static void plate_put(int f)           // over the picture, both cores done with it
{
    if (!s_lost) {
        return;
    }
#if !RADAR_WEB
    for (int c = 0; c < 2 && !paged(); c++) {
        strip_wait(s_strip[c]);
    }
#endif
    const int x = (s_cx - PLATE_W / 2) & ~31;
    for (int y = 0; y < PLATE_H; y++) {
        run_to(s_buf[f], (PLATE_Y + y) * PW + x, s_plate + y * PLATE_W, PLATE_W);
    }
}

static void look_take(void)            // what a key asked for: the look, the colour, the speed
{
    if (s_apply || s_colour_want >= 0) {
        s_dim = (int)gfx_k;                            // the picture darker or lighter: the colours made by it, as another colour is
    }
    if (s_apply) {
        s_preset = s_apply;
        s_apply = 0;
        for (int k = 0; k < NPL; k++) {
            s_pl[k].made = 0;                          // the labels' letters are the look's
        }
        for (int k = 0; k < 3; k++) {
            s_ringlab[k].made = 0;
        }
        s_look = TUBES[s_map ? 1 : s_preset - 1];      // MAP's is the digital one, steady and sharp; the radar's stays
        s_look.colour = s_colour;
        s_look.labels = s_show_labels;
        s_look.turn_ms = SWEEP_MS[s_sweep];
        s_remake = s_rebuild = 1;
    }
    if (s_colour_want >= 0) {
        s_look.colour = s_colour = s_colour_want;
        s_colour_want = -1;
        s_remake = s_rebuild = 1;
    }
    if (s_sweep_want >= 0) {                           // the beam's pace and the fade table: no map made again
        s_sweep = s_sweep_want;
        s_sweep_want = -1;
        s_look.turn_ms = SWEEP_MS[s_sweep];
        s_refade = 1;
    }
    if (s_remake) {
        make_luts();
        s_side_gen++;
        s_tab_made = -1;
    } else if (s_refade) {
        make_fade();
    }
    s_remake = s_refade = 0;
    frame_luts();
    for (int k = 0; k < 3; k++) {
        const uint8_t *q = s_hue[k];
        const int dim = s_lost;                        // half as bright
        const uint32_t c = (uint32_t)((q[0] >> (3 + dim)) << 11 | (q[1] >> (2 + dim)) << 5 | q[2] >> (3 + dim));
        s_dig_col[k] = (c | c << 16) & 0x07E0F81F;
    }
}

static void mode_take(const ui_t *u)   // the planes, or the ships: nothing of the others stays
{
    s_sea = u->sea_on != 0;
    s_kind = s_sea ? ON_SHIPS : ON_PLANES;
    for (int k = 0; k < NPL; k++) {
        place_free(&s_pl[k]);
    }
    for (int k = 0; k < NGH; k++) {
        s_gh[k].id = 0;
        s_gh[k].idx = -1;
        s_gh[k].in = s_gh[k].made = 0;
    }
    s_facts_due = 1;
    s_relabel = 1;
}

static void place_take(const ui_t *u)  // the middle, the range and the turn as the settings have them now
{
    float lat, lon;
    middle_of(u, &lat, &lon);
    if (lat != s_at_lat || lon != s_at_lon) {          // another home: nothing of the old one stays
        s_at_lat = lat;
        s_at_lon = lon;
        for (int k = 0; k < NPL; k++) {
            place_free(&s_pl[k]);
        }
        if (s_making != 1) {
            ground_none();
            s_z = 0;
        } else {
            s_at_lat = 999.0f;                         // the makers are at it: at the next picture
        }
    }
    if (s_unit != unit_km(seen_unit(u))) {             // MILES, KM: the rings at whole ones of those
        s_unit = unit_km(seen_unit(u));
        s_unit_word = unit_name(seen_unit(u));
        s_rebuild = 1;
    }
    const int z = zoom_for(u);
    if (z != s_z && s_at_lat < 900.0f) {               // another range: the planes where they are, in its pixels
        const float was = s_kmpx;
        const int first = !s_z;
        place_at(z);
        ask_tiles(s_z, s_wx, s_wy);
        s_map_k = s_made.z ? s_kmpx / s_made.kmpx : 1.0f;
        const float k1 = first ? 1.0f : was / s_kmpx;
        for (int k = 0; k < NPL; k++) {
            tplane_t *p = &s_pl[k];
            p->x *= k1;
            p->y *= k1;
            for (int h = 0; h < p->nh; h++) {
                p->mx[h] *= k1;
                p->my[h] *= k1;
            }
        }
        s_rebuild = 1;
    }
    if (u->cfg.up != s_at_up && !s_turning) {
        s_at_up = u->cfg.up;
        s_up_want = (uint16_t)(s_at_up * 65536 / 360);
    }
    const int ground = u->cfg.map && !s_refused;
    if (ground != s_ground && s_making != 1) {
        s_ground = ground;
        if (!ground) {
            ground_none();
        }
    }
}

/* the pace. each picture is shown for the same number of panel frames, and the beam goes on by just that time: it steps
 * evenly. a picture is given to the panel early in the panel frame before its own, so it is not sent a frame late */
static void pace_free(int f)           // till the panel is done with this frame
{
    while ((int32_t)(disp_tube_frames() - s_left_at[f]) < 0) {
        vTaskDelay(1);
    }
}

static uint32_t pace_due(uint32_t every)               // the panel frame the next picture is first shown in
{
    const uint32_t due = s_due_prev + every;
    return (int32_t)(due - (disp_tube_frames() + 1)) < 0 ? disp_tube_frames() + every : due;       // too late for it already
}

static void pace_show(int f, uint32_t due)             // the picture in f is ready
{
    const uint32_t PANEL_US = disp_frame_us();
    while ((int32_t)(disp_tube_frames() - (due - 1)) < 0) {        // the panel frame before its own has begun
        vTaskDelay(1);
    }
    if ((int32_t)(disp_tube_frames() - due) >= 0) {
        s_log.late++;
        s_lates += s_settle ? 0 : 1;
    }
    s_settle -= s_settle ? 1 : 0;
    disp_tube_show(f + 1);                             // from the next panel frame on
    s_left_at[s_shown] = disp_tube_frames() + 1;       // the one shown till now: free once this one shows, late or not
    s_shown = f;
    s_due_prev = due;
    s_back = 3 - f - s_left_prev;                      // neither the one just given nor the one before it
    s_left_prev = f;
    /* a few late pictures: one panel frame more for each. none late for a while, and the drawing done in time for one
     * less: one less. a late picture shows a frame after the beam it was drawn for, the beam stumbles */
    const uint32_t slow = s_core_us[0] > s_core_us[1] ? s_core_us[0] : s_core_us[1];
    s_ema = s_ema ? s_ema + (uint32_t)((int32_t)(slow - s_ema) / 16) : slow;
    if (++s_seen >= 64) {
        s_seen = 0;
        s_lates = 0;
    }
    if (s_lates >= 3 && s_held < 4) {
        s_held++;
        s_lates = s_calm = s_seen = 0;
    } else if (s_lates) {
        s_calm = 0;
    } else if (s_held > 1 && ++s_calm > 256 && s_ema + 300 < (s_held - 1) * PANEL_US) {
        s_held--;
        s_calm = 0;
    }
    s_frame_no++;
    s_log.n++;
    s_log.us0 += s_core_us[0];
    s_log.us1 += s_core_us[1];
    s_log.most = slow > s_log.most ? slow : s_log.most;
}

static void log_plan(uint32_t us)      // the ui task's own work before a picture
{
    s_log.plan += us;
    s_log.plan_most = us > s_log.plan_most ? us : s_log.plan_most;
}

static void picture(ui_t *u, uint32_t now_ms)
{
    const uint32_t PANEL_US = disp_frame_us();
    const int f = s_back;
    pace_free(f);
    const int64_t t0 = esp_timer_get_time();
    look_take();
    if (s_tab_on && s_tab_made != (s_pressed == K_TAB)) {
        tab_make(s_pressed == K_TAB);
        if (!s_map) {                                  // the lens's is in its outside: those rows painted again, the scale over them
            out_rows(TAB_Y, TAB_Y + TAB_H);
            for (int k = 0; k < NFB; k++) {
                if (s_scale[k] >= 0 && !s_raw[k]) {
                    scale_put(k, s_scale[k], TAB_Y, TAB_Y + TAB_H, 1);
                }
            }
        }
    }
    place_take(u);
    if (s_rebuild) {
        s_rebuild = 0;
        scene_make();
        s_settle = 16;                                 // the caches cold, the first pictures after it come late
        turn_to(s_up, s_beam);
    }
    if (s_making == 2) {
        make_take();
        s_settle = 16;
        s_log.maps++;
    }
    s_classic = u->cfg.look == LOOK_CLASSIC;           // MAP's map made again in its colours
    const made_t want = made_want();
    if (!s_making && s_ground && map_there(s_at_lat, s_at_lon) && memcmp(&want, &s_made, sizeof want)) {
        s_out_take = OUT_N;                            // its echo is about to change: painted when the map is taken
        s_mk_alone = 0;
        make_begin(&want, s_at_lat, s_at_lon);
        s_settle = 16;
    }
    if (s_map) {                                       // MAP's ground in this picture: as it is, its own anew, or as it was turned
        const int own = !s_making && !memcmp(&want, &s_made, sizeof want);
        const int moved = s_mg_up != s_up || s_mg_kmpx != s_kmpx || s_mg_cx != s_cx || s_mg_w != s_mw;
        s_mg_mode = own && (s_mg_old || moved) ? 1 : s_mg_kmpx > 0.0f && moved ? 2 : 0;
    }
    // while a map is made each picture stays two panel frames: the makers get the time between
    const uint32_t every = (s_making || s_paging) && s_held < 2 ? 2 : s_held;
    const uint32_t due = pace_due(every), on = due - s_due_prev;
    const float dt = (float)on * (float)PANEL_US / 1e6f;
    const uint32_t bprev = s_beam;
    s_beam += (uint32_t)((double)on * PANEL_US * 65536.0 / ((double)s_look.turn_ms * 1000.0));
    const int away = (int16_t)(s_up_want - s_up);
    if (away && (s_frame_no & 1)) {                    // every other picture: after the finger, softly
        turn_to((uint16_t)(s_up + (abs(away) < 48 ? away : away * 5 / 8)), bprev);
        s_settle = s_settle < 3 ? 3 : s_settle;        // a late picture or two while it turns does not slow it after
    } else if (!away && !s_turning && s_out_up != s_up && !s_making) {
        s_out_up = s_up;                               // it stands: the outside after it
        s_out_take = s_map ? OUT_N : 0;
    }
    if (s_fine_due && !away && !s_turning && s_map_k == 1.0f) {
        s_fine_due = 0;
        s_fine_take = (s_map ? s_up % 16384u : s_up) && s_look.digital && s_made.map != 2 ? 0 : FINE_NM;   // MAP turned a quarter: the
                                                       // same pixels; CLASSIC's are kinds, none between two
    }
    if (s_raw[f]) {
        frame_paint(f);
        s_settle = s_settle < 3 ? 3 : s_settle;
    }
    const int out0 = s_out_take;
    if (!(s_frame_no & 7) || !in_lens() || s_resync) {
        s_resync = 0;
        planes_sync(u, now_ms);
    }
    if (!(s_frame_no & 7)) {
        ghosts_sync(u, now_ms);
    }
    const int64_t t1 = esp_timer_get_time();
    planes_step(u, now_ms + 2 * PANEL_US / 1000, dt, bprev, s_beam);
    darts_make(s_beam);
    s_log.labels = (uint32_t)(esp_timer_get_time() - t1) > s_log.labels ? (uint32_t)(esp_timer_get_time() - t1) : s_log.labels;
    facts_make(u, now_ms);
    s_babs = s_beam;
    s_step = s_beam - bprev;
    __atomic_store_n(&s_take, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&s_side_take, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&s_scale_job, 1, __ATOMIC_RELAXED);
    const int64_t t2 = esp_timer_get_time();
    s_spare_until = t2 + (int64_t)on * PANEL_US - 4000;
#if RADAR_WEB
    share(0);
    share(1);                                          // the page has one core: core 1's share after this one's
#else
    xSemaphoreGive(s_go);
    share(0);
    xSemaphoreTake(s_done, portMAX_DELAY);
#endif
    s_nd_old = 0;
    if (s_map && s_mg_mode == 1) {                     // s_mg is the ground as the glass stands now
        s_mg_old = 0;
        s_mg_up = s_up;
        s_mg_kmpx = s_kmpx;
        s_mg_cx = s_cx;
        s_mg_w = s_mw;
        s_fine_due = 1;
    }
    if (out0 < OUT_N) {                                // rows of the outside painted: the scale again over them
        s_out_take = s_out_take > OUT_N ? OUT_N : s_out_take;
        for (int k = 0; k < NFB; k++) {
            if (s_scale[k] >= 0 && !s_raw[k]) {
                scale_put(k, s_scale[k], out0 * OUT_ROWS, s_out_take * OUT_ROWS, 1);
            }
        }
    }
    planes_outside(f);
    plate_put(f);
    pace_show(f, due);
    log_plan((uint32_t)(t2 - t0));
}

/* --- a page in the lens's place (tube_page.h) --- */
/* a page's side out or away as the window keeps it: away, the left goes to the glass's middle (page_place), the dark round it,
 * and the side's task lets go (side_task). SKY's dome is turned round the lens's place, s_cx */
static void page_follow(void)
{
    const int out = !(s_tab_on && (s_set.away & away_bit()));
    if (out == s_side_out) {
        return;
    }
    s_side_out = out;
    lens_middle();
    page_place(out ? 0 : PAGE_XA);
    for (int k = 0; k < NFB; k++) {
        s_raw[k] = 1;
    }
    s_facts_due = 1;
    s_settle = s_settle < 8 ? 8 : s_settle;
    ESP_LOGI(TAG, "the side %s, the page at %d", out ? "out" : "away", out ? 0 : PAGE_XA);
}

static void page_go(ui_t *u, uint32_t now_ms)          // the makers have none: what they made is taken, the next one begun
{
    if (page_take() && !s_side_out) {                  // the first in other colours: the dark round it in them too
        for (int k = 0; k < NFB; k++) {
            s_bare[k] = 1;
        }
    }
    if (s_apply || s_colour_want >= 0) {               // their colours and the strips' room: only between two rounds
        look_take();
        left_look((const uint16_t (*)[1024])s_col, DIG[s_look.colour].ramp, s_look.colour, s_look.digital, s_dim);
        left_dark(s_dark);
        page_look();
    }
    if (page_due(u, now_ms) && page_round(u, now_ms)) {             // SKY's may be as it was: then nobody is woken
        makers_go();
    }
}

static void page_picture(ui_t *u, uint32_t now_ms)
{
    const int f = s_back;
    pace_free(f);
    const int64_t t0 = esp_timer_get_time();
    page_follow();
    if (!page_busy()) {
        page_go(u, now_ms);
    }
    if (s_tab_on && s_tab_made != (s_pressed == K_TAB)) {          // in the look's colours, lit while pressed: on each frame again
        tab_make(s_pressed == K_TAB);
    }
    const uint32_t due = pace_due(s_paging && s_held < 2 ? 2 : s_held);
    if (s_raw[f]) {
        page_paint(f);
        if (s_side_out) {
            side_paint(f);
        }
        s_bare[f] = !s_side_out;
        s_raw[f] = 0;
        s_settle = s_settle < 3 ? 3 : s_settle;
    }
    if (page_moves(u, now_ms + 2 * disp_frame_us() / 1000)) {
        s_settle = s_settle < 3 ? 3 : s_settle;        // SKY all moved (its step, a finger): its three frames come late, not held against the pace
    }
    page_facts(u, now_ms);
    __atomic_store_n(&s_side_take, 0, __ATOMIC_RELAXED);
    const int64_t t1 = esp_timer_get_time();
#if RADAR_WEB
    page_share(0);
    page_share(1);                                     // core 1's after it, as in picture
#else
    xSemaphoreGive(s_go);
    page_share(0);
    xSemaphoreTake(s_done, portMAX_DELAY);
#endif
    s_bare[f] = 0;
    s_tab_has[f] = s_tab_no;
    plate_put(f);
    pace_show(f, due);
    log_plan((uint32_t)(t1 - t0));
}

/* the settings kept, or as they come: a tube's own look, amber, a turn in 4 s, all of it written on */
static void set_load(void)
{
    static int done;
    if (done) {
        return;
    }
    done = 1;
    if (!store_load_tube(&s_set) || s_set.look > 2 || s_set.colour >= COLOURS || s_set.speed > 2 || s_set.page >= PAGES || s_set.behind > 2 ||
        s_set.page_wx >= PAGES || s_set.page_air >= PAGES || s_set.page_sky >= PAGES || s_set.sky_show > 7) {
        s_set = (tube_set_t){ TUBE_SET_VERSION, 0, AMBER, 1, 1, 1, 1, PG_PLANE, 1, PG_PLANE, PG_PLANE, PG_PLANE, 7, 0 };
    }
    s_set.away &= AWAY_ALL;
    s_behind = s_set.behind;
    s_sky_show = s_set.sky_show;
    s_apply = s_set.look + 1;
    s_colour = s_set.colour;
    s_show_labels = s_set.labels;
    s_show_lines = s_set.lines;
    s_show_rings = s_set.rings;
    s_sweep = s_set.speed;
}

void tube_own(const ui_t *u, tube_own_t *o)
{
    set_load();
    set_note();
    if (s_on) {                                        // off the glass s_page is still the last window's
        *page_kept() = (uint8_t)s_page;
    }
    *o = (tube_own_t){ s_set, u->dome_up, u->map_ships, u->map_light };
}

// v, or what it was when there is none of that
static uint8_t own_fits(uint8_t v, uint8_t most, uint8_t was) { return v <= most ? v : was; }

int tube_own_go(ui_t *u, const tube_own_t *asked, uint32_t t)
{
    tube_own_t was, own = *asked;
    tube_own(u, &was);
    own.set.look = own_fits(own.set.look, 2, was.set.look);
    own.set.speed = own_fits(own.set.speed, 2, was.set.speed);
    own.set.behind = own_fits(own.set.behind, 2, was.set.behind);
    own.set.sky_show = own_fits(own.set.sky_show, 7, was.set.sky_show);
    own.set.away = own_fits(own.set.away, AWAY_ALL, was.set.away);
    own.set.page = own_fits(own.set.page, PAGES - 1, was.set.page);
    own.set.page_wx = own_fits(own.set.page_wx, PAGES - 1, was.set.page_wx);
    own.set.page_air = own_fits(own.set.page_air, PAGES - 1, was.set.page_air);
    own.set.page_sky = own_fits(own.set.page_sky, PAGES - 1, was.set.page_sky);
    if (own.dome_up < 0 || own.dome_up > 359) {
        own.dome_up = was.dome_up;
    }
    const tube_own_t *o = &own;
    const tube_set_t *s = &own.set;
    if (!tube_own_differ(&was, o)) {
        return 0;
    }
    if (s->look != was.set.look) {
        s_apply = s->look + 1;
        s_preset = s_on ? s_preset : s_apply;          // off the glass: the next window opens with it
    }
    s_look.labels = s_show_labels = s->labels != 0;
    s_show_lines = s->lines != 0;
    s_show_rings = s->rings != 0;
    s_sweep_want = s->speed != was.set.speed ? s->speed : s_sweep_want;
    s_behind = s->behind;
    s_sky_show = s->sky_show;
    if (s_on && (s->away & ~was.set.away & away_bit()) && !paged() && (s_sea ? u->sea_sel : u->sel)) {
        pick(u, -1);                                   // the side goes away: the one picked with it, as the tab has it
    }
    s_set.away = s->away;
    s_set.page = s->page;
    s_set.page_wx = s->page_wx;
    s_set.page_air = s->page_air;
    s_set.page_sky = s->page_sky;
    if (s_page != *page_kept()) {                      // the page on the glass: out of SET to it, as its key does
        s_page = *page_kept();
        s_side_set = 0;
    }
    u->dome_up = o->dome_up;
    if (s_on && s_kind == ON_SKY) {
        skyleft_show(s_sky_show);
        skyleft_turn(0, (float)u->dome_up);
    }
    const int ships = o->map_ships != 0, asks = ships != was.map_ships && (u->cfg.look == LOOK_MAP || u->cfg.look == LOOK_CLASSIC);
    u->map_light = o->map_light != 0;                  // on MAP itself the look says it
    u->map_ships = (uint8_t)ships;
    if (asks) {                                        // MAP is up: the others on it, the one picked goes with what it was one of
        u->sea_on = (uint8_t)ships;
        u->sel = 0;
        u->sea_sel = 0;
    }
    s_relabel = 1;
    s_facts_due = 1;
    if (memcmp(s, &was.set, sizeof *s)) {
        set_changed(t);
    }
    return asks;
}

int tube_own_differ(const tube_own_t *a, const tube_own_t *b)
{
    const tube_set_t *p = &a->set, *q = &b->set;
    tube_own_t c = *b;
    c.set.page = p->page;
    c.set.page_wx = p->page_wx;
    c.set.page_air = p->page_air;
    c.set.page_sky = p->page_sky;
    c.set.colour = p->colour;                          // the board's own (theme), no window's
    return (p->page != q->page || p->page_wx != q->page_wx || p->page_air != q->page_air || p->page_sky != q->page_sky ? TUBE_PAGES : 0) |
           (memcmp(&c, a, sizeof c) ? TUBE_REST : 0);
}

int tube_own_json(const tube_own_t *o, char *b, size_t room)
{
    const tube_set_t *s = &o->set;
    return snprintf(b, room, ",\"tube_look\":%d,\"tube_labels\":%d,\"tube_lines\":%d,\"tube_rings\":%d,\"tube_beam\":%d,\"tube_behind\":%d,"
                             "\"tube_away\":%d,\"sky_show\":%d,\"dome_up\":%d,\"map_ships\":%d,\"map_light\":%d",
                    s->look, s->labels, s->lines, s->rings, s->speed, s->behind, s->away, s->sky_show, o->dome_up, o->map_ships, o->map_light);
}

void tube_begin(void *a, size_t na, void *b, size_t nb)
{
    _Static_assert(ROW_W >= LENS_X + RAD && ROW_W >= LENS_XA + RAD - LENS_SX0, "the lens is in the rows, from the strips' first column");
    _Static_assert(UP64(sizeof s_L->col) + PAGE_STRIP <= sizeof(lut_t), "a page's strip behind the lights");
    if (!a || !b || na < sizeof(lut_t) || nb < sizeof(rows_t) || nb < PAGE_STRIP || !esp_ptr_internal(a) || !esp_ptr_internal(b)) {
        ESP_LOGE(TAG, "the strips' buffers do not hold the tables (%u and %u wanted): its apps cannot open", (unsigned)sizeof(lut_t), (unsigned)sizeof(rows_t));
        s_broken = 1;
        return;
    }
    s_cls = heap_caps_malloc(CLS_ROW * SH, MALLOC_CAP_SPIRAM);         // on a word: map.h reads it by them
    if (!s_cls) {
        s_broken = 1;
        return;
    }
    memset(s_cls, M_NONE << 4 | M_NONE, CLS_ROW * SH);
    s_view.w = SW;
    s_view.h = PH;
    for (int y = 0; y < PH; y++) {
        s_view.row[y] = (uint32_t *)(void *)(s_cls + (SCY - PH / 2 + y) * CLS_ROW);
    }
    s_L = a;
    s_rows = b;
    s_L_room = na;
    s_rows_room = nb;
    s_go = xSemaphoreCreateBinary();
    s_done = xSemaphoreCreateBinary();
    s_fa_lock = xSemaphoreCreateMutex();
    s_mk_go[0] = xSemaphoreCreateBinary();
    s_mk_go[1] = xSemaphoreCreateBinary();
    // core 1's drawing: its stack in the internal RAM, taken while there is some in one piece
    if (!s_go || !s_done || !s_fa_lock || !s_mk_go[0] || !s_mk_go[1] || xTaskCreatePinnedToCore(draw_task, "tube", 3584, NULL, 5, NULL, 1) != pdPASS) {
        s_broken = 1;
    }
}

static int tasks_make(void)            // the side's and the map's, below the drawing, their stacks in the PSRAM
{
    if (s_have) {
        return 1;
    }
    s_have = strip_dma() && xTaskCreatePinnedToCoreWithCaps(side_task, "side", 8192, NULL, 2, NULL, tskNO_AFFINITY, MALLOC_CAP_SPIRAM) == pdPASS;
    for (int c = 0; c < 2 && s_have; c++) {
        s_have = xTaskCreatePinnedToCoreWithCaps(make_task, "ground", 8192, (void *)(intptr_t)c, 1, NULL, c, MALLOC_CAP_SPIRAM) == pdPASS;
    }
    return s_have;
}

static void frames_wait(uint32_t n)
{
    const uint32_t from = disp_tube_frames();
    for (int k = 0; k < 200 && disp_tube_frames() - from < n; k++) {
        vTaskDelay(1);
    }
}

/* --- the map while the lens is not on the glass: the desk has it, and the MAP app --- */
static int  tasks_make(void);
static void map_stop(void)             // the makers at it for the desk give it up after the tile they are at
{
    s_mk_stop = 1;
    while (s_making == 1) {
        esp_task_wdt_reset();
        vTaskDelay(1);
    }
    s_mk_stop = 0;
    s_making = 0;
    free(s_mk_room);
    s_mk_room = NULL;
}

static void map_view(void)             // what is there now, for those who read it by core/map.h
{
    s_view.lat = s_cls_lat;
    s_view.lon = s_cls_lon;
    s_view.kpx = s_cls_of.kmpx > 0 ? 1.0f / s_cls_of.kmpx : 0.0f;
    s_view.tiles = __builtin_popcount(s_in_cls) + s_lent;
    s_view.ready = s_cls_whole && s_view.tiles;
}

static void map_keep(const ui_t *u)
{
    static uint32_t asked;
    static float    at_lat, at_lon;
    const int shown = u->view == VIEW_DESK || (u->view == VIEW_MAIN && u->cfg.look != LOOK_WEATHER);
    if (!s_cls || s_making == 1) {
        return;
    }
    if (s_making) {
        s_making = 0;
        free(s_mk_room);
        s_mk_room = NULL;
        ESP_LOGI(TAG, "the map for the desk: %d tiles in %d ms", __builtin_popcount(s_in_cls), (int)((esp_timer_get_time() - s_mk_from) / 1000));
    }
    if (!u->cfg.map || s_refused || !tasks_make()) {
        s_view.ready = 0;
        return;
    }
    map_view();
    if (!shown || u->t_down) {                         // a finger on MAP changes the range all the time
        return;
    }
    float lat, lon;
    ui_ground_middle(u, &lat, &lon);
    made_t w;
    memset(&w, 0, sizeof w);
    w.z = map_zoom_near(lat, u->cfg.range, unit_of(u));
    w.kmpx = place_in(lat, lon, w.z, &w.wx, &w.wy);
    if (!asked || at_lat != lat || at_lon != lon || s_ask.z != w.z || s_ask.id != asked) {        // the lens may have asked for another since
        s_miss = ask_tiles(w.z, w.wx, w.wy);
        asked = s_ask.id;
        at_lat = lat;
        at_lon = lon;
    }
    w.came = s_came;
    const int same = s_cls_of.z == w.z && s_cls_of.wx == w.wx && s_cls_of.wy == w.wy;
    if (!map_there(lat, lon) || (same && s_cls_whole && s_cls_of.came == w.came)) {
        return;
    }
    s_mk_room = heap_caps_malloc(DM_SIZE, MALLOC_CAP_SPIRAM);
    if (s_mk_room) {                                   // else at the next pass
        s_mk_alone = 1;
        make_begin(&w, lat, lon);
    }
}

const map_t *tube_map(void) { return &s_view; }

int tube_map_asks(void)
{
    const int r = s_miss;
    s_miss = 0;
    return r;
}

/* the glass's parts for the side out or away: the left's width, MAP's home, the strips' rows and where they begin */
static void side_lay(int out, int hx)
{
    s_side_out = out;
    s_map_hx = hx;
    s_mw = !out ? PW : MGW;                            // MAP's ground, and how far round the lens planes are taken
    s_sw = s_map && s_mw > STR_W ? PW : STR_W;
    s_sx0 = !s_map && !out ? LENS_SX0 : 0;
    s_sh = s_sw > STR_W ? 2 : STR_H;
    lens_middle();
}

/* between two pictures, the side gone out or away: the rows, the rings, the labels laid out anew, each frame painted again
 * as it comes. MAP's ground stays: the glass's is taken from it anew, or the old one moved while a new one is made. the
 * lens moves, and its outside is painted again: with the side away over the side's picture, so the side's task lets go of
 * that first (side_task); out again the side is drawn anew, from the dark */
static void relay(int out, int hx)
{
    const int lens = !s_map;
    if (lens && out && !s_side_out) {
        for (int y = 0; y < PH; y++) {
            memset(s_pan + y * SIDE_STRIDE, 0, SIDE_W * 2);
        }
    }
    side_lay(out, hx);
    for (int k = 0; k < 300 && lens && !out && !s_side_idle; k++) {
        vTaskDelay(1);
    }
    ESP_LOGI(TAG, "the side %s, home at %d", out ? "out" : "away", s_cx);
    lens_make();
    s_rings_old = 1;
    rings_make();
    s_mg_old = 1;
    s_relabel = 1;
    s_resync = 1;
    s_facts_due = 1;
    for (int f = 0; f < NFB; f++) {
        s_raw[f] = 1;
    }
    if (lens) {
        s_scale_gen++;                                 // the rim where the lens is now
        turn_to(s_up, s_beam);                         // the echoes' places
        out_rows(0, PH);
        s_out_take = OUT_N;
    }
    s_settle = s_settle < 8 ? 8 : s_settle;
}

static int s_hx_due;                   // out for a pick: home to be put where the plane is seen, once the tube knows which it is

static void side_follow(const ui_t *u)  // the side out or away as the window keeps it, out while a plane is picked
{
    const int away = s_tab_on && (s_set.away & away_bit()), picked = s_sea ? u->sea_sel != 0 : u->sel != 0, out = !away || picked;
    int hx = !away ? MAP_X : s_side_out ? s_map_hx : MAP_XA;
    if (out && away && !s_side_out) {
        s_hx_due = s_map;                              // home stays where it was, unless the plane would be under the side
    }
    if (!out || !away) {
        s_hx_due = 0;
    }
    if (s_hx_due && s_sel >= 0 && s_pl[s_sel].idx >= 0) {     // known: a tap's at once, the site's in the picture after
        float x, y;
        to_screen(s_pl[s_sel].x, s_pl[s_sel].y, &x, &y);       // from home as it was with the side away
        const int ax = (int)lroundf(x) + MAP_XA, most = TAB_X(1) - 30;
        hx = ax > most ? MAP_XA - (ax - most) : MAP_XA;
        hx = hx < MGW - DMW / 2 ? MGW - DMW / 2 : hx;  // the left's far end still on the ground
        s_hx_due = 0;
    }
    if (out != s_side_out || (s_map && out && hx != s_map_hx)) {
        relay(out, hx);
    }
}

static void lens_open(ui_t *u, uint32_t now)
{
    memset(s_rows, 0, sizeof *s_rows);
    {                                                  // the side as this window keeps it, out for a plane picked
        const int away = s_tab_on && (s_set.away & away_bit()), picked = (u->sea_on ? u->sea_sel : u->sel) != 0;
        side_lay(!away || picked, away ? MAP_XA : MAP_X);
        s_hx_due = s_map && away && picked;            // that plane seen, not under the side, once the tube knows it
    }
    s_rings_old = 1;
    s_ndlab = s_nled = s_ntx = s_nblip = s_ndart = 0;
    memset(s_tx0, 0, (PH + 1) * sizeof *s_tx0);
    mode_take(u);
    for (int k = 0; k < NPL; k++) {
        memset(s_pl[k].dot, 0, sizeof s_pl[k].dot);
    }
    for (int k = 0; k < 3; k++) {
        s_ringlab[k].made = 0;
    }
    s_at_lat = s_at_lon = 999.0f;                      // home, the range and the turn are taken as another home's
    s_at_up = u->cfg.up;
    s_up = s_up_want = (uint16_t)(s_at_up * 65536 / 360);
    s_ground = u->cfg.map && !s_refused;
    s_sc_at = 0;
    lens_make();
    ground_none();
    look_take();
    place_take(u);
    s_rebuild = 0;
    scene_make();
    turn_to(s_up, s_beam);
    if (!s_map) {                                      // MAP has no outside: all of the left is the map
        tab_make(0);                                   // the tab is on the outside
        out_rows(0, PH);
    }
    s_out_take = OUT_N;
}

static void page_start(ui_t *u, uint32_t now)
{
    s_sea = 0;
    s_sel = s_found = -1;
    s_side_out = !(s_tab_on && (s_set.away & away_bit()));        // the side as this window keeps it
    lens_middle();
    if (s_kind == ON_SKY) {                            // turned as it was left, showing what it showed
        skyleft_open(u);
        skyleft_show(s_sky_show);
    }
    const size_t strip1 = UP64(sizeof s_L->col), bands = UP64(strip1 + PAGE_STRIP);     // what of the lights' room the strip leaves
    page_bands(s_L_room > bands ? (uint8_t *)s_L + bands : NULL, s_L_room > bands ? s_L_room - bands : 0);
    page_open(s_kind, s_page_room, s_buf, (uint32_t *)s_rows, (uint32_t *)((uint8_t *)s_L + strip1), s_turned);
    page_place(s_side_out ? 0 : PAGE_XA);
    page_go(u, now);
}

/* the memory may only be late, held by an answer that is still coming: three tries in 30 ms were not enough, and the radar was
 * the old one till the next start (2026-12-21). now it is asked for again and again, the desk still on the glass, and what
 * did not come is asked for anew the next time an app is opened */
#define WAIT_MOST 6000u
static uint32_t s_late_from;           // the panel's late fills when the log last said them
static int enter(ui_t *u, uint32_t now)
{
    static int first = 1;
    static uint32_t tried;
    const int64_t t0 = esp_timer_get_time();
    s_late_from = disp_tube_late();
    if (!tasks_make()) {
        s_broken = 1;
        ESP_LOGE(TAG, "no tasks for the tube: its apps cannot open");
        return 0;
    }
    if (s_short_at && now - tried < 100u) {
        return 0;
    }
    tried = now;
    map_stop();
    if (!disp_tube_ready() || !heap_take()) {
        if (!s_short_at) {
            s_short_at = now | 1u;
        } else if ((int32_t)(now - s_short_at) > (int32_t)WAIT_MOST) {
            s_broken = 2;
            ESP_LOGE(TAG, "no memory for the tube in %u s: the desk again, asked anew at the next app", (unsigned)(WAIT_MOST / 1000u));
        }
        return 0;
    }
    if (s_short_at) {
        ESP_LOGW(TAG, "the memory came after %u ms", (unsigned)(now - s_short_at));
    }
    s_short_at = 0;
    if (!s_sdf[0]) {
        s_sdf[0] = heap_caps_malloc(SHAPES * SDF_N * SDF_N, MALLOC_CAP_SPIRAM);
        if (!s_sdf[0]) {
            heap_give();
            return 0;
        }
        for (int k = 1; k < SHAPES; k++) {
            s_sdf[k] = s_sdf[0] + k * SDF_N * SDF_N;
        }
        sdf_make();
    }
    if (!arena_take()) {
        heap_give();
        s_broken = 1;
        return 0;
    }
    frames_wait(3);                                    // what the fill had begun with the layer is over
    disp_tube_third(s_third);
    if (first) {
        first = 0;
        set_load();
    } else {
        s_apply = s_apply ? s_apply : s_preset;        // the tables were lent out. one asked for as the last window closed stays
    }
    s_page = *page_kept();
    int turned = 0;
    disp_shown(&turned);
    s_turned = turned;
    memset(s_out, 0, PW * PH * 2);
    s_mk_stop = 0;
    s_turning = s_turn_on = s_down = s_key = 0;
    s_pressed = 0;
    s_side_set = s_set_again == s_kind + 1;            // back from the keyboard SET opened: SET again, on that page
    s_set_page = s_side_set && s_set_page < tube_set_pages(s_kind) ? s_set_page : 0;
    s_set_again = 0;
    for (int f = 0; f < NFB; f++) {
        s_buf[f] = disp_tube_frame(f + 1);
        s_raw[f] = 1;
        s_left_at[f] = 0;
        s_scale[f] = -1;
    }
    s_tab_on = 1;                                      // every window's side can go away: MAP's, the radar's, the ships', the pages'
    s_side_out = 1;
    if (paged()) {
        page_start(u, now);
    } else {
        lens_open(u, now);
    }
    s_shown = s_left_prev = disp_tube_shown() - 1;
    s_back = (s_shown + 1) % NFB;
    s_due_prev = disp_tube_frames();
    s_left_at[0] = s_left_at[1] = s_left_at[2] = s_due_prev;
    s_held = 1;
    s_calm = s_lates = s_seen = s_ema = 0;
    s_settle = 24;
    s_facts_due = 1;
    if (paged()) {
        page_facts(u, now);
    } else {
        planes_sync(u, now);
        facts_make(u, now);
    }
    memset(&s_log, 0, sizeof s_log);
    s_log.from = esp_timer_get_time();
    s_deaf = 1;                                        // till no finger has been down for a while
    s_lift_at = 0;
    s_side_ready = 0;
    s_on = 1;
    for (int k = 0; k < 400 && ((s_side_out && !s_side_ready) || page_busy()); k++) {     // the side's page first, if it is out: the glass goes over to it as a whole
        others_turn();
    }
    s_due_prev = disp_tube_frames();
    if (paged()) {
        ESP_LOGI(TAG, "a page opened in %d ms, its side %s; the panel's fills %u late; RAM %u free, PSRAM %u free", (int)((esp_timer_get_time() - t0) / 1000),
                 s_side_out ? "out" : "away", (unsigned)(disp_tube_late() - s_late_from),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        return 1;
    }
    ESP_LOGI(TAG, "opened in %d ms, the panel's fills %u late, zoom %d; its tables in the %s and the %s; RAM %u free, PSRAM %u free",
             (int)((esp_timer_get_time() - t0) / 1000), (unsigned)(disp_tube_late() - s_late_from), s_z,
             esp_ptr_internal(s_an) ? "RAM" : "PSRAM", esp_ptr_internal(s_blip) ? "RAM" : "PSRAM",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    return 1;
}

static void leave(ui_t *u)
{
    const int64_t t0 = esp_timer_get_time();
    set_keep();
    s_deaf = s_down || u->t_down;                      // the finger on HOME is not the desk's
    s_lift_at = 0;
    s_down = s_pressed = s_turning = 0;
    s_on = 0;
    s_mk_stop = 1;
    while (s_making == 1 || !s_side_idle) {
        esp_task_wdt_reset();
        others_turn();
    }
    if (paged()) {
        page_close();
        ui_set_theme(u, u->cfg.theme);                 // the pages' own colours again
    }
    /* the third frame is lent too: the last picture in one of the panel's own is on the glass before it goes */
    if (disp_tube_shown() == 3 || disp_tube_next() == 3) {
        disp_tube_show(s_shown == 2 ? 3 - s_shown - s_back + 1 : s_shown + 1);
        for (int k = 0; k < 200 && (disp_tube_shown() == 3 || disp_tube_next() == 3); k++) {
            vTaskDelay(1);
        }
        frames_wait(2);
    }
    disp_tube_third(NULL);
    s_making = 0;
    s_mk_stop = 0;                                     // given up: the desk's own map (map_keep) is made next, and not stopped
    s_z = 0;
    memset(s_L, 0, s_L_room);                                // the strips' canvases: nothing on them
    memset(s_rows, 0, s_rows_room);
    heap_give();
    ovl_back();
    ESP_LOGI(TAG, "left in %d ms", (int)((esp_timer_get_time() - t0) / 1000));
}

int tube_on(void) { return s_on; }

static int map_of(const ui_t *u)       // MAP is open: its left is the map, the side the planes' or the ships' (ON_PLANES, ON_SHIPS)
{
    return u->view == VIEW_MAIN && (u->cfg.look == LOOK_MAP || u->cfg.look == LOOK_CLASSIC);
}

static int kind_of(const ui_t *u)      // which of its five the person has open: ON_*, -1 none
{
    if (u->view == VIEW_AIR) {
        return ON_AIR;
    }
    if (u->view == VIEW_SKY) {
        return ON_SKY;
    }
    if (u->view != VIEW_MAIN || (u->cfg.look != LOOK_RADAR && u->cfg.look != LOOK_WEATHER && !map_of(u))) {
        return -1;
    }
    return u->cfg.look == LOOK_WEATHER ? ON_WEATHER : u->sea_on ? ON_SHIPS : ON_PLANES;
}

static int tube_can(const ui_t *u)     // one is, and it is the tube's
{
    return !s_broken && kind_of(u) >= 0;
}

int tube_behind(void) { return s_behind != 0; }

// the tables this picture is made of: the screen's task may have another in the next
static void tables_take(ui_t *u)
{
    const int sea = u->sea_on != 0;
    if (paged()) {
        s_tab = s_under = NULL;
        s_over = 0;
        return;
    }
    if (s_on && s_sea != sea) {
        mode_take(u);
    }
    s_tab = sea ? tube_sea(u, 0) : NULL;
    s_under = !sea && s_behind ? tube_sea(u, 1) : NULL;
    s_over = sea && s_behind && !u->sea_at.own;
}

int tube_waits(const ui_t *u) { return tube_can(u) && !u->desk.trans_at && !s_on; }

/* one of its apps is open and the tube cannot be there: this board has no other pages for them (ui_int.h BIG_OWN), so
 * the desk again and a word why. s_broken 2 is let go on the desk: the next app asks for the memory anew */
static void back_home(ui_t *u, uint32_t now)
{
    ui_app_go(u, NULL, -1);
    snprintf(u->toast, sizeof u->toast, "NOT ENOUGH MEMORY");
    u->toast_until = now + 5000u;                      // the desk takes ~1.6 s to draw on the 7": up long enough to be read
    ESP_LOGW(TAG, "no room for the app: the desk again");
}

int tube_frame(ui_t *u, uint32_t now, int busy)
{
    /* the windows' colour is the board's (ui.c's three themes, in their order): taken as a key's was, between pictures */
    static const uint8_t OF_THEME[COLOURS] = { SCIFI, EMERALD, AMBER };
    const int colour = OF_THEME[u->theme % COLOURS];
    s_colour_want = colour != s_colour || s_dim != (int)gfx_k ? colour : -1;
    if (s_broken == 2 && kind_of(u) < 0) {             // on the desk again: the next app may have it
        s_broken = 0;
        s_short_at = 0;
    }
    if (!s_on && s_set_at && now - s_set_at > 3000u) {
        set_keep();                                    // the site changed something with no window of its own up: kept too
    }
    const int can = tube_can(u);
    u->tube = (uint8_t)can;                            // its pages laid out as the tube's (ui_weather.c, ui_dome.c, ui_air.c)
    if (!can) {
        if (s_on) {
            leave(u);
            return -1;
        }
        if (kind_of(u) >= 0) {
            back_home(u, now);
        }
        map_keep(u);
        return 0;
    }
    const int kind = kind_of(u);
    int turned = 0;
    disp_shown(&turned);
    if (s_on && turned != s_turned) {                  // the glass turned over while it is up (the site): opened anew, the other way
        leave(u);
        return -1;
    }
    if (s_on && kind != s_kind && (kind >= ON_WEATHER || paged())) {           // its memory is another one's: opened anew at the next pass
        leave(u);
        return -1;
    }
    if (s_on && map_of(u) != s_map) {                  // MAP and the radar: their rooms are other ones
        leave(u);
        return -1;
    }
    s_kind = s_on ? s_kind : kind;
    s_map = s_on ? s_map : map_of(u);
    tables_take(u);
    if (!s_on) {
        if (u->t_down || u->desk.trans_at || busy || !disp_bg_ready()) {   // the desk's tile is still to be seen pressed, or being drawn
            return 0;
        }
        if (!enter(u, now)) {
            u->tube = 0;
            if (s_broken) {
                back_home(u, now);
                return -1;
            }
            return 0;
        }
    }
#if RADAR_WEB
    side_task(NULL);                                   // the side's pass: on the board its own task makes it meanwhile
#endif
    lost_take(u, now);
    if (paged()) {
        page_picture(u, now);
    } else {
        if (!(s_frame_no & 7)) {
            ui_frame(u, now);                          // the clocks, the alerts, what the radar has to say
        }
        side_follow(u);
        picture(u, now);
    }
    if (now - s_set_at > 3000u) {
        set_keep();
    }
    return 1;
}

void tube_log(void)
{
    const int64_t now = esp_timer_get_time();
    if (!s_on || !s_log.n) {
        return;
    }
    const uint32_t n = s_log.n, late = disp_tube_late() - s_late_from;
    s_late_from += late;
    if (paged()) {
        uint32_t rounds, ms;
        int marks;
        page_said(&rounds, &ms, &marks);
        ESP_LOGI(TAG, "%.1f pictures a second, %u panel frames each, %u late; the cores %u and %u us, %u at the most; before them %u us, %u at the most; "
                      "the page made %.1f times a second in %u ms, %d marks move; the panel's fills %u late",
                 (double)((float)n * 1e6f / (float)(now - s_log.from)), (unsigned)s_held, (unsigned)s_log.late, (unsigned)(s_log.us0 / n), (unsigned)(s_log.us1 / n),
                 (unsigned)s_log.most, (unsigned)(s_log.plan / n), (unsigned)s_log.plan_most, (double)((float)rounds * 1e6f / (float)(now - s_log.from)), (unsigned)ms, marks, (unsigned)late);
        memset(&s_log, 0, sizeof s_log);
        s_log.from = now;
        return;
    }
    ESP_LOGI(TAG, "%.1f pictures a second, %u panel frames each, %u late; the cores %u and %u us, %u at the most; before them %u us, %u at the most, "
                  "the planes %u; look %d, zoom %d, %d %s in the lens, %d behind them, %u maps made, the last in %u ms; the panel's fills %u late",
             (double)((float)n * 1e6f / (float)(now - s_log.from)), (unsigned)s_held, (unsigned)s_log.late, (unsigned)(s_log.us0 / n), (unsigned)(s_log.us1 / n),
             (unsigned)s_log.most, (unsigned)(s_log.plan / n), (unsigned)s_log.plan_most, (unsigned)s_log.labels, s_preset, s_z, in_lens(),
             s_sea ? "ships" : "planes", ghosts_in(), (unsigned)s_log.maps, (unsigned)s_made_ms, (unsigned)late);
    const int64_t from = now;
    memset(&s_log, 0, sizeof s_log);
    s_log.from = from;
}

#if RADAR_WEB
int tube_side_bit(void) { return away_bit(); }

void tube_ship_pick(ui_t *u, uint32_t mmsi)
{
    u->sea_sel = mmsi;
    s_resync = 1;
    s_facts_due = 1;
}
#endif

#endif
