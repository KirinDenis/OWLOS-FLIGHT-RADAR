/* the weather, WIFI SCAN and SKY on the tube's glass, see tube_page.h */
#include "tube_page.h"

#if RADAR_TUBE
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "air.h"
#include "display.h"
#include "tube_left.h"
#include "tube_side.h"

#define PW GFX_PW
#define PH GFX_PH
#define ACROSS (LEFT_W / LEFT_BIT)     // the left is counted in pieces of a cache line by 8 rows, as the side is
#define ROWS   8
#define DOWN   (PH / ROWS)
#define STRIP  4                       // rows a maker draws at once
#define COVER  (LEFT_W / 8)            // bytes a row: a bit a pixel, where what moves goes under
#define PIC_H  48                      // the rows of the dial's little picture, at the most
#define UP64(n) (((size_t)(n) + 63) & ~(size_t)63)
#define SKY_ROWS  2                     // SKY's rows put together at a time (sky_half)
#define SKY_BANDS (PH / SKY_ROWS)
#define SKY_LIST  (MARKS * 8)
#define SKY_BAND  (SKY_ROWS * LEFT_W * sizeof(uint16_t))
_Static_assert(LEFT_W == SIDE_X && ROWS % STRIP == 0, "the left ends where the side begins");

static int       s_kind;
static int       s_turned;             // the glass turned over: the frames' pixels the other way round (frame_run)
static int       s_x0;                 // the glass's column of the left's pixel 0 (page_place)
static uint16_t *s_buf[3];
static uint16_t *s_still[2];           // the still pictures, LEFT_W wide
static uint8_t  *s_cover[2];
static int       s_front;              // the one shown; the makers' is the other
static uint32_t *s_strip[2];
static ui_t     *s_u;                  // the round's copies
static air_t    *s_air;
static uint32_t *s_pic;                // the little picture, on nothing

static struct lists {
    uint16_t no[2][DOWN][ACROSS];      // the pieces of both: another number, another picture
    uint16_t has[3][DOWN][ACROSS];     // and the one each frame has
    uint16_t moved[3][PH];             // the pieces of each row of a frame something moving lies on
    uint16_t now[PH], all[PH];         // the same of the picture being drawn, and all to be written of a row
    mark_t   mark[MARKS];
    uint16_t band_at[SKY_BANDS + 1], band_n[SKY_BANDS], band_bits[SKY_BANDS], band_list[SKY_LIST];
} *s_ls;
static int       s_marks, s_box[4], s_has_pic;
static uint32_t  s_now;
static const ui_t *s_live;             // the ui task's own, while it draws a picture

static volatile int s_busy, s_stop;
static int       s_made;               // a round is over and not taken yet
static int       s_page[2];            // the weather's page each still picture has
static int       s_row, s_making;      // the next rows to make; the makers still at it
static int64_t   s_from;
static uint32_t  s_at, s_opened, s_rounds, s_us;
static int       s_stale;
static int       s_looked, s_looks[2]; // other colours since the last round; each still picture the first in them
static uint32_t  s_sky_made;           // what SKY's still picture is made of (skyleft_key)
static uint32_t  s_mark_no, s_half_no[3][2];       // the marks' number; the one each half of each frame has

/* SKY's marks are all over the left, a whole sky of them, and a pixel at a time in the PSRAM each is slow: they are put
 * together in the internal RAM a few rows at a time, on the pieces of the still picture they lie on, and those written out
 * whole. its marks listed by those rows, in the order they are drawn, and the pieces each row of them has */
static uint16_t *s_band[2];            // each core's rows; none: the marks go straight onto the frame, as the weather's
static int       s_banded;             // the list is the marks'

/* what a finger changes at the left: another of it, and a round is due at once */
typedef struct { int wx, page, find, ch, sel, scroll, units; uint32_t sky; } shown_t;
static shown_t   s_shown;

static shown_t shown_of(const ui_t *u)
{
    return (shown_t){ u->wx_page, u->air_page, u->air_find, u->air_ch, u->air_sel, u->air_scroll,
                      u->units.temp | u->units.pres << 8 | u->units.wind << 16, s_kind == ON_SKY ? skyleft_key(u) : 0 };
}

#define STILL (LEFT_W * PH * 2)

size_t page_room(void)
{
    return 2 * UP64(STILL) + 2 * UP64(COVER * PH) + UP64(sizeof(ui_t)) + UP64(sizeof(air_t)) + UP64(PIC_H * PW * sizeof(uint32_t)) +
           UP64(sizeof(struct lists));
}

void page_bands(void *at, size_t n)
{
    const int room = at && n >= 2 * SKY_BAND;
    s_band[0] = room ? (uint16_t *)at : NULL;
    s_band[1] = room ? (uint16_t *)((uint8_t *)at + SKY_BAND) : NULL;
}

void page_open(int kind, void *room, uint16_t *const buf[3], uint32_t *strip0, uint32_t *strip1, int turned)
{
    uint8_t *at = room;
    s_kind = kind;
    s_turned = turned;
    for (int k = 0; k < 2; k++) {
        s_still[k] = (uint16_t *)at;
        at += UP64(STILL);
        s_cover[k] = at;
        at += UP64(COVER * PH);
        memset(s_still[k], 0, STILL);
        memset(s_cover[k], 0, COVER * PH);
        s_page[k] = 0;
    }
    s_u = (ui_t *)at;
    at += UP64(sizeof(ui_t));
    s_air = (air_t *)at;
    at += UP64(sizeof(air_t));
    s_pic = (uint32_t *)at;
    at += UP64(PIC_H * PW * sizeof(uint32_t));
    s_ls = (struct lists *)at;
    memset(s_ls->no, 0, sizeof s_ls->no);
    memset(s_ls->moved, 0, sizeof s_ls->moved);
    s_front = s_made = 0;
    memcpy(s_buf, buf, sizeof s_buf);
    s_strip[0] = strip0;
    s_strip[1] = strip1;
    s_marks = s_has_pic = 0;
    s_banded = 0;
    s_mark_no++;
    s_sky_made = 0;
    s_stop = 0;
    s_stale = 1;
    s_looked = s_looks[0] = s_looks[1] = 0;
    s_opened = 0;
    s_rounds = s_us = 0;
}

void page_close(void)
{
    s_stop = 1;
    while (s_busy) {
        vTaskDelay(1);
    }
    if (s_kind == ON_WEATHER) {
        wxleft_close();
    }
}

int page_busy(void) { return s_busy; }

int page_take(void)
{
    if (!s_made) {
        return 0;
    }
    s_made = 0;
    s_front ^= 1;
    return s_looks[s_front];
}

void page_look(void) { s_stale = s_looked = 1; }

void page_place(int x0) { s_x0 = x0; }

const uint16_t *page_still(void) { return s_still[s_front]; }

int page_due(const ui_t *u, uint32_t now)
{
    const shown_t s = shown_of(u);
    // the weather: a line is drawn in while its page is new, then only the time goes on. the networks: as they are heard. the sky:
    // its clock is looked at
    const uint32_t every = s_kind == ON_AIR ? 80u : s_kind == ON_SKY || now - s_opened >= 2500u ? 1000u : 120u;
    return s_stale || memcmp(&s, &s_shown, sizeof s) || now - s_at >= every;
}

int page_round(ui_t *u, uint32_t now)
{
    const shown_t s = shown_of(u);
    const int stale = s_stale;
    if (s_stale || s.wx != s_shown.wx) {
        s_opened = now;
    }
    s_stale = 0;
    s_at = now;
    ui_frame(u, now);                                  // the clocks and the alerts too. it takes the person's theme
    s_shown = shown_of(u);                             // a network gone is let go there
    left_theme();
    if (s_kind == ON_WEATHER) {
        wxleft_plan(u);
    } else if (s_kind == ON_SKY) {                    // the stars go by marks: the still picture is made only when its glows went
        skyleft_plan(u);
        const uint32_t key = skyleft_key(u);
        if (!stale && key == s_sky_made) {
            return 0;
        }
        s_sky_made = key;
    }
    memcpy(s_u, u, sizeof *u);
    if (u->air) {
        memcpy(s_air, u->air, sizeof *s_air);
        s_u->air = s_air;
    }
    s_page[!s_front] = u->wx_page;
    s_looks[!s_front] = s_looked;
    s_looked = 0;
    s_from = esp_timer_get_time();
    s_row = 0;
    s_making = 2;
    s_busy = 1;
    return 1;
}

void page_make(int part)
{
    canvas_t cv = { .px = s_strip[part], .h = STRIP, .helper = 1 };
    const int wx = s_kind == ON_WEATHER, q = !s_front;
    for (;;) {
        const int j = __atomic_fetch_add(&s_row, 1, __ATOMIC_RELAXED);
        uint32_t changed = 0;
        if (j >= DOWN || s_stop) {
            break;
        }
        for (int y = j * ROWS; y < (j + 1) * ROWS; y += STRIP) {
            cv.y0 = y;
            if (wx) {
                wxleft_draw(s_u, &cv);
            } else if (s_kind == ON_SKY) {
                skyleft_draw(s_u, &cv);
            } else {
                airleft_draw(s_u, &cv);
            }
            for (int r = 0; r < STRIP; r++) {
                changed |= left_row(cv.px + r * PW, y + r, s_still[!q] + (y + r) * LEFT_W, s_still[q] + (y + r) * LEFT_W,
                                    wx ? s_cover[q] + (y + r) * COVER : NULL);
            }
        }
        for (int k = 0; k < ACROSS; k++) {
            s_ls->no[q][j][k] = (uint16_t)(s_ls->no[!q][j][k] + (changed >> k & 1));
        }
    }
    if (__atomic_sub_fetch(&s_making, 1, __ATOMIC_ACQ_REL) == 0) {
        s_rounds++;
        s_us += (uint32_t)(esp_timer_get_time() - s_from);
        s_made = !s_stop;
        s_busy = 0;
    }
}

static void bands_list(void)            // the ui task's, when the marks are others
{
    uint16_t *at = s_ls->band_at, *n = s_ls->band_n;
    int total = 0;
    memset(n, 0, sizeof s_ls->band_n);
    memset(s_ls->band_bits, 0, sizeof s_ls->band_bits);
    for (int k = 0; k < s_marks; k++) {
        int q[4];
        if (left_mark_box(&s_ls->mark[k], q)) {
            const uint16_t bits = (uint16_t)((2u << (q[2] / LEFT_BIT)) - (1u << (q[0] / LEFT_BIT)));
            for (int b = q[1] / SKY_ROWS; b <= q[3] / SKY_ROWS; b++) {
                n[b]++;
                s_ls->band_bits[b] |= bits;
            }
            total += q[3] / SKY_ROWS - q[1] / SKY_ROWS + 1;
        }
    }
    s_banded = total <= SKY_LIST && s_band[0];
    if (!s_banded) {
        return;
    }
    at[0] = 0;
    for (int b = 0; b < SKY_BANDS; b++) {
        at[b + 1] = (uint16_t)(at[b] + n[b]);
        n[b] = at[b];                                  // from here on where the next of it goes
    }
    for (int k = 0; k < s_marks; k++) {
        int q[4];
        if (left_mark_box(&s_ls->mark[k], q)) {
            for (int b = q[1] / SKY_ROWS; b <= q[3] / SKY_ROWS; b++) {
                s_ls->band_list[n[b]++] = (uint16_t)k;
            }
        }
    }
}

int page_moves(const ui_t *u, uint32_t now)
{
    const int wx = s_kind == ON_WEATHER, page = s_page[s_front];
    int all = 0;
    s_live = u;
    s_now = now;
    if (s_kind == ON_SKY) {                            // they may be as they were: then nothing need be written
        if (skyleft_marks(u, now, s_ls->mark, MARKS, &s_marks)) {
            s_mark_no++;
            bands_list();
            all = 1;
        }
    } else {
        s_marks = wx ? wxleft_marks(u, page, now, s_ls->mark, MARKS) : 0;
        s_mark_no++;
    }
    s_has_pic = wx && wxleft_pic(u, page, now, NULL, s_box) && s_box[3] <= PIC_H && s_box[1] + s_box[3] <= PH / 2;
    return all;
}

void page_paint(int f)
{
    for (int j = 0; j < DOWN; j++) {
        for (int k = 0; k < ACROSS; k++) {
            s_ls->has[f][j][k] = (uint16_t)(s_ls->no[s_front][j][k] - 1);
        }
    }
    memset(s_ls->moved[f], 0, sizeof s_ls->moved[f]);
    s_half_no[f][0] = s_half_no[f][1] = s_mark_no - 1;
}

static void pic_put(const left_piece_t *p)             // core 0's: all of it is in the upper half
{
    canvas_t cv = { .px = s_pic, .y0 = s_box[1], .h = s_box[3], .helper = 1 };
    for (int r = 0; r < cv.h; r++) {
        memset(cv.px + r * PW + s_box[0], 0, (size_t)s_box[2] * sizeof *cv.px);
    }
    wxleft_pic(s_live, s_page[s_front], s_now, &cv, s_box);
    left_pic(p, &cv, s_box);
}

void frame_run(uint16_t *fb, int i, const uint16_t *from, int n, int turned)
{
    if (!turned) {
        memcpy(fb + i, from, (size_t)n * sizeof *from);
        return;
    }
    typedef uint32_t __attribute__((may_alias)) word_t;
    uint16_t *to = fb + PW * PH - i - n;               // from[k] goes to to[n - 1 - k]
    int k = 0;
    if (n > 0 && ((uintptr_t)from & 2)) {
        to[n - 1] = from[0];
        k = 1;
    }
    if (!((((uintptr_t)to >> 1) + (uintptr_t)(n - k)) & 1)) {          // two pixels a word, both ways on a word
        const word_t *w = (const word_t *)(const void *)(from + k);
        for (; k + 1 < n; k += 2, w++) {
            *(word_t *)(void *)(to + n - 2 - k) = *w >> 16 | *w << 16;
        }
    }
    for (; k < n; k++) {
        to[n - 1 - k] = from[k];
    }
}

// the left's pixels i .. e - 1 (y * PW + x) written on frame f: to the PSRAM, wherever the glass has them
static void frame_written(int f, int i, int e)
{
    disp_tube_written(s_buf[f] + (s_turned ? PW * PH - e - s_x0 : i + s_x0), (size_t)(e - i) * sizeof(uint16_t));
}

// a row's pieces of bits onto frame f, those side by side together
static void pieces_out(int f, int y, const uint16_t *from, uint32_t bits)
{
    for (int k = 0; bits >> k; k++) {
        int n = 0;
        while (bits >> (k + n) & 1) {
            n++;
        }
        if (n) {
            frame_run(s_buf[f], y * PW + s_x0 + k * LEFT_BIT, from + k * LEFT_BIT, n * LEFT_BIT, s_turned);
            k += n;
        }
    }
}

// so many pieces of a row from one place to another: those of bits, side by side together
static void pieces(uint16_t *to, const uint16_t *from, uint32_t bits)
{
    for (int k = 0; bits >> k; k++) {
        int n = 0;
        while (bits >> (k + n) & 1) {
            n++;
        }
        if (n) {
            memcpy(to + k * LEFT_BIT, from + k * LEFT_BIT, (size_t)n * LEFT_BIT * sizeof(uint16_t));
            k += n;
        }
    }
}

/* a core's half of SKY's left: the pieces the marks lie on now, or lay on in this frame, or the still picture has new, from
 * the still picture with the marks on them */
static void sky_half(int core, int f, int from, int to)
{
    const uint16_t *still = s_still[s_front];
    uint16_t *band = s_band[core];
    for (int j = from / ROWS; j < to / ROWS; j++) {
        uint16_t other = 0;
        for (int k = 0; k < ACROSS; k++) {
            if (s_ls->has[f][j][k] != s_ls->no[s_front][j][k]) {
                s_ls->has[f][j][k] = s_ls->no[s_front][j][k];
                other |= (uint16_t)(1u << k);
            }
        }
        for (int y = j * ROWS; y < (j + 1) * ROWS; y++) {
            s_ls->all[y] = other;
        }
    }
    for (int y0 = from; y0 < to; y0 += SKY_ROWS) {
        const int b = y0 / SKY_ROWS;
        const uint16_t mine = s_ls->band_bits[b];
        uint16_t any = 0;
        for (int y = y0; y < y0 + SKY_ROWS; y++) {
            s_ls->all[y] |= s_ls->moved[f][y] | mine;
            s_ls->now[y] = mine;
            s_ls->moved[f][y] = mine;
            any |= s_ls->all[y];
        }
        if (!any) {
            continue;
        }
        for (int r = 0; r < SKY_ROWS; r++) {
            pieces(band + r * LEFT_W, still + (y0 + r) * LEFT_W, s_ls->all[y0 + r]);
        }
        const left_piece_t p = { .fb = band, .had = s_ls->now, .y0 = y0, .y1 = y0 + SKY_ROWS, .stride = LEFT_W, .base = y0 };
        for (int i = s_ls->band_at[b]; i < s_ls->band_at[b + 1]; i++) {
            left_mark(&p, &s_ls->mark[s_ls->band_list[i]]);
        }
        for (int r = 0; r < SKY_ROWS; r++) {
            pieces_out(f, y0 + r, band + r * LEFT_W, s_ls->all[y0 + r]);
        }
    }
    for (int y = from; y < to; y++) {                  // the rows written on the way to the panel: those side by side together
        const int y0 = y;
        while (y < to && s_ls->all[y]) {
            y++;
        }
        if (y > y0) {
            const int a = __builtin_ctz(s_ls->all[y0]), z = 32 - __builtin_clz((unsigned)s_ls->all[y - 1]);
            frame_written(f, y0 * PW + a * LEFT_BIT, (y - 1) * PW + z * LEFT_BIT);
        }
    }
}

int page_half(int core, int f)
{
    const int from = core ? PH / 2 : 0, to = from + PH / 2;
    const uint16_t *still = s_still[s_front];
    const left_piece_t p = { .fb = s_buf[f], .cover = s_cover[s_front], .had = s_ls->now, .y0 = from, .y1 = to, .turned = s_turned, .x0 = s_x0 };
    if (s_half_no[f][core] == s_mark_no && !s_has_pic) {               // the same marks: only what the still picture has new
        int same = 1;
        for (int j = from / ROWS; j < to / ROWS && same; j++) {
            same = !memcmp(s_ls->no[s_front][j], s_ls->has[f][j], sizeof s_ls->has[f][j]);
        }
        if (same) {
            return 0;
        }
    }
    s_half_no[f][core] = s_mark_no;
    if (s_kind == ON_SKY && s_banded) {
        sky_half(core, f, from, to);
        return 1;
    }
    for (int j = from / ROWS; j < to / ROWS; j++) {
        uint32_t other = 0;
        for (int k = 0; k < ACROSS; k++) {
            const uint16_t g = s_ls->no[s_front][j][k];
            if (g != s_ls->has[f][j][k]) {
                s_ls->has[f][j][k] = g;
                other |= 1u << k;
            }
        }
        for (int y = j * ROWS; y < (j + 1) * ROWS; y++) {
            const uint32_t all = other | s_ls->moved[f][y];
            s_ls->now[y] = 0;
            s_ls->all[y] = (uint16_t)all;
            for (int k = 0; all >> k; k++) {
                int n = 0;
                while (all >> (k + n) & 1) {
                    n++;
                }
                if (n) {
                    frame_run(s_buf[f], y * PW + s_x0 + k * LEFT_BIT, still + y * LEFT_W + k * LEFT_BIT, n * LEFT_BIT, s_turned);
                    k += n;
                }
            }
        }
    }
    for (int k = 0; k < s_marks; k++) {
        left_mark(&p, &s_ls->mark[k]);
    }
    if (!core && s_has_pic) {
        pic_put(&p);
    }
    for (int y = from; y < to; y++) {                  // the rows touched on the way to the panel: those side by side together
        const int y0 = y;
        while (y < to && (s_ls->all[y] | s_ls->now[y])) {
            s_ls->moved[f][y] = s_ls->now[y];
            y++;
        }
        if (y > y0) {
            const int a = __builtin_ctz(s_ls->all[y0] | s_ls->now[y0]), b = 32 - __builtin_clz((unsigned)(s_ls->all[y - 1] | s_ls->now[y - 1]));
            frame_written(f, y0 * PW + a * LEFT_BIT, (y - 1) * PW + b * LEFT_BIT);
        }
    }
    return 1;
}

void page_said(uint32_t *rounds, uint32_t *ms, int *marks)
{
    *rounds = s_rounds;
    *ms = s_rounds ? s_us / s_rounds / 1000u : 0;
    *marks = s_marks;
    s_rounds = s_us = 0;
}
#endif
