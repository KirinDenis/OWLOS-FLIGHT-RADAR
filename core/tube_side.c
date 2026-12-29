/* the side of the radar's page: the light it is drawn in, the time, the plane found, the keys. see tube_side.h, tube_ink.h */
#include "tube_side.h"
#if RADAR_TUBE
#include "light.h"
#include "tube_ink.h"
#include "tube_six.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint16_t *s_l;                  // a piece's light, SIDE_W x MID_H
static uint16_t *s_c;                  // its colours
static int       s_y0, s_h;            // the piece being drawn

void side_begin(void *room, void *six)
{
    s_l = room;
    s_c = room ? s_l + SIDE_W * MID_H : NULL;
    six_room(six);
}
_Static_assert(SIDE_ROOM == SIDE_W * MID_H * 4, "the light's and the colours' of a piece as tall as a page");

/* --- light --- */

void part_on(int y0, int h)
{
    s_y0 = y0;
    s_h = h;
}

void part_rows(int y0, int h)
{
    part_on(y0, h);
    for (int i = 0; i < SIDE_W * h; i++) {
        s_l[i] = SIDE_GROUND;
    }
}

uint16_t *part_light(int y) { return s_l + (y - s_y0) * SIDE_W; }
uint16_t *part_glass(int y) { return s_c + (y - s_y0) * SIDE_W; }

void put(int x, int y, int ink, int cov)
{
    x -= SIDE_X;
    y -= s_y0;
    if (x >= 0 && x < SIDE_W && y >= 0 && y < s_h) {
        uint16_t *p = &s_l[y * SIDE_W + x];
        *p = (uint16_t)(*p + (ink - *p) * cov / 255);
    }
}

void ink_bar(int x, int y, int w, int h, int ink)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            put(x + i, y + j, ink, 255);
        }
    }
}

static int cover(float v) { return v <= 0 ? 0 : v >= 1 ? 255 : (int)(v * 255.0f); }

void line(float x0, float y0, float x1, float y1, float w, int ink)    // its ends round
{
    const float dx = x1 - x0, dy = y1 - y0, n2 = dx * dx + dy * dy, h = w / 2 + 0.5f;
    const int xa = (int)floorf(fminf(x0, x1) - h), xb = (int)ceilf(fmaxf(x0, x1) + h);
    const int ya = (int)floorf(fminf(y0, y1) - h), yb = (int)ceilf(fmaxf(y0, y1) + h);
    for (int y = ya; y <= yb; y++) {
        for (int x = xa; x <= xb; x++) {
            const float px = (float)x - x0, py = (float)y - y0;
            float t = n2 > 0 ? (px * dx + py * dy) / n2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            const float ex = px - t * dx, ey = py - t * dy, d2 = ex * ex + ey * ey;
            if (d2 < h * h) {
                put(x, y, ink, cover(h - sqrtf(d2)));
            }
        }
    }
}

void ring(float cx, float cy, float r, float w, int ink)
{
    const int n = (int)ceilf(r + w);
    for (int y = (int)cy - n; y <= (int)cy + n; y++) {
        for (int x = (int)cx - n; x <= (int)cx + n; x++) {
            const float dx = (float)x - cx, dy = (float)y - cy, c = w / 2 + 0.5f - fabsf(sqrtf(dx * dx + dy * dy) - r);
            if (c > 0) {
                put(x, y, ink, cover(c));
            }
        }
    }
}

void disc(float cx, float cy, float r, int ink)
{
    const int n = (int)ceilf(r + 1);
    for (int y = (int)cy - n; y <= (int)cy + n; y++) {
        for (int x = (int)cx - n; x <= (int)cx + n; x++) {
            const float dx = (float)x - cx, dy = (float)y - cy, d2 = dx * dx + dy * dy;
            if (d2 < (r + 0.5f) * (r + 0.5f)) {
                put(x, y, ink, cover(r + 0.5f - sqrtf(d2)));
            }
        }
    }
}

static const glyph_t *glyph(const font_t *f, char c)
{
    for (int k = 0; k < f->count; k++) {
        if (f->glyphs[k].cp == (uint8_t)c) {
            return &f->glyphs[k];
        }
    }
    return NULL;
}

void text(int x, int y, const char *t, const font_t *f, int ink)
{
    const int adv = f->glyphs[1].adv;                  // each letter as wide
    for (; *t; t++, x += adv) {
        const glyph_t *g = glyph(f, *t);
        if (!g) {
            continue;
        }
        const uint8_t *b = f->bitmap + g->off;
        for (int r = 0; r < g->h; r++, b += (g->w + 1) / 2) {
            for (int c = 0; c < g->w; c++) {
                const int v = ((c & 1) ? b[c >> 1] & 15 : b[c >> 1] >> 4) * 17;
                if (v) {
                    put(x + g->xo + c, y - f->ascent + g->yo + r, ink, v);
                }
            }
        }
    }
}

int  wide(const char *t, const font_t *f) { return (int)strlen(t) * f->glyphs[1].adv; }
void text_r(int x, int y, const char *t, const font_t *f, int ink) { text(x - wide(t, f), y, t, f, ink); }
void text_c(int x, int y, const char *t, const font_t *f, int ink) { text(x - wide(t, f) / 2, y, t, f, ink); }

/* a key: a face lit from above, soft corners, its top edge catching the light. pressed or on, the lamp behind it burns */
void face(int x, int y, int w, int h, int on, int left, int right)
{
    const float r = 7.0f;
    for (int j = 0; j < h; j++) {
        int v = on ? LIT + 40 - 80 * j / h : FACE + 26 - 52 * j / h;
        v += j < 1 ? (on ? 200 : 130) : j >= h - 1 ? -40 : 0;
        for (int i = 0; i < w; i++) {
            float cov = 1.0f;
            const float cx = i < r && left ? r - (float)i - 0.5f : i >= w - r && right ? (float)i + 0.5f - ((float)w - r) : 0;
            const float cy = j < r ? r - (float)j - 0.5f : j >= h - r ? (float)j + 0.5f - ((float)h - r) : 0;
            if (cx > 0 && cy > 0) {
                cov = r + 0.5f - sqrtf(cx * cx + cy * cy);
                cov = cov < 0 ? 0 : cov > 1 ? 1 : cov;
            }
            put(x + i, y + j, v < 0 ? 0 : v, (int)(cov * 255.0f));
        }
    }
}

int ink_on(int on) { return on ? 0 : TEXT; }

/* --- to the glass: the light into colours, the planes over it in theirs, and only the strips that changed --- */

/* the digital look has white in it, a phosphor's picture none: beside it white words draw the eye off the scope. there the
 * light above a quiet word's is pressed together, so the brightest is the lamp's full colour */
static int tone(const side_env_t *e, int l)
{
    l = l > 1023 ? 1023 : l;
    return e->hue || l <= DIM ? l : DIM + (l - DIM) * 27 / 64;
}

void side_tab(const side_env_t *e, uint32_t *px, int w, int h, int x0, int y0, int on)
{
    const float r = 7.0f;
    for (int j = 0; j < h; j++) {
        int v = on ? LIT + 40 - 80 * j / h : FACE + 26 - 52 * j / h;          // as face() has a key
        v += j < 1 ? (on ? 200 : 130) : j >= h - 1 ? -40 : 0;
        for (int i = 0; i < w; i++) {
            float cov = 1.0f;
            const float cx = i < r ? r - (float)i - 0.5f : 0;
            const float cy = j < r ? r - (float)j - 0.5f : j >= h - r ? (float)j + 0.5f - ((float)h - r) : 0;
            if (cx > 0 && cy > 0) {
                cov = r + 0.5f - sqrtf(cx * cx + cy * cy);
                cov = cov < 0 ? 0 : cov > 1 ? 1 : cov;
            }
            int l = v < 0 ? 0 : v;
            for (int d = -1; d <= 1; d++) {            // the dots: the small boards' drawer's, 7 apart
                const float dx = (float)i + 0.5f - (float)w / 2.0f, dy = (float)j + 0.5f - ((float)h / 2.0f + 7.0f * (float)d);
                float c = 2.4f - sqrtf(dx * dx + dy * dy);
                if (c > 0) {
                    c = c > 1 ? 1 : c;
                    l = (int)((float)l * (1.0f - c) + (float)ink_on(on) * c);
                }
            }
            const int x = x0 + i, y = y0 + j;
            px[j * w + i] = (uint32_t)e->col[(y & 3) << 2 | (x & 3)][tone(e, l)] | (uint32_t)(int)(cov * 32.0f + 0.5f) << 16;
        }
    }
}

void side_plate(uint16_t *px, int w, int h, const char *t, int k)
{
    uint8_t rgb[3];
    light_screen_rgb(LIGHT_NODATA, rgb);
    const font_t *f = &FONT_SIDE_S;
    const int x0 = (w - wide(t, f)) / 2, adv = f->glyphs[1].adv, n = (int)strlen(t);
    int top = h, end = 0;                              // the letters' own ink in the middle, not their line
    for (int i = 0; i < n; i++) {
        const glyph_t *g = glyph(f, t[i]);
        if (g && g->h) {
            top = g->yo < top ? g->yo : top;
            end = g->yo + g->h > end ? g->yo + g->h : end;
        }
    }
    const int y0 = (h - (end - top)) / 2 - top;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const int i = x < x0 ? n : (x - x0) / adv, edge = x < 3 || y < 3 || x >= w - 3 || y >= h - 3;
            const glyph_t *g = i < n ? glyph(f, t[i]) : NULL;
            const int c = g ? x - x0 - i * adv - g->xo : -1, r = g ? y - y0 - g->yo : -1;
            int ink = 0;
            if (g && (unsigned)c < g->w && (unsigned)r < g->h) {
                const uint8_t b = f->bitmap[g->off + (uint32_t)(r * ((g->w + 1) / 2) + (c >> 1))];
                ink = c & 1 ? b & 15 : b >> 4;
            }
            const int lit = edge ? 14 : (256 - 40 * y / h) * (15 - ink) / 15;        // lit from above, as the keys are
            const int cr = rgb[0] * lit / 256 * k / 256, cg = rgb[1] * lit / 256 * k / 256, cb = rgb[2] * lit / 256 * k / 256;
            px[y * w + x] = (uint16_t)((cr >> 3) << 11 | (cg >> 2) << 5 | cb >> 3);
        }
    }
}

uint32_t lamp_colour(const side_env_t *e, int l)       // a light's colour in full, 0xRRGGBB: the mean of the dither's square
{
    uint32_t r = 8, g = 8, b = 8;
    for (int k = 0; k < 16; k++) {
        const uint16_t c = e->col[k][tone(e, l)];
        r += (uint32_t)(c >> 11) * 255 / 31;
        g += (uint32_t)(c >> 5 & 63) * 255 / 63;
        b += (uint32_t)(c & 31) * 255 / 31;
    }
    return r / 16 << 16 | g / 16 << 8 | b / 16;
}

/* a row's piece to the glass; the cells it changes are marked. a cell is counted up only when all of it is there */
static CORE_BIG uint8_t s_new[SIDE_CELLS];

_Static_assert(SIDE_SHIFT % 4 == 0 && SIDE_SHIFT < SIDE_CELL_W, "the side's shift keeps the dither's square, in its first cell");

/* the glass's first SIDE_SHIFT columns of the side: its ground, as part_colour makes it there */
static void ground_cols(const side_env_t *e, int y)
{
    uint16_t *to = e->pan + y * SIDE_STRIDE;
    const uint16_t (*q)[1024] = &e->col[(y & 3) << 2];
    for (int d = 0; d < SIDE_SHIFT; d++) {
        const uint16_t c = q[d & 3][tone(e, SIDE_GROUND)];
        if (to[d] != c) {
            to[d] = c;
            s_new[y / SIDE_CELL_H * SIDE_ACROSS] = 1;
        }
    }
}

/* the piece's columns x.. go SIDE_SHIFT right of where they were drawn; the last SIDE_SHIFT, the right margin's, stay off */
void glass_row(const side_env_t *e, int y, int x, int w, const uint16_t *from)
{
    x -= SIDE_X;
    from -= x;
    if (x == 0) {
        ground_cols(e, y);
    }
    const int x1 = x + w < SIDE_W - SIDE_SHIFT ? x + w : SIDE_W - SIDE_SHIFT;
    while (x < x1) {
        const int d = x + SIDE_SHIFT, c = d / SIDE_CELL_W, de = (c + 1) * SIDE_CELL_W < x1 + SIDE_SHIFT ? (c + 1) * SIDE_CELL_W : x1 + SIDE_SHIFT;
        uint16_t *to = e->pan + y * SIDE_STRIDE + d;
        const size_t n = (size_t)(de - d) * 2;
        if (memcmp(from + x, to, n)) {
            memcpy(to, from + x, n);
            s_new[y / SIDE_CELL_H * SIDE_ACROSS + c] = 1;
        }
        x += de - d;
    }
}

void glass_done(const side_env_t *e, int y0, int y1)
{
    int n = 0;
    for (int k = y0 / SIDE_CELL_H * SIDE_ACROSS; k < ((y1 - 1) / SIDE_CELL_H + 1) * SIDE_ACROSS; k++) {
        if (s_new[k]) {
            s_new[k] = 0;
            n++;
            __atomic_store_n(&e->gen[k], (uint16_t)(e->gen[k] + 1), __ATOMIC_RELEASE);
        }
    }
    if (n && e->pace) {
        e->pace(n);
    }
}

void part_colour(const side_env_t *e)
{
    for (int y = 0; y < s_h; y++) {
        const uint16_t *l = s_l + y * SIDE_W;
        uint16_t *to = s_c + y * SIDE_W;
        const uint16_t (*q)[1024] = &e->col[((y + s_y0) & 3) << 2];
        for (int x = 0; x < SIDE_W; x++) {
            to[x] = q[x & 3][tone(e, l[x])];
        }
    }
}

void part_box(const side_env_t *e, int x0, int x1)     // of the piece only these columns, to the glass
{
    for (int y = s_y0; y < s_y0 + s_h; y++) {
        glass_row(e, y, x0, x1 - x0, s_c + (y - s_y0) * SIDE_W + x0 - SIDE_X);
    }
    glass_done(e, s_y0, s_y0 + s_h);
}

void part_close(const side_env_t *e)                    // from the top down, as fast as the pictures take it
{
    for (int y = s_y0; y < s_y0 + s_h; y++) {
        glass_row(e, y, SIDE_X, SIDE_W, s_c + (y - s_y0) * SIDE_W);
        if (y % SIDE_CELL_H == SIDE_CELL_H - 1 || y == s_y0 + s_h - 1) {
            glass_done(e, y / SIDE_CELL_H * SIDE_CELL_H, y + 1);
        }
    }
}

void plane(const side_env_t *e, int shape, int hue, float turn, int cx, int cy, float size)
{
    const uint8_t *q = e->hue ? e->hue[hue] : NULL;
    const uint16_t ink = q ? (uint16_t)((q[0] >> 3) << 11 | (q[1] >> 2) << 5 | q[2] >> 3) : e->col[0][tone(e, BRIGHT)];
    const uint32_t M = 0x07E0F81F, in = (ink | (uint32_t)ink << 16) & M;
    const float a = turn * (float)M_PI / 180.0f, c = cosf(a), s = sinf(a), k = 64.0f / (3.6f * size);
    const int n = (int)(size + 2);
    for (int y = -n; y <= n; y++) {
        for (int x = -n; x <= n; x++) {
            const float gx = ((float)x * c + (float)y * s) * k + 31.5f, gy = ((float)y * c - (float)x * s) * k + 31.5f;
            const int ix = (int)gx, iy = (int)gy, px = cx + x - SIDE_X, py = cy + y - s_y0;
            if (gx < 0 || gy < 0 || ix > 62 || iy > 62 || px < 0 || px >= SIDE_W || py < 0 || py >= s_h) {
                continue;
            }
            const int8_t *g = e->sdf[shape] + iy * 64 + ix;
            const float u = gx - (float)ix, v = gy - (float)iy;
            const float d = ((float)g[0] * (1 - u) + (float)g[1] * u) * (1 - v) + ((float)g[64] * (1 - u) + (float)g[65] * u) * v;
            const float cov = 0.5f - d * size / 127.0f;
            if (cov > 0) {
                const uint32_t w = cov >= 1 ? 32 : (uint32_t)(cov * 32.0f);
                uint16_t *o = &s_c[py * SIDE_W + px];
                uint32_t b = (*o | (uint32_t)*o << 16) & M;
                b = ((b * (32 - w) + in * w) >> 5) & M;
                *o = (uint16_t)(b | b >> 16);
            }
        }
    }
}

/* --- the time, the keys, the plane found --- */

/* a lamp in its own colour as bright as its light, never brighter than the scope: the digital look's. a phosphor's is all
 * in its own */
static void tint(int cx, int cy, int r, const uint8_t rgb[3], int bright)
{
    for (int y = cy - r; y <= cy + r; y++) {
        for (int x = cx - r; x <= cx + r; x++) {
            const int px = x - SIDE_X, py = y - s_y0;
            if (px < 0 || px >= SIDE_W || py < 0 || py >= s_h || s_l[py * SIDE_W + px] < 8) {
                continue;
            }
            const int a = s_l[py * SIDE_W + px] * 256 / BRIGHT, k = 220 * bright / 256;      // how much of it is the lamp's
            const uint16_t was = s_c[py * SIDE_W + px];
            const int wr = (was >> 11) * 255 / 31, wg = (was >> 5 & 63) * 255 / 63, wb = (was & 31) * 255 / 31;
            const int cr = (wr * (256 - a) + rgb[0] * k / 255 * a) >> 8;
            const int cg = (wg * (256 - a) + rgb[1] * k / 255 * a) >> 8;
            const int cb = (wb * (256 - a) + rgb[2] * k / 255 * a) >> 8;
            s_c[py * SIDE_W + px] = (uint16_t)((cr >> 3) << 11 | (cg >> 2) << 5 | cb >> 3);
        }
    }
}

void side_status(const side_env_t *e, const side_status_t *s)
{
    char t[32];
    part_rows(0, 80);
    if (s->hh >= 0) {
        snprintf(t, sizeof t, "%02d:%02d", s->hh % 100, s->mm % 100);
    } else {
        snprintf(t, sizeof t, "--:--");
    }
    text(L, 41, t, &FONT_SIDE_M, BRIGHT);
    const font_t *f = strlen(s->place) > 17 ? &FONT_LABEL : &FONT_SIDE_S;      // a longer line in smaller letters
    snprintf(t, sizeof t, "%.24s", s->place);
    text(L, 68, t, f, TEXT);
    // the planes beside the place, or over it where its name is long. an alarm: its lamp and word in their place
    const char *say = s->lamp[0] ? s->lamp : s->say;
    const int sw = wide(say, &FONT_SIDE_S), lamp = s->lamp[0] ? 14 : 0, off = s->off && !lamp ? 8 : 0;
    const int sy = L + wide(t, f) + 12 > 706 - sw - lamp - off ? 41 : 68, lx = 706 - sw - 10, ly = sy - 6;
    if (off) {                                         // dark on a lit plate: in the quiet words' ink nobody saw it
        face(706 - sw - off, sy - 17, sw + 2 * off - 2, 23, 1, 1, 1);
    }
    text_r(706, sy, say, &FONT_SIDE_S, lamp ? BRIGHT : off ? ink_on(1) : DIM);
    if (lamp) {
        disc((float)lx, (float)ly, 4.0f, BRIGHT);
    }
    const int on = s->pressed == K_HOME;
    face(720, 16, 64, 56, on, 1, 1);
    text_c(752, 50, "HOME", &FONT_SIDE_S, ink_on(on));
    part_colour(e);
    if (lamp && e->hue && (s->rgb[0] | s->rgb[1] | s->rgb[2])) {
        tint(lx, ly, 6, s->rgb, e->k);
    }
    part_close(e);
}

void number(char *t, size_t n, int v)
{
    if (v >= 1000) {
        snprintf(t, n, "%d,%03d", v / 1000, v % 1000);
    } else {
        snprintf(t, n, "%d", v);
    }
}

static void far_text(char *t, size_t n, int far10)      // 8.2, and past a hundred whole
{
    if (far10 >= 1000) {
        snprintf(t, n, "%d", far10 / 10);
    } else {
        snprintf(t, n, "%d.%d", far10 / 10, far10 % 10);
    }
}

void side_card(const side_env_t *e, const side_card_t *s)
{
    char t[32];
    part_rows(80, 192);
    if (!s->have) {
        text(L, 105, "WAITING FOR THE BEAM", &FONT_SIDE_S, DIM);
        part_colour(e);
        part_close(e);
        return;
    }
    text(L, 105, s->picked ? "YOU PICKED" : "FOUND BY THE BEAM", &FONT_SIDE_S, DIM);
    const size_t n = strlen(s->p.flight);
    text(L - 3, n > 12 ? 148 : 153, s->p.flight, n > 12 ? &FONT_SIDE_S : n > 7 ? &FONT_SIDE_M : &FONT_SIDE_L, BRIGHT);
    text(L, 180, s->p.what, &FONT_SIDE_S, TEXT);
    if (s->p.ship && !s->p.alt) {
        snprintf(t, sizeof t, "--");
    } else {
        number(t, sizeof t, s->p.alt);
    }
    text(L, 228, t, &FONT_SIDE_M, BRIGHT);
    text(L, 250, s->high, &FONT_SIDE_S, DIM);
    if (s->p.ship) {
        far_text(t, sizeof t, s->p.kt);
    } else {
        snprintf(t, sizeof t, "%d", s->p.kt);
    }
    text(646, 228, t, &FONT_SIDE_M, BRIGHT);
    text(646, 250, s->fast, &FONT_SIDE_S, DIM);
    far_text(t, sizeof t, s->p.far10);
    text_r(R + 1, 228, t, &FONT_SIDE_M, BRIGHT);
    text_r(R, 250, s->far, &FONT_SIDE_S, DIM);
    ink_bar(L, 266, R - L, 1, 130);
    part_colour(e);
    plane(e, s->p.shape, s->p.hue, (float)s->p.head, 760, 134, 23.0f);
    part_close(e);
}

static void ten_of(char *t, const char *name)          // what the column has room for: whole words, if they say enough
{
    snprintf(t, 11, "%s", name);
    if (strlen(name) > 10 && name[10] != ' ') {
        char *cut = strrchr(t, ' ');
        if (cut && cut - t >= 4) {
            *cut = 0;
        }
    }
}

void side_list(const side_env_t *e, const side_list_t *s)
{
    const int step = s->via[0] ? 27 : 29;              // a line under them: a little closer
    char t[32];
    part_rows(272, 128);
    text(L, 298, "NEAREST", &FONT_SIDE_S, DIM);
    text_r(706, 298, s->high, &FONT_SIDE_S, DIM);
    text_r(R, 298, s->far, &FONT_SIDE_S, DIM);
    for (int k = 0; k < s->n; k++) {
        const int y = 326 + k * step, ink = s->pressed == K_ROW + k || s->lit == k ? BRIGHT : 720;
        ten_of(t, s->p[k].flight);
        text(L + 26, y, t, &FONT_SIDE_S, ink);
        if (s->p[k].ship) {
            far_text(t, sizeof t, s->p[k].kt);
        } else {
            number(t, sizeof t, s->p[k].alt);
        }
        text_r(706, y, t, &FONT_SIDE_S, ink);
        far_text(t, sizeof t, s->p[k].far10);
        text_r(R, y, t, &FONT_SIDE_S, ink);
    }
    text(L, 398, s->via, &FONT_LABEL, 330);
    part_colour(e);
    for (int k = 0; k < s->n; k++) {
        plane(e, s->p[k].shape, s->p[k].hue, (float)s->p[k].head, L + 9, 320 + k * step, 9.0f);
    }
    part_close(e);
}

void side_keys(const side_env_t *e, const side_keys_t *s)
{
    char t[16];
    part_rows(400, 80);
    int on = s->pressed == K_PAGE;
    face(L, 408, 60, 56, on, 1, 1);
    text_c(L + 30, 438, "PAGE", &FONT_SIDE_S, ink_on(on));
    for (int k = 0; k < s->pages; k++) {               // a lamp a page, this one's lit; under SET a lamp each of its own
        ink_bar(L + 31 - s->pages * 5 + k * 10, 448, 8, 3, on ? 0 : k == s->page ? BRIGHT : 300);
    }
    // the range: one rocker, less at its left, more at its right, what it stands at between them
    face(582, 408, 66, 56, s->pressed == K_LESS, 1, 0);
    face(648, 408, 66, 56, s->pressed == K_MORE, 0, 1);
    if (s->word[0]) {                                  // or the picture before this one, and the next
        for (int k = -1; k <= 1; k += 2) {
            const float x = (float)(648 + k * 54), y = 436, w = (float)k * 6.0f;
            const int ink = s->pressed == (k < 0 ? K_LESS : K_MORE) ? 0 : BRIGHT;
            line(x - w * 0.5f, y - 7, x + w * 0.5f, y, 2.4f, ink);
            line(x + w * 0.5f, y, x - w * 0.5f, y + 7, 2.4f, ink);
        }
    } else {
        ink_bar(591, 435, 15, 3, s->pressed == K_LESS ? 0 : s->less ? BRIGHT : 240);
        ink_bar(690, 435, 15, 3, s->pressed == K_MORE ? 0 : s->more ? BRIGHT : 240);
        ink_bar(696, 429, 3, 15, s->pressed == K_MORE ? 0 : s->more ? BRIGHT : 240);
    }
    if (s->word[0]) {                                  // which picture stands at the left, a lamp for each there is
        text_c(648, 441, s->word, &FONT_SIDE_S, BRIGHT);
        const int step = s->of > 6 ? 84 / s->of : 14;
        for (int k = 0; k < s->of; k++) {
            ink_bar(648 - s->of * step / 2 + 1 + k * step, 448, step > 3 ? step - 2 : step - 1, 3, k == s->which ? BRIGHT : 300);
        }
    } else {
        snprintf(t, sizeof t, "%d", s->range);
        text_c(648, 438, t, &FONT_SIDE_M, BRIGHT);
        text_c(648, 456, s->far, &FONT_SIDE_S, 560);
    }
    on = s->pressed == K_SET || s->set;
    face(724, 408, 60, 56, on, 1, 1);
    text_c(754, 442, s->set ? "DONE" : "SET", &FONT_SIDE_S, ink_on(on));
    part_colour(e);
    part_close(e);
}

int side_hit(int x, int y, int page, const side_set_t *set)
{
    x -= SIDE_SHIFT;                                   // where its keys were drawn: the picture went right (glass_row)
    if (x < SIDE_X - 6) {
        return K_NONE;
    }
    if (y >= 400) {
        return x < 577 ? K_PAGE : x < 648 ? K_LESS : x < 719 ? K_MORE : K_SET;
    }
    if (y < 80) {
        return x >= 708 ? K_HOME : K_NONE;
    }
    if (page >= PG_SET) {
        return side_set_hit(set, x, y);
    }
    if (page != PG_PLANE || y < 272) {
        return K_CARD;
    }
    return y < 302 ? K_NONE : K_ROW + ((y - 302) / 29 > 2 ? 2 : (y - 302) / 29);
}
#endif
