/* clouds.c - the map's clouds in WebAssembly: the picture of their noise, made once when the page opens, so the
 * cloud sheets (js/wxscene.js) read it from a texture instead of working it out again for every pixel of every frame
 * (three sheets of four octaves were some 6.5 ms of a GT 710's frame, measured).
 * the noise: value noise, four octaves each twice as fine and half as strong, summed and brought back to 0..1; on a
 * lattice that wraps, `period` cells across at the first octave, so the picture tiles with no seam. one byte a pixel.
 * the page has the same sums in plain JavaScript when this does not load (wxscene.js noiseMaker): change both together.
 * the whole picture is some 65 ms of a CPU (measured), so the page asks for it in slices of rows, a slice between two
 * frames, and the map's reveal does not stop for it.
 * no libc: the page takes room with hb_alloc for the picture, calls clouds_begin() once and clouds_rows() for each
 * slice, reads the answer, and hb_reset lets it all go */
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

/* a 32-bit number stirred so each bit of it moves half the others */
static uint32_t stir(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

/* the lattice's value at (x, y), 0..1; the lattice wraps at `period` (a power of two) */
static float lattice(int x, int y, int period, uint32_t seed)
{
    uint32_t ux = (uint32_t)(x & (period - 1));          /* wrapped: the far edge is the near one */
    uint32_t uy = (uint32_t)(y & (period - 1));
    uint32_t h = stir(ux * 0x9e3779b1u ^ stir(uy + seed)); /* the two coordinates and the seed, stirred */
    return (float)(h >> 8) * (1.0f / 16777216.0f);       /* its top 24 bits, as 0..1 */
}

/* the noise at (x, y), x and y not below 0: the lattice's four values round it (from its table, period x period),
 * blended smoothly */
static float noise(float x, float y, int period, const float *table)
{
    int xi = (int)x;                                     /* the cell (x, y are never below 0: a cast is a floor) */
    int yi = (int)y;
    float fx = x - (float)xi;                            /* where in it */
    float fy = y - (float)yi;
    fx = fx * fx * (3.0f - 2.0f * fx);                   /* eased, so the cells' edges do not show */
    fy = fy * fy * (3.0f - 2.0f * fy);
    int m = period - 1;                                  /* the lattice wraps: the far edge is the near one */
    int x0 = xi & m, x1 = (xi + 1) & m, y0 = (yi & m) * period, y1 = ((yi + 1) & m) * period;
    float a = table[y0 + x0];
    float b = table[y0 + x1];
    float c = table[y1 + x0];
    float d = table[y1 + x1];
    float top_ = a + (b - a) * fx;                       /* along x at the cell's top and bottom, */
    float bottom = c + (d - c) * fx;
    return top_ + (bottom - top_) * fy;                  /* then between them */
}

/* the picture's numbers, kept between the slices: the octaves' lattices, each worked out once into a table (a pixel
 * then reads four of its values; worked out for each pixel they were 94 ms, measured) */
static float *tables[8];
static int t_period, t_octaves;
static float t_norm;

/* the numbers: `period` cells across at the first octave (a power of two), `octaves` of them. 0 when ready, 1 when
 * the numbers will not do or there is no room */
__attribute__((export_name("clouds_begin"))) int clouds_begin(int period, int octaves, uint32_t seed)
{
    if (period <= 0 || period > 1024 || (period & (period - 1)) != 0 || octaves < 1 || octaves > 8) {
        return 1;
    }
    t_period = period;
    t_octaves = octaves;
    t_norm = 0.0f;                                       /* what the octaves' strengths add up to */
    float a = 0.5f;
    for (int o = 0; o < octaves; o++) {
        t_norm += a;
        a *= 0.5f;
    }
    int p = period;
    for (int o = 0; o < octaves; o++) {
        tables[o] = (float *)hb_alloc((uint32_t)(p * p) * 4u);
        if (tables[o] == 0) {
            return 1;
        }
        for (int y = 0; y < p; y++) {
            for (int x = 0; x < p; x++) {
                tables[o][y * p + x] = lattice(x, y, p, seed + (uint32_t)o * 1013u);
            }
        }
        p *= 2;                                          /* the next octave: a lattice twice as many cells across */
    }
    return 0;
}

/* rows row0 .. row0 + rows - 1 of the size x size picture at out (one byte a pixel; out is the whole picture's start).
 * 0 when made, 1 when clouds_begin has not been */
__attribute__((export_name("clouds_rows"))) int clouds_rows(uint8_t *out, int size, int row0, int rows)
{
    if (t_octaves == 0 || size <= 0 || row0 < 0 || rows <= 0 || row0 + rows > size) {
        return 1;
    }
    float cell = (float)t_period / (float)size;          /* first-octave cells a pixel */
    for (int j = row0; j < row0 + rows; j++) {
        for (int i = 0; i < size; i++) {
            float x = ((float)i + 0.5f) * cell;          /* the pixel's middle, in first-octave cells */
            float y = ((float)j + 0.5f) * cell;
            float n = 0.0f;
            float strength = 0.5f;
            int p = t_period;
            for (int o = 0; o < t_octaves; o++) {
                n += strength * noise(x, y, p, tables[o]);
                x *= 2.0f;                               /* each octave twice as fine, */
                y *= 2.0f;
                p *= 2;                                  /* its lattice twice as many cells, so it still wraps, */
                strength *= 0.5f;                        /* and half as strong */
            }
            int v = (int)(n / t_norm * 255.0f + 0.5f);   /* 0..1 to a byte, rounded */
            out[j * size + i] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
        }
    }
    return 0;
}
