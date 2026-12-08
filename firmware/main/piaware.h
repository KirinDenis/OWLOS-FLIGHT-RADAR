/* piaware - MY PIAWARE, SET's third SOURCE (config.h RADAR_PIAWARE): the planes from a receiver on the home WiFi.
 * a PiAware (FlightAware's dump1090-fa) or readsb with tar1090 writes every plane it hears into aircraft.json,
 * about once a second, and serves it on the home network over plain HTTP. nobody types an address: the board
 * knocks on each address of its own network at the two ports such a receiver serves it on, asks the ones that
 * open for the file, and keeps the first that answers with planes. from the fetch task only */
#pragma once
#include "config.h"

#if RADAR_PIAWARE
void        piaware_start(void);   // the address found before, from the flash
const char *piaware_url(void);     // "http://192.168.1.50:8080/data/aircraft.json", "" none yet
int         piaware_find(void);    // looks round the network, up to ~30 s: 1 found (and kept), 0 not
void        piaware_forget(void);  // it stopped answering: looked for again next time
#else
/* the other boards: nothing, and the calls go with it */
static inline void        piaware_start(void) {}
static inline const char *piaware_url(void) { return ""; }
static inline int         piaware_find(void) { return 0; }
static inline void        piaware_forget(void) {}
#endif
