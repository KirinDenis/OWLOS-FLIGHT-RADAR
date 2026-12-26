/* screen: see screen.h */
#include <stdio.h>
#include <string.h>
#include "micro.h"
#include "screen.h"

#define GROUND RGB(8, 12, 22)
#define INK    RGB(236, 241, 248)
#define DIM    RGB(110, 128, 156)
#define RULE   RGB(40, 52, 74)
#define WARM   RGB(255, 186, 64)      /* the temperature's line */
#define WET    RGB(70, 150, 255)      /* the rain */
#define AMBER  RGB(255, 170, 40)      /* a server that asks us to wait */
#define RED    RGB(255, 84, 72)       /* a question that did not get its answer */

/* the golden section: the left column 0.618 of the width, the band below 0.382 of the height */
#define SPLIT_X ((GFX_W * 618 + 500) / 1000)
#define SPLIT_Y ((GFX_H * 618 + 500) / 1000)
#define SMALL   2                     /* the scale of the small words: 6 x 10 pixels a letter */

#define MAX_WORDS 32
typedef struct {
    int x, y, scale;
    uint32_t c;
    char t[32];
} word_t;

static word_t       s_word[MAX_WORDS];
static screen_box_t s_box[MAX_WORDS];
static int          s_n;
/* the degree's ring after the big number: where, and how big. r 0: none */
static float        s_deg_x, s_deg_y, s_deg_r;
/* the chart: its box, its hours from the first shown on, and their points */
static int          s_cx0, s_cy0, s_cx1, s_cy1, s_hours;
static float        s_px[FC_HOURS], s_py[FC_HOURS], s_rain_h[FC_HOURS];
static int          s_has_t[FC_HOURS];

static void word(int x, int y, int scale, uint32_t c, const char *t)
{
    if (s_n >= MAX_WORDS || !t[0]) {
        return;
    }
    word_t *w = &s_word[s_n];
    snprintf(w->t, sizeof w->t, "%s", t);
    w->x = x;
    w->y = y;
    w->scale = scale;
    w->c = c;
    s_box[s_n] = (screen_box_t){ x, y, micro_width(w->t, scale), 5 * scale };
    s_n++;
}

/* tenths of a degree as "-3.5"; FC_NONE as "-" */
static void tenths(char *out, size_t cap, int v)
{
    if (v == FC_NONE) {
        snprintf(out, cap, "-");
        return;
    }
    const int a = v < 0 ? -v : v;
    snprintf(out, cap, "%s%d.%d", v < 0 ? "-" : "", a / 10, a % 10);
}

/* how long ago, or how long till: "45 S", "27 MIN", "3 H" */
static void span(char *out, size_t cap, uint32_t ms)
{
    const uint32_t s = ms / 1000u;
    if (s < 60u) {
        snprintf(out, cap, "%u S", (unsigned)s);
    } else if (s < 2u * 3600u) {
        snprintf(out, cap, "%u MIN", (unsigned)(s / 60u));
    } else {
        snprintf(out, cap, "%u H", (unsigned)(s / 3600u));
    }
}

static const char *compass(int deg)
{
    static const char *const P[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
    return P[((deg % 360 + 360) % 360 + 22) / 45 % 8];
}

/* the left column when there is no forecast to show as now: a title and up to four lines */
static void message(int x, int y, const char *title, uint32_t c, const char *const *lines, int n)
{
    word(x, y, 3, c, title);
    y += 15 + 10;
    for (int i = 0; i < n; i++) {
        word(x, y, SMALL, INK, lines[i]);
        y += 10 + 6;
    }
}

static void left_column(const view_t *v, uint32_t now)
{
    const int x = 10;
    char t[40], a[16];
    word(x, 12, SMALL, DIM, v->place);
    const uint32_t age = now - v->got_ms;
    if (v->has_forecast && age < SCREEN_STALE_MS) {
        const forecast_t *f = &v->fc;
        tenths(t, sizeof t, f->now_t10);
        const int big = 7;
        word(x, 32, big, INK, t);
        s_deg_r = f->now_t10 == FC_NONE ? 0.0f : 0.7f * big;
        s_deg_x = (float)(x + micro_width(t, big)) + s_deg_r + 1.0f;
        s_deg_y = 32.0f + s_deg_r + 1.0f;
        if (s_deg_r > 0.0f) {
            word((int)(s_deg_x + s_deg_r) + 6, 32, 3, INK, "C");
        }
        word(x, 76, 3, INK, forecast_kind_name(f->now_kind));
        char feels[16];
        tenths(feels, sizeof feels, f->feels10);
        if (f->humidity != FC_NONE) {
            snprintf(t, sizeof t, "FEELS %s  HUM %d%%", feels, f->humidity);
        } else {
            snprintf(t, sizeof t, "FEELS %s", feels);
        }
        word(x, 100, SMALL, INK, t);
        if (f->wind_kmh != FC_NONE) {
            snprintf(t, sizeof t, "WIND %d KM/H %s%s", f->wind_kmh, f->wind_from != FC_NONE ? "FROM " : "",
                     f->wind_from != FC_NONE ? compass(f->wind_from) : "");
            word(x, 116, SMALL, INK, t);
        }
        span(a, sizeof a, age);
        snprintf(t, sizeof t, "UPDATED %s AGO", a);
        word(x, 132, SMALL, DIM, t);
        return;
    }
    char name[25];                            /* 24 letters of it at most: the column is that wide */
    snprintf(name, sizeof name, "%.24s", v->net_name);
    if (v->net == NET_NONE_SET) {
        static const char *const L[] = { "TYPE WIFI IN THE", "SERIAL MONITOR, THEN", "THE NETWORK'S NAME", "AND ITS PASSWORD" };
        message(x, 40, "NO WIFI SET", AMBER, L, 4);
    } else if (v->net == NET_WRONG_PASSWORD) {
        snprintf(t, sizeof t, "FOR %s", name);
        const char *L[] = { t, "TYPE WIFI AGAIN IN", "THE SERIAL MONITOR" };
        message(x, 40, "WRONG PASSWORD", RED, L, 3);
    } else if (v->net == NET_NOT_FOUND) {
        const char *L[] = { name, "IS NOT IN REACH.", "TRYING AGAIN" };
        message(x, 40, "NO NETWORK", RED, L, 3);
    } else if (v->net == NET_JOINING) {
        const char *L[] = { name };
        message(x, 40, "JOINING", INK, L, 1);
    } else if (v->has_forecast) {
        span(a, sizeof a, age);
        snprintf(t, sizeof t, "THE LAST CAME %s AGO", a);
        const char *L[] = { t, "NOT SHOWN AS NOW" };
        message(x, 40, "TOO OLD", AMBER, L, 2);
    } else if (v->asking || !v->asked) {
        const char *L[] = { "OPEN-METEO" };
        message(x, 40, "ASKING", INK, L, 1);
    } else {
        const char *L[] = { "SEE THE RIGHT FOR", "WHY, AND WHEN IT", "ASKS AGAIN" };
        message(x, 40, "NO FORECAST", RED, L, 3);
    }
}

static void memory_line(int x, int y, const char *label, int kb)
{
    char t[24];
    if (kb < 0) {
        snprintf(t, sizeof t, "%s -", label);
    } else {
        snprintf(t, sizeof t, "%s %d KB", label, kb);
    }
    word(x, y, SMALL, INK, t);
}

static void right_column(const view_t *v)
{
    const int x = SPLIT_X + 10;
    char t[32], a[16];
    word(x, 12, SMALL, DIM, "OPEN-METEO");     /* whose data it is: their licence asks for it */
    uint32_t c = INK;
    if (v->asking) {
        snprintf(t, sizeof t, "ASKING");
    } else if (!v->asked) {
        snprintf(t, sizeof t, "NOT ASKED");
        c = DIM;
    } else if (v->last_http == 0) {
        snprintf(t, sizeof t, "NO ANSWER");
        c = RED;
    } else if (v->last_http == 429) {
        snprintf(t, sizeof t, "HTTP 429");
        c = AMBER;
    } else if (v->last_http != 200) {
        snprintf(t, sizeof t, "HTTP %d", v->last_http);
        c = RED;
    } else if (!v->last_read) {
        snprintf(t, sizeof t, "NOT READ");
        c = RED;
    } else {
        snprintf(t, sizeof t, "HTTP 200");
    }
    word(x, 30, SMALL, c, t);
    if (v->asked && !v->asking && v->last_http && v->last_bytes > 0) {
        snprintf(t, sizeof t, "%d.%d KB %d.%d S", v->last_bytes / 1024, v->last_bytes % 1024 * 10 / 1024,
                 v->last_ms / 1000, v->last_ms % 1000 / 100);
        word(x, 46, SMALL, DIM, t);
    } else if (v->asked && !v->asking) {
        snprintf(t, sizeof t, "IN %d.%d S", v->last_ms / 1000, v->last_ms % 1000 / 100);
        word(x, 46, SMALL, DIM, t);
    }
    if (v->net == NET_UP && !v->asking) {
        span(a, sizeof a, v->next_ms);
        snprintf(t, sizeof t, "NEXT %s", a);
        word(x, 62, SMALL, DIM, t);
    }
    /* the memory: free now, the biggest piece of it, the least since start, what the last question took */
    memory_line(x, 84, "FREE", v->heap_free_kb);
    memory_line(x, 100, "BIGGEST", v->heap_biggest_kb);
    memory_line(x, 116, "LEAST", v->heap_least_kb);
    memory_line(x, 132, "TLS", v->ask_took_kb);
}

static void chart(const view_t *v, uint32_t now)
{
    s_hours = 0;
    s_cx0 = 44;
    s_cx1 = GFX_W - 10;
    s_cy0 = SPLIT_Y + 14;
    s_cy1 = GFX_H - 22;
    if (!v->has_forecast) {
        word(10, s_cy0 + 20, SMALL, DIM, "THE NEXT 24 HOURS: NONE YET");
        return;
    }
    if (now - v->got_ms >= SCREEN_STALE_MS) {
        word(10, s_cy0 + 20, SMALL, DIM, "THE NEXT 24 HOURS: TOO OLD");   /* as the now above */
        return;
    }
    const forecast_t *f = &v->fc;
    /* the time now by the answer's own clock: its "current" plus what the board counted since. no NTP: the hour is all
     * the chart needs, and HTTPS here does not check certificate dates either */
    const int64_t utc = (int64_t)f->now_utc + (int64_t)((now - v->got_ms) / 1000u);
    int k0 = (int)((utc - (int64_t)f->hour0_utc) / 3600);
    if (k0 < 0) {
        k0 = 0;
    }
    s_hours = FC_HOURS - k0;
    if (s_hours <= 1) {
        s_hours = 0;
        word(10, s_cy0 + 20, SMALL, DIM, "THE FORECAST'S HOURS ARE PAST");
        return;
    }
    int lo = 32767, hi = -32768, rain_max = 50;   /* 5 mm an hour fills the band at least */
    for (int i = 0; i < s_hours; i++) {
        const int tv = f->t10[k0 + i];
        if (tv != FC_NONE) {
            lo = tv < lo ? tv : lo;
            hi = tv > hi ? tv : hi;
        }
        if (f->rain10[k0 + i] != FC_NONE && f->rain10[k0 + i] > rain_max) {
            rain_max = f->rain10[k0 + i];
        }
    }
    if (lo > hi) {
        lo = hi = 0;
    }
    if (hi - lo < 20) {                           /* 2 degrees at least from the bottom to the top */
        const int mid = (hi + lo) / 2;
        lo = mid - 10;
        hi = mid + 10;
    }
    const float step = (float)(s_cx1 - s_cx0) / (float)(FC_HOURS - 1);   /* the hour's width stays the same */
    for (int i = 0; i < s_hours; i++) {
        const int tv = f->t10[k0 + i];
        s_px[i] = (float)s_cx0 + step * (float)i;
        s_has_t[i] = tv != FC_NONE;
        s_py[i] = s_has_t[i] ? (float)s_cy1 - 3.0f - (float)(tv - lo) * (float)(s_cy1 - s_cy0 - 6) / (float)(hi - lo) : 0.0f;
        const int r = f->rain10[k0 + i];
        s_rain_h[i] = r == FC_NONE || r <= 0 ? 0.0f : (float)r * (float)(s_cy1 - s_cy0) / (float)rain_max;
    }
    char t[16];
    tenths(t, sizeof t, hi);
    word(10, s_cy0, SMALL, WARM, t);
    tenths(t, sizeof t, lo);
    word(10, s_cy1 - 10, SMALL, WARM, t);
    /* the hours under the chart, at the place's clock: every sixth one, and none too near the edge */
    for (int i = 0; i < s_hours; i++) {
        const int64_t local = (int64_t)f->hour0_utc + (int64_t)(k0 + i) * 3600 + f->utc_offset_s;
        const int h = (int)((local / 3600) % 24);
        if (h % 6 == 0) {
            snprintf(t, sizeof t, "%02d", h);
            const int x = (int)s_px[i] - micro_width(t, SMALL) / 2;
            if (x >= s_cx0 - 4 && x + micro_width(t, SMALL) <= GFX_W - 4) {
                word(x, GFX_H - 14, SMALL, DIM, t);
            }
        }
    }
}

void screen_frame(const view_t *v, uint32_t now)
{
    s_n = 0;
    s_deg_r = 0.0f;
    left_column(v, now);
    right_column(v);
    chart(v, now);
}

void screen_strip(canvas_t *cv)
{
    gfx_fill(cv, 0, cv->y0, GFX_W, cv->h, GROUND, 256);
    gfx_vline(cv, SPLIT_X, 10, SPLIT_Y - 8, RULE, 256);
    gfx_hline(cv, 10, GFX_W - 10, SPLIT_Y, RULE, 256);
    if (s_hours > 0) {
        const float w = (s_px[1] - s_px[0]) * 0.6f;
        for (int i = 0; i < s_hours; i++) {
            if (s_rain_h[i] > 0.0f) {
                const int h = s_rain_h[i] < 1.0f ? 1 : (int)s_rain_h[i];
                gfx_fill(cv, (int)(s_px[i] - w * 0.5f), s_cy1 - h, (int)w > 1 ? (int)w : 1, h, WET, 160);
            }
        }
        gfx_hline(cv, s_cx0, s_cx1, s_cy1, RULE, 256);
        for (int i = 1; i < s_hours; i++) {
            if (s_has_t[i - 1] && s_has_t[i]) {   /* a missing hour is a gap, never a guess */
                gfx_line(cv, s_px[i - 1], s_py[i - 1], s_px[i], s_py[i], 2.0f, WARM, 256);
            }
        }
        if (s_has_t[0]) {
            gfx_disc(cv, s_px[0], s_py[0], 3.5f, WARM, 256);   /* the hour now */
        }
    }
    if (s_deg_r > 0.0f) {
        gfx_ring(cv, s_deg_x, s_deg_y, s_deg_r, 2.5f, INK, 256);
    }
    for (int i = 0; i < s_n; i++) {
        micro_text(cv, s_word[i].x, s_word[i].y, s_word[i].t, s_word[i].c, 256, s_word[i].scale);
    }
}

int screen_words(const screen_box_t **boxes)
{
    *boxes = s_box;
    return s_n;
}
