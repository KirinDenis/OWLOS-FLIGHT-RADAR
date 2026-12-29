/* the side of the radar as a tube on the 7" (config.h RADAR_TUBE): the right 0.382 of the glass, by the agreed frame. the time and HOME, a page of
 * the planes, their instruments, their heights, the sun and the moon or the weather, a row of big keys; under SET the
 * settings in the page's place.
 *
 * nothing here is boxed but the keys: what a finger can press looks like a key, the rest is only light on the dark glass.
 * three sizes of letters, 11, 18 and 29 pixels a letter: each the last by the golden ratio; a scale's own marks in the
 * lens's 8. the pages of words are all built alike: a quiet line, what matters most in the largest letters, a line about
 * it, a picture at the right, three numbers, and under the thin line the rest.
 *
 * the same column stands beside the lens when it shows ships (ui_t sea_on): the ship found, a ship's own instruments, the
 * sizes in place of the heights, and the same sky and weather */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "config.h"

#define SIDE_X      512                // its left edge: the golden line (494) and a gap, on a cache line
#define SIDE_W      288
#define SIDE_H      480
#define SIDE_CELL_W 32                 // copied to the panel's frames by such cells: a cache line wide
#define SIDE_CELL_H 8
#define SIDE_STRIDE 800                // the picture it is kept in is the whole glass wide
#define SIDE_ACROSS (SIDE_W / SIDE_CELL_W)
#define SIDE_CELLS  (SIDE_ACROSS * SIDE_H / SIDE_CELL_H)
#define SIDE_GROUND 10                 // the light of the glass here, of 1023
/* the side's picture goes this far right on its way to the glass (glass_row), its keys as far (side_hit): the words 8 from
 * the tab as from the glass's edge. drawn from SIDE_X they began at the tab, with 16 at the right. a multiple of 4: the
 * dither's square is the same where it goes */
#define SIDE_SHIFT  8

enum { K_NONE, K_HOME, K_PAGE, K_LESS, K_MORE, K_SET, K_CARD, K_ROW, K_SEG = K_ROW + 3, K_END = K_SEG + 20 };     // K_SEG: SET's, four a row
enum { PG_PLANE, PG_GAUGES, PG_HEIGHTS, PG_SKY, PG_WEATHER, PAGES, PG_SET = PAGES, PG_SET_WX, PG_SET_AIR, PG_SET_SKY };

/* what the glass shows at the left: the lens with the planes or with the ships, the weather, the WiFi, the sky. each has its own
 * five pages; the names over are the planes' */
enum { ON_PLANES, ON_SHIPS, ON_WEATHER, ON_AIR, ON_SKY, ONS };

enum { SH_JET, SH_PROPELLER, SH_HULL, SH_BUOY, SHAPES };          // the silhouettes: side_env_t sdf

/* head: degrees on the screen; alt, kt, far10 (tenths) in the units their part says: FEET or METRES, KNOTS, KM/H or MPH, NM, KM or MI. a ship: alt
 * is its length, 0 not said, and kt the tenths of its knots */
typedef struct { char flight[24]; char what[28]; int alt, kt, far10, head; uint8_t shape, hue, ship; } side_plane_t;

/* what each part shows: a part is drawn again when its own struct changed. all fields set, the rest 0 */
/* hh -1: no clock yet; say: 12 PLANES, NO WIFI. lamp: an alarm's word, its lamp in the say's place while it lasts; rgb: its
 * colour in the digital look, 0 0 0 the look's own. off: the say is that something is gone, on a lit plate */
typedef struct { int gen, pressed, hh, mm; char say[12], place[26], lamp[8]; uint8_t rgb[3], off; } side_status_t;
typedef struct { int gen, have, picked; char high[8], fast[8], far[4]; side_plane_t p; } side_card_t;
typedef struct { int gen, pressed, n, lit; char high[8], far[4], via[36]; side_plane_t p[3]; } side_list_t;   // via: whose the facts are
typedef struct { int gen, page, pages, set, pressed, range, less, more; char far[4], word[10]; int which, of; } side_keys_t;     // pages: PAGE's lamps, page the lit one; word: the rocker's in place of a range, which of so many
/* SET's page: a question a row, its answers on keys. PICK: up to four, a lamp under each taken (lit, a bit a key); STEP: a
 * rocker, less at its left and more at its right (lit: bit 0 less can go, bit 1 more), where it stands on it (say); KEY: what
 * it is now in words (say) and a key at the right (word[0]) that changes it on the keyboard. note: dim words at the right of
 * its name. list: WATCH's, under the rows: who they are and what they do now, lit the near ones; none: three lines for nobody */
enum { ASK_NONE, ASK_PICK, ASK_STEP, ASK_KEY };
#define SIDE_ASKS 5
#define SIDE_NL   8
typedef struct { char name[20], note[20], word[4][8], say[16]; uint8_t kind, lit; } side_ask_t;
typedef struct {
    int gen, pressed, list, nl;
    side_ask_t a[SIDE_ASKS];
    struct { char name[12], say[12]; uint8_t lit; } l[SIDE_NL];
    char none[3][28];
} side_set_t;

/* a plane's instruments. what they are to show; the needles go there by themselves, side_gauges is called again and again */
typedef struct { char flight[12], type[8]; int have, lamps; float kt, ias, mach, alt, vs, head, pitch, roll; } side_gauges_t;    // lamps: tube_six.h, a bit each

/* a ship's, the same way. kt: over the ground; head: where its bow points, cog: where it goes, us: the bearing from it to the
 * lens's middle, degrees; metres: len, beam and draught 0 not said, bow and port (its receiver's place, back from the bow and
 * in from port) -1 not said; nav: its status by its radio's own number, -1 not said; kind: SK_* */
enum { SK_OTHER, SK_CARGO, SK_TANKER, SK_PASSENGER, SK_TUG, SK_PILOT, SK_SAIL, SK_FISHING };
typedef struct {
    char name[24], type[20];
    uint32_t id;
    int have, lamps, kind, nav, moving, has_head, has_cog, bow, port;
    float kt, head, cog, us, len, beam, draught;
} side_ship_t;

/* the ships in the lens from the side, the longest first, metres */
#define SIDE_NZ 5
typedef struct { char name[24]; float len, draught; uint8_t kind, lit; } side_size_t;
typedef struct { int gen, n; side_size_t p[SIDE_NZ]; } side_sizes_t;

/* the planes from the side, the lens's left at the left: x 0..1 across the lens, alt feet, vs feet a minute, right: it
 * flies that way; lit: the one the other pages show. left, right: what way the edges are, degrees */
#define SIDE_NH 16
typedef struct { char flight[12]; float x; int alt, vs; uint8_t right, lit, shape, hue; } side_high_t;
typedef struct { int gen, n, left; side_high_t p[SIDE_NH]; } side_heights_t;

typedef struct { int gen; uint32_t minute; float lat, lon; int utc_min; } side_sky_t;      // minute: UTC, since 1970; 0: no clock yet

/* the weather now and 24 hours from it: t tenths of a degree in the person's unit (deg C or F), rain10 tenths of a mm; from:
 * where the wind blows from; the pressure and the wind in words, as the person has them */
typedef struct {
    int gen, have, hour, t10, from, humid;
    char deg, say[24], pres[8], pres_k[8], wind[8], wind_k[12];
    int16_t t[25];
    uint8_t rain10[25];
} side_weather_t;

/* the weather's own pages. now: t10, feels10, hi10, lo10 as t in side_weather_t; kind: weather.h WX_*; air: the index of the air,
 * or of the sun where none is said, air_k what it is; row: what comes, lit: a warning */
#define SIDE_NW 4
#define SIDE_ND 4
typedef struct {
    int gen, have, t10, feels10, kind, night, humid, cloud;
    char deg, say[24], air[6], air_k[12];
    struct { char name[20], value[14]; int lit; } row[SIDE_NW];
} side_now_t;
typedef struct { int gen, n; char deg; struct { char day[12], say[16]; int16_t hi10, lo10; uint8_t kind; } d[SIDE_ND]; } side_days_t;

/* and the station's six (tube_wx.c): in the person's units. goes: where the pressure goes within twelve hours; from: where the
 * wind blows from; pres_unit 0 hPa, 1 mmHg, 2 inHg; wind_unit 0 km/h, 1 m/s, 2 mph, 3 knots; lamps: tube_wx.h ST_*, a bit each */
typedef struct {
    int have, lamps, fahrenheit, pres_unit, wind_unit;
    float t, feels, pres, goes, humid, wind, gust, from;
    char say[24], goes_say[28];
} side_station_t;

/* WIFI SCAN's pages (tube_air.c). net: the network picked, else the loudest, and the loudest three; what: its lock, its WiFi's
 * number; last: the devices on it, or how far it may be. busy: percent; tenth: tenths of a percent; own: the board's own
 * network's channel, 0 none; lamps: tube_air.h AL_*, a bit each; hist: the last minute, a level a second, head the next */
#define SIDE_CH  14
#define SIDE_NT  7
#define SIDE_MIN 60
typedef struct {
    int gen, pressed, have, picked, mine, dbm, ch, n, lit;
    char name[34], what[28], last[12], last_k[10];
    struct { char name[34]; int16_t dbm; uint8_t ch, mine; } p[3];
} side_net_t;
typedef struct { int gen, best, mine; uint8_t busy[SIDE_CH], known[SIDE_CH]; } side_channels_t;
typedef struct { int gen, n; struct { char name[34]; int16_t tenth; uint8_t mine; } p[SIDE_NT]; } side_talk_t;
typedef struct { int gen, nets, fresh, open, old, hidden, six, devices, say, on[3]; } side_all_t;      // say: how many of them say how many devices
typedef struct {
    int have, lamps, ch, own, head;
    float dbm, slow, trend, busy;
    char name[34], lock[8], far[16];
    int8_t hist[SIDE_MIN];
} side_radio_t;

/* SKY's pages (tube_sky.c). star: the one picked, else the highest that is up. body: astro.h AST_*, -1 a star; alt, az: degrees; up:
 * over the horizon; goes: the minute it sets, or rises, UTC since 1970, a star's, 0 never, a body's is reckoned here; phase, open:
 * how it is lit, 0.5 full, and Saturn's rings; p: those after it; ready: the side has its days reckoned. night: what the reckoning
 * goes by; lit: the body picked, -1 none */
#define SIDE_NB 3
typedef struct {
    int gen, pressed, have, picked, body, alt, az, mag10, up, utc_min, n, ready;
    uint32_t minute, goes;
    float lat, lon, phase, open;
    char kind[16], name[24], what[28], to[4];
    struct { char name[24], to[4]; int alt, body; } p[SIDE_NB];
} side_star_t;
typedef struct { int gen; uint32_t minute; float lat, lon; int utc_min, lit; } side_night_t;

/* and the observatory's six. clock: home's, minutes; star: the stars' own time, degrees; phase: 0 new, 0.5 full, seen: as it is lit
 * from here; lamps: tube_sky.h HV_*, a bit each */
typedef struct {
    int have, lamps;
    float alt, az, mag, clock, star, phase, seen;
    char name[24], kind[8], say[24];
} side_heavens_t;

typedef struct {
    const uint16_t (*col)[1024];       // a light's colour, by the place in the dither's square
    const int8_t *sdf[SHAPES];         // the silhouettes' shapes, 64 x 64
    const uint8_t (*hue)[3];           // the planes' colours by their height; NULL: the lamp's own
    uint16_t *pan;                     // SIDE_W x SIDE_H, SIDE_STRIDE a row: what the panel's frames take
    uint16_t *gen;                     // each cell's count of changes: a frame that has it at another count takes it again
    void (*pace)(int cells);           // so many changed: waits when the picture has had enough. NULL: never
    int k;                             // how bright the picture is, of 256: col and hue are made by it, a colour of its own goes by it
} side_env_t;

#define SIDE_ROOM (SIDE_W * 320 * 4)   // the bytes it draws in
#define SIX_X     SIDE_X               // the instruments' plate
#define SIX_Y     116
#define SIX_W     272
#define SIX_H     184
#define SIDE_SIX_ROOM (SIX_W * (SIX_H * 2 + 16 * 4))   // and they
void side_begin(void *room, void *six); // NULL: they are gone
/* the side's tab, out of its column: a key's face rounded at the left, three dots of the words' light on it; w x h into px,
 * its top left at x0 y0 of the glass (the dither's place). a pixel its colour | how much of it is over the picture, of 32,
 * << 16. on: pressed */
void side_tab(const side_env_t *e, uint32_t *px, int w, int h, int x0, int y0, int on);
void side_plate(uint16_t *px, int w, int h, const char *t, int k);        // a word on a plate lit amber, a dark edge round it, w x h; k: of 256, how bright
int  side_hit(int x, int y, int page, const side_set_t *set);       // the key under a finger, wider than it looks; page: PG_*, set: SET's as drawn
void side_status(const side_env_t *e, const side_status_t *s);
void side_keys(const side_env_t *e, const side_keys_t *s);
void side_card(const side_env_t *e, const side_card_t *s);
void side_list(const side_env_t *e, const side_list_t *s);

void side_set(const side_env_t *e, const side_set_t *s);
void side_set_look(side_set_t *s, int on);                 // its first page, the look's questions and answers: what is lit is the caller's
void side_set_map(side_set_t *s, int sea);                 // MAP's first page: what is on it, what it shows, what is behind them
int  side_set_hit(const side_set_t *s, int x, int y);      // its key there, K_SEG + four a row
void side_gauges(const side_env_t *e, const side_gauges_t *g, float dt, int fresh);   // fresh: all of it again
int  side_gauges_ahead(const side_env_t *e, int rows);         // its still part made ahead, rows of it; 1: all of it is there
void side_heights(const side_env_t *e, const side_heights_t *s);
void side_height_at(const side_high_t *p, int *x, int *y);     // where it stands on that page
void side_ship(const side_env_t *e, const side_ship_t *g, float dt, int fresh);
int  side_ship_ahead(const side_env_t *e, int rows);
void side_sizes(const side_env_t *e, const side_sizes_t *s);
int  side_size_at(int y);              // which of them is there
void side_sky(const side_env_t *e, const side_sky_t *s);
int  side_sky_ahead(const side_sky_t *s, int steps);        // so many steps of its reckoning; 1 when it is all there
void side_weather(const side_env_t *e, const side_weather_t *s);
