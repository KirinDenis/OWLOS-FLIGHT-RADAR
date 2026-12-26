/* the three looks: how light becomes colours. each is a ramp of five colours along the light, from the glass's dark
 * through the quiet and the main colour to a white with the colour in it, at the stops 0, .14, .42, .72 and 1. the
 * ramps are the 7" Flight Radar's, the three it keeps for the whole board.
 *
 * a table of 16 x 1024 colours in RGB565 is made from a ramp once, when the look changes: a light level for each of
 * the 16 places of a 4x4 ordered dither. the panel has only 32 steps of red and blue; the dither spreads the 1024
 * steps of light over the 16 pixels of a square, so a dark glow fades out smoothly, with no bands.
 * cut from OWLOS Flight Radar's firmware/main/tube.c (make_luts, DIG) and core/tube_side.c (part_colour) */
#pragma once
#include <stdint.h>
#include "light.h"

enum { LOOK_SCIFI, LOOK_EMERALD, LOOK_AMBER, LOOKS };

typedef uint16_t look_table_t[16][1024];

const char *look_name(int k);                           /* SCI-FI, EMERALD, AMBER */
void look_make(look_table_t col, int k);
/* a piece's light into RGB565, w * h, row by row. swap: high byte first, as an SPI panel takes it */
void look_pack(look_table_t col, const light_t *lt, uint16_t *out, int swap);
/* one colour as 0xRRGGBB: the mean of its dither's square, what the eye sees from a step back */
uint32_t look_rgb(look_table_t col, int light);
