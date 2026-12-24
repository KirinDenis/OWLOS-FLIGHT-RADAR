/* paper: a strip of the picture into e-paper's four greys, 2 bits a pixel, 4 pixels a byte, the leftmost in the top
 * bits. codes: 3 white, 2 light grey, 1 dark grey, 0 black. the picture is drawn for paper already, ink on white
 * (GFX_PAPER), so a pixel only goes to the nearest of the four greys as the panel prints them.
 * the codes are Flight Radar's (core/paper.h), the greys its 4.2" panel's, read off a photo of test bands */
#pragma once
#include "gfx.h"

#define PAPER_STRIDE ((GFX_W + 3) / 4)          /* bytes a row */

/* row cv->y0 + r of the strip goes to fb + (cv->y0 + r) * PAPER_STRIDE: fb is the whole frame's first byte */
void paper_pack(const canvas_t *cv, uint8_t *fb);
/* how a code looks printed, 0..255: for the PC's picture of the paper */
int paper_grey(int code);
