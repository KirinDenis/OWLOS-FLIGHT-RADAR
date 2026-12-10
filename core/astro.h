/* astro - the sky over a point from the time alone, for the desk's SKY: where the sun, the moon, the five planets
 * and the stars stand, how high and which way. no network: the low precision sums of Paul Schlyter's "How to
 * compute planetary positions", good to a few minutes of arc for the planets and a quarter of a degree for the
 * moon, plenty for a dot on a small dome. sun.c keeps its own sums for the desk's compass and SET's NIGHT */
#pragma once
#include <stdint.h>

enum { AST_SUN, AST_MOON, AST_MERCURY, AST_VENUS, AST_MARS, AST_JUPITER, AST_SATURN, AST_N };

typedef struct {
    float ra, dec;        /* degrees, the equator and equinox of the date */
    float lon;            /* degrees along the ecliptic, as seen from the earth */
    float mag;            /* how bright: the smaller the brighter, the sun -26.7 */
    float dist;           /* from the earth: AU, the moon's in earth radii */
} astro_body_t;

/* days since 2000 January 0.0 UT, the sums' own clock, from utc (seconds since 1970) */
double astro_day(uint32_t utc);

/* one of AST_*, at day d */
void astro_body(int which, double d, astro_body_t *out);

/* the local sidereal time, degrees, at day d and longitude lon (east positive) */
double astro_lst(double d, float lon);

/* how high (alt, degrees above the horizon) and which way (az, degrees from north, clockwise) a point of the sky
 * (ra, dec, degrees) stands at latitude lat when the local sidereal time is lst */
void astro_altaz(float ra, float dec, float lat, double lst, float *alt, float *az);

/* the moon's height lowered by its parallax: it is 60 earth radii off, seen from the ground not the earth's centre.
 * alt as astro_altaz gave it, dist the moon's in earth radii */
float astro_moon_topo(float alt, float dist);

/* seconds from utc till the body crosses the height h0 (degrees) going up (up 1) or down (up 0), as an almanac
 * gives its risings and settings: -0.8333 the sun's upper edge, -0.5667 a planet or a star, -18 the sun at the
 * night's full dark. the moon's h0 is its own, worked out here from its parallax. 0: it does not cross that day,
 * up or down all the while */
int32_t astro_cross(int which, uint32_t utc, float lat, float lon, float h0, int up);

/* the moon's phase: 0 new, 0.5 full, from the sun's and the moon's places */
float astro_moon_phase(const astro_body_t *sun, const astro_body_t *moon);

const char *astro_name(int which);    /* "SUN", "MOON", "MERCURY".. */
