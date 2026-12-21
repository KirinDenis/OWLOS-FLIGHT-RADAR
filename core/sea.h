/*
 * sea - the ships round home. each ship says by radio (AIS) who it is, where it is, how fast it goes and where to;
 * receivers on the shore hear it, and Open Waters AIS (openwaters.io/ais) gathers them: free for a person's own use,
 * no key, a User-Agent that names the app. no network here: the firmware asks for the box round home (sea_url) and
 * hands the GeoJSON to sea_read piece by piece as it comes; the PC preview, the twin and a board without WiFi make
 * one up (sea_demo_json). only the nearest SEA_MAX are kept.
 *   {"type":"FeatureCollection","features":[{"geometry":{"type":"Point","coordinates":[lon,lat]},
 *    "properties":{"mmsi":..,"name":..,"kind":"vessel","type":70,"sog":12.4,"cog":86.7,"heading":87,
 *    "nav_status":0,"destination":..,"flag":"NO","length":..,"beam":..,"to_bow":..,"to_port":..,"draught":..,
 *    "seen":"2026-12-09T11:34:31Z","source":"aishub"}},..],"attribution":{..},"truncated":true}
 * what a ship has not said is left out of the answer: vessel_t's `has` says what came.
 * the service was read 2026-12-09: aisstream.io, the first plan, shuts down on 2026-12-31 and gives no new keys
 */
#pragma once
#include <stdint.h>
#include "config.h"

/* the nearest kept: a board keeps two tables of them while the ships are on the screen. the tube's board has the memory for
 * more: round a port the first two dozen all lie at its piers, and those that sail are farther out */
#define SEA_MAX       (RADAR_TUBE ? 96 : 24)
#define SEA_LONGEST   460         /* metres: no ship was ever longer. one that says so has not set its AIS up (511 is its most) */
#define SEA_OBJ       1024        /* one Feature, some 450 bytes */
#define SEA_EVERY_MS  30000u      /* asked this often while the ships are on the screen, and only then */
#define SEA_DEMO_MS   5000u       /* the made-up ones move on this often */
#define SEA_GUESS_S   60          /* a ship under way is moved on along its course for this long at most. reports come
                                     minutes late (a busy port's: half older than 5.5 min) and harbour craft turn meanwhile:
                                     10 min drew a ferry 4.7 km past where the next report had it, and back it jumped */
#define SEA_GLIDE_MS  5000u       /* a new answer: each ship slides to its new place from where it was drawn */
#define SEA_AGE       "1h"        /* the oldest report asked for: a ship at anchor says where it is every 3 minutes, one
                                     silent an hour has switched off or sailed out of the receivers' reach */
#define SEA_DEMO_BYTES 6144        /* the made-up answer: 13 of them */

enum { SEAK_VESSEL, SEAK_ATON, SEAK_SAR };          /* a ship, a buoy or beacon (an aid to navigation), a distress beacon */
/* whose receivers heard it, as Open Waters says (its "source"): the card says it, their terms want it said */
enum { SEAS_OTHER, SEAS_OPENWATERS, SEAS_AISHUB, SEAS_AISSTREAM, SEAS_BARENTSWATCH, SEAS_DIGITRAFFIC };
enum { SEA_WAIT, SEA_OK, SEA_HTTP, SEA_PARSE };
/* vessel_t.has: what the ship said of itself */
#define SEA_COG     1
#define SEA_SOG     2
#define SEA_HDG     4
#define SEA_DIM     8             /* its length and beam */
#define SEA_NAV     16
#define SEA_DRAUGHT 32

typedef struct {
    uint32_t mmsi;                /* its radio's number, the key. 0 = none */
    char     name[21];            /* AIS has 20 letters for it */
    char     dest[21];            /* where it is going, as its crew typed it */
    char     flag[3];             /* the country of its MMSI, two letters */
    uint8_t  kind;                /* SEAK_* */
    uint8_t  type;                /* the ITU ship type 0..99; an aid to navigation's own kind 0..31 */
    uint8_t  nav;                 /* the navigational status 0..15 (SEA_NAV) */
    uint8_t  src;                 /* SEAS_* */
    uint8_t  has;                 /* SEA_* */
    uint8_t  beam;                /* metres */
    uint8_t  draught10;           /* tenths of a metre */
    uint16_t len;                 /* metres */
    int16_t  heading;             /* degrees, where its bow points (SEA_HDG) */
    int16_t  to_bow, to_port;     /* metres: where its receiver stands, back from the bow and in from port. -1 not said */
    uint16_t sog10, cog10;        /* tenths of a knot, of a degree */
    int16_t  gx, gy;              /* metres: where it was drawn as this answer came, less where it puts it: to 0 (sea_glide) */
    float    lat, lon;
    float    x, y;                /* km east and north of home at `seen` */
    float    dist;                /* km from home */
    uint32_t seen;                /* our ms clock at this position */
} vessel_t;

typedef struct {
    vessel_t v[SEA_MAX];
    int      n;
    int      total;               /* how many the answer had, before the nearest were kept */
    float    lens_km;             /* who asks says how far its scope reaches, 0: does not. sea_read_begin leaves it */
    int      in_lens;             /* and so many ships the answer had there, buoys not counted */
    float    home_lat, home_lon;
    uint32_t updated;             /* our ms clock of the last answer read, 0: none */
    uint32_t glided;              /* our ms clock when it took over from the table before: its ships slide from there */
    int16_t  http;                /* its HTTP status, 0: no answer */
    uint8_t  status;              /* SEA_* */
    uint8_t  truncated;           /* the server cut it short: more than 500 in the box */
    uint8_t  demo;                /* made up: no WiFi */
} sea_t;

/* where SHIPS looks: round home, or a point of its own for a home far from the sea (a port, a strait). the firmware
 * keeps it apart from the settings (store.c "seaat"), so a board that goes back to an older version keeps them */
typedef struct {
    float    lat, lon;
    char     place[40];           /* its town or port, "" none said: the point's numbers are shown */
    char     country[32];
    uint8_t  own;                 /* 1: SHIPS looks round lat, lon. 0: round home, and the two share one scope: the
                                     planes stand faint under the ships, the ships faint under the planes */
} sea_at_t;

/* an answer read as it arrives, into a table: one Feature held at a time, the nearest SEA_MAX kept */
typedef struct {
    sea_t   *s;
    uint32_t now, utc;            /* our ms clock and the UTC seconds when it was asked (0: the time is not known) */
    int      state;               /* 0 looking for the list, 1 in it, 2 past it */
    int      depth, in_str, esc, keyn;
    char     key[12];             /* the last string at the top level: the name of what follows */
    char     obj[SEA_OBJ];
    int      objn, too_long;
#if RADAR_TUBE
    float    gap[SEA_MAX];        /* how far each in the table is from the one nearest it, km, */
    uint8_t  by[SEA_MAX];         /* and which that is (keep) */
#endif
} sea_reader_t;

/* the box round (lat, lon) reaching km_e east and west and km_n north and south, as Open Waters takes it */
void sea_url(char *url, int cap, float lat, float lon, float km_e, float km_n);
void sea_read_begin(sea_reader_t *r, sea_t *s, float lat, float lon, uint32_t now, uint32_t utc);
void sea_read(sea_reader_t *r, const char *data, int len);
int  sea_read_end(sea_reader_t *r);                 /* ships kept, -1: the answer had no list, or it was cut */
/* one ship as Open Waters writes it, for sea_read to read back: the board hands its table to the site's twin so
 * (OWLOS SEA, main.c). its place at `seen`, and how old that is: utc the UTC seconds at `now`, 0 not known (no
 * age said). the bytes written, -1: cap too small */
int  sea_feature_json(char *buf, int cap, const vessel_t *v, uint32_t now, uint32_t utc);
/* a made-up answer round (lat, lon), as wide as the scope: owls of all kinds, going about the sea at `now` */
int  sea_demo_json(char *buf, int cap, float lat, float lon, float km, uint32_t now);

/* a new table taking over from the one shown (NULL: none, or not to slide): each ship in both starts where it was
 * drawn at `now` and slides to its new place in SEA_GLIDE_MS */
void sea_glide(sea_t *to, const sea_t *from, uint32_t now);
/* where it is at `now`, km east and north of home: under way moved on along its course (SEA_GUESS_S at most), and
 * still on its way from where the answer before had it (sea_glide). s: its table */
void vessel_now(const sea_t *s, const vessel_t *v, uint32_t now, float *x, float *y);
int  vessel_moving(const vessel_t *v);              /* under way: half a knot or more, not at anchor, moored or aground */
float vessel_head(const vessel_t *v);               /* where its bow points, degrees: its heading, else its course; -1 neither */
const char *sea_type_name(const vessel_t *v);       /* CARGO, TANKER, PORT BUOY.. */
const char *sea_nav_name(const vessel_t *v);        /* AT ANCHOR, MOORED.. NULL: not said */
const char *sea_src_name(int src);                  /* whose receivers heard it */
int  sea_class(const vessel_t *v);                  /* its colour on the scope: 0 the rest, 1 tanker, 2 cargo, 3 passengers */
