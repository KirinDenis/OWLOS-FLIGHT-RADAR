/* light: what the tube look draws in. a picture is first one number a pixel, how much light, 0..1023, and only at the
 * end it becomes colours, through one of three looks (look.h). so a key, a word, a chart and a flame are all drawn the
 * same way, and the whole screen changes colour by changing one table.
 *
 * a light_t is a piece of the screen being drawn: a strip of one part, in a small buffer. everything drawn on it is
 * clipped to it, in the screen's own pixels, so a part can be drawn in strips of any height and come out the same.
 * cut from OWLOS Flight Radar's core/tube_side.c and tube_ink.h, where the 7" board's pages are drawn so */
#pragma once
#include <stdint.h>
#include "font.h"

typedef struct {
    uint16_t *l;               /* w * h, row by row */
    int x0, y0;                /* the screen pixel of l[0] */
    int w, h;
} light_t;

#define LIGHT_MAX 1023

/* the inks: the tube's own levels. a word is TEXT, what says what a number is DIM, a key's face FACE, a lit key's
 * lamp LIT, the glass where nothing is GROUND */
#define GROUND  10
#define QUIET   90                 /* a thin line that only shows where something is */
#define FACE    118
#define DIM     400
#define LIT     690
#define TEXT    820
#define BRIGHT  1010

/* the light at x, y towards ink, by cov of 255: 255 is ink itself. outside the piece: nothing */
static inline void light_put(light_t *lt, int x, int y, int ink, int cov)
{
    x -= lt->x0;
    y -= lt->y0;
    if ((unsigned)x < (unsigned)lt->w && (unsigned)y < (unsigned)lt->h) {
        uint16_t *p = &lt->l[y * lt->w + x];
        *p = (uint16_t)(*p + (ink - *p) * cov / 255);
    }
}

void light_fill(light_t *lt, int ink);                                   /* all of the piece */
void light_bar(light_t *lt, int x, int y, int w, int h, int ink);
void light_line(light_t *lt, float x0, float y0, float x1, float y1, float w, int ink);   /* round ends */
void light_ring(light_t *lt, float cx, float cy, float r, float w, int ink);
void light_disc(light_t *lt, float cx, float cy, float r, int ink);

/* a key: a face lit from above, soft corners, its top edge catching the light. on: the lamp behind it burns */
void light_key(light_t *lt, int x, int y, int w, int h, int on);
/* the ink of the words on a key: dark on a lit lamp */
static inline int light_key_ink(int on) { return on ? 0 : TEXT; }

/* a line of text, its capitals' feet on row y: from x, ending at x, round x. the fonts are monospaced */
void light_text(light_t *lt, int x, int y, const char *t, const font_t *f, int ink);
void light_text_r(light_t *lt, int x, int y, const char *t, const font_t *f, int ink);
void light_text_c(light_t *lt, int x, int y, const char *t, const font_t *f, int ink);
int  light_wide(const char *t, const font_t *f);
