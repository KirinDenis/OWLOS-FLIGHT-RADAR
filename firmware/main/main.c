/*
 * OWLOS Flight Radar - the aircraft around home on the ViewOwl screens (core/config.h).
 * core 0: WiFi, the fetch task (asks the server every few seconds, merges the answer into the
 *         sky), the console (settings from the site over the USB line)
 * core 1: the screen task - touch and BOOT in, copy the sky, draw the frame in strips
 * before the site sent any settings it shows the demo sky, so the board is never blank.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "button.h"
#include "keys.h"
#include "console.h"
#include "deskpic.h"
#include "demo.h"
#include "display.h"
#include "font.h"
#include "gfx.h"
#include "led.h"
#include "logbuf.h"
#include "busy.h"
volatile uint32_t g_busy;                              // TEMP (busy.h): here, as every build sets the bits
#include "net.h"
#include "air_radio.h"
#include "map.h"
#include "qr_site.h"
#include "sky.h"
#include "store.h"
#include "sun.h"
#include "tiles.h"
#include "touch.h"
#include "ui.h"
#include "wx_parse.h"
#if RADAR_OVERLAY
#include "ovl.h"
#include "tube.h"
#endif
#ifdef PIN_AMP_EN
#include "driver/gpio.h"
#endif
#if DISP_EPD
#include "paper.h"
#endif

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_ota_ops.h"           // esp_ota_get_running_partition, asked once before the PSRAM stacks
#include "esp_memory_utils.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

// FLIGHT_VERSION comes from CHANGES.md (firmware/CMakeLists.txt), and FLIGHT_BETA when its line says (beta)
#ifndef FLIGHT_BETA
#define FLIGHT_BETA 0
#endif
#define DEMO_BYTES     6144            /* the demo's answer: 12 planes */
#define FREE_EVERY_MS  5000u           /* the free networks allow a request a second */
#define FR24_EVERY_MS  20000u          /* FR24 counts credits: slower */

static const char *TAG = "flight";

static CORE_BIG sky_t    s_sky;        // written by the fetch task, under s_lock
static demo_t            s_demo;
static fr_cfg_t          s_cfg;        // the settings in use: the screen changes them, the site too
static secrets_t         s_sec;
static nets_t            s_nets;       // the networks it remembers, the first is the one in s_sec
static SemaphoreHandle_t s_lock;
static SemaphoreHandle_t s_say;                        // say_cfg's line, made by two tasks
static TaskHandle_t      s_fetch;
static CORE_BIG ui_t     s_ui;
static volatile int      s_cfg_new;    // the site sent settings: the screen takes s_cfg
static volatile int      s_skip_align; // the page said skip the touch alignment
static volatile int      s_align_told = -1;   // what the page last heard of it, -1: tell it again
static char              s_server[24];
static int               s_http;
static uint32_t          s_fetched;
static volatile uint32_t s_wifi_try;   // when WiFi settings last came, from the site or the screen
static volatile int      s_demo_on;    // the demo sky is up: no WiFi set, or the one set is not there
static volatile int      s_screen = -1, s_screen_set = -1;   // the 2.8" CYD's screen revision: now, and what the site asks
static char              s_home_ask[64];   // a home typed on the screen, for the fetch task to find. "": none
#if DESK_SQUARE
static uint8_t           s_ask_ships;      // s_home_ask is SHIPS' own point (SET's SHIPS AT), not home. under s_lock
static sea_at_t          s_sea_at;         // where SHIPS looks (core/sea.h): store_load_sea_at. under s_lock
static uint8_t           s_map_ships;      // and the planes or the ships on it: store_load_map_ships. the screen task's
static volatile int      s_sea_at_new;     // the site or the fetch task changed it: the screen takes it
#endif
#if UI_DESK
static uint8_t           s_map_light;      // the desk's MAP light or dark: store_load_map_light. the screen task's
static int16_t           s_dome_up;        // SKY's dome turned this far: store_load_dome_up. the screen task's
#if RADAR_BIG
static uint8_t           s_desk_bare;      // the big desk's HIDE PANELS: store_load_desk_bare. under s_lock
static volatile int      s_desk_bare_new;  // the site changed it: the screen takes it
static uint8_t           s_desk_light;     // SET's DESK MAP, BIGL_*: store_load_desk_light. under s_lock
static volatile int      s_desk_light_new; // the site changed it: the screen takes it
#endif
static int               s_start;          // the app it starts in (core/ui.h ui_start_now): store_load_start. the screen task's
#define START_SETTLE_MS 3000               /* kept once it has stayed this long: an app passed through is not written */
#endif
static char              s_said[40];       // what the fetch task tells the screen: a home found, a watched plane
static uint32_t          s_said_ms;        // for how long
static volatile int      s_said_new;
static watchlist_t       s_watch;          // the planes to follow (core/watch.h), under s_lock
static volatile uint32_t s_watch_pick;     // one of them just came in range: the screen picks it
static uint32_t          s_watch_sel;      // and the one it picked so: shown, not followed (follow). the UI task's
static uint32_t          s_watch_asked;    // ms of the last lookup of one, 0: ask now
static light_t           s_light;          // what happened, for the LED (core/light.h), under s_lock
static light_cfg_t       s_light_cfg;      // what lights it: the screen's and the site's, under s_lock
static scope_opt_t       s_opt;            // the radar's options: the gear's and the site's, under s_lock
static volatile int      s_opt_new;        // the site sent them: the screen takes them
static volatile int      s_light_new;      // the site sent LED settings: the screen takes them
static volatile int      s_light_test;     // the site asked for the LED's red, green, blue
static volatile int      s_align_ask;      // the site asked for TOUCH: the crosses on the screen
static char              s_newest[12];     // the version the site has (update_check), "": not heard. under s_lock

/* how the last run ended, for a board found standing still: did it start again (and why), or
 * did the picture stop with the board running? the uptime goes to NVS once a minute (store.h):
 * RTC memory lost it when the USB line's reset pulled EN, the site's port may do that. the boot
 * log and GET say it */
static uint32_t           s_ran_s;     // how long the run before this one was, s, to a minute
static uint32_t           s_ran_kept;  // the uptime last saved, s
static const char        *s_reset;     // why it ended

static const char *reset_name(esp_reset_reason_t r)
{
    switch (r) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_EXT:      return "reset pin";
    case ESP_RST_SW:       return "restart";
    case ESP_RST_PANIC:    return "crash";
    case ESP_RST_INT_WDT:  return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT:      return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default:               return "other";
    }
}

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
static uint32_t now_us(void) { return (uint32_t)esp_timer_get_time(); }
/* (chipguyhere, 2026-11-14) what the ui task waits for, for the 10 s log: the lock (how long, and who held
 * it), and what the fetch task was doing meanwhile (FP_*, set as it goes). to find out whether the lags that
 * come every few seconds are the network's */
enum { FP_IDLE, FP_HOME, FP_GEOCODE, FP_MAP, FP_HTTP, FP_MERGE, FP_WATCH, FP_UPDATE, FP_ALIVE, FP_OTHER, FP_N };
static volatile uint8_t  s_fp = FP_OTHER;             // the fetch task's phase now
static TaskHandle_t      s_ui_task;
#if RADAR_OVERLAY
static const char *const FP_NAME[FP_N] = { "idle", "home", "geocode", "map", "http", "merge", "watch", "update", "alive", "other" };
static const char *volatile s_lock_by;                // the task holding the lock, NULL none
static volatile uint8_t  s_lock_fp;                   // the fetch task's phase when it was taken
static uint32_t          s_lw_max_us, s_lw_sum_us, s_lw_n;   // the ui task's waits for it
static const char       *s_lw_by = "";
static uint8_t           s_lw_fp;

static void lock(void)
{
    if (xTaskGetCurrentTaskHandle() != s_ui_task || !s_ui_task) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
    } else if (xSemaphoreTake(s_lock, 0) != pdTRUE) {  // held: how long, and by whom
        const char *by = s_lock_by;
        const uint8_t fp = s_lock_fp;
        const int64_t t0 = esp_timer_get_time();
        xSemaphoreTake(s_lock, portMAX_DELAY);
        const uint32_t w = (uint32_t)(esp_timer_get_time() - t0);
        s_lw_sum_us += w;
        s_lw_n++;
        if (w > s_lw_max_us) { s_lw_max_us = w; s_lw_by = by ? by : "?"; s_lw_fp = fp; }
    }
    s_lock_by = pcTaskGetName(NULL);
    s_lock_fp = s_fp;
}
static void unlock(void) { s_lock_by = NULL; xSemaphoreGive(s_lock); }
#else
/* the other boards: the lock as it was, and no pacing line in the 10 s log */
static void lock(void) { xSemaphoreTake(s_lock, portMAX_DELAY); }
static void unlock(void) { xSemaphoreGive(s_lock); }
#endif

/* home as the settings have it now (deskpic.h): the desk's picture is kept for it */
void main_home(float *lat, float *lon)
{
    lock();
    *lat = s_cfg.lat;
    *lon = s_cfg.lon;
    unlock();
}

/* --- asking the server --- */

/* the open networks: no key, a request a second at most. latitude, longitude, radius in NM.
 * airplanes.live and adsb.one used to be here: both now answer 403 to anyone not let in */
static const char *const FREE_URL[FREE_SERVERS] = {
    "https://api.adsb.lol/v2/point/%.2f/%.2f/%d",
    "https://opendata.adsb.fi/api/v3/lat/%.2f/lon/%.2f/dist/%d",
};
static const char *const FREE_NAME[FREE_SERVERS] = { "ADSB.LOL", "ADSB.FI" };

/* the server learns where to look, not where you live: home goes out rounded to 0.01 degree,
 * about a kilometre. the scope keeps the exact point, the answer reaches 1.6 times past its rim */
static float vague(float deg) { return roundf(deg * 100.0f) / 100.0f; }

// a bit more than the scope, so planes on their way in show on the rim first. the flat square
// reaches further, into its corners
/* the box the planes are asked for in: 1.6 of the range round the scope; the flat map's 2.4 for its darts at its edges. the
 * tube's MAP has no darts: to its corners, its left's (1.57 of its lens) or all of the glass's with the side away (2.08);
 * its lens 1.6, or to the glass's corners with the side away (2.12) */
static float ask_km(const fr_cfg_t *c)
{
    const int map = RADAR_TUBE && (c->look == LOOK_MAP || c->look == LOOK_CLASSIC), flat = !RADAR_ROUND && c->look != LOOK_RADAR && !map;
#if RADAR_TUBE
    if (map) return range_km(c) * tube_map_far();
    if (c->look == LOOK_RADAR) {
        return range_km(c) * tube_lens_far();
    }
#endif
    return range_km(c) * (flat ? 2.4f : 1.6f);
}

static void free_url(const fr_cfg_t *c, int server, char *url, int cap)
{
    int nm = (int)ceilf(ask_km(c) / 1.852f);
    if (nm > 250) nm = 250;                           // the most they answer
    snprintf(url, (size_t)cap, FREE_URL[server], (double)vague(c->lat), (double)vague(c->lon), nm);
}

static void fr24_url(const fr_cfg_t *c, char *url, int cap)
{
    float lat = vague(c->lat), lon = vague(c->lon);
    float r = ask_km(c), dlat = r / 110.574f, dlon = r / (111.320f * cosf(lat * 3.14159265f / 180.0f));
    snprintf(url, (size_t)cap, "https://fr24api.flightradar24.com/api/live/flight-positions/full?bounds=%.2f,%.2f,%.2f,%.2f",
             (double)(lat + dlat), (double)(lat - dlat), (double)(lon - dlon), (double)(lon + dlon));
}

static void to_reader(void *ctx, const char *data, int len) { sky_read((sky_reader_t *)ctx, data, len); }

/* --- the ground under the scope: OpenStreetMap's tiles, downloaded once into the flash
 * (tiles.c) and read into a picture of the scope's size (core/map.c) when home or the range
 * changes. the screen task draws it, this one makes it: while it is being made it is not ready,
 * and the scope shows the glass alone for that moment --- */

/* the map's pieces: the IRAM the code leaves free first. it takes 32 bit words only, map.c
 * reads and writes nothing smaller, and TLS and the WiFi cannot use it at all */
static void *iram_first(size_t bytes)
{
#if CONFIG_IDF_TARGET_ESP32
    return heap_caps_malloc(bytes, MALLOC_CAP_EXEC | MALLOC_CAP_32BIT);
#elif CONFIG_SPIRAM
    /* every board with PSRAM: the 5" and the Tab5 have no room for its 190 KB in the RAM, the C5's
     * strips and AES want the RAM, and the S3 2.8" boards gave it to malloc, so their RAM held it too.
     * no PSRAM found after all: NULL, and map.c takes malloc's */
    return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
#else
    (void)bytes;
    return NULL;                                       // the C3's RAM is one: malloc does it
#endif
}

#if !RADAR_TUBE                                        // the 7" has one map for all of its pages (tube.c tube_map)
static CORE_BIG map_t      s_map;
static CORE_BIG map_plan_t s_plan;
static int        s_map_read;          // tiles that went into s_map
static uint64_t   s_map_done;          // and which of the plan's, a bit each
static uint32_t   s_map_try;           // when it last asked for missing ones
static float      s_fail_kpx;          // a new picture that could not be made: its scale, and when, so it is
static uint32_t   s_fail_at;           // asked for again 15 s on and not in every round
static uint8_t    s_map_look = 0xFF;   // the look it was last asked for in
static uint8_t    s_map_again;         // the look changed in the round before: this round may ask again too
_Static_assert(MAP_TILES_MAX <= 64, "a bit a tile in s_map_done");

#if UI_DESK
/* the desk, SKY and WEATHER show no map, and the picture is the most of the heap the board has: the 3.5"'s disc
 * 46 KB, its square map 77 KB. held under them, a TLS handshake left the WiFi 1-3 KB and its buffers failed, or
 * the planes' request could not start (2026-12-09). so it is let go once none has been shown for MAP_OFF_MS (the
 * desk drawn by then), and made again from the kept tiles when an app with a map opens. by the screen task, not
 * the fetch task: that one may be in a request, which on the 3.5" then stood 8 s for the memory the map held */
#define MAP_OFF_MS 600u
static volatile uint32_t s_map_off;                    // since when no map is shown, 0: one is. the screen task's
static uint8_t           s_map_making;                 // the fetch task is at the picture: not let go. under s_lock
#if RADAR_BIG
static volatile uint8_t  s_desk_map;                   // the big face's desk is up: the map is its own (bigdesk_ground)
#endif
#endif

static void map_service(const fr_cfg_t *c)
{
    if (!c->map) return;
    float kpx = ui_ground_kpx(c);
    int w, h, disc;
    ui_ground_size(c, &w, &h, &disc);                       // the look sets its size: the whole screen or the disc
#if RADAR_BIG
    if (s_desk_map) {                                       // the big face's desk: home under all of the glass, zoom 12
        bigdesk_ground(c, &kpx, &w, &h);
        disc = 0;
    }
#endif
    int same = s_map.ready && s_map.lat == c->lat && s_map.lon == c->lon && s_map.kpx == kpx && s_map.w == w && s_map.h == h;
    /* a map not whole, or not made, tried while another look was up: asked again at once when the look changes,
     * not 15 s on. WEATHER keeps the radar's map ready, and on the 2.8" since 0.17's weather page its tables hold the
     * memory a tile is read in: a map asked for there (a new range, the board starting on WEATHER) came with none of
     * its tiles, and the radar stood without its ground for 15 s after the weather (bench, 2026-11-29). and the round
     * after too: the look change wakes this task at once, and the screen may not have given the weather's tables back
     * yet (seen: 0 of 2 tiles right after the change, with 47 KB free) */
    const int look_new = c->look != s_map_look, from_weather = look_new && s_map_look == LOOK_WEATHER;
    const int again = look_new || s_map_again;
    s_map_again = (uint8_t)look_new;
    s_map_look = c->look;
    if (same && (s_map_read == s_plan.ntiles || (!again && now_ms() - s_map_try < 15000u))) return;
    /* a new picture that could not be made last time (none of its tiles, or no memory for it): asked
     * for again 15 s on. each try costs TLS handshakes, and on the 3.5" every 5 s of them cut the
     * memory into pieces the tiles then could not use */
    if (!same && s_fail_at && s_fail_kpx == kpx && !again && now_ms() - s_fail_at < 15000u) return;
    /* the weather's tables go back to the heap on the screen's next frame (ui_weather.c weather_frame), and the look
     * change woke this task before it: a few frames on even the slowest boards first. on the desk boards the look
     * changes as an app opens, and the desk's picture (9 KB) is held till its last frame is drawn: the 3.5"'s square map
     * then found no room for its first round and came 8 s on, at the next (2026-12-09) */
    if (from_weather) vTaskDelay(pdMS_TO_TICKS(500));
#if UI_DESK
    else if (look_new) vTaskDelay(pdMS_TO_TICKS(600));
#endif
    if (!same) map_plan(&s_plan, c->lat, c->lon, kpx, w, h, disc);   // a retry asks for the same tiles again
    s_map_try = now_ms();
    int kept = tiles_fetch(s_plan.tiles, s_plan.ntiles, NULL);   // the missing ones, when the WiFi is up
    uint32_t low_fetch = (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
    if (same && kept <= s_map_read) return;                   // nothing new to show
    /* a new range or turn with none of its tiles here yet: the map shown stays, the scope scales it by
     * its own kpx, and the plan goes back to it, so s_map_done is still its. wiped first, the map went
     * from the screen and stayed away while the new tiles could not come */
    if (!same && !kept && s_map.ready && s_map.w == w && s_map.h == h && s_map.lat == c->lat && s_map.lon == c->lon) {
        map_plan(&s_plan, s_map.lat, s_map.lon, s_map.kpx, s_map.w, s_map.h, s_map.disc);
        s_fail_kpx = kpx;
        s_fail_at = now_ms() | 1u;
        return;
    }
    int64_t t0 = esp_timer_get_time();
    /* a retry for the same plan reads only the tiles still missing, into the texels as they are.
     * it used to wipe them and read every tile again: with the memory short just then, a map that
     * showed went and stayed away till a restart */
    if (!same) {
        if (!map_alloc(&s_map, w, h, disc)) {
            ESP_LOGE(TAG, "map: no memory for %d x %d texels", w, h);
            s_fail_kpx = kpx;
            s_fail_at = now_ms() | 1u;
            return;
        }
        map_begin(&s_map);
        s_map_done = 0;
    }
    s_fail_at = 0;
    int read = 0, oom = 0, bad = 0;
    for (int k = 0; k < s_plan.ntiles; k++) {
        tile_src_t src;
        if (!(s_map_done & 1ull << k) && tiles_open(&s_plan.tiles[k], &src)) {
            int r = map_tile(&s_map, &s_plan, k, tiles_read, &src);   // MAP_NOT_NOW: kept, read next round
            if (r == PNG_OK) s_map_done |= 1ull << k;
            oom |= r == PNG_NO_MEMORY;
            if (r == PNG_BAD) {                                // kept but not readable: it was asked for again
                tiles_drop(&s_plan.tiles[k]);                  // never, and the map kept its hole for good
                bad++;
            }
        }
        read += (int)((s_map_done >> k) & 1u);
    }
    map_end(&s_map, &s_plan);
    if (oom) ESP_LOGW(TAG, "map: no memory to read a tile in, heap %u, largest %u",
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    if (bad) ESP_LOGW(TAG, "map: %d kept tiles not readable, dropped, asked for again", bad);
    s_map_read = read;
    ESP_LOGI(TAG, "map: zoom %d, %d of %d tiles, made in %d ms, heap %u, at least %u after the tiles came, %u after reading them",
             s_plan.z, read, s_plan.ntiles, (int)((esp_timer_get_time() - t0) / 1000), (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT),
             (unsigned)low_fetch, (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
}
#endif

/* --- home's town and country, when the site sent none: OpenStreetMap's Nominatim, asked once a
 * home with the same rounded point the plane servers get --- */

typedef struct { char *b; int n, cap; } text_t;

/* Nominatim's question and answer, for geocode() and the home search: both run on the fetch task,
 * one at a time. the ESP32's RAM is short, one pair is kept. and the same bytes are map.c's working
 * rows while map_service reads a tile, on the same task, never at the same time: from the heap, beside
 * the PNG's 32 KB window, they cost the 2.8" a third of its maps (map_scratch, core/map.h) */
static CORE_BIG union {
    struct { char url[420], body[2048]; } osm;
    uint8_t  map[MAP_SCRATCH];
    uint32_t align;                                    // the map's rows hold 16 bit words
} s_fetch_buf;
#define s_osm_url s_fetch_buf.osm.url
#define s_osm     s_fetch_buf.osm.body

static void to_text(void *ctx, const char *data, int len)
{
    text_t *t = ctx;
    if (len > t->cap - 1 - t->n) len = t->cap - 1 - t->n;
    memcpy(t->b + t->n, data, (size_t)len);
    t->n += len;
    t->b[t->n] = 0;
}

// the most a place can be called, from a city down to a county: the first one there
static const char *const PLACE_KIND[] = { "city", "town", "village", "municipality", "hamlet", "county", "state" };

/* home's country as OpenStreetMap has it, its two letters, "" till Nominatim said. at a home in Rusia the
 * board asks for no planes and no map. OSM puts Crimea and the occupied towns in Ukraine: asked 2026-11-10,
 * Simferopol, Sevastopol, Kerch, Donetsk, Luhansk, Mariupol and Melitopol all "ua", Narva "ee", Ivangorod
 * and Belgorod "ru". Nominatim silent: the board goes on as ever, nobody else is held up by it */
static char s_home_cc[3];

static int home_refused(void)
{
    lock();
    int r = !strcmp(s_home_cc, "ru");
    unlock();
    return r;
}

/* Nominatim takes a request a second (operations.osmfoundation.org/policies/nominatim): each one waits for the second
 * since the one before it began. a home found by search was asked about in reverse at once after (geocode) */
static void osm_gap(void)
{
    static uint32_t at;
    const uint32_t gone = now_ms() - at;
    if (at && gone < 1100u) {
        vTaskDelay(pdMS_TO_TICKS(1100u - gone));
    }
    at = now_ms() | 1u;
}

/* asked once a home, after power on too, with the same rounded point the plane servers get. a home
 * Nominatim did not answer about is asked again five minutes on */
static void geocode(void)
{
    static float asked_lat = 999, asked_lon = 999;
    static uint32_t asked_at;
    fr_cfg_t c;
    char cc[sizeof s_home_cc];
    lock();
    c = s_cfg;
    memcpy(cc, s_home_cc, sizeof cc);
    unlock();
    const int same_home = c.lat == asked_lat && c.lon == asked_lon;
    if (!net_up() || (same_home && (cc[0] || now_ms() - asked_at < 300000u))) return;
    asked_lat = c.lat;
    asked_lon = c.lon;
    asked_at = now_ms();
    snprintf(s_osm_url, sizeof s_osm_url, "https://nominatim.openstreetmap.org/reverse?format=jsonv2&zoom=10&accept-language=en&lat=%.2f&lon=%.2f",
             (double)vague(c.lat), (double)vague(c.lon));
    const char *buf = s_osm;
    text_t t = { s_osm, 0, sizeof s_osm };
    s_osm[0] = 0;
    int status = 0;
    osm_gap();
    net_get(s_osm_url, NULL, to_text, &t, &status);
    char place[sizeof c.place] = "", country[sizeof c.country] = "", code[sizeof s_home_cc] = "";
    for (int i = 0; i < (int)(sizeof PLACE_KIND / sizeof PLACE_KIND[0]) && !place[0]; i++) json_str(buf, PLACE_KIND[i], place, sizeof place);
    json_str(buf, "country", country, sizeof country);
    json_str(buf, "country_code", code, sizeof code);
    ESP_LOGI(TAG, "where home is: HTTP %d, \"%s\", \"%s\", %s", status, place, country, code[0] ? code : "no code");
    if (status != 200 || (!place[0] && !country[0] && !code[0])) return;
    int named = 0;
    lock();
    if (s_cfg.lat == c.lat && s_cfg.lon == c.lon) {           // still the same home
        memcpy(s_home_cc, code, sizeof code);
        if (!s_cfg.place[0] && place[0]) { memcpy(s_cfg.place, place, sizeof place); named = 1; }
        if (!s_cfg.country[0] && country[0]) { memcpy(s_cfg.country, country, sizeof country); named = 1; }
        if (named) s_cfg_new = 1;
        c = s_cfg;
    }
    unlock();
    if (named) store_save_cfg(&c);                     // saved only when a name came that it had not
}

/* --- a home typed on the screen. "48.9 18.1" is taken as it is, no WiFi needed. a name or a
 * postcode is asked of Nominatim's search, and its first answer taken: a town's centre --- */

// "48.9 18.1" or "48.9, 18.1": a point, 1. a postcode or a name: 0
static int as_point(const char *s, float *lat, float *lon)
{
    char *end;
    double a = strtod(s, &end);
    if (end == s) return 0;
    while (*end == ' ' || *end == ',') end++;
    const char *at = end;
    double b = strtod(at, &end);
    if (end == at) return 0;
    while (*end == ' ') end++;
    if (*end || a < -90 || a > 90 || b < -180 || b > 180) return 0;
    *lat = (float)a;
    *lon = (float)b;
    return 1;
}

// the words for a URL: letters and digits as they are, the rest as %XX
static void url_words(const char *s, char *out, int cap)
{
    static const char HEX[] = "0123456789ABCDEF";
    int n = 0;
    for (; *s && n < cap - 4; s++) {
        unsigned char ch = (unsigned char)*s;
        if ((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || ch == '-' || ch == '.') {
            out[n++] = (char)ch;
        } else {
            out[n++] = '%';
            out[n++] = HEX[ch >> 4];
            out[n++] = HEX[ch & 15];
        }
    }
    out[n] = 0;
}

// the new home, as the site's SET makes it. no place: geocode() asks OSM for its name
static void home_set(float lat, float lon, const char *place, const char *country)
{
    fr_cfg_t c;
    lock();
    if (s_cfg.lat != lat || s_cfg.lon != lon) s_home_cc[0] = 0;   // another home: its country, geocode() asks
    const fr_cfg_t was = s_cfg;
    s_cfg.lat = lat;
    s_cfg.lon = lon;
    fr_cfg_moved(&was, &s_cfg);
    snprintf(s_cfg.place, sizeof s_cfg.place, "%s", place);
    snprintf(s_cfg.country, sizeof s_cfg.country, "%s", country);
    sky_home(&s_sky, lat, lon);
    c = s_cfg;
    s_cfg_new = 1;
    unlock();
    store_save_cfg(&c);
}

/* a line for the screen's toast, s_lock held. wider than the screen: the shorter one, the rest
 * is on SET */
static void say_locked(const char *text, const char *shorter, uint32_t ms)
{
    if (snprintf(s_said, sizeof s_said, "%s", text) >= (int)sizeof s_said || font_width(&FONT_MEDIUM, s_said) > GFX_W - 24) {
        snprintf(s_said, sizeof s_said, "%s", shorter);
    }
    s_said_ms = ms;
    s_said_new = 1;
}

static void home_say(const char *text)
{
    lock();
    say_locked(text, "HOME FOUND", 4000u);
    unlock();
}

// one search of Nominatim: its first answer into s_osm, the HTTP status back
static int search(const char *q)
{
    int n = snprintf(s_osm_url, sizeof s_osm_url,
                     "https://nominatim.openstreetmap.org/search?format=jsonv2&limit=1&addressdetails=1&accept-language=en&q=");
    url_words(q, s_osm_url + n, (int)sizeof s_osm_url - n);
    text_t t = { s_osm, 0, sizeof s_osm };
    s_osm[0] = 0;
    int status = 0;
    osm_gap();
    net_get(s_osm_url, NULL, to_text, &t, &status);
    return status;
}

/* a place typed on the screen, a home or SHIPS' point: where it is, and its names from Nominatim. a point typed
 * as "lat lon" has none. 0: not found, and the screen was told why */
static int find_place(const char *ask, const char *here, const char *what, float *lat, float *lon, char *place, int psz,
                      char *country, int csz)
{
    place[0] = country[0] = 0;
    if (as_point(ask, lat, lon)) {
        ESP_LOGI(TAG, "%s from the screen: a point", what);
        return 1;
    }
    if (!net_up()) { home_say("NO WIFI: TYPE LAT LON"); return 0; }
    const char *buf = s_osm;
    char slat[24] = "", slon[24] = "";
    int status = 0;
    /* a postcode is the same number in many countries: 10115 alone is Santo Domingo. one with a
     * digit in it is looked for in home's country first ("91101, Slovakia"), then anywhere. a town
     * is looked for as it is: "Bratislava, United Kingdom" finds a house of that name */
    if (strpbrk(ask, "0123456789") && here[0]) {
        char q[sizeof s_home_ask + sizeof s_cfg.country + 2];   // ask and here are pointers here: their arrays' sizes
        snprintf(q, sizeof q, "%s, %s", ask, here);
        status = search(q);
        json_str(buf, "lat", slat, sizeof slat);
    }
    if (!slat[0]) {
        status = search(ask);
        json_str(buf, "lat", slat, sizeof slat);
    }
    json_str(buf, "lon", slon, sizeof slon);
    ESP_LOGI(TAG, "%s from the screen: HTTP %d, %s", what, status, slat[0] ? "found" : "not found");
    if (status != 200) { home_say("NO ANSWER: TRY AGAIN"); return 0; }
    if (!slat[0] || !slon[0]) { home_say("NOT FOUND: TRY ANOTHER"); return 0; }
    for (int i = 0; i < (int)(sizeof PLACE_KIND / sizeof PLACE_KIND[0]) && !place[0]; i++) json_str(buf, PLACE_KIND[i], place, psz);
    if (!place[0]) json_str(buf, "name", place, psz);
    json_str(buf, "country", country, csz);
    *lat = strtof(slat, NULL);
    *lon = strtof(slon, NULL);
    return 1;
}

#if DESK_SQUARE
/* where SHIPS looks, from the site, the screen or SET's HOME key. its point is never logged, as home's is not */
static void sea_at_set(const sea_at_t *a)
{
    lock();
    s_sea_at = *a;
    s_sea_at_new = 1;
    unlock();
    store_save_sea_at(a);
    ESP_LOGI(TAG, "ships: %s", a->own ? "round a point of their own" : "round home, with the planes");
}

// SET's SHIPS AT, typed and found: the point SHIPS looks round from now on
static void ships_found(const char *ask, const char *here)
{
    char said[64];                                     // "SHIPS AT " and a whole place: too wide, say_locked's shorter one
    sea_at_t a;
    memset(&a, 0, sizeof a);
    if (!find_place(ask, here, "ships' point", &a.lat, &a.lon, a.place, sizeof a.place, a.country, sizeof a.country)) return;
    a.own = 1;
    sea_at_set(&a);
    if (a.place[0]) snprintf(said, sizeof said, "SHIPS AT %s", a.place);
    else snprintf(said, sizeof said, "SHIPS AT %.2f %.2f", (double)a.lat, (double)a.lon);
    lock();
    say_locked(said, "SHIPS POINT FOUND", 4000u);
    unlock();
}
#endif

// a home typed on the screen, or SET's SHIPS AT: the same keyboard and the same finding
static void home_find(void)
{
    char ask[sizeof s_home_ask], here[sizeof s_cfg.country];
    lock();
    memcpy(ask, s_home_ask, sizeof ask);
    s_home_ask[0] = 0;
    memcpy(here, s_cfg.country, sizeof here);
#if DESK_SQUARE
    const int ships = s_ask_ships;
#endif
    unlock();
    if (!ask[0]) return;
#if DESK_SQUARE
    if (ships) {
        ships_found(ask, here);
        return;
    }
#endif
    float lat, lon;
    char place[sizeof s_cfg.place], country[sizeof s_cfg.country], said[sizeof s_said + 8];
    if (!find_place(ask, here, "home", &lat, &lon, place, sizeof place, country, sizeof country)) return;
    home_set(lat, lon, place, country);
    if (place[0] || country[0]) snprintf(said, sizeof said, "HOME: %s", place[0] ? place : country);
    else snprintf(said, sizeof said, "HOME %.4f %.4f", (double)lat, (double)lon);
    home_say(said);
}

/* --- a newer version? the site publishes the one it flashes in version.json (the first "## " line
 * of CHANGES.md, .github/workflows/pages.yml). asked once the WiFi is up, then twice a day. the
 * screen says it with a small note and ABOUT (core/ui_about.c), GET with "newest" --- */

#define UPDATE_URL      SITE_URL "version.json"
#define UPDATE_EVERY_MS (12u * 3600u * 1000u)
#define UPDATE_RETRY_MS (30u * 60u * 1000u)   /* no answer, or not one: again in half an hour */

/* --- counted on the site's map of boards, only when the owner allowed it (SET, COUNT ME, or the site's
 * question): every 10 minutes "this build, this version", nothing else. where to is in the site's
 * version.json, "stats": it says none, nothing is sent. server/ in the repository is that server --- */
#define ALIVE_EVERY_MS (10u * 60u * 1000u)
static uint8_t           s_help;           // 0 never asked, 1 allowed, 2 not (store_load_help). under s_lock
static volatile int      s_help_new;       // the site changed it: the screen takes it
static char              s_stats_url[64];  // from version.json, "": none. under s_lock
/* the radar without its panel, the scope in the middle (its three dots, or the site): kept like help */
static uint8_t           s_bare;           // store_load_bare. under s_lock
static volatile int      s_bare_new;       // the site changed it: the screen takes it
/* the WEATHER look's page from the console (the site, a test rig): not kept, the look comes on its dial */
static uint8_t           s_wxpage;         // under s_lock
static volatile int      s_wxpage_new;     // asked for: the screen takes it
/* the screen's light, SET's BACKLIGHT or the site: a step of UI_BACKLIGHTS (core/ui.h), kept like help */
static uint8_t           s_backlight;      // store_load_backlight. under s_lock
static volatile int      s_backlight_new;  // the site changed it: the screen takes it
/* SET's NIGHT or the site: 0 off, else the step the light goes down to while the sun is down at home */
static uint8_t           s_night;          // store_load_night. under s_lock
static volatile int      s_night_new;      // the site changed it: the screen takes it
#if RADAR_BL_GPIO6
/* SET's DIMMING or SET bl_pwm: the Waveshare 7's backlight mod, PWM on GPIO 6 (config.h), off till set */
static uint8_t           s_bl_pwm;         // store_load_bl_pwm. under s_lock
static volatile int      s_bl_pwm_new;     // the console changed it: the screen takes it
#endif
/* the weather's warnings shown, SET's ALERT rows or the site: 1 << WXA_* (core/weather.h), kept like help */
static uint8_t           s_alerts;         // store_load_alerts. under s_lock
static volatile int      s_alerts_new;     // the site changed it: the screen takes it
/* the weather's units, SET's UNITS rows or the site: each 0 home's country's own (core/ui.h), kept like help */
static wx_units_t        s_units;          // store_load_units. under s_lock
static volatile int      s_units_new;      // the site changed them: the screen takes them
/* the map's names on the dark looks, SET's MAP NAMES or the site: NAMES_* (core/ui.h), kept like help */
static uint8_t           s_names;          // store_load_names. under s_lock
static volatile int      s_names_new;      // the site changed it: the screen takes it
/* the weather and the look taking turns, SET's WEATHER FOR and LOOK FOR or the site: minutes (core/ui.c ui_turn) */
static uint8_t           s_turn_wx, s_turn_look;   // store_load_turns. under s_lock
static volatile int      s_turns_new;      // the site changed them: the screen takes them
static volatile int      s_turns_again;    // a hand is at work on the site: they are counted from now on, as after a finger
/* SET's ON SCREEN or the site's led_screen: the LED's events light the screen too (core/ui.h screen_alarm) */
static uint8_t           s_screen_alarm = 1;   // store_load_screen_alarm. under s_lock
static volatile int      s_screen_alarm_new;   // the site changed it: the screen takes it

static const char *board_name(void);

static void alive_report(void)
{
    static uint32_t sent;                              // ms of the last report, 0: none yet
    char base[sizeof s_stats_url];
    lock();
    const int help = s_help;
    memcpy(base, s_stats_url, sizeof base);
    unlock();
    const uint32_t now = now_ms();
    if (help != 1 || !base[0] || !net_up() || (sent && now - sent < ALIVE_EVERY_MS)) return;
    sent = now ? now : 1;
    char url[sizeof base + 16], body[80];
    snprintf(url, sizeof url, "%s/api/alive", base);
    snprintf(body, sizeof body, "{\"build\":\"%s\",\"version\":\"%s\"}", board_name(), FLIGHT_VERSION);
    int status = 0;
    net_post_json(url, body, &status);
    ESP_LOGI(TAG, "counted on the map of boards: HTTP %d", status);
}

/* digits and dots, at least one: a version, or nothing to compare with */
static int version_like(const char *s)
{
    if (!s[0]) return 0;
    for (; *s; s++) {
        if (!((*s >= '0' && *s <= '9') || *s == '.')) return 0;
    }
    return 1;
}

/* --- the weather for the WEATHER look (core/ui_weather.c): Open-Meteo's forecast and air quality round
 * home, the point rounded to a tenth of a degree (about 10 km), every half an hour, a minute on after an
 * answer that did not read, at once for a new home. two of them: the screen reads one while the next
 * is filled. only asked once the planes' question went, one request at a time on this task --- */
#define WX_EVERY_MS (30u * 60u * 1000u)
#define WX_RETRY_MS (60u * 1000u)
#define WX_BUF      4096                               /* the forecast's answer is about 2.6 KB */
static weather_t s_wx[2];
static int       s_wx_cur = -1;                        // the one the screen reads, -1: none yet. under s_lock

static void wx_service(const fr_cfg_t *c)
{
    static uint32_t asked;
    static int heard;
    static float for_lat = 999, for_lon = 999;
    const float lat = roundf(c->lat * 10.0f) / 10.0f, lon = roundf(c->lon * 10.0f) / 10.0f;
    const uint32_t now = now_ms();
    if (lat == for_lat && lon == for_lon && asked && now - asked < (heard ? WX_EVERY_MS : WX_RETRY_MS)) return;
    asked = now ? now : 1;
    heard = 0;
    char *buf = malloc(WX_BUF);
    if (!buf) {
        ESP_LOGW(TAG, "weather: no memory for the answer");
        return;
    }
    lock();
    weather_t *w = &s_wx[s_wx_cur == 0 ? 1 : 0];       // the one the screen does not read
    unlock();
    static char url[512];
    text_t t = { buf, 0, WX_BUF };
    int status = 0;
    buf[0] = 0;
    wx_url_forecast(url, sizeof url, lat, lon);
    const uint32_t t0 = now_ms();
    net_get(url, NULL, to_text, &t, &status);
    if (status == 200 && t.n < WX_BUF - 1 && wx_parse_forecast(buf, w)) {
        const int fc_bytes = t.n;
        t.n = 0;
        buf[0] = 0;
        status = 0;
        wx_url_air(url, sizeof url, lat, lon);
        net_get(url, NULL, to_text, &t, &status);
        const int air = status == 200 && t.n < WX_BUF - 1 && wx_parse_air(buf, w);
        // the day before, for the graphs. when it does not come, the last answer's, moved on by the hours since
        t.n = 0;
        buf[0] = 0;
        status = 0;
        wx_url_past(url, sizeof url, lat, lon);
        net_get(url, NULL, to_text, &t, &status);
        const int past = status == 200 && t.n < WX_BUF - 1 && wx_parse_past(buf, w);
        if (!past && s_wx_cur >= 0 && s_wx[s_wx_cur].at) {   // s_wx_cur changes on this task alone
            wx_past_from(w, &s_wx[s_wx_cur]);
        }
        lock();
        s_wx_cur = w == &s_wx[0] ? 0 : 1;
        unlock();
        heard = 1;
        for_lat = lat;
        for_lon = lon;
        ESP_LOGI(TAG, "weather: %d bytes, %d.%d C, %u hPa, wind %d km/h, air %s, past %s, in %u ms, heap %u", fc_bytes,
                 w->now_t10 / 10, (w->now_t10 < 0 ? -w->now_t10 : w->now_t10) % 10, (unsigned)(w->now_hpa10 / 10), w->wind_kmh,
                 air ? "read" : "not read", past ? "read" : "not read", (unsigned)(now_ms() - t0),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
    } else {
        ESP_LOGW(TAG, "weather: HTTP %d, %d bytes, not read", status, t.n);
    }
    free(buf);
}

#if DESK_SQUARE
#if RADAR_TUBE
/* SHIPS at a point of its own on the tube: the forecast there, for its WEATHER page and nothing else. asked while they are on
 * the screen, as home's: every half an hour, and at once for another point */
static EXT_RAM_BSS_ATTR weather_t s_sea_wx[2];
static int   s_sea_wx_cur = -1;                        // the one the screen reads, -1: none of this point. under s_lock
static void sea_wx_service(float at_lat, float at_lon)
{
    static uint32_t asked;
    static int heard;
    static float for_lat = 999, for_lon = 999;
    const float lat = roundf(at_lat * 10.0f) / 10.0f, lon = roundf(at_lon * 10.0f) / 10.0f;
    const uint32_t now = now_ms();
    const int other = lat != for_lat || lon != for_lon;
    if (!other && asked && now - asked < (heard ? WX_EVERY_MS : WX_RETRY_MS)) {
        return;
    }
    if (other) {                                       // the last point's is not shown here
        lock();
        s_sea_wx_cur = -1;
        unlock();
    }
    for_lat = lat;
    for_lon = lon;
    asked = now ? now : 1;
    heard = 0;
    char *buf = malloc(WX_BUF);
    if (!buf) {
        return;
    }
    static char url[512];
    text_t t = { buf, 0, WX_BUF };
    int status = 0;
    buf[0] = 0;
    wx_url_forecast(url, sizeof url, lat, lon);
    net_get(url, NULL, to_text, &t, &status);
    weather_t *w = &s_sea_wx[s_sea_wx_cur == 0 ? 1 : 0];
    if (status == 200 && t.n < WX_BUF - 1 && wx_parse_forecast(buf, w)) {
        lock();
        s_sea_wx_cur = w == &s_sea_wx[0] ? 0 : 1;
        unlock();
        heard = 1;
    }
    ESP_LOGI(TAG, "weather where SHIPS looks: HTTP %d, %d bytes, %s", status, t.n, heard ? "read" : "not read");
    free(buf);
}
#endif

/* --- the desk's SHIPS (core/ui_sea.c): Open Waters AIS round home, every SEA_EVERY_MS while they are on the
 * screen and only then, as the map's tiles (the desk says ON DEMAND). their two tables, 4.5 KB, are made at the
 * first question and let go SEA_KEEP_MS after the ships left the screen, by the screen task, never while one is
 * being filled: kept while the board ran, they cost the 3.5" 6 KB of its 44 free in every other app. the screen
 * reads one while the next is filled, as the weather's. home rounded as the planes' (vague), the box round it as
 * far as the planes' darts reach --- */
#define SEA_SOON_MS 5000u                              /* the soonest again: a new range or home asks at once, not faster */
#define SEA_KEEP_MS 60000u                             /* the tables after the ships left the screen: the desk's tile says
                                                          how many till their source goes ON DEMAND, a minute on */
/* SHIPS looking round home (sea_at_t own 0): RADAR and MAP ask for the ships too, to stand faint under the planes. a
 * home far from the sea has none in its box: there they are asked this seldom, and their tables let go between */
#define SEA_QUIET_MS (10u * 60u * 1000u)
/* under the planes the ships are a second TLS question beside the map. the 2.8"'s MAP has 36 KB left with its square
 * map, and a question there read 36 KB in 30 s, the heap down to 3.5 KB and the planes waiting behind it (2026-12-09):
 * asked under the planes only with this much free. on SHIPS itself always, as before */
#define SEA_UNDER_HEAP (40u * 1024u)
static sea_t            *s_sea;                        // two of them, NULL: none now. under s_lock: the fetch task
                                                       // makes them, the screen task lets them go
static int               s_sea_cur = -1;               // the one the screen reads, -1: none yet. under s_lock
static uint8_t           s_sea_filling;                // the fetch task reads into the other: not let go. under s_lock
static volatile uint8_t  s_sea_on;                     // the screen task's: the ships wanted, on SHIPS or under the planes
static volatile uint8_t  s_sea_shown;                  // the screen task's: SHIPS itself on the screen
static volatile uint8_t  s_sea_none;                   // the fetch task's: the last answer round home had no ships
static uint32_t          s_sea_seen;                   // the screen task's: when they were wanted last

/* how far round the middle they are asked for: on the scope as the planes. on the flat map what it shows and a little
 * more: the planes' reach there is for their darts at its edges, which the ships have none of, and at the 2.8"'s it was
 * 74 KB of ships, more than half of them off the screen */
static void sea_reach(const fr_cfg_t *c, float *km_e, float *km_n)
{
    *km_e = *km_n = ask_km(c);
    if (c->look == LOOK_RADAR) return;
    int w, h, disc;
    ui_ground_size(c, &w, &h, &disc);
    const float kpx = ui_ground_kpx(c);
    if (disc || kpx <= 0.0f) return;
    *km_e = fminf(*km_e, (float)w * 0.55f / kpx + 1.5f);   // half of it, a tenth more, and home's rounding
    *km_n = fminf(*km_n, (float)h * 0.55f / kpx + 1.5f);
}

static void to_sea(void *ctx, const char *data, int len) { sea_read((sea_reader_t *)ctx, data, len); }

static volatile int s_sea_tell;                        // a GET: the ships to the page again, at the fetch task's next pass
static volatile uint32_t s_ship_told;                  // the picked ship the page knows of (OWLOS SEASEL), 0 none
static volatile int      s_air_tell;                   // WIFI SCAN: all it has heard to the page (air_step)
static air_at_t          s_air_ask;                    // under s_lock: where the page's twin has its picture
static volatile int      s_air_asked;
static int page_there(void);

/* the ships to the site's twin as the board has them, after each answer while a page is there (OWLOS SEA): each in
 * Open Waters' words (sea_feature_json), read back there with sea_read. BEGIN says whether they are made up, and the
 * point they were asked round (SHIPS' own point is in the CFG line: ships_lat) */
static void sea_out(void)
{
    enum { TELL = 24 };                                // the nearest so many: a line each, half a kilobyte, at 115200 baud
    static vessel_t v;                                 // only the fetch task: off its stack
    static char line[640];
    if (!page_there()) return;
    lock();
    const int have = s_sea && s_sea_cur >= 0;
    const int n = have ? s_sea[s_sea_cur].n : 0, demo = have ? s_sea[s_sea_cur].demo : 0;
    const float lat = have ? s_sea[s_sea_cur].home_lat : 0, lon = have ? s_sea[s_sea_cur].home_lon : 0;
    unlock();
    if (!have) return;
    const uint32_t now = now_ms(), utc = net_utc();
    printf("OWLOS SEA BEGIN %d %.4f %.4f\n", demo, (double)lat, (double)lon);
    for (int i = 0; i < n; i++) {
        lock();
        const int here = s_sea && s_sea_cur >= 0 && i < s_sea[s_sea_cur].n;
        if (here) v = s_sea[s_sea_cur].v[i];
        int nearer = 0;
        for (int k = 0; here && n > TELL && k < s_sea[s_sea_cur].n; k++) nearer += s_sea[s_sea_cur].v[k].dist < v.dist;
        unlock();
        if (!here) break;
        if (nearer >= TELL && v.mmsi != s_ship_told) continue;   // and the picked one, however far
        if (sea_feature_json(line, sizeof line, &v, now, utc) > 0) printf("OWLOS SHIP %s\n", line);
    }
    printf("OWLOS SEA END %d\n", n);
}

static void sea_service(const fr_cfg_t *c, int demo)
{
    static uint32_t asked;
    static float for_lat = 999, for_lon = 999, for_e, for_n;
    static uint8_t was_on, was_shown;
    if (s_sea_tell) {                                  // a page came: what is there, not in up to 30 s
        s_sea_tell = 0;
        if (s_sea_on) sea_out();
    }
    if (!s_sea_on) {                                   // only while they are on the screen
        was_on = 0;
        return;
    }
    const uint32_t now = now_ms();
    lock();
    const sea_at_t at = s_sea_at;
    unlock();
    const int shown = s_sea_shown, away = shown && at.own;   // SHIPS at its own point: the box round that
    const float lat = vague(away ? at.lat : c->lat), lon = vague(away ? at.lon : c->lon);
    float km_e, km_n;
    sea_reach(c, &km_e, &km_n);
    float lens = 0;
    int less = 0;
#if RADAR_TUBE
    static int heavy;                                  // the last answer's bytes
    if (c->look == LOOK_RADAR) {                       // the lens and a rim round it: a port's answer is long as it is
        lens = tube_lens_km(c, lat);
        km_e = km_n = lens * 1.15f + 1.5f;
        less = km_e < for_e * 0.6f;                    // a closer range: its table is thinned to it (sea.c keep)
    } else if (c->look == LOOK_MAP || c->look == LOOK_CLASSIC) {   // MAP: its left, as the glass is turned
        lens = tube_lens_km(c, lat);
        tube_map_km(c, lat, &km_e, &km_n);
        less = km_e < for_e * 0.6f;
    }
#endif
    // at once when they come on the screen, or home moved, or the scope reaches past what was asked
    const int news = !was_on || (shown && !was_shown) || lat != for_lat || lon != for_lon || km_e > for_e || km_n > for_n || less;
#if RADAR_TUBE
    const uint32_t each = heavy > 200 * 1024 ? 3 * SEA_EVERY_MS : SEA_EVERY_MS;    // SEA_GHOST_MS is four of them
#else
    const uint32_t each = SEA_EVERY_MS;
#endif
    const uint32_t every = demo ? SEA_DEMO_MS : !shown && s_sea_none ? SEA_QUIET_MS : each;
    if (asked && now - asked < (news ? SEA_SOON_MS : every)) return;
    static uint8_t tight;
    const unsigned room = (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT);
    const unsigned piece = (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);   // a TLS record wants 16.7 KB in one
    if (!shown && !demo && room < SEA_UNDER_HEAP) {   // tried again: news SEA_SOON_MS on, the round after SEA_EVERY_MS
        if (!tight) ESP_LOGI(TAG, "ships: no room to ask under the planes, heap %u", room);
        tight = 1;
        asked = now ? now : 1;
        return;
    }
    tight = 0;
    was_on = 1;
    was_shown = (uint8_t)shown;
    asked = now ? now : 1;
    for_lat = lat;                                     // asked for, answered or not: a server that fails is not asked
    for_lon = lon;                                     // again every SEA_SOON_MS
    for_e = km_e;
    for_n = km_n;
    sea_reader_t *rd = malloc(sizeof *rd);            // only while it reads: 1 KB
    lock();
    if (rd && !s_sea) s_sea = calloc(2, sizeof(sea_t));
    sea_t *s = rd && s_sea ? &s_sea[s_sea_cur == 0 ? 1 : 0] : NULL;   // the one the screen does not read
    s_sea_filling = s != NULL;
    unlock();
    if (!s) {
        ESP_LOGW(TAG, "ships: no memory to read them, heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
        free(rd);
        return;
    }
    const uint32_t t0 = now_ms();
    int status = 0, len = 0, n = -1;
    s->lens_km = lens;
    if (demo) {                                        // no WiFi: made up round home, as the planes are
        char *buf = malloc(SEA_DEMO_BYTES);
        if (buf) {
            len = sea_demo_json(buf, SEA_DEMO_BYTES, lat, lon, range_km(c), now);
            sea_read_begin(rd, s, lat, lon, now, 0);
            sea_read(rd, buf, len);
            free(buf);
            status = 200;
        }
    } else {
        static char url[160];
        sea_url(url, sizeof url, lat, lon, km_e, km_n);
        sea_read_begin(rd, s, lat, lon, now, net_utc());
        len = net_get(url, NULL, to_sea, rd, &status);
    }
#if RADAR_TUBE
    heavy = len;
#endif
    lock();
    if (status == 200 && len > 0 && (n = sea_read_end(rd)) >= 0) {
        s->demo = (uint8_t)demo;
        // each ship slides to its new place from where it was drawn. the made-up ones are where they are said to be
        sea_glide(s, !demo && s_sea_cur >= 0 ? &s_sea[s_sea_cur] : NULL, now_ms());
        s_sea_cur = s == &s_sea[0] ? 0 : 1;
        s_sea_none = (uint8_t)(!away && n == 0);       // round home and none: asked seldom under the planes
    } else {                                           // the last ships stay, said to be old; none yet: why
        sea_t *f = s_sea_cur >= 0 ? &s_sea[s_sea_cur] : s;
        if (s_sea_cur < 0) {
            f->n = 0;
            s_sea_cur = s == &s_sea[0] ? 0 : 1;
        }
        f->status = status == 200 ? SEA_PARSE : SEA_HTTP;
        f->http = (int16_t)status;
    }
    const int total = s->total, cut = s->truncated;    // the tables may go the moment this lets them
    s_sea_filling = 0;
    unlock();
    ESP_LOGI(TAG, "ships: HTTP %d, %d bytes in %u ms, %d in it, %d kept%s%s%s, heap %u, %u before, %u in one piece", status, len,
             (unsigned)(now_ms() - t0), total, n, cut ? ", cut short" : "", demo ? ", made up" : "",
             shown ? "" : ", under the planes", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), room, piece);
    free(rd);
    if (n >= 0) sea_out();                             // and to the site's twin
}
#endif

static void update_check(void)
{
    static uint32_t asked;                             // ms of the last question, 0: never
    static int heard;
    uint32_t now = now_ms();
    if (!net_up() || (asked && now - asked < (heard ? UPDATE_EVERY_MS : UPDATE_RETRY_MS))) return;
    asked = now ? now : 1;
    char buf[160], v[sizeof s_newest] = "";
    text_t t = { buf, 0, sizeof buf };
    buf[0] = 0;
    int status = 0;
    net_get(UPDATE_URL, NULL, to_text, &t, &status);
    heard = status == 200 && json_str(buf, "version", v, sizeof v) && version_like(v);
#if FLIGHT_BETA
    /* a beta follows the betas: the site's beta while it has one above its stable, then the stable,
     * which is what a beta found good becomes. a stable build never hears of a beta */
    char b[sizeof s_newest] = "";
    if (heard && json_str(buf, "beta", b, sizeof b) && version_like(b) && ui_version_cmp(b, v) > 0) {
        snprintf(v, sizeof v, "%s", b);
    }
#endif
    ESP_LOGI(TAG, "the site's version: HTTP %d, %s, this one %s%s", status, heard ? v : "none", FLIGHT_VERSION,
             FLIGHT_BETA ? " beta" : "");
    if (!heard) return;
    // where boards are counted: an https address and nothing odd in it, or none. an answer that filled the
    // buffer may be cut in the middle of it: then none
    char stats[sizeof s_stats_url] = "";
    if (t.n < (int)sizeof buf - 1) json_str(buf, "stats", stats, sizeof stats);
    int fine = !strncmp(stats, "https://", 8) && strlen(stats) < sizeof stats - 1;
    for (const char *p = stats; fine && *p; p++) fine = *p > ' ' && *p != '"' && *p != '\\' && *p != '?' && *p != '#';
    for (size_t n = strlen(stats); fine && n > 8 && stats[n - 1] == '/'; n--) stats[n - 1] = 0;   // "/api/alive" goes after it
    lock();
    snprintf(s_newest, sizeof s_newest, "%s", v);
    snprintf(s_stats_url, sizeof s_stats_url, "%s", fine ? stats : "");
    unlock();
    if (ui_version_cmp(v, FLIGHT_VERSION) > 0) ESP_LOGI(TAG, "the site has a newer version: %s", v);
}

/* --- the watch list (core/watch.h): the sky round home says which are in range, these lookups
 * the rest, one plane at a time. both free networks answer one plane by callsign, registration
 * (with its dash: OE-IJW) or address; a list of them they do not take, only the first --- */

#define WATCH_EVERY_MS 15000u          /* a lookup every 15 s: 8 planes, each looked at every two minutes */

static const char *const WATCH_BASE[FREE_SERVERS] = { "https://api.adsb.lol/v2/", "https://opendata.adsb.fi/api/v2/" };
static const char *const WATCH_PATH[FREE_SERVERS][3] = {          // by callsign, registration, address
    { "callsign/", "reg/", "hex/" },
    { "callsign/", "registration/", "hex/" },
};
static const char *const WATCH_KIND[4] = { "?", "callsign", "registration", "address" };

// what the watch list said, for the LED. s_lock held
static void light_news(int news, uint32_t now)
{
    if (news == WATCH_NEWS_RANGE) light_event(&s_light, LIGHT_RANGE, now);
    else if (news == WATCH_NEWS_UP) light_event(&s_light, LIGHT_UP, now);
    else if (news == WATCH_NEWS_DOWN) light_event(&s_light, LIGHT_DOWN, now);
}

/* the answer is read with the planes' own reader: the plane of the list is among the ones it kept.
 * asked of the other free network than the planes': with both on one, adsb.lol said 429 */
static void watch_lookup(sky_reader_t *rd, int planes_server)
{
    const int server = (planes_server + 1) % FREE_SERVERS;
    uint32_t now = now_ms();
    if (s_watch_asked && now - s_watch_asked < WATCH_EVERY_MS) return;
    char id[WATCH_ID];
    int kind = WATCH_CALLSIGN;
    lock();
    int i = watch_next(&s_watch);
    if (i >= 0) {
        memcpy(id, s_watch.w[i].id, sizeof id);
        kind = watch_kind(&s_watch.w[i]);
        sky_read_begin(rd, &s_sky, 0, now);
    }
    unlock();
    if (i < 0) return;                                 // none, or all round home
    s_watch_asked = now;
    static char url[96];
    snprintf(url, sizeof url, "%s%s%s", WATCH_BASE[server], WATCH_PATH[server][kind - WATCH_CALLSIGN], id);
    int status = 0;
    net_get(url, NULL, to_reader, rd, &status);
    if (status != 200) {
        ESP_LOGW(TAG, "watch %s: %s by %s, HTTP %d", id, FREE_NAME[server], WATCH_KIND[kind], status);
        return;                                        // the same one again next time
    }
    char said[40] = "";
    const char *how = "not heard";
    lock();
    watch_t *w = &s_watch.w[i];
    if (!strcmp(w->id, id)) {                          // the list was not changed meanwhile
        const plane_t *p = NULL;
        for (int k = 0; k < rd->n && !p; k++) if (watch_is(w, &rd->got[k])) p = &rd->got[k];
        if (p) how = p->ground ? "on the ground" : "in the air";
        light_news(watch_answer(w, kind, p, now, said, sizeof said), now);
        if (said[0]) say_locked(said, "A WATCHED PLANE", 10000u);
    }
    unlock();
    ESP_LOGI(TAG, "watch %s: %s by %s, %s%s%s", id, FREE_NAME[server], WATCH_KIND[kind], how, said[0] ? ": " : "", said);
}

/* --- the page's radar (web/): while it asks, each answer goes out over the console too, a line a
 * plane in the free networks' own words, so its sky_read takes them as they are. a line each: a
 * list in one piece is more than the 3.5" has to spare, and the log may fall between lines. the
 * page says OWLOS SKY ON every half minute: a page that went away stops it by itself --- */
#define SKY_OUT_MS 60000u
static volatile uint32_t s_sky_until;                  // now_ms till which it goes out
static volatile uint32_t s_pick;                       // OWLOS PICK from the page: the plane picked there
#if RADAR_HAS_TOUCH
static volatile uint32_t s_tap_said;                   // OWLOS TAP: 1 << 31 | x << 16 | y, a finger as if there. 0: none
static volatile uint32_t s_tap_to;                     // OWLOS DRAG: where it goes, as s_tap_said, set before it. 0: a tap
#endif
#if DISP_EPD
static volatile int      s_key_said;                   // OWLOS KEY: a key as if pressed, the next pass takes it
static volatile int      s_key_site;                   // that key taken: the page waits for the picture that answers it
static uint8_t           s_key_wait[4];                // keys pressed, their third of the strip printed black first
static int               s_key_n, s_key_shown;         // how many; the picture with them black is out
#endif
static volatile int      s_pick_new;
static uint32_t          s_sel_told;                   // the picked plane the page knows of
static volatile int      s_sel_again;                  // SKY ON: a page come again (a reload) knows none, told it as the middle
#if DESK_SQUARE
static volatile uint32_t s_ship_ask;                   // OWLOS SEASEL from the page: the ship picked there, by its radio's number
static volatile int      s_ship_new;
static volatile int      s_ship_tell;                  // a GET, or one asked for: said again
#endif
static volatile int      s_mid_told = -1;              // the middle the page knows of (OWLOS MID): 1 round a plane followed,
static float             s_mid_told_lat, s_mid_told_lon;   // 0 home, -1 tell it again
static volatile int      s_wxpage_told = -1;           // the WEATHER look's page the page knows of, -1: tell it again (a GET)
#if RADAR_TUBE
/* the 7"'s windows' own (tube.h): as the screen has them, as the site wants them, as the page knows them */
static tube_own_t        s_own;                        // under s_lock, from the first pass of the screen on
static tube_own_t        s_own_ask;                    // under s_lock
static volatile int      s_own_new;
static volatile int      s_side_new;                   // the side's page is in it: the page waits for an answer
static tube_own_t        s_own_told;                   // the screen task's
static volatile int      s_side_tell;                  // a GET: OWLOS SIDE again
#endif
#if UI_DESK
static volatile int      s_app_told = UI_APPS + 1;     // the app the page knows of (OWLOS APP), UI_APPS + 1: tell it again
static volatile int      s_app_ask;                    // the page's twin opened one: 2 + ui_app_of's, 0 none
static volatile int      s_net_tell;                   // a GET: the desk's lines again at once
#if DISP_EPD
static volatile int      s_focus_told = -1;            // the desk's card the dial is on, as the page knows it (OWLOS FOCUS)
#endif
#define NET_EVERY_MS 5000u                             // the desk's lines told this often when nothing changed

/* the desk's lines to the site's twin (OWLOS NET): the WiFi, the bytes, and each server's last question and answer as
 * how long ago, so the twin places them on its own clock. at once when one changes, else every NET_EVERY_MS
 *   OWLOS NET <wifi> <configured> <demo> <rssi> <bytes in> <bytes out>, then for each server (NSRC_*):
 *   <http> <ms> <asked, ms ago> <answered, ms ago>, -1 never */
static void say_net(uint32_t now)
{
    static nsrc_t told[NSRCS];
    static uint32_t at;
    const net_t *n = &s_ui.net;
    if (!s_net_tell && at && now - at < NET_EVERY_MS && !memcmp(told, n->src, sizeof told)) return;
    s_net_tell = 0;
    memcpy(told, n->src, sizeof told);
    at = now ? now : 1u;
    char line[48 + NSRCS * 44];
    int k = snprintf(line, sizeof line, "OWLOS NET %d %d %d %d %u %u", n->wifi, n->configured, n->demo, n->rssi,
                     (unsigned)n->bytes_in, (unsigned)n->bytes_out);
    for (int i = 0; i < NSRCS && k < (int)sizeof line; i++) {
        const nsrc_t *q = &n->src[i];
        k += snprintf(line + k, sizeof line - (size_t)k, " %d %u %ld %ld", q->http, (unsigned)q->ms,
                      q->asked ? (long)(now - q->asked) : -1L, q->at ? (long)(now - q->at) : -1L);
    }
    printf("%s\n", line);
}
#endif

/* 0: no page. a passed time is let go here (only if no SKY ON renewed it meanwhile): left as it was,
 * 24.8 days later the 32-bit milliseconds would wrap round to it and read it as ahead again, and
 * every answer would go out over the console for good */
static int page_there(void)
{
    uint32_t until = s_sky_until;
    if (until && (int32_t)(until - now_ms()) > 0) return 1;
    if (until) __atomic_compare_exchange_n(&s_sky_until, &until, 0u, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
    return 0;
}

static const char *json_esc(const char *s, char *out, int cap);   // with the settings, below

static void sky_out(void)
{
    static const char *const CATEGORY[KINDS] = {
        [KIND_JET] = "A3", [KIND_LIGHT] = "A1", [KIND_BIZJET] = "A2", [KIND_HEAVY] = "A5", [KIND_FAST] = "A6",
        [KIND_HELI] = "A7", [KIND_GLIDER] = "B1", [KIND_BALLOON] = "B2", [KIND_DRONE] = "B6", [KIND_GROUND] = "C1",
    };
    static plane_t p;                                  // only this task: off its stack
    char server[sizeof s_server];
    if (!page_there()) return;
    lock();
    int n = s_sky.n, total = n ? s_sky.total : 0;       // none left: the last answer's count is not theirs
    snprintf(server, sizeof server, "%s", s_server);
    unlock();
    printf("OWLOS SKY BEGIN %s\n", server);
    for (int i = 0; i < n; i++) {
        lock();
        int here = i < s_sky.n;
        if (here) p = s_sky.p[i];
        unlock();
        if (!here) break;
        char alt[16];
        if (p.ground) snprintf(alt, sizeof alt, "\"ground\"");
        else snprintf(alt, sizeof alt, "%d", (int)p.alt);
        /* as JSON wants them, as the settings line has them: a quote or a backslash a server sent in a callsign, a
         * registration or a type ended the string early, and the site dropped the plane (a review of 2026-12-16) */
        static char flight[24], reg[24], type[24];   // only this task, as p
        json_esc(p.flight, flight, sizeof flight);
        json_esc(p.reg, reg, sizeof reg);
        json_esc(p.type, type, sizeof type);
        printf("OWLOS PLANE {\"hex\":\"%06x\",\"flight\":\"%s\",\"r\":\"%s\",\"t\":\"%s\",\"category\":\"%s\",\"lat\":%.5f,\"lon\":%.5f,"
               "\"alt_baro\":%s,\"gs\":%.1f,\"track\":%.1f,\"baro_rate\":%d,\"squawk\":\"%04d\",\"seen_pos\":%.1f,"
               "\"nav_altitude_mcp\":%d,\"nav_heading\":%d,\"ias\":%d,\"mach\":%.3f,\"wd\":%d,\"ws\":%d}\n",
               (unsigned)p.icao, flight, reg, type, CATEGORY[p.kind < KINDS ? p.kind : KIND_JET], (double)p.lat, (double)p.lon,
               alt, (double)p.gs, (double)p.track, (int)p.vrate, (int)p.squawk, (double)(now_ms() - p.seen) / 1000.0,
               p.sel_fl * 100, (int)p.sel_hdg, (int)p.ias, (double)p.mach / 1000.0, (int)p.wind_dir, (int)p.wind_kt);
    }
    printf("OWLOS SKY END %d\n", total);
}

#if RADAR_OVERLAY
/* --- a sky to test with (chipguyhere, Waveshare 7/7B builds): the same planes on every run, so builds
 * can be compared. OWLOS SKYSAVE keeps the sky as it is now (NVS); OWLOS SKYPLAY 1 shows that one, still,
 * from now on and after restarts, instead of asking the network; OWLOS SKYPLAY 0 goes back to it; OWLOS SKYFORGET
 * lets the kept one go (skyplay_forget) */
#include "nvs.h"
static CORE_BIG sky_t s_sky_saved;
static volatile int   s_skyplay, s_skysave;

static void skyplay_load(void)
{
    nvs_handle_t h;
    if (nvs_open("skyplay", NVS_READONLY, &h) != ESP_OK) return;
    uint8_t on = 0;
    size_t sz = sizeof s_sky_saved;
    if (nvs_get_u8(h, "on", &on) == ESP_OK && on && nvs_get_blob(h, "sky", &s_sky_saved, &sz) == ESP_OK &&
        (sz == sizeof s_sky_saved || sz == offsetof(sky_t, keep))) {
        s_sky_saved.keep = 0;                          // one kept before 0.18.3 ends before it: the rest reads as it was
        s_skyplay = 1;
        ESP_LOGW(TAG, "test sky: %d planes, the same each run (OWLOS SKYPLAY 0 to go back to the network)", s_sky_saved.n);
    }
    nvs_close(h);
}

static void skyplay_store(int save, int on)
{
    nvs_handle_t h;
    if (nvs_open("skyplay", NVS_READWRITE, &h) != ESP_OK) return;
    if (save) {
        lock();
        s_sky_saved = s_sky;
        unlock();
        esp_err_t e = nvs_set_blob(h, "sky", &s_sky_saved, sizeof s_sky_saved);
        ESP_LOGW(TAG, "test sky kept: %d planes, %s", s_sky_saved.n, esp_err_to_name(e));
    }
    if (on >= 0) {
        nvs_set_u8(h, "on", (uint8_t)on);
        s_skyplay = on;
        ESP_LOGW(TAG, "test sky %s", on ? "shown from now on, after restarts too" : "off: the network again");
    }
    nvs_commit(h);
    nvs_close(h);
}

/* the kept sky let go, and the network's sky again. its 8 KB are a third of the NVS's room: kept, they leave no room
 * for a new one (SKYSAVE's ESP_ERR_NVS_NOT_ENOUGH_SPACE), and that failed write kept the other settings out of the
 * flash till a restart (the 7", 2026-12-24). by the console's task: the NVS has its own lock */
static void skyplay_forget(void)
{
    nvs_handle_t h;
    if (nvs_open("skyplay", NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGW(TAG, "test sky: the NVS did not open");
        return;
    }
    size_t sz = 0;
    const int had = nvs_get_blob(h, "sky", NULL, &sz) == ESP_OK;
    esp_err_t e = nvs_erase_all(h);
    e = e == ESP_OK ? nvs_commit(h) : e;
    nvs_close(h);
    s_skyplay = 0;
    nvs_stats_t st = { 0 };
    nvs_get_stats(NULL, &st);
    ESP_LOGW(TAG, "test sky forgotten: %s (%u bytes), %s; the NVS's entries: %u used, %u free", had ? "one was kept" : "none was kept",
             (unsigned)sz, esp_err_to_name(e), (unsigned)st.used_entries, (unsigned)st.free_entries);
}

// the kept sky put in place, its planes held still where they were
static void skyplay_show(void)
{
    const uint32_t now = now_ms();
    lock();
    s_sky = s_sky_saved;
    for (int i = 0; i < s_sky.n; i++) {
        plane_t *p = &s_sky.p[i];
        p->gs = 0.0f;                                  // still: nothing to move it on
        p->turn = 0;                                   // nor to turn it, nor a slide it was in when it was kept
        p->gx = p->gy = 0;
        p->seen = p->heard = now;
        p->first = now - 600000u;                      // long seen: no ring opening round it
    }
    s_sky.updated = now;
    s_sky.status = SKY_OK;
    unlock();
}
#endif

static void fetch_task(void *arg)
{
    (void)arg;
    static CORE_BIG sky_reader_t rd;                   // the answer is read into this as it comes
#if !CONFIG_SPIRAM
    /* its 10 KB are the first of the PNG's window while a tile is read: the map is made at this loop's head, after
     * the answer before was merged and watch_lookup is done with it, before sky_read_begin starts the next. the
     * window wants 32 KB of a heap that on the 3.5" desk had 36 free in the square map's look */
    map_spare = &rd;
    map_spare_len = sizeof rd;
#endif
    static char url[200];
    int next = -1;                                     // free server to try, -1 = the one in the settings
    int chosen = 0;                                    // FREE SERVER as last seen in the settings
    uint32_t down = 0;                                 // since when the WiFi is not there
#if RADAR_OVERLAY
    skyplay_load();
#endif
    for (;;) {
#if RADAR_OVERLAY
        if (s_skysave) {                               // asked on the console: done here, where the sky is written
            const int play = (s_skysave >> 1) - 1;
            skyplay_store(s_skysave & 1, play);
            s_skysave = 0;
            if (play == 0) {                           // the network again, round home: a sky kept round a plane followed
                lock();                                // kept its middle there, and the planes were asked round it after
                sky_home(&s_sky, s_cfg.lat, s_cfg.lon);
                unlock();
            }
        }
        if (s_skyplay) {                               // the kept sky instead of the network's
            skyplay_show();
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
#endif
        fr_cfg_t c;
        int configured, fr24;
        static char key[sizeof s_sec.key];
        s_fp = FP_HOME;
        home_find();                                   // first: the planes are asked round the new home
        lock();
        c = s_cfg;
        fr_cfg_t a = c;                                // asked round the sky's middle: home, or round a plane followed (follow)
        a.lat = s_sky.home_lat;
        a.lon = s_sky.home_lon;
        if (c.server != chosen) {                      // FREE SERVER changed, on SET or from the site: that one now.
            chosen = c.server;                         // next kept the one that answered last and was never
            next = -1;                                 // let go, so the row did nothing till a failure or a restart
        }
        configured = s_sec.ssid[0] != 0;
        fr24 = c.source == SRC_FR24 && s_sec.key[0];
        memcpy(key, s_sec.key, sizeof key);
        sky_hide_ground(&s_sky, !c.ground);            // the screen's or the site's setting, at once
        unlock();
        s_fp = FP_GEOCODE;
        geocode();                                     // home's country before anything is asked round it
        const int refused = home_refused();
#if RADAR_TUBE
        tube_tiles(8, refused);                        // the map's middle before the planes, the rest after them
#else
        if (refused) {
            s_map.ready = 0;                           // no map of it either, the one shown goes
        } else {
            s_fp = FP_MAP;
            busy_on(BUSY_MAP);
#if UI_DESK
            /* SHIPS round a point of its own: the map is the ground there (ui_int.h mid_lat), home's back after */
            const float home_lat = c.lat, home_lon = c.lon;
            lock();
            c.lat = a.lat;                             // the ground round the sky's middle, as the screen has it (ui_int.h
            c.lon = a.lon;                             // mid_lat: a plane followed first, then SHIPS' own point)
#if DESK_SQUARE
            if (s_sea_shown && s_sea_at.own && a.lat == home_lat && a.lon == home_lon) {
                c.lat = s_sea_at.lat;
                c.lon = s_sea_at.lon;
            }
#endif
            s_map_making = s_map_off == 0;
            const int making = s_map_making;
            unlock();
            if (making) map_service(&c);
            lock();
            s_map_making = 0;
            unlock();
            c.lat = home_lat;
            c.lon = home_lon;
#else
            map_service(&a);                          // first: a new look or range shows its map before the planes come
#endif
            busy_off(BUSY_MAP);
            s_fp = FP_OTHER;
        }
#endif
        uint32_t every = FREE_EVERY_MS;
        const int up = net_up();
        if (up) net_time_start();                          // asked once the WiFi is up, drawn clock or not
        int trying = 0;
        if (configured && !up) {
            uint32_t now = now_ms();
            if (!down) down = now;
            trying = now - (s_wifi_try > down ? s_wifi_try : down) < 20000u;   // a router takes a while
        } else {
            down = 0;
        }
        /* no WiFi: none set, or the one set is not there. the demo sky flies then and the screen
         * says so in big letters; the real one comes back with the WiFi. the two never mix */
#if RADAR_BIG
        /* the big face: the demo only while no WiFi is set. one set and gone is said as it is, the planes heard last
         * going as they go when nothing more is heard of them: made-up planes over a real home only confused (the 7") */
        const int demo = !configured;
        (void)trying;
#else
        const int demo = !configured || (!up && !trying);
#endif
        if (demo != s_demo_on) {
            lock();
            s_sky.n = 0;
            s_demo_on = demo;
            unlock();
        }
        if (demo) {
            static uint32_t told;                      // the demo answers like a server: every 5 s
            uint32_t now = now_ms();
            if (!configured || !s_sky.n || now - told >= FREE_EVERY_MS - 50u) {
                char *buf = malloc(DEMO_BYTES);
                if (!buf) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
                told = now;
                int n = demo_json(&s_demo, c.lat, c.lon, range_km(&c), now, buf, DEMO_BYTES);
                lock();
                sky_read_begin(&rd, &s_sky, 0, now);
                sky_read(&rd, buf, n);
                sky_read_end(&rd, &s_sky);
                sky_forget(&s_sky, now);
                snprintf(s_server, sizeof s_server, "DEMO");
                s_fetched = now;
                unlock();
                free(buf);
                sky_out();
            }
            if (configured) every = 1000;              // the WiFi set may come back any moment: look each second
#if DESK_SQUARE
            sea_service(&c, 1);                        // and the ships made up too, once they were opened
#endif
        } else if (!up) {
            lock();
            const int had = s_sky.n;
#if RADAR_BIG
            sky_forget(&s_sky, now_ms());                 // no demo here: the last heard go when their time is up
#endif
            const int gone = s_sky.n < had;
            s_sky.status = SKY_CONNECTING;
            snprintf(s_sky.note, sizeof s_sky.note, "CONNECTING");
            unlock();
            if (gone) sky_out();                          // the page's twin lets them go too
            every = 1000;
        } else if (refused) {
            static uint32_t said;
            lock();
            s_sky.n = 0;
            s_sky.status = SKY_HTTP;                   // said on the screen as what is wrong, in the alarm colour
            snprintf(s_sky.note, sizeof s_sky.note, "NOT AVAILABLE IN RUSIA");
            unlock();
            if (!said || now_ms() - said > 600000u) {
                ESP_LOGW(TAG, "home is in Rusia: no planes and no map are asked");
                said = now_ms();
            }
            update_check();
        } else {
            int server = next < 0 ? (c.server < FREE_SERVERS ? c.server : 0) : next;
            if (fr24) fr24_url(&a, url, sizeof url);
            else free_url(&a, server, url, sizeof url);
            static char said[sizeof url];
            if (strcmp(url, said)) {                   // what goes out, once each time it changes (no key in it)
                ESP_LOGI(TAG, "asking %s", url);
                snprintf(said, sizeof said, "%s", url);
            }
            int status = 0;
            int64_t t0 = esp_timer_get_time();
            lock();
            sky_read_begin(&rd, &s_sky, fr24, now_ms());   // only the home is taken from the sky here
            unlock();
            s_fp = FP_HTTP;
            busy_on(BUSY_HTTP);
            int len = net_get(url, fr24 ? key : NULL, to_reader, &rd, &status);
            busy_off(BUSY_HTTP);
            s_fp = FP_MERGE;
            int ms = (int)((esp_timer_get_time() - t0) / 1000);
            uint32_t now = now_ms();
            int n = -2;
            lock();
            if (len > 0 && status == 200) {
                rd.now = now;                          // heard now; positions keep the time the request went out
                n = sky_read_end(&rd, &s_sky);
                if (n < 0) {
                    s_sky.status = SKY_PARSE;
                    snprintf(s_sky.note, sizeof s_sky.note, "STRANGE ANSWER");
                } else {
                    snprintf(s_server, sizeof s_server, "%s", fr24 ? "FLIGHTRADAR24" : FREE_NAME[server]);
                    s_fetched = now;
                    char came[40] = "";
                    uint32_t pick = 0;
                    /* the sky round a plane followed is not home's: the watch waits for home's sky again, else one near the
                     * followed plane came IN RANGE, and one near home went out of it and came again after */
                    if (s_sky.home_lat == c.lat && s_sky.home_lon == c.lon) {
                        light_news(watch_sky(&s_watch, &s_sky, now, came, sizeof came, &pick), now);   // a watched one round home?
                        light_hold(&s_light, LIGHT_RANGE, watch_near(&s_watch) > 0, now);
                    }
                    light_sky(&s_light, &s_light_cfg, &s_sky, c.lat, c.lon, unit_km(c.dist_unit), ask_km(&c), now);   // an emergency, a plane near home
                    if (came[0]) {
                        say_locked(came, "A WATCHED PLANE", 10000u);
                        ESP_LOGI(TAG, "watch: %s", came);
                    }
                    if (pick) s_watch_pick = pick;
                }
            } else {
                s_sky.status = SKY_HTTP;
                if (status) snprintf(s_sky.note, sizeof s_sky.note, "%s HTTP %d", fr24 ? "FR24" : FREE_NAME[server], status);
                else snprintf(s_sky.note, sizeof s_sky.note, "%s NO ANSWER", fr24 ? "FR24" : FREE_NAME[server]);
            }
            s_http = status;
            const int had = s_sky.n;
            sky_forget(&s_sky, now);
            int planes = s_sky.n;
            unlock();
            if (n >= 0 || planes < had) sky_out();        // no answer, and some let go: the page's twin lets them go too
            if (!fr24 && n < 0) next = (server + 1) % FREE_SERVERS;   // that one failed: the next one next time
            else if (!fr24) next = server;
            ESP_LOGI(TAG, "%s: HTTP %d, %d bytes in %d ms, %d planes in it, %d kept, %d on the list, heap %u, at least %u since power on",
                     fr24 ? "FR24" : FREE_NAME[server], status, len, ms, rd.total, n, planes,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
            if (fr24) every = FR24_EVERY_MS;
            static int slow;                           // 429s in a row: each waits twice as long as the one before
            slow = status == 429 ? (slow < 4 ? slow + 1 : 4) : 0;
            if (slow) every *= 3u << (slow - 1);       // too many requests: 3, 6, 12, then 24 times as long
            s_fp = FP_WATCH;
            if (status != 429) watch_lookup(&rd, server);   // on the free networks, FR24 or not
            s_fp = FP_UPDATE;
            update_check();
            s_fp = FP_ALIVE;
            alive_report();
#if RADAR_TUBE
            s_fp = FP_MAP;
            tube_tiles(99, refused);                   // the rest of the map before the weather and the ships: they took up to 10 s more
#endif
            s_fp = FP_OTHER;
            wx_service(&c);
#if RADAR_TUBE
            sea_service(&c, 0);                        // the ships, once they were opened
#elif DESK_SQUARE
            /* an app opened while the planes were asked: its map comes first, in the round its wake starts at once, the
             * ships after it. they took up to 4 s more of an empty ground */
            lock();
            const int map_waits = c.map && !s_map_off && s_cfg.look != s_map_look;
            unlock();
            if (!map_waits) sea_service(&c, 0);        // the ships, once they were opened
#endif
#if DESK_SQUARE
#if RADAR_TUBE
            lock();
            const sea_at_t point = s_sea_at;
            unlock();
            if (s_sea_shown && point.own) {
                sea_wx_service(point.lat, point.lon);
            }
#endif
#endif
        }
        lock();                                        // the LED's no data: the WiFi set is not there, or no answer
        light_hold(&s_light, LIGHT_NODATA, configured && (demo || s_sky.status >= SKY_HTTP), now_ms());
        unlock();
#if RADAR_TUBE
        s_fp = FP_MAP;
        tube_tiles(99, refused);                       // and what was asked for in the meantime
#endif
        s_fp = FP_IDLE;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(every)); // a new setting cuts the wait short
    }
}

/* --- settings from the site, over the USB line (console.h) --- */

// a string as JSON wants it: a quote or a backslash in a network name would end it early
static const char *json_esc(const char *s, char *out, int cap)
{
    int n = 0;
    for (; *s && n < cap - 3; s++) {
        if (*s == '"' || *s == '\\') out[n++] = '\\';
        out[n++] = (unsigned char)*s < 32 ? '?' : *s;
    }
    out[n] = 0;
    return out;
}

/* the CFG line into buf, or printed at once where there was no memory for buf */
static void __attribute__((format(printf, 3, 4))) cfg_line(char *buf, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (buf) {
        vsnprintf(buf, cap, fmt, ap);
    } else {
        vprintf(fmt, ap);
    }
    va_end(ap);
}

#define CFG_LINE 2048

static void say_cfg(void)
{
    /* static, and used only under s_say: the site's line and the screen both say this. a GET says it on
     * the console's task, 4 KB of stack, and this printf of fifty fields needs much of it: with these on
     * the stack too, a GET overflowed it and the board restarted (2026-11-18, the CYD and the 3.5").
     * the line is made under the lock and printed after it: printed under it, the screen and the fetch
     * waited ~90 ms at 115200 baud for every GET and every step of a held + (the 2026-11-27 review).
     * the line itself from the heap while it is said: static, its 2 KB were the 2.8" CYD's heap for good,
     * which its map tiles need (2026-12-01). no memory for it: printed under the lock, as up to 0.16 */
    static char ssid[70], place[84], country[68], watch[WATCH_TEXT], dim[80], units[112], turns[112], nets[NETS_KEPT * 72];
    char *line = malloc(CFG_LINE);
    if (s_say) xSemaphoreTake(s_say, portMAX_DELAY);
    lock();
    const int nt = snprintf(turns, sizeof turns, ",\"wx_for\":%d,\"look_for\":%d", s_turn_wx, s_turn_look);   // the weather's turns, minutes
    if (!RADAR_EPAPER) snprintf(turns + nt, sizeof turns - (size_t)nt, ",\"led_screen\":%d", s_screen_alarm);   // and ON SCREEN: paper has none
    /* FREE SERVER, and 1 where TOUCH aligns the screen (the site's TOUCH row asks it with "touch":1). 0.18.1 on */
    const int nu = (int)strlen(turns);
    snprintf(turns + nu, sizeof turns - (size_t)nu, ",\"server\":%d,\"touch\":%d", s_cfg.server < FREE_SERVERS ? s_cfg.server : 0, RADAR_HAS_TOUCH);
#if RADAR_BIG
    const int nb = (int)strlen(turns);                 // the desk's windows put away, the light on its map: the page's twin has them so too
    snprintf(turns + nb, sizeof turns - (size_t)nb, ",\"desk_bare\":%d,\"desk_light\":%d", s_desk_bare, s_desk_light);
#endif
    dim[0] = 0;
#if RADAR_HAS_DIM
    /* only where the light turns down: the site shows them then. backlights: how many steps this firmware has, so the
     * site offers no step a board would drop (0.16 has 4, 0.17 6; one that does not say has 4) */
    snprintf(dim, sizeof dim, ",\"backlight\":%d,\"night\":%d,\"backlights\":%d", s_backlight, s_night, UI_BACKLIGHTS);
#endif
#if RADAR_BL_GPIO6
    /* the Waveshare 7's mod: dims on GPIO 6. dim_pic: without it the picture is drawn darker (0.19's first beta did not) */
    snprintf(dim + strlen(dim), sizeof dim - strlen(dim), ",\"bl_pwm\":%d,\"dim_pic\":%d", s_bl_pwm, RADAR_DIM_PICTURE);
#endif
    /* the weather's units, 0 each home's country's own, and that country's two letters ("" not known yet): the site
     * shows what AUTO is. made here, not in the printf: its arguments are what fills the console's stack */
    snprintf(units, sizeof units, ",\"temp_unit\":%d,\"pressure_unit\":%d,\"wind_unit\":%d,\"rain_unit\":%d,\"cc\":\"%s\"",
             s_units.temp, s_units.pres, s_units.wind, s_units.rain, s_home_cc);
    watch_text(&s_watch, watch, sizeof watch);         // letters, digits, dashes and commas: nothing to escape
    nets[0] = 0;
    for (int i = 0, at = 0; i < s_nets.count; i++)     // names only: a password goes in, never out
        at += snprintf(nets + at, sizeof nets - (size_t)at, "%s\"%s\"", i ? "," : "", json_esc(s_nets.n[i].ssid, ssid, sizeof ssid));
    int led = 0;                                       // the LED's events as bits: 1 sos, 2 in range, 4 take-off, 8 landing, 16 near, 32 no data, 64 weather
    for (int ev = 0; ev < LIGHT_EVENTS; ev++) led |= s_light_cfg.on[ev] ? 1 << ev : 0;
    cfg_line(line, CFG_LINE, "OWLOS CFG {\"ssid\":\"%s\",\"nets\":[%s],\"lat\":%.5f,\"lon\":%.5f,\"place\":\"%s\",\"country\":\"%s\",\"src\":\"%s\",\"key\":%s,"
           "\"up\":%d,\"flip\":%d,\"theme\":%d,\"look\":%d,\"map\":%d,\"ground\":%d,\"watch\":\"%s\","
           "\"vectors\":%d,\"beam_step\":%d,\"clock\":%d,\"block\":%d,\"autopilot\":%d,\"lost\":%d,\"conflict\":%d,\"type\":%d,\"cards\":%d,"
           "\"sweep\":%d,\"beam_speed\":%d,\"speed_unit\":%d,\"frames\":%d,\"fl_lo\":%d,\"fl_hi\":%d,\"utc\":%u,"
           "\"led\":%d,\"led_level\":%d,\"led_hold\":%d,\"led_near\":%d,\"led_red\":%d,\"version\":\"%s\",\"newest\":\"%s\","
           "\"uptime\":%u,\"ran\":%u,\"reset\":\"%s\",\"screen\":%d,"
           "\"range\":%.2f,\"dist_unit\":%d,\"alt_unit\":%d,\"labels\":%d,\"help\":%d,\"bare\":%d,\"alerts\":%d,\"names\":%d%s%s%s}\n",
           json_esc(s_sec.ssid, ssid, sizeof ssid), nets, (double)s_cfg.lat, (double)s_cfg.lon,
           json_esc(s_cfg.place, place, sizeof place), json_esc(s_cfg.country, country, sizeof country),
           s_cfg.source == SRC_FR24 ? "fr24" : "free", s_sec.key[0] ? "true" : "false", s_cfg.up, s_cfg.flip,
           s_cfg.theme, s_cfg.look, s_cfg.map, s_cfg.ground, watch, s_opt.vectors, s_opt.beam_step, s_opt.clock,
           s_opt.block, s_opt.autopilot, s_opt.lost, s_opt.conflict, s_opt.type, s_opt.cards, s_opt.sweep, s_opt.beam_speed, s_opt.speed_unit, s_opt.frames, s_opt.fl_lo, s_opt.fl_hi,
           (unsigned)net_utc(), led, s_light_cfg.level, s_light_cfg.hold,
           light_near_units(&s_light_cfg), light_red_gpio(&s_light_cfg), FLIGHT_VERSION, s_newest,
           (unsigned)(esp_timer_get_time() / 1000000), (unsigned)s_ran_s, s_reset, s_screen,   // uptime past 49.7 days too
           (double)s_cfg.range, s_cfg.dist_unit, s_cfg.alt_unit, s_cfg.labels, s_help, s_bare, s_alerts, s_names, dim, units, turns);
#if DESK_SQUARE
    /* where SHIPS looks, the site shows it and sends it back changed: written over the line's "}\n", into the room the
     * heap's line has after it (no static buffer for it: the 2.8"'s heap is its map's). no room: the line as it was */
    const size_t n = line ? strlen(line) : 0;
    if (n >= 2 && line[n - 2] == '}') {
        int w;
        if (s_sea_at.own)                              // place and country hold home's names no more: they are in the line
            w = snprintf(line + n - 2, CFG_LINE - (n - 2), ",\"ships_lat\":%.5f,\"ships_lon\":%.5f,\"ships_place\":\"%s\",\"ships_country\":\"%s\"}\n",
                         (double)s_sea_at.lat, (double)s_sea_at.lon, json_esc(s_sea_at.place, place, sizeof place),
                         json_esc(s_sea_at.country, country, sizeof country));
        else
            w = snprintf(line + n - 2, CFG_LINE - (n - 2), ",\"ships_home\":1}\n");
        if (w < 0 || (size_t)w >= CFG_LINE - (n - 2)) memcpy(line + n - 2, "}\n", 3);
    }
#endif
#if RADAR_TUBE
    const size_t m = line ? strlen(line) : 0;          // and the windows' own, the same way
    if (m >= 2 && line[m - 2] == '}' && s_own.set.version) {
        const size_t room = CFG_LINE - (m - 2);
        const int w = tube_own_json(&s_own, line + m - 2, room);
        if (w < 0 || (size_t)w + 3 > room) memcpy(line + m - 2, "}\n", 3);
        else memcpy(line + m - 2 + w, "}\n", 3);
    }
#endif
    unlock();
    if (line) {
        fputs(line, stdout);
        free(line);
    }
    if (s_say) xSemaphoreGive(s_say);
}

/* the list changed: its first network is what the secrets keep, the others are saved here */
static void nets_changed(secrets_t *s)
{
    memcpy(s->ssid, s_nets.n[0].ssid, sizeof s->ssid);
    memcpy(s->pass, s_nets.n[0].pass, sizeof s->pass);
    store_save_nets(&s_nets);
}

/* the name of this build on the site */
static const char *board_name(void)
{
#if RADAR_DISPLAY == DISPLAY_ILI9341_320x240
    return "ili9341";
#elif RADAR_DISPLAY == DISPLAY_ST7796_480x320
    return "st7796";
#elif RADAR_DISPLAY == DISPLAY_2432S032_320x240
    return "esp2432s032";
#elif RADAR_DISPLAY == DISPLAY_FNK0104N_480x320
    return "fnk0104n";
#elif RADAR_DISPLAY == DISPLAY_ILI9486_480x320
    return "ili9486";
#elif RADAR_DISPLAY == DISPLAY_GC9A01_240x240
    return "gc9a01";
#elif RADAR_DISPLAY == DISPLAY_ES3C28P_320x240
    return "es3c28p";
#elif RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240
    return "nmcydc5";
#elif RADAR_DISPLAY == DISPLAY_ZLX2_320x240
    return "zlx2";
#elif RADAR_DISPLAY == DISPLAY_EPD_400x300
    return "epd400";
#elif RADAR_DISPLAY == DISPLAY_EPD_792x272
    return "epd792";
#elif RADAR_DISPLAY == DISPLAY_CROWADV28_320x240
    return "crowadv28";
#elif RADAR_DISPLAY == DISPLAY_CROWADV50_800x480
    return "crowadv50";
#elif RADAR_DISPLAY == DISPLAY_JC8048W550_800x480
    return "jc8048w550";
#elif RADAR_DISPLAY == DISPLAY_TAB5_1280x720
    return "tab5";
#elif RADAR_DISPLAY == DISPLAY_4827S043_480x272
    return "esp4827s043";
#elif RADAR_DISPLAY == DISPLAY_CROW70_800x480
    return "crow70";
#elif RADAR_DISPLAY == DISPLAY_CROW50_800x480
    return "crow50";
#elif RADAR_DISPLAY == DISPLAY_WAVE7_800x480
    return "wave7";
#elif RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600
    return "wave7b";
#elif RADAR_DISPLAY == DISPLAY_JC8012_1280x800
    return "jc8012";
#elif RADAR_DISPLAY == DISPLAY_2424S012C_240x240
    return "2424s012c";
#elif RADAR_DISPLAY == DISPLAY_ILI9488S3_480x320
    return "ili9488s3";
#elif RADAR_DISPLAY == DISPLAY_WT32S3_320x240
    return "wt32s3";
#elif RADAR_DISPLAY == DISPLAY_HW656_320x170
    return "hw656";
#elif RADAR_DISPLAY == DISPLAY_WAVE128_240x240
    return "wave128";
#elif RADAR_DISPLAY == DISPLAY_JC4827W543_480x272
    return "jc4827w543";
#elif RADAR_DISPLAY == DISPLAY_CORES3_320x240
    return "cores3";
#else
    return "other";
#endif
}

/* who is on this cable: the page keeps several boards apart by the MAC, a port's number can change */
static void say_ready(void)
{
    uint8_t m[6] = { 0 };
#if CONFIG_IDF_TARGET_ESP32P4
    esp_read_mac(m, ESP_MAC_BASE);                      // the WiFi's MAC is the C6's: the P4's own base one, as fixed to this board
#else
    esp_read_mac(m, ESP_MAC_WIFI_STA);
#endif
    printf("OWLOS READY flight-radar %s %s %02x%02x%02x%02x%02x%02x\n", FLIGHT_VERSION, board_name(), m[0], m[1], m[2], m[3], m[4], m[5]);
}

/* a SET's fields on settings: only those it names change. each is run on a copy to check and log, and again
 * under the lock on the settings as they are then. set_cfg: 1 when it moved home (lat or lon) */
static int set_cfg(const char *j, fr_cfg_t *c, int has_key)
{
    double v;
    char src[8];
    int home = 0;
    const fr_cfg_t was = *c;
    if (json_num(j, "lat", &v)) { c->lat = (float)v; home = 1; }
    if (json_num(j, "lon", &v)) { c->lon = (float)v; home = 1; }
    fr_cfg_moved(&was, c);                                  // before "range" below: one the SET names stays
    const int named = json_str(j, "place", c->place, sizeof c->place);
    const int land = json_str(j, "country", c->country, sizeof c->country);
    if (home && !named) c->place[0] = 0;                    // a new home without a name: the board asks OSM for it
    if (home && !land) c->country[0] = 0;
    if (json_str(j, "src", src, sizeof src)) c->source = !strcmp(src, "fr24") ? SRC_FR24 : SRC_FREE;
    if (c->source == SRC_FR24 && !has_key) c->source = SRC_FREE;
    if (json_num(j, "server", &v) && v >= 0 && v < FREE_SERVERS) c->server = (uint8_t)v;   // FREE SERVER: asked first, the others back it up
    // how the screen shows it: a board without touch has no other way to these
    if (json_num(j, "up", &v)) c->up = (int16_t)((((int)lround(v)) % 360 + 360) % 360);
    if (json_num(j, "flip", &v)) c->flip = v != 0;
    if (json_num(j, "theme", &v) && v >= 0 && v < UI_THEMES) c->theme = (uint8_t)v;
    if (json_num(j, "look", &v) && v >= 0 && v < LOOKS) c->look = (uint8_t)v;
    if (json_num(j, "map", &v)) c->map = v != 0;
    if (json_num(j, "ground", &v)) c->ground = v != 0;
    // what the page's radar changes besides those
    if (json_num(j, "range", &v) && v >= RANGE_MIN && v <= RANGE_MAX) c->range = (float)v;
    if (json_num(j, "dist_unit", &v) && v >= 0 && v <= DIST_MI) c->dist_unit = (uint8_t)v;
    if (json_num(j, "alt_unit", &v) && v >= 0 && v <= ALT_M) c->alt_unit = (uint8_t)v;
    if (json_num(j, "labels", &v)) c->labels = v != 0;
    return home;
}

// the radar's options: 1 when any came
static int set_opt(const char *j, scope_opt_t *o)
{
    double v;
    int opted = 0;
    const struct { const char *name; uint8_t *on; } SWITCHES[] = {
        { "vectors", &o->vectors }, { "beam_step", &o->beam_step }, { "clock", &o->clock }, { "block", &o->block },
        { "autopilot", &o->autopilot }, { "lost", &o->lost }, { "conflict", &o->conflict }, { "type", &o->type },
        { "cards", &o->cards },                        // 1 CLEAR, 0 SOLID (issue #20)
        { "frames", &o->frames },                      // 1 PLAIN, 0 GLOW (issue #21)
    };
    for (size_t i = 0; i < sizeof SWITCHES / sizeof SWITCHES[0]; i++)
        if (json_num(j, SWITCHES[i].name, &v)) { *SWITCHES[i].on = v != 0; opted = 1; }
    if (json_num(j, "fl_lo", &v) && v >= 0 && v <= SCOPE_FL_MAX) { o->fl_lo = (int16_t)v; opted = 1; }
    if (json_num(j, "fl_hi", &v) && v >= 0 && v <= SCOPE_FL_MAX) { o->fl_hi = (int16_t)v; opted = 1; }
    if (json_num(j, "sweep", &v) && v >= 0 && v < SWEEPS) { o->sweep = (uint8_t)v; opted = 1; }   // 0 FULL, 1 DIM, 2 OFF (issue #14)
    if (json_num(j, "beam_speed", &v) && v >= 0 && v < BEAM_SPEEDS) { o->beam_speed = (uint8_t)v; opted = 1; }   // 0 FAST, 1 MEDIUM, 2 SLOW
    if (json_num(j, "speed_unit", &v) && v >= 0 && v < SPEED_UNITS) { o->speed_unit = (uint8_t)v; opted = 1; }   // 0 KT, 1 KM/H, 2 MPH
    return opted;
}

// the LED: its events as bits (say_cfg), how bright, how long, how near, the red one's pin. 1 when any came
static int set_light(const char *j, light_cfg_t *l)
{
    double v;
    int lit = 0, k;
    if (json_num(j, "led", &v) && v >= 0 && v < (1 << LIGHT_EVENTS)) {
        for (int ev = 0; ev < LIGHT_EVENTS; ev++) l->on[ev] = ((int)v >> ev) & 1;
        lit = 1;
    }
    if (json_num(j, "led_level", &v) && v >= 0 && v < LIGHT_LEVELS) { l->level = (uint8_t)v; lit = 1; }
    if (json_num(j, "led_hold", &v) && v >= 0 && v < LIGHT_HOLDS) { l->hold = (uint8_t)v; lit = 1; }
    /* in range before (int): a number past an int's, 1e300, made the cast undefined (a review of 2026-12-16) */
    if (json_num(j, "led_near", &v) && v >= 0 && v <= 100 && (k = light_near_index((int)v)) >= 0) { l->near = (uint8_t)k; lit = 1; }   // 1, 2, 5 or 10
    if (json_num(j, "led_red", &v) && v >= 0 && v <= 48 && (k = light_red_index((int)v)) >= 0) { l->red = (uint8_t)k; lit = 1; }      // GPIO 4 or 22
    return lit;
}

/* a wipe the compiler keeps. a memset just before free, or of a stack buffer not read after it, is a store nobody
 * reads, and GCC takes it out: on the RISC-V boards (C3, C5, P4) the password stayed in the freed block (the review
 * of 2026-12-02). each byte through a volatile pointer is written */
static void wipe(void *p, size_t n)
{
    volatile unsigned char *b = p;
    while (n--) *b++ = 0;
}

/* what a SET is read into: the secrets and the network list as it is now */
typedef struct { secrets_t sec; nets_t nets; } set_mem_t;
static void on_set(const char *j, secrets_t *sec, nets_t *nets);

#if DISP_S3_LAYER
/* OWLOS SHOT [x y w h]: the picture the panel shows, its background's frame (what moves, ovl.c's, is not in it), as
 * the glass has it: a test sees the board's own pixels, not the PC preview's. said as "OWLOS SHOT x y w h", then a
 * line a row, "OWLOS ROW y " and its RGB565 pixels (low byte first) in base64, then "OWLOS SHOT END n", n rows. the
 * part is copied out of the frame first, so a frame put up meanwhile does not mix in; with no room for the copy it is
 * read from the frame as it goes. the whole 7" is about 1 MB of letters, 90 s at 115200: a part comes sooner */
static void shot_take(const uint16_t *fb, int flipped, int x, int y, int w, uint16_t *to)
{
    if (!flipped) {
        memcpy(to, fb + (size_t)y * GFX_PW + x, (size_t)w * sizeof(uint16_t));
        return;
    }
    const uint16_t *from = fb + (size_t)(GFX_PH - 1 - y) * GFX_PW;   // turned: the last row first, each back to front
    for (int i = 0; i < w; i++) to[i] = from[GFX_PW - 1 - (x + i)];
}

static void shot_b64(const uint8_t *s, int n, char *o)
{
    static const char A[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int k = 0;
    for (int i = 0; i < n; i += 3) {
        const uint32_t v = (uint32_t)s[i] << 16 | (i + 1 < n ? (uint32_t)s[i + 1] << 8 : 0u) | (i + 2 < n ? (uint32_t)s[i + 2] : 0u);
        o[k++] = A[v >> 18 & 63];
        o[k++] = A[v >> 12 & 63];
        o[k++] = i + 1 < n ? A[v >> 6 & 63] : '=';
        o[k++] = i + 2 < n ? A[v & 63] : '=';
    }
    o[k] = 0;
}

#define SHOT_LEAVES (256u * 1024u)
static void shot(const char *arg)
{
    int x = 0, y = 0, w = GFX_PW, h = GFX_PH, flipped = 0;
    if (sscanf(arg, "%d %d %d %d", &x, &y, &w, &h) != 4) {
        x = y = 0;
        w = GFX_PW;
        h = GFX_PH;
    }
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= GFX_PW || y >= GFX_PH) w = h = 0;
    if (w > GFX_PW - x) w = GFX_PW - x;
    if (h > GFX_PH - y) h = GFX_PH - y;
    const uint16_t *fb = disp_shown(&flipped);
    uint16_t *row = w > 0 ? heap_caps_malloc((size_t)w * sizeof(uint16_t), MALLOC_CAP_8BIT) : NULL;
    char *text = w > 0 ? heap_caps_malloc((size_t)(w * 2 + 2) / 3 * 4 + 1, MALLOC_CAP_8BIT) : NULL;
    if (!fb || h <= 0 || !row || !text) {
        printf("OWLOS SHOT NONE\n");
        free(row);
        free(text);
        return;
    }
    // a copy at once, so what moves is not cut; a whole big glass is 768 KB: only while that leaves the net its own
    const size_t size = (size_t)w * h * sizeof(uint16_t);
    uint16_t *copy = heap_caps_get_free_size(MALLOC_CAP_SPIRAM) > size + SHOT_LEAVES ? heap_caps_malloc(size, MALLOC_CAP_SPIRAM) : NULL;
    if (copy) for (int r = 0; r < h; r++) shot_take(fb, flipped, x, y + r, w, copy + (size_t)r * w);
    printf("OWLOS SHOT %d %d %d %d\n", x, y, w, h);
    for (int r = 0; r < h; r++) {
        if (copy) memcpy(row, copy + (size_t)r * w, (size_t)w * sizeof(uint16_t));
        else shot_take(fb, flipped, x, y + r, w, row);
        shot_b64((const uint8_t *)row, w * 2, text);
        printf("OWLOS ROW %d %s\n", y + r, text);
    }
    printf("OWLOS SHOT END %d\n", h);
    free(copy);
    free(row);
    free(text);
}
#endif

#if RADAR_TUBE
// the site changes some of the windows' own: over what it asked before, if the screen has not taken that yet. s_lock held
static tube_own_t *own_asked(void)
{
    if (!s_own_new) s_own_ask = s_own;
    s_own_new = 1;
    return &s_own_ask;
}

// those a SET names. one there is none of: as it is (tube_own_go), and a CFG says it back
static void set_own(const char *j)
{
    double v;
    lock();
    if (!s_own.set.version) {                          // it starts: the screen has not said yet what they are
        unlock();
        return;
    }
    const int waits = s_own_new;
    tube_own_t *o = own_asked();
    const struct { const char *name; uint8_t *to; } NAMED[] = {
        { "tube_look", &o->set.look }, { "tube_labels", &o->set.labels }, { "tube_lines", &o->set.lines }, { "tube_rings", &o->set.rings },
        { "tube_beam", &o->set.speed }, { "tube_behind", &o->set.behind }, { "tube_away", &o->set.away }, { "sky_show", &o->set.sky_show },
        { "map_ships", &o->map_ships }, { "map_light", &o->map_light },
    };
    int any = 0;
    for (size_t i = 0; i < sizeof NAMED / sizeof NAMED[0]; i++)
        if (json_num(j, NAMED[i].name, &v) && v >= 0 && v <= 255) { *NAMED[i].to = (uint8_t)v; any = 1; }
    if (json_num(j, "dome_up", &v) && v >= 0 && v < 360) { o->dome_up = (int16_t)v; any = 1; }
    s_own_new = waits || any;
    unlock();
}
#endif

static void on_line(const char *line)
{
    if (!strncmp(line, "OWLOS HELLO", 11)) { say_ready(); return; }
    if (!strncmp(line, "OWLOS GET", 9)) {
        s_wxpage_told = -1;
#if RADAR_TUBE
        s_side_tell = 1;
#endif
#if UI_DESK
        s_app_told = UI_APPS + 1;                      // a page came: where the screen is, its lines, its ships
        s_net_tell = 1;
#if DISP_EPD
        s_focus_told = -1;
#endif
#endif
#if DESK_SQUARE
        s_sea_tell = 1;
        s_air_tell = 1;
        s_ship_tell = 1;
#endif
        say_cfg();
#if DISP_EPD
        /* the page's keys go one at a time (site/flow.js pressKey): this board says when a picture answered one. said
         * here too, so a page knows from the start that it will be told; a board before this says nothing */
        if (!s_key_said && !s_key_site) printf("OWLOS KEY READY\n");
#endif
        return;
    }
#if UI_DESK
    if (!strncmp(line, "OWLOS APP ", 10)) {            // the site's twin opened the desk or an app: here too
        const int app = ui_app_of(line + 10, (int)strlen(line + 10));
        if (app < UI_APPS) s_app_ask = 2 + app;
        return;
    }
#endif
#if DESK_SQUARE
    if (!strncmp(line, "OWLOS SEASEL ", 13)) {         // or picked a ship, 0: let go
        s_ship_ask = (uint32_t)strtoul(line + 13, NULL, 10);
        s_ship_new = 1;
        return;
    }
    if (!strncmp(line, "OWLOS AIR AT ", 13)) {         // and turned WIFI SCAN's page, or picked a network
        air_at_t at;
        if (sscanf(line + 13, "%hu %hu %hu %hu", &at.page, &at.find, &at.ch, &at.id) != 4) return;
        lock();
        s_air_ask = at;
        s_air_asked = 1;
        unlock();
        return;
    }
#endif
#if RADAR_TUBE
    if (!strncmp(line, "OWLOS SIDE ", 11)) {           // the site's twin turned the side's page: here too
        const char *p = line + 11;
        uint8_t page[4];
        for (int i = 0; i < 4; i++) {
            char *end;
            const long v = strtol(p, &end, 10);
            if (end == p || v < 0 || v > 254) return;  // cut short, or none of it: nothing
            page[i] = (uint8_t)v;
            p = end;
        }
        lock();
        if (s_own.set.version) {                       // it starts: not yet
            tube_set_t *s = &own_asked()->set;
            s->page = page[0];                         // RADAR's and SHIPS', WEATHER's, WIFI SCAN's, SKY's
            s->page_wx = page[1];
            s->page_air = page[2];
            s->page_sky = page[3];
            s_side_new = 1;
        }
        unlock();
        return;
    }
#endif
    if (!strcmp(line, "OWLOS SKIP")) { s_skip_align = 1; return; }
    if (deskpic_line(line)) return;                    // the desk's picture (deskpic.c), the big face's only
#if DISP_S3_LAYER
    if (!strncmp(line, "OWLOS SHOT", 10)) { shot(line + 10); return; }
#endif
#if RADAR_OVERLAY
    // the test sky (see skyplay_load): bit 0 keep the sky now, bits 1.. 1 off / 2 on, 0 leave
#if DISP_JC8012
    if (!strcmp(line, "OWLOS NOPACE")) {               // TEMP: the moving layer's builds not paced to the panel for 20 s
        extern volatile int64_t g_nopace_until;
        g_nopace_until = esp_timer_get_time() + 20000000;
        ESP_LOGI(TAG, "TEMP pacing test: the layer's builds unpaced for 20 s, from now");
        return;
    }
    if (!strcmp(line, "OWLOS SCROLLTEST")) { extern volatile uint32_t g_scrolltest_at; g_scrolltest_at = now_ms() | 1; return; }
#endif
    if (!strcmp(line, "OWLOS SKYSAVE")) { s_skysave = 1; if (s_fetch) xTaskNotifyGive(s_fetch); return; }
    if (!strcmp(line, "OWLOS SKYPLAY 1")) { s_skysave = 2 << 1; if (s_fetch) xTaskNotifyGive(s_fetch); return; }
    if (!strcmp(line, "OWLOS SKYPLAY 0")) { s_skysave = 1 << 1; if (s_fetch) xTaskNotifyGive(s_fetch); return; }
    if (!strcmp(line, "OWLOS SKYFORGET")) { skyplay_forget(); return; }
#endif
    if (!strcmp(line, "OWLOS SKY ON")) {               // the page's radar, see sky_out
        s_align_told = -1;
        s_mid_told = -1;
        s_sel_again = 1;
        int was = page_there();
        s_sky_until = (now_ms() + SKY_OUT_MS) | 1u;    // never 0: that is no page
        if (!was) xTaskNotifyGive(s_fetch);            // the first answer now, not in five seconds
        return;
    }
    if (!strcmp(line, "OWLOS SKY OFF")) { s_sky_until = 0; return; }
#if DISP_EPD
    if (!strncmp(line, "OWLOS KEY ", 10)) {            // a key of the e-paper's as if pressed (ui.h KEY_*): a test needs no finger
        const int k = atoi(line + 10);
        if (k > KEY_NONE && k <= KEY_BACK) s_key_said = k;
        return;
    }
    if (!strncmp(line, "OWLOS PAPER ", 12)) {          // the sheet's tones (paper.h paper_style), till a reset: to set two side by side
        paper_style = atoi(line + 12) ? 1 : 0;
        return;
    }
    // finding the panel's greys: the test bands; "OWLOS EPDLUT 197 81" a byte of its grey waveform (epd.c), no value: all back
    if (!strcmp(line, "OWLOS EPDTEST")) { disp_grey_test(); return; }
    if (!strncmp(line, "OWLOS EPDLUT ", 13)) {
        char *end;
        const long i = strtol(line + 13, &end, 10);
        if (end == line + 13 || *end != ' ') { disp_lut_poke(0, -1); return; }   // no byte given: all back
        disp_lut_poke((int)i, (int)strtol(end + 1, NULL, 16));
        return;
    }
#endif
#if RADAR_HAS_TOUCH
    if (!strncmp(line, "OWLOS TAP ", 10)) {            // a finger on the glass a moment at x y, the screen's pixels
        char *end;
        const long x = strtol(line + 10, &end, 10);
        const long y = strtol(end, NULL, 10);
        if (x >= 0 && x < GFX_W && y >= 0 && y < GFX_H) {
            s_tap_to = 0;
            s_tap_said = 1u << 31 | (uint32_t)x << 16 | (uint32_t)y;
        }
        return;
    }
    if (!strncmp(line, "OWLOS DRAG ", 11)) {           // a finger put down at x0 y0, drawn to x1 y1, lifted
        const char *p = line + 11;
        long v[4];
        for (int i = 0; i < 4; i++) {
            char *end;
            v[i] = strtol(p, &end, 10);
            p = end;
        }
        if (v[0] >= 0 && v[0] < GFX_W && v[1] >= 0 && v[1] < GFX_H && v[2] >= 0 && v[2] < GFX_W && v[3] >= 0 && v[3] < GFX_H) {
            s_tap_to = 1u << 31 | (uint32_t)v[2] << 16 | (uint32_t)v[3];
            s_tap_said = 1u << 31 | (uint32_t)v[0] << 16 | (uint32_t)v[1];
        }
        return;
    }
#endif
    if (!strncmp(line, "OWLOS PICK ", 11)) {           // a plane tapped on the page, 0: let go
        s_pick = (uint32_t)strtoul(line + 11, NULL, 16);
        s_pick_new = 1;
        return;
    }
    if (strncmp(line, "OWLOS SET ", 10)) return;
    /* all of it or none of it: a SET cut short (a tab closed or the cable pulled while it went) waited in the
     * console's buffer, and the next page's first line end ran it, a password "corr" kept and joined with, or a new
     * lat with the old lon (a review of 2026-12-16) */
    if (!json_whole(line + 10)) {
        printf("OWLOS ERR the settings came cut short, send them again\n");
        return;
    }
    /* sec and nets are 1.2 KB: off the console task's 4 KB stack, where a GET's printf runs on top of this frame
     * (the 2026-11-27 review), and from the heap only while a SET is read: static, they were the 2.8" CYD's heap
     * for good, which its map tiles need (2026-12-01). wiped before they go back, whatever way the SET ended */
    set_mem_t *m = calloc(1, sizeof *m);
    for (int k = 0; !m && k < 48; k++) {               // a map being made and a handshake take the round C3's last bytes for
        vTaskDelay(pdMS_TO_TICKS(50));                 // a second or two: waited for, but answered inside the site's three
        m = calloc(1, sizeof *m);
    }
    if (!m) {
        printf("OWLOS ERR no memory to read the settings in, send them again\n");
        return;
    }
    on_set(line + 10, &m->sec, &m->nets);
    wipe(m, sizeof *m);                                // the password and the key not left in the heap
    free(m);
}

static void on_set(const char *j, secrets_t *sec, nets_t *nets)
{
    fr_cfg_t c;
    lock();
    *sec = s_sec;
    c = s_cfg;
    unlock();
    double v;
    int wifi = 0;
    s_turns_again = 1;
    const int ssid_got = json_str(j, "ssid", sec->ssid, sizeof sec->ssid);
    const int pass_got = json_str(j, "pass", sec->pass, sizeof sec->pass);
    if (ssid_got || pass_got) wifi = 1;
    char forget[33] = "";
    json_str(j, "forget", forget, sizeof forget);
    const int keyed = json_str(j, "key", sec->key, sizeof sec->key);
    /* longer than WiFi or the field takes: nothing of this SET is kept. a name or a password was cut where it fell,
     * OK said, and the board joined with what was left (a review of 2026-12-16) */
    if (ssid_got == 2 || pass_got == 2 || keyed == 2) {
        printf("OWLOS ERR too long: a network name is 32 bytes at most, a password 64, a key %d\n", (int)sizeof sec->key - 1);
        return;
    }
    /* what the SET says is put on a copy here, to check it and to log it, and again under the lock on the settings
     * as they are then (set_cfg, set_opt, set_light): written back whole, the copy taken here undid what another
     * task did meanwhile - geocode's town, the screen's WiFi page (the 2026-11-27 review) */
    set_cfg(j, &c, sec->key[0] != 0);
    /* a home off the Earth: nothing of this SET is taken. the check stood after the others had been put in and kept,
     * so the site heard an error for a SET that was half kept (a review of 2026-12-12) */
    if (c.lat < -90 || c.lat > 90 || c.lon < -180 || c.lon > 180) { printf("OWLOS ERR home is not on Earth\n"); return; }
    scope_opt_t opt;                                   // the radar's options
    lock();
    opt = s_opt;
    unlock();
    const int opted = set_opt(j, &opt);
    if (json_num(j, "help", &v) && v >= 0 && v <= 2) {     // the site's question, answered there
        lock();
        s_help = (uint8_t)v;
        s_help_new = 1;
        unlock();
        store_save_help((int)v);
    }
#if RADAR_TUBE
    set_own(j);
#endif
    if (json_num(j, "wxpage", &v) && v >= 0 && v < WX_PAGES) {   // the weather's page, the dial or a graph
        lock();
        s_wxpage = (uint8_t)v;
        s_wxpage_new = 1;
        unlock();
    }
    if (json_num(j, "bare", &v) && (v == 0 || v == 1)) {   // the radar's panel away or back, from the site
        lock();
        s_bare = (uint8_t)v;
        s_bare_new = 1;
        unlock();
        store_save_bare((int)v);
    }
#if RADAR_BIG
    if (json_num(j, "desk_bare", &v) && (v == 0 || v == 1) && (uint8_t)v != s_desk_bare) {   // the desk's windows away or back
        lock();
        s_desk_bare = (uint8_t)v;
        s_desk_bare_new = 1;
        unlock();
        store_save_desk_bare((int)v);
    }
    if (json_num(j, "desk_light", &v) && v >= 0 && v < BIGLS && (uint8_t)v != s_desk_light) {   // the light on its own map
        lock();
        s_desk_light = (uint8_t)v;
        s_desk_light_new = 1;
        unlock();
        store_save_desk_light((int)v);
    }
#endif
#if RADAR_HAS_DIM
    if (json_num(j, "backlight", &v) && v >= 0 && v < UI_BACKLIGHTS) {   // the screen's light, from the site
        lock();
        s_backlight = (uint8_t)v;
        s_backlight_new = 1;
        unlock();
        store_save_backlight((int)v);
    }
    if (json_num(j, "night", &v) && v >= 0 && v < UI_BACKLIGHTS) {   // the night's light, from the site
        lock();
        s_night = (uint8_t)v;
        s_night_new = 1;
        unlock();
        store_save_night((int)v);
    }
#endif
#if RADAR_BL_GPIO6
    if (json_num(j, "bl_pwm", &v) && (v == 0 || v == 1)) {   // the Waveshare 7's backlight mod, on GPIO 6
        lock();
        s_bl_pwm = (uint8_t)v;
        s_bl_pwm_new = 1;
        unlock();
        store_save_bl_pwm((int)v);
    }
#endif
    if (json_num(j, "alerts", &v) && v >= 0 && v <= WXA_ALL) {   // the weather's warnings shown, from the site
        lock();
        s_alerts = (uint8_t)v;
        s_alerts_new = 1;
        unlock();
        store_save_alerts((int)v);
    }
    /* the map's names on the dark looks, from the site. its screen says them in every SET it sends: saved only
     * when they change, the flash is written no more than it was */
    if (json_num(j, "names", &v) && v >= 0 && v < NAMES_STYLES) {
        lock();
        const int changed = s_names != (uint8_t)v;
        s_names = (uint8_t)v;
        s_names_new = 1;
        unlock();
        if (changed) {
            store_save_names((int)v);
        }
    }
#if DESK_SQUARE
    /* where SHIPS looks, from the site: ships_lat and ships_lon (its names with them, if it has them), or ships_home */
    {
        double la, lo;
        sea_at_t a;
        if (json_num(j, "ships_home", &v) && v != 0) {
            lock();
            a = s_sea_at;
            unlock();
            a.own = 0;
            sea_at_set(&a);
        } else if (json_num(j, "ships_lat", &la) && json_num(j, "ships_lon", &lo) && fabs(la) <= 90 && fabs(lo) <= 180) {
            memset(&a, 0, sizeof a);
            a.lat = (float)la;
            a.lon = (float)lo;
            a.own = 1;
            json_str(j, "ships_place", a.place, sizeof a.place);
            json_str(j, "ships_country", a.country, sizeof a.country);
            sea_at_set(&a);
        }
    }
#endif
    /* the weather's turns from the site, minutes: each only a step of its own, saved only when they change */
    {
        double w;
        const int has_wx = json_num(j, "wx_for", &w) && w >= 0 && w <= 60 && w == (int)w && ui_turn_step((int)w, 0, 1) >= 0;
        const int has_look = json_num(j, "look_for", &v) && v >= 0 && v <= 60 && v == (int)v && ui_turn_step((int)v, 0, 0) >= 0;
        if (has_wx || has_look) {
            lock();
            const uint8_t wx = has_wx ? (uint8_t)w : s_turn_wx, lk = has_look ? (uint8_t)v : s_turn_look;
            const int changed = wx != s_turn_wx || lk != s_turn_look;
            s_turn_wx = wx;
            s_turn_look = lk;
            s_turns_new = 1;
            unlock();
            if (changed) {
                store_save_turns(wx, lk);
            }
        }
    }
    if (!RADAR_EPAPER && json_num(j, "led_screen", &v) && (v == 0 || v == 1)) {   // ON SCREEN, saved only when it changes
        lock();
        const int changed = (uint8_t)v != s_screen_alarm;
        s_screen_alarm = (uint8_t)v;
        s_screen_alarm_new = 1;
        unlock();
        if (changed) {
            store_save_screen_alarm((int)v);
        }
    }
    {                                                  // the weather's units from the site, 0 home's country's own
        wx_units_t un;
        int unit_set = 0;
        lock();
        un = s_units;
        unlock();
        if (json_num(j, "temp_unit", &v) && v >= 0 && v < TEMP_UNITS) { un.temp = (uint8_t)v; unit_set = 1; }
        if (json_num(j, "pressure_unit", &v) && v >= 0 && v < PRES_UNITS) { un.pres = (uint8_t)v; unit_set = 1; }
        if (json_num(j, "wind_unit", &v) && v >= 0 && v < WIND_UNITS) { un.wind = (uint8_t)v; unit_set = 1; }
        if (json_num(j, "rain_unit", &v) && v >= 0 && v < RAIN_UNITS) { un.rain = (uint8_t)v; unit_set = 1; }
        if (unit_set) {
            lock();
            s_units = un;
            s_units_new = 1;
            unlock();
            store_save_units(&un);
        }
    }
    char watch[WATCH_TEXT];
    int watched = json_str(j, "watch", watch, sizeof watch);   // "" empties it
    light_cfg_t light;
    lock();
    light = s_light_cfg;
    unlock();
    const int lit = set_light(j, &light);
    if (json_num(j, "led_test", &v) && v) s_light_test = 1;   // nothing kept: the screen task shows it
    if (json_num(j, "touch", &v) && v && RADAR_HAS_TOUCH) s_align_ask = 1;   // TOUCH: the screen task starts the crosses
#if LCD_PROFILES
    if (json_num(j, "screen", &v) && v >= 0 && v < LCD_PROFILES) s_screen_set = (int)v;   // the screen's start-up, board.h LCD_PROFILES: on the CYD 0 v1, 1 v2, 2 v3
#endif
    lock();
    if (wifi && sec->ssid[0]) nets_put(&s_nets, sec->ssid, sec->pass);
    else if (wifi) nets_forget(&s_nets, s_sec.ssid);    // "ssid":"": the one in use goes, the next takes its place
    if (forget[0] && nets_forget(&s_nets, forget)) wifi = 1;
    if (wifi) nets_changed(sec);
    else if (keyed) {                                  // the key alone: the network stays as it is now
        char key[sizeof sec->key];                     // the key only on the stack, not all the secrets, and wiped
        memcpy(key, sec->key, sizeof key);
        *sec = s_sec;
        memcpy(sec->key, key, sizeof key);
        wipe(key, sizeof key);
    }
    if (wifi || keyed) s_sec = *sec;                   // the secrets only when the SET named them
    fr_cfg_t live = s_cfg;                             // the settings as they are now, the SET's fields on them
    set_cfg(j, &live, s_sec.key[0] != 0);
    const int moved = s_cfg.lat != live.lat || s_cfg.lon != live.lon;   // another home, not the same one said again
    if (moved) s_home_cc[0] = 0;                       // its country, geocode() asks
    s_cfg = live;
    c = live;                                          // for the log below
    s_cfg_new = 1;
    if (moved) sky_home(&s_sky, c.lat, c.lon);         // the same home again (the site's settings) leaves a followed sky be
    if (wifi) { s_sky.n = 0; s_sky.status = SKY_CONNECTING; s_wifi_try = now_ms(); }   // the demo planes go
    if (watched) {
        watch_set(&s_watch, watch);
        watch_text(&s_watch, watch, sizeof watch);   // as it is kept: capitals, each once
        s_watch_asked = 0;
    }
    if (lit) {
        light = s_light_cfg;                           // as they are now, the SET's on them
        set_light(j, &light);
        s_light_cfg = light;
        s_light_new = 1;
    }
    if (opted) {
        opt = s_opt;
        set_opt(j, &opt);
        s_opt = opt;
        s_opt_new = 1;
    }
    memset(nets, 0, sizeof *nets);                     // the list as it is now, taken under the lock: the screen's
    if (wifi) *nets = s_nets;                          // WiFi page may change it meanwhile on the other task
    unlock();
    if (wifi || keyed) store_save_secrets(sec);       // saved after the lock: the flash writes are slow
    store_save_cfg(&c);
    if (lit) store_save_light(&light);
    if (opted) store_save_opt(&opt);
    if (watched) {
        store_save_watch(watch);
        ESP_LOGI(TAG, "watch list from the site: %s", watch[0] ? watch : "none");
    }
    if (wifi) net_reconnect(nets);                     // the passwords in it and in sec: on_line wipes them
    ESP_LOGI(TAG, "settings from the site: network \"%s\", home %.4f %.4f, %s%s", sec->ssid, (double)c.lat, (double)c.lon,
             c.source == SRC_FR24 ? "FR24" : "free networks", sec->key[0] ? ", FR24 key stored" : "");
    printf("OWLOS OK\n");
    xTaskNotifyGive(s_fetch);
}

/* the screen's WiFi page: a network and the password typed for it, none typed for one it knows.
 * they go where the site's go, and the screen's copy of the password is wiped here */
static void wifi_from_screen(void)
{
    secrets_t sec;
    lock();
    sec = s_sec;
    const net_kept_t *kept = nets_find(&s_nets, s_ui.wifi_ssid);
    nets_put(&s_nets, s_ui.wifi_ssid, kept && !s_ui.wifi_pass[0] ? kept->pass : s_ui.wifi_pass);
    nets_changed(&sec);
    unlock();
    memset(s_ui.wifi_pass, 0, sizeof s_ui.wifi_pass);
    store_save_secrets(&sec);
    nets_t nets;
    lock();
    s_sec = sec;
    s_sky.n = 0;
    s_sky.status = SKY_CONNECTING;
    s_wifi_try = now_ms();
    nets = s_nets;                                     // under the lock: the site may change the list meanwhile
    unlock();
    net_reconnect(&nets);
    wipe(&nets, sizeof nets);                          // the passwords off the stack
    wipe(sec.pass, sizeof sec.pass);
    ESP_LOGI(TAG, "WiFi from the screen: network \"%s\"", sec.ssid);
    xTaskNotifyGive(s_fetch);
}

/* --- the screen --- */

typedef struct { uint8_t down; int16_t x, y, rx, ry; uint32_t t; } tsample_t;
static tsample_t s_ts[24];
static int       s_nts;
static uint32_t  s_ts_last;
static uint32_t  s_touch_us, s_send_us;   // reading the touch and handing strips over, for the 10 s log

static void touch_sample(int force);
#if DISP_JC8012
/* (chipguyhere) OWLOS SCROLLTEST on the console: the setup opened and dragged by a pretend finger, slowly
 * up, then quickly down, so the scrolling can be measured without anyone at the glass. the real touch is
 * ignored meanwhile */
volatile uint32_t g_scrolltest_at;
static uint32_t   s_st_passes, s_st_gap_max, s_st_last, s_st_moves;
static int        s_st_scroll_was = -1;
static void scrolltest(uint32_t now)
{
    const uint32_t at = g_scrolltest_at;
    if (!at) return;
    const uint32_t t = now - at;
    s_nts = 0;                                         // the glass is not listened to meanwhile
    if (t < 100) {
        if (s_ui.view != VIEW_SETUP) { s_ui.view = VIEW_SETUP; s_ui.setup_scroll = 0; ESP_LOGI(TAG, "scroll test: the setup"); }
        s_st_passes = s_st_gap_max = s_st_moves = 0;
        s_st_last = now;
        return;
    }
    int down = 0, y = 0;
    if (t >= 2500 && t < 3000) { down = 1; y = 260; }                                          // a finger resting,
    else if (t >= 3000 && t < 3800) { down = 1; y = 260 - (int)((t - 3000) * 12 / 800); }      // creeping (under the slop),
    else if (t >= 3800 && t < 5500) { down = 1; y = 248 - (int)((t - 3800) * 188 / 1700); }    // then up, slowly
    else if (t >= 7000 && t < 8000) { down = 1; y = 60 + (int)((t - 7000) * 200 / 1000); }    // down, quickly: 1 s
    if (down) {
        s_st_passes++;
        if (now - s_st_last > s_st_gap_max) s_st_gap_max = now - s_st_last;
        const int sc = s_ui.setup_scroll;
        if (sc != s_st_scroll_was) { s_st_moves++; s_st_scroll_was = sc; }
    }
    s_st_last = now;
    s_ts[s_nts++] = (tsample_t){ (uint8_t)down, (int16_t)(GFX_W / 2), (int16_t)y, 0, 0, now };
    if (t >= 9500) {
        g_scrolltest_at = 0;
        ESP_LOGI(TAG, "scroll test: done. %u ui passes with the finger down, %u of them with the list moved, the longest gap %u ms",
                 (unsigned)s_st_passes, (unsigned)s_st_moves, (unsigned)s_st_gap_max);
    }
}
#endif

#if RADAR_HAS_TOUCH
/* OWLOS TAP x y on the console: a finger on the glass at x, y (the screen's pixels, as ui_touch takes them) for
 * TAP_MS, then lifted, as the e-paper's OWLOS KEY: a test needs no one at the glass. the real touch is not
 * listened to meanwhile. OWLOS DRAG x0 y0 x1 y1: put down at x0 y0 a moment, drawn to x1 y1 in DRAG_MS, held
 * there a moment, lifted: the radar's rim, SKY's dome, a list */
#define TAP_MS  150u
#define DRAG_MS 900u
static void tap_said(uint32_t now)
{
    static uint32_t xy, to, from;
    if (s_tap_said) {
        to = s_tap_to;
        xy = s_tap_said;
        s_tap_said = 0;
        from = now ? now : 1u;
    }
    if (!from) return;
    const uint32_t t = now - from;
    int x = (int)(xy >> 16 & 0x7fffu), y = (int)(xy & 0xffffu);
    int down = t < TAP_MS;
    if (to) {                                          // still TAP_MS, moving DRAG_MS, still TAP_MS
        down = t < 2u * TAP_MS + DRAG_MS;
        const int f = t <= TAP_MS ? 0 : t >= TAP_MS + DRAG_MS ? (int)DRAG_MS : (int)(t - TAP_MS);
        x += ((int)(to >> 16 & 0x7fffu) - x) * f / (int)DRAG_MS;
        y += ((int)(to & 0xffffu) - y) * f / (int)DRAG_MS;
    }
    s_nts = 0;
    s_ts[s_nts++] = (tsample_t){ (uint8_t)down, (int16_t)x, (int16_t)y, 0, 0, now };
    if (!down) from = 0;
}
#endif

/* the first moments after power on the glass is not read at all, and a press it says from the start counts only
 * once it has lifted: a panel's chip asked while the screen's bus and the touch were still settling now and then
 * said a press that was not there (on the 3.5" a tap on the look's button: the look one on after a restart) */
#define TOUCH_DEAF_MS 1500u
static int s_touch_lifted;                             // the glass read lifted once after them: presses count from now on

static void touch_sample(int force)
{
    uint32_t now = now_ms();
    if (esp_timer_get_time() < (int64_t)TOUCH_DEAF_MS * 1000) return;   // since power on: now_ms() wraps every 49.7 days
    if (s_nts >= (int)(sizeof s_ts / sizeof s_ts[0]) || (!force && now - s_ts_last < 15u)) return;
    int rx = 0, ry = 0, x = 0, y = 0;
    uint32_t t0 = now_us();
    int down = tp_read(&rx, &ry);
    s_touch_us += now_us() - t0;
    if (!s_touch_lifted) {
        if (down) down = 0;                            // pressed since before it was listened to: not yet a finger's
        else s_touch_lifted = 1;
    }
    if (down) touch_apply(&s_ui.cal, rx, ry, &x, &y);
    s_ts[s_nts++] = (tsample_t){ (uint8_t)down, (int16_t)x, (int16_t)y, (int16_t)rx, (int16_t)ry, now };
    s_ts_last = now;
}

/* --- the second core draws half of every frame while this core draws the rest: every view and every
 * look, the strips only read what ui_frame set up. two ways:
 *   pairs: every other strip is its own, in a strip of its own, packed under this core's, and the two
 *          go out in one transfer (DMA buffers of two strips). the 3.5" and the boards with PSRAM.
 *          on the 3.5" its strip, its stack and the DMA buffers' second half are taken for the radar
 *          and the weather looks only: the square maps want the memory, and there the SPI is what a
 *          frame waits for anyway
 *   halves (DISP_HELPER_HALF): the lower half of this core's strip, in this core's own canvas, and
 *          the strip goes out as it always did. no strip and no DMA memory of its own, only its stack:
 *          the 2.8", which has no room for the pairs --- */
#if DISP_HELPER
#define HELPER_STACK 7168
static TaskHandle_t      s_helper;
static SemaphoreHandle_t s_help_go, s_help_done;
static canvas_t          s_help_cv;            // the strip it draws now, or the lower half of this core's
static volatile int      s_help_stop;
static uint32_t          s_help_wait_us;       // this core waiting for it, for the 10 s log
/* halves: the row a strip is cut at, this core's rows above it. a row a frame towards who waits less:
 * the second core shares its core with the WiFi and the fetch, and is slower by what they do */
static int               s_half_top = DISP_STRIP / 2;

static void helper_task(void *arg)
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_help_go, portMAX_DELAY);
        if (s_help_stop) break;
        ui_strip(&s_ui, &s_help_cv);                   // the strips only read what ui_frame set up
        if (!DISP_HELPER_HALF) disp_pack_under(&s_help_cv);   // into the transfer, under this core's strip
        xSemaphoreGive(s_help_done);
    }
    xSemaphoreGive(s_help_done);
    vTaskDelete(NULL);
}

// between frames: on when wanted and the memory is there (with room left for TLS), off otherwise
static void helper_set(int on)
{
    if (on == (s_helper != NULL)) return;
    // what it takes besides its stack: a strip of its own and the DMA buffers' second half. halves: none
    const size_t px = DISP_HELPER_HALF ? 0 : GFX_PW * DISP_STRIP * sizeof(uint32_t);
    const size_t dma = DISP_HELPER_HALF ? 0 : GFX_PW * DISP_STRIP * sizeof(uint16_t) * 2;
    if (!on) {
        s_help_stop = 1;
        xSemaphoreGive(s_help_go);
        xSemaphoreTake(s_help_done, portMAX_DELAY);   // out of its loop, it deletes itself
        s_helper = NULL;
        if (!DISP_HELPER_HALF) {
            heap_caps_free(s_help_cv.px);
            s_help_cv.px = NULL;
            disp_rows(DISP_STRIP);
        }
        ESP_LOGI(TAG, "the second core stops drawing, heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
        return;
    }
    if (heap_caps_get_free_size(MALLOC_CAP_8BIT) < px + dma + HELPER_STACK + 48 * 1024) return;
    /* the memory there in all, but not in pieces this big: not tried. it was tried every frame, its strip taken and
     * given back and the screen's own strips let go for the doubled ones, and meanwhile TLS took the room and even
     * single strips failed (the 2026-11-27 review). and after a try that failed, 10 s before the next */
    static uint32_t failed;
    if (failed && now_ms() - failed < 10000u) return;
    if (!DISP_HELPER_HALF && (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < px ||
                              heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL) < dma / 2)) {
        failed = now_ms() | 1u;
        return;
    }
    if (!s_help_go) {
        s_help_go = xSemaphoreCreateBinary();
        s_help_done = xSemaphoreCreateBinary();
    }
    if (!DISP_HELPER_HALF) {
        s_help_cv = (canvas_t){ heap_caps_malloc(px, MALLOC_CAP_INTERNAL), 0, DISP_STRIP, 1, 0, 0, 0 };
        if (!s_help_cv.px) {
            failed = now_ms() | 1u;
            return;
        }
    }
    s_help_stop = 0;
    if ((!DISP_HELPER_HALF && !disp_rows(2 * DISP_STRIP)) ||
        xTaskCreatePinnedToCore(helper_task, "strips", HELPER_STACK, NULL, 4, &s_helper, 0) != pdPASS) {
        s_helper = NULL;
        if (!DISP_HELPER_HALF) {
            disp_rows(DISP_STRIP);
            heap_caps_free(s_help_cv.px);
            s_help_cv.px = NULL;
        }
        failed = now_ms() | 1u;
        return;
    }
    failed = 0;
    ESP_LOGI(TAG, "the second core draws %s, heap %u", DISP_HELPER_HALF ? "the lower half of every strip" : "every other strip",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
}
#endif

#if LCD_PROFILES
/* the 2.8" CYD's screen revision (board.h): BOOT in the first seconds, or the site. saved first: on the boards
 * with the moving layer on the RGB bus a new colour order is a restart (lcd_wave7.c disp_profile) */
static void pick_screen(int screen, uint32_t now, const char *by)
{
    store_save_screen(screen);
    s_screen = screen;
#if DISP_RGB_LAYER
    /* these boards start again in the other colours (disp_profile): the page told first. the GET it sent after its
     * SET was answered before the restart, with the old colours, and the page kept them pressed (the review of
     * 2026-12-02). said whether a page shows the radar or not: one may be on the cable all the same */
    say_cfg();
#endif
    disp_profile(screen);
#if RADAR_HAS_BUTTON
    ui_screen_name = disp_profile_name();
#endif
    snprintf(s_ui.toast, sizeof s_ui.toast, "SCREEN %s", disp_profile_name());
    s_ui.toast_until = now + 3000u;
    ESP_LOGI(TAG, "%s: the screen is now %s, saved", by, disp_profile_name());
}
#endif

/* the screen turned 180 degrees, from its setup page or from the site. the touch alignment
 * turns with it, so it needs no new crosses */
static void screen_flip(int on)
{
#if DISP_LCD_SPI || DISP_LCD_RGB || DISP_LCD_DSI || DISP_ILI9486 || DISP_ST77922 || DISP_NV3041A || DISP_S3_LAYER || DISP_JC8012
    disp_flip(on);
#endif
#if RADAR_TOUCH_CAL
    touch_cal_t *c = &s_ui.cal;
    c->a = -c->a; c->b = -c->b; c->c = (float)(GFX_W - 1) - c->c;
    c->d = -c->d; c->e = -c->e; c->f = (float)(GFX_H - 1) - c->f;
    store_save_cal(c);
#endif
    (void)on;
}

#if RADAR_OVERLAY
/* --- the boards with the moving layer (config.h RADAR_OVERLAY, chipguyhere) ---
 * the first core: a pass of the ui loop is a panel frame. it makes the moving layer for the frame
 * that starts next, and hands the background a copy of the ui's state when the background is ready
 * for another frame.
 * the second core: the panel's fill (the library's task, top priority), and under it the background,
 * drawn strip by strip from that copy into the frame that does not show, flipped in when whole. it
 * gets whatever time the fill leaves. a copy and not the ui's own state: the two cores draw at once */
#include "freertos/idf_additions.h"
#define TOP_ROWS 16                                    // the moving layer's band: 64 KB of RAM at 1024 wide. fewer bands, less of each plane done again a band
static canvas_t     s_top;                             // kept at 0 between uses (ovl.c)
static uint32_t    *s_bg_px;                           // the background's strip, DISP_STRIP rows
static ui_t        *s_ui_bg;                           // the state the background is drawn from, in the PSRAM
static TaskHandle_t s_bg_task;
static volatile uint32_t s_bg_gen;                     // (chipguyhere) frames the background task has drawn
static volatile int s_bg_busy;                         // from the copy till the frame is drawn
static volatile uint32_t s_bg_frames, s_bg_us;
static volatile int s_bg_view = -1;                    // the page the last whole background was drawn for
static int          s_view_up = -1;                    // and the page of the one on the screen now
static uint32_t     s_top_us;

#if DISP_JC8012
/* (chipguyhere) a background frame takes ~2 s here (the CPU's turn, paced to the panel), and a page, or a
 * button on the radar pressed or let go, waited for the one under way to finish: SET took seconds. so the ui
 * can give it up: s_bg_cancel = s_bg_kick, seen between strips and every 16 columns of a turn
 * (disp_bg_stop_fn). a frame given up is not shown; the frame not showing holds a part of it */
static volatile uint32_t s_bg_kick, s_bg_cancel;      // which frame was asked for; which is to be given up
static uint32_t s_bg_cancels;                          // for the 10 s log
static int  bg_cancelled(void) { return s_bg_cancel == s_bg_kick; }
static void bg_cancel(void) { if (s_bg_busy && s_bg_task) { s_bg_cancel = s_bg_kick; s_bg_cancels++; } }
void disp_bg_stop_fn(int (*fn)(void));                 // lcd_jc8012.c
#endif

static void bg_task(void *arg)
{
    (void)arg;
    canvas_t cv = { s_bg_px, 0, DISP_STRIP, 0, UI_LAYER_BG, 0, 0 };
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const int64_t t0 = esp_timer_get_time();
        busy_on(BUSY_BG);
        disp_bg_begin();
        for (int y = 0; y < GFX_PH; y += DISP_STRIP) {
#if DISP_JC8012
            if (bg_cancelled()) break;
#endif
            cv.y0 = y;
            cv.h = y + DISP_STRIP <= GFX_PH ? DISP_STRIP : GFX_PH - y;
            ui_strip(s_ui_bg, &cv);
            disp_strip(&cv);
        }
        busy_off(BUSY_BG);
#if DISP_JC8012
        if (bg_cancelled()) {                          // given up: not shown, and what the frame not showing holds is not known
            s_bg_gen++;
            s_bg_busy = 0;
            vTaskDelay(1);
            continue;
        }
#endif
        disp_frame_end();                              // up from the next panel frame on
        s_bg_gen++;                                    // the pages' band sums no longer say what the frames hold
        s_bg_view = s_ui_bg->view;
        s_bg_us += (uint32_t)(esp_timer_get_time() - t0);
        s_bg_frames++;
        s_bg_busy = 0;
        vTaskDelay(1);                                 // the idle task of this core gets its turn: the watchdog looks for it
    }
}

/* the screen comes up before the WiFi, from a short task on the second core: the bounce buffers
 * and the strips want internal RAM in one piece, which the WiFi and the tasks leave in bits, and the
 * library's fill task stays on the core it was started from */
static SemaphoreHandle_t s_early_done;

static void early_task(void *arg)
{
    (void)arg;
#if LCD_PROFILES
    {   // the colour order the panel starts in, as the ui task picks it later: the 5" CrowPanels' panel starts once
        static const int ORDER[LCD_PROFILES] = LCD_ORDER;
        int screen = store_load_screen();
        if (screen < 0 || screen >= LCD_PROFILES) screen = ORDER[0];
        disp_profile(screen);
    }
#endif
    disp_flip(s_cfg.flip);
    disp_init();
    s_top = (canvas_t){ heap_caps_calloc(GFX_PW * TOP_ROWS, sizeof(uint32_t), MALLOC_CAP_INTERNAL), 0, TOP_ROWS, 0, UI_LAYER_TOP, 0, 0 };
    if (!s_top.px)                                     // (chipguyhere) the JC8012: its RAM may have no 80 KB in one piece; slower, but there
        s_top.px = heap_caps_calloc(GFX_PW * TOP_ROWS, sizeof(uint32_t), MALLOC_CAP_SPIRAM);
    s_bg_px = heap_caps_malloc(GFX_PW * DISP_STRIP * sizeof(uint32_t), MALLOC_CAP_INTERNAL);
    if (!s_bg_px)                                      // the JC8012 (chipguyhere): its fill's buffers leave no 40 KB in one piece;
        s_bg_px = heap_caps_malloc(GFX_PW * DISP_STRIP * sizeof(uint32_t), MALLOC_CAP_SPIRAM);   // the background has no deadline
    s_ui_bg = heap_caps_malloc(sizeof(ui_t), MALLOC_CAP_SPIRAM);
#if RADAR_TUBE
    tube_begin(s_top.px, GFX_PW * TOP_ROWS * sizeof(uint32_t), s_bg_px, GFX_PW * DISP_STRIP * sizeof(uint32_t));   // both its own while it is up
#endif
    xSemaphoreGive(s_early_done);
    vTaskDelete(NULL);
}

static void screen_early(void)
{
    s_early_done = xSemaphoreCreateBinary();
    xTaskCreatePinnedToCore(early_task, "screen", 6144, NULL, 5, NULL, portNUM_PROCESSORS > 1 ? 1 : 0);
    xSemaphoreTake(s_early_done, portMAX_DELAY);
    /* its stack in the PSRAM: the internal RAM has none to spare, and nothing here runs with the cache off */
#if DISP_JC8012
    disp_bg_stop_fn(bg_cancelled);
#endif
    if (s_bg_px && s_ui_bg &&
        xTaskCreatePinnedToCoreWithCaps(bg_task, "background", 8192, NULL, 1, &s_bg_task, 1, MALLOC_CAP_SPIRAM) != pdPASS)
        s_bg_task = NULL;
    ESP_LOGI(TAG, "screen up before the WiFi: RAM %u free, %u in one piece, background %s, ui_t %u bytes, layer band in %s, strip in %s",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             s_bg_task ? "on the second core" : "NOT THERE", (unsigned)sizeof(ui_t),
             esp_ptr_internal(s_top.px) ? "RAM" : "PSRAM", esp_ptr_internal(s_bg_px) ? "RAM" : "PSRAM");
}

/* the planes move a pixel or a few at a time: their layer is made again at most this often. the sweep
 * is not in it, the fill turns that every panel frame. a pass between makes nothing and leaves the core
 * to the touch, the network and the pages */
#ifndef OVL_LAYER_MS
#define OVL_LAYER_MS 100
#endif
/* the big desk's planes fly over a picture, the near ones several pixels a second: there their layer is made again
 * at most this often. at OVL_LAYER_MS the 7"'s came under 6 times a second, and the planes went in steps (2026-12-23) */
#ifndef OVL_DESK_LAYER_MS
#define OVL_DESK_LAYER_MS 50
#endif
static uint32_t s_layer_at;
static uint32_t s_page_at;                             // when a page was last drawn here, or looked at and left
static uint32_t s_page_drawn;                          // when one was last drawn
static uint32_t s_page_passes, s_page_skips, s_sig_off;    // for the 10 s log
static ui_t    *s_sig[2];                              // the ui's state at the last draw and now, without the clock

/* has anything a page shows changed since it was last drawn? the clock is cut to the cursor's blink */
static int page_changed(void)
{
#if UI_DESK
    /* the desk, SKY and WIFI SCAN live by the clock (a dash on its way, the stars twinkling, the columns rising):
     * drawn again each look, and only the bands that came out different are sent */
    if (s_ui.view == VIEW_DESK || s_ui.view == VIEW_SKY || s_ui.view == VIEW_AIR) return 1;
#endif
#if !DISP_JC8012
    if (s_ui.view == VIEW_CAL || ui_set_live(&s_ui)) {     // and ALIGN's ring, the beam in SET's window
        if (s_sig[0]) s_sig[0]->now = UINT32_MAX;      // no other page is the one drawn before it
        return 1;
    }
#endif
    for (int i = 0; i < 2; i++)
        if (!s_sig[i] && !(s_sig[i] = heap_caps_calloc(1, sizeof(ui_t), MALLOC_CAP_SPIRAM))) return 1;
    ui_t *n = s_sig[1];
    memcpy(n, &s_ui, sizeof(ui_t));
    n->now = (s_ui.now / 500u) & 1u;
    n->beam = 0;
    memset(n->prof, 0, sizeof n->prof);
    memset(n->spot, 0, sizeof n->spot);                // where the radar draws the planes: made every pass, no page shows it
    memset(n->order, 0, sizeof n->order);
    n->n_order = 0;
    n->turn_at = 0;                                    // the looks' turn, counted from now on any page
#if !DISP_JC8012
    /* a page is drawn whole here, 0.4 s on the 7": only what it shows counts. the cursor is the keyboard's alone, the
     * time is in minutes, and the desk's own (its dashes, the owl's eyes) is on none of the pages */
    if (s_ui.view != VIEW_KEYS) n->now = 0;
    n->net.utc = s_ui.net.utc / 60u;
    memset(&n->desk, 0, sizeof n->desk);
    n->desk.ret = s_ui.desk.ret;
    memset(&n->big, 0, sizeof n->big);                 // the desk's and the radar's own, the sun's way with each second:
    memcpy(n->big.clock, s_ui.big.clock, sizeof n->big.clock);     // a page shows the time of it, no more
    n->alarm_lit = 0;                                  // the side's lamp
    if (!ui_set_owl(&s_ui)) n->alarm = 0;              // blinks with a plane near
#endif
    const uint8_t *a = (const uint8_t *)s_sig[0], *b = (const uint8_t *)n;
    if (!memcmp(a, b, sizeof(ui_t))) return 0;
    size_t i = 0;
    while (a[i] == b[i]) i++;
    s_sig_off = (uint32_t)i;                           // the first byte that changed, for the log: what keeps changing
    s_sig[1] = s_sig[0];
    s_sig[0] = n;
    return 1;
}

#if RADAR_TUBE
/* its two copies given back, 55 KB: the tube's apps want all but some 30 KB. kept for good, one look at SET and no app opened
 * till a restart (2026-12-28). the next page makes them again */
static void page_sig_give(void)
{
    for (int i = 0; i < 2; i++) {
        free(s_sig[i]);
        s_sig[i] = NULL;
    }
}
#endif

#if !DISP_JC8012
/* is the page to be drawn? what it shows has changed, a finger went down or up, or another page is on the glass. and
 * every two seconds, for what is not in the ui's state (the desk's picture under it). it was drawn over and over: SET
 * took 94% of this core on the 7", and a tap waited for the picture under way, then for its own */
static int page_due(uint32_t now, int poked)
{
    const int changed = page_changed();                // looked at each time: it keeps what the page is drawn from
    s_page_passes++;
    if (changed || poked || s_bg_view != s_ui.view || now - s_page_drawn >= 2000u) return 1;
    s_page_skips++;
    s_page_at = now;
    return 0;
}
#endif
#if DISP_JC8012
/* (chipguyhere) a page (settings, keyboard, lists) is drawn only when the ui's state has changed, and
 * only the 16-row bands that came out different are sent, into the frame that is showing (nothing moves on
 * a page, so no second frame to keep). a band costs a turn (~24 ms at 80 rows on the CPU, measured). the
 * first pass of a page is drawn whole into the frame not showing and flipped in */
void disp_page_begin(void);                            // lcd_jc8012.c: draw into the frame showing
void disp_page_turn(const canvas_t *cv);               // a band into it
void disp_page_flush(void);                            // the frame's cache synced, once after the bands
uint32_t disp_frames_now(void);                       // TEMP: panel frames so far (lcd_jc8012.c)
int  disp_twin(void);                                  // lcd_jc8012.c: the two frames hold the same picture
void disp_twin_set(int on);
void disp_twin_copy(void);                             // the hidden frame made the showing one
void disp_page_rect(const canvas_t *cv, int x0, int x1, int sync);   // a strip's columns x0 .. x1 - 1 only
/* changed bands kept in the PSRAM till all of a change is drawn, then turned one after another and the cache
 * written back once: turned as each was drawn, a full-width stripe (a pressed button's row) took tens of ms,
 * and the panel showed the button half new for a few frames */
enum { STAGE_BANDS = 25 };
static uint32_t *s_stage;
static int16_t   s_stage_y[STAGE_BANDS], s_stage_h[STAGE_BANDS], s_stage_x0[STAGE_BANDS], s_stage_x1[STAGE_BANDS];
static ui_t    *s_prev_ui;                             // the ui as the page showing was drawn from (ui_dirty_rects)
static uint32_t s_rects;                               // rectangles sent, for the 10 s log
static uint32_t s_touch_edge_at;                       // when a finger last went down or up (its sample's time)
static uint32_t s_lat_n, s_lat_sum, s_lat_max, s_lat_wait; // from that to the page on the glass, for the 10 s log
#define PAGE_BANDS ((GFX_PH + TOP_ROWS - 1) / TOP_ROWS)
static uint32_t s_band_sum[PAGE_BANDS];                // each band as the frame showing has it
static uint32_t s_band_gen = UINT32_MAX;
static int      s_page_view = -1, s_page_down = -1;
static uint32_t s_page_sent;                           // for the 10 s log

static uint32_t band_sum(const uint32_t *p, size_t n)
{
    uint32_t a = 0x9E3779B9u, b = 0;
    for (size_t i = 0; i < n; i += 2) {
        a = (a ^ p[i]) * 0x01000193u;
        b = (b + p[i + 1]) ^ (b >> 7);
    }
    return a ^ (b * 0x85EBCA6Bu);
}

/* (chipguyhere) a page that scrolls (lcd_jc8012.c: disp_scroll_*). while it is at rest its list is drawn
 * beforehand, its whole height, a viewport's height a pass, into a PSRAM buffer the fill gathers from; while
 * a finger drags it the fill does the scrolling and nothing here is drawn; when the finger lifts the page is
 * drawn at rest there and the gather stops with the panel frame that shows it */
uint16_t *disp_scroll_prepare(int gy0, int gy1, int hc, int bx0, int bx1);
void disp_scroll_put(const canvas_t *cv, int yc);
void disp_scroll_done(void);
void disp_scroll_to(int S);
void disp_scroll_stop_at_flip(void);
int  disp_scroll_on(void);
void disp_scroll_stats(uint32_t *n, uint32_t *late);
int  disp_copier_ok(void);
static uint32_t    s_sc_starts, s_sc_unready;
static ui_t       *s_sc_key[2], *s_sc_work;             // what the list was drawn from / is now; a copy to draw it from
static int         s_sc_valid, s_sc_stale, s_sc_step = -1, s_sc_view = -1, s_sc_stopping;
static ui_scroll_t s_sc_geo;
static uint32_t    s_sc_renders, s_sc_render_us, s_sc_drags;

// the ui without the clock and the finger: what a page shows apart from where a finger is and what it presses
static void strip_touch(ui_t *k)
{
    k->now = 0; k->beam = 0;
    memset(k->prof, 0, sizeof k->prof);
    memset(k->spot, 0, sizeof k->spot);
    k->t_down = k->t_x0 = k->t_y0 = k->t_x = k->t_y = k->t_moved = k->t_long = k->t_ns = 0;
    k->t_hit = k->t_reps = k->t_rpt = k->t_scroll0 = k->t_turn = 0;
    k->t_since = k->t_rep = 0;
    k->t_panel = 0;
    k->t_a0 = k->t_r0 = k->t_up0 = k->t_range0 = 0;
    k->fling = k->t_caught = 0;                        // the momentum (ui.c): where the list is, not what it shows
    k->fl_y = 0; k->fl_at = 0; k->fl_v = k->fl_pos = 0;
    memset(k->t_sx, 0, sizeof k->t_sx);
    memset(k->t_sy, 0, sizeof k->t_sy);
}

// the ui as the list looks: without the clock, the finger, the scroll, a toast
static void sc_strip(ui_t *k)
{
    strip_touch(k);
    k->list_scroll = k->wifi_scroll = k->setup_scroll = 0;
    k->toast_until = 0;
    memset(k->toast, 0, sizeof k->toast);
    k->menu_until = 0;
}

static int sc_key_changed(void)
{
    for (int i = 0; i < 2; i++)
        if (!s_sc_key[i] && !(s_sc_key[i] = heap_caps_calloc(1, sizeof(ui_t), MALLOC_CAP_SPIRAM))) return 1;
    memcpy(s_sc_key[1], &s_ui, sizeof(ui_t));
    sc_strip(s_sc_key[1]);
    if (!memcmp(s_sc_key[0], s_sc_key[1], sizeof(ui_t))) return 0;
    ui_t *t = s_sc_key[0]; s_sc_key[0] = s_sc_key[1]; s_sc_key[1] = t;
    return 1;
}

// a viewport's height of the list; when it is whole, the fill may use it
static void sc_render_step(void)
{
    const int64_t t0 = esp_timer_get_time();
    const ui_scroll_t *g = &s_sc_geo;
    const int gy0 = GFX_Z(g->y0), gy1 = GFX_Z(g->y1), h = gy1 - gy0;
    const int maxe = (g->max + 1) & ~1, hc = GFX_Z(maxe) + h;
    const int step = (g->y1 - g->y0) & ~1;             // even: 5/2 of it is a whole number of glass rows
    if (!s_sc_work && !(s_sc_work = heap_caps_malloc(sizeof(ui_t), MALLOC_CAP_SPIRAM))) { s_sc_step = -1; return; }
    if (s_sc_step == 0) {
        const int bx0 = g->bx1 > g->bx0 ? GFX_Z(g->bx0) - 1 : 0, bx1 = g->bx1 > g->bx0 ? GFX_Z(g->bx1) + 2 : 0;
        if (!disp_scroll_prepare(gy0, gy1, hc, bx0, bx1)) { s_sc_step = -1; return; }
    }
    memcpy(s_sc_work, &s_ui, sizeof(ui_t));
    const uint32_t now = s_sc_work->now;
    sc_strip(s_sc_work);
    s_sc_work->now = now;
    ui_scrolled(s_sc_work, s_sc_step);
    canvas_t sub = { s_top.px, 0, TOP_ROWS, 0, UI_LAYER_BG, 0, 0 };
    for (int y = gy0 / TOP_ROWS * TOP_ROWS; y < gy1; y += TOP_ROWS) {
        sub.y0 = y;
        sub.h = y + TOP_ROWS <= GFX_PH ? TOP_ROWS : GFX_PH - y;
        ui_strip(s_sc_work, &sub);
        disp_scroll_put(&sub, GFX_Z(s_sc_step));
        touch_sample(0);
    }
    memset(s_top.px, 0, GFX_PW * TOP_ROWS * sizeof(uint32_t));
    s_sc_render_us += (uint32_t)(esp_timer_get_time() - t0);
    if (GFX_Z(s_sc_step) + h >= hc) {
        disp_scroll_done();
        s_sc_valid = 1;
        s_sc_step = -1;
        s_sc_renders++;
    } else {
        s_sc_step += step;
    }
}

static int  s_ring_in;                                 // the ring under the finger is in the list (sc_ring, below)
static void sc_ring(int on);

// 1: the page is being scrolled by the fill, not drawn here
static int sc_tick(void)
{
    ui_scroll_t g;
    const int can = ui_scroll_info(&s_ui, &g);
    const int drag = (s_ui.t_down && s_ui.t_moved) || s_ui.fling;   // coasting after the lift: still the fill's
    if (disp_scroll_on()) {
        if (can && drag && s_ui.view == s_sc_view && !s_sc_stopping) {
            disp_scroll_to(GFX_Z(g.scroll));
            return 1;
        }
        if (!s_sc_stopping) {                          // let go: the page drawn at rest there, the gather stops with it
            ESP_LOGI(TAG, "scrolling stops: %s", !can ? "the page no longer scrolls" : !drag ? (s_ui.t_down ? "the finger stopped counting as a drag" : "the finger lifted, or the list came to rest")
                                              : "another page");
            s_sc_stopping = 1;
            disp_scroll_stop_at_flip();
            s_page_view = -1;                          // drawn whole into the frame not showing, and flipped in
        }
        return 0;
    }
    s_sc_stopping = 0;
    if (s_ring_in) sc_ring(0);                         // the gather is off: the list as it was, for the next drag
    if (!can) { s_sc_valid = 0; s_sc_step = -1; s_ring_in = 0; return 0; }
    /* another page, or the list another length: what is drawn is no use. only what it says changed (the
     * setup shows the network's state, the plane list its planes): still usable for a drag, drawn again over
     * itself between drags; the page is drawn at rest anyway when the finger lifts */
    if (s_sc_view != s_ui.view || memcmp(&g.y0, &s_sc_geo.y0, sizeof(int) * 2) || g.max != s_sc_geo.max) {
        s_sc_valid = 0;
        s_sc_stale = 1;
        s_sc_step = -1;
        sc_key_changed();
    } else if (sc_key_changed()) {
        s_sc_stale = 1;
        if (s_sc_step > 0) s_sc_step = 0;              // a drawing under way: from the top again
    }
    if (s_sc_valid && drag) {
        if (s_sc_step >= 0) s_sc_step = -1;            // a drawing under way stops (the list is at worst partly new)
        if (s_ui.t_down) sc_ring(1);                   // the ring under the finger, into the list (coasting: none)
        disp_scroll_to(GFX_Z(g.scroll));
        s_sc_drags++;
        s_sc_starts++;
        return 1;
    }
    if (drag) s_sc_unready++;                          // a drag, the list not drawn yet: the page is drawn as before
    if ((!s_sc_valid || s_sc_stale) && !s_ui.t_down) { // at rest: a piece of the list a pass
        if (s_sc_step < 0) { s_sc_step = 0; s_sc_geo = g; s_sc_view = s_ui.view; s_sc_stale = 0; }
        sc_render_step();
    }
    return 0;
}

/* (chipguyhere) any page: when only the finger changed (where it is, what it presses), the rectangles that
 * shows in: a stripe across the page where it came down (a pressed row, button or tab lights there) and the
 * ring under it, before and after. -1: something else changed too (a value, a tab, a toast), all of it */
static ui_t *s_tr[2];
static int touch_rects(const ui_t *a, const ui_t *b, ui_rect_t *r, int max)
{
    if (max < 4) return -1;
    for (int i = 0; i < 2; i++)
        if (!s_tr[i] && !(s_tr[i] = heap_caps_malloc(sizeof(ui_t), MALLOC_CAP_SPIRAM))) return -1;
    if (ui_until(a->toast_until, a->now) != ui_until(b->toast_until, b->now)) return -1;
    memcpy(s_tr[0], a, sizeof(ui_t));
    memcpy(s_tr[1], b, sizeof(ui_t));
    strip_touch(s_tr[0]);
    strip_touch(s_tr[1]);
    if (memcmp(s_tr[0], s_tr[1], sizeof(ui_t))) return -1;
    int n = 0;
    const int pa = a->t_down && !a->t_moved, pb = b->t_down && !b->t_moved;
    if (pa != pb || (pa && (a->t_hit != b->t_hit || a->t_y0 != b->t_y0))) {   // what is pressed: lit or not
        if (pa) r[n++] = (ui_rect_t){ 0, (int16_t)(a->t_y0 - 24), (int16_t)GFX_W, (int16_t)(a->t_y0 + 24) };
        if (pb) r[n++] = (ui_rect_t){ 0, (int16_t)(b->t_y0 - 24), (int16_t)GFX_W, (int16_t)(b->t_y0 + 24) };
    }
    if (a->t_down != b->t_down || (b->t_down && (a->t_x != b->t_x || a->t_y != b->t_y))) {   // the ring under the finger
        if (a->t_down) r[n++] = (ui_rect_t){ (int16_t)(a->t_x - 12), (int16_t)(a->t_y - 12), (int16_t)(a->t_x + 13), (int16_t)(a->t_y + 13) };
        if (b->t_down) r[n++] = (ui_rect_t){ (int16_t)(b->t_x - 12), (int16_t)(b->t_y - 12), (int16_t)(b->t_x + 13), (int16_t)(b->t_y + 13) };
    }
    return n;
}

/* (chipguyhere) the ring under the finger, while the fill scrolls the page: drawn into the list where the
 * finger came down (what is under a dragging finger stays under it, so the ring goes with it), and taken
 * out again before the list is used for anything else. on: 1 draw it, 0 the list as it was */
static int s_ring_x, s_ring_y, s_ring_s;
static void sc_ring(int on)
{
    if (!s_sc_valid || !s_sc_work || on == s_ring_in) return;
    if (on) {                                          // where the finger is now, and the page's scroll then (even:
        ui_scroll_t now_g;                             // the list was drawn at even scrolls, 5/2 of them whole rows)
        s_ring_x = s_ui.t_x;
        s_ring_y = s_ui.t_y;
        s_ring_s = ui_scroll_info(&s_ui, &now_g) ? now_g.scroll & ~1 : 0;
    }
    const ui_scroll_t *g = &s_sc_geo;
    const int gy0 = GFX_Z(g->y0), gy1 = GFX_Z(g->y1);
    int a = GFX_Z(s_ring_y - 13), b = GFX_Z(s_ring_y + 14);
    if (a < gy0) a = gy0;
    if (b > gy1) b = gy1;
    s_ring_in = on;
    if (a >= b) return;
    memcpy(s_sc_work, &s_ui, sizeof(ui_t));
    const uint32_t now = s_sc_work->now;
    sc_strip(s_sc_work);                               // the list as drawn beforehand
    s_sc_work->now = now;
    if (on) { s_sc_work->t_down = s_sc_work->t_moved = 1; s_sc_work->t_x = s_ring_x; s_sc_work->t_y = s_ring_y; }
    ui_scrolled(s_sc_work, s_ring_s);
    canvas_t sub = { s_top.px, 0, TOP_ROWS, 0, UI_LAYER_BG, 0, 0 };
    for (int y = a / TOP_ROWS * TOP_ROWS; y < b; y += TOP_ROWS) {
        sub.y0 = y;
        sub.h = y + TOP_ROWS <= GFX_PH ? TOP_ROWS : GFX_PH - y;
        ui_strip(s_sc_work, &sub);
        const int r0 = y > a ? y : a, r1 = y + sub.h < b ? y + sub.h : b;
        const canvas_t part = { sub.px + (size_t)(r0 - y) * GFX_PW, r0, r1 - r0, 0, UI_LAYER_BG, 0, 0 };
        disp_scroll_put(&part, GFX_Z(s_ring_s));
    }
    memset(s_top.px, 0, GFX_PW * TOP_ROWS * sizeof(uint32_t));
    disp_scroll_done();
}

static int s_replay, s_replay_view;                    // (chipguyhere) staged bands flipped in, still to go into the other frame; their page
static void stage_turn(int nst)
{
    for (int i = 0; i < nst; i++) {
        const canvas_t st = { s_stage + (size_t)i * GFX_PW * TOP_ROWS, s_stage_y[i], s_stage_h[i], 0, UI_LAYER_BG, 0, 0 };
        disp_page_rect(&st, s_stage_x0[i], s_stage_x1[i], 0);
    }
    if (nst) disp_page_flush();
}
/* the change last flipped in, into the frame that showed before it: the two alike again. on the radar the
 * background draws that frame whole anyway: not needed there. 0 done or nothing to do */
static int rects_replay(void)
{
    if (!s_replay) return 0;
    if (!disp_bg_ready()) return 1;                    // the flip is not up yet
    if (s_ui.view != VIEW_MAIN && s_ui.view == s_replay_view) {   // (another page: drawn whole anyway)
        disp_bg_begin();
        stage_turn(s_replay);
        disp_twin_set(1);
    }
    s_replay = 0;
    return 0;
}

/* the rectangles rc (layout pixels) of the ui as it is now, into the frame showing: each one's bands drawn and
 * kept in the PSRAM, then all of them turned at once and the cache written back once. 0: more than the stage
 * holds, nothing sent (the caller draws it whole) */
static int rects_to_glass(const ui_rect_t *rc, int nrc)
{
    if (rects_replay()) return 0;                      // the last change is not in both frames yet
    if (!s_stage) s_stage = heap_caps_malloc((size_t)STAGE_BANDS * GFX_PW * TOP_ROWS * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
    if (!s_stage) return 0;
    int nst = 0;
    canvas_t sub = { s_top.px, 0, TOP_ROWS, 0, UI_LAYER_BG, 0, 0 };
    for (int i = 0; i < nrc && nst >= 0; i++) {
        int gx0 = GFX_Z(rc[i].x0) - 2, gx1 = GFX_Z(rc[i].x1) + 3, gy0 = GFX_Z(rc[i].y0) - 2, gy1 = GFX_Z(rc[i].y1) + 3;
        if (gx0 < 0) gx0 = 0;
        if (gy0 < 0) gy0 = 0;
        if (gx1 > GFX_PW) gx1 = GFX_PW;
        if (gy1 > GFX_PH) gy1 = GFX_PH;
        for (int y = gy0; y < gy1; y += TOP_ROWS) {
            if (nst >= STAGE_BANDS) { nst = -1; break; }   // more than fits: the whole page instead
            sub.y0 = y;
            sub.h = y + TOP_ROWS <= gy1 ? TOP_ROWS : gy1 - y;
            ui_strip(&s_ui, &sub);
            memcpy(s_stage + (size_t)nst * GFX_PW * TOP_ROWS, sub.px, (size_t)GFX_PW * sub.h * sizeof(uint32_t));
            s_stage_y[nst] = (int16_t)sub.y0;
            s_stage_h[nst] = (int16_t)sub.h;
            s_stage_x0[nst] = (int16_t)gx0;
            s_stage_x1[nst] = (int16_t)gx1;
            nst++;
            touch_sample(0);
        }
        s_rects++;
    }
    memset(s_top.px, 0, GFX_PW * TOP_ROWS * sizeof(uint32_t));
    if (nst < 0) return 0;
    /* (chipguyhere, 2026-11-14) into the frame that does not show, flipped in whole at a panel frame's start,
     * and drawn into the other one after (rects_replay). into the frame showing it took 20-48 ms and the glass
     * showed the button half done, in the cache's order */
    const int64_t ts = esp_timer_get_time();
    const uint32_t f0 = disp_frames_now();
    const int copied = !disp_twin();
    if (copied) disp_twin_copy();                      // the hidden frame as the glass shows it, first
    const int64_t tc = esp_timer_get_time();
    disp_bg_begin();
    stage_turn(nst);
    disp_twin_set(0);                                  // they differ till the replay
    disp_frame_end();                                  // up from the next panel frame's start
    s_replay = nst;
    s_replay_view = s_ui.view;
    const int64_t te = esp_timer_get_time();
    s_send_us += (uint32_t)(te - ts);
    ESP_LOGI(TAG, "TEMP rects to the hidden frame: %d bands, %s%u us drawn, %u panel frames meanwhile",
             nst, copied ? "copied first, " : "", (unsigned)(te - tc), (unsigned)(disp_frames_now() - f0));
    return 1;
}

static void page_draw(uint32_t now, int poked)
{
    int fresh = s_band_gen != s_bg_gen || s_page_view != s_ui.view;   // what the frame holds is not known
    s_page_passes++;
    if (!page_changed() && !fresh && !poked && now - s_page_drawn < 1000u) {
        s_page_skips++;
        s_page_at = now;                               // the next look in 30 ms
        return;
    }
    s_bg_busy = 1;                                     // the background task keeps off meanwhile
    s_page_down = s_ui.t_down;
    const int64_t t0 = esp_timer_get_time();
    if (!s_prev_ui) s_prev_ui = heap_caps_malloc(sizeof(ui_t), MALLOC_CAP_SPIRAM);
    /* the ui says which rectangles changed (the keyboard does): only their rows are drawn, only their
     * columns turned into the frame showing, only the panel rows they cover written back */
    ui_rect_t rc[8];
    int nrc = !fresh && s_prev_ui ? ui_dirty_rects(s_prev_ui, &s_ui, rc, 8) : -1;
    if (nrc < 0 && !fresh && s_prev_ui) nrc = touch_rects(s_prev_ui, &s_ui, rc, 8);   // any page: the finger alone
    if (nrc >= 0 && rects_to_glass(rc, nrc)) {
        memcpy(s_prev_ui, &s_ui, sizeof(ui_t));
        memset(s_band_sum, 0, sizeof s_band_sum);      // the bands' sums no longer say what the frame holds
        goto done;
    }
    /* more than the ui can place: the whole page into the frame not showing, flipped in at a panel frame's
     * start. written into the frame showing (as before), a pressed button showed half old, half new */
    fresh = 1;
    s_replay = 0;                                      // (chipguyhere) drawn whole: no change to replay
    if (fresh) disp_bg_begin();
    else disp_page_begin();
    canvas_t sub = { s_top.px, 0, TOP_ROWS, 0, UI_LAYER_BG, 0, 0 };   // the moving layer's band: internal RAM, idle on a page
    /* the changed bands are kept in the PSRAM till all are drawn, then turned one after another: turned as
     * each was drawn, a key reached the glass in pieces over the ~100 ms of drawing */
    if (!s_stage) s_stage = heap_caps_malloc((size_t)STAGE_BANDS * GFX_PW * TOP_ROWS * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
    int sent = 0, staged = 0;
    for (int y = 0, k = 0; y < GFX_PH; y += TOP_ROWS, k++) {
        sub.y0 = y;
        sub.h = y + TOP_ROWS <= GFX_PH ? TOP_ROWS : GFX_PH - y;
        ui_strip(&s_ui, &sub);
        touch_sample(0);                               // the touch read as it should be (every 15 ms): a lift needs four
                                                       // empty reads (the library's debounce), once a pass made it ~0.5 s
        const uint32_t sum = band_sum(sub.px, (size_t)GFX_PW * sub.h);
        if (!fresh && s_band_sum[k] == sum) continue;  // the frame has it already
        s_band_sum[k] = sum;
        sent++;
        if (!fresh && s_stage && staged < STAGE_BANDS) {   // the frame showing: kept for the end
            memcpy(s_stage + (size_t)staged * GFX_PW * TOP_ROWS, sub.px, (size_t)GFX_PW * sub.h * sizeof(uint32_t));
            s_stage_y[staged] = (int16_t)sub.y0;
            s_stage_h[staged] = (int16_t)sub.h;
            staged++;
            continue;
        }
        const int64_t ts = esp_timer_get_time();       // the frame not showing (a page's first pass): at once
        disp_page_turn(&sub);
        s_send_us += (uint32_t)(esp_timer_get_time() - ts);
    }
    {
        const int64_t ts = esp_timer_get_time();
        for (int i = 0; i < staged; i++) {
            const canvas_t st = { s_stage + (size_t)i * GFX_PW * TOP_ROWS, s_stage_y[i], s_stage_h[i], 0, UI_LAYER_BG, 0, 0 };
            disp_page_turn(&st);
        }
        s_send_us += (uint32_t)(esp_timer_get_time() - ts);
    }
    if (sent) {
        const int64_t ts = esp_timer_get_time();
        disp_page_flush();
        s_send_us += (uint32_t)(esp_timer_get_time() - ts);
    }
    memset(s_top.px, 0, GFX_PW * TOP_ROWS * sizeof(uint32_t));   // the moving layer's band again: from nothing
    if (fresh) {
        disp_frame_end();                              // up from the next panel frame on
        s_band_gen = s_bg_gen;
        s_page_view = s_ui.view;
    }
    if (s_prev_ui) memcpy(s_prev_ui, &s_ui, sizeof(ui_t));
    s_page_sent += (uint32_t)sent;
done:
    if (poked && s_touch_edge_at) {                    // a finger down or up: how long till it shows
        s_lat_wait += (uint32_t)(t0 / 1000) - s_touch_edge_at;   // of it, before the drawing began
        const uint32_t lat = (uint32_t)(esp_timer_get_time() / 1000) - s_touch_edge_at;
        s_lat_n++;
        s_lat_sum += lat;
        if (lat > s_lat_max) s_lat_max = lat;
    }
    s_bg_view = s_ui.view;
    s_bg_us += (uint32_t)(esp_timer_get_time() - t0);
    s_bg_frames++;
    s_bg_busy = 0;
    s_page_at = s_page_drawn = (uint32_t)(esp_timer_get_time() / 1000);
}
#endif

#if DISP_JC8012
/* (chipguyhere, 2026-11-14) where a ui pass's time goes, for the 10 s log: each mark adds the time since the
 * last one to its section. the average a pass, and the slowest pass section by section. wall time: the fill
 * (top priority, this core) preempting the pass is in whichever section it hit */
enum { PS_INPUT, PS_PRESS, PS_LIST, PS_UIFRAME, PS_BGCOPY, PS_LDRAW, PS_LPACK, PS_PACE, PS_LEND, PS_PAGE, PS_REST, PS_WAIT, PS_N };
static const char *const PS_NAME[PS_N] = { "input", "press", "list", "ui_frame", "bg copy", "layer draw", "layer pack",
                                           "panel wait", "layer end", "page", "rest", "wait" };
static uint32_t s_ps[PS_N], s_ps_sum[PS_N], s_ps_worst[PS_N], s_ps_worst_total, s_ps_n, s_ps_view = 0;
static int64_t  s_ps_at;
uint32_t disp_pace_us(void);                           // lcd_jc8012.c
static void ps_mark(int k)
{
    const int64_t t = esp_timer_get_time();
    if (s_ps_at) s_ps[k] += (uint32_t)(t - s_ps_at);
    s_ps_at = t;
}
static void ps_pass_end(void)
{
    uint32_t total = 0;
    for (int k = 0; k < PS_N; k++) { total += s_ps[k]; s_ps_sum[k] += s_ps[k]; }
    if (total > s_ps_worst_total) { s_ps_worst_total = total; memcpy(s_ps_worst, s_ps, sizeof s_ps); s_ps_view = (uint32_t)s_ui.view; }
    memset(s_ps, 0, sizeof s_ps);
    s_ps_n++;
}
static void ps_log(void)
{
    char a[400], w[400];
    int na = 0, nw = 0;
    const uint32_t n = s_ps_n ? s_ps_n : 1;
    for (int k = 0; k < PS_N; k++) {
        na += snprintf(a + na, sizeof a - (size_t)na, " %s %u.%u", PS_NAME[k], (unsigned)(s_ps_sum[k] / n / 1000u), (unsigned)(s_ps_sum[k] / n / 100u % 10u));
        if (s_ps_worst[k] >= 1000u) nw += snprintf(w + nw, sizeof w - (size_t)nw, " %s %u", PS_NAME[k], (unsigned)(s_ps_worst[k] / 1000u));
    }
    a[na] = w[nw] = 0;
    ESP_LOGI(TAG, "pass ms, average of %u:%s", (unsigned)s_ps_n, a);
    ESP_LOGI(TAG, "pass ms, the slowest (%u, view %u):%s", (unsigned)(s_ps_worst_total / 1000u), (unsigned)s_ps_view, w);
    memset(s_ps_sum, 0, sizeof s_ps_sum);
    memset(s_ps_worst, 0, sizeof s_ps_worst);
    s_ps_worst_total = s_ps_n = 0;
}
#define PS_MARK(k) ps_mark(k)
#else
#define PS_MARK(k) ((void)0)
#endif

#if DISP_JC8012
/* (chipguyhere) a button on the radar (SET, LIST, the colours, a row) pressed or let go: drawn at once, a
 * stripe across where the finger came down, into the frame showing (as the pages' rectangles), the moving
 * layer goes on over it. the background under way shows the button as it was, so it is given up first,
 * and the next one starts from the pressed state. before, the press waited for the frame under way and then
 * a whole frame of its own: ~2-4 s */
static int s_mp_shown, s_mp_y;                         // the button the glass shows pressed (ui_pressed), where
static uint32_t s_mp_draws;                            // for the 10 s log
static void main_press(void)
{
    const int want = ui_pressed(&s_ui);
    static int s_mp_down;
    if (s_mp_down && !s_ui.t_down && s_ui.view == VIEW_MAIN) bg_cancel();   // a lift (a plane picked, a turn done): the
    s_mp_down = s_ui.t_down;                                                 // frame under way shows the old state
    if (s_ui.view != VIEW_MAIN || s_view_up != VIEW_MAIN) { s_mp_shown = want; s_mp_y = s_ui.t_y0; return; }
    if (want == s_mp_shown && (!want || s_ui.t_y0 == s_mp_y)) return;
    if (s_bg_busy) { bg_cancel(); return; }            // given up between its strips: the next pass draws it
    if (!disp_bg_ready()) return;                      // a frame on its way up: after it
    ui_rect_t rc[2];
    int n = 0;
    if (s_mp_shown) rc[n++] = (ui_rect_t){ 0, (int16_t)(s_mp_y - 24), (int16_t)GFX_W, (int16_t)(s_mp_y + 24) };
    if (want && (!s_mp_shown || s_ui.t_y0 != s_mp_y))
        rc[n++] = (ui_rect_t){ 0, (int16_t)(s_ui.t_y0 - 24), (int16_t)GFX_W, (int16_t)(s_ui.t_y0 + 24) };
    if (n) rects_to_glass(rc, n);                      // too big for the stage: the background brings it
    s_mp_shown = want;
    s_mp_y = s_ui.t_y0;
    s_mp_draws++;
}
#endif

/* where things are in the middle of the time a layer will show (frame_layered's lead): the build's time, as
 * measured, and the gap between builds */
static uint32_t s_lay_build_ms = 20, s_gap_ms = OVL_LAYER_MS;
static int64_t  s_prev_build;

#if DISP_JC8012
/* (chipguyhere, 2026-11-14) the moving layer built in a task of its own, beside the ui task on its core and
 * below it: with 48 planes a build took ~650 ms, and inline it held the ui (touch, buttons, pages) that long.
 * the ui hands it a copy of its state when it is free (as the background task gets one); it draws into a band
 * of its own in the PSRAM (s_top stays the ui's: pages, pressed buttons). a page coming up gives the build
 * under way up (between bands), as nothing of it would show */
void disp_pace_new_build(void);                        // lcd_jc8012.c
void disp_pace_end_phase(void);
static TaskHandle_t s_builder;
static ui_t        *s_ui_top;                          // the builder's copy of the ui
static canvas_t     s_top_b;                           // its band, kept at 0 between uses (ovl.c)
static volatile int s_build_busy, s_build_view_up, s_build_turning;
static volatile uint32_t s_build_gen, s_build_cancel;
enum { BS_DRAW, BS_PACK, BS_WAIT, BS_END, BS_N };
static uint32_t s_bs_n, s_bs_cancels, s_bs_sum[BS_N], s_bs_worst[BS_N], s_bs_worst_total;   // for the 10 s log

static void builder_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const uint32_t my = s_build_gen;
        const int64_t start = esp_timer_get_time();
        uint32_t bs[BS_N] = { 0 };
        ui_top_t ti;
        ui_top_info(s_ui_top, &ti);
        if (s_build_view_up != VIEW_MAIN) ti.any = ti.beam = 0;   // (see frame_layered)
        ovl_beam_t b = { .on = ti.beam, .cx = ti.cx, .cy = ti.cy, .r = ti.r, .prim = ti.prim, .focus = ti.focus,
                         .turn_ms = ti.turn_ms, .holes = ti.holes };
        b.bright = ti.bright;
        b.fade = ti.fade;
        b.glass = ti.glass;
        b.floor = ti.floor;
        for (int k = 0; k < ti.holes; k++) {
            b.hx0[k] = (int16_t)ti.hx0[k]; b.hy0[k] = (int16_t)ti.hy0[k];
            b.hx1[k] = (int16_t)ti.hx1[k]; b.hy1[k] = (int16_t)ti.hy1[k];
        }
        disp_pace_new_build();                         // paced only if the fill was late lately
        const uint32_t pace0 = disp_pace_us();
        ovl_build_begin(&b);
        int cancelled = 0;
        int64_t t = esp_timer_get_time(), t2;
        for (int y = ti.any ? ti.y0 / TOP_ROWS * TOP_ROWS : GFX_PH; y < ti.y1; y += TOP_ROWS) {
            if (s_build_cancel == my) { cancelled = 1; break; }
            s_top_b.y0 = y;
            s_top_b.h = y + TOP_ROWS <= GFX_PH ? TOP_ROWS : GFX_PH - y;
            busy_on(BUSY_DRAW);
            ui_top_strip(s_ui_top, &s_top_b);
            busy_off(BUSY_DRAW);
            t2 = esp_timer_get_time(); bs[BS_DRAW] += (uint32_t)(t2 - t); t = t2;
            busy_on(BUSY_PACK);
            ovl_build_band(&s_top_b, ti.x0, ti.x1);
            busy_off(BUSY_PACK);
            t2 = esp_timer_get_time(); bs[BS_PACK] += (uint32_t)(t2 - t); t = t2;
        }
        const uint32_t pace1 = disp_pace_us();
        busy_on(BUSY_END);
        disp_pace_end_phase();
        if (!cancelled) ovl_build_end(&b);             // given up: the slot is simply taken again next time
        busy_off(BUSY_END);
        t2 = esp_timer_get_time();
        bs[BS_END] += (uint32_t)(t2 - t);
        {   /* the panel waits inside the bands and the end, moved to their own */
            const uint32_t in_bands = pace1 - pace0, in_end = disp_pace_us() - pace1;
            bs[BS_WAIT] = in_bands + in_end;
            bs[BS_PACK] -= in_bands < bs[BS_PACK] ? in_bands : bs[BS_PACK];
            bs[BS_END] -= in_end < bs[BS_END] ? in_end : bs[BS_END];
        }
        const uint32_t total = (uint32_t)(t2 - start);
        if (cancelled) {
            s_bs_cancels++;
        } else {
            s_top_us += total;
            s_layer_at = (uint32_t)(t2 / 1000);        // from its end: the next is due OVL_LAYER_MS later
            if (!s_build_turning) s_lay_build_ms = (s_lay_build_ms * 3u + total / 1000u) / 4u;
            else s_prev_build = 0;                     // the gap after a turn is not a planes' gap
            s_bs_n++;
            for (int k = 0; k < BS_N; k++) s_bs_sum[k] += bs[k];
            if (total > s_bs_worst_total) { s_bs_worst_total = total; memcpy(s_bs_worst, bs, sizeof bs); }
        }
        s_build_busy = 0;
    }
}

static void builder_start(void)
{
    static int tried;
    if (tried) return;
    tried = 1;
    s_ui_top = heap_caps_malloc(sizeof(ui_t), MALLOC_CAP_SPIRAM);
    s_top_b = (canvas_t){ heap_caps_calloc(GFX_PW * TOP_ROWS, sizeof(uint32_t), MALLOC_CAP_SPIRAM), 0, TOP_ROWS, 0, UI_LAYER_TOP, 0, 0 };
    if (!s_ui_top || !s_top_b.px ||
        xTaskCreatePinnedToCoreWithCaps(builder_task, "layer", 8192, NULL, 3, &s_builder, 1, MALLOC_CAP_SPIRAM) != pdPASS) {
        s_builder = NULL;
        ESP_LOGW(TAG, "no task for the moving layer: it is built in the ui task");
    }
}

static void builder_log(void)
{
    const uint32_t n = s_bs_n ? s_bs_n : 1;
    ESP_LOGI(TAG, "layer builds: %u, %u given up; ms a build: draw %u, pack %u, panel wait %u, end %u; the slowest %u "
             "(draw %u, pack %u, panel wait %u, end %u)", (unsigned)s_bs_n, (unsigned)s_bs_cancels,
             (unsigned)(s_bs_sum[BS_DRAW] / n / 1000u), (unsigned)(s_bs_sum[BS_PACK] / n / 1000u),
             (unsigned)(s_bs_sum[BS_WAIT] / n / 1000u), (unsigned)(s_bs_sum[BS_END] / n / 1000u),
             (unsigned)(s_bs_worst_total / 1000u), (unsigned)(s_bs_worst[BS_DRAW] / 1000u), (unsigned)(s_bs_worst[BS_PACK] / 1000u),
             (unsigned)(s_bs_worst[BS_WAIT] / 1000u), (unsigned)(s_bs_worst[BS_END] / 1000u));
    s_bs_n = s_bs_cancels = s_bs_worst_total = 0;
    memset(s_bs_sum, 0, sizeof s_bs_sum);
    memset(s_bs_worst, 0, sizeof s_bs_worst);
}
#endif

/* the pages with a moving layer: the radar, and the big face's desk (its planes on the map, its radar's sweep) */
static int layered(int view) { return view == VIEW_MAIN || (RADAR_BIG && view == VIEW_DESK); }

static void frame_layered(uint32_t now)
{
    const uint32_t period = disp_frame_us();
    const int64_t start = esp_timer_get_time();
    if (!s_bg_busy && disp_bg_ready()) s_view_up = s_bg_view;   // the last background drawn is the one up
    const int direct = !layered(s_ui.view);            // a page with nothing moving on it: drawn here, see below
#if DISP_JC8012
    PS_MARK(PS_INPUT);                                 // the loop's top: touch, commands, the sky copied
    builder_start();
    if (direct) bg_cancel();                           // the radar's background under way is no use to a page
    if (direct && s_build_busy && s_build_view_up == VIEW_MAIN) s_build_cancel = s_build_gen;   // nor the radar's layer
    main_press();                                      // before bg_go: a background is given up, or starts pressed
    if (!s_bg_busy) rects_replay();                    // the last change into the other frame too, once it is up
    PS_MARK(PS_PRESS);
#endif
    const int bg_go = s_bg_task && !direct && !s_bg_busy && disp_bg_ready();
    /* a finger turning the compass: the layer is the ring alone (ui_top_info), made every pass so the
     * ring follows the finger at the panel's pace. the planes and the map catch up when it lets go */
    const int turning = !direct && s_ui.t_down && s_ui.t_turn == 1 && s_ui.t_moved;
    const uint32_t layer_ms = RADAR_BIG && s_ui.view == VIEW_DESK ? OVL_DESK_LAYER_MS : OVL_LAYER_MS;
    const int build = direct || turning || now - s_layer_at >= layer_ms;
    /* a page is looked at this long after the last look or drawing, and drawn only if what it shows changed. it leaves
     * the core free meanwhile: drawn back to back, the menus kept it so busy its idle task never ran, and the watchdog
     * restarted the board */
#if DISP_JC8012
    const uint32_t rest = 30u;
#else
    const uint32_t rest = 50u;
    static int s_page_down = -1;
#endif
    /* (chipguyhere) a finger down or up is drawn at once, not after the rest: a key wants its answer.
     * at most twice a press, so the idle task still gets its turn */
    const int poked = s_ui.t_down != s_page_down;
#if DISP_JC8012
    const int scrolling = direct && sc_tick();         // (chipguyhere) the fill scrolls it: nothing drawn here
    const int draw_here = direct && !scrolling && !s_bg_busy && disp_bg_ready() && (poked || now - s_page_at >= rest);
    PS_MARK(PS_LIST);                                  // sc_tick: a list drawn beforehand, a piece a pass
#else
    int draw_here = direct && !s_bg_busy && disp_bg_ready() && (poked || now - s_page_at >= rest);
#endif
#if RADAR_TUBE
    if (tube_waits(&s_ui)) draw_here = 0;              // WIFI SCAN: the tube's in a moment, not this page before it
#endif
    if (!build && !bg_go && !draw_here) {
        touch_sample(0);
        return;
    }
    /* where things are in the middle of the time this layer will show: it is up after this build and a
     * panel frame, and stays till the next one, so ahead by a frame, the build's time and half the time
     * between layers, all as measured. a fixed guess left the planes' glow 20-30 degrees behind the beam
     * once the layer came only every ~350 ms */
#if DISP_JC8012
    const int kick = build && (!s_builder || !s_build_busy);   // the builder busy: the next pass asks again
#else
    const int kick = build;
#endif
    if (kick && !direct && !turning) {                // the ring alone is quick: not counted
        /* a gap this long is none between two layers, a page or the tube's radar was up: after 2 minutes of it the
         * clock below ran 15 s ahead, and the weather opened then stood still until the time caught up (2026-12-21) */
        const int64_t t = esp_timer_get_time(), gap = (t - s_prev_build) / 1000;
        if (s_prev_build && gap < 3000) s_gap_ms = (s_gap_ms * 3u + (uint32_t)gap) / 4u;
        s_prev_build = t;
    }
    const uint32_t lead = kick && !direct ? s_lay_build_ms + s_gap_ms / 2u : 0u;
    ui_frame(&s_ui, now + period / 1000u + lead);
    PS_MARK(PS_UIFRAME);
#if RADAR_TUBE
    if (bg_go && !tube_waits(&s_ui)) {
#else
    if (bg_go) {                                       // the background is free for another frame: this state
#endif
        memcpy(s_ui_bg, &s_ui, sizeof(ui_t));
#if DISP_JC8012
        s_bg_kick++;                                   // before busy: a cancel names this frame
#endif
        s_bg_busy = 1;
        xTaskNotifyGive(s_bg_task);
    }
    PS_MARK(PS_BGCOPY);
    if (!kick) goto drawn;
#if DISP_JC8012
    if (s_builder) {                                   // this state to the builder, which makes the layer meanwhile
        memcpy(s_ui_top, &s_ui, sizeof(ui_t));
        s_build_view_up = s_view_up;
        s_build_turning = turning;
        s_build_gen++;
        s_build_busy = 1;
        xTaskNotifyGive(s_builder);
        goto drawn;
    }
#endif
    ui_top_t ti;
    ui_top_info(&s_ui, &ti);
    /* the moving layer only over the radar page that is up: leaving a menu, the sweep waited for the
     * radar's background to replace the menu's, instead of turning over the menu meanwhile */
    if (s_view_up != s_ui.view || !layered(s_view_up)) ti.any = ti.beam = 0;
    ovl_beam_t b = { .on = ti.beam, .cx = ti.cx, .cy = ti.cy, .r = ti.r, .prim = ti.prim, .focus = ti.focus,
                     .turn_ms = ti.turn_ms, .holes = ti.holes };
    b.bright = ti.bright;
    b.fade = ti.fade;
    b.glass = ti.glass;
    b.floor = ti.floor;
    for (int k = 0; k < ti.holes; k++) {
        b.hx0[k] = (int16_t)ti.hx0[k]; b.hy0[k] = (int16_t)ti.hy0[k];
        b.hx1[k] = (int16_t)ti.hx1[k]; b.hy1[k] = (int16_t)ti.hy1[k];
    }
#if DISP_JC8012
    { void disp_pace_new_build(void); disp_pace_new_build(); }   // paced this build only if the fill was late lately
    const uint32_t pace0 = disp_pace_us();
#endif
    ovl_build_begin(&b);                               // an empty layer where nothing moves: the rows say so
    for (int y = ti.any ? ti.y0 / TOP_ROWS * TOP_ROWS : GFX_PH; y < ti.y1; y += TOP_ROWS) {
        s_top.y0 = y;
        s_top.h = y + TOP_ROWS <= GFX_PH ? TOP_ROWS : GFX_PH - y;
        ui_top_strip(&s_ui, &s_top);
        PS_MARK(PS_LDRAW);
        ovl_build_band(&s_top, ti.x0, ti.x1);
#if DISP_JC8012
        touch_sample(0);                               // (chipguyhere) a heavy sky's layer outlasts a frame: a lift needs 4 empty reads
#endif
        PS_MARK(PS_LPACK);
    }
#if DISP_JC8012
    const uint32_t pace1 = disp_pace_us();
#endif
    ovl_build_end(&b);
    PS_MARK(PS_LEND);
#if DISP_JC8012
    {   /* the panel waits inside the bands and the end: moved from where they were counted to their own */
        const uint32_t in_bands = pace1 - pace0, in_end = disp_pace_us() - pace1;
        s_ps[PS_PACE] += in_bands + in_end;
        s_ps[PS_LPACK] -= in_bands < s_ps[PS_LPACK] ? in_bands : s_ps[PS_LPACK];
        s_ps[PS_LEND] -= in_end < s_ps[PS_LEND] ? in_end : s_ps[PS_LEND];
    }
#endif
    s_top_us += (uint32_t)(esp_timer_get_time() - start);
    s_layer_at = (uint32_t)(esp_timer_get_time() / 1000);   // from its end: the core has that long to itself before the next
    if (!turning) s_lay_build_ms = (s_lay_build_ms * 3u + (uint32_t)((esp_timer_get_time() - start) / 1000)) / 4u;
    else s_prev_build = 0;                             // the gap after a turn is not a planes' gap
drawn:
    touch_sample(0);
    /* the settings, the keyboard, the lists: nothing moves there, this core has the time the moving
     * layer would take, and a key wants its answer now. so the page is drawn here, from the ui's own
     * state, not handed to the second core's background task (which takes ~1 s a frame under the fill) */
#if DISP_JC8012
    /* (chipguyhere) the gate is draw_here: before, any pass on a page drew it, the rest never applied */
    PS_MARK(PS_REST);
    if (draw_here) { busy_on(BUSY_PAGE); page_draw(now, poked); busy_off(BUSY_PAGE); }
    PS_MARK(PS_PAGE);
#else
    if (draw_here && page_due(now, poked)) {
        s_bg_busy = 1;                                 // the background task keeps off meanwhile
        s_page_down = s_ui.t_down;
        const int64_t t0 = esp_timer_get_time();
        canvas_t cv = { s_top.px, 0, TOP_ROWS, 0, UI_LAYER_BG, 0, 0 };
        const int rows = TOP_ROWS;
        disp_bg_begin();
        for (int y = 0; y < GFX_PH; y += rows) {
            cv.y0 = y;
            cv.h = y + rows <= GFX_PH ? rows : GFX_PH - y;
            ui_strip(&s_ui, &cv);
            const int64_t ts = esp_timer_get_time();
            disp_strip(&cv);
            s_send_us += (uint32_t)(esp_timer_get_time() - ts);
            touch_sample(0);                           // a finger is read between strips, as the original loop does
        }
        memset(s_top.px, 0, GFX_PW * TOP_ROWS * sizeof(uint32_t));   // the moving layer's band again: from nothing
        disp_frame_end();
        s_bg_view = s_ui.view;
        s_bg_us += (uint32_t)(esp_timer_get_time() - t0);
        s_bg_frames++;
        s_bg_busy = 0;
        s_page_at = s_page_drawn = (uint32_t)(esp_timer_get_time() / 1000);
    }
#endif
}
#endif

/* not on the S3 boards with an RGB panel (DISP_S3_LAYER): walking the heap and the tasks holds off the panel's bounce
 * interrupt, and the picture jumped once a minute (the 7", 2026-12-19) */
#if DISP_JC8012 && CONFIG_FREERTOS_USE_TRACE_FACILITY
/* (chipguyhere) where the internal RAM is, once a minute: each region of it (free, in one piece,
 * at the least) and each task's stack (bytes never used, and whether it is in the PSRAM) */
static void mem_report(void)
{
    heap_caps_print_heap_info(MALLOC_CAP_INTERNAL);
    static TaskStatus_t st[40];
    UBaseType_t n = uxTaskGetSystemState(st, 40, NULL);
    char line[512];
    int at = 0;
    for (UBaseType_t i = 0; i < n && at < (int)sizeof line - 40; i++)
        at += snprintf(line + at, sizeof line - at, "%s %u%s, ", st[i].pcTaskName, (unsigned)st[i].usStackHighWaterMark,
                       esp_ptr_external_ram(st[i].pxStackBase) ? "P" : "");
    ESP_LOGI(TAG, "stacks, bytes never used (P: in the PSRAM): %s", line);
}
#endif

#if DISP_EPD
/* paper: a picture takes a second or more, and each one flashes the glass. one when a key or BOOT was
 * pressed, a quarter of a second after it so a few presses go in one, and else one every disp_frame_ms():
 * the planes' positions come every 5 s anyway. a picture with no pixel changed costs nothing (epd.c) */
static int paper_due(uint32_t now, int pressed)
{
    static uint32_t s_at, s_pressed_at;
    if (pressed) s_pressed_at = now ? now : 1;
    if (s_pressed_at && now - s_pressed_at >= 250u) {
        s_pressed_at = 0;
        s_at = now;
        return 1;
    }
    if (!s_at || now - s_at >= disp_frame_ms()) {
        s_at = now ? now : 1;
        return 1;
    }
    return 0;
}
#endif

#if DESK_SQUARE
/* the desk's WIFI SCAN: while it is on the screen the radio goes round the channels (air_radio.c), and what it heard
 * is put together here, on the screen's own task, between two frames. left: the memory back. the log has numbers only,
 * no network's name */
static air_t *s_air;

/* and it goes to the site's twin as it was put together, while a page is there: the twin draws the same. a network goes by
 * its number and its name, never by its address
 *   OWLOS AIR NEW <ms since the first visit>, a ROW for each round kept, a NET for each network and a NOW: all of it, the
 *             window opened or a page came. then after each visit a NET for each on its channel, and a NOW
 *   OWLOS AIR ROW <how busy each of the 13 channels was, of 255>
 *   OWLOS AIR NET <number> <channel> <side> <sec> <gen> <devices> <load> <level> <slow, both 0.1 dBm> <share, 0.001>
 *             <found> <heard, both ms ago> <name>
 *   OWLOS AIR NOW <the visit's channel> <1 the round's last> <frames> <the board's own network>, then of each channel
 *             what is heard and how busy it is, 0.001, -1 not listened to yet
 *   OWLOS AIR AT <page> <find> <channel> <number> where its picture is (ui.h air_at_t): the twin says it too */
static void air_net_out(const air_net_t *n, uint32_t now)
{
    char name[sizeof n->ssid];
    int k = 0;
    for (; n->ssid[k]; k++) name[k] = (uint8_t)n->ssid[k] < 32 || n->ssid[k] == 127 ? '?' : n->ssid[k];
    name[k] = 0;
    printf("OWLOS AIR NET %d %d %d %d %d %d %d %ld %ld %ld %u %u %s\n", n->id, n->ch, n->side, n->sec, n->gen, n->devices, n->load,
           lroundf(n->level * 10.0f), lroundf(n->slow * 10.0f), lroundf(n->share * 1000.0f), (unsigned)(now - n->first), (unsigned)(now - n->last), name);
}

static void air_now_out(const air_t *a, int last)
{
    char b[AIR_CH * 12 + 1];
    int k = 0;
    for (int c = 1; c <= AIR_CH; c++)
        k += snprintf(b + k, sizeof b - (size_t)k, " %d %d", a->known[c] ? (int)(a->heard[c] * 1000.0f) : -1, (int)(a->busy[c] * 1000.0f));
    const air_net_t *mine = air_mine(a);
    printf("OWLOS AIR NOW %d %d %u %d%s\n", a->ch, last, (unsigned)a->frames, mine ? mine->id : 0, b);
}

static void air_all_out(const air_t *a, uint32_t now)
{
    printf("OWLOS AIR NEW %u\n", (unsigned)(now - a->began));
    for (int r = a->rows; r > 0; r--) {
        const uint8_t *row = a->row[(a->row_at + AIR_ROWS - r) % AIR_ROWS];
        char b[AIR_CH * 4 + 1];
        int k = 0;
        for (int c = 1; c <= AIR_CH; c++) k += snprintf(b + k, sizeof b - (size_t)k, " %d", row[c]);
        printf("OWLOS AIR ROW%s\n", b);
    }
    for (int i = 0; i < a->nets; i++) air_net_out(&a->net[i], now);
    air_now_out(a, 0);
}

static void air_step(uint32_t now)
{
    static uint32_t mine_at, said;
    static uint8_t turn;
    static air_at_t told;
    const int on = s_ui.view == VIEW_AIR;
    if (on && !s_air) {
        s_air = heap_caps_malloc(sizeof *s_air, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (s_air) air_begin(s_air, now);
        s_air_tell = 1;
        mine_at = now - 2000u;
        said = now;
    }
    air_radio_run(on && s_air);
    if (!on && s_air) {
        free(s_air);
        s_air = NULL;
    }
    s_ui.air = s_air;
    if (!s_air) {
        s_air_asked = 0;                               // the window is shut: its page is not asked for later
        return;
    }
    const int there = page_there();
    if (!there) s_air_tell = 1;
    if (now - mine_at >= 2000u) {
        mine_at = now;
        net_bssid(s_air->mine);
    }
    const air_visit_t *v;
    while ((v = air_radio_next()) != NULL) {
        air_take(s_air, v, now);
        if (there && !s_air_tell) {
            /* the channel it stays on for the one picked (air_radio_stay): that one each time, the others there with every
             * fourth. all of them each time was 6 KB/s in a busy house, and a board with no ring waits for the UART */
            const air_net_t *picked = air_find(s_air, s_ui.air_sel);
            const int stays = picked && picked->ch == v->ch && ++turn % 4;
            for (int i = 0; i < s_air->nets; i++) {
                const air_net_t *n = &s_air->net[i];
                if (n->ch == v->ch && (!stays || n == picked)) air_net_out(n, now);
            }
            air_now_out(s_air, v->last);
        }
        air_radio_taken();
    }
    air_tick(s_air, now);
    const int asked = s_air_asked;
    if (asked) {                                       // the twin's picture went to another page, or a network was picked there
        lock();
        told = s_air_ask;
        s_air_asked = 0;
        unlock();
        air_at_go(&s_ui, &told);
    }
    const air_at_t at = air_at(&s_ui);
    const int all = there && s_air_tell;
    if (all) {
        s_air_tell = 0;
        air_all_out(s_air, now);
    }
    const air_net_t *sel = air_find(s_air, s_ui.air_sel);
    const int turned = memcmp(&at, &told, sizeof at) != 0;
    if (all || (there && (turned || asked))) {         // asked: said back, the site sends one that got lost again
        told = at;
        if (sel && turned && !all) air_net_out(sel, now);   // heard from the next channel it may not have been said yet
        printf("OWLOS AIR AT %d %d %d %d\n", at.page, at.find, at.ch, at.id);
    }
    air_radio_stay(sel ? sel->ch : 0, s_ui.air_find);
    if (now - said >= 10000u) {
        said = now;
        char b[96];
        int n = 0;
        for (int c = 1; c <= AIR_CH; c++) n += snprintf(b + n, sizeof b - (size_t)n, " %d", (int)(s_air->busy[c] * 100.0f + 0.5f));
        ESP_LOGI(TAG, "air: %u rounds, %d networks, %u frames, busy%s", (unsigned)s_air->rounds, s_air->nets, (unsigned)s_air->frames, b);
    }
}
#endif

/* the plane a person picked, followed past the rim (ui_follow): the sky's middle goes round it, the next answer is asked there
 * and the map made there (the fetch task asks round the sky's home), and the page's twin hears it (OWLOS MID). a new home
 * ends it: ui_task lets the plane go as it takes the settings, and the sky's home is not where it was put. the UI task's,
 * after the snap */
#define FOLLOW_EVERY_MS 10000u                         // the middle moved on at most this often: each time the servers are
                                                       // asked and the map made again. a plane past 85 N stays past the rim
static void follow(uint32_t now)
{
    static uint32_t moved_at, moved_for;              // when the middle last went on ahead of a plane, and of which one
    static uint8_t picked;                            // the screen's count of picks by a hand, as last seen
    if (s_ui.fol_on && (s_ui.snap.home_lat != s_ui.fol_lat || s_ui.snap.home_lon != s_ui.fol_lon)) s_ui.fol_on = 0;
    if (s_ui.sel != s_watch_sel || s_ui.picked != picked) s_watch_sel = 0;   // let go, or picked by a person since: the same too
    picked = s_ui.picked;
    /* a watched plane the screen picked by itself, as it came on the list: shown on its card, the screen stays round home.
     * the person's own pick is followed. none in the test builds' still sky: SKYPLAY puts its own middle back each second */
    float lat, lon;
    int on = !s_watch_sel && ui_follow(&s_ui, now, &lat, &lon);
#if RADAR_OVERLAY
    if (s_skyplay) on = 0;
#endif
    if (UI_TUBE(&s_ui)) on = 0;                        // the tube stays round home
    if (on == s_ui.fol_on && (!on || (lat == s_ui.fol_lat && lon == s_ui.fol_lon))) return;
    if (on && s_ui.fol_on && s_ui.sel == moved_for && now - moved_at < FOLLOW_EVERY_MS) return;   // on again soon
    moved_at = now;
    moved_for = on ? s_ui.sel : 0;
    lock();
    if (!on) {
        lat = s_cfg.lat;
        lon = s_cfg.lon;
    }
    sky_home(&s_sky, lat, lon);
    memcpy(&s_ui.snap, &s_sky, sizeof s_sky);
    unlock();
    s_ui.fol_on = (uint8_t)on;
    s_ui.fol_lat = lat;
    s_ui.fol_lon = lon;
    if (on) ESP_LOGI(TAG, "following %06x: the sky's middle moved on ahead of it", (unsigned)s_ui.sel);
    else ESP_LOGI(TAG, "the sky round home again");
    xTaskNotifyGive(s_fetch);                          // the planes round the new middle now, not in five seconds
}

/* the ui task's passes, counted as each begins (main_drawn) */
static volatile uint32_t s_passes;

/* deskpic.h: from another task, back once every frame begun before it is drawn: the pass under way over, and the
 * background's frame copied in it, which the other core may draw for a while after (RADAR_OVERLAY). a second at most
 * for each, the ui task held up somewhere: then as it is */
void main_drawn(void)
{
    const uint32_t p = s_passes;
    for (int k = 0; k < 100 && s_passes == p; k++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
#if RADAR_OVERLAY
    const uint32_t g = s_bg_gen;
    for (int k = 0; k < 100 && s_bg_busy && s_bg_gen == g; k++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
#endif
}

static void ui_task(void *arg)
{
    (void)arg;
    s_ui_task = xTaskGetCurrentTaskHandle();
    fr_cfg_t c;
    lock();
    c = s_cfg;
    unlock();
#if LCD_PROFILES
    static const int ORDER[LCD_PROFILES] = LCD_ORDER;  // what BOOT goes through, the first one if none was picked
    int screen = store_load_screen();                  // which CYD revision the screen is
    if (screen < 0 || screen >= LCD_PROFILES) screen = ORDER[0];
    disp_profile(screen);
    s_screen = screen;
#endif
#if RADAR_OVERLAY
    uint32_t *work = s_top.px;                         // screen_early made them
    ovl_waiter(xTaskGetCurrentTaskHandle());
    ovl_planner_start(disp_frame_us, 0, 6);            // the next frame's busiest chunks, beside and above this task
#else
#if DISP_LCD_SPI || DISP_LCD_RGB || DISP_LCD_DSI || DISP_ILI9486 || DISP_ST77922 || DISP_NV3041A
    disp_flip(c.flip);
#endif
    disp_init();
    uint32_t *work = heap_caps_malloc(GFX_PW * DISP_STRIP * sizeof(uint32_t), MALLOC_CAP_INTERNAL);
#endif
    if (!work || !ui_init(&s_ui, now_ms())) {
        ESP_LOGE(TAG, "not enough memory for the screen: RAM %u free, %u in one piece, heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
        vTaskDelete(NULL);
    }
    ui_set_cfg(&s_ui, &c);
    lock();
    s_ui.light = s_light_cfg;                          // what lights the LED on the back
    s_ui.opt = s_opt;
    s_ui.help = s_help;                                // counted on the site's map: SET's COUNT ME
    s_ui.bare = s_bare;                                // the radar without its panel, as it was left
    s_ui.backlight = s_backlight;                      // the screen's light, as it was left
    s_ui.night = s_night;                              // and at night
    s_ui.alerts = s_alerts;                            // the weather's warnings shown
    s_ui.units = s_units;                              // and its units
    s_ui.names = s_names;                              // the map's names on the dark looks
#if DESK_SQUARE
    s_ui.sea_at = s_sea_at;                            // where SHIPS looks
#endif
#if UI_DESK
    s_ui.dome_up = s_dome_up;                          // which way SKY's dome is turned
    s_ui.map_light = s_map_light;                      // and the map light or dark
#if RADAR_BIG
    s_ui.big.bare = s_desk_bare;                       // the big desk's windows put away, as they were left
    s_ui.big.look = s_desk_light;                      // and the light on its map
#endif
#endif
#if DESK_SQUARE
    s_ui.map_ships = s_map_ships;                      // the planes or the ships on it
#endif
    s_ui.turn_wx = s_turn_wx;                          // the weather and the look taking turns
    s_ui.turn_look = s_turn_look;
    s_ui.screen_alarm = s_screen_alarm;                // the LED's events on the screen too
#if RADAR_BL_GPIO6
    s_ui.bl_pwm = s_bl_pwm;                            // the Waveshare 7's backlight mod
#endif
    unlock();
#if RADAR_BL_GPIO6
    disp_bl_pwm(s_ui.bl_pwm);                          // before the light comes up: it dims on GPIO 6 from the first frame
#endif
    led_init(light_red_gpio(&s_ui.light));
#if RADAR_TUBE
    s_ui.map = tube_map();                             // the board's one map
#else
    s_ui.map = &s_map;                                 // the fetch task makes it, the scope draws it
#endif
    ui_clock_us = now_us;                              // the layers get timed, the 10 s log says where it goes
    ui_version = FLIGHT_VERSION;                       // ABOUT says it, the note compares the site's with it
    ui_beta = FLIGHT_BETA;                             // and BETA after it
#if LCD_PROFILES && RADAR_HAS_BUTTON
    ui_screen_name = disp_profile_name();              // the screen offers the other ones, by BOOT. none: the site does
#endif
    button_init();
    keys_init();
    esp_task_wdt_add(NULL);
    tp_init();
#if RADAR_OVERLAY && !DISP_RGB_LAYER                   // the 5" CrowPanels keep the alignment they had up to 0.16
    /* the Waveshare 7/7B (chipguyhere): a capacitive GT911 that counts the glass's own pixels, so how
     * its numbers fall on the screen is known: the layout is the glass scaled down (config.h GFX_SCALE),
     * turned with the picture when it is turned. the five-cross alignment is never started. a port of
     * this build to a resistive panel (an XPT2046 and the like) wants it back: take this block out and
     * the stored-alignment check below runs as on the other boards */
    s_ui.cal = (touch_cal_t){ (float)GFX_W / (float)GFX_PW, 0, 0, 0, (float)GFX_H / (float)GFX_PH, 0 };
    if (c.flip) {                                      // as screen_flip turns it
        touch_cal_t *k = &s_ui.cal;
        k->a = -k->a; k->b = -k->b; k->c = (float)(GFX_W - 1) - k->c;
        k->d = -k->d; k->e = -k->e; k->f = (float)(GFX_H - 1) - k->f;
    }
#elif RADAR_TOUCH_CAL
    int have = store_load_cal(&s_ui.cal);
#if BOARD_CORES3
    /* its touch counts the picture's own pixels, lying as it does (M5Stack's x 0 to 319, y 0 to 239): no crosses to
     * press first. SET's ALIGN still starts them, and what they find is kept */
    if (!have) {
        s_ui.cal = (touch_cal_t){ 1, 0, 0, 0, 1, 0 };
        have = 1;
    }
#endif
    const float want = (float)GFX_W / (float)tp_raw_span();
    float sx = fabsf(s_ui.cal.a) + fabsf(s_ui.cal.b), sy = fabsf(s_ui.cal.d) + fabsf(s_ui.cal.e);
    if (!have || sx < want / 3 || sx > want * 3 || sy < want / 3 || sy > want * 3) ui_start_calibration(&s_ui);
#endif
    ESP_LOGI(TAG, "%s %s, %dx%d, free heap %u", RADAR_NAME, FLIGHT_VERSION, GFX_W, GFX_H,
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));

    uint32_t frames = 0, t_stat = now_ms(), busy_us = 0, dirty = 0;
#if UI_DESK
    int start_at = s_start;                            // the app it was on: opened in the first pass, as a tap would
    int start_seen = -1;                               // where it is now, and since when, for s_start
    uint32_t start_since = 0;
#endif
    int light = 0;
    int dark = 0;                                      // the sun is down at home: SET's NIGHT light, if it is on
    uint32_t sun_at = 0;                               // when the sun was last worked out, 0: never
#if RADAR_OVERLAY
    /* (chipguyhere) the gaps between passes, for the 10 s log: the longest, and those over 100 ms by what
     * the fetch task was doing as the pass that made it began */
    uint32_t gap_max = 0, gap_long[FP_N] = { 0 };
    uint8_t  gap_fp = FP_IDLE, pass_fp = FP_IDLE;
    int64_t  pass_at = 0;
#endif
    for (;;) {
        s_passes++;
        uint32_t now = now_ms();
#if RADAR_OVERLAY
        {
            const int64_t t = esp_timer_get_time();
            if (pass_at) {
                const uint32_t g = (uint32_t)((t - pass_at) / 1000);
                if (g > gap_max) { gap_max = g; gap_fp = pass_fp; }
                if (g > 100u) gap_long[pass_fp]++;
            }
            pass_at = t;
            pass_fp = s_fp;
        }
#endif
        ui_cmd_t cmd;
        memset(&cmd, 0, sizeof cmd);

        int ev = button_poll(now);
#if LCD_PROFILES
        /* a short BOOT press starts the screen as the next CYD revision: on the touch alignment
         * page (the first thing after flashing) or in the first seconds after power on, both say
         * so on the screen. held on the alignment page it still skips the alignment */
        if (ev == BTN_SHORT && (s_ui.view == VIEW_CAL || !s_ui.started)) {   // started: latched, the clock's wrap can't reopen it
            int at = 0;
            while (at < LCD_PROFILES - 1 && ORDER[at] != screen) at++;
            screen = ORDER[(at + 1) % LCD_PROFILES];
            pick_screen(screen, now, "BOOT");
            ev = 0;
        }
        if (s_screen_set >= 0) {                       // the site says which
            screen = s_screen_set;
            s_screen_set = -1;
            pick_screen(screen, now, "the site");
        }
#endif
        if (ev) ui_button(&s_ui, ev == BTN_LONG ? 2 : 1, &cmd);
        int key = keys_poll();                         // the e-paper boards' dial and keys, 0 elsewhere
#if DISP_EPD
        if (!key && s_key_said) {                      // or one said on the console
            key = s_key_said;
            s_key_said = 0;
            s_key_site = 1;
        }
#endif
#if DISP_EPD
        /* paper: a key pressed prints its third of the keys' strip black first, drawn on top in a second; the pass
         * after that picture takes it and the screen is printed whole ("change the colour for a second... then
         * refresh the screen"). keys pressed meanwhile go in with it, one print for them all */
        if (s_key_n && s_key_shown) {
            for (int i = 0; i < s_key_n; i++) {
                ui_key(&s_ui, s_key_wait[i], &cmd);
                ESP_LOGI(TAG, "key %d: look %d, view %d, range %g", s_key_wait[i], s_ui.cfg.look, s_ui.view, (double)s_ui.cfg.range);
            }
            s_key_n = 0;
            s_key_shown = 0;
            disp_full_next();
            paper_due(now, 1);
        }
        /* the dial and MENU are gathered: each press says what it asks for in its third at once (drawn on top), and
         * after PEND_MS with none it is taken, one print for them all; asked back to where it was, nothing
         * ("200-150-100... stopped for two seconds, it is applied") */
        if (ui_pend_due(&s_ui, now)) {
            const int changed = ui_pend_take(&s_ui, &cmd);
            ESP_LOGI(TAG, "keys taken after the quiet: %s; look %d, range %g, page %d", changed ? "changed" : "as it was",
                     s_ui.cfg.look, (double)s_ui.cfg.range, s_ui.wx_page);
            paper_due(now, 1);
        }
        if (key && ui_key_pend(&s_ui, key, now, &cmd)) {
            ESP_LOGI(TAG, "key %d gathered", key);
            paper_due(now, 1);
        } else if (key) {
            if (s_key_n < (int)sizeof s_key_wait) s_key_wait[s_key_n++] = (uint8_t)key;
            s_key_shown = 0;
            ui_key_wait(&s_ui, key);
        }
#elif defined(PIN_KEY_OK)                              // keys, not paper: none yet. without keys ui_key is not linked (1.4 KB)
        if (key) {
            ui_key(&s_ui, key, &cmd);
            ESP_LOGI(TAG, "key %d: look %d, view %d, range %g", key, s_ui.cfg.look, s_ui.view, (double)s_ui.cfg.range);
        }
#endif
        if (s_skip_align) {
            s_skip_align = 0;
            if (s_ui.view == VIEW_CAL) ui_button(&s_ui, 1, &cmd);
        }
        touch_sample(1);
#if DISP_JC8012
        scrolltest(now);
#endif
#if RADAR_HAS_TOUCH
        tap_said(now);                                 // or one said on the console
#endif
        int finger = 0;                                // a sample comes every frame, with a finger or without
        for (int i = 0; i < s_nts; i++) finger |= s_ts[i].down;
        if (finger || ev || key) {                     // a finger, BOOT or a key: what the LED shows is seen, it goes out
            lock();
            light_touch(&s_light);
            unlock();
        }
        for (int i = 0; i < s_nts; i++) {
            const tsample_t *s = &s_ts[i];
#if RADAR_TUBE
            if (tube_touch(&s_ui, &cmd, s->down, (int)GFX_PX(s->x), (int)GFX_PX(s->y), s->t)) continue;
#endif
            ui_touch(&s_ui, s->down, s->x, s->y, s->rx, s->ry, s->t, &cmd);
#if DISP_JC8012
            static int s_was_down;
            if (s->down != s_was_down) { s_was_down = s->down; s_touch_edge_at = s->t; }
#endif
        }
        s_nts = 0;

        if (s_cfg_new) {                               // from the site: it is the master now
            int was = c.flip;
            lock();
            c = s_cfg;
            s_cfg_new = 0;
            unlock();
            if (c.lat != s_ui.cfg.lat || c.lon != s_ui.cfg.lon) {
                s_ui.sel = 0;                          // a new home: the plane picked is let go, and a followed one with it
                s_watch_sel = 0;
            }
            ui_set_cfg(&s_ui, &c);
            if (c.flip != was) screen_flip(c.flip);
        }
        if (s_align_ask) {                             // the site's TOUCH: the crosses, as SET's TOUCH row starts them
            s_align_ask = 0;
            ui_start_calibration(&s_ui);
        }
#if UI_DESK
        if (start_at >= 0) {                           // power on: the app it was on, as its tile opens it
            ui_start_at(&s_ui, &cmd, start_at);
            start_at = -1;
        }
        if (s_app_ask) {                               // the site's twin opened the desk or an app: as a tap on its tile
            const int app = s_app_ask - 2;
            s_app_ask = 0;
            ui_app_go(&s_ui, &cmd, app);
            s_app_told = ui_app_now(&s_ui);            // the page knows it: it asked
        }
#endif
#if DESK_SQUARE
        if (s_ship_new && !s_app_ask) {                // after the window it was picked in, which comes first
            s_ship_new = 0;
            const uint32_t ship = s_ui.sea_on ? s_ship_ask : 0;
#if RADAR_TUBE
            tube_ship_pick(&s_ui, ship);
#else
            s_ui.sea_sel = ship;
#endif
            s_ship_tell = 1;                           // said back: the site sends one that got lost again
#if DISP_EPD
            paper_due(now, 1);
#endif
        }
#endif
        if (s_turns_new) {                             // the site's: the weather's turns
            lock();
            s_ui.turn_wx = s_turn_wx;
            s_ui.turn_look = s_turn_look;
            s_turns_new = 0;
            unlock();
        }
        if (s_screen_alarm_new) {                      // the site's: ON SCREEN
            lock();
            s_ui.screen_alarm = s_screen_alarm;
            s_screen_alarm_new = 0;
            unlock();
        }
        const int again = s_turns_again;
        s_turns_again = 0;
        if (ui_turn(&s_ui, now, finger || ev || key || again, &cmd)) {   // the weather came by itself, or the look again
            ESP_LOGI(TAG, "the look turned by itself: %d", s_ui.cfg.look);
#if DISP_EPD
            disp_full_next();                          // a whole new sheet, as a key's look
            paper_due(now, 1);
#endif
        }
        if (cmd.cfg) {
            int flipped = s_ui.cfg.flip != c.flip;
            lock();
            s_ui.cfg.lat = s_cfg.lat;                  // home and its name come from s_cfg: the site, or home_find
            s_ui.cfg.lon = s_cfg.lon;
            memcpy(s_ui.cfg.place, s_cfg.place, sizeof s_ui.cfg.place);
            memcpy(s_ui.cfg.country, s_cfg.country, sizeof s_ui.cfg.country);
            s_cfg = s_ui.cfg;
            unlock();
            c = s_ui.cfg;
            dirty = now ? now : 1;
            if (flipped) screen_flip(c.flip);
        }
#if DESK_SQUARE
        if (cmd.ships) {                               // SET's SHIPS AT: a place for the fetch task to find, or home
            if (s_ui.home_text[0]) {
                lock();
                snprintf(s_home_ask, sizeof s_home_ask, "%s", s_ui.home_text);
                s_ask_ships = 1;
                unlock();
                xTaskNotifyGive(s_fetch);
            } else {
                lock();
                sea_at_t a = s_sea_at;
                unlock();
                a.own = 0;
                sea_at_set(&a);
            }
        }
        if (s_sea_at_new) {                            // the site's, the fetch task's or the HOME key's
            lock();
            s_ui.sea_at = s_sea_at;
            s_sea_at_new = 0;
            unlock();
        }
        /* before the fetch task is woken: SHIPS on the screen, or RADAR and MAP with SHIPS round home, the ships
         * under the planes. where home has none, their tables go between the seldom questions */
        s_sea_shown = s_ui.sea_on && s_ui.view == VIEW_MAIN && s_ui.cfg.look != LOOK_WEATHER;
#if RADAR_TUBE
        const int under = !UI_TUBE(&s_ui) || tube_behind();    // the tube's SET: none behind the planes
#else
        const int under = 1;
#endif
        s_sea_on = s_sea_shown || (s_ui.view == VIEW_MAIN && s_ui.cfg.look != LOOK_WEATHER && !s_ui.sea_at.own && under);
#if RADAR_BIG
        // the desk with its picture: the ships round home stand on the picture's sea, as the planes fly over it
        s_sea_on = s_sea_on || (s_ui.view == VIEW_DESK && s_ui.big.pic && !s_ui.sea_at.own);
#endif
        if (s_sea_shown || (s_sea_on && !s_sea_none)) s_sea_seen = now;
        {   // SHIPS opened at a point of its own, or left: the map goes there, or back home, at once and not a round on
            static uint8_t was_away;
            const uint8_t away = (uint8_t)(s_sea_shown && s_ui.sea_at.own);
            if (away != was_away) {
                was_away = away;
                xTaskNotifyGive(s_fetch);
            }
        }
#endif
#if RADAR_TUBE
        if (tube_map_asks()) {
            xTaskNotifyGive(s_fetch);
        }
#elif UI_DESK
        {   /* a map on the screen or not: the fetch task lets it go or makes it. before that task is woken, as the ships:
             * told after the frame, it found no map wanted, asked for the planes and the ships first, and the map of
             * an app just opened came up to 11 s on (2026-12-10) */
#if RADAR_BIG
            const uint8_t desk_map = s_ui.view == VIEW_DESK;   // the big face's desk has a map of its own: made at once
            if (desk_map != s_desk_map) {
                s_desk_map = desk_map;
                xTaskNotifyGive(s_fetch);
            }
#endif
            const int none = (!RADAR_BIG && s_ui.view == VIEW_DESK) || s_ui.view == VIEW_SKY || s_ui.view == VIEW_AIR ||
                             (s_ui.view == VIEW_MAIN && s_ui.cfg.look == LOOK_WEATHER);
            if (none && !s_map_off) s_map_off = now ? now : 1u;
            else if (!none && s_map_off) {
                s_map_off = 0;
                xTaskNotifyGive(s_fetch);
            }
            if (none && s_map.w && now - s_map_off >= MAP_OFF_MS) {
                lock();
                const int mine = !s_map_making;
                if (mine) {
                    map_release(&s_map);
                    s_map_look = 0xFF;                 // the next one waits for the desk's last frame, as a new look's
                }
                unlock();
                if (mine) ESP_LOGI(TAG, "map: let go while none is shown, heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
            }
        }
#endif
        if (cmd.refetch) xTaskNotifyGive(s_fetch);
        if (cmd.scan) net_scan_request(now);
        if (cmd.wifi) wifi_from_screen();
        if (cmd.home) {                                // typed on the screen: the fetch task finds it
            lock();
            snprintf(s_home_ask, sizeof s_home_ask, "%s", s_ui.home_text);
#if DESK_SQUARE
            s_ask_ships = 0;
#endif
            unlock();
            xTaskNotifyGive(s_fetch);
        }
        if (cmd.watch) {                               // a new watch list typed on the screen
            char text[WATCH_TEXT];
            lock();
            watch_set(&s_watch, s_ui.watch_text);
            watch_text(&s_watch, text, sizeof text);
            s_watch_asked = 0;
            unlock();
            store_save_watch(text);
            ESP_LOGI(TAG, "watch list from the screen: %s", text[0] ? text : "none");
            xTaskNotifyGive(s_fetch);
        }
        if (s_said_new) {                              // what the fetch task found: a home, a watched plane
            lock();
            snprintf(s_ui.toast, sizeof s_ui.toast, "%s", s_said);
            s_ui.toast_until = now + s_said_ms;
            s_said_new = 0;
            unlock();
        }
        if (s_watch_pick) {                            // a watched one came in range: picked, unless one is
            int planes = s_ui.cfg.look != LOOK_WEATHER;   // on the weather LIST became its WATCH: a tap took it off the list
#if UI_DESK
            planes = planes && !s_ui.sea_on;           // and over the ships their panel came out by itself
#endif
            if (planes && !s_ui.sel) s_ui.sel = s_watch_sel = s_watch_pick;
            s_watch_pick = 0;
        }
        net_scan_poll(now);
        if (dirty && now - dirty > 3000u) {           // holding + is one flash write, not twenty
            store_save_cfg(&s_ui.cfg);
            dirty = 0;
        }
        if (cmd.save_cal) store_save_cal(&s_ui.cal);
        if (s_light_new) {                             // the site's LED settings
            lock();
            s_ui.light = s_light_cfg;
            s_light_new = 0;
            unlock();
        }
        if (cmd.light) {                               // SET's LED rows
            lock();
            s_light_cfg = s_ui.light;
            unlock();
            store_save_light(&s_ui.light);
        }
        if (s_opt_new) {                               // the site's radar options
            lock();
            s_ui.opt = s_opt;
            s_opt_new = 0;
            unlock();
        }
        if (cmd.opt) {                                 // the gear's rows
            lock();
            s_opt = s_ui.opt;
            unlock();
            store_save_opt(&s_ui.opt);
        }
        if (s_help_new) {                              // counted on the map: the site's answer
            lock();
            s_ui.help = s_help;
            s_help_new = 0;
            unlock();
        }
        if (cmd.help) {                                // SET's COUNT ME
            lock();
            s_help = s_ui.help;
            unlock();
            store_save_help(s_ui.help);
        }
        if (s_bare_new) {                              // the site's: the radar's panel away or back
            lock();
            s_ui.bare = s_bare;
            s_bare_new = 0;
            unlock();
        }
        if (s_wxpage_new) {                            // the console's: the weather's page
            lock();
            s_ui.wx_page = s_wxpage;
            s_wxpage_new = 0;
            unlock();
        }
#if RADAR_TUBE
        {   // the windows' own: what the site asked for, then as they are, for a GET
            tube_own_t own;
            lock();
            const int asked = s_own_new;
            if (s_side_new) s_side_tell = 1;           // its page said back: the site sends one that got lost again
            own = s_own_ask;
            s_own_new = s_side_new = 0;
            unlock();
            if (asked) {
                const int up = s_ui.dome_up;
                s_own_told = own;                      // a setting asked is not said back, unless there is none of it
                if (tube_own_go(&s_ui, &own, now)) xTaskNotifyGive(s_fetch);
                if (s_ui.dome_up != up) store_save_dome_up(s_ui.dome_up);
            }
            tube_own(&s_ui, &own);
            if (!page_there()) s_own_told = own;       // a page that comes asks
            lock();
            s_own = own;
            unlock();
        }
#endif
        if (cmd.bare) {                                // the radar's three dots
            lock();
            s_bare = s_ui.bare;
            unlock();
            store_save_bare(s_ui.bare);
        }
        if (s_backlight_new) {                         // the site's: the screen's light
            lock();
            s_ui.backlight = s_backlight;
            s_backlight_new = 0;
            unlock();
        }
        if (cmd.backlight) {                           // SET's BACKLIGHT
            lock();
            s_backlight = s_ui.backlight;
            unlock();
            store_save_backlight(s_ui.backlight);
        }
        if (s_night_new) {                             // the site's: the night's light
            lock();
            s_ui.night = s_night;
            s_night_new = 0;
            unlock();
            sun_at = 0;                                // where the sun is: now, not in a minute
        }
        if (cmd.night) {                               // SET's NIGHT
            lock();
            s_night = s_ui.night;
            unlock();
            store_save_night(s_ui.night);
            sun_at = 0;
        }
#if RADAR_BL_GPIO6
        if (s_bl_pwm_new || cmd.bl_pwm) {              // the Waveshare 7's backlight mod: the console's, or SET's DIMMING
            lock();
            if (s_bl_pwm_new) s_ui.bl_pwm = s_bl_pwm;
            else s_bl_pwm = s_ui.bl_pwm;
            s_bl_pwm_new = 0;
            unlock();
            if (cmd.bl_pwm) store_save_bl_pwm(s_ui.bl_pwm);
            disp_bl_pwm(s_ui.bl_pwm);
            disp_backlight(light);                     // the light as it is, on the pin it is on now
        }
#endif
        if (s_alerts_new) {                            // the site's: the weather's warnings shown
            lock();
            s_ui.alerts = s_alerts;
            s_alerts_new = 0;
            unlock();
        }
        if (cmd.alerts) {                              // SET's ALERT rows
            lock();
            s_alerts = s_ui.alerts;
            unlock();
            store_save_alerts(s_ui.alerts);
        }
        if (s_units_new) {                             // the site's: the weather's units
            lock();
            s_ui.units = s_units;
            s_units_new = 0;
            unlock();
        }
        if (cmd.units) {                               // SET's UNITS rows
            lock();
            s_units = s_ui.units;
            unlock();
            store_save_units(&s_ui.units);
        }
        if (s_names_new) {                             // the site's: the map's names
            lock();
            s_ui.names = s_names;
            s_names_new = 0;
            unlock();
        }
        if (cmd.names) {                               // SET's MAP NAMES
            lock();
            s_names = s_ui.names;
            unlock();
            store_save_names(s_ui.names);
        }
        if (cmd.turns) {                               // SET's WEATHER FOR and LOOK FOR
            lock();
            s_turn_wx = s_ui.turn_wx;
            s_turn_look = s_ui.turn_look;
            unlock();
            store_save_turns(s_ui.turn_wx, s_ui.turn_look);
        }
#if UI_DESK
        if (cmd.dome_up) {                             // SKY's dome turned by a finger, as it was let go
            store_save_dome_up(s_ui.dome_up);
            ESP_LOGI(TAG, "sky: the dome turned, %d at its top", s_ui.dome_up);
        }
#if RADAR_BIG
        if (s_desk_bare_new) {                         // the site's
            lock();
            s_ui.big.bare = s_desk_bare;
            s_desk_bare_new = 0;
            unlock();
        }
        if (cmd.desk_bare) {                           // the big desk's panels put away or back (the owl's card, the map)
            lock();
            s_desk_bare = s_ui.big.bare;
            unlock();
            store_save_desk_bare(s_ui.big.bare);
            ESP_LOGI(TAG, "desk: the panels %s", s_ui.big.bare ? "put away" : "back");
        }
        if (s_desk_light_new) {                        // the light on its map, the site's
            lock();
            s_ui.big.look = s_desk_light;
            s_desk_light_new = 0;
            unlock();
        }
        if (cmd.desk_light) {                          // SET's DESK MAP
            lock();
            s_desk_light = s_ui.big.look;
            unlock();
            store_save_desk_light(s_ui.big.look);
        }
#endif
#endif
#if UI_DESK
        {   // where it is, kept once it has stayed there START_SETTLE_MS: it starts there again
            const int at = ui_start_now(&s_ui);
            if (at < 0 || at != start_seen) {
                start_seen = at;
                start_since = now;
            } else if (at != s_start && now - start_since >= START_SETTLE_MS) {
                s_start = at;
                store_save_start(at);
                ESP_LOGI(TAG, "it starts on %s%s", at ? ui_app_word((at & ~START_PANEL) - 1) : "DESK", at & START_PANEL ? " with its panel" : "");
            }
        }
        if (s_ui.map_light != s_map_light) {           // MAP's DARK and LIGHT, or the site's look: what the tile opens
            s_map_light = s_ui.map_light;
            store_save_map_light(s_map_light);
            ESP_LOGI(TAG, "map: %s", s_map_light ? "light" : "dark");
        }
#endif
#if DESK_SQUARE
        if (s_ui.map_ships != s_map_ships) {           // and its planes and ships
            s_map_ships = s_ui.map_ships;
            store_save_map_ships(s_map_ships);
            ESP_LOGI(TAG, "map: the %s on it", s_map_ships ? "ships" : "planes");
        }
#endif
        if (cmd.screen_alarm) {                        // SET's ON SCREEN
            lock();
            s_screen_alarm = s_ui.screen_alarm;
            unlock();
            store_save_screen_alarm(s_ui.screen_alarm);
        }
        if (s_pick_new) {                              // tapped on the page: picked here too
            s_pick_new = 0;
            s_ui.sel = s_sel_told = s_pick;
            s_watch_sel = 0;                           // a person's pick, if the screen's own before
        }
        if (page_there()) {                            // and what a finger did here goes there
            if (cmd.cfg || cmd.opt || cmd.help || cmd.bare || cmd.backlight || cmd.night || cmd.alerts || cmd.units || cmd.names ||
                cmd.turns || cmd.screen_alarm || cmd.bl_pwm || cmd.desk_bare || cmd.desk_light)
                say_cfg();
            if (s_ui.sel != s_sel_told || (s_sel_again && s_ui.sel)) {   // picked or let go, or one picked and a page
                s_sel_told = s_ui.sel;                 // that may know none (SKY ON): before the middle round it, MID
                printf("OWLOS SEL %06x\n", (unsigned)s_ui.sel);
            }
            s_sel_again = 0;
            if (s_ui.fol_on != s_mid_told || (s_ui.fol_on && (s_ui.fol_lat != s_mid_told_lat || s_ui.fol_lon != s_mid_told_lon))) {
                s_mid_told = s_ui.fol_on;              // the middle round a plane followed, or home: the page's twin goes there too
                s_mid_told_lat = s_ui.fol_lat;
                s_mid_told_lon = s_ui.fol_lon;
                if (s_ui.fol_on) printf("OWLOS MID %.5f %.5f\n", (double)s_ui.fol_lat, (double)s_ui.fol_lon);
                else printf("OWLOS MID HOME\n");
            }
            if (s_ui.wx_page != s_wxpage_told) {       // the weather's page, turned here or asked for: the page's twin turns too
                s_wxpage_told = s_ui.wx_page;
                printf("OWLOS WXPAGE %d\n", s_wxpage_told);
            }
#if RADAR_TUBE
            tube_own_t own;
            tube_own(&s_ui, &own);
            const int differ = tube_own_differ(&own, &s_own_told);   // turned or set here: the page's twin too
            if ((differ & TUBE_PAGES) || s_side_tell) {
                s_side_tell = 0;
                printf("OWLOS SIDE %d %d %d %d\n", own.set.page, own.set.page_wx, own.set.page_air, own.set.page_sky);
            }
            if (differ & TUBE_REST) {
                lock();
                s_own = own;
                unlock();
                say_cfg();
            }
            s_own_told = own;
#endif
            if ((s_ui.view == VIEW_CAL) != s_align_told) {   // its screen waits for crosses: the page says so
                s_align_told = s_ui.view == VIEW_CAL;
                printf("OWLOS ALIGN %d\n", s_align_told);
            }
#if UI_DESK
            const int app = ui_app_now(&s_ui);
            if (app != s_app_told) {                   // the desk or an app, opened here: the page's twin goes there too
                s_app_told = app;
                if (app < UI_APPS) printf("OWLOS APP %s\n", ui_app_word(app));
            }
#if DESK_SQUARE
            if (s_ui.sea_sel != s_ship_told || s_ship_tell) {   // a ship picked here or let go. after its window: opening one lets go
                s_ship_tell = 0;
                s_ship_told = s_ui.sea_sel;
                printf("OWLOS SEASEL %u\n", (unsigned)s_ship_told);
            }
#endif
#if DISP_EPD
            if (s_ui.desk.focus != s_focus_told) {     // the desk's card the dial is on: the page's twin frames the same one
                s_focus_told = s_ui.desk.focus;
                printf("OWLOS FOCUS %d\n", s_focus_told);
            }
#endif
            say_net(now);
#endif
        }
        uint8_t rgb[3];
        lock();
        if (cmd.light_test || s_light_test) {
            light_test(&s_light, now);
            ESP_LOGI(TAG, "LED test from %s: red, green, blue", s_light_test ? "the site" : "the screen");
            s_light_test = 0;
        }
        light_expire(&s_light, now);                   // what is over is forgotten: the clock's wrap can't relight it
        light_colour(&s_light, &s_ui.light, now, rgb);
        ui_alarm(&s_ui, light_shown(&s_light, &s_ui.light, now));   // and on the screen: the look's button, the round's rim
#if RADAR_TUBE
        s_ui.alarm_lit = (uint8_t)(light_lit(&s_light, &s_ui.light, now) + 1);   // the side's lamp: steady, no blink
#endif
        int red = light_red_gpio(&s_ui.light);
        unlock();
        led_red(red);                                  // SET's RED ON row or the site moved it
        led_set(rgb);

#if UI_DESK
        const int8_t rssi = (int8_t)net_rssi();        // the desktop's: the last net_get heard (net.c), no driver call
#endif
        lock();
        s_sky.keep = s_ui.sel;                         // the picked plane stays on the list, however far
        memcpy(&s_ui.snap, &s_sky, sizeof s_sky);
        net_t *n = &s_ui.net;
        n->configured = s_sec.ssid[0] != 0;
        n->has_key = s_sec.key[0] != 0;
        n->demo = (uint8_t)s_demo_on;
        n->wifi = (uint8_t)net_up();
        n->why = (uint8_t)net_why();
        net_ssid(n->ssid, sizeof n->ssid);
        snprintf(n->server, sizeof n->server, "%s", s_server);
        n->http = s_http;
        n->fetched = s_fetched;
        n->utc = net_utc();
        net_sources(n->src, &n->bytes_in, &n->bytes_out);   // the desktop's lines, and what came and went
#if UI_DESK
        n->rssi = rssi;
#endif
#if RADAR_DESK3D
        n->ram_free = (uint32_t)heap_caps_get_free_size(MALLOC_CAP_8BIT);   // for the owl's card
        n->ram_least = (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
#endif
        s_ui.watch = s_watch;                          // SET says what the watched planes do
        memcpy(s_ui.newest, s_newest, sizeof s_ui.newest);   // and ABOUT what the site has
        memcpy(s_ui.home_cc, s_home_cc, sizeof s_ui.home_cc);   // the weather's units, AUTO: home's country's own
        s_ui.wx = s_wx_cur >= 0 ? &s_wx[s_wx_cur] : NULL;     // the WEATHER look's forecast, the one not being filled
#if DESK_SQUARE
        /* the ships left the screen a while ago, or home has none to stand under the planes: their memory back.
         * s_sea_seen stops while either is so (above) */
        int sea_gone = 0;
        if (s_sea && !s_sea_filling && now - s_sea_seen > SEA_KEEP_MS) {
            free(s_sea);
            s_sea = NULL;
            s_sea_cur = -1;
            sea_gone = 1;
        }
        s_ui.sea = s_sea && s_sea_cur >= 0 ? &s_sea[s_sea_cur] : NULL;   // the desk's SHIPS, the table not being filled
#if RADAR_TUBE
        s_ui.sea_wx = s_sea_wx_cur >= 0 ? &s_sea_wx[s_sea_wx_cur] : NULL;     // and the weather there
#endif
#endif
        unlock();
#if DESK_SQUARE
        if (sea_gone) ESP_LOGI(TAG, "ships: their tables let go, heap %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
#endif
        follow(now);
        net_ip(n->ip, sizeof n->ip);
        int naps = 0;
        n->scan = (uint8_t)net_scan_get(n->aps, &naps);   // what the WiFi page shows
        n->n_aps = (uint8_t)naps;
        lock();                                        // the list may change on the console's task
        for (int k = 0; k < naps; k++) n->aps[k].kept = nets_find(&s_nets, n->aps[k].ssid) != NULL;
        unlock();

#if DISP_HELPER
        /* the second core draws every view and every look, the strips only read (ui_frame sets up what
         * they share). the 3.5" (pairs, no PSRAM): the radar's and the weather's looks only, with their
         * pages, the square maps want its memory. it is kept through those pages: taken at the radar and
         * given back at every page, its 38 KB cut the heap into pieces the map's tiles then could not use */
#if DISP_HELPER_HALF || CONFIG_SPIRAM
        helper_set(1);
#else
        helper_set(s_ui.cfg.look == LOOK_RADAR || s_ui.cfg.look == LOOK_WEATHER);
#endif
        const int pair = !DISP_HELPER_HALF && s_helper;  // every other strip is the second core's
        const int step = pair ? 2 * DISP_STRIP : DISP_STRIP;
#elif !RADAR_OVERLAY
        const int step = DISP_STRIP;
#endif
#if DISP_EPD
        if (!paper_due(now, ev || key)) {              // the rest of the pass is the frame's: the log, the stats
            esp_task_wdt_reset();
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
#endif
        int64_t t0 = esp_timer_get_time();
#if DESK_SQUARE
        air_step(now);                                 // WIFI SCAN's heard frames put together, before the frame shows them
#endif
#if RADAR_TUBE
        if (tube_waits(&s_ui)) {                       // it asks for its memory now, and no page is drawn before it
            page_sig_give();
        }
        const int tube = tube_frame(&s_ui, now, s_bg_busy);
        if (tube < 0) s_bg_view = -1;                  // on the glass is none of the pages
        if (tube <= 0) frame_layered(now);
#elif RADAR_OVERLAY
        frame_layered(now);
#else
        ui_frame(&s_ui, now);
        int hold = 0;                                  // paper: a new screen waits for its map, the old one stays
#if DISP_EPD
        if (paper_new_sheet) {                         // a new map on the paper's sheet: printed whole, its greys too
            paper_new_sheet = 0;
            disp_full_next();
        }
        hold = paper_hold || paper_still;              // a page printed whole only: nothing between its prints
        if (paper_hold) paper_due(now, 1);             // looked at again in a quarter of a second
#endif
#if DISP_HELPER
        uint32_t waited = 0;                           // this frame's, for where the halves' strips are cut
#endif
        for (int sy0 = 0; !hold && sy0 < GFX_PH; sy0 += step) {
            canvas_t cv = { work, sy0, sy0 + DISP_STRIP <= GFX_PH ? DISP_STRIP : GFX_PH - sy0, 0, 0, 0, 0 };
#if DISP_HELPER
            const int y1 = sy0 + DISP_STRIP, under = pair && y1 < GFX_PH;
            const int half = DISP_HELPER_HALF && s_helper && cv.h > 1;
            const int top = !half ? cv.h : s_half_top < cv.h ? s_half_top : cv.h / 2;
            if (under) {                               // the strip under it, on the other core meanwhile
                s_help_cv.y0 = y1;
                s_help_cv.h = y1 + DISP_STRIP <= GFX_PH ? DISP_STRIP : GFX_PH - y1;
                xSemaphoreGive(s_help_go);
            } else if (half) {                         // the lower half of this one, into this canvas
                s_help_cv = (canvas_t){ work + top * GFX_PW, sy0 + top, cv.h - top, 1, 0, 0, 0 };
                xSemaphoreGive(s_help_go);
            }
            canvas_t mine = { work, sy0, top, 0, 0, 0, 0 };  // this core's: the strip, or its upper half
            ui_strip(&s_ui, &mine);
            if (under || half) {
                uint32_t tw = now_us();
                xSemaphoreTake(s_help_done, portMAX_DELAY);
                tw = now_us() - tw;
                s_help_wait_us += tw;
                waited += tw;
            }
            uint32_t ts = now_us();
            if (under) disp_strip2(&cv, s_help_cv.h);  // both in one transfer
            else disp_strip(&cv);                      // halves: both of them, as one strip
#else
            ui_strip(&s_ui, &cv);
            uint32_t ts = now_us();
            disp_strip(&cv);                           // packs it to 565, waits for the strip before to be out
#endif
            s_send_us += now_us() - ts;
            touch_sample(0);
        }
        if (!hold) disp_frame_end();
#if DISP_HELPER
        /* halves: the cut a row lower when this core waited for the second over 1.5 ms of the frame, a row
         * higher when it hardly waited at all, the second core may have then. a quarter of a strip at least */
        if (DISP_HELPER_HALF && s_helper) {
            if (waited > 1500u && s_half_top < DISP_STRIP * 3 / 4) s_half_top++;
            else if (waited < 300u && s_half_top > DISP_STRIP / 4) s_half_top--;
        }
#endif
#endif
        busy_us += (uint32_t)(esp_timer_get_time() - t0);
        frames++;
#if DISP_EPD
        if (s_key_n && !hold) s_key_shown = 1;       // the keys' thirds went out black: the next pass takes them
        /* the page's key answered on the glass: its third printed (the dial and MENU, gathered), or the screen it
         * opened printed whole. the next one may come: one said during a print would take this one's place */
        if (s_key_site && !s_key_n && !hold) {
            s_key_site = 0;
            printf("OWLOS KEY READY\n");
        }
#endif
        /* the weather's warnings: one that came or got worse this frame (ui_frame worked them out) lights the
         * LED, which stays lit as SET's HOW LONG says; "while it lasts" is while any is up */
        if (s_ui.alert_new) {                          // what, how much and in how many hours: nothing of where
            static const char *const KIND[WXA_KINDS] = { "storm", "pressure", "air", "radiation" };
            const wx_alert_t *a = &s_ui.alert;
            for (int k = 0; k < WXA_KINDS; k++) {
                if (!(s_ui.alert_new & (1u << k))) continue;
                char v[24];
                if (k == WXA_STORM && a->thunder) snprintf(v, sizeof v, "thunder");
                else if (k == WXA_STORM) snprintf(v, sizeof v, "gusts %d km/h", a->value[k]);
                else if (k == WXA_PRESSURE) snprintf(v, sizeof v, "%+.1f hPa", (double)a->value[k] / 10.0);
                else if (k == WXA_AIR) snprintf(v, sizeof v, "index %d", a->value[k]);
                else snprintf(v, sizeof v, "%d nSv/h", a->value[k]);
                ESP_LOGI(TAG, "weather warning: %s, %s, %s in %d h", KIND[k], a->level[k] >= WXA_RED ? "red" : "amber", v, a->hour[k]);
            }
        }
        lock();
        if (s_ui.alert_new) light_event(&s_light, LIGHT_WEATHER, now);
        light_hold(&s_light, LIGHT_WEATHER, wx_alert_worst(&s_ui.alert) >= 0, now);
        unlock();
        /* the night: the sun 3 degrees under the horizon at home, about a quarter of an hour after sunset
         * till as long before sunrise. worked out once a minute from the time the network gave, half a
         * degree either way so a sun that hangs at the edge does not blink the screen. no time: day */
        if (RADAR_HAS_DIM && s_ui.night && (!sun_at || now - sun_at >= 60000u)) {
            sun_at = now ? now : 1;
            const uint32_t utc = net_utc();
            const int was = dark;
            if (utc) {
                const float el = sun_elevation(s_ui.cfg.lat, s_ui.cfg.lon, utc);
                dark = dark ? el < -2.5f : el < -3.5f;
            }
            if (dark != was) ESP_LOGI(TAG, "the sun at home: %s", dark ? "down, the night's light" : "up, the day's light");
        }
        /* the light: up from dark at the start, then to SET's BACKLIGHT, or NIGHT while the sun is down
         * if that is dimmer, when either changes, 10% a frame. where it does not turn down, full as before.
         * the 7B at once: each step is a write to the light's chip, which acknowledged every one of a fade and
         * still left some undone, the light late or never at the new level (issue #21, its owner's log) */
        int light_to = ui_backlight_pct(s_ui.backlight);
        if (dark && s_ui.night && ui_backlight_pct(s_ui.night) < light_to) light_to = ui_backlight_pct(s_ui.night);
        if (!RADAR_HAS_DIM) light_to = 100;
#if RADAR_DIM_PICTURE
        /* no wire to GPIO 6: the light is on, the picture itself is drawn that much darker, from the next frame on. at once,
         * not 10% a frame: the tube makes its colours again for each */
        const int k = s_ui.bl_pwm ? 256 : gfx_k_of(light_to);
        if (k != s_ui.dim_k) {
            s_ui.dim_k = (uint16_t)k;
            gfx_k = (uint16_t)k;
            ESP_LOGI(TAG, "the picture drawn at %d of 256", k);
        }
        if (!s_ui.bl_pwm) light_to = 100;
#endif
        if (light != light_to) {
            if (RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600) light = light_to;
            else if (light < light_to) light = light + 10 < light_to ? light + 10 : light_to;
            else light = light - 10 > light_to ? light - 10 : light_to;
            disp_backlight(light);
            if (light == light_to) ESP_LOGI(TAG, "the screen's light: %d%%", light);   // once a change, when it is there
        }

        if (now - t_stat >= 10000u) {
            uint32_t f = frames ? frames : 1;
            ESP_LOGI(TAG, "%u fps, %u ms a frame, view %d, %d planes, heap %u", (unsigned)(frames * 1000u / (now - t_stat)),
                     (unsigned)(busy_us / 1000u / f), s_ui.view, s_ui.snap.n, (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));
#if RADAR_OVERLAY
            {
                char by[160];
                int at = 0;
                for (int k = 0; k < FP_N; k++)
                    if (gap_long[k]) at += snprintf(by + at, sizeof by - (size_t)at, " %s %u", FP_NAME[k], (unsigned)gap_long[k]);
                by[at] = 0;
                uint32_t reused, fresh;
                net_get_stats(&reused, &fresh);
                ESP_LOGI(TAG, "pacing: longest gap between ui passes %u ms (fetch: %s); over 100 ms:%s; lock: %u waits, %u ms "
                         "the longest (held by %s, fetch: %s), %u ms in all; net: %u requests on a kept connection, %u connections made",
                         (unsigned)gap_max, FP_NAME[gap_fp], at ? by : " none", (unsigned)s_lw_n, (unsigned)(s_lw_max_us / 1000u),
                         s_lw_by[0] ? s_lw_by : "-", FP_NAME[s_lw_fp], (unsigned)(s_lw_sum_us / 1000u), (unsigned)reused, (unsigned)fresh);
#if DISP_JC8012
                ps_log();
                builder_log();
#endif
                gap_max = 0;
                memset(gap_long, 0, sizeof gap_long);
                s_lw_max_us = s_lw_sum_us = s_lw_n = 0;
                s_lw_by = "";
            }
#endif
#if CONFIG_SPIRAM
            // the heap above counts the PSRAM too: what the WiFi, the second core and the AES under TLS want is this
            ESP_LOGI(TAG, "RAM %u free, %u in one piece, %u at the least", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL));
#endif
#if DISP_JC8012 && CONFIG_FREERTOS_USE_TRACE_FACILITY
            static uint8_t s_mem_n;
            if (s_mem_n++ % 6 == 0) mem_report();
#endif
            const uint32_t *pr = s_ui.prof;                // where a frame's time goes, ms: what to make faster
            ESP_LOGI(TAG, "ms a frame: background %u, disc %u, compass %u, planes %u, panel %u, the rest %u, "
                          "sending %u, touch %u",
                     (unsigned)(pr[0] / 1000u / f), (unsigned)(pr[1] / 1000u / f), (unsigned)(pr[2] / 1000u / f),
                     (unsigned)(pr[3] / 1000u / f), (unsigned)(pr[4] / 1000u / f), (unsigned)(pr[5] / 1000u / f),
                     (unsigned)(s_send_us / 1000u / f), (unsigned)(s_touch_us / 1000u / f));
#if DISP_HELPER
            if (s_helper && DISP_HELPER_HALF)          // the layers above are this core's strips only
                ESP_LOGI(TAG, "the second core draws: waited for it %u ms a frame, its stack %u bytes free, %d rows of %d this core's",
                         (unsigned)(s_help_wait_us / 1000u / f), (unsigned)uxTaskGetStackHighWaterMark(s_helper), s_half_top, DISP_STRIP);
            else if (s_helper)
                ESP_LOGI(TAG, "the second core draws: waited for it %u ms a frame, its stack %u bytes free",
                         (unsigned)(s_help_wait_us / 1000u / f), (unsigned)uxTaskGetStackHighWaterMark(s_helper));
            s_help_wait_us = 0;
#endif
#if RADAR_TUBE
            tube_log();
#endif
#if RADAR_OVERLAY
            ESP_LOGI(TAG, "moving layer: %u ms a frame to make; background: %u frames, %u ms each",
                     (unsigned)(s_top_us / 1000u / f), (unsigned)s_bg_frames,
                     (unsigned)(s_bg_frames ? s_bg_us / 1000u / s_bg_frames : 0));
#if DISP_JC8012
            ESP_LOGI(TAG, "touch: %u backgrounds given up, %u radar presses drawn at once", (unsigned)s_bg_cancels, (unsigned)s_mp_draws);
            s_bg_cancels = s_mp_draws = 0;
#endif
#if DISP_JC8012
            if (s_ui.view != VIEW_MAIN)
                ESP_LOGI(TAG, "page: %u looks, %u with nothing changed, %u bands sent (%d a whole page), last change at byte %u of ui_t; "
                              "finger down/up to the glass: %u times, %u ms on average (%u before the drawing began), %u at most; %u rectangles",
                         (unsigned)s_page_passes, (unsigned)s_page_skips, (unsigned)s_page_sent, PAGE_BANDS, (unsigned)s_sig_off,
                         (unsigned)s_lat_n, (unsigned)(s_lat_n ? s_lat_sum / s_lat_n : 0),
                         (unsigned)(s_lat_n ? s_lat_wait / s_lat_n : 0), (unsigned)s_lat_max, (unsigned)s_rects);
            s_rects = 0;
            s_page_sent = 0;
            s_lat_n = s_lat_sum = s_lat_max = s_lat_wait = 0;
            {
                uint32_t gn, gl;
                disp_scroll_stats(&gn, &gl);
                if (s_ui.view != VIEW_MAIN || gn)
                    ESP_LOGI(TAG, "scrolling: list drawn %u times (%u ms), %u drags, %u passes dragging before the list was ready, "
                                  "%u chunks gathered, %u gathered late%s",
                             (unsigned)s_sc_renders, (unsigned)(s_sc_render_us / 1000), (unsigned)s_sc_starts, (unsigned)s_sc_unready,
                             (unsigned)gn, (unsigned)gl, disp_copier_ok() ? "" : ", THE GDMA COPIER IS GONE");
                s_sc_renders = s_sc_render_us = s_sc_drags = s_sc_starts = s_sc_unready = 0;
            }
#else
            if (s_page_passes)
                ESP_LOGI(TAG, "page: %u looks, %u with nothing changed, last change at byte %u of ui_t", (unsigned)s_page_passes,
                         (unsigned)s_page_skips, (unsigned)s_sig_off);
#endif
            s_page_passes = s_page_skips = 0;
            if (!UI_TUBE(&s_ui)) {
                ovl_stats_t os;
                ovl_stats(&os, 1);
                ESP_LOGI(TAG, "moving layer: %u panel frames, %u made, %u never shown, %u too full, %u words at most",
                         (unsigned)os.frames, (unsigned)os.built, (unsigned)os.skipped, (unsigned)os.overflow,
                         (unsigned)os.words_max);
                ESP_LOGI(TAG, "moving layer: %u busiest rows a layer made whole beforehand", (unsigned)(os.built ? os.busy / os.built : 0));
                ESP_LOGI(TAG, "moving layer: %u chunks composed beforehand on this core, %u of them used by the fill",
                         (unsigned)os.pre_made, (unsigned)os.pre_used);
                ovl_log_chunks();
                ESP_LOGI(TAG, "rows lost by where the beam was, 12 3 6 9 o'clock and between: %u %u %u | %u %u %u | %u %u %u | %u %u %u",
                         (unsigned)os.late_by_beam[0], (unsigned)os.late_by_beam[1], (unsigned)os.late_by_beam[2],
                         (unsigned)os.late_by_beam[3], (unsigned)os.late_by_beam[4], (unsigned)os.late_by_beam[5],
                         (unsigned)os.late_by_beam[6], (unsigned)os.late_by_beam[7], (unsigned)os.late_by_beam[8],
                         (unsigned)os.late_by_beam[9], (unsigned)os.late_by_beam[10], (unsigned)os.late_by_beam[11]);
                ESP_LOGI(TAG, "moving layer in the fill: sweep %u us a frame, layer %u us a frame, %u words a frame, "
                              "%u rows with the sweep alone",
                         (unsigned)(os.frames ? os.beam_cyc / CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ / os.frames : 0),
                         (unsigned)(os.frames ? os.layer_cyc / CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ / os.frames : 0),
                         (unsigned)(os.frames ? os.words / os.frames : 0), (unsigned)os.layer_dropped);
            }
            disp_log();
            s_top_us = s_bg_us = s_bg_frames = 0;
            // the 7B's backlight is said again in disp_log, with what the board reports round it
#endif
            memset(s_ui.prof, 0, sizeof s_ui.prof);
            /* a reset from here on knows how long this run was. seconds from the 64-bit clock: now / 1000 came round
             * after 49.7 days, and from then on was saved at every pass of this, every 10 s (the 2026-11-27 review) */
            const uint32_t up_s = (uint32_t)(esp_timer_get_time() / 1000000);
            if (up_s - s_ran_kept >= 60u) {
                s_ran_kept = up_s;
                store_save_ran(s_ran_kept);
            }
            s_send_us = s_touch_us = 0;
            frames = 0;
            busy_us = 0;
            t_stat = now;
        }
        esp_task_wdt_reset();
#if RADAR_OVERLAY
        /* till the next panel frame starts (ovl.c). a frame begun while this pass ran is let go: the pass
         * always waits for a fresh one, so this core is always free for part of a frame. with many planes
         * the moving layer takes longer than a frame, and with the fetch task's TLS the core had no time
         * left for its idle task: the watchdog restarted the board (2026-11-11). the layer then changes
         * every second or third panel frame; the sweep keeps every one, the fill draws it from the clock */
        PS_MARK(PS_REST);                              // after the drawing: the LED, the log, the stats
        busy_off(BUSY_UI);
#if RADAR_TUBE
        if (tube > 0) {                                // a picture of the tube has waited for its panel frame already
            busy_on(BUSY_UI);
            continue;
        }
#endif
        ulTaskNotifyTake(pdTRUE, 0);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(50));
        busy_on(BUSY_UI);
        PS_MARK(PS_WAIT);
#if DISP_JC8012
        ps_pass_end();
#endif
#else
        vTaskDelay(1);
#endif
    }
}

void app_main(void)
{
#ifdef PIN_AMP_EN
    // a speaker's amplifier on the board: off from the start, its enable left floating may hum
    gpio_set_level(PIN_AMP_EN, 0);
    gpio_config_t amp = { .pin_bit_mask = 1ULL << PIN_AMP_EN, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&amp);
#endif
#if RADAR_OVERLAY
    logbuf_start();                                    // (chipguyhere) the log no longer waits for the UART
#endif
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    s_reset = reset_name(esp_reset_reason());
    s_ran_s = store_load_ran();
    store_save_ran(0);
    ESP_LOGI(TAG, "started after: %s; the run before lasted %u s%s", s_reset, (unsigned)s_ran_s,
             s_ran_s ? "" : " (under a minute, or not known)");

    s_lock = xSemaphoreCreateMutex();
    s_say = xSemaphoreCreateMutex();
    if (!store_load_cfg(&s_cfg)) fr_cfg_defaults(&s_cfg);
    store_load_secrets(&s_sec);
    store_load_nets(&s_sec, &s_nets);
    char watch[WATCH_TEXT];
    store_load_watch(watch, sizeof watch);
    watch_set(&s_watch, watch);
    store_load_light(&s_light_cfg);
    store_load_opt(&s_opt);
    s_help = (uint8_t)store_load_help();
    s_bare = (uint8_t)store_load_bare();
    s_backlight = (uint8_t)store_load_backlight();
    s_night = (uint8_t)store_load_night();
#if RADAR_BL_GPIO6
    s_bl_pwm = (uint8_t)store_load_bl_pwm();
#endif
    s_alerts = (uint8_t)store_load_alerts();
    store_load_units(&s_units);
    s_names = (uint8_t)store_load_names();
#if DESK_SQUARE
    store_load_sea_at(&s_sea_at);
#endif
#if UI_DESK
    s_dome_up = (int16_t)store_load_dome_up();
#if RADAR_BIG
    s_desk_bare = (uint8_t)store_load_desk_bare();
    s_desk_light = (uint8_t)store_load_desk_light();
#endif
    s_start = store_load_start();
    const int light = store_load_map_light();          // never kept: CLASSIC left up was the light map
    s_map_light = (uint8_t)(light < 0 ? s_cfg.look == LOOK_CLASSIC : light);
#endif
#if DESK_SQUARE
    s_map_ships = (uint8_t)store_load_map_ships();
#endif
    store_load_turns(&s_turn_wx, &s_turn_look);
    s_screen_alarm = (uint8_t)store_load_screen_alarm();
    s_demo_on = !s_sec.ssid[0];                         // no WiFi set: the demo from the first frame
    sky_init(&s_sky, s_cfg.lat, s_cfg.lon);
    demo_init(&s_demo, range_km(&s_cfg), esp_random());
    tiles_init();
    deskpic_init();                                    // the big face's kept desk picture, for home as it is
    map_mem = iram_first;
    map_scratch = s_fetch_buf.map;                     // the fetch task's own buffer while it reads a tile
#if DISP_LCD_DSI
    disp_board_up();                                   // the Tab5: the radio's power switch, before the WiFi asks for it
#endif
#if RADAR_OVERLAY
    screen_early();
#endif
    net_start(&s_nets);                                // up even without settings: a SET then just connects
    /* the TLS handshake runs on the fetch task, and the map is made there. one core (the C3): it
     * gets the screen's priority, the two take turns a tick each. under the screen it had less
     * than a millisecond a frame, a map took it over ten seconds and IDLE starved into the watchdog */
#if DISP_JC8012 || DISP_S3_LAYER
    /* a flash write asks once which partition runs, and that first asking freezes the cache: from a
     * stack in the PSRAM it is an assert (esp_cache_utils.c), the 7" restarting at its first new map
     * tile. asked here, on app_main's own stack, the answer is kept, and the fetch task's tile writes
     * and the console's settings never ask again */
    (void)esp_ota_get_running_partition();
    /* (chipguyhere) its stack in the PSRAM: 12 KB the internal RAM has not got to spare. with XIP
     * from PSRAM a flash write leaves the cache on, so a stack there is safe (spi_flash_os_func_app.c) */
    if (xTaskCreatePinnedToCoreWithCaps(fetch_task, "fetch", 12288, NULL, 4, &s_fetch, 0, MALLOC_CAP_SPIRAM) != pdPASS)
#endif
    xTaskCreatePinnedToCore(fetch_task, "fetch", 12288, NULL, portNUM_PROCESSORS > 1 ? 4 : 5, &s_fetch, 0);
#if RADAR_OVERLAY
    /* the Waveshare 7/7B: the second core is the panel's (its fill follows every chunk's copy down
     * the rows and lays the moving layer over them); the drawing goes on the first, beside the WiFi */
    xTaskCreatePinnedToCore(ui_task, "ui", 8192, NULL, 5, NULL, 0);
#else
    xTaskCreatePinnedToCore(ui_task, "ui", 8192, NULL, 5, NULL, portNUM_PROCESSORS > 1 ? 1 : 0);
#endif
    /* the console last, and READY with it: the site sends its SET the moment it reads READY. said
     * before, the SET was lost (no console yet) or notified a fetch task not made yet (an assert) */
    console_start(on_line);
    say_ready();
}
