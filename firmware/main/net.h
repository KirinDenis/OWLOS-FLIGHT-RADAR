/* net - WiFi as a station and HTTPS GET. the WiFi keeps reconnecting by itself; a request is
 * blocking, one at a time, from the fetch task */
#pragma once
#include "store.h"

// how the board names itself to every server: OSM asks for a name it can tell apart
#define NET_USER_AGENT "OWLOS-Flight-Radar/" FLIGHT_VERSION " (+https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR)"

void net_start(const nets_t *l);             // nothing happens without a network
void net_reconnect(const nets_t *l);         // new WiFi settings, from the site or the screen: the first one first
int  net_up(void);                           // 1 = connected, has an address
int  net_why(void);                          // WHY_*: the network it is trying is not up because
void net_ssid(char *buf, int cap);           // the network it is on, or is trying
void net_ip(char *buf, int cap);
/* the time, for the radar's clock. asked as soon as the WiFi is up, whether or not the clock is drawn */
void     net_time_start(void);               // again does nothing: it keeps itself right from then on
uint32_t net_utc(void);                      // seconds since 1970, 0: not known yet
/* the screen's WiFi page: look round for networks. request starts it, poll (each frame) gets
 * it going when the driver lets it, get copies the list and says SCAN_* */
void net_scan_request(uint32_t now);
void net_scan_poll(uint32_t now);
int  net_scanning(void);                   /* the WiFi page's look round is not over */
int  net_scan_get(ap_t *out, int *n);
int  net_bssid(uint8_t *out);                    // the access point it is on, 6 bytes. 0: on none
/* GET url, the body goes to sink piece by piece as it arrives (only for status 200).
 * bearer = Authorization token or NULL. returns the bytes read, -1 if no connection or no
 * answer; *status = the HTTP status */
typedef void (*net_sink_fn)(void *ctx, const char *data, int len);
int  net_get(const char *url, const char *bearer, net_sink_fn sink, void *ctx, int *status);
void net_let_go(void);                                 /* the kept connections closed, their memory for something else (the 7"'s tube) */
/* (chipguyhere) since the last call: net_get requests on a kept connection, connections made */
void net_get_stats(uint32_t *reused, uint32_t *fresh);
/* the desktop's lines (ui.h nsrc_t): net_get notes each question and answer by the host asked; a request made
 * elsewhere (the map's tiles) notes its own. ask returns when, for answer. src -1: only the bytes counted */
uint32_t net_note_ask(int src, int bytes);
void net_note_answer(int src, int status, int bytes, uint32_t asked);
void net_sources(nsrc_t *src, uint32_t *in, uint32_t *out);   /* a copy for the screen, and the bytes since power on */
int  net_rssi(void);                         /* dBm of the network it is on, 0: none */
/* POST a small JSON body, the answer's body is not read. 0 = it went and an answer came, -1 not;
 * *status = the HTTP status */
int  net_post_json(const char *url, const char *body, int *status);
