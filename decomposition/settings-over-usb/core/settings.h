/* the settings of a small device, as one example of each kind: a group that changes together (a blob with a version),
 * the secrets apart (texts on their own keys), and a setting added later (a key of its own) */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define CFG_VERSION 2

/* what changes together, kept as one blob. fields are only ever added at the end */
typedef struct {
    uint16_t version;
    uint8_t theme;                                     /* 0 to 3 */
    uint8_t units;                                     /* 0 metric, 1 imperial */
    float lat, lon;                                    /* where the device stands */
    char name[24];                                     /* what it is called, UTF-8, up to 23 bytes */
    uint8_t bright;                                    /* 0 to 4. new in version 2 */
} cfg_t;

/* the secrets, each on a key of its own, never in the blob: an older firmware that cannot read a newer blob starts on
 * the defaults, and the WiFi must survive that, or the person has no way back */
typedef struct {
    char ssid[33];                                     /* up to 32 bytes, as WiFi allows */
    char pass[64];                                     /* 8 to 63 bytes, or none for an open network */
} secrets_t;

#define EVERY_DEFAULT 10

typedef struct {
    cfg_t cfg;
    secrets_t sec;
    uint16_t every;                                    /* seconds between readings: 1, 5, 10 or 60. added after the
                                                          blob, so it has its own key and needs no version */
} settings_t;

void settings_defaults(settings_t *s);

/* 1: v is one of every's steps */
int settings_every_ok(int v);

/* a SET's JSON over s, all of it or none: 1 and s changed, or 0 with why and s as it was */
int settings_apply(settings_t *s, const char *json, const char **why);

/* the settings as GET says them, a JSON object into out: 1, or 0 when cap is too small. never the password, only
 * whether one is kept. wifi and ip: what port_wifi_state says */
int settings_json(const settings_t *s, const char *wifi, const char *ip, char *out, size_t cap);
