/* answer: the body of an answer, collected as it comes, piece by piece, into a fixed buffer, a 0 always after it.
 * an answer that does not fit is marked and refused whole: what fits of it is not the answer.
 * cut from OWLOS Flight Radar's firmware/main/main.c (to_text, MIT) */
#pragma once

typedef struct {
    char *b;
    int   n, cap;      /* bytes in it, and the buffer's size: it holds cap - 1 of them and the 0 */
    int   over;        /* 1: more came than fits */
} answer_t;

void answer_start(answer_t *a, char *buf, int cap);
void answer_add(answer_t *a, const char *data, int len);
/* 1: whole and in the buffer */
int answer_fits(const answer_t *a);
