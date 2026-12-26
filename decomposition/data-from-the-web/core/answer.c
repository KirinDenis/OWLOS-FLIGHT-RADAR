/* answer: see answer.h */
#include "answer.h"
#include <string.h>

void answer_start(answer_t *a, char *buf, int cap)
{
    a->b = buf;
    a->n = 0;
    a->cap = cap;
    a->over = 0;
    buf[0] = 0;
}

void answer_add(answer_t *a, const char *data, int len)
{
    if (len > a->cap - 1 - a->n) {
        len = a->cap - 1 - a->n;
        a->over = 1;
    }
    memcpy(a->b + a->n, data, (size_t)len);
    a->n += len;
    a->b[a->n] = 0;
}

int answer_fits(const answer_t *a)
{
    return !a->over;
}
