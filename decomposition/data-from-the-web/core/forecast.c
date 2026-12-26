/* forecast: see forecast.h. cut from OWLOS Flight Radar's core/wx_parse.c (MIT): object, field, number, array,
 * first_time and kind_of are its, two things are new here. a null is FC_NONE, not 0 (the radar draws it as 0), and
 * every array must close and the answer must end with its brace: a body cut after "6." would otherwise give 6.0 for
 * the last hour and be taken whole */
#include "forecast.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void forecast_url(char *buf, size_t cap, float lat, float lon)
{
    snprintf(buf, cap, "https://api.open-meteo.com/v1/forecast?latitude=%.1f&longitude=%.1f"
             "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m,"
             "wind_direction_10m"
             "&hourly=temperature_2m,weather_code,precipitation"
             "&timezone=auto&timeformat=unixtime&forecast_hours=%d",
             (double)(roundf(lat * 10.0f) / 10.0f), (double)(roundf(lon * 10.0f) / 10.0f), FC_HOURS);
}

/* the body of the object "name":{...}: where it starts, NULL if it is not there */
static const char *object(const char *json, const char *name)
{
    char key[40];
    snprintf(key, sizeof key, "\"%s\":{", name);
    const char *p = strstr(json, key);
    return p ? p + strlen(key) : NULL;
}

/* where "name": stands inside the flat object at obj (before its closing brace), past the colon and tail */
static const char *field(const char *obj, const char *name, const char *tail)
{
    if (!obj) {
        return NULL;
    }
    char key[40];
    snprintf(key, sizeof key, "\"%s\":%s", name, tail);
    const char *p = strstr(obj, key), *end = strchr(obj, '}');
    if (!p || (end && p > end)) {
        return NULL;
    }
    return p + strlen(key);
}

/* a number: 0 when it is not there, 1 with *out NAN for a null */
static int number(const char *obj, const char *name, float *out)
{
    const char *p = field(obj, name, "");
    if (!p) {
        return 0;
    }
    if (!strncmp(p, "null", 4)) {
        *out = NAN;
        return 1;
    }
    char *e;
    *out = strtof(p, &e);
    return e != p;
}

/* an array of numbers, up to n of them, a null as NAN: how many came. -1 when it does not close, a body cut in it */
static int array(const char *obj, const char *name, float *out, int n)
{
    const char *p = field(obj, name, "[");
    if (!p) {
        return 0;
    }
    int i = 0;
    while (*p && *p != ']') {
        float v;
        if (*p == 'n') {
            if (strncmp(p, "null", 4)) {
                return -1;                    /* a body cut at "nu": 4 more would step past its end */
            }
            v = NAN;
            p += 4;
        } else {
            char *e;
            v = strtof(p, &e);
            if (e == p) {
                return -1;
            }
            p = e;
        }
        if (i < n) {
            out[i] = v;
        }
        i++;
        if (*p == ',') {
            p++;
        }
    }
    return *p == ']' ? (i < n ? i : n) : -1;
}

/* the first of an array of whole numbers: the times, seconds since 1970, too big for a float's digits */
static uint32_t first_time(const char *obj)
{
    const char *p = field(obj, "time", "[");
    return p ? (uint32_t)strtoul(p, NULL, 10) : 0;
}

/* the WMO weather code in a few kinds */
static uint8_t kind_of(float code)
{
    const int c = isnan(code) ? 3 : (int)code;
    if (c <= 1) {
        return FC_CLEAR;                      /* 0 clear, 1 mainly clear */
    }
    if (c == 2) {
        return FC_PARTLY;
    }
    if (c == 3) {
        return FC_CLOUDY;
    }
    if (c == 45 || c == 48) {
        return FC_FOG;
    }
    if (c >= 51 && c <= 57) {
        return FC_DRIZZLE;
    }
    if ((c >= 61 && c <= 67) || (c >= 80 && c <= 82)) {
        return FC_RAIN;
    }
    if ((c >= 71 && c <= 77) || c == 85 || c == 86) {
        return FC_SNOW;
    }
    if (c >= 95) {
        return FC_STORM;
    }
    return FC_CLOUDY;
}

static int16_t tenths(float v)
{
    return isnan(v) || v < -3000.0f || v > 3000.0f ? FC_NONE : (int16_t)lroundf(v * 10.0f);
}

static int16_t whole(float v)
{
    return isnan(v) || v < -30000.0f || v > 30000.0f ? FC_NONE : (int16_t)lroundf(v);
}

/* the answer's own end: its last brace, spaces after it allowed */
static int ends_whole(const char *json)
{
    size_t n = strlen(json);
    while (n > 0 && (json[n - 1] == ' ' || json[n - 1] == '\n' || json[n - 1] == '\r' || json[n - 1] == '\t')) {
        n--;
    }
    return n > 0 && json[n - 1] == '}';
}

int forecast_parse(const char *json, forecast_t *f)
{
    if (!ends_whole(json)) {
        return 0;
    }
    const char *cur = object(json, "current"), *hr = object(json, "hourly");
    if (!cur || !hr) {
        return 0;                             /* an error answer, {"error":true,"reason":...}, is this */
    }
    forecast_t n;
    memset(&n, 0, sizeof n);
    float v, a[FC_HOURS];
    n.hour0_utc = first_time(hr);
    const char *ct = field(cur, "time", "");   /* read whole, as the times above */
    n.now_utc = ct ? (uint32_t)strtoul(ct, NULL, 10) : 0;
    if (!n.hour0_utc || !n.now_utc) {
        return 0;
    }
    n.utc_offset_s = number(json, "utc_offset_seconds", &v) && !isnan(v) ? (int32_t)lroundf(v) : 0;
    n.now_t10 = number(cur, "temperature_2m", &v) ? tenths(v) : FC_NONE;
    n.feels10 = number(cur, "apparent_temperature", &v) ? tenths(v) : FC_NONE;
    n.humidity = number(cur, "relative_humidity_2m", &v) ? whole(v) : FC_NONE;
    n.wind_kmh = number(cur, "wind_speed_10m", &v) ? whole(v) : FC_NONE;
    n.wind_from = number(cur, "wind_direction_10m", &v) ? whole(v) : FC_NONE;
    n.now_kind = number(cur, "weather_code", &v) ? kind_of(v) : FC_CLOUDY;
    /* all 24 hours of each, or no answer: a forecast with an hour missing would put every hour after it an hour
     * early */
    if (array(hr, "temperature_2m", a, FC_HOURS) != FC_HOURS) {
        return 0;
    }
    for (int i = 0; i < FC_HOURS; i++) {
        n.t10[i] = tenths(a[i]);
    }
    if (array(hr, "weather_code", a, FC_HOURS) != FC_HOURS) {
        return 0;
    }
    for (int i = 0; i < FC_HOURS; i++) {
        n.kind[i] = kind_of(a[i]);
    }
    if (array(hr, "precipitation", a, FC_HOURS) != FC_HOURS) {
        return 0;
    }
    for (int i = 0; i < FC_HOURS; i++) {
        n.rain10[i] = isnan(a[i]) ? FC_NONE : a[i] <= 0.0f ? 0 : tenths(a[i] > 500.0f ? 500.0f : a[i]);
    }
    *f = n;
    return 1;
}

const char *forecast_kind_name(int kind)
{
    static const char *const NAME[FC_KINDS] = {
        "CLEAR", "PARTLY CLOUDY", "CLOUDY", "FOG", "DRIZZLE", "RAIN", "SNOW", "THUNDER",
    };
    return kind >= 0 && kind < FC_KINDS ? NAME[kind] : "?";
}
