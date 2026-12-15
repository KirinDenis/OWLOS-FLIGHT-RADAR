/* map.c - the night map, in WebAssembly: OpenStreetMap's standard tiles, stitched into one picture, become
 * four lights a pixel, by the rules the 0.18 beta film's opening used (films/film9-tools/render/reveal.c, map_load):
 *   R  the roads' warm light: a motorway 1, a primary road 0.62, a secondary one 0.34
 *   G  the white light: a street 0.30, the houses 0.055, a town's built-up ground a little
 *   B  water 1, land 0: the ferries' dashed ways and the names written on the water closed over, an island too small
 *      to be one taken back by the water, and a pond too small to be seen from here (under some 3 ha) given to the land
 *   A  the shore: how much of the land and the water meet round the pixel
 * the film's numbers were for zoom 14; `step` is how many of its pixels one of ours is across (zoom 13: 2), and the
 * windows and the island's size shrink by it.
 * no libc: the page takes room with hb_alloc, fills it, calls night(), reads the answer, and hb_reset lets it all go */
#include <stdint.h>

extern unsigned char __heap_base;
static uintptr_t top;

__attribute__((export_name("hb_reset"))) void hb_reset(void)
{
    top = (uintptr_t)&__heap_base;
}

/* room for `bytes`, 16-aligned; the memory grows when it must (the page makes its views again after) */
__attribute__((export_name("hb_alloc"))) void *hb_alloc(uint32_t bytes)
{
    if (top == 0) {
        hb_reset();
    }
    uintptr_t at = (top + 15u) & ~(uintptr_t)15u;
    uintptr_t end = at + bytes;
    uintptr_t have = (uintptr_t)__builtin_wasm_memory_size(0) * 65536u;
    if (end > have) {
        uintptr_t pages = (end - have + 65535u) / 65536u;
        if (__builtin_wasm_memory_grow(0, pages) == (uintptr_t)-1) {
            return 0;
        }
    }
    top = end;
    return (void *)at;
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* the sum of `wet` in the box round (x, y), radius r, from its table of sums (s: (w + 1) x (h + 1)) */
static int box_sum(const int32_t *s, int w, int h, int x, int y, int r)
{
    const int x0 = clampi(x - r, 0, w), x1 = clampi(x + r + 1, 0, w);
    const int y0 = clampi(y - r, 0, h), y1 = clampi(y + r + 1, 0, h);
    const int sw = w + 1;
    return s[y1 * sw + x1] - s[y0 * sw + x1] - s[y1 * sw + x0] + s[y0 * sw + x0];
}

static void sums_of(const uint8_t *wet, int32_t *s, int w, int h)
{
    const int sw = w + 1;
    for (int x = 0; x <= w; x++) {
        s[x] = 0;
    }
    for (int y = 0; y < h; y++) {
        int32_t row = 0;
        s[(y + 1) * sw] = 0;
        for (int x = 0; x < w; x++) {
            row += wet[y * w + x];
            s[(y + 1) * sw + x + 1] = s[y * sw + x + 1] + row;
        }
    }
}

/* src: w x h RGBA from the tiles; dst: w x h RGBA, the four lights (0..255). returns 0, or -1 with no room */
__attribute__((export_name("night"))) int night(const uint8_t *src, int w, int h, int step, uint8_t *dst)
{
    const int n = w * h;
    uint8_t *wet = hb_alloc((uint32_t)n), *w2 = hb_alloc((uint32_t)n);
    int32_t *s = hb_alloc((uint32_t)((w + 1) * (h + 1) * 4));
    int32_t *q = hb_alloc((uint32_t)n * 4u);
    if (!wet || !w2 || !s || !q) {
        return -1;
    }
    const int st = step < 1 ? 1 : step;

    for (int i = 0; i < n; i++) {
        const int r = src[i * 4], g = src[i * 4 + 1], b = src[i * 4 + 2];
        uint8_t *o = dst + i * 4;
        o[0] = o[1] = o[2] = o[3] = 0;
        wet[i] = (uint8_t)(b > r + 22 && b > 170 && g > 140);
        if (r > 205 && r - b > 34 && r - g > 70) {
            o[0] = 255;                                         // a motorway
        } else if (r > 235 && r - b > 70 && g > 170 && g < 232) {
            o[0] = 158;                                         // a primary road (a farmyard, 245 220 186, is not one)
        } else if (r > 235 && g > 238 && b < 205) {
            o[0] = 87;                                          // a secondary one
        } else if (r > 250 && g > 250 && b > 250) {
            o[1] = 77;                                          // a street
        } else if (r > 200 && r < 226 && r - b > 8 && r - b < 24 && r - g < 14) {
            o[1] = 14;                                          // houses
        } else if (r > 216 && r < 230 && r - g >= 0 && r - g < 4 && g - b > -3 && g - b < 3) {
            o[1] = 9;                                           // a town's built-up ground (residential)
        }
    }

    // the ferries' dashed ways and the water's names are no land: closed by what is round them (the film: a 9 x 9 box,
    // water kept over 24 of its 81, land made water over 46)
    const int rc = clampi(4 / st, 1, 4), box = (2 * rc + 1) * (2 * rc + 1);
    const int keep = box * 24 / 81, make = box * 46 / 81;
    for (int pass = 0; pass < 2; pass++) {
        sums_of(wet, s, w, h);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                const int k = y * w + x, sum = box_sum(s, w, h, x, y, rc);
                w2[k] = (uint8_t)(sum > (wet[k] ? keep : make));
            }
        }
        for (int i = 0; i < n; i++) {
            wet[i] = w2[i];
        }
    }

    // land too small to be an island is a label or a buoy's mark: the water's (the film: under 900 of its pixels)
    const int least = 900 / (st * st);
    for (int i = 0; i < n; i++) {
        w2[i] = wet[i];
    }
    for (int i0 = 0; i0 < n; i0++) {
        if (w2[i0]) {
            continue;
        }
        int head = 0, tail = 0;
        q[tail++] = i0;
        w2[i0] = 1;
        while (head < tail) {
            const int k = q[head++], x = k % w, y = k / w;
            if (x > 0 && !w2[k - 1]) { w2[k - 1] = 1; q[tail++] = k - 1; }
            if (x < w - 1 && !w2[k + 1]) { w2[k + 1] = 1; q[tail++] = k + 1; }
            if (y > 0 && !w2[k - w]) { w2[k - w] = 1; q[tail++] = k - w; }
            if (y < h - 1 && !w2[k + w]) { w2[k + w] = 1; q[tail++] = k + w; }
        }
        if (tail < least) {
            for (int i = 0; i < tail; i++) {
                wet[q[i]] = 1;
            }
        }
    }

    // a pond under some 3 ha: from 22 km away a speck that the shore's light makes a cyan crumb, many over a country
    const int pond = 600 / (st * st);
    for (int i = 0; i < n; i++) {
        w2[i] = (uint8_t)!wet[i];
    }
    for (int i0 = 0; i0 < n; i0++) {
        if (w2[i0]) {
            continue;
        }
        int head = 0, tail = 0;
        q[tail++] = i0;
        w2[i0] = 1;
        while (head < tail) {
            const int k = q[head++], x = k % w, y = k / w;
            if (x > 0 && !w2[k - 1]) { w2[k - 1] = 1; q[tail++] = k - 1; }
            if (x < w - 1 && !w2[k + 1]) { w2[k + 1] = 1; q[tail++] = k + 1; }
            if (y > 0 && !w2[k - w]) { w2[k - w] = 1; q[tail++] = k - w; }
            if (y < h - 1 && !w2[k + w]) { w2[k + w] = 1; q[tail++] = k + w; }
        }
        if (tail < pond) {
            for (int i = 0; i < tail; i++) {
                wet[q[i]] = 0;
            }
        }
    }

    // the shore: how many round it are the other kind (the film: of a 5 x 5, a full line at 9)
    const int re = clampi(2 / st, 1, 2), full = re == 2 ? 9 : 4;
    sums_of(wet, s, w, h);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const int k = y * w + x, cells = (clampi(x + re, 0, w - 1) - clampi(x - re, 0, w - 1) + 1) * (clampi(y + re, 0, h - 1) - clampi(y - re, 0, h - 1) + 1);
            const int sum = box_sum(s, w, h, x, y, re), other = wet[k] ? cells - sum : sum;
            uint8_t *o = dst + k * 4;
            o[2] = wet[k] ? 255 : 0;
            o[3] = (uint8_t)(other >= full ? 255 : other * 255 / full);
            if (wet[k]) {
                o[1] = 0;                                       // the bridges keep their warm light
            }
        }
    }
    return 0;
}
