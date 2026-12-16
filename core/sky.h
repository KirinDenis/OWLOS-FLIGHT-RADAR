/*
 * sky - the aircraft around home. no network here: the firmware fetches the JSON and hands it
 * to sky_read piece by piece as it comes in, the PC preview makes it up. two formats:
 *   ADS-B Exchange v2   {"ac":[{"hex":..,"flight":..,"lat":..,"lon":..,"alt_baro":..}, ..]}
 *                       spoken by the free networks. adsb.fi's old v2 called the list "aircraft"
 *   Flightradar24 API   {"data":[{"hex":..,"callsign":..,"lat":..,"lon":..,"alt":..}, ..]}
 *                       paid, with a key, adds where the flight comes from and goes to
 * the list keeps the nearest SKY_MAX, merges every answer into what it had (so each plane keeps
 * its trail) and forgets a plane a while after the server stops mentioning it.
 */
#pragma once
#include <stdint.h>

#define SKY_MAX    48
#define TRAIL_N    16            /* old positions kept for the trail */
#define SKY_FORGET 30000u        /* ms without a word about it, then it is gone */
#define SKY_GUESS  20000u        /* ms a position is flown on by a guess: the free networks answer every 5 s */
/* FR24's answers come 20 s apart, it counts credits, and one that fails puts the next 20 s further
 * off: its planes are flown on and kept for longer, or they would stop and go before it comes */
#define SKY_GUESS_FR24  60000u
#define SKY_FORGET_FR24 60000u
#define SKY_GLIDE  2000u         /* ms a plane takes at least to slide onto a new position instead of jumping */

/* what kind of aircraft, from the ADS-B emitter category (or guessed from the type) */
enum { KIND_JET, KIND_LIGHT, KIND_BIZJET, KIND_HEAVY, KIND_FAST, KIND_HELI, KIND_GLIDER,
       KIND_BALLOON, KIND_DRONE, KIND_GROUND, KINDS };

typedef struct {
    uint32_t icao;               /* 24-bit address, the key. 0 = free slot */
    char     flight[9];          /* callsign */
    char     reg[10];            /* registration */
    char     type[5];            /* ICAO type designator: B738, A320.. */
    char     orig[4], dest[4];   /* IATA airports, FR24 only */
    uint8_t  kind;
    uint8_t  ground;
    uint8_t  has_alt, has_spd;
    float    lat, lon;
    int32_t  alt;                /* feet, barometric */
    float    gs;                 /* knots */
    float    track;              /* degrees, true */
    int16_t  vrate;              /* feet a minute */
    uint16_t squawk;             /* as the four octal digits read in decimal: 7700 */
    /* what the plane says of itself, the free networks pass it on when they hear it. 0: not heard */
    int16_t  sel_fl;             /* the height set on the autopilot, hundreds of feet */
    uint16_t sel_hdg;            /* the heading set on it, 1..360 */
    uint16_t ias;                /* indicated airspeed, knots */
    uint16_t mach;               /* thousandths */
    uint16_t wind_dir;           /* where the wind comes from, 1..360 */
    uint8_t  wind_kt;
    int8_t   gh;                 /* the nose's slide, as gx gy are the place's: degrees from where it pointed when
                                  * this position came to where this one points it. in what was padding */
    uint32_t seen;               /* our ms clock at this position */
    uint32_t heard;              /* our ms clock at the last answer that had it */
    uint32_t first;              /* our ms clock when it first showed up, for the ring it gets */
    float    x, y;               /* km east and north of home at `seen` */
    float    dist, brg;          /* km and degrees from home */
    int16_t  tx[TRAIL_N], ty[TRAIL_N];   /* trail, 10 m units, oldest first */
    uint8_t  tn;
    /* the guess between two answers, in what was padding after tn (three copies of 48 of these live
     * in the classic ESP32's RAM: sky.c checks the size did not grow) */
    int8_t   turn;               /* how fast its track turns, tenths of a degree a second, + to the right.
                                  * from its last two positions: the guess flies the curve */
    int8_t   gx, gy;             /* where the guess had it when this position came, less where this
                                  * one puts it, 25 m units: it slides over SKY_GLIDE ms from `heard`.
                                  * 0 0: no slide, a new plane or one further off than this holds */
} plane_t;

enum { SKY_WAIT, SKY_OK, SKY_NO_SETUP, SKY_NO_WIFI, SKY_CONNECTING, SKY_HTTP, SKY_PARSE };

typedef struct {
    plane_t  p[SKY_MAX];
    int      n;                  /* used slots are p[0..n-1] */
    float    home_lat, home_lon;
    uint32_t updated;            /* ms of the last good answer */
    int      status;
    char     note[48];           /* what went wrong, for the screen */
    int      total;              /* how many the last answer had, before the cap */
    uint8_t  hide_ground;        /* planes on the ground left out, sky_hide_ground */
    uint8_t  fr24;               /* the last answer came at FR24's pace: SKY_GUESS_FR24, SKY_FORGET_FR24 */
    /* the server's own clock: each answer says when it was made (the free networks' "now", FR24's newest
     * position), and its positions are placed at that moment, not at when the question went out. the
     * answer is made somewhere in a question of 2.5 to 4 s, never at the same point of it */
    uint8_t  clk_have;
    uint32_t clk;                /* our ms clock less the server's ms, the least an answer took to come */
    /* the plane picked on the screen: kept in the list however far it is, as if it were the nearest. followed past
     * the rim, it would else give its place to nearer ones in a busy sky and be let go. 0: none */
    uint32_t keep;
} sky_t;

void sky_init(sky_t *s, float lat, float lon);
void sky_home(sky_t *s, float lat, float lon);    /* moves home, positions recalculated */
/* planes on the ground left out or not. left out, the ones there go at once, and in the answers
 * they take none of the SKY_MAX places: next to a busy airport they would take most of them */
void sky_hide_ground(sky_t *s, int hide);

/* an answer read as it arrives. a busy sky is 100 planes, a kilobyte each: more than the board
 * has free. so one plane's object is held at a time and only the nearest SKY_MAX are kept;
 * sky_read_end merges them into the sky (the caller holds the lock for that, not for the
 * download) */
#define SKY_OBJ 2048             /* the longest object kept, ADS-B Exchange writes ~1 KB */
typedef struct {
    int      fr24;                /* FR24's own words */
    int      fr24_pace;           /* answers 20 s apart, as FR24's: its own, or a board's relaying them to the
                                   * site's twin. sky_read_begin sets it as fr24, the twin over that */
    float    home_lat, home_lon;
    int      hide_ground;
    uint32_t keep;               /* sky_t's keep, while it reads */
    uint32_t now;                /* the positions' time while it reads, when it came for the merge */
    uint32_t asked;              /* our ms clock when the request went out */
    uint32_t fix0;               /* FR24: the time of the answer's first position, s since 2000. 0: none */
    uint32_t made;               /* the free networks: the answer's "now", the server's ms (low 32 bits) */
    int      made_have;
    char     num[24];            /* "now"'s digits as they come: adsb.fi writes it after the list */
    int      numn;
    int      state;              /* 0 looking for the list, 1 in it, 2 past it */
    int      depth, in_str, esc, keyn;
    char     key[12];            /* the last string at the top level: the name of what follows */
    char     obj[SKY_OBJ];
    int      objn, too_long;
    plane_t  got[SKY_MAX];
    int      n, total;
} sky_reader_t;

void sky_read_begin(sky_reader_t *r, const sky_t *s, int fr24, uint32_t now);
void sky_read(sky_reader_t *r, const char *data, int len);
int  sky_read_end(sky_reader_t *r, sky_t *s);     /* planes merged, -1 = the answer had no list */
/* a whole answer at once (the demo, the preview). returns planes read, -1 = no list in it */
int  sky_parse_adsbx(sky_t *s, const char *json, int len, uint32_t now);
int  sky_parse_fr24(sky_t *s, const char *json, int len, uint32_t now);
void sky_forget(sky_t *s, uint32_t now);          /* drops the ones not heard for SKY_FORGET */

/* where a plane is at `now`, km from home: its last position flown on along its track, round the
 * curve when it is turning, and slid there from where the guess had it before that position came.
 * `now` may be a few seconds back too: the radar's beam asks where it was when it went over it */
void plane_now(const sky_t *s, const plane_t *p, uint32_t now, float *x, float *y);
/* its track at `now`, degrees: with the turn the guess flies, and turned there over SKY_GLIDE from where
 * it pointed before that position came */
float plane_track(const sky_t *s, const plane_t *p, uint32_t now);
/* km east and north of (lat0, lon0). flat earth, good to a fraction of a percent at 300 km */
void geo_offset(float lat0, float lon0, float lat, float lon, float *east, float *north);
const char *kind_name(int kind);

/* the small JSON walker the planes are read with, the ships too (sea.c). it reads text in memory in place and
 * allocates nothing: on a board without PSRAM the answer is the biggest thing in memory already */
typedef struct { const char *p, *end; } jc_t;
typedef struct {
    int  is_str, is_num;
    char s[24];
    double num;
} jv_t;
void jc_ws(jc_t *c);                                /* past spaces and line ends */
int  jc_str(jc_t *c, char *out, int cap);          /* a string at c->p, at most cap - 1 of it kept (out may be NULL) */
int  jc_skip(jc_t *c);                              /* past any one value */
int  jc_value(jc_t *c, jv_t *v);                   /* a string or a number; anything else passed over */
