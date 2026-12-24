/* the column beside the demo. see hud.h */
#include "hud.h"
#include "micro.h"
#include "screen.h"
#include <stdio.h>
#include <string.h>

#define M        8                     /* the column's margin */
#define EVERY_MS 500                   /* the numbers, again twice a second */

/* the chart's plot, in the column */
#define PLOT_X   (SIDE_X + M)
#define PLOT_W   (SIDE_W - 2 * M)
#define PLOT_Y   (HUD_H + 19)
#define PLOT_H   (CHART_H - 33)
#define SLICE_MS (10000 / PLOT_W)      /* a column of the chart: 10 s across */

/* the keys: two rows of two, the lower with the knob between - and + */
#define KEY_GAP  4
#define KEY_H    ((KEYS_H - 3 * KEY_GAP) / 2)
#define KEY_W    ((SIDE_W - 2 * 6 - KEY_GAP) / 2)
#define STEP_W   34

static uint32_t s_since;               /* the numbers' half second began */
static int s_frames;
static uint32_t s_took_sum;
static int s_fps10, s_ms;

static uint16_t s_col[PLOT_W];         /* the slowest frame of each slice, ms; the last is the newest */
static int s_filled;                   /* columns that have a slice in them */
static uint32_t s_slice_at;            /* the slice being filled began */
static uint16_t s_slice_max;
static int s_begun;

static int s_down = KEY_NONE;          /* the key a finger is on */

void hud_start(void)
{
    s_begun = 0;
    s_frames = 0;
    s_took_sum = 0;
    s_fps10 = 0;
    s_ms = 0;
    s_filled = 0;
    s_slice_max = 0;
    s_down = KEY_NONE;
    memset(s_col, 0, sizeof s_col);
}

unsigned hud_frame(uint32_t now, uint32_t took_ms)
{
    unsigned changed = 0;
    if (!s_begun) {
        s_since = s_slice_at = now;
        s_begun = 1;
    }
    s_frames++;
    s_took_sum += took_ms;
    if (now - s_since >= EVERY_MS) {
        s_fps10 = (int)((uint32_t)s_frames * 10000u / (now - s_since));
        s_ms = (int)(s_took_sum / (uint32_t)s_frames);
        s_frames = 0;
        s_took_sum = 0;
        s_since = now;
        changed |= 1u << PART_HUD;
    }
    if (took_ms > s_slice_max) {
        s_slice_max = (uint16_t)(took_ms > 9999 ? 9999 : took_ms);
    }
    while (now - s_slice_at >= SLICE_MS) {             /* a slice done: the chart moves one column on */
        memmove(s_col, s_col + 1, sizeof s_col - sizeof s_col[0]);
        s_col[PLOT_W - 1] = s_slice_max;
        s_filled += s_filled < PLOT_W;
        s_slice_max = 0;
        s_slice_at += SLICE_MS;
        changed |= 1u << PART_CHART;
    }
    return changed;
}

int hud_fps10(void) { return s_fps10; }
int hud_ms(void) { return s_ms; }

/* --- the keys --- */

static rect_t key_rect(int k)
{
    const int y0 = UPPER_H + KEY_GAP, y1 = y0 + KEY_H + KEY_GAP;
    switch (k) {
    case KEY_DEMO: return (rect_t){ SIDE_X + 6, y0, KEY_W, KEY_H };
    case KEY_LOOK: return (rect_t){ SIDE_X + 6 + KEY_W + KEY_GAP, y0, KEY_W, KEY_H };
    case KEY_LESS: return (rect_t){ SIDE_X + 6, y1, STEP_W, KEY_H };
    default:       return (rect_t){ SIDE_X + SIDE_W - 6 - STEP_W, y1, STEP_W, KEY_H };
    }
}

int hud_key_at(int x, int y)
{
    for (int k = 0; k < KEYS; k++) {
        const rect_t r = key_rect(k);
        if (rect_has(&r, x, y)) {
            return k;
        }
    }
    return KEY_NONE;
}

void hud_key_middle(int k, int *x, int *y)
{
    const rect_t r = key_rect(k);
    *x = r.x + r.w / 2;
    *y = r.y + r.h / 2;
}

/* a key lights while the finger is on it, and does what it says when the finger is lifted there. slid off: nothing */
int hud_touch(int x, int y, int down, unsigned *changed)
{
    const int at = hud_key_at(x, y);
    if (down) {
        if (at != s_down) {
            s_down = at;
            *changed |= 1u << PART_KEYS;
        }
        return KEY_NONE;
    }
    const int done = s_down != KEY_NONE && at == s_down ? s_down : KEY_NONE;
    if (s_down != KEY_NONE) {
        *changed |= 1u << PART_KEYS;
    }
    s_down = KEY_NONE;
    return done;
}

/* --- drawing --- */

static void edge(light_t *lt)                         /* the column's left edge: a hairline down the glass */
{
    light_bar(lt, SIDE_X, lt->y0, 1, lt->h, QUIET);
}

static void draw_numbers(light_t *lt)
{
    char t[16];
    const int base = 27;                               /* the big number's feet */
    snprintf(t, sizeof t, "%d.%d", s_fps10 / 10, s_fps10 % 10);
    light_text(lt, SIDE_X + M, base, t, &FONT_LARGE, TEXT);
    light_text(lt, SIDE_X + M + light_wide(t, &FONT_LARGE) + 4, base, "FPS", &FONT_TINY, DIM);
    snprintf(t, sizeof t, "%d", s_ms);
    const int w = micro_text(lt, SIDE_X + M, base + 10, t, TEXT, 2);
    light_text(lt, SIDE_X + M + w + 5, base + 20, "MS A FRAME", &FONT_TINY, DIM);
}

static int chart_top(void)                             /* the ms the plot's top line stands for */
{
    static const int STEPS[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
    int most = 0;
    for (int i = PLOT_W - s_filled; i < PLOT_W; i++) {
        most = s_col[i] > most ? s_col[i] : most;
    }
    for (int k = 0; k < (int)(sizeof STEPS / sizeof STEPS[0]); k++) {
        if (most * 115 / 100 <= STEPS[k]) {
            return STEPS[k];
        }
    }
    return 10000;
}

static void draw_chart(light_t *lt)
{
    char t[16];
    light_bar(lt, SIDE_X + M, HUD_H, SIDE_W - 2 * M, 1, QUIET);   /* the part begins */
    light_text(lt, SIDE_X + M, HUD_H + 13, "FRAME TIME", &FONT_TINY, DIM);
    const int top = chart_top();
    snprintf(t, sizeof t, "%d MS", top);
    micro_text(lt, PLOT_X + PLOT_W - micro_width(t, 1), HUD_H + 8, t, DIM, 1);
    light_bar(lt, PLOT_X, PLOT_Y, PLOT_W, 1, QUIET);            /* the top line: that many ms */
    light_bar(lt, PLOT_X, PLOT_Y + PLOT_H, PLOT_W, 1, QUIET);   /* and nothing */
    micro_text(lt, PLOT_X, PLOT_Y + PLOT_H + 4, "10 S AGO", DIM, 1);
    micro_text(lt, PLOT_X + PLOT_W - micro_width("NOW", 1), PLOT_Y + PLOT_H + 4, "NOW", DIM, 1);
    if (!s_filled) {
        return;
    }
    /* the slices: a soft light under the line, then the line, then now */
    float px = 0, py = 0;
    for (int i = PLOT_W - s_filled; i < PLOT_W; i++) {
        const int v = s_col[i] > top ? top : s_col[i];
        const float x = (float)(PLOT_X + i) + 0.5f, y = (float)(PLOT_Y + PLOT_H) - (float)(v * PLOT_H) / (float)top;
        light_bar(lt, PLOT_X + i, (int)y + 1, 1, PLOT_Y + PLOT_H - (int)y - 1, 70);
        if (i > PLOT_W - s_filled) {
            light_line(lt, px, py, x, y, 1.2f, TEXT);
        }
        px = x;
        py = y;
    }
    light_disc(lt, px, py, 2.2f, BRIGHT);
}

static void key(light_t *lt, int k, const char *word, const font_t *f)
{
    const rect_t r = key_rect(k);
    const int on = s_down == k;
    light_key(lt, r.x, r.y, r.w, r.h, on);
    light_text_c(lt, r.x + r.w / 2, r.y + r.h / 2 + f->ascent / 2 - (f == &FONT_LARGE ? 3 : 0), word, f, light_key_ink(on));
}

static void draw_keys(light_t *lt, const hud_says_t *s)
{
    char t[8];
    light_bar(lt, SIDE_X + M, UPPER_H, SIDE_W - 2 * M, 1, QUIET);
    key(lt, KEY_DEMO, s->demo, &FONT_TINY);
    key(lt, KEY_LOOK, s->look, &FONT_TINY);
    key(lt, KEY_LESS, "-", &FONT_LARGE);
    key(lt, KEY_MORE, "+", &FONT_LARGE);
    const rect_t r = key_rect(KEY_LESS);
    const int mid = SIDE_X + SIDE_W / 2;
    light_text_c(lt, mid, r.y + 14, s->knob, &FONT_TINY, DIM);
    snprintf(t, sizeof t, "%d", s->knob_v);
    micro_text(lt, mid - micro_width(t, 2) / 2, r.y + 20, t, TEXT, 2);
}

void hud_draw(light_t *lt, const hud_says_t *s)
{
    light_fill(lt, GROUND);
    edge(lt);
    if (lt->y0 < HUD_H) {
        draw_numbers(lt);
    } else if (lt->y0 < UPPER_H) {
        draw_chart(lt);
    } else {
        draw_keys(lt, s);
    }
}
