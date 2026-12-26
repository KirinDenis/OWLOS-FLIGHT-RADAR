/* the test card: one simple picture for every screen, the same code on each. it says what this build is, and it
 * makes a wrong screen start-up plain at once:
 *
 *   the board's name, its chip and the file that drives its screen, the screen's size and shape
 *   eight bars with their letters under them, R G B W C M Y K. a red bar over an R that shows blue: the colours'
 *     order is the wrong way round. a black one that shows white: the panel's inversion is wrong
 *   eight grey steps from black to white: on glass the dither between them, on paper the four greys they become
 *   a frame at the edge (a ring on round glass) and a mark at the top middle: a picture that is cut off, moved or
 *     upside down shows it
 *   on glass a ball that bounces and the frames a second; on paper how many times it has been printed
 *   for the first 8 s on a board sold with more than one screen: SCREEN WRONG? PRESS BOOT, and which one it is now
 *
 * the layout comes from the screen's size alone (GFX_W, GFX_H, GFX_ROUND, GFX_PAPER), by the golden section: the
 * words take 0.618 of the height, the bars and the steps the rest */
#pragma once
#include <stdint.h>
#include "gfx.h"

#define CARD_HINT_MS 8000             /* how long the BOOT card stays */

/* what the build is: the board's name as boards.txt has it, its chip, the file driving its screen */
void card_init(const char *board, const char *chip, const char *driver);
/* a frame: the time; count, the frames a second times 10, -1 for not known (on paper how many prints); the name
 * of the screen start-up in use, or ""; how long the BOOT card has still to show, 0 for none */
void card_frame(uint32_t now_ms, int count, const char *screen, uint32_t hint_ms);
/* a strip of it. reads only what card_frame left: any strip height, either core, the same picture */
void card_strip(canvas_t *cv);

/* the boxes this frame's words take: the PC checks that each is on the glass and that none lies over another of
 * its layer (0 the card, 1 the BOOT card over it) */
typedef struct {
    int x, y, w, h, layer;
} card_box_t;
int card_words(const card_box_t **boxes);
