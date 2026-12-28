/* air - the 2.4 GHz air round the board, for the desk's WIFI SCAN: which networks are there, how loud, on which
 * channel, and how busy each channel is. plain C: the firmware (air_radio.c) feeds it the frames it hears, the preview
 * and the tests make them up.
 * the board stays on its own network: it goes to one channel after another for a moment, listens and comes back. such a
 * look is a visit. frames are folded into it as they come, on the WiFi's task; the visit goes to the screen's task
 * whole, and air_t is that task's alone, so nothing here is locked.
 * nothing is sent, and of a frame only its header is read: a beacon's own tags, else who the network is, how long the
 * frame was and how long it keeps the channel. no payload, and no device is kept, only networks */
#pragma once
#include <stdint.h>

#define AIR_CH     13              /* channels 1..13 */
#define AIR_NETS   40
#define AIR_HIST   60              /* a level a second: the last minute */
#define AIR_NONE   (-128)
#define AIR_ROWS   16              /* the rounds BUSY shows, the newest and those before */
#define AIR_HEARD  20              /* networks a visit holds */
#define AIR_LISTEN_MS 120          /* a visit: a beacon comes every 102 ms */

enum { AIR_OPEN, AIR_WEP, AIR_WPA, AIR_WPA2, AIR_WPA3 };

/* a network as one visit heard it */
typedef struct {
    uint8_t  bssid[6];
    uint8_t  beacon;               /* its beacon or its answer to somebody's question came: the fields below are its own */
    uint8_t  ch;                   /* its channel by its beacon, 0 not said */
    int8_t   side;                 /* 40 MHz wide: 1 up, -1 down. 0: 20 MHz */
    uint8_t  sec, gen;             /* AIR_*; its WiFi's number, 4 to 7, 3 the older ones */
    uint8_t  ssid_len;
    char     ssid[32];
    int16_t  devices;              /* how many it says are on it, -1: it does not say */
    int16_t  load;                 /* how busy it says its channel is where it stands, 0..255, -1: it does not say */
    int32_t  level;                /* the sum of n levels, dBm: the network's own frames only, not its devices' */
    uint16_t n;
    uint32_t us;                   /* the air its frames took, its devices' too */
} air_heard_t;

typedef struct {
    uint8_t  ch;
    uint8_t  nets;
    uint16_t ms;                   /* how long it listened */
    uint16_t frames;
    uint32_t busy;                 /* us of it the channel was taken, as heard: the frames, and what they keep it for */
    uint32_t until;                /* taken till then, in the radio's own us */
    uint8_t  timed;                /* until is set */
    uint8_t  last;                 /* the round's last channel: after it they start again */
    air_heard_t h[AIR_HEARD];
} air_visit_t;

typedef struct {
    uint16_t id;                   /* its own while it is known, never 0 */
    uint8_t  bssid[6];
    char     ssid[33];             /* "" hidden */
    uint8_t  ch, sec, gen;
    int8_t   side;
    int16_t  devices, load;        /* as it says itself, -1: it does not */
    float    level, slow;          /* dBm: the last second or so, and the last ten */
    float    share;                /* how much of its channel's time its frames take, 0..1 */
    uint32_t first, last;          /* ms: found, last heard */
    int8_t   hist[AIR_HIST];       /* a ring, head the next to write */
    uint8_t  head;
} air_net_t;

typedef struct {
    air_net_t net[AIR_NETS];
    uint8_t   nets;
    uint8_t   order[AIR_NETS];     /* loudest first, sorted once a round: a list that keeps moving cannot be tapped */
    uint16_t  next_id;
    /* how busy each channel is, 0..1, [0] unused. heard: what this radio hears of it. busy: what it is. many routers say
     * that of their own channel, counted where they stand with better ears: seen on the 3.5" (2026-12-10) they said 10
     * to 35 percent where the board heard 1 to 10, the same channel the busiest by both. where none says it, what is
     * heard times what the others' figures are to theirs (scale) */
    float     heard[AIR_CH + 1], busy[AIR_CH + 1], scale;
    uint8_t   known[AIR_CH + 1];   /* that channel was listened to */
    uint8_t   row[AIR_ROWS][AIR_CH + 1];   /* the rounds, a ring: busy in 1/255 */
    uint8_t   rows, row_at;        /* how many, the next to write */
    uint32_t  rounds;
    uint8_t   ch;                  /* the channel the last visit was to */
    uint8_t   mine[6];             /* the board's own network's, all 0: it is on none */
    uint32_t  hist_s;
    uint32_t  began;
    uint32_t  frames;
} air_t;

/* the WiFi's task: one visit */
void air_visit_begin(air_visit_t *v, int ch);
/* a frame as the radio hands it: p its bytes, len without the check sum, at the radio's own us when it came, us how
 * long it was on the air. good: its check sum was right */
void air_frame(air_visit_t *v, const uint8_t *p, int len, int rssi, uint32_t at, uint32_t us, int good);
/* how long a frame of len bytes, its check sum with them, takes. ht 0: the old rates, rate as the driver numbers them;
 * 1: 802.11n, its mcs, wide 40 MHz, sgi the short gap. more: it rides behind another one, without a start of its own */
uint32_t air_time(int len, int ht, int rate, int mcs, int wide, int sgi, int more);

/* the screen's task: the air */
void air_begin(air_t *a, uint32_t now);
void air_take(air_t *a, const air_visit_t *v, uint32_t now);
void air_round(air_t *a);                                    /* once round the channels: a row of BUSY, the list in its new order */
void air_tick(air_t *a, uint32_t now);                       /* each frame: the minute's graph, the ones gone quiet */
const air_net_t *air_find(const air_t *a, uint16_t id);
int   air_new(const air_t *a, const air_net_t *n, uint32_t now);   /* it came up in the last minute, the air known by then */
const air_net_t *air_mine(const air_t *a);                   /* the board's own network, NULL: none, or not heard yet */
float air_trend(const air_net_t *n);                         /* dB in 10 s, over the last 10 s */
float air_metres(float level);                               /* very rough: only its order of magnitude is right */
int   air_reaches(const air_net_t *n, int ch);               /* it takes some of this channel */
int   air_on_channel(const air_t *a, int ch);                /* how many do */
int   air_quietest(const air_t *a);                          /* of 1, 6 and 11, which do not overlap. 0: not known yet */
float air_load(const air_t *a, int ch);                      /* what a network on ch has to share, 0..: the less the better */
