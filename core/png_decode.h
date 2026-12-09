/* png_decode - a PNG read row by row, for the map's tiles. the picture is never whole in memory:
 * two of its rows and the inflater's 32 KB look-back window are all it takes, and the window is
 * 64 pieces of 512 bytes (png_decode.c). the ESP32 has an inflater in ROM (miniz's tinfl), but it wants the 32 KB
 * in one piece, and after the WiFi starts the heap has nothing that big. so this one is our own,
 * after Mark Adler's puff: plain, a bit at a time.
 * 8 bit palette, grey, grey+alpha, RGB, RGBA, and 1, 2, 4 bit palette and grey (OSM's tiles of sea
 * and plain land), handed to row() as 8 bits; not interlaced (map tiles never are) */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define PNG_MAX_W 256                 /* a map tile */

typedef struct {
    int     w, h;
    int     type;                     /* 0 grey, 2 RGB, 3 palette, 4 grey+alpha, 6 RGBA */
    int     bpp;                      /* bytes a pixel */
    int     npal;
    uint8_t pal[256][3];
} png_info_t;

typedef int  (*png_read_fn)(void *ctx, uint8_t *buf, int cap);          /* the next bytes, 0 at the end */
typedef int  (*png_head_fn)(void *ctx, const png_info_t *info);         /* before the first row: 0 stops */
typedef void (*png_row_fn)(void *ctx, const png_info_t *info, int y, const uint8_t *row);

enum { PNG_OK = 1, PNG_BAD = 0, PNG_NO_MEMORY = -1 };

/* rd(rctx) gives the file, head(ctx) and row(ctx) take the picture. PNG_OK: every row went to
 * row(). PNG_BAD: not a PNG this reads, broken, or head() said no. it takes about 37 KB while it
 * runs (OSM's 8 bit palette tiles), the largest piece 3 KB, and gives it all back */
int png_decode(png_read_fn rd, void *rctx, png_head_fn head, png_row_fn row, void *ctx);
/* the same, the window's first pieces in spare (spare_len bytes, nothing else using it meanwhile): that much less
 * from the heap. NULL: all from the heap, as png_decode */
int png_decode_with(png_read_fn rd, void *rctx, png_head_fn head, png_row_fn row, void *ctx, void *spare, size_t spare_len);
