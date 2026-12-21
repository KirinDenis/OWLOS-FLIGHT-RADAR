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

enum { K_NONE, K_HOME, K_PAGE, K_LESS, K_MORE, K_SET, K_CARD, K_ROW, K_SEG = K_ROW + 3, K_END = K_SEG + 15 };
enum { PG_PLANE, PG_GAUGES, PG_HEIGHTS, PG_SKY, PG_WEATHER, PAGES, PG_SET = PAGES };

enum { SH_JET, SH_PROPELLER, SH_HULL, SH_BUOY, SHAPES };          // the silhouettes: side_env_t sdf

/* head: degrees on the screen; alt, far10 (tenths) in the units their part says: FEET or METRES, NM, KM or MI. a ship: alt
 * is its length, 0 not said, and kt the tenths of its knots */
typedef struct { char flight[24]; char what[28]; int alt, kt, far10, head; uint8_t shape, hue, ship; } side_plane_t;

/* what each part shows: a part is drawn again when its own struct changed. all fields set, the rest 0 */
typedef struct { int gen, pressed, hh, mm; char say[12], place[26]; } side_status_t;      // hh -1: no clock yet; say: 12 PLANES, NO WIFI
typedef struct { int gen, have, picked; char high[8], far[4]; side_plane_t p; } side_card_t;
typedef struct { int gen, pressed, n, lit; char high[8], far[4], via[36]; side_plane_t p[3]; } side_list_t;   // via: whose the facts are
typedef struct { int gen, page, set, pressed, range, less, more; char far[4]; } side_keys_t;
typedef struct { int gen, pressed, ships, lit[5]; } side_set_t;             // lit: a bit a key, by rows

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

typedef struct {
    const uint16_t (*col)[1024];       // a light's colour, by the place in the dither's square
    const int8_t *sdf[SHAPES];         // the silhouettes' shapes, 64 x 64
    const uint8_t (*hue)[3];           // the planes' colours by their height; NULL: the lamp's own
    uint16_t *pan;                     // SIDE_W x SIDE_H, SIDE_STRIDE a row: what the panel's frames take
    uint16_t *gen;                     // each cell's count of changes: a frame that has it at another count takes it again
    void (*pace)(int cells);           // so many changed: waits when the picture has had enough. NULL: never
} side_env_t;

#define SIDE_ROOM (SIDE_W * 320 * 4)   // the bytes it draws in
#define SIX_X     SIDE_X               // the instruments' plate
#define SIX_Y     116
#define SIX_W     272
#define SIX_H     184
#define SIDE_SIX_ROOM (SIX_W * (SIX_H * 2 + 16 * 4))   // and they
void side_begin(void *room, void *six); // NULL: they are gone
int  side_hit(int x, int y, int page); // the key under a finger, wider than it looks; page: PG_*
void side_status(const side_env_t *e, const side_status_t *s);
void side_keys(const side_env_t *e, const side_keys_t *s);
void side_card(const side_env_t *e, const side_card_t *s);
void side_list(const side_env_t *e, const side_list_t *s);

void side_set(const side_env_t *e, const side_set_t *s);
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
