/* the column beside the demo: the numbers, the chart, the keys (screen.h has where).
 *
 *   the numbers   the frames a second, big, and the time a frame takes, both of the last half second
 *   the chart     the time each frame took over the last 10 s, the slowest of each slice, "now" a dot at its right
 *   the keys      the demo (a tap: the next), the look (the next), and - and + round the demo's knob
 *
 * data stands still: the numbers change twice a second, the chart a slice at a time, a key when it is touched. only
 * what changed goes to the glass */
#pragma once
#include <stdint.h>
#include "light.h"

enum { KEY_DEMO, KEY_LOOK, KEY_LESS, KEY_MORE, KEYS, KEY_NONE = -1 };

/* what the keys say */
typedef struct {
    const char *demo, *look, *knob;
    int knob_v;
} hud_says_t;

void hud_start(void);
/* once a frame: now, and how long the last frame took from its start to its last pixel sent. back: the parts that
 * changed, bits of 1 << PART_* */
unsigned hud_frame(uint32_t now, uint32_t took_ms);
/* a piece of the column: of the part it lies in */
void hud_draw(light_t *lt, const hud_says_t *s);
/* a finger in the column. back: the key let go on itself, or KEY_NONE; *changed gets the parts it lit or put out */
int hud_touch(int x, int y, int down, unsigned *changed);
/* the key under x, y, or KEY_NONE */
int hud_key_at(int x, int y);
/* the middle of a key, for a test's finger */
void hud_key_middle(int k, int *x, int *y);

/* what the numbers say now, for a test */
int hud_fps10(void);                   /* frames a second, times 10 */
int hud_ms(void);
