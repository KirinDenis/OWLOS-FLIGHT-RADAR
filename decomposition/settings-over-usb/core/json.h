/* a flat JSON reader and a string writer, no library: enough for one object of settings a line. not a general parser */
#pragma once
#include <stddef.h>

/* 1: the object has "key" */
int json_has(const char *json, const char *key);

/* "key" as a text, back to UTF-8. 1: found. 2: found, longer than cap, cut at the end of a letter.
 * 0: not there, not a text, or never closed (a text cut short is not a value) */
int json_str(const char *json, const char *key, char *out, int cap);

/* "key" as a number in tens. 1: found. 0: not there, not a number, 0x.., NaN or infinity */
int json_num(const char *json, const char *key, double *out);

/* 1: the whole of one object, every text and bracket closed, nothing but spaces after it */
int json_whole(const char *json);

/* s as a JSON text with its quotes, added to the end of out. 1, or 0 when it does not fit (out as it was) */
int json_put_str(char *out, size_t cap, const char *s);
