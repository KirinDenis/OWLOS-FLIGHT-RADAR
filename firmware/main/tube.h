/* tube - the RADAR and the SHIPS apps on the 7" (config.h RADAR_TUBE): a cathode ray tube over the real map, its instruments beside it.
 * the board draws every pixel of the lens anew each picture, some 34 a second, on both cores, straight into the panel's
 * frames: no strips, no background, no moving layer while it has the screen. the WEATHER, WIFI SCAN and SKY apps stand on the same
 * glass, a page of theirs in the lens's place (tube_page.h) */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "config.h"

/* the tube's settings, kept by themselves (store.c): a changed struct a new version */
#define TUBE_SET_VERSION 5
// behind: since version 2, the weather's and the WiFi's own pages since 3, SKY's page and what its dome shows since 4, the
// windows whose side is put away since 5 (a bit each, tube.c AWAY_*)
typedef struct { uint8_t version, look, colour, labels, lines, rings, speed, page, behind, page_wx, page_air, page_sky, sky_show, away; } tube_set_t;

#if RADAR_TUBE
#include "map.h"
#include "ui.h"

/* once, at the start, while the internal RAM is still in one piece: a and b, the buffers of the moving layer's band and of
 * the background's strip, are the tube's while it has the screen, 0 again after */
void tube_begin(void *a, size_t na, void *b, size_t nb);

/* a pass of the ui task. 1: the tube has the screen and drew a picture, which takes as long as the picture is shown.
 * 0: not the tube's page, the pages are drawn as ever. -1: the same, and what is on the glass is the tube's or gone: a
 * whole new background is wanted. busy: the background task is at it */
int  tube_frame(ui_t *u, uint32_t now, int busy);

/* a touch sample, in the panel's pixels; 1: the tube took it */
int  tube_touch(ui_t *u, ui_cmd_t *cmd, int down, int x, int y, uint32_t t);

int  tube_on(void);                    // it has the screen
int  tube_waits(const ui_t *u);        // it is about to: no background is begun any more
int  tube_behind(void);                // the ships are wanted behind the planes
float tube_lens_km(const fr_cfg_t *c, float lat);      // the lens's radius at the range the settings have
void tube_map_km(const fr_cfg_t *c, float lat, float *km_e, float *km_n);    // MAP's left: how far east and north it reaches
float tube_map_far(void);              // MAP's glass to its farthest corner, in the lens's radii: the planes are asked for that far
float tube_lens_far(void);             // and the radar's: 1.6 past the lens, or all of the glass's with its side away
void tube_tiles(int most, int refused);   // the fetch task: the map's tiles there are not yet, so many of them. refused: none for home
/* the board's one map (core/map.h), as the desk and the MAP app read it: the middle 800 x 480 of it, home in its middle. made here
 * whenever they are on the screen without it; the lens has the same */
const map_t *tube_map(void);
int  tube_map_asks(void);              // 1, once: it wants tiles there are not, the fetch task is to look
/* what the windows keep for themselves, as it stands: their SETs, the side's pages and where it is away, the way SKY faces, the
 * planes or the ships on MAP, dark or light. the board and its twin on the site keep them the same: OWLOS SIDE has the pages,
 * GET and SET the rest (main.c) */
typedef struct { tube_set_t set; int16_t dome_up; uint8_t map_ships, map_light; } tube_own_t;
enum { TUBE_PAGES = 1, TUBE_REST = 2 };
void tube_own(const ui_t *u, tube_own_t *o);
int  tube_own_go(ui_t *u, const tube_own_t *o, uint32_t t);           // 1: the planes or the ships are to be asked for. a value there is none of: as it was
int  tube_own_differ(const tube_own_t *a, const tube_own_t *b);       // TUBE_*
int  tube_own_json(const tube_own_t *o, char *b, size_t room);        // the rest, by their names in GET and SET, a comma first
void tube_log(void);                   // its counters, for the 10 s log
void tube_ship_pick(ui_t *u, uint32_t mmsi);   // a ship picked on the other side of the cable. 0: let go
#if RADAR_WEB                          // the site's panel round the twin (web/twin.c)
int  tube_side_bit(void);              // the window's own in tube_set_t away
#endif
#endif
