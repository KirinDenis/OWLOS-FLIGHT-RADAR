/* the three looks. see look.h */
#include "look.h"

static const char *const NAME[LOOKS] = { "SCI-FI", "EMERALD", "AMBER" };

/* the dark, the glass, the quiet and the main colour, and white, at these stops of the light */
static const float AT[5] = { 0, 0.14f, 0.42f, 0.72f, 1 };
static const uint8_t RAMP[LOOKS][5][3] = {
    { { 0, 5, 18 }, { 0, 34, 70 }, { 0, 128, 152 }, { 24, 240, 196 }, { 224, 255, 246 } },     /* blue in the depth, green where bright */
    { { 0, 8, 4 }, { 5, 46, 26 }, { 20, 130, 72 }, { 46, 232, 126 }, { 220, 255, 234 } },
    { { 8, 4, 0 }, { 56, 38, 8 }, { 152, 107, 23 }, { 255, 180, 40 }, { 255, 244, 214 } },
};

/* the order the 16 pixels of a 4x4 square take a step up: each next one as far from those before as it can be */
static const uint8_t BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

const char *look_name(int k)
{
    return NAME[(unsigned)k % LOOKS];
}

void look_make(look_table_t col, int k)
{
    const uint8_t (*ramp)[3] = RAMP[(unsigned)k % LOOKS];
    for (int v = 0; v < 1024; v++) {
        const float t = (float)v / 1023.0f;
        int q = 0;
        while (q < 3 && t > AT[q + 1]) {
            q++;
        }
        const float f = (t - AT[q]) / (AT[q + 1] - AT[q]);
        float rgb[3];
        for (int j = 0; j < 3; j++) {
            rgb[j] = (float)ramp[q][j] + (float)(ramp[q + 1][j] - ramp[q][j]) * f;
        }
        for (int p = 0; p < 16; p++) {
            const float th = ((float)BAYER[p] + 0.5f) / 16.0f;     /* where in the step this pixel rounds up */
            int r5 = (int)(rgb[0] * 31.0f / 255.0f + th), g6 = (int)(rgb[1] * 63.0f / 255.0f + th), b5 = (int)(rgb[2] * 31.0f / 255.0f + th);
            r5 = r5 > 31 ? 31 : r5;
            g6 = g6 > 63 ? 63 : g6;
            b5 = b5 > 31 ? 31 : b5;
            col[p][v] = (uint16_t)(r5 << 11 | g6 << 5 | b5);
        }
    }
}

void look_pack(look_table_t col, const light_t *lt, uint16_t *out, int swap)
{
    for (int y = 0; y < lt->h; y++) {
        const uint16_t *l = lt->l + y * lt->w;
        uint16_t (*q)[1024] = &col[((lt->y0 + y) & 3) << 2];   /* this row's four of the square */
        for (int x = 0; x < lt->w; x++) {
            const int v = l[x] > LIGHT_MAX ? LIGHT_MAX : l[x];
            const uint16_t c = q[(lt->x0 + x) & 3][v];
            *out++ = swap ? (uint16_t)(c << 8 | c >> 8) : c;
        }
    }
}

uint32_t look_rgb(look_table_t col, int light)
{
    uint32_t r = 8, g = 8, b = 8;
    light = light < 0 ? 0 : light > LIGHT_MAX ? LIGHT_MAX : light;
    for (int k = 0; k < 16; k++) {
        const uint16_t c = col[k][light];
        r += (uint32_t)(c >> 11) * 255 / 31;
        g += (uint32_t)(c >> 5 & 63) * 255 / 63;
        b += (uint32_t)(c & 31) * 255 / 31;
    }
    return r / 16 << 16 | g / 16 << 8 | b / 16;
}
