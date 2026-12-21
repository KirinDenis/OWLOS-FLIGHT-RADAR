/* the light the side's pages are drawn in: a piece of the column at a time, 0..1023 a pixel, then into the look's colours
 * and to the glass. tube_side.c has it, tube_pages.c draws with it too. places are the screen's own */
#pragma once
#include "font.h"
#include "tube_side.h"

#define L       SIDE_X                 // the column, 272 wide, as far from the glass's edge as the frame has it
#define R       784
#define MID_Y   80                     // the pages' part of it: under the time, over the keys
#define MID_H   320
#define SET_ROW 63                     // a question of SET's
#define DIM     400                    // a word that says what a number is
#define TEXT    820
#define BRIGHT  1010
#define FACE    118                    // a key's face; the lit one's
#define LIT     690

void part_rows(int y0, int h);                         // a piece of the column begun: rows y0.., h of them, dark glass
void part_on(int y0, int h);                           // the same, what is in it left there
void part_colour(const side_env_t *e);                 // its light into colours; the planes go over it, in theirs
void part_close(const side_env_t *e);                  // to the glass, only the strips that changed

void part_box(const side_env_t *e, int x0, int x1);    // or only its columns x0..x1
uint16_t *part_light(int y);                           // a row's light
uint16_t *part_glass(int y);                           // and its colours

// colours straight to the glass, w of a row; then the rows y0..y1 given to the panel, all at once
void glass_row(const side_env_t *e, int y, int x, int w, const uint16_t *from);
void glass_done(const side_env_t *e, int y0, int y1);
uint32_t lamp_colour(const side_env_t *e, int l);      // a light's colour in full, 0xRRGGBB

void put(int x, int y, int ink, int cov);              // cov of 255
void ink_bar(int x, int y, int w, int h, int ink);
void line(float x0, float y0, float x1, float y1, float w, int ink);
void ring(float cx, float cy, float r, float w, int ink);
void disc(float cx, float cy, float r, int ink);
void face(int x, int y, int w, int h, int on, int left, int right);

// a line of text, its capitals' feet on the row y; ending at x; round x
void text(int x, int y, const char *t, const font_t *f, int ink);
void text_r(int x, int y, const char *t, const font_t *f, int ink);
void text_c(int x, int y, const char *t, const font_t *f, int ink);
int  wide(const char *t, const font_t *f);
void number(char *t, size_t n, int v);                 // 36,000
int  ink_on(int on);

// a plane's silhouette in the colours, as the lens draws it: size its nose's way from the middle, turn in degrees
void plane(const side_env_t *e, int shape, int hue, float turn, int cx, int cy, float size);
