/* what the tube's side shows, out of the radar's own state (ui.h): the plane on the instruments, or the ship, the time and the
 * place, the weather in the person's units. each fills all of its struct, so two of them can be compared as bytes */
#pragma once
#include "tube_side.h"
#include "ui.h"

#if RADAR_TUBE
void tube_status(const ui_t *u, const sea_t *sea, int n, side_status_t *s);     // n: how many the lens has. on SHIPS: of sea's, NULL none yet
void tube_sky(const ui_t *u, side_sky_t *s);
void tube_weather(const ui_t *u, side_weather_t *w);
void tube_gauges(const ui_t *u, const plane_t *p, uint32_t now, side_gauges_t *g);   // p NULL: none
void tube_name(const plane_t *p, char *b, int sz);                 // its flight, else its registration, else its address
void tube_what(const plane_t *p, char *b, int sz);                 // the card's second line: B738  EI-DCL  STN-SXF
int  tube_shows(const ui_t *u, const plane_t *p);                  // it is one the person wants to see: SET's LOWEST and HIGHEST
int  tube_shape(const plane_t *p);     // its silhouette: 0 a jet, 1 a big one, 2 one with a propeller

const sea_t *tube_sea(const ui_t *u, int under);                   // the ships' table if it is of the lens's middle, else NULL. under: as fresh as the ones behind the planes must be
void tube_sea_middle(const ui_t *u, float *lat, float *lon);       // where SHIPS looks
void tube_sea_via(const sea_t *s, const vessel_t *v, char *b, int sz);          // whose receivers heard them
void tube_ship(const sea_t *s, const vessel_t *v, uint32_t now, side_ship_t *g);     // v NULL: none
void tube_ship_name(const vessel_t *v, char *b, int sz);           // its name, else its radio's number; in a label (sz 13) else what it is
void tube_ship_what(const vessel_t *v, char *b, int sz);           // the card's second line: CARGO  ROTTERDAM
int  tube_ship_kind(const vessel_t *v);                            // SK_*
int  tube_ship_hue(const vessel_t *v);                             // its colour of the look's three: a tanker, the rest, passengers
#endif
