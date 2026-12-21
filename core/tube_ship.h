/* a ship's six instruments, see tube_ship.c */
#pragma once
#include "tube_side.h"

enum { SL_MOVING, SL_ANCHOR, SL_MOORED, SL_AGROUND, SL_NOCMD, SL_LIMITED, SL_FISHING, SL_SILENT, SHIP_LAMPS };

int  ship_still(const side_env_t *e, int lit, int rows);       // as six_still, for the ship's page
int  ship_lamps(void);                                         // the lights lit on the glass
void ship_move(const side_env_t *e, const side_ship_t *g, float dt, int all);
void ship_seen(const side_ship_t *g, char *t, int n);          // what of it one would see at night from here, in words
