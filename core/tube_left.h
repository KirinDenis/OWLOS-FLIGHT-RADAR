/* the left of the tube's glass while it is a page and not the lens: the weather's dial or its graphs, WIFI SCAN's pictures, SKY's dome.
 * drawn by the big face's own code (the ends of ui_weather.c, ui_air.c and ui_dome.c), a strip at a time, by two makers at once
 * (firmware/main/tube_page.c), into still pictures; what moves is worked out by the ui task for each picture and put over
 * a copy of it, not drawn by the makers. who may touch what: the plan is the ui task's, between two rounds of the makers,
 * and the drawing only reads it. ui_t there is a copy, still for the round.
 *
 * its colours are the tube's: DIGITAL's as the page has them, its own ones (the sky, the rain) too; a phosphor has but the
 * one, so there everything is that light, as bright as it was */
#pragma once
#include "font.h"
#include "gfx.h"
#include "ui.h"

#if RADAR_TUBE
#define LEFT_W  512                    // the side begins there
#define LEFT_DX 8                      // the graphs and the WiFi's square, 480 wide, stand so far in
#define LEFT_BIT 32                    // pixels of a row that go together: a line of the cache

/* what moves: a line with round ends, a dot where both are one place. or, by its kind: a glow, w its reach; a ring, x1 its
 * radius; the moon, x1 its radius, y1 its phase; words, their pen and their line's top. the glass's pixels */
enum { MARK_LINE, MARK_GLOW, MARK_RING, MARK_MOON, MARK_WORDS };
typedef struct {
    float x0, y0, x1, y1, w;
    uint32_t c;
    uint8_t a, over, kind;             // over: over what stands still too, not under it; words: with a dark rim
    const char *say;
    const font_t *font;
} mark_t;
#define MARKS 960                      // a whole sky of them; the weather has some hundred

void wxleft_close(void);                                   // its tables given back: none drawn after it
void wxleft_plan(const ui_t *u);
void wxleft_draw(ui_t *u, canvas_t *cv);                   // a strip. where a pixel's top byte is not 0 a mark goes under it
/* page: the one the still picture shows, WXP_*, whatever u is at by now */
int  wxleft_marks(const ui_t *u, int page, uint32_t now, mark_t *m, int most);           // how many
int  wxleft_pic(const ui_t *u, int page, uint32_t now, canvas_t *cv, int box[4]);        // the dial's middle, its small moving picture: x, y, w, h. cv NULL: only where. 0: none
void airleft_draw(ui_t *u, canvas_t *cv);                  // its plan is air_page_frame's (ui_frame)

/* SKY: the dome stands where the lens does, as large. what does not turn, the sky's colour and its rings, is the still picture;
 * the stars, their figures, the bodies, the names and the compass are marks: a finger turns them at every picture */
#define DOME_X 247
#define DOME_Y 240
#define DOME_R 224
enum { SHOW_NAMES = 1, SHOW_FIGURES = 2, SHOW_RINGS = 4 };
void skyleft_open(const ui_t *u);                          // the glass goes over to it, turned as it was left
void skyleft_show(int bits);                               // SHOW_*. the ui task's, as all but the drawing
void skyleft_turn(int finger, float up);                   // the way to be at its top, degrees; finger: one holds it there
uint32_t skyleft_key(const ui_t *u);                       // what the still picture is made of: another number, another picture
void skyleft_plan(const ui_t *u);
void skyleft_draw(const ui_t *u, canvas_t *cv);
int  skyleft_marks(const ui_t *u, uint32_t now, mark_t *m, int most, int *n);        // 0: they are as they were

/* the look: ramp its five colours (the dark, the glass, the quiet and the main one, white), colour which of the three,
 * light its lights' colours, 16 places of the dither by 1024, as dark as the picture is: k of 256 (gfx.h gfx_k). between
 * the rounds */
void left_look(const uint16_t (*light)[1024], const uint8_t (*ramp)[3], int colour, int digital, int k);
void left_theme(void);                 // the drawing has its colours from here on, till ui_frame sets the person's again

/* a row of a strip into a still picture's, out. back: a bit for each LEFT_BIT pixels that are not as the other one's, was.
 * cover, if any: a bit a pixel, where the marks go under */
uint32_t left_row(const uint32_t *px, int y, const uint16_t *was, uint16_t *out, uint8_t *cover);
void left_dark(uint16_t dark[4][4]);   // its pixels where the page has nothing, as left_row makes them: [y & 3][x & 3], x the left's

/* a piece of a frame, the rows y0 .. y1 - 1, to put what moves on: had, a bit for each LEFT_BIT pixels of a row it was put on */
/* stride, base: fb is not the frame but rows of it from base on, so many pixels a row; 0, 0: the frame. turned: fb is the
 * frame of a glass turned over (SET SCREEN), its pixels the other way round: each put where it shows the right way up.
 * x0: the glass's column of the left's pixel 0 on a frame, the left in the glass's middle (tube.c, its side away) */
typedef struct { uint16_t *fb; const uint8_t *cover; uint16_t *had; int y0, y1, stride, base, turned, x0; } left_piece_t;
void left_mark(const left_piece_t *p, const mark_t *m);
int  left_mark_box(const mark_t *m, int box[4]);           // the frame's pixels it may touch: x0 y0 x1 y1, the left's only. 0: none
void left_pic(const left_piece_t *p, const canvas_t *cv, const int box[4]);    // cv: drawn on nothing, so its top bytes say how much
#endif
