/* the tube's left while it is a page: its colours, the still picture's rows, what moves over it. see tube_left.h */
#include "tube_left.h"

#if RADAR_TUBE
#include <math.h>
#include <string.h>
#include "ui_int.h"

#define PHOSPHOR_MOST 800              // no brighter than the lens is: of 1023

static theme_t  s_theme;
static int      s_digital;
static const uint16_t (*s_light)[1024];
static uint16_t s_at[256];             // a phosphor's light by how bright the page has it
static CORE_BIG uint32_t s_ink[256];   // and that light's colour
static const uint8_t BAYER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

/* a mark is drawn a pixel at a time, a whole sky of them on SKY: its square roots worked out where they are wanted. the
 * library's sqrtf is two calls away, in the PSRAM the code runs from, and that waits on the panel's reading of it. root()
 * is the library's own way (newlib, __ieee754_sqrtf), so the same to the bit. the code itself stays out of the internal
 * RAM, as all this board's drawing does that is not on the panel's clock (gfx.h) */
#ifdef ESP_PLATFORM
static inline float root(float x)
{
    float a = x, r, t2, t3, t4, t5, t6, t7;
    __asm__("sqrt0.s   %[t2], %[a]\n\t"
            "const.s   %[t3], 0\n\t"
            "maddn.s   %[t3], %[t2], %[t2]\n\t"
            "nexp01.s  %[t4], %[a]\n\t"
            "const.s   %[r], 3\n\t"
            "addexp.s  %[t4], %[r]\n\t"
            "maddn.s   %[r], %[t3], %[t4]\n\t"
            "nexp01.s  %[t3], %[a]\n\t"
            "neg.s     %[t5], %[t3]\n\t"
            "maddn.s   %[t2], %[r], %[t2]\n\t"
            "const.s   %[r], 0\n\t"
            "const.s   %[t6], 0\n\t"
            "const.s   %[t7], 0\n\t"
            "maddn.s   %[r], %[t5], %[t2]\n\t"
            "maddn.s   %[t6], %[t2], %[t4]\n\t"
            "const.s   %[t4], 3\n\t"
            "maddn.s   %[t7], %[t4], %[t2]\n\t"
            "maddn.s   %[t3], %[r], %[r]\n\t"
            "maddn.s   %[t4], %[t6], %[t2]\n\t"
            "neg.s     %[t2], %[t7]\n\t"
            "maddn.s   %[r], %[t3], %[t2]\n\t"
            "maddn.s   %[t7], %[t4], %[t7]\n\t"
            "mksadj.s  %[t2], %[a]\n\t"
            "nexp01.s  %[a], %[a]\n\t"
            "maddn.s   %[a], %[r], %[r]\n\t"
            "neg.s     %[t3], %[t7]\n\t"
            "addexpm.s %[r], %[t2]\n\t"
            "addexp.s  %[t3], %[t2]\n\t"
            "divn.s    %[r], %[a], %[t3]"
            : [r] "=&f"(r), [a] "+f"(a), [t2] "=&f"(t2), [t3] "=&f"(t3), [t4] "=&f"(t4), [t5] "=&f"(t5), [t6] "=&f"(t6), [t7] "=&f"(t7));
    return r;
}
#else
static inline float root(float x) { return sqrtf(x); }
#endif

static uint32_t rgb_of(const uint8_t *q) { return RGB(q[0], q[1], q[2]); }

static uint32_t between(uint32_t a, uint32_t b, float t)
{
    uint32_t o = 0;
    for (int s = 0; s <= 16; s += 8) {
        const float x = (float)((a >> s) & 255), y = (float)((b >> s) & 255);
        o |= (uint32_t)lroundf(x + (y - x) * t) << s;
    }
    return o;
}

static uint32_t grey(int v) { return RGB(v, v, v); }

static inline int bright(uint32_t c) { return (int)(((c >> 16 & 255) * 77 + (c >> 8 & 255) * 150 + (c & 255) * 29) >> 8); }

void left_look(const uint16_t (*light)[1024], const uint8_t (*ramp)[3], int colour, int digital)
{
    static const uint8_t FROM[3] = { 2, 1, 0 };        // the warning's and the low planes': the theme's nearest
    s_digital = digital;
    s_light = light;
    if (digital) {
        const theme_t *of = &UI_THEME[FROM[colour % 3]];
        const uint32_t dark = rgb_of(ramp[0]), glass = rgb_of(ramp[1]), quiet = rgb_of(ramp[2]), main = rgb_of(ramp[3]);
        s_theme = (theme_t){ "TUBE", dark, between(dark, glass, 0.35f), glass, between(dark, glass, 0.5f), main, quiet, rgb_of(ramp[4]),
                             between(quiet, main, 0.45f), of->low, of->alarm, colour ? P_VIOLET : of->home };     // one's own network: not in an alarm's red
        return;
    }
    s_theme = (theme_t){ "TUBE", grey(0), grey(12), grey(44), grey(22), grey(190), grey(100), grey(240), grey(145), grey(205), grey(255), grey(225) };
    for (int v = 0; v < 256; v++) {
        s_at[v] = (uint16_t)(v * PHOSPHOR_MOST / 255);
        const uint16_t c = light[2][s_at[v]];          // the dither's middle
        s_ink[v] = RGB((c >> 11) * 255 / 31, (c >> 5 & 63) * 255 / 63, (c & 31) * 255 / 31);
    }
}

void left_theme(void) { TH = &s_theme; }

// 8 bits a colour into the panel's 5, 6 and 5, d its place's of the dither
static inline uint16_t packed(unsigned r, unsigned g, unsigned b, unsigned d)
{
    r = (r + (d >> 1)) >> 3;
    g = (g + (d >> 2)) >> 2;
    b = (b + (d >> 1)) >> 3;
    return (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b));
}

uint32_t left_row(const uint32_t *px, int y, const uint16_t *was, uint16_t *out, uint8_t *cover)
{
    const uint8_t *bm = BAYER[y & 3];
    uint32_t changed = 0;
    for (int k = 0; k < LEFT_W / LEFT_BIT; k++, px += LEFT_BIT, was += LEFT_BIT, out += LEFT_BIT) {
        uint16_t now[LEFT_BIT];
        if (s_digital) {
            for (int x = 0; x < LEFT_BIT; x++) {
                now[x] = packed(px[x] >> 16 & 255, px[x] >> 8 & 255, px[x] & 255, bm[x & 3]);
            }
        } else {
            for (int x = 0; x < LEFT_BIT; x++) {
                now[x] = s_light[(y & 3) << 2 | (x & 3)][s_at[bright(px[x])]];
            }
        }
        if (memcmp(now, out, sizeof now)) {
            memcpy(out, now, sizeof now);
        }
        changed |= memcmp(now, was, sizeof now) ? 1u << k : 0;
        for (int i = 0; cover && i < LEFT_BIT / 8; i++) {
            uint8_t bits = 0;
            for (int x = 0; x < 8; x++) {
                bits |= (uint8_t)((px[i * 8 + x] >> 24 ? 1 : 0) << x);
            }
            uint8_t *to = &cover[k * (LEFT_BIT / 8) + i];
            if (*to != bits) {
                *to = bits;
            }
        }
    }
    return changed;
}

static inline uint32_t ink_of(uint32_t c) { return s_digital ? c : s_ink[bright(c)]; }    // a colour as the page's phosphor has it

static inline void put(uint16_t *o, uint32_t c, int a, unsigned d)             // an ink (ink_of) over a frame's pixel
{
    const int r = (*o >> 11) * 255 / 31, g = (*o >> 5 & 63) * 255 / 63, b = (*o & 31) * 255 / 31;
    *o = packed((unsigned)(r + ((int)(c >> 16 & 255) - r) * a / 255), (unsigned)(g + ((int)(c >> 8 & 255) - g) * a / 255),
                (unsigned)(b + ((int)(c & 255) - b) * a / 255), d);
}

// the rows and columns of a piece a box has
static int box_in(const left_piece_t *p, float x0, float y0, float x1, float y1, int b[4])
{
    b[0] = x0 < 0.0f ? 0 : (int)x0;
    b[1] = y0 < (float)p->y0 ? p->y0 : (int)y0;
    b[2] = x1 >= (float)(LEFT_W - 1) ? LEFT_W - 1 : (int)ceilf(x1);
    b[3] = y1 >= (float)(p->y1 - 1) ? p->y1 - 1 : (int)ceilf(y1);
    return b[0] <= b[2] && b[1] <= b[3];
}

/* a row's pixel 0; its pixels go on by step_of. a frame turned over has its rows last first, each back to front */
static inline uint16_t *row_of(const left_piece_t *p, int y)
{
    return p->turned ? p->fb + (GFX_PH - 1 - y) * GFX_PW + GFX_PW - 1 : p->fb + (y - p->base) * (p->stride ? p->stride : GFX_PW);
}
static inline int step_of(const left_piece_t *p) { return p->turned ? -1 : 1; }

// a mark's ink on a pixel of its row, s its step; bits: the row's pieces it lays on, given to the piece's had once the row is done
static inline void put_on(uint16_t *row, int s, int x, int y, uint32_t ink, int a, uint32_t *bits)
{
    if (a > 0) {
        put(row + s * x, ink, a > 255 ? 255 : a, BAYER[y & 3][x & 3]);
        *bits |= 1u << (x / LEFT_BIT);
    }
}

static void mark_round(const left_piece_t *p, const mark_t *mark)              // a glow, a ring, the moon
{
    const mark_t here = *mark, *m = &here;             // read at every pixel: from the internal RAM, not from the page's room
    const uint32_t ink = ink_of(m->c);
    const float r = m->kind == MARK_GLOW ? m->w : m->kind == MARK_RING ? m->x1 + m->w * 0.5f + 0.5f : m->x1 + 0.5f, r2 = r * r, over = 1.0f / r2;
    const float k = cosf(m->y1 * 2.0f * 3.14159265f), side = m->y1 < 0.5f ? 1.0f : -1.0f;
    int b[4];
    if (!box_in(p, m->x0 - r, m->y0 - r, m->x0 + r, m->y0 + r, b)) {
        return;
    }
    for (int y = b[1]; y <= b[3]; y++) {
        uint16_t *row = row_of(p, y);
        const int s = step_of(p);
        uint32_t bits = 0;
        const float dy = (float)y - m->y0, h2 = m->x1 * m->x1 - dy * dy, half = m->kind == MARK_MOON && h2 > 0.0f ? root(h2) : 0.0f;
        for (int x = b[0]; x <= b[2]; x++) {
            const float dx = (float)x - m->x0, d2 = dx * dx + dy * dy;
            if (d2 >= r2) {
                continue;
            }
            if (m->kind == MARK_GLOW) {
                const float f = 1.0f - d2 * over;
                put_on(row, s, x, y, ink, (int)((float)m->a * f * f), &bits);
                continue;
            }
            const float d = root(d2);
            if (m->kind == MARK_RING) {
                const float in = m->w * 0.5f + 0.5f - fabsf(d - m->x1);
                put_on(row, s, x, y, ink, (int)((float)m->a * (in > 1.0f ? 1.0f : in)), &bits);
                continue;
            }
            const float in = r - d, l = side * dx - k * half + 0.5f;           // the disc's edge; the sunlit side's (moon_pic)
            const float lit = l < 0.0f ? 0.0f : l > 1.0f ? 1.0f : l;
            put_on(row, s, x, y, ink, (int)((float)m->a * (in > 1.0f ? 1.0f : in) * (0.16f + 0.84f * lit)), &bits);
        }
        if (bits) {
            p->had[y] |= (uint16_t)bits;
        }
    }
}

static inline int ink_at(const uint8_t *b, int w, int h, int x, int y)         // of 15
{
    if (x < 0 || y < 0 || x >= w || y >= h) {
        return 0;
    }
    const uint8_t v = b[y * ((w + 1) >> 1) + (x >> 1)];
    return x & 1 ? v & 15 : v >> 4;
}

static void mark_words(const left_piece_t *p, const mark_t *mark)
{
    const mark_t here = *mark, *m = &here;
    const uint32_t ink = ink_of(m->c), dark = ink_of(TH->bg0);
    const font_t *f = m->font;
    int pen = (int)lroundf(m->x0);
    const int top = (int)lroundf(m->y0), rim = m->over ? 1 : 0;
    if (top > p->y1 || top + f->line_h + 4 < p->y0) {
        return;
    }
    for (const char *s = m->say; *s; s++) {
        int lo = 0, hi = (int)f->count - 1;
        const glyph_t *g = NULL;
        while (lo <= hi && !g) {
            const int q = (lo + hi) / 2, cp = f->glyphs[q].cp;
            g = cp == (uint8_t)*s ? &f->glyphs[q] : NULL;
            if (cp < (uint8_t)*s) {
                lo = q + 1;
            } else {
                hi = q - 1;
            }
        }
        if (!g) {
            continue;
        }
        const glyph_t gl = *g;
        const uint8_t *bits = f->bitmap + gl.off;
        for (int r = -rim; r < gl.h + rim; r++) {
            const int y = top + gl.yo + r;
            if (y < p->y0 || y >= p->y1) {
                continue;
            }
            uint16_t *row = row_of(p, y);
            const int s = step_of(p);
            uint32_t had = 0;
            for (int c = -rim; c < gl.w + rim; c++) {
                const int x = pen + gl.xo + c;
                if (x < 0 || x >= LEFT_W) {
                    continue;
                }
                int v = 0;
                if (rim) {                             // the dark round it: as much as the nearest ink
                    int most = 0;
                    for (int k = 0; k < 9; k++) {
                        const int q = ink_at(bits, gl.w, gl.h, c + k % 3 - 1, r + k / 3 - 1);
                        most = q > most ? q : most;
                        v = k == 4 ? q : v;
                    }
                    put_on(row, s, x, y, dark, most * 12 * m->a / 255, &had);
                } else {
                    v = ink_at(bits, gl.w, gl.h, c, r);
                }
                put_on(row, s, x, y, ink, v * 17 * m->a / 255, &had);
            }
            if (had) {
                p->had[y] |= (uint16_t)had;
            }
        }
        pen += gl.adv;
    }
}

int left_mark_box(const mark_t *m, int box[4])
{
    float l, t, r, b;
    if (m->kind == MARK_WORDS) {
        l = m->x0 - 4.0f;
        r = m->x0 + (float)font_gwidth(m->font, m->say) + 4.0f;     // the glass's pixels, as mark_words lays them
        t = m->y0 - 4.0f;
        b = m->y0 + (float)m->font->line_h + 5.0f;
    } else if (m->kind == MARK_LINE) {
        const float hw = (m->w < 1.0f ? 1.0f : m->w) * 0.5f + 1.0f;
        l = fminf(m->x0, m->x1) - hw;
        r = fmaxf(m->x0, m->x1) + hw;
        t = fminf(m->y0, m->y1) - hw;
        b = fmaxf(m->y0, m->y1) + hw;
    } else {
        const float q = (m->kind == MARK_GLOW ? m->w : m->kind == MARK_RING ? m->x1 + m->w * 0.5f + 0.5f : m->x1 + 0.5f) + 1.0f;
        l = m->x0 - q;
        r = m->x0 + q;
        t = m->y0 - q;
        b = m->y0 + q;
    }
    box[0] = l < 0.0f ? 0 : (int)l;
    box[1] = t < 0.0f ? 0 : (int)t;
    box[2] = r > (float)(LEFT_W - 1) ? LEFT_W - 1 : (int)r;
    box[3] = b > (float)(GFX_PH - 1) ? GFX_PH - 1 : (int)b;
    return box[0] <= box[2] && box[1] <= box[3] && m->a;
}

void left_mark(const left_piece_t *p, const mark_t *m)
{
    if (m->kind == MARK_WORDS) {
        mark_words(p, m);
        return;
    }
    if (m->kind != MARK_LINE) {
        mark_round(p, m);
        return;
    }
    const mark_t here = *m;
    m = &here;                                         // read at every pixel: from the internal RAM, not from the page's room
    const uint32_t ink = ink_of(m->c);
    const float w = m->w < 1.0f ? 1.0f : m->w, a = (float)m->a * (m->w < 1.0f ? m->w : 1.0f), hw = w * 0.5f + 0.5f;    // thinner than a pixel: fainter
    const float dx = m->x1 - m->x0, dy = m->y1 - m->y0, l2 = dx * dx + dy * dy, over = l2 > 1e-4f ? 1.0f / l2 : 0.0f;
    int ya = (int)ceilf(fminf(m->y0, m->y1) - hw), yb = (int)floorf(fmaxf(m->y0, m->y1) + hw);
    int xa = (int)ceilf(fminf(m->x0, m->x1) - hw), xb = (int)floorf(fmaxf(m->x0, m->x1) + hw);
    ya = ya < p->y0 ? p->y0 : ya;
    yb = yb >= p->y1 ? p->y1 - 1 : yb;
    xa = xa < 0 ? 0 : xa;
    xb = xb >= LEFT_W ? LEFT_W - 1 : xb;
    if (xa > xb || a < 1.0f) {
        return;
    }
    // how wide the line is along a row, either way of where it crosses the row
    const float reach = fabsf(dy) > 0.5f ? hw * sqrtf(l2) / fabsf(dy) + 0.5f : 1e6f;
    for (int y = ya; y <= yb; y++) {
        uint16_t *o = row_of(p, y);
        const int s = step_of(p);
        uint32_t bits = 0;
        const uint8_t *cover = m->over || !p->cover ? NULL : p->cover + y * (LEFT_W / 8);
        const float py = (float)y - m->y0, at = reach < 1e5f ? m->x0 + dx * py / dy : 0.0f;
        const int a0 = reach < 1e5f && at - reach > (float)xa ? (int)(at - reach) : xa, b0 = reach < 1e5f && at + reach < (float)xb ? (int)(at + reach) + 1 : xb;
        for (int x = a0; x <= b0; x++) {
            if (cover && cover[x >> 3] >> (x & 7) & 1) {
                continue;
            }
            const float px = (float)x - m->x0;
            float t = (px * dx + py * dy) * over;
            t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
            const float ex = px - dx * t, ey = py - dy * t, d2 = ex * ex + ey * ey;
            if (d2 >= hw * hw) {
                continue;
            }
            const float k = hw - root(d2);
            const int am = (int)(a * (k > 1.0f ? 1.0f : k));
            if (am > 0) {
                put(o + s * x, ink, am, BAYER[y & 3][x & 3]);
                bits |= 1u << (x / LEFT_BIT);
            }
        }
        if (bits) {
            p->had[y] |= (uint16_t)bits;
        }
    }
}

void left_pic(const left_piece_t *p, const canvas_t *cv, const int box[4])
{
    const int ya = box[1] > p->y0 ? box[1] : p->y0, yb = box[1] + box[3] < p->y1 ? box[1] + box[3] : p->y1;
    for (int y = ya; y < yb; y++) {
        const uint32_t *row = cv->px + (y - cv->y0) * GFX_PW;
        uint16_t *o = row_of(p, y);
        const int s = step_of(p);
        for (int x = box[0]; x < box[0] + box[2]; x++) {
            const uint32_t c = row[x];
            if (!c) {
                continue;
            }
            const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, a0 = (int)(c >> 24), most = r > g ? (r > b ? r : b) : g > b ? g : b;
            const int a = a0 > most ? a0 : most;       // drawn over black: as bright as it was, that much of it
            if (a) {
                put(o + s * x, ink_of(RGB(r * 255 / a, g * 255 / a, b * 255 / a)), a, BAYER[y & 3][x & 3]);
                p->had[y] |= (uint16_t)(1u << (x / LEFT_BIT));
            }
        }
    }
}
#endif
