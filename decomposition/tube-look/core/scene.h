/* the scene: a demo in its window and the column beside it. all a target knows of the picture: the board
 * (esp32/main/main.c), the PC (desktop/main.c) and the page (web/main.c) each call these, and nothing else.
 *
 *   scene_init(glow, col)    once: the memory it draws with, from the target (the window's glow, the look's table)
 *   scene_frame(now, took)   once a frame: keys pressed are done, the demo moves on to now, the numbers count the
 *                            frame. took: how long the frame before took, from its start to its last pixel sent
 *   scene_changed()          the parts to send this frame, bits of 1 << PART_* (screen.h): the demo's every frame,
 *                            the others only when something in them changed
 *   scene_draw(lt)           a piece of one part, in light. it only reads what scene_frame left: a part drawn in
 *                            strips of any height, or by two cores at once, comes out the same
 *   scene_pack(lt, out, sw)  the piece's light in the look's colours, RGB565
 *   scene_touch(x, y, down)  a finger, screen pixels: a press that begins in the window goes to the demo, one that
 *                            begins in the column to the keys, until it is lifted
 *   scene_all()              everything to be sent again: the glass lost it (a veil over it went, a screen start-up)
 *
 * time comes in as a number, a finger as a point, pixels leave through the pieces: the same C on all three */
#pragma once
#include <stdint.h>
#include "light.h"
#include "look.h"
#include "screen.h"

#define SCENE_GLOW_BYTES ((int)(DEMO_W * SCREEN_H))

void scene_init(uint8_t *glow, uint16_t (*col)[1024]);
void scene_frame(uint32_t now_ms, uint32_t took_ms);
unsigned scene_changed(void);
void scene_draw(light_t *lt);
void scene_pack(const light_t *lt, uint16_t *out, int swap);
void scene_touch(int x, int y, int down);
void scene_all(void);

/* what it shows, for the log and for a test */
const char *scene_demo(void);
const char *scene_look(void);
int scene_knob(void);
