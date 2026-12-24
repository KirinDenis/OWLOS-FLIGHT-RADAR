/* what a target gives the core. the board (esp32/), the PC (desktop/) and the page's twin (web/) each give these
 * five, and nothing in core/ knows which one it runs on */
#pragma once
#include <stddef.h>

#define FIRMWARE "settings-over-usb"
#define FIRMWARE_VERSION "0.1"

/* one line out to the cable. the target adds the newline */
void port_say(const char *line);

/* which build this is: the chip on a board (esp32, esp32c3, esp32s3), "pc", "twin" */
const char *port_build(void);

/* the board's MAC as 12 hex digits, no colons: a page that knows several boards tells them apart by it */
void port_mac(char out[13]);

/* join this network from now on, and keep trying. "" for ssid: the WiFi off. pass "" is an open network */
void port_wifi(const char *ssid, const char *pass);

/* "off", "joining", "up" (and its address in ip) or "down" */
const char *port_wifi_state(char *ip, size_t cap);
