/* air_radio - the radio under the desk's WIFI SCAN (core/air.h): while that is on the screen it goes to one channel
 * after another, listens there for a moment and comes back, the board still on its network all the while */
#pragma once
#include "ui.h"
#include "air.h"

#if DESK_SQUARE
/* the screen's task */
void air_radio_run(int on);                /* each frame: whether it is to listen. off: its memory goes back */
void air_radio_stay(int ch, int much);     /* a network picked: its channel every other time, much: three times of four. 0: none */
const air_visit_t *air_radio_next(void);   /* the oldest visit not taken yet, NULL: none. air_radio_taken after it */
void air_radio_taken(void);
/* net.c's */
int  air_radio_away(void);                 /* it listens on a channel now: no joining meanwhile */
void air_radio_asking(int on);             /* a server is asked, its answer comes: longer at home between two visits */
int  air_radio_back(int ok);               /* a scan ended: 1 it was this one's */
#endif
