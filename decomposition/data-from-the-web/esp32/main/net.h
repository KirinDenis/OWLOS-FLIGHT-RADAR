/* net: the WiFi, joined and joined again, and one question over HTTPS at a time.
 * cut from OWLOS Flight Radar's firmware/main/net.c (MIT), the part for the boards without PSRAM: one network
 * instead of a list, no looking round, no connection kept between questions */
#pragma once
#include "answer.h"

/* the radar names itself so, with its version and where to read about it. a firmware of your own: your name and a
 * page of yours. a free service asks it of its clients, and it is how it finds you instead of blocking you */
#define NET_USER_AGENT "data-from-the-web/1 (an ESP32-SKILLS decomposition)"

/* the WiFi driver up, and the network joined: ssid "" for none set yet */
void net_start(const char *ssid, const char *pass);
/* another network, from the keys typed in: the old one left */
void net_join(const char *ssid, const char *pass);
/* NET_* (screen.h) */
int net_state(void);
void net_name(char *buf, int cap);
int net_rssi(void);

/* GET url into a, the body only when the status is 200. *status the HTTP status, 0 when no answer came. back: the
 * body's bytes, -1 for no answer or one that broke off in the middle, which is no answer either */
int net_get(const char *url, answer_t *a, int *status);
