/* what the tube's side shows, out of the radar's own state (ui.h): the plane on the instruments, the time and the place, the
 * weather in the person's units. each fills all of its struct, so two of them can be compared as bytes */
#pragma once
#include "tube_side.h"
#include "ui.h"

#if RADAR_TUBE
void tube_status(const ui_t *u, int planes, side_status_t *s);     // planes: how many the lens has
void tube_sky(const ui_t *u, side_sky_t *s);
void tube_weather(const ui_t *u, side_weather_t *w);
void tube_gauges(const ui_t *u, const plane_t *p, uint32_t now, side_gauges_t *g);   // p NULL: none
void tube_name(const plane_t *p, char *b, int sz);                 // its flight, else its registration, else its address
void tube_what(const plane_t *p, char *b, int sz);                 // the card's second line: B738  EI-DCL  STN-SXF
int  tube_shows(const ui_t *u, const plane_t *p);                  // it is one the person wants to see: SET's LOWEST and HIGHEST
int  tube_shape(const plane_t *p);     // its silhouette: 0 a jet, 1 a big one, 2 one with a propeller
#endif
