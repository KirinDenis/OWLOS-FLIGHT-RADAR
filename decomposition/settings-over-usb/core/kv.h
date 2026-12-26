/* where the settings are kept: NVS on the board, memory on the PC, the browser's storage in the twin. every target
 * keeps NVS's rules, so what the PC checks is what the board will do: a blob is read only at the size it was kept */
#pragma once
#include <stddef.h>

/* 1: a blob of exactly len bytes is kept under key, and it is now in p.
 * 0 otherwise, and then as nvs_get_blob does: a smaller blob kept is read into the front of p all the same, a larger
 * one leaves p as it was. so p may hold a part after a 0: fill it with the defaults after, not before */
int kv_get_blob(const char *key, void *p, size_t len);

/* 1: kept */
int kv_set_blob(const char *key, const void *p, size_t len);

/* 1: found, the text in out. 0: none kept, or longer than cap; out is then "" */
int kv_get_str(const char *key, char *out, size_t cap);

/* 1: kept */
int kv_set_str(const char *key, const char *s);
