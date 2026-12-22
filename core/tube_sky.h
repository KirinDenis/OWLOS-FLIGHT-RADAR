/* the side's pages while the glass shows SKY, see tube_sky.c */
#pragma once
#include "tube_side.h"

enum { HV_DAY, HV_DARK, HV_DUSK, HV_MOON, HV_CLIMBS, HV_SINKS, HV_EYE, HV_LOW, HEAVEN_LAMPS };        // the observatory's lights

int  side_night_ahead(const side_night_t *s, int steps);               // so many steps of the reckoning; 1 when it is all there
void side_star(const side_env_t *e, const side_star_t *s);
void side_night(const side_env_t *e, const side_night_t *s);
int  side_night_at(int y);                                             // whose row is there: AST_*, -1 no one's
void side_sun(const side_env_t *e, const side_night_t *s);
void side_moon(const side_env_t *e, const side_night_t *s);
void side_heavens(const side_env_t *e, const side_heavens_t *g, float dt, int fresh);         // fresh: all of it again
int  side_heavens_ahead(const side_env_t *e, int lamps, int rows);     // its still part made ahead, rows of it

void civil_date(int64_t days, int *y, int *m, int *d);                 // ui_weather.c's
