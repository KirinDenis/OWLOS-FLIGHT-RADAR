// the sun's height over a point, see sun.h
#include "sun.h"
#include <math.h>

#define RAD (3.14159265358979 / 180.0)

float sun_elevation(float lat, float lon, uint32_t utc)
{
    const double d = ((double)utc - 946728000.0) / 86400.0;   // days since 2000-01-01 12:00 UTC (J2000)
    // where the sun is on the ecliptic: its mean longitude, its mean anomaly, the two corrections
    const double mean = fmod(280.460 + 0.9856474 * d, 360.0);
    const double anom = fmod(357.528 + 0.9856003 * d, 360.0) * RAD;
    const double ecl = (mean + 1.915 * sin(anom) + 0.020 * sin(2.0 * anom)) * RAD;
    const double tilt = (23.439 - 0.0000004 * d) * RAD;         // the earth's axis to the ecliptic
    // on the sky: right ascension and declination
    const double ra = atan2(cos(tilt) * sin(ecl), cos(ecl));
    const double dec = asin(sin(tilt) * sin(ecl));
    // how far round the earth has turned under it: sidereal time at Greenwich, then here
    const double gmst = fmod(280.46061837 + 360.98564736629 * d, 360.0);
    const double hour = (gmst + lon) * RAD - ra;
    const double phi = lat * RAD;
    return (float)(asin(sin(phi) * sin(dec) + cos(phi) * cos(dec) * cos(hour)) / RAD);
}

/* the same sums, and where round the horizon: the azimuth from the hour angle and the declination */
static void place(double lat, double ra, double dec, double d, double lon, float *el, float *az)
{
    const double gmst = fmod(280.46061837 + 360.98564736629 * d, 360.0);
    const double hour = (gmst + lon) * RAD - ra;
    const double phi = lat * RAD;
    *el = (float)(asin(sin(phi) * sin(dec) + cos(phi) * cos(dec) * cos(hour)) / RAD);
    double a = atan2(-sin(hour), cos(phi) * tan(dec) - sin(phi) * cos(hour)) / RAD;   // from north, clockwise
    *az = (float)(a < 0 ? a + 360.0 : a);
}

void sun_place(float lat, float lon, uint32_t utc, float *el, float *az)
{
    const double d = ((double)utc - 946728000.0) / 86400.0;
    const double mean = fmod(280.460 + 0.9856474 * d, 360.0);
    const double anom = fmod(357.528 + 0.9856003 * d, 360.0) * RAD;
    const double ecl = (mean + 1.915 * sin(anom) + 0.020 * sin(2.0 * anom)) * RAD;
    const double tilt = (23.439 - 0.0000004 * d) * RAD;
    place(lat, atan2(cos(tilt) * sin(ecl), cos(ecl)), asin(sin(tilt) * sin(ecl)), d, lon, el, az);
}

void moon_place(float lat, float lon, uint32_t utc, float *el, float *az)
{
    const double d = ((double)utc - 946728000.0) / 86400.0;
    /* the moon's mean longitude and its two largest corrections, the equation of the centre and the evection; its
     * latitude left out (5 degrees at most): a place on a small dial, not for a telescope */
    const double L = fmod(218.316 + 13.176396 * d, 360.0);
    const double M = fmod(134.963 + 13.064993 * d, 360.0) * RAD;
    const double D = fmod(297.850 + 12.190749 * d, 360.0) * RAD;
    const double ecl = (L + 6.289 * sin(M) + 1.274 * sin(2.0 * D - M)) * RAD;
    const double tilt = (23.439 - 0.0000004 * d) * RAD;
    place(lat, atan2(cos(tilt) * sin(ecl), cos(ecl)), asin(sin(tilt) * sin(ecl)), d, lon, el, az);
}
