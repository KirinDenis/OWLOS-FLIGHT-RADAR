/* pace: see pace.h */
#include "pace.h"

void pace_init(pace_t *p)
{
    p->asked = 0;
    p->wait = 0;
    p->misses = 0;
}

int pace_due(const pace_t *p, uint32_t now)
{
    return p->wait == 0 || now - p->asked >= p->wait;   /* unsigned: right across the clock's wrap too */
}

void pace_done(pace_t *p, uint32_t asked, int how)
{
    const uint32_t last = p->wait;
    p->asked = asked;
    if (how == ASK_READ) {
        p->wait = PACE_EVERY_MS;
        p->misses = 0;
        return;
    }
    p->misses++;
    if (how == ASK_TOO_MANY) {
        const uint32_t w = last > PACE_429_MAX / 3 ? PACE_429_MAX : last * 3;
        p->wait = w < PACE_429_MIN ? PACE_429_MIN : w;
        return;
    }
    uint32_t w = PACE_MISS_MS;
    for (int i = 1; i < p->misses && w < PACE_MISS_MAX; i++) {
        w *= 2;
    }
    p->wait = w > PACE_MISS_MAX ? PACE_MISS_MAX : w;
}

uint32_t pace_left(const pace_t *p, uint32_t now)
{
    return pace_due(p, now) ? 0 : p->wait - (now - p->asked);
}
