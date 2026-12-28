/* what an instrument on the radar's side is made of, for the plane's six (tube_six.c) and the ship's (tube_ship.c): a canvas in
 * full colours, a plate with its screws, a bezel and a glass, scales, small figures, drums, a pointer, a compass card.
 *
 * by a tube they are lit by the one lamp, as the scope is. by the digital look what they are made of, the plate, the
 * bezels, the faces, is in the lamp's colour (m), and what has a colour of its own keeps it (o).
 *
 * the still part of a page, all but what moves on it, takes the better part of a second to draw: it is kept, and made
 * ahead a few rows at a time while another page is shown (still6) */
#pragma once
#include "font.h"
#include "tube_side.h"
#include <math.h>

#define D2R     0.01745329f
#define PAD6    0.045f                 // the plate round the six, in instrument widths
#define CELL    ((int)(SIX_W / (3.0f + 2.0f * PAD6)))
#define CARD6   0.86f                  // the compass card, in glass radii
#define CARDM   140                    // it, two of its pixels a pixel of the glass's
#define ROWS6   16                     // the still part is made so many rows at a time
#define LAMPS6  8                      // the lights of a panel

// the site's instrument colours
#define HIGH  0xEAF7FFu
#define DIMF  0x7F95ADu
#define RADIO 0xFFB848u
#define WIRE  0x5CE1FFu
#define SOS   0xFF3B3Bu
#define CLOSE 0xFFE14Au
#define GOOD  0x7DFFA8u

typedef struct { int cx, cy, rad; } dial_t;
typedef struct { int x0, y0, w, h; } piece_t;                  // a canvas: a box of the page, its rows and columns the screen's
typedef struct { int x, y, w, h; float px; } win_t;            // a window cut in a face, and how tall the figures in it are
typedef struct { const char *say; uint32_t c; int small; } lamp6_t;    // small: its word in the lesser figures, even where the larger fit
typedef struct {
    int      radial;                   // 0: from (x0, y0) to (x1, y1); 1: the circles (x0 y0 r0) to (x1 y1 r1)
    float    x0, y0, r0, x1, y1, r1;
    int      n;
    float    at[3];
    uint32_t c[3];
    float    a[3];
} grad_t;

struct dial6 {
    uint16_t *kept;                    // the still part, SIX_W x SIX_H, as it is on the glass
    uint32_t *px;                      // what is being drawn, 0xRRGGBB
    const void *hue;                   // what kept was made for
    const void *whose;                 // and whose it is: a six_t
    uint16_t mark;
    int      lit, rows;                // the lights lit in it; how far it is made
    int      own;                      // the digital look
    uint32_t k;                        // how bright the picture is, of 256 (side_env_t)
    int      ready;                    // the card is drawn
    uint32_t ramp[256];                // the lamp's colours, by the light
    uint8_t  card[CARDM * CARDM];      // what is written on the card, north up
};
extern struct dial6 dial6;

#define DRAWN 0x01000000u              // in the top byte: something was drawn over the still part here

static inline uint32_t *row_of(const piece_t *c, int y) { return y < c->y0 || y >= c->y0 + c->h ? NULL : dial6.px + (y - c->y0) * c->w; }

static inline uint32_t blend(uint32_t d, uint32_t s, uint32_t a)               // a of 256
{
    const uint32_t ia = 256u - a;
    const uint32_t rb = (((s & 0xFF00FFu) * a + (d & 0xFF00FFu) * ia) >> 8) & 0xFF00FFu;
    const uint32_t g = (((s & 0x00FF00u) * a + (d & 0x00FF00u) * ia) >> 8) & 0x00FF00u;
    return rb | g;
}

static inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float cover(float v) { return v <= 0.0f ? 0.0f : v >= 1.0f ? 1.0f : v; }
static inline uint32_t mixc(uint32_t a, uint32_t b, float t) { return blend(a, b, (uint32_t)(clampf(t, 0, 1) * 256.0f)); }

static inline int light_of(uint32_t c) { return (int)((c >> 16 & 255) * 77 + (c >> 8 & 255) * 151 + (c & 255) * 28) >> 8; }

/* a colour as the page's look has it. m: what an instrument is made of; o: with a colour of its own, a tube has but one */
static inline uint32_t m(uint32_t c) { return dial6.ramp[light_of(c)]; }
static inline uint32_t o(uint32_t c) { return dial6.own ? gfx_by(c, dial6.k) : m(c); }

static inline void put6(const piece_t *cv, uint32_t *row, int x, uint32_t c, float k)
{
    x -= cv->x0;
    if (x >= 0 && x < cv->w && k > 0.0f) {
        row[x] = blend(row[x], c, k >= 1.0f ? 256u : (uint32_t)(k * 256.0f)) | DRAWN;
    }
}

static inline float ease6(float v, float aim, float tau, float dt) { return v + (aim - v) * (1.0f - expf(-dt / tau)); }
static inline float least6(float k, float R6) { return fmaxf(k * R6, 9.5f); }          // a figure's height: never too small to read

void fill6(const piece_t *cv, int x, int y, int w, int h, uint32_t c, float k);
void poly6(const piece_t *cv, const float *p, int n, uint32_t c, float k);             // convex, six corners at the most
void line6(const piece_t *cv, float x0, float y0, float x1, float y1, float w, uint32_t c, float k);
void ring6(const piece_t *cv, float cx, float cy, float ri, float ro, const grad_t *g, uint32_t one, float k1);
void disc6(const piece_t *cv, float x, float y, float r, uint32_t c, float k);
void loop6(const piece_t *cv, float x, float y, float r, float w, uint32_t c, float k);
void tick6(const piece_t *cv, const dial_t *c, float a, float r0, float r1, float w, uint32_t col);
void turned6(const piece_t *cv, float cx, float cy, float a, const float *q, int n, float k, float ox, float oy, uint32_t col, float al);
void pointer6(const piece_t *cv, const dial_t *c, float a, float tip);
float glare6(const dial_t *c, float x, float y);               // the light of the glass at a pixel

const font_t *fig6_font(float px);
int   fig6_w(const font_t *f, const char *s);
void  fig6(const piece_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c);          // its ink's middle at (x, y)
void  fig6_in(const piece_t *cv, const font_t *f, const char *s, float x, float y, uint32_t c, int left, int ya, int yb);
float fig6_ink(const font_t *f, const char *s, float u, float v);

win_t drum6(const dial_t *c, int n, float mx, float my);
void  cut6(const piece_t *cv, const win_t *w);
void  drums6(const piece_t *cv, const win_t *w, float value, int n, int stripes);

void  screws6(const piece_t *cv, const dial_t *c);
void  lamps6(const piece_t *cv, const dial_t *c, const lamp6_t *lamp, int lit, const char *name);
void  card6_face(const piece_t *cv, const dial_t *c);          // the compass: its still part, and the card turned
void  card6(const piece_t *cv, const dial_t *c, float head);
uint32_t between6(const uint8_t *t, int w, int32_t u, int32_t v);     // a square's value between its pixels, u and v in 256ths

/* a page of six: the glasses, and who draws on them */
typedef struct {
    const dial_t *glass[6];            // NULL: no more
    void (*looks)(void);               // the look is another: its colours made again. NULL: none kept
    void (*draw)(const piece_t *cv);   // the faces, in this piece
} six_t;

dial_t dial6_at(int k);                // the place of the k-th, three in a row
int  still6(const side_env_t *e, const six_t *s, int lit, int rows);          // rows of the still part a call; 1: all of it is there
void still6_lay(void);                 // it into the piece the page has begun
/* a box of the plate drawn again: the still part, and over it draw(d). all: into the piece begun, not to the glass */
void paint6(const side_env_t *e, const int box[4], void (*draw)(int d, const piece_t *cv), int d, int all);
