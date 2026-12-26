/* screen: what the board shows, from a view_t and the time alone. the board fills the view from what it knows (the
 * WiFi, the last answer, its memory); the PC fills it from a made-up session. the same picture on both.
 *
 *   left, 0.618 of the width   the weather now, in big letters, and how old it is. no forecast yet, or one too old to
 *                              stand for now: what is going on instead, in words, with what to do about it
 *   right, the rest            whose data it is, how the last question went, when the next one goes, and the memory
 *   below, 0.382 of the height the next 24 hours: the temperature as a line, the rain as bars, the hours under them
 *
 * a data screen stands still: the board draws it again once a second, for the ages, or when the view changes */
#pragma once
#include <stdint.h>
#include "forecast.h"
#include "gfx.h"

#define SCREEN_STALE_MS (2u * 3600u * 1000u)   /* a forecast older than this is not shown as now (Flight Radar's) */

enum { NET_NONE_SET, NET_JOINING, NET_WRONG_PASSWORD, NET_NOT_FOUND, NET_UP };

typedef struct {
    const char *place;          /* what the place is called on the screen */
    int         net;            /* NET_* */
    char        net_name[33];   /* the network's name: on the screen, never its password */
    int         rssi;           /* dBm, 0 not known */
    int         has_forecast;
    forecast_t  fc;
    uint32_t    got_ms;         /* the board's clock when fc came */
    int         asking;         /* a question is out now */
    int         asked;          /* questions since start */
    int         last_http;      /* the last answer's HTTP status, 0: none came */
    int         last_read;      /* 1: it was a forecast and was read */
    int         last_bytes, last_ms;
    uint32_t    next_ms;        /* till the next question */
    /* the memory in KB, -1 where it is not known (the PC): free now, the least it has been since start, the biggest
     * piece free, and how much the last question took at its worst (TLS, mostly) */
    int         heap_free_kb, heap_least_kb, heap_biggest_kb, ask_took_kb;
} view_t;

/* a frame: what to draw, from v at the time now. copies what it needs: v may change after */
void screen_frame(const view_t *v, uint32_t now);
/* a strip of it, any height */
void screen_strip(canvas_t *cv);

/* the boxes this frame's words take, for the PC's check that each is on the glass and none lies over another */
typedef struct {
    int x, y, w, h;
} screen_box_t;
int screen_words(const screen_box_t **boxes);
