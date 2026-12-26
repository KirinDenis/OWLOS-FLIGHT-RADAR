/* the tube's glass while the lens is not on it: the weather, WIFI SCAN or SKY at the left, tube.c's side beside it as beside the
 * lens. tube.c's own: it has the screen, the frames, the tasks and the memory, and calls these.
 *
 * a round: the ui task works out what the page shows and takes a copy of ui_t; the makers (tube.c's "ground" tasks, one a
 * core, below everything else) draw that a strip at a time in the internal RAM into one of two still pictures, while the
 * other is shown: a page comes whole, however long it took. a picture: each core, on its half of the frame, puts back what
 * moved over it, takes what differs in the still picture's new one, and puts what moves over it again. so the rain falls and
 * the needles go 34 times a second, though the page itself is made some five or ten times */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "ui.h"

#if RADAR_TUBE
size_t page_room(void);                // the bytes of PSRAM it wants, on a cache line
#define PAGE_STRIP (GFX_PW * 4 * sizeof(uint32_t))         // and of the internal RAM, twice

/* kind: ON_WEATHER, ON_AIR or ON_SKY; buf: the panel's three frames; turned: the glass is turned over (SET SCREEN) */
void page_open(int kind, void *room, uint16_t *const buf[3], uint32_t *strip0, uint32_t *strip1, int turned);
void page_close(void);                 // back when no maker is at it
void page_bands(void *at, size_t n);   // SKY's rows in the internal RAM, before page_open: n bytes there. none: slower

int  page_busy(void);                  // the makers are at a round. below: only while they are not
int  page_take(void);                  // what they made is the one shown from here on. 1: the first in other colours (page_look)
int  page_due(const ui_t *u, uint32_t now);                // it is old
int  page_round(ui_t *u, uint32_t now);                    // the next one: then both makers are to be woken. 0: the one there is as good
void page_look(void);                  // other colours (tube_left.h left_look): a round is due

void page_make(int part);              // a maker's: its share of the round

int  page_moves(const ui_t *u, uint32_t now);              // what moves, for the picture shown at now. 1: all of the left anew
void page_paint(int f);                // the frame has something else on it: all of the left again
int  page_half(int core, int f);       // a core's half of a picture. 0: nothing of it was new, and nothing written
/* the glass's column of the left's pixel 0: the left in the glass's middle with tube.c's side away, what is round it tube.c's.
 * between pictures; each frame then to be painted again (page_paint) */
void page_place(int x0);
const uint16_t *page_still(void);      // the still picture shown, LEFT_W a row: what is under what tube.c puts over the left
void page_said(uint32_t *rounds, uint32_t *ms, int *marks);                    // for the log: since it was asked last

/* n pixels from pixel i (y * GFX_PW + x) of a frame, as from has them, into the frame fb. turned: the frame of a glass
 * turned over has its pixels the other way round, so the run goes to the other end of it, back to front */
void frame_run(uint16_t *fb, int i, const uint16_t *from, int n, int turned);
#endif
