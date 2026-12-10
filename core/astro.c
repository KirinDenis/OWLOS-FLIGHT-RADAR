// the sky over a point from the time alone, see astro.h
#include "astro.h"
#include <math.h>

#define RAD (3.14159265358979 / 180.0)

static double rev(double x) { x = fmod(x, 360.0); return x < 0 ? x + 360.0 : x; }

double astro_day(uint32_t utc) { return (double)utc / 86400.0 - 10956.0; }   // JD 2451543.5 is 10956 days after 1970

double astro_lst(double d, float lon)
{
    // Greenwich's mean sidereal time from J2000.0 (d 1.5): the earth's turn against the stars, then here
    return rev(280.46061837 + 360.98564736629 * (d - 1.5) + lon);
}

void astro_altaz(float ra, float dec, float lat, double lst, float *alt, float *az)
{
    const double h = (lst - ra) * RAD, de = dec * RAD, la = lat * RAD;
    *alt = (float)(asin(sin(la) * sin(de) + cos(la) * cos(de) * cos(h)) / RAD);
    *az = (float)rev(atan2(-sin(h) * cos(de), sin(de) * cos(la) - cos(de) * cos(h) * sin(la)) / RAD);   // east of north
}

float astro_moon_topo(float alt, float dist)
{
    return alt - (float)(asin(1.0 / dist) / RAD) * cosf(alt * (float)RAD);
}

float astro_moon_phase(const astro_body_t *sun, const astro_body_t *moon)
{
    return (float)(rev(moon->lon - sun->lon) / 360.0);
}

const char *astro_name(int which)
{
    static const char *const N[AST_N] = { "SUN", "MOON", "MERCURY", "VENUS", "MARS", "JUPITER", "SATURN" };
    return which >= 0 && which < AST_N ? N[which] : "";
}

/* an orbit's elements at day d: the node, the tilt, the perihelion from the node, the size, the eccentricity and
 * the mean anomaly, each a value at 2000 January 0.0 and its change a day. degrees and AU */
typedef struct { double N, dN, i, di, w, dw, a, e, de, M, dM; } orbit_t;

static const orbit_t ORBIT[AST_N] = {
    [AST_MERCURY] = { 48.3313, 3.24587e-5, 7.0047, 5.00e-8, 29.1241, 1.01444e-5, 0.387098, 0.205635, 5.59e-10, 168.6562, 4.0923344368 },
    [AST_VENUS]   = { 76.6799, 2.46590e-5, 3.3946, 2.75e-8, 54.8910, 1.38374e-5, 0.723330, 0.006773, -1.302e-9, 48.0052, 1.6021302244 },
    [AST_MARS]    = { 49.5574, 2.11081e-5, 1.8497, -1.78e-8, 286.5016, 2.92961e-5, 1.523688, 0.093405, 2.516e-9, 18.6021, 0.5240207766 },
    [AST_JUPITER] = { 100.4542, 2.76854e-5, 1.3030, -1.557e-7, 273.8777, 1.64505e-5, 5.20256, 0.048498, 4.469e-9, 19.8950, 0.0830853001 },
    [AST_SATURN]  = { 113.6634, 2.38980e-5, 2.4886, -1.081e-7, 339.3939, 2.97661e-5, 9.55475, 0.055546, -9.499e-9, 316.9670, 0.0334442282 },
};

/* Kepler's equation, E - e sin E = M, a few steps of Newton's: Mercury's orbit is the least round, e 0.2 */
static double kepler(double M, double e)
{
    double E = M + e * sin(M) * (1.0 + e * cos(M));
    for (int k = 0; k < 5; k++) E -= (E - e * sin(E) - M) / (1.0 - e * cos(E));
    return E;
}

/* the sun round the earth: where it is on the ecliptic (degrees) and how far (AU) */
static void sun_ecl(double d, double *lon, double *r)
{
    const double w = 282.9404 + 4.70935e-5 * d, e = 0.016709 - 1.151e-9 * d, M = rev(356.0470 + 0.9856002585 * d) * RAD;
    const double E = kepler(M, e), xv = cos(E) - e, yv = sqrt(1.0 - e * e) * sin(E);
    *lon = rev(atan2(yv, xv) / RAD + w);
    *r = sqrt(xv * xv + yv * yv);
}

/* ecliptic to equatorial, the earth's tilt of the date */
static void to_eq(double x, double y, double z, double d, astro_body_t *out)
{
    const double ecl = (23.4393 - 3.563e-7 * d) * RAD;
    const double xe = x, ye = y * cos(ecl) - z * sin(ecl), ze = y * sin(ecl) + z * cos(ecl);
    out->ra = (float)rev(atan2(ye, xe) / RAD);
    out->dec = (float)(atan2(ze, sqrt(xe * xe + ye * ye)) / RAD);
    out->lon = (float)rev(atan2(y, x) / RAD);
}

static void moon(double d, astro_body_t *out)
{
    const double N = rev(125.1228 - 0.0529538083 * d), i = 5.1454, w = rev(318.0634 + 0.1643573223 * d);
    const double a = 60.2666, e = 0.054900, Mm = rev(115.3654 + 13.0649929509 * d);
    const double E = kepler(Mm * RAD, e), xv = a * (cos(E) - e), yv = a * sqrt(1.0 - e * e) * sin(E);
    const double v = atan2(yv, xv) / RAD, r = sqrt(xv * xv + yv * yv);
    const double vw = (v + w) * RAD, n = N * RAD, ii = i * RAD;
    const double xh = r * (cos(n) * cos(vw) - sin(n) * sin(vw) * cos(ii));
    const double yh = r * (sin(n) * cos(vw) + cos(n) * sin(vw) * cos(ii));
    const double zh = r * sin(vw) * sin(ii);
    double lon = atan2(yh, xh) / RAD, lat = atan2(zh, sqrt(xh * xh + yh * yh)) / RAD;
    // the largest of the sun's pulls on it: the evection, the variation, the yearly equation, and their kin
    const double Ms = rev(356.0470 + 0.9856002585 * d), ws = 282.9404 + 4.70935e-5 * d;
    const double Ls = Ms + ws, Lm = Mm + w + N, D = (Lm - Ls) * RAD, F = (Lm - N) * RAD, mm = Mm * RAD, ms = Ms * RAD;
    lon += -1.274 * sin(mm - 2 * D) + 0.658 * sin(2 * D) - 0.186 * sin(ms) - 0.059 * sin(2 * mm - 2 * D)
         - 0.057 * sin(mm - 2 * D + ms) + 0.053 * sin(mm + 2 * D) + 0.046 * sin(2 * D - ms) + 0.041 * sin(mm - ms)
         - 0.035 * sin(D) - 0.031 * sin(mm + ms) - 0.015 * sin(2 * F - 2 * D) + 0.011 * sin(mm - 4 * D);
    lat += -0.173 * sin(F - 2 * D) - 0.055 * sin(mm - F - 2 * D) - 0.046 * sin(mm + F - 2 * D) + 0.033 * sin(F + 2 * D)
         + 0.017 * sin(2 * mm + F);
    const double dist = r - 0.58 * cos(mm - 2 * D) - 0.46 * cos(2 * D);
    const double lo = lon * RAD, la = lat * RAD;
    to_eq(cos(lo) * cos(la), sin(lo) * cos(la), sin(la), d, out);
    out->dist = (float)dist;
    // how bright by its phase angle, the sun - it - us: 180 less how far from the sun it stands
    double ce = cos((lon - rev(Ls)) * RAD) * cos(la);
    if (ce > 1) ce = 1;
    if (ce < -1) ce = -1;
    const double fv = 180.0 - acos(ce) / RAD;
    out->mag = (float)(-12.73 + 0.026 * fv + 4.0e-9 * fv * fv * fv * fv);
}

static void planet(int which, double d, astro_body_t *out)
{
    const orbit_t *o = &ORBIT[which];
    const double N = rev(o->N + o->dN * d) * RAD, i = (o->i + o->di * d) * RAD, w = o->w + o->dw * d;
    const double a = o->a, e = o->e + o->de * d, M = rev(o->M + o->dM * d);
    const double E = kepler(M * RAD, e), xv = a * (cos(E) - e), yv = a * sqrt(1.0 - e * e) * sin(E);
    const double v = atan2(yv, xv) / RAD, r = sqrt(xv * xv + yv * yv), vw = (v + w) * RAD;
    double xh = r * (cos(N) * cos(vw) - sin(N) * sin(vw) * cos(i));
    double yh = r * (sin(N) * cos(vw) + cos(N) * sin(vw) * cos(i));
    double zh = r * sin(vw) * sin(i);
    if (which == AST_JUPITER || which == AST_SATURN) {
        // the two giants pull each other along: up to a third and almost a degree
        const double Mj = rev(19.8950 + 0.0830853001 * d) * RAD, Ms = rev(316.9670 + 0.0334442282 * d) * RAD;
        double lon = atan2(yh, xh) / RAD, lat = atan2(zh, sqrt(xh * xh + yh * yh)) / RAD;
        if (which == AST_JUPITER) {
            lon += -0.332 * sin(2 * Mj - 5 * Ms - 67.6 * RAD) - 0.056 * sin(2 * Mj - 2 * Ms + 21 * RAD)
                 + 0.042 * sin(3 * Mj - 5 * Ms + 21 * RAD) - 0.036 * sin(Mj - 2 * Ms) + 0.022 * cos(Mj - Ms)
                 + 0.023 * sin(2 * Mj - 3 * Ms + 52 * RAD) - 0.016 * sin(Mj - 5 * Ms - 69 * RAD);
        } else {
            lon += 0.812 * sin(2 * Mj - 5 * Ms - 67.6 * RAD) - 0.229 * cos(2 * Mj - 4 * Ms - 2 * RAD)
                 + 0.119 * sin(Mj - 2 * Ms - 3 * RAD) + 0.046 * sin(2 * Mj - 6 * Ms - 69 * RAD)
                 + 0.014 * sin(Mj - 3 * Ms + 32 * RAD);
            lat += -0.020 * cos(2 * Mj - 4 * Ms - 2 * RAD) + 0.018 * sin(2 * Mj - 6 * Ms - 49 * RAD);
        }
        const double lo = lon * RAD, la = lat * RAD;
        xh = r * cos(lo) * cos(la);
        yh = r * sin(lo) * cos(la);
        zh = r * sin(la);
    }
    double slon, sr;
    sun_ecl(d, &slon, &sr);
    const double xg = xh + sr * cos(slon * RAD), yg = yh + sr * sin(slon * RAD), zg = zh;
    to_eq(xg, yg, zg, d, out);
    const double R = sqrt(xg * xg + yg * yg + zg * zg);
    out->dist = (float)R;
    // how bright: by its distances from the sun and from us, and the phase angle FV (the sun - it - us)
    double cfv = (r * r + R * R - sr * sr) / (2.0 * r * R);
    if (cfv > 1) cfv = 1;
    if (cfv < -1) cfv = -1;
    const double fv = acos(cfv) / RAD, base = 5.0 * log10(r * R);
    switch (which) {
    case AST_MERCURY: out->mag = (float)(-0.36 + base + 0.027 * fv + 2.2e-13 * pow(fv, 6)); break;
    case AST_VENUS:   out->mag = (float)(-4.34 + base + 0.013 * fv + 4.2e-7 * fv * fv * fv); break;
    case AST_MARS:    out->mag = (float)(-1.51 + base + 0.016 * fv); break;
    case AST_JUPITER: out->mag = (float)(-9.25 + base + 0.014 * fv); break;
    default:          out->mag = (float)(-9.0 + base + 0.044 * fv); break;   // Saturn, its rings' tilt left out
    }
}

void astro_body(int which, double d, astro_body_t *out)
{
    if (which == AST_SUN) {
        double lon, r;
        sun_ecl(d, &lon, &r);
        to_eq(cos(lon * RAD), sin(lon * RAD), 0, d, out);
        out->dist = (float)r;
        out->mag = -26.7f;
    } else if (which == AST_MOON) {
        moon(d, out);
    } else if (which > AST_MOON && which < AST_N) {
        planet(which, d, out);
    }
}

/* from the hour angle at the crossing, then again from where the body is then: the moon goes its own way across
 * the stars, 13 degrees a day */
int32_t astro_cross(int which, uint32_t utc, float lat, float lon, float h0, int up)
{
    const double d0 = astro_day(utc);
    double dt = 0;
    for (int it = 0; it < 4; it++) {
        astro_body_t b;
        astro_body(which, d0 + dt, &b);
        double hh = h0;
        if (which == AST_MOON) hh = 0.7275 * asin(1.0 / b.dist) / RAD - 0.5667;   // its parallax, then the air and its edge
        double c = (sin(hh * RAD) - sin(lat * RAD) * sin(b.dec * RAD)) / (cos(lat * RAD) * cos(b.dec * RAD));
        if (c > 1.0 || c < -1.0) {                     // too far north or south for it to cross, where it is now: far
            if (it == 3) return 0;                     // north the moon may some hours on, so it is asked again there
            c = c > 0 ? 1.0 : -1.0;
        }
        const double H0 = acos(c) / RAD;
        const double target = up ? 360.0 - H0 : H0;    // up: east of the meridian, H0 before it
        double dH = fmod(target - fmod(astro_lst(d0 + dt, lon) - b.ra, 360.0) + 720.0, 360.0);
        if (it > 0 && dH > 180.0) dH -= 360.0;         // after the first: a small step either way
        dt += dH / 360.9856;
    }
    if (dt < 0) dt += 0.99727;                         // it crossed a moment ago: the next, a sidereal day on
    return (int32_t)(dt * 86400.0);
}

