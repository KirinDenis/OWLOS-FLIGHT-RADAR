/* the letters, two kinds:
 *   baked: Cascadia Mono turned into 4-bit coverage by OWLOS Flight Radar's tools/FontBake (a C# tool, Windows), the
 *     face the radar's glass is written in. TINY for words, LARGE for the one big number. 10.24 and 25.6 pixels:
 *     2.5 apart, the golden section squared, a rung of the ladder left out between them
 *   MICRO: 3x5 pixels, the instruments' figures (micro.h). Cascadia's zero has a dot in it, and at 10 pixels "400"
 *     reads "488": small figures are written in MICRO, whose zero is plain
 * cut from OWLOS Flight Radar's core/font.h */
#pragma once
#include <stdint.h>

typedef struct {
    uint16_t cp;            /* Unicode code point */
    uint8_t  w, h;          /* ink box */
    int8_t   xo, yo;        /* offset from the pen, yo from the line's top */
    uint8_t  adv;           /* pen advance */
    uint8_t  pad;
    uint32_t off;           /* offset in the bitmap: rows of ceil(w/2) bytes, high nibble first */
} glyph_t;

typedef struct {
    const glyph_t *glyphs;  /* sorted by code point */
    uint16_t       count;
    uint8_t        line_h;  /* line height */
    uint8_t        ascent;  /* the baseline, from the line's top */
    const uint8_t *bitmap;
} font_t;

extern const font_t FONT_TINY;      /* 10.24 px, every letter of ASCII */
extern const font_t FONT_LARGE;     /* 25.6 px, figures and a few signs and letters: "34.1", "MS" */
