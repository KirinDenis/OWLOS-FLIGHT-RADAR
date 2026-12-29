/* a plane's six instruments: the ones the radar's big face has (OWLOS-FLIGHT-RADAR core/ui_bigsix.c, after the site's gauges),
 * the same scales, faces and needles, in the side's page: the airspeed with its Mach drums, the attitude, the altitude
 * with its drums; the warning lights, the heading's card, the vertical speed. what they are made of is tube_dial.c's; by
 * the digital look the sky and the ground, the amber marks and the lights keep the colours of their own */
#include "tube_six.h"
#if RADAR_TUBE
#include "tube_dial.h"
#include "tube_ink.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WINDOW6 0.74f                  // the attitude's round window, in glass radii
#define A0      661.4786f              // the speed of sound at the sea, knots
#define BALLM 61                       // the ball's window, its middle pixel in the middle
#define BY_Q  8                        // the ball's colours, so many steps a pixel up and down from the horizon
#define BY_N  (80 * BY_Q)              // and so many each way
#define NUMW  40                       // the ladder's numbers
#define NUMH  28

static CORE_BIG struct {
    dial_t   asi, adi, alt, lamps, hdg, vsi;
    int       once;                    // its places and its pictures are made
    float    ias, mach, alt_ft, vs, head, pitch, roll;                 // where the needles are
    float    drawn[5][2];              // where they were drawn
    int      box[5][4];                // and the box each lies in
    char     flight[12];               // whose
    uint32_t by[2 * BY_N];             // the ball's colours by the height over the horizon, the horizon in them
    uint8_t  lat[2 * BY_N][2];         // the ladder's lines: how much of one is there, half its length in quarters
    uint8_t  ball_k[BALLM * BALLM], ball_g[BALLM * BALLM];     // how much of a pixel is in the window; the glass's light on it
    uint8_t  num[2][NUMH * NUMW];      // 10 and 20 of the ladder, two of its pixels a pixel
    uint8_t  over[2][2][BALLM * BALLM];        // the plane over the ball, the one over the card: its shadow, itself
} S;

/* --- the scales, the site's --- */

static float speed_angle(float kt)                     // spread wide at the low speeds, pressed together above 250
{
    const float v = clampf(kt, 0, 420);
    return (v <= 40.0f ? 15.0f * v / 40.0f : v <= 250.0f ? 15.0f + (v - 40.0f) * 235.0f / 210.0f : 250.0f + (v - 250.0f) * 95.0f / 150.0f) * D2R;
}

static float rate_angle(float fpm)                     // 0 at nine o'clock, a climb turns it up
{
    static const float P[6][2] = { { 0, 0 }, { 500, 40 }, { 1000, 75 }, { 2000, 115 }, { 4000, 150 }, { 6000, 170 } };
    const float a = fminf(fabsf(fpm), 6400.0f);
    int i = 1;
    while (i < 5 && a > P[i][0]) {
        i++;
    }
    const float d = P[i - 1][1] + (a - P[i - 1][0]) * (P[i][1] - P[i - 1][1]) / (P[i][0] - P[i - 1][0]);
    return (270.0f + (fpm > 0 ? d : -d)) * D2R;
}

/* --- the still part: the faces --- */

static win_t mach_window(void) { return drum6(&S.asi, 2, -0.02f, 0.3f); }

static win_t alt_window(void)                          // the three drums and the fixed 00 after them, the pair centred
{
    win_t w = drum6(&S.alt, 3, 0, 0.27f);
    w.x = (int)lroundf((float)w.x - (least6(0.2f, (float)S.alt.rad) * 1.15f + 2.0f) / 2.0f);
    return w;
}

static void faces(const piece_t *cv)
{
    char t[12];
    const uint32_t hi = m(HIGH), dim = m(DIMF);
    const dial_t *c = &S.asi;                          // the airspeed
    const float R6 = (float)c->rad;
    static const int LABELS[7] = { 40, 100, 150, 200, 250, 300, 350 };
    for (int v = 40; v <= 400; v += 10) {
        const int major = v % 50 == 0 || v == 40;
        tick6(cv, c, speed_angle((float)v), R6 * (major ? 0.8f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, hi);
    }
    for (int k = 0; k < 7; k++) {
        const float a = speed_angle((float)LABELS[k]);
        snprintf(t, sizeof t, "%d", LABELS[k]);
        fig6(cv, fig6_font(least6(0.2f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.64f, (float)c->cy - cosf(a) * R6 * 0.64f, hi);
    }
    fig6(cv, &FONT_FIG_S, "KNOTS", (float)c->cx, (float)c->cy - R6 * 0.25f, dim);
    const win_t mw = mach_window();
    cut6(cv, &mw);
    disc6(cv, (float)mw.x - 2.5f, (float)(mw.y + mw.h) - 2.0f, 1.2f, hi, 1);

    c = &S.alt;                                        // the altitude
    for (int i = 0; i < 50; i++) {
        const int major = i % 5 == 0;
        tick6(cv, c, (float)i * 7.2f * D2R, R6 * (major ? 0.79f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, hi);
    }
    for (int k = 0; k < 10; k++) {
        const float a = (float)k * 36.0f * D2R;
        snprintf(t, sizeof t, "%d", k);
        fig6(cv, fig6_font(least6(0.22f, R6)), t, (float)c->cx + sinf(a) * R6 * 0.67f, (float)c->cy - cosf(a) * R6 * 0.67f, hi);
    }
    const win_t aw = alt_window();
    cut6(cv, &aw);
    fig6_in(cv, fig6_font(least6(0.2f, R6)), "00", (float)(aw.x + aw.w + 2), (float)aw.y + (float)aw.h / 2.0f, hi, 1, -999, 999);
    fig6(cv, &FONT_FIG_S, "FT", (float)c->cx, (float)c->cy - R6 * 0.32f, dim);

    c = &S.vsi;                                        // the vertical speed
    static const int RUNS[3][3] = { { 100, 1000, 100 }, { 1500, 2000, 500 }, { 3000, 6000, 1000 } };
    static const int LV[4] = { 500, 1000, 2000, 4000 };
    static const char *const LS[4] = { ".5", "1", "2", "4" };
    const float X = (float)c->cx, Y = (float)c->cy;
    tick6(cv, c, rate_angle(0), R6 * 0.8f, R6 * 0.935f, 1.15f, hi);
    for (int r = 0; r < 3; r++) {
        for (int v = RUNS[r][0]; v <= RUNS[r][1]; v += RUNS[r][2]) {
            const int major = v == 500 || v == 1000 || v == 2000 || v == 4000;
            for (int s = -1; s <= 1; s += 2) {
                tick6(cv, c, rate_angle((float)(s * v)), R6 * (major ? 0.8f : 0.875f), R6 * 0.935f, major ? 1.15f : 1.0f, hi);
            }
        }
    }
    const font_t *f = fig6_font(least6(0.2f, R6));
    for (int k = 0; k < 8; k++) {
        const float a = rate_angle((float)(k & 1 ? LV[k / 2] : -LV[k / 2]));
        fig6(cv, f, LS[k / 2], X + sinf(a) * R6 * 0.62f, Y - cosf(a) * R6 * 0.62f, hi);
    }
    fig6(cv, f, "0", X - R6 * 0.62f, Y, hi);
    fig6(cv, &FONT_FIG_S, "UP", X + R6 * 0.05f, Y - R6 * 0.3f, dim);
    fig6(cv, &FONT_FIG_S, "DN", X + R6 * 0.05f, Y + R6 * 0.3f, dim);
    fig6(cv, &FONT_FIG_S, "V/S", X + R6 * 0.36f, Y, dim);
}

static void adi_face(const piece_t *cv)
{
    const dial_t *c = &S.adi;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy;
    const grad_t mask = { 0, X - R6, Y - R6, 0, X + R6, Y + R6, 0, 2, { 0, 1 }, { m(0x0D1B35u), m(0x050B19u) }, { 1, 1 } };
    ring6(cv, X, Y, R6 * WINDOW6, R6, &mask, 0, 1);
    static const int BANK[5] = { 10, 20, 30, 45, 60 };    // the bank's scale, zero at the foot: long at 30 and 60
    for (int k = 0; k < 10; k++) {
        const int b = BANK[k / 2], big = b == 30 || b == 60;
        tick6(cv, c, (180.0f + (float)(k & 1 ? b : -b)) * D2R, R6 * 0.77f, R6 * (big ? 0.9f : 0.85f), fmaxf(1.0f, (big ? 0.045f : 0.03f) * R6), m(HIGH));
    }
    const uint32_t amber = o(RADIO);                      // the zero mark and the wings-level ones: the plane's own
    const float lw6 = fmaxf(1.0f, 0.035f * R6);
    line6(cv, X, Y + R6 * 0.78f, X - R6 * 0.05f, Y + R6 * 0.89f, lw6, amber, 1);
    line6(cv, X - R6 * 0.05f, Y + R6 * 0.89f, X + R6 * 0.05f, Y + R6 * 0.89f, lw6, amber, 1);
    line6(cv, X + R6 * 0.05f, Y + R6 * 0.89f, X, Y + R6 * 0.78f, lw6, amber, 1);
    fill6(cv, (int)lroundf(X + R6 * 0.76f), c->cy - 1, (int)lroundf(R6 * 0.12f), 2, amber, 1);
    fill6(cv, (int)lroundf(X - R6 * 0.88f), c->cy - 1, (int)lroundf(R6 * 0.12f), 2, amber, 1);
}

/* the warning lights: the two master ones, then the rest by twos */
static const lamp6_t LAMP[SIX_LAMPS] = {
    { "WARNING", SOS, 0 }, { "CAUTION", RADIO, 0 }, { "7700", SOS, 0 }, { "7500", SOS, 0 },
    { "7600", RADIO, 0 }, { "CLOSE", CLOSE, 0 }, { "LOST", RADIO, 0 }, { "GROUND", GOOD, 0 },
};
_Static_assert(SIX_LAMPS == LAMPS6, "the panel has so many");

static void draw_still(const piece_t *cv)
{
    faces(cv);
    adi_face(cv);
    card6_face(cv, &S.hdg);
    lamps6(cv, &S.lamps, LAMP, dial6.lit, "ALERTS");
}

/* the ball by tables: its colours for this look; its window and the glass over it are the same for all */
static void ball_tables(void)
{
    // by one lamp the sky and the ground are told apart by their light alone: the sky lit, the ground near dark
    static const uint32_t OWN[6] = { 0x0A2548u, 0x1B5E98u, 0x3AA6DAu, 0x6B4420u, 0x462A10u, 0x1D1006u }, LAMPS[6] = { 0x1A1A1Au, 0x323232u, 0x525252u, 0x141414u, 0x0E0E0Eu, 0x080808u };
    static const int LAT[6] = { -20, -10, -5, 5, 10, 20 };
    const uint32_t *const sky = dial6.own ? OWN : LAMPS, *const earth = sky + 3;
    const float R6 = (float)S.adi.rad, ppd = R6 * 0.045f, span = 1.4f * R6, hl = fmaxf(1.0f, R6 * 0.03f) * 0.5f + 0.5f, rw = R6 * WINDOW6;
    for (int i = 0; i < 2 * BY_N; i++) {
        const float by = ((float)(i - BY_N) + 0.5f) / BY_Q;
        const float t = by < 0 ? clampf((by + span) / span, 0, 1) : clampf(by / span, 0, 1);
        const uint32_t c = by < 0 ? (t < 0.62f ? mixc(sky[0], sky[1], t / 0.62f) : mixc(sky[1], sky[2], (t - 0.62f) / 0.38f))
                                  : (t < 0.4f ? mixc(earth[0], earth[1], t * 2.5f) : mixc(earth[1], earth[2], (t - 0.4f) / 0.6f));
        S.by[i] = mixc(gfx_by(c, dial6.k), m(HIGH), cover(hl - fabsf(by)));      // neither goes by m or o: as dark as the picture is here
        S.lat[i][0] = S.lat[i][1] = 0;
        for (int l = 0; l < 6; l++) {                  // the pitch ladder: 5 short, 10 and 20 long
            const float k = cover(hl - fabsf(by + (float)LAT[l] * ppd));
            if (k > 0.0f) {
                S.lat[i][0] = (uint8_t)(k * 255.0f);
                S.lat[i][1] = (uint8_t)(((abs(LAT[l]) == 5 ? R6 * 0.1f : R6 * 0.3f) + 0.5f) * 4.0f);
            }
        }
    }
    for (int j = 0; j < BALLM; j++) {
        for (int i = 0; i < BALLM; i++) {
            const float dx = (float)(i - BALLM / 2), dy = (float)(j - BALLM / 2);
            S.ball_k[j * BALLM + i] = (uint8_t)(cover(rw + 0.5f - sqrtf(dx * dx + dy * dy)) * 255.0f + 0.5f);
            S.ball_g[j * BALLM + i] = (uint8_t)(glare6(&S.adi, (float)S.adi.cx + dx, (float)S.adi.cy + dy) * 256.0f);
        }
    }
}

/* the planes fixed over the ball and the card, and the ladder's numbers: drawn once, how much of each pixel they have */
static void planes_once(void)
{
    static const float body[12] = { 0, -0.34f, 0.03f, -0.27f, 0.025f, 0.22f, 0, 0.3f, -0.025f, 0.22f, -0.03f, -0.27f };
    static const float wing[2][8] = { { 0.03f, -0.08f, 0.3f, 0.02f, 0.3f, 0.07f, 0.03f, 0.04f }, { 0.025f, 0.22f, 0.11f, 0.28f, 0.11f, 0.32f, 0, 0.3f } };
    const piece_t cv = { 0, 0, BALLM, BALLM };
    const float R6 = (float)S.adi.rad, X = BALLM / 2, Y = BALLM / 2, th = fmaxf(1.5f, R6 * 0.04f) / R6 / 2;
    for (int q = 0; q < 4; q++) {
        const int pass = q & 1;
        const float a = pass ? 1.0f : 0.5f, sx = pass ? 0 : R6 * 0.015f, sy = pass ? 0 : R6 * 0.03f;
        const uint32_t w = 0xFFFFFFu;
        memset(dial6.px, 0, BALLM * BALLM * 4);
        if (q < 2) {
            for (int s = -1; s <= 1; s += 2) {
                const float x0 = s > 0 ? 0.17f : -0.58f, x1 = s > 0 ? 0.17f : -0.205f;
                const float w1[8] = { x0, -th, x0 + 0.41f, -th, x0 + 0.41f, th, x0, th }, w2[8] = { x1, -th, x1 + 0.035f, -th, x1 + 0.035f, 0.09f, x1, 0.09f };
                turned6(&cv, X, Y, 0, w1, 4, R6, sx, sy, w, a);
                turned6(&cv, X, Y, 0, w2, 4, R6, sx, sy, w, a);
            }
            disc6(&cv, X + sx, Y + sy, fmaxf(1.5f, R6 * 0.035f), w, a);
        } else {
            turned6(&cv, X, Y, 0, body, 6, R6, sx, sy, w, a);
            for (int k = 0; k < 4; k++) {
                float p[8];
                for (int i = 0; i < 8; i++) {
                    p[i] = wing[k / 2][i] * (i & 1 || k & 1 ? 1.0f : -1.0f);
                }
                turned6(&cv, X, Y, 0, p, 4, R6, sx, sy, w, a);
            }
        }
        for (int i = 0; i < BALLM * BALLM; i++) {
            S.over[q / 2][pass][i] = (uint8_t)(dial6.px[i] & 255);
        }
    }
    const font_t *f = fig6_font(least6(0.17f, R6) * 0.9f);
    for (int i = 0; i < 2 * NUMW * NUMH; i++) {
        const int n = i / (NUMW * NUMH), y = i / NUMW % NUMH, x = i % NUMW;
        S.num[n][y * NUMW + x] = (uint8_t)(255.0f * fig6_ink(f, n ? "20" : "10", (float)(x - NUMW / 2) * 0.5f, (float)(y - NUMH / 2) * 0.5f));
    }
}

static void lay_plane(const piece_t *cv, const dial_t *c, int which)
{
    const uint32_t col = o(RADIO);
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        const int j = y - c->cy + BALLM / 2;
        if (j < 0 || j >= BALLM) {
            continue;
        }
        uint32_t *row = row_of(cv, y) + c->cx - BALLM / 2 - cv->x0;
        const uint8_t *dark = S.over[which][0] + j * BALLM, *self = S.over[which][1] + j * BALLM;
        for (int i = 0; i < BALLM; i++) {
            if (dark[i] | self[i]) {
                row[i] = blend(dark[i] ? blend(row[i], 0, dark[i]) : row[i], col, self[i] + (self[i] >> 7)) | DRAWN;
            }
        }
    }
}

static const six_t SIX = { { &S.asi, &S.adi, &S.alt, &S.hdg, &S.vsi, NULL }, ball_tables, draw_still };

int six_still(const side_env_t *e, int lit, int rows)
{
    if (dial6.px && !S.once) {
        S.once = 1;
        dial_t *const D[6] = { &S.asi, &S.adi, &S.alt, &S.lamps, &S.hdg, &S.vsi };
        for (int k = 0; k < 6; k++) {
            *D[k] = dial6_at(k);
        }
        planes_once();
        dial6.whose = NULL;                            // they were drawn where the still part is
    }
    return still6(e, &SIX, lit, rows);
}

/* --- what moves --- */

/* the attitude's ball: the sky, the earth, the horizon, the ladder and its numbers, under the glass; over it the bank's
 * mark turning with it, and the plane, fixed, its shadow on the ball */
static void ball(const piece_t *cv, float pitch, float roll)
{
    const dial_t *c = &S.adi;
    const float R6 = (float)c->rad, X = (float)c->cx, Y = (float)c->cy, ppd = R6 * 0.045f, rw = R6 * WINDOW6;
    const float cr = cosf(roll * D2R), sr = sinf(roll * D2R), sh = clampf(pitch, -25, 25) * ppd;
    const int32_t icr = (int32_t)(cr * 65536.0f), isr = (int32_t)(sr * 65536.0f), ish = (int32_t)(sh * 65536.0f);
    const uint32_t hi = m(HIGH), glass = m(0xC8E1FFu);
    for (int y = cv->y0; y < cv->y0 + cv->h; y++) {
        const int dy = y - c->cy, j = dy + BALLM / 2;
        if (j < 0 || j >= BALLM) {
            continue;
        }
        uint32_t *row = row_of(cv, y) + c->cx - BALLM / 2 - cv->x0;
        const uint8_t *k = S.ball_k + j * BALLM, *g = S.ball_g + j * BALLM;
        // the ball's own place under a pixel: turned back by the bank, the pitch taken off
        int32_t bx = -(BALLM / 2) * icr - dy * isr, by = -(BALLM / 2) * isr + dy * icr - ish;
        for (int i = 0; i < BALLM; i++, bx += icr, by += isr) {
            if (!k[i]) {
                continue;
            }
            int at = (by >> 13) + BY_N;                // an eighth of a pixel
            at = at < 0 ? 0 : at >= 2 * BY_N ? 2 * BY_N - 1 : at;
            uint32_t col = S.by[at];
            if (S.lat[at][0]) {
                const int in = S.lat[at][1] * 64 - ((bx < 0 ? -bx : bx) >> 8);         // of a pixel's 256
                col = in <= 0 ? col : blend(col, hi, (uint32_t)(S.lat[at][0] * (in > 256 ? 256 : in) >> 8));
            }
            col = blend(col, glass, g[i]);
            row[i] = (k[i] == 255 ? col : blend(row[i], col, k[i])) | DRAWN;
        }
    }
    for (int q = 0; q < 8; q++) {                      // the ladder's numbers turn with it
        static const int AT[4] = { -20, -10, 10, 20 };
        const float px = (q & 1 ? 1.0f : -1.0f) * R6 * 0.45f, py = -(float)AT[q / 2] * ppd + sh;
        const float x0 = px * cr + py * sr, y0 = -px * sr + py * cr;
        if (x0 * x0 + y0 * y0 > (rw + 5) * (rw + 5)) {
            continue;
        }
        const uint8_t *t = S.num[abs(AT[q / 2]) == 20];
        const int xa = (int)floorf(x0) - 8, ya = (int)floorf(y0) - 8, in2 = (int)((rw - 1) * (rw - 1));
        for (int y = ya; y <= ya + 17; y++) {
            uint32_t *row = row_of(cv, c->cy + y);
            for (int x = xa; row && x <= xa + 17; x++) {
                const float dx = (float)x - x0, dy = (float)y - y0;
                const int32_t u = (int32_t)((dx * cr - dy * sr) * 512.0f) + NUMW / 2 * 256, v = (int32_t)((dx * sr + dy * cr) * 512.0f) + NUMH / 2 * 256;
                if (u >= 0 && v >= 0 && u < (NUMW - 1) * 256 && v < (NUMH - 1) * 256 && x * x + y * y < in2) {
                    const uint32_t k = between6(t, NUMW, u, v);
                    uint32_t *to = row + c->cx + x - cv->x0;
                    *to = k ? blend(*to, hi, k) | DRAWN : *to;
                }
            }
        }
    }
    const float bp[6] = { 0, 0.775f, -0.05f, 0.68f, 0.05f, 0.68f };
    turned6(cv, X, Y, -roll * D2R, bp, 3, R6, 0, 0, o(WIRE), 1);
    lay_plane(cv, c, 0);
}

/* --- what the needles show --- */

/* the standard atmosphere: a speed through the air turned into what a crew's own instruments show */
static float pressure_at(float ft)
{
    return ft <= 36089.24f ? 1013.25f * powf(1.0f - 6.8755856e-6f * ft, 5.2558797f) : 226.3206f * expf(-4.80634e-5f * (ft - 36089.24f));
}

static void six_air(float kt, float ft, float *ias, float *mach)
{
    *mach = kt / (A0 * sqrtf((ft <= 36089.24f ? 288.15f - 0.0019812f * ft : 216.65f) / 288.15f));
    const float qc = pressure_at(ft) * (powf(1.0f + 0.2f * *mach * *mach, 3.5f) - 1.0f);
    *ias = A0 * sqrtf(5.0f * (powf(qc / 1013.25f + 1.0f, 2.0f / 7.0f) - 1.0f));
}

void six_said(side_gauges_t *g)
{
    float ias, mach;
    six_air(g->kt, g->alt, &ias, &mach);
    if (g->ias > 0 && g->mach <= 0) {
        const float qc = 1013.25f * (powf(1.0f + 0.2f * (g->ias / A0) * (g->ias / A0), 3.5f) - 1.0f);
        g->mach = sqrtf(5.0f * (powf(qc / pressure_at(g->alt) + 1.0f, 2.0f / 7.0f) - 1.0f));
    } else if (g->ias <= 0 && g->mach > 0) {
        const float qc = pressure_at(g->alt) * (powf(1.0f + 0.2f * g->mach * g->mach, 3.5f) - 1.0f);
        g->ias = A0 * sqrtf(5.0f * (powf(qc / 1013.25f + 1.0f, 2.0f / 7.0f) - 1.0f));
    } else if (g->ias <= 0) {
        g->ias = ias;
        g->mach = mach;
    }
}

static int s_lamps = -1;
int six_lamps(void) { return s_lamps; }

static const float TIP[5] = { 0.9f, 0, 0.92f, 0, 0.9f };       // how far a pointer reaches, in glass radii; 0: it has none

static void draw_dial(int d, const piece_t *cv)
{
    const dial_t *c = SIX.glass[d];
    if (d == 0) {
        const win_t w = mach_window();
        drums6(cv, &w, clampf(S.mach * 100.0f, 0, 99), 2, 0);
    } else if (d == 1) {
        ball(cv, S.pitch, S.roll);
    } else if (d == 2) {
        const win_t w = alt_window();
        drums6(cv, &w, fmaxf(0, S.alt_ft) / 100.0f, 3, 1);
    } else if (d == 3) {
        card6(cv, c, S.head);
        lay_plane(cv, c, 1);
    }
    if (TIP[d] > 0) {
        pointer6(cv, c, S.drawn[d][0] * D2R, TIP[d]);
    }
}

/* the needles a part of their way, each instrument at its own pace, and those that moved drawn over the still part, a
 * dial to the glass at once. all: every one of them and the still part round them, into the piece the page has begun */
void six_move(const side_env_t *e, const side_gauges_t *g, float dt, int all)
{
    const float is = g->have ? 1.0f : 0.0f;
    float ias, mach;
    six_air(g->kt * is, g->alt * is, &ias, &mach);
    if (g->have && g->ias > 0) {                       // it said it itself
        ias = g->ias;
        mach = g->mach;
    }
    if (strcmp(S.flight, g->flight) || fabsf(g->alt * is - S.alt_ft) > 1500.0f) {
        strcpy(S.flight, g->flight);
        S.alt_ft = g->alt * is;
        S.head = g->head * is;
    }
    S.ias = ease6(S.ias, ias, 0.3f, dt);
    S.mach = ease6(S.mach, mach, 0.3f, dt);
    S.alt_ft = ease6(S.alt_ft, g->alt * is, 0.45f, dt);
    S.vs = ease6(S.vs, g->vs * is, 0.8f, dt);
    S.pitch = ease6(S.pitch, g->pitch * is, 0.6f, dt);
    S.roll = ease6(S.roll, g->roll * is, 0.8f, dt);
    S.head = fmodf(S.head + remainderf(g->head * is - S.head, 360.0f) * (1.0f - expf(-dt / 0.3f)) + 360.0f, 360.0f);

    if (!all) {
        part_on(MID_Y, MID_H);
    } else {
        s_lamps = dial6.lit;
        still6_lay();
    }
    const float want[5][2] = {
        { speed_angle(S.ias) / D2R, S.mach * 100.0f }, { S.pitch, S.roll }, { S.alt_ft * 0.36f, 0 }, { S.head, 0 }, { rate_angle(S.vs) / D2R, 0 },
    };
    static const float LEAST[5][2] = { { 0.7f, 0.05f }, { 0.12f, 0.25f }, { 0.7f, 1 }, { 0.3f, 1 }, { 0.7f, 1 } };      // a move that can be seen
    for (int d = 0; d < 5; d++) {
        if (!all && fabsf(want[d][0] - S.drawn[d][0]) < LEAST[d][0] && fabsf(want[d][1] - S.drawn[d][1]) < LEAST[d][1]) {
            continue;
        }
        const dial_t *c = SIX.glass[d];
        const win_t mw = mach_window(), aw = alt_window();
        const float deg = want[d][0], tip = TIP[d];
        int box[4] = { c->cx - c->rad, c->cy - c->rad, c->cx + c->rad + 1, c->cy + c->rad + 1 }, at[4];
        if (d == 1 || d == 3) {                        // the ball and the bank's mark; the card
            const int n = (int)((float)c->rad * (d == 1 ? 0.78f : CARD6)) + 2;
            box[0] = c->cx - n;
            box[1] = c->cy - n;
            box[2] = c->cx + n + 1;
            box[3] = c->cy + n + 1;
        }
        memcpy(at, box, sizeof at);
        if (tip > 0) {                                 // a needle: the box it lies in, its shadow and its hub too
            const float s = sinf(deg * D2R) * (float)c->rad, k = -cosf(deg * D2R) * (float)c->rad;
            at[0] = c->cx + (int)floorf(fminf(s * tip, -s * 0.25f)) - 4;
            at[1] = c->cy + (int)floorf(fminf(k * tip, -k * 0.25f)) - 4;
            at[2] = c->cx + (int)ceilf(fmaxf(s * tip, -s * 0.25f)) + 6;
            at[3] = c->cy + (int)ceilf(fmaxf(k * tip, -k * 0.25f)) + 6;
        }
        if (!all && tip > 0) {                         // where it was, and where it is now
            const win_t *w = d == 0 ? &mw : d == 2 ? &aw : NULL;
            for (int k = 0; k < 4; k++) {
                const int edge = !w ? at[k] : k == 0 ? w->x : k == 1 ? w->y : k == 2 ? w->x + w->w : w->y + w->h;     // the drums turn too
                int v = S.box[d][k];
                v = k < 2 ? (at[k] < v ? at[k] : v) : (at[k] > v ? at[k] : v);
                v = k < 2 ? (edge < v ? edge : v) : (edge > v ? edge : v);
                box[k] = k < 2 ? (v > box[k] ? v : box[k]) : (v < box[k] ? v : box[k]);
            }
        }
        memcpy(S.box[d], at, sizeof at);
        memcpy(S.drawn[d], want[d], sizeof S.drawn[d]);
        paint6(e, box, draw_dial, d, all);
    }
}
#endif
