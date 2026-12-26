/* glow: the demo window's own light, kept from one frame to the next, one byte a pixel: a phosphor. what a demo
 * draws there lights it, and every frame it fades by the afterglow's time, so whatever moves leaves a trail, as on a
 * tube. a demo that makes its whole picture again every frame (the plasma) keeps none.
 *
 * one byte, not the light's ten bits: on a classic ESP32 with no PSRAM the window's 198 x 240 is 47 KB so, and twice
 * that would not find room beside the strips. the dither of the looks hides the steps.
 * the window is at the screen's top left: a window's pixel is a screen pixel */
#pragma once
#include <stdint.h>
#include "light.h"

typedef struct {
    uint8_t *v;                /* w * h, row by row */
    int w, h;
} glow_t;

void glow_clear(glow_t *g);
/* dt ms gone by, an afterglow of tau ms: all of it multiplied by e^(-dt/tau) */
void glow_fade(glow_t *g, uint32_t dt_ms, uint32_t tau_ms);
/* a line of light added: a core w wide at amp, and a halo halo pixels out from the line's middle at amp_halo, fading
 * to nothing there. light adds up and stops at 255: where two lines meet, the joint burns brighter, as a beam's does */
void glow_line(glow_t *g, float x0, float y0, float x1, float y1, float w, int amp, float halo, int amp_halo);
void glow_dot(glow_t *g, float x, float y, float r, int amp);
/* the window's part of a piece as light: the glass's ground with the glow over it */
void glow_draw(const glow_t *g, light_t *lt);
/* the glass itself, a little lighter in the middle, as a tube's face is */
int glow_ground(int x, int y);

/* the demos' chance: one seed, the same numbers on every target */
static inline uint32_t glow_rand(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}
