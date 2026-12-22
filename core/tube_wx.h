/* the side's pages while the glass shows the weather, see tube_wx.c */
#pragma once
#include "tube_side.h"

enum { ST_STORM, ST_PRESSURE, ST_AIR, ST_RADIATION, ST_RAIN, ST_SNOW, ST_FOG, ST_FROST, STATION_LAMPS };      // the first four as weather.h's warnings are

void side_now(const side_env_t *e, const side_now_t *s);
void side_days(const side_env_t *e, const side_days_t *s);
void side_station(const side_env_t *e, const side_station_t *g, float dt, int fresh);         // fresh: all of it again
int  side_station_ahead(const side_env_t *e, const side_station_t *g, int rows);              // its still part made ahead, rows of it
void sky_light(int kind, int night, float cx, float cy, float s);      // the sky as a small picture, into the piece begun
