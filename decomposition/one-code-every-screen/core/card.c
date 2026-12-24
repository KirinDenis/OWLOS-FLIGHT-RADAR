/* the test card: see card.h */
#include <stdio.h>
#include "card.h"
#include "micro.h"

#if GFX_PAPER
#define GROUND RGB(255, 255, 255)          /* the paper */
#define INK    RGB(0, 0, 0)
#define DIM    RGB(150, 150, 150)          /* light grey, printed */
#else
#define GROUND RGB(8, 12, 22)              /* the glass, not quite black: a black bar still shows on it */
#define INK    RGB(236, 241, 248)
#define DIM    RGB(104, 124, 154)
#define BALL   RGB(255, 186, 64)
#define VEIL   RGB(16, 22, 36)             /* under the BOOT card */
#endif

static const uint32_t BAR[8] = {
    RGB(255, 0, 0), RGB(0, 255, 0), RGB(0, 0, 255), RGB(255, 255, 255),
    RGB(0, 255, 255), RGB(255, 0, 255), RGB(255, 255, 0), RGB(0, 0, 0),
};
static const char BAR_LETTER[] = "RGBWCMYK";

#define MAX_WORDS 24
typedef struct {
    int x, y, scale, layer;
    uint32_t c;
    char t[40];
} word_t;

static const char *s_board = "", *s_chip = "", *s_driver = "";
static word_t     s_word[MAX_WORDS];
static card_box_t s_box[MAX_WORDS];
static int        s_n;
static int        s_s;                          /* the scale of the small words */
static int        s_sx, s_sy, s_sw, s_sh;       /* the part of the glass every word is in */
static int        s_bars_y, s_bars_h, s_steps_y, s_steps_h, s_bar_w, s_gap;
#if !GFX_PAPER
static float      s_ball_x, s_ball_y, s_ball_r;
static int        s_hint, s_hx, s_hy, s_hw, s_hh, s_hbar_y, s_hbar_w;
#endif

void card_init(const char *board, const char *chip, const char *driver)
{
    s_board = board;
    s_chip = chip;
    s_driver = driver;
}

static void word(int x, int y, int scale, uint32_t c, int layer, const char *t)
{
    if (s_n >= MAX_WORDS) {
        return;
    }
    word_t *w = &s_word[s_n];
    snprintf(w->t, sizeof w->t, "%s", t);
    w->x = x;
    w->y = y;
    w->scale = scale;
    w->layer = layer;
    w->c = c;
    /* a letter is 5 rows of its cell of 6: the sixth is the gap under it */
    s_box[s_n] = (card_box_t){ x, y, micro_width(w->t, scale), 5 * scale, layer };
    s_n++;
}

/* the largest scale up to want at which t fits room */
static int fit(const char *t, int want, int room)
{
    int s = want;
    while (s > 1 && micro_width(t, s) > room) {
        s--;
    }
    return s;
}

static void centred(int x0, int w, int y, int scale, uint32_t c, int layer, const char *t)
{
    word(x0 + (w - micro_width(t, scale)) / 2, y, scale, c, layer, t);
}

#if !GFX_PAPER
/* 0..1..0 over a period: a ball's way between two walls */
static float there_and_back(uint32_t now, uint32_t period)
{
    const float f = (float)(now % period) / (float)period;
    return f < 0.5f ? f * 2.0f : 2.0f - f * 2.0f;
}
#endif

void card_frame(uint32_t now, int count, const char *screen, uint32_t hint_ms)
{
    const int small = GFX_W < GFX_H ? GFX_W : GFX_H;
    s_s = small / 100 < 2 ? 2 : small / 100;   /* 2 up to a 300-row screen, 4 on 480 rows */
#if GFX_ROUND
    /* the square inside the circle: the corners of the glass are not there */
    const int side = (int)((float)GFX_W * 0.7071f) & ~1;
    s_sx = (GFX_W - side) / 2;
    s_sy = (GFX_H - side) / 2;
    s_sw = s_sh = side;
#else
    const int m = 4 * s_s;
    s_sx = s_sy = m;
    s_sw = GFX_W - 2 * m;
    s_sh = GFX_H - 2 * m;
#endif
    /* the golden section: the words above, 0.618 of the height; the bars and the steps share the rest so again */
    const int text_h = (s_sh * 618 + 500) / 1000;
    const int rest = s_sh - text_h;
    s_bars_h = (rest * 618 + 500) / 1000;
    s_steps_h = rest - s_bars_h;
    s_bars_y = s_sy + text_h;
    s_steps_y = s_bars_y + s_bars_h;
    s_gap = s_s / 2 > 0 ? s_s / 2 : 1;
    s_bar_w = (s_sw - 7 * s_gap) / 8;

    s_n = 0;
    char line[5][40];
    int scale[5];
    uint32_t colour[5];
    int n = 0;
    snprintf(line[n], sizeof line[n], "%s", s_board);
    scale[n] = fit(line[n], 2 * s_s, s_sw);
    colour[n++] = INK;
    snprintf(line[n], sizeof line[n], "%s  %s", s_chip, s_driver);
    scale[n] = fit(line[n], s_s, s_sw);
    colour[n++] = INK;
    snprintf(line[n], sizeof line[n], "%d X %d%s", GFX_W, GFX_H, GFX_ROUND ? " ROUND" : GFX_PAPER ? " PAPER" : "");
    scale[n] = fit(line[n], s_s, s_sw);
    colour[n++] = DIM;
    if (screen && *screen) {
        snprintf(line[n], sizeof line[n], "SCREEN %s", screen);
        scale[n] = fit(line[n], s_s, s_sw);
        colour[n++] = DIM;
    }
#if GFX_PAPER
    snprintf(line[n], sizeof line[n], "PRINT %d", count);
#else
    if (count < 0) {
        snprintf(line[n], sizeof line[n], "FPS -");      /* not known: the PC's picture */
    } else {
        snprintf(line[n], sizeof line[n], "FPS %d.%d", count / 10, count % 10);
    }
#endif
    scale[n] = fit(line[n], s_s, s_sw);
    colour[n++] = INK;

    const int gap = 3 * s_s;
    int total = gap * (n - 1);
    for (int i = 0; i < n; i++) {
        total += 5 * scale[i];
    }
    int y = s_sy + (text_h - total) / 2;
    for (int i = 0; i < n; i++) {
        centred(s_sx, s_sw, y, scale[i], colour[i], 0, line[i]);
        y += 5 * scale[i] + gap;
    }
    for (int i = 0; i < 8; i++) {                 /* each bar's letter, under it */
        const char t[2] = { BAR_LETTER[i], 0 };
        centred(s_sx + i * (s_bar_w + s_gap), s_bar_w, s_bars_y + s_bars_h - 6 * s_s, s_s, DIM, 0, t);
    }

#if !GFX_PAPER
    s_ball_r = 2.0f * (float)s_s;
    s_ball_x = (float)s_sx + s_ball_r + there_and_back(now, 3100) * ((float)s_sw - 2.0f * s_ball_r);
    s_ball_y = (float)s_sy + s_ball_r + there_and_back(now, 2300) * ((float)s_sh - 2.0f * s_ball_r);

    s_hint = hint_ms > 0;
    if (s_hint) {
        /* the BOOT card: big enough to read through wrong colours, words alone, one per line */
        const int pad = 3 * s_s, room = s_sw - 2 * pad;
        const char *a = "SCREEN WRONG?", *b = "PRESS BOOT";
        char now_is[40];
        snprintf(now_is, sizeof now_is, "NOW %s", screen && *screen ? screen : "?");
        const int big = fit(a, 2 * s_s, room), sm = fit(now_is, s_s, room);
        int w = micro_width(a, big);
        if (micro_width(now_is, sm) > w) {
            w = micro_width(now_is, sm);
        }
        s_hw = w + 2 * pad;
        s_hh = pad + 5 * big + gap + 5 * big + gap + 5 * sm + gap + s_s + pad;
        s_hx = (GFX_W - s_hw) / 2;
        s_hy = (GFX_H - s_hh) / 2;
        int hy = s_hy + pad;
        centred(s_hx, s_hw, hy, big, INK, 1, a);
        hy += 5 * big + gap;
        centred(s_hx, s_hw, hy, big, INK, 1, b);
        hy += 5 * big + gap;
        centred(s_hx, s_hw, hy, sm, DIM, 1, now_is);
        hy += 5 * sm + gap;
        s_hbar_y = hy;
        s_hbar_w = (int)((int64_t)(s_hw - 2 * pad) * hint_ms / CARD_HINT_MS);   /* the time left, shrinking */
    }
#else
    (void)now;
    (void)hint_ms;
#endif
}

void card_strip(canvas_t *cv)
{
    gfx_fill(cv, 0, cv->y0, GFX_W, cv->h, GROUND, 256);

    /* the edge, and the mark at the top middle pointing up */
#if GFX_ROUND
    gfx_ring(cv, GFX_W * 0.5f, GFX_H * 0.5f, GFX_W * 0.5f - 1.5f, 2.0f, INK, 256);
    const float top = 5.0f;
#else
    const int e = s_gap;
    gfx_fill(cv, 0, 0, GFX_W, e, INK, 256);
    gfx_fill(cv, 0, GFX_H - e, GFX_W, e, INK, 256);
    gfx_fill(cv, 0, 0, e, GFX_H, INK, 256);
    gfx_fill(cv, GFX_W - e, 0, e, GFX_H, INK, 256);
    const float top = (float)(e + 1);
#endif
    const float mx = GFX_W * 0.5f, mh = 3.0f * (float)s_s;
    gfx_tri(cv, mx - mh, top + mh, mx + mh, top + mh, mx, top, INK, 256);

    /* the bars, each in a thin frame so that black and white show on any ground */
    const int bar_h = s_bars_h - 7 * s_s;
    for (int i = 0; i < 8; i++) {
        const int x = s_sx + i * (s_bar_w + s_gap);
        gfx_fill(cv, x - 1, s_bars_y - 1, s_bar_w + 2, bar_h + 2, DIM, 256);
        gfx_fill(cv, x, s_bars_y, s_bar_w, bar_h, BAR[i], 256);
    }
    /* the steps, black to white */
    for (int i = 0; i < 8; i++) {
        const int v = i * 255 / 7, x = s_sx + i * (s_bar_w + s_gap);
        gfx_fill(cv, x - 1, s_steps_y - 1, s_bar_w + 2, s_steps_h - s_s + 2, DIM, 256);
        gfx_fill(cv, x, s_steps_y, s_bar_w, s_steps_h - s_s, RGB(v, v, v), 256);
    }

    for (int i = 0; i < s_n; i++) {
        if (s_word[i].layer == 0) {
            micro_text(cv, s_word[i].x, s_word[i].y, s_word[i].t, s_word[i].c, 256, s_word[i].scale);
        }
    }

#if !GFX_PAPER
    gfx_disc(cv, s_ball_x, s_ball_y, s_ball_r, BALL, 256);
    if (s_hint) {
        gfx_fill(cv, s_hx - 1, s_hy - 1, s_hw + 2, s_hh + 2, INK, 256);
        gfx_fill(cv, s_hx, s_hy, s_hw, s_hh, VEIL, 256);
        gfx_fill(cv, s_hx + 3 * s_s, s_hbar_y, s_hbar_w, s_s, INK, 256);
        for (int i = 0; i < s_n; i++) {
            if (s_word[i].layer == 1) {
                micro_text(cv, s_word[i].x, s_word[i].y, s_word[i].t, s_word[i].c, 256, s_word[i].scale);
            }
        }
    }
#endif
}

int card_words(const card_box_t **boxes)
{
    *boxes = s_box;
    return s_n;
}
