/* bytes from the cable into lines. one line_t a port: a board with two (UART0 and the chip's own USB) has two */
#pragma once
#include <stddef.h>

/* the longest line taken, without its newline. not LINE_MAX: newlib's limits.h has one of its own */
#define CONSOLE_LINE_MAX 1023

typedef void (*line_fn)(const char *line);

typedef struct {
    char buf[CONSOLE_LINE_MAX + 1];
    int n;                                             /* bytes in buf */
    int drop;                                          /* a line too long: thrown away up to its end */
} line_t;

/* one byte. at a newline the line goes to fn, from "OWLOS " on if that is inside it */
void line_take(line_t *l, unsigned char ch, line_fn fn);

/* zeros the compiler keeps: a SET's password must not stay in a buffer after the line is done */
void line_wipe(void *p, size_t n);
