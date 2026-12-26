/* micro - a 3x5 pixel font in a 4x6 cell, one bit a pixel, capitals, digits and a few signs. the instruments' figures:
 * its zero is plain, so small numbers read right where a baked font's dotted zero fills in. a whole number scale makes
 * it bigger. the letters of OWL FLY's cockpit, the DOS flight simulator these projects started from.
 * copied from decomposition/gfx-three-targets, drawn here in light */
#pragma once
#include "light.h"

#define MICRO_ADV 4   /* the pen moves 4 pixels a letter, times the scale */
#define MICRO_H   6

/* x, y the top left of the first letter. small letters are written as capitals, '*' is a degree sign.
 * back: the width in pixels */
int micro_text(light_t *lt, int x, int y, const char *s, int ink, int scale);
int micro_width(const char *s, int scale);
