/* the board under the 7"'s radar in the site's page (RADAR_TUBE), see tube_web.h: what firmware/main/tube.c and tube_page.c
 * call of the board's, here in the browser, beside web/shim/idf_web.h.
 *
 * the clock is the page's, in microseconds, and a delay moves it on. tube.c waits for the panel's frames (pace_show and the
 * others): each such wait is a jump of the clock to the frame it waits for, and twin.c makes the next picture only when the
 * page's own time has caught up with it (tube_web_ahead). the pictures come at the board's pace, the beam turns at its speed.
 * the panel's three frames are memory; the tiles come from the page, through twin.c's twin_map_*; the tube's own settings
 * stay for the page's time; the moving layer's arena, which the tube draws in, is the heap's */
#include "tube_web.h"

#if RADAR_TUBE
#include <emscripten.h>
#include <stdarg.h>
#include "freertos/FreeRTOS.h"
#include "esp_private/gdma.h"
#include "hal/dma_types.h"
#include "display.h"
#include "net.h"
#include "ovl.h"
#include "store.h"
#include "tiles.h"

/* --- the clock --- */
static int64_t s_us;                   // never behind the page's time; a delay puts it ahead

int64_t esp_timer_get_time(void)
{
    const int64_t real = (int64_t)(emscripten_get_now() * 1000.0);
    if (real > s_us) {
        s_us = real;
    }
    return s_us;
}

void vTaskDelay(TickType_t ticks)
{
    s_us = esp_timer_get_time() + (int64_t)ticks * 1000;
}

int tube_web_ahead(void)
{
    return s_us > (int64_t)(emscripten_get_now() * 1000.0);
}

static uint32_t ms_now(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* --- tasks, locks, the log --- */
BaseType_t xTaskCreatePinnedToCore(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio,
                                   TaskHandle_t *made, BaseType_t core)
{
    (void)fn;
    (void)name;
    (void)stack;
    (void)arg;
    (void)prio;
    (void)core;
    if (made) {
        *made = NULL;
    }
    return pdPASS;
}

BaseType_t xTaskCreatePinnedToCoreWithCaps(TaskFunction_t fn, const char *name, uint32_t stack, void *arg, UBaseType_t prio,
                                           TaskHandle_t *made, BaseType_t core, uint32_t caps)
{
    (void)caps;
    return xTaskCreatePinnedToCore(fn, name, stack, arg, prio, made, core);
}

static int s_lock;                     // what every lock points to: something, not NULL

SemaphoreHandle_t xSemaphoreCreateBinary(void)
{
    return (SemaphoreHandle_t)(void *)&s_lock;
}

SemaphoreHandle_t xSemaphoreCreateMutex(void)
{
    return (SemaphoreHandle_t)(void *)&s_lock;
}

void web_log(const char *tag, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    printf("%s: ", tag);
    vprintf(fmt, a);
    printf("\n");
    va_end(a);
}

void web_log_off(const char *tag, const char *fmt, ...)
{
    (void)tag;
    (void)fmt;
}

/* --- the DMA: tube.c starts the RX list (into the frame), then the TX one (out of the strip); the TX one copies both along --- */
struct web_dma {
    int rx;
    gdma_channel_handle_t sibling;     // an RX channel's TX one
    dma_descriptor_t *into;            // a TX channel's: the RX list started for it
};

esp_err_t gdma_new_ahb_channel(const gdma_channel_alloc_config_t *config, gdma_channel_handle_t *made)
{
    struct web_dma *d = calloc(1, sizeof *d);
    if (!d) {
        return ESP_FAIL;
    }
    d->rx = config->direction == GDMA_CHANNEL_DIRECTION_RX;
    d->sibling = config->sibling_chan;
    *made = d;
    return ESP_OK;
}

esp_err_t gdma_get_free_m2m_trig_id_mask(gdma_channel_handle_t chan, uint32_t *mask)
{
    (void)chan;
    *mask = 1;
    return ESP_OK;
}

esp_err_t gdma_connect(gdma_channel_handle_t chan, gdma_trigger_t trig)
{
    (void)chan;
    (void)trig;
    return ESP_OK;
}

esp_err_t gdma_apply_strategy(gdma_channel_handle_t chan, const gdma_strategy_config_t *config)
{
    (void)chan;
    (void)config;
    return ESP_OK;
}

esp_err_t gdma_config_transfer(gdma_channel_handle_t chan, const gdma_transfer_config_t *config)
{
    (void)chan;
    (void)config;
    return ESP_OK;
}

esp_err_t gdma_start(gdma_channel_handle_t chan, intptr_t desc)
{
    if (chan->rx) {
        chan->sibling->into = (dma_descriptor_t *)desc;
        return ESP_OK;
    }
    dma_descriptor_t *w = chan->into;
    for (dma_descriptor_t *t = (dma_descriptor_t *)desc; t && w; t = t->next, w = w->next) {
        memcpy(w->buffer, t->buffer, t->dw0.length);
        w->dw0.length = t->dw0.length;
        t->dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_CPU;
        w->dw0.owner = DMA_DESCRIPTOR_BUFFER_OWNER_CPU;
    }
    chan->into = NULL;
    return ESP_OK;
}

/* --- the panel (display.h): frames 1 and 2 its own, 3 the one the tube lends it --- */
#define PANEL_US 30000u                // the 7"'s panel frame, as lcd_wave7.c gives it before it has measured one
static uint16_t *s_fb[3];
static int       s_shown = 1, s_next = 1;              // on the glass, and the one there from the panel frame s_next_at on
static uint32_t  s_next_at;

static uint16_t *own_frame(int k)
{
    if (!s_fb[k - 1]) {
        s_fb[k - 1] = aligned_alloc(64, (size_t)GFX_PW * GFX_PH * 2);
    }
    return s_fb[k - 1];
}

static void panel_goes_on(void)       // a frame given shows from the panel frame after it was
{
    if (s_next != s_shown && (int32_t)(disp_tube_frames() - s_next_at) >= 0) {
        s_shown = s_next;
    }
}

uint32_t disp_frame_us(void)
{
    return PANEL_US;
}

int disp_bg_ready(void)
{
    return 1;
}

const uint16_t *disp_shown(int *flipped)
{
    if (flipped) {
        *flipped = 0;                  // the page's glass is never turned over
    }
    panel_goes_on();
    return s_fb[s_shown - 1];
}

int disp_tube_ready(void)
{
    return own_frame(1) && own_frame(2);
}

void disp_tube_third(void *fb)
{
    s_fb[2] = fb;
}

uint16_t *disp_tube_frame(int k)
{
    return k == 3 ? s_fb[2] : own_frame(k);
}

int disp_tube_shown(void)
{
    panel_goes_on();
    return s_shown;
}

int disp_tube_next(void)
{
    panel_goes_on();
    return s_next;
}

void disp_tube_show(int k)
{
    panel_goes_on();
    s_next = k;
    s_next_at = disp_tube_frames() + 1;
}

void disp_tube_written(const void *at, size_t bytes)  // no cache between the page and its memory
{
    (void)at;
    (void)bytes;
}

uint32_t disp_tube_frames(void)
{
    return (uint32_t)(esp_timer_get_time() / PANEL_US);
}

uint32_t disp_tube_late(void)
{
    return 0;
}

void disp_tube_pace(void)
{
}

const uint16_t *tube_web_picture(void)
{
    return s_fb[s_next - 1];
}

/* --- the tiles (tiles.h): kept for the page's time. tiles_fetch wants them, the page fetches them in rounds, the next
 * tiles_fetch takes those that came --- */
#define KEPT_MOST 64                   // the one map's 20 at the most, and those round it
#define AGAIN_MS  30000u               // one that did not come is asked for again after this
enum { T_FREE, T_WANTED, T_ASKED, T_CAME, T_KEPT, T_FAILED };
typedef struct {
    tile_id_t id;
    uint8_t  *png;
    uint32_t  len;
    uint32_t  at;                      // last read, or when it did not come, ms
    uint8_t   state;
} tile_t;
static tile_t s_tiles[KEPT_MOST];

static tile_t *find(const tile_id_t *t)
{
    for (int k = 0; k < KEPT_MOST; k++) {
        tile_t *e = &s_tiles[k];
        if (e->state != T_FREE && e->id.z == t->z && e->id.x == t->x && e->id.y == t->y) {
            return e;
        }
    }
    return NULL;
}

static tile_t *room_for(const tile_id_t *t)            // a free place, or the one read or given up longest ago
{
    tile_t *best = NULL;
    for (int k = 0; k < KEPT_MOST; k++) {
        tile_t *e = &s_tiles[k];
        if (e->state == T_FREE) {
            best = e;
            break;
        }
        if ((e->state == T_KEPT || e->state == T_FAILED) && (!best || (int32_t)(e->at - best->at) < 0)) {
            best = e;
        }
    }
    if (best) {
        free(best->png);
        memset(best, 0, sizeof *best);
        best->id = *t;
    }
    return best;
}

int tiles_have(const tile_id_t *t)
{
    tile_t *e = find(t);
    return e && e->state == T_KEPT;
}

void tiles_drop(const tile_id_t *t)
{
    tile_t *e = find(t);
    if (e) {
        free(e->png);
        memset(e, 0, sizeof *e);
    }
}

uint8_t *tiles_copy(const tile_id_t *t, uint8_t *room, uint32_t size, uint32_t *len)
{
    tile_t *e = find(t);
    if (!e || e->state != T_KEPT) {
        return NULL;
    }
    uint8_t *to = e->len <= size ? room : malloc(e->len);
    if (!to) {
        return NULL;
    }
    memcpy(to, e->png, e->len);
    *len = e->len;
    e->at = ms_now();
    return to;
}

int tiles_fetch(const tile_id_t *t, int n, int (*next)(int got))
{
    (void)next;                        // nothing is waited for here
    const uint32_t now = ms_now();
    int kept = 0;
    for (int k = 0; k < n; k++) {
        tile_t *e = find(&t[k]);
        if (!e) {
            e = room_for(&t[k]);
        }
        if (!e) {
            continue;                  // every place has one on its way: asked for at a later round
        }
        if (e->state == T_CAME) {
            e->state = T_KEPT;
        }
        if (e->state == T_FREE || (e->state == T_FAILED && now - e->at >= AGAIN_MS)) {
            e->state = T_WANTED;
        }
        if (e->state == T_KEPT) {
            e->at = now;
            kept++;
        }
    }
    return kept;
}

int tube_web_ask(tile_id_t *to, int most)
{
    int n = 0;
    for (int k = 0; k < KEPT_MOST && n < most; k++) {
        if (s_tiles[k].state == T_WANTED) {
            s_tiles[k].state = T_ASKED;
            to[n++] = s_tiles[k].id;
        }
    }
    return n;
}

void tube_web_came(const tile_id_t *t, const uint8_t *png, int len)
{
    tile_t *e = find(t);
    if (!e || e->state != T_ASKED || len <= 0) {
        return;
    }
    e->png = malloc((size_t)len);
    if (!e->png) {
        return;
    }
    memcpy(e->png, png, (size_t)len);
    e->len = (uint32_t)len;
    e->state = T_CAME;
}

int tube_web_end(void)
{
    const uint32_t now = ms_now();
    int came = 0;
    for (int k = 0; k < KEPT_MOST; k++) {
        tile_t *e = &s_tiles[k];
        if (e->state == T_ASKED) {
            e->state = T_FAILED;
            e->at = now;
        }
        came |= e->state == T_CAME;
    }
    return came;
}

/* --- the tube's settings (store.h), the network (net.h), the moving layer's arena (ovl.h) --- */
static tube_set_t s_set;
static int        s_set_kept;

int store_load_tube(tube_set_t *t)
{
    if (!s_set_kept) {
        return 0;                      // none: tube.c takes its own first ones
    }
    *t = s_set;
    return 1;
}

void store_save_tube(const tube_set_t *t)
{
    s_set = *t;
    s_set_kept = 1;
}

int net_up(void)
{
    return 1;                          // the page fetches: it is on the net if the page is
}

void *ovl_lend(void)
{
    static void *arena;
    if (!arena) {
        arena = aligned_alloc(64, OVL_ARENA);
    }
    return arena;
}

void ovl_back(void)
{
}
#endif
