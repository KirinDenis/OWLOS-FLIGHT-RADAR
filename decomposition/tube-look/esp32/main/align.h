/* the touch alignment: five crosses, a finger on each, and from then on the touch chip's numbers become screen
 * pixels. a resistive panel needs it, each sits a little differently on its glass. it is drawn in light, over the
 * scene's parts, which go on behind a dark veil */
#pragma once
#include <stdint.h>
#include "light.h"

typedef struct {
    float a, b, c;                    /* x = a rx + b ry + c */
    float d, e, f;                    /* y = d rx + e ry + f */
} align_t;

void align_start(void);
int align_active(void);
/* every frame while it is active, the touch as it reads: down, the chip's numbers. 1 once the fifth cross is in
 * and *out holds the new alignment */
int align_touch(int down, int rx, int ry, uint32_t now_ms, align_t *out);
/* over a piece of the scene, drawn already: the veil, the cross, the words. reads only, either core may draw it */
void align_draw(light_t *lt);
/* the chip's numbers to the screen's pixels */
void align_apply(const align_t *a, int rx, int ry, int *x, int *y);
/* is this a usable alignment, or junk from a blank memory */
int align_sane(const align_t *a);
