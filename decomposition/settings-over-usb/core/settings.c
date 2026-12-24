#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "json.h"
#include "line.h"
#include "port.h"

void settings_defaults(settings_t *s)
{
    memset(s, 0, sizeof *s);
    s->cfg.version = CFG_VERSION;
    strcpy(s->cfg.name, "owl");
    s->cfg.bright = 2;
    s->every = EVERY_DEFAULT;
}

int settings_every_ok(int v)
{
    return v == 1 || v == 5 || v == 10 || v == 60;
}

/* a whole number from lo to hi under key. 1: fine, taken into *v when it is there. 0: there, and not such a number */
static int whole(const char *j, const char *key, int lo, int hi, int *v)
{
    double d;
    if (!json_has(j, key)) {
        return 1;
    }
    /* the range first: a double far out of an int's range must not be cast to one */
    if (!json_num(j, key, &d) || d < lo || d > hi || d != floor(d)) {
        return 0;
    }
    *v = (int)d;
    return 1;
}

/* a place on Earth under key, from -lim to lim degrees. 1: fine. 0: there, and not such a number */
static int degrees(const char *j, const char *key, double lim, float *v)
{
    double d;
    if (!json_has(j, key)) {
        return 1;
    }
    if (!json_num(j, key, &d) || d < -lim || d > lim) {
        return 0;
    }
    *v = (float)d;
    return 1;
}

int settings_apply(settings_t *s, const char *j, const char **why)
{
    settings_t t = *s;                                 /* a copy: nothing of a SET is taken unless all of it is fine */
    int v, ok = 0;
    *why = NULL;

    if (json_has(j, "name")) {
        char name[sizeof t.cfg.name];
        if (json_str(j, "name", name, (int)sizeof name) != 1 || !name[0]) {
            *why = "name is 1 to 23 bytes of text";
            goto out;
        }
        memcpy(t.cfg.name, name, sizeof name);
    }
    if (!degrees(j, "lat", 90, &t.cfg.lat) || !degrees(j, "lon", 180, &t.cfg.lon)) {
        *why = "home is not on Earth";
        goto out;
    }
    v = t.cfg.theme;
    if (!whole(j, "theme", 0, 3, &v)) {
        *why = "theme is 0 to 3";
        goto out;
    }
    t.cfg.theme = (uint8_t)v;
    v = t.cfg.units;
    if (!whole(j, "units", 0, 1, &v)) {
        *why = "units is 0 (metric) or 1 (imperial)";
        goto out;
    }
    t.cfg.units = (uint8_t)v;
    v = t.cfg.bright;
    if (!whole(j, "bright", 0, 4, &v)) {
        *why = "bright is 0 to 4";
        goto out;
    }
    t.cfg.bright = (uint8_t)v;
    v = t.every;
    if (!whole(j, "every", 1, 60, &v) || !settings_every_ok(v)) {
        *why = "every is 1, 5, 10 or 60 seconds";
        goto out;
    }
    t.every = (uint16_t)v;

    if (json_has(j, "ssid")) {
        /* cut is not fine for a network's name: a name one letter short is another network */
        if (json_str(j, "ssid", t.sec.ssid, (int)sizeof t.sec.ssid) != 1) {
            *why = "ssid is up to 32 bytes of text";
            goto out;
        }
        if (!t.sec.ssid[0]) {
            t.sec.pass[0] = 0;                         /* no network: its password goes with it */
        }
    }
    if (json_has(j, "pass")) {
        if (json_str(j, "pass", t.sec.pass, (int)sizeof t.sec.pass) != 1 ||
            (t.sec.pass[0] && strlen(t.sec.pass) < 8)) {
            *why = "pass is 8 to 63 bytes, or none for an open network";
            goto out;
        }
        if (t.sec.pass[0] && !t.sec.ssid[0]) {
            *why = "a password needs a network: send ssid with it";
            goto out;
        }
    }
    *s = t;
    ok = 1;
out:
    line_wipe(&t.sec, sizeof t.sec);                   /* the copy's password is not left on the stack */
    return ok;
}

/* text added to out. 1, or 0 when it does not fit */
static int add(char *out, size_t cap, const char *text)
{
    size_t n = strlen(out), k = strlen(text);
    if (n + k >= cap) {
        return 0;
    }
    memcpy(out + n, text, k + 1);
    return 1;
}

int settings_json(const settings_t *s, const char *wifi, const char *ip, char *out, size_t cap)
{
    char nums[160];
    if (cap < 2) {
        return 0;
    }
    out[0] = 0;
    snprintf(nums, sizeof nums, ",\"lat\":%.5f,\"lon\":%.5f,\"theme\":%d,\"units\":%d,\"bright\":%d,\"every\":%d,\"ssid\":",
             (double)s->cfg.lat, (double)s->cfg.lon, s->cfg.theme, s->cfg.units, s->cfg.bright, s->every);
    return add(out, cap, "{\"name\":") && json_put_str(out, cap, s->cfg.name) && add(out, cap, nums) &&
           json_put_str(out, cap, s->sec.ssid) &&
           add(out, cap, s->sec.pass[0] ? ",\"pass_kept\":true,\"wifi\":" : ",\"pass_kept\":false,\"wifi\":") &&
           json_put_str(out, cap, wifi) && add(out, cap, ",\"ip\":") && json_put_str(out, cap, ip) &&
           add(out, cap, ",\"version\":") && json_put_str(out, cap, FIRMWARE_VERSION) && add(out, cap, "}");
}
