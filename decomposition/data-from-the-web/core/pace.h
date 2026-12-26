/* pace: when to ask the server next, from how it answered last. the board asks and tells pace how it went; pace
 * says how long to wait. polite to a free service, and quick to come back after a one-off miss:
 *   a forecast read            30 minutes, as Flight Radar asks it
 *   429, too many questions    the last wait times 3, 5 minutes at least, 2 hours at most
 *   no answer, an error, an    1 minute, then twice as long each time again, 30 minutes at most: a server that
 *   answer that does not read  is down is not asked every minute for hours
 * the radar waits a flat minute after a miss; the doubling is new here. times in ms of the board's own clock */
#pragma once
#include <stdint.h>

#define PACE_EVERY_MS   (30u * 60u * 1000u)
#define PACE_MISS_MS    (60u * 1000u)
#define PACE_MISS_MAX   (30u * 60u * 1000u)
#define PACE_429_MIN    (5u * 60u * 1000u)
#define PACE_429_MAX    (2u * 3600u * 1000u)

enum { ASK_READ, ASK_TOO_MANY, ASK_MISSED };

typedef struct {
    uint32_t asked;        /* when it was asked last */
    uint32_t wait;         /* how long after that it is asked again. 0: never asked, ask at once */
    int      misses;       /* in a row */
} pace_t;

void pace_init(pace_t *p);
int pace_due(const pace_t *p, uint32_t now);
/* how the question asked at `asked` went: ASK_* */
void pace_done(pace_t *p, uint32_t asked, int how);
/* ms till it is asked again, 0 when due */
uint32_t pace_left(const pace_t *p, uint32_t now);
