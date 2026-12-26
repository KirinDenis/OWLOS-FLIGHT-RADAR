/* paper: see paper.h */
#include "paper.h"

static const int GREY[4] = { 0, 95, 185, 255 };     /* black, dark grey, light grey, white, as printed */

int paper_grey(int code)
{
    return GREY[code & 3];
}

/* the nearest of the four: the half-way points between them */
static int code_of(uint32_t c)
{
    const int l = (int)((((c >> 16) & 255) * 77 + ((c >> 8) & 255) * 150 + (c & 255) * 29) >> 8);
    return l < 48 ? 0 : l < 140 ? 1 : l < 220 ? 2 : 3;
}

void paper_pack(const canvas_t *cv, uint8_t *fb)
{
    for (int r = 0; r < cv->h; r++) {
        const uint32_t *row = cv->px + r * GFX_W;
        uint8_t *out = fb + (cv->y0 + r) * PAPER_STRIDE;
        uint8_t acc = 0;
        for (int x = 0; x < GFX_W; x++) {
            acc = (uint8_t)(acc << 2 | code_of(row[x]));
            if ((x & 3) == 3) {
                out[x >> 2] = acc;
                acc = 0;
            }
        }
        if (GFX_W & 3) {                             /* the last byte padded with white */
            const int left = 4 - (GFX_W & 3);
            out[GFX_W >> 2] = (uint8_t)(acc << (2 * left) | ((1 << (2 * left)) - 1));
        }
    }
}
