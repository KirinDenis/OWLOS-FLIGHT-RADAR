/* the screen and its four parts, laid out by the golden section. the demo takes 0.618 of the width; the column
 * beside it is cut 0.618 / 0.382 down, and its upper piece again: the numbers, the chart, the keys.
 *
 *   320 x 240:  demo 198 x 240 | numbers 122 x 57
 *                              | chart   122 x 91
 *                              | keys    122 x 92
 *
 * a part is what goes to the glass as one window: one that did not change is not drawn again (scene.h) */
#pragma once

#ifndef SCREEN_W
#define SCREEN_W 320
#endif
#ifndef SCREEN_H
#define SCREEN_H 240
#endif

#define PHI_OF(v)  (((v) * 618 + 500) / 1000)          /* the larger piece of v */
#define DEMO_W     PHI_OF(SCREEN_W)
#define SIDE_X     DEMO_W
#define SIDE_W     (SCREEN_W - DEMO_W)
#define UPPER_H    PHI_OF(SCREEN_H)                     /* the numbers and the chart */
#define HUD_H      (UPPER_H - PHI_OF(UPPER_H))          /* the smaller piece of it */
#define CHART_H    (UPPER_H - HUD_H)
#define KEYS_H     (SCREEN_H - UPPER_H)

enum { PART_DEMO, PART_HUD, PART_CHART, PART_KEYS, PARTS };

typedef struct {
    int x, y, w, h;
} rect_t;

static const rect_t PART_AT[PARTS] = {
    { 0, 0, DEMO_W, SCREEN_H },
    { SIDE_X, 0, SIDE_W, HUD_H },
    { SIDE_X, HUD_H, SIDE_W, CHART_H },
    { SIDE_X, UPPER_H, SIDE_W, KEYS_H },
};

static inline int rect_has(const rect_t *r, int x, int y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}
