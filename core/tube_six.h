/* the six instruments, see tube_six.c */
#pragma once
#include "tube_side.h"

#define SIX_X SIDE_X
#define SIX_Y 116
#define SIX_W 272
#define SIX_H 184

enum { L_WARNING, L_CAUTION, L_7700, L_7500, L_7600, L_CLOSE, L_LOST, L_GROUND, SIX_LAMPS };

int  six_still(const side_env_t *e, int lit, int rows);        // lit: a bit a light
int  six_lamps(void);                                          // the lights lit on the glass
void six_move(const side_env_t *e, const side_gauges_t *g, float dt, int all);  // all: into the piece begun, not to the glass
void six_said(side_gauges_t *g);        // of its two speeds, ias and mach, the one it did not say; neither: out of kt
void six_room(void *room);              // its SIDE_SIX_ROOM bytes; NULL: they are gone
