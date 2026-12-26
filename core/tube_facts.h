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

/* the weather's pages: made at the end of ui_weather.c, which has its words and units */
void tube_now(const ui_t *u, side_now_t *s);
void tube_days(const ui_t *u, side_days_t *s);
void tube_station(const ui_t *u, side_station_t *s);

/* WIFI SCAN's, out of u->air. id: the loudest three's own numbers (air.h), in the order the page has them */
void tube_net(const ui_t *u, uint16_t id[3], side_net_t *s);
void tube_channels(const ui_t *u, side_channels_t *s);
void tube_talk(const ui_t *u, side_talk_t *s);
void tube_all(const ui_t *u, side_all_t *s);
void tube_radio(const ui_t *u, side_radio_t *s);

/* SKY's, at the end of ui_dome.c. id: 1 + each of the list's, as ui_t.dome_sel has it, 0 none */
void tube_star(const ui_t *u, uint16_t id[3], side_star_t *s);
void tube_heavens(const ui_t *u, side_heavens_t *g);
void tube_night(const ui_t *u, side_night_t *s);
const char *tube_daypart(void);
int  tube_dome_at(const ui_t *u, int *of);                 // which of what is up is shown, of how many. -1: it is down
void tube_dome_step(ui_t *u, int way);                     // the one before it, or after
void tube_dome_pick(ui_t *u, int id);                      // from 0; the same again: let go
void tube_dome_tap(ui_t *u, int x, int y);                 // the dome touched there, in the glass's pixels
void tube_dome_where(int id, float *x, float *y);          // where that one is on it, -1 nowhere

/* SET's pages after the look's, the window's own (the end of ui_pages.c). on: ON_*; page from 1. pages: how many in all, the
 * look's too; a press: the key i of the row, a rocker's 0 less and 1 more. one that opens the keyboard comes back here */
int  tube_set_pages(int on);
void tube_set_page(const ui_t *u, int on, int page, side_set_t *s);
void tube_set_press(ui_t *u, int on, int page, int row, int i, ui_cmd_t *cmd);

/* the keys and the finger, what of them the core knows. which: 0 the temperature's unit, 1 the pressure's, 2 the wind's */
int  tube_unit(const ui_t *u, int which);                  // the one in use, from 0; whether set or the country's own
int  tube_unit_set(const ui_t *u, int which);              // 1: set by hand
void tube_unit_key(ui_t *u, int which, int unit);          // this one; pressed again the country's own
void tube_net_tap(ui_t *u, int x, int y);                  // WIFI SCAN's picture touched there, in the glass's pixels
int  tube_list_most(const ui_t *u);                        // how far its list goes, in the layout's pixels

const sea_t *tube_sea(const ui_t *u, int under);                   // the ships' table if it is of the lens's middle, else NULL. under: as fresh as the ones behind the planes must be
void tube_sea_middle(const ui_t *u, float *lat, float *lon);       // where SHIPS looks
void tube_sea_via(const sea_t *s, const vessel_t *v, char *b, int sz);          // whose receivers heard them
void tube_ship(const sea_t *s, const vessel_t *v, uint32_t now, side_ship_t *g);     // v NULL: none
void tube_ship_name(const vessel_t *v, char *b, int sz);           // its name, else its radio's number; in a label (sz 13) else what it is
void tube_ship_what(const vessel_t *v, char *b, int sz);           // the card's second line: CARGO  ROTTERDAM
int  tube_ship_kind(const vessel_t *v);                            // SK_*
int  tube_ship_hue(const vessel_t *v);                             // its colour of the look's three: a tanker, the rest, passengers
#endif
