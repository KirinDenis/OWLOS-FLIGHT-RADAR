/* forecast: Open-Meteo's answer into a forecast_t. the question asks for now and the next 24 hours, an hour at a
 * time, and the answer is a flat object of numbers and arrays of numbers, about 1.3 KB: held whole in a fixed buffer
 * and read by name, with no JSON library. what the answer did not give (a null) stays "not given", never 0.
 * cut from OWLOS Flight Radar's core/wx_parse.c (MIT), where its WEATHER look reads the same answer with more in it */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define FC_HOURS 24
#define FC_NONE  INT16_MIN        /* a number the answer did not give */

enum { FC_CLEAR, FC_PARTLY, FC_CLOUDY, FC_FOG, FC_DRIZZLE, FC_RAIN, FC_SNOW, FC_STORM, FC_KINDS };

typedef struct {
    uint32_t now_utc;             /* "current": the quarter of an hour it stands for, seconds since 1970. 0: none */
    uint32_t hour0_utc;           /* the first hour of the 24, on the hour */
    int32_t  utc_offset_s;        /* the place's clock: seconds ahead of UTC */
    int16_t  now_t10, feels10;    /* tenths of a degree C, or FC_NONE */
    int16_t  wind_from;           /* degrees it blows from, or FC_NONE */
    int16_t  wind_kmh;            /* or FC_NONE */
    int16_t  humidity;            /* %, or FC_NONE */
    uint8_t  now_kind;            /* FC_* */
    int16_t  t10[FC_HOURS];       /* each hour's temperature, or FC_NONE */
    int16_t  rain10[FC_HOURS];    /* rain or snow in the hour, tenths of a mm, or FC_NONE */
    uint8_t  kind[FC_HOURS];
} forecast_t;

/* the question, for a point rounded to a tenth of a degree here, about 10 km: that much of where the board is goes
 * out, no more */
void forecast_url(char *buf, size_t cap, float lat, float lon);
/* 1: the answer read into f. 0: not an answer this reads (an error, a page, a cut one, an hour missing), f as it was.
 * json ends with a 0 */
int forecast_parse(const char *json, forecast_t *f);
/* the weather in a word, capitals: CLEAR, PARTLY CLOUDY, ... */
const char *forecast_kind_name(int kind);
