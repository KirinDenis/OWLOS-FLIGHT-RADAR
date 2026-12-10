/* the bright stars, the constellations' figures and their names, for the desk's SKY (ui_dome.c).
 * made from the HYG database 4.4 by David Nash (https://codeberg.org/astronexus/hyg), under the Creative Commons
 * Attribution-ShareAlike 4.0 licence (https://creativecommons.org/licenses/by-sa/4.0/), and so under it too. changed:
 * the bright ones only, their places turned to the year below. the constellations' figures are this project's own.
 * written by tools/StarBake, don't edit: StarBake hyg_v44.csv core */
#pragma once
#include <stdint.h>

#define STARS      673
#define STAR_LINES 527
#define STAR_NAMES 182
#define CONS       88

typedef struct {
    int16_t x, y, z;      /* which way it stands, 32767 long: x to the equinox, z to the north pole, of 2030 */
    int8_t  mag20;        /* its magnitude, in twentieths: the smaller the brighter */
    uint8_t hue;          /* 0 blue white, 1 white, 2 yellow, 3 orange, 4 red */
    uint8_t con;          /* into CON */
    uint8_t greek, flam;  /* its letter there, 1 + into STAR_GREEK; its Flamsteed number. 0: none */
} star_t;

typedef struct {
    const char *name;
    uint16_t    line0, lines;   /* its figure, in STAR_LINE */
    int16_t     x, y, z;        /* the middle of it, where its name goes */
    uint8_t     rank;           /* how soon its name is written: 1 first, 0 never */
} con_t;

typedef struct { uint16_t star; const char *name; } star_name_t;

extern const star_t      STAR[STARS];              /* the brightest first */
extern const uint16_t    STAR_LINE[STAR_LINES][2]; /* from star to star */
extern const star_name_t STAR_NAME[STAR_NAMES];    /* those with a name of their own, the brightest first */
extern const con_t       CON[CONS];
extern const char *const STAR_GREEK[24];
