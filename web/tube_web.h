/* tube_web - the board under the 7"'s radar in the site's page (RADAR_TUBE), see tube_web.c: what twin.c asks of it */
#pragma once
#include <stdint.h>
#include "map.h"

int  tube_web_ahead(void);                             // the last picture is still to come on the glass: no new one yet
const uint16_t *tube_web_picture(void);                // the newest picture the tube gave the panel, RGB565, GFX_PW x GFX_PH

/* the tiles the tube asked for (tiles_fetch) go to the page in rounds, through twin.c's twin_map_* */
int  tube_web_ask(tile_id_t *to, int most);            // those wanted, now the page's to fetch: how many
void tube_web_came(const tile_id_t *t, const uint8_t *png, int len);
int  tube_web_end(void);                               // the round is over, the rest asked again later. 1: some came
