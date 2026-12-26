/* a demo: what one of the four gives the scene, and all the scene knows of it. each is a classic of the old demos,
 * drawn in light: a picture in one number a pixel looks at home on a tube.
 *
 *   start(g)            chosen: from nothing. g is the window's glow, for a demo that keeps one
 *   frame(g, now, k)    once a frame: the world on to now, in steps of 10 ms; a demo with a glow fades it and draws
 *                       in it here. k is the knob, 1..5, what - and + change
 *   draw(g, lt, k)      a piece of the window: it only reads, so a strip of any height comes out the same
 *   touch(x, y, down)   a finger in the window, its pixels. down 0: lifted
 *
 * a demo's chance comes from its own seed, started again at start(): the same times give the same picture */
#pragma once
#include <stdint.h>
#include "glow.h"
#include "light.h"

#define DEMO_TICK_MS 10
#define KNOB_MIN     1
#define KNOB_MAX     5

typedef struct {
    const char *name;          /* on its key */
    const char *knob;          /* what the knob is, beside its number */
    int knob_start;            /* where the knob stands when the demo is first chosen */
    void (*start)(glow_t *g);
    void (*frame)(glow_t *g, uint32_t now, int knob);
    void (*draw)(const glow_t *g, light_t *lt, int knob);
    void (*touch)(int x, int y, int down);
} demo_t;

extern const demo_t DEMO_VECTOR;       /* a four-dimensional cube turning, lines with a halo, as a vector screen */
extern const demo_t DEMO_STARS;        /* stars flying at you; the finger steers */
extern const demo_t DEMO_PLASMA;       /* sines added up, flowing; the finger moves one */
extern const demo_t DEMO_FIRE;         /* fire rising from the floor; the finger throws sparks */
