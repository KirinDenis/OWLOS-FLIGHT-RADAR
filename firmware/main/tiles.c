/* the kept tiles, see tiles.h. the partition is a ring: a tile starts on a 4 KB sector with a
 * 32 byte header, its PNG follows. the header is written last, so a download cut short leaves
 * no tile. the sectors are erased just before the writing reaches them, and the tiles they held
 * are forgotten then. at power on the headers are read back: the newest one says where to go on */
#include "tiles.h"
#include "gfx.h"        // CORE_BIG
#include <stdio.h>
#include <string.h>
#include "net.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_timer.h"
#if RADAR_TUBE
#include <stdlib.h>
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#endif

static const char *TAG = "tiles";

#define SECTOR    4096u
#define MAGIC     0x544D534Fu          /* "OSMT" */
#define HEAD      32u
#define MAX_TILE  (160u * 1024u)       /* a tile bigger than this is not kept */
#define MAX_KEPT  128

typedef struct { uint32_t magic; int32_t z, x, y; uint32_t len, seq, spare[2]; } head_t;
typedef struct { int16_t z; int32_t x, y; uint32_t off, len, seq; } kept_t;

static const esp_partition_t *s_part;
static uint32_t s_end;                 /* the ring's end: the partition, less the desk's room */

#if RADAR_BIG
/* the desk's picture (deskpic.c): DESK_HEAD for its header and camera, then its packed frame, up to 5/8 of the glass's
 * pixels (165 to 231 KB measured at 800 x 480, of 375 KB unpacked); in whole 64 KB blocks */
#define DESK_ROOM ((DESK_HEAD + (uint32_t)GFX_PW * (uint32_t)GFX_PH * 5u / 8u + 0xFFFFu) & ~0xFFFFu)
#elif RADAR_DESK3D
/* the small boards' (deskpic_small.c): all of the glass's pixels and 1 KB for the colours and the blocks' sizes, so even
 * a picture that does not pack at all has room. a town at a wide range took 41 KB of the 2.8"'s 75 */
#define DESK_ROOM ((DESK_HEAD + (uint32_t)GFX_PW * (uint32_t)GFX_PH + 1024u + 0xFFFFu) & ~0xFFFFu)
#else
#define DESK_ROOM 0u
#endif
static CORE_BIG kept_t s_kept[MAX_KEPT];
static int      s_n;
static uint32_t s_wp, s_seq;           // where the next tile goes, and its number

static uint32_t up4k(uint32_t v) { return (v + SECTOR - 1) & ~(SECTOR - 1); }

/* the tube's two tasks read kept tiles while the fetch task writes new ones over the oldest: what is kept where, and the
 * sectors under it, are one task's at a time. on the other boards one task does both */
#if RADAR_TUBE
static SemaphoreHandle_t s_tl;
static void lock(void) { if (s_tl) xSemaphoreTake(s_tl, portMAX_DELAY); }
static void unlock(void) { if (s_tl) xSemaphoreGive(s_tl); }
#else
static void lock(void) { }
static void unlock(void) { }
#endif

/* out of the flash, 4 KB at a time. the driver reads into the PSRAM by way of the internal RAM, up to 16 KB of it at once
 * or all there is in one piece: with the tube up, two maps being read left the WiFi 0.5 KB (the 7", 2026-12-21) */
static int from_flash(uint32_t at, void *to, uint32_t n)
{
#if RADAR_TUBE
    for (; n > SECTOR; at += SECTOR, to = (uint8_t *)to + SECTOR, n -= SECTOR) {
        if (esp_partition_read(s_part, at, to, SECTOR) != ESP_OK) return 0;
    }
#endif
    return esp_partition_read(s_part, at, to, n) == ESP_OK;
}

static int find(const tile_id_t *t)
{
    for (int i = 0; i < s_n; i++)
        if (s_kept[i].z == t->z && s_kept[i].x == t->x && s_kept[i].y == t->y) return i;
    return -1;
}

static void forget(int i) { s_kept[i] = s_kept[--s_n]; }

static void keep(const head_t *h, uint32_t off)
{
    if (s_n == MAX_KEPT) {                             // full: the oldest goes
        int old = 0;
        for (int i = 1; i < s_n; i++) if (s_kept[i].seq < s_kept[old].seq) old = i;
        forget(old);
    }
    s_kept[s_n++] = (kept_t){ (int16_t)h->z, h->x, h->y, off, h->len, h->seq };
}

int tiles_init(void)
{
#if RADAR_TUBE
    if (!s_tl) s_tl = xSemaphoreCreateMutex();
#endif
    s_part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "tiles");
    if (!s_part) { ESP_LOGW(TAG, "no tiles partition: no map"); return 0; }
#if RADAR_BIG || RADAR_DESK3D
    s_end = s_part->size >= 4u * DESK_ROOM ? s_part->size - DESK_ROOM : s_part->size;   // tiles kept past it are let go
#else
    s_end = s_part->size;                              // no desk's room here (DESK_ROOM 0): the ring is the partition
#endif
    uint32_t newest = 0, total = 0;
    for (uint32_t off = 0; off + HEAD <= s_end; ) {
        head_t h;
        if (esp_partition_read(s_part, off, &h, sizeof h) != ESP_OK) break;
        if (h.magic != MAGIC || !h.len || h.len > MAX_TILE || off + HEAD + h.len > s_end) { off += SECTOR; continue; }
        keep(&h, off);
        total += h.len;
        if (h.seq >= newest) { newest = h.seq; s_wp = up4k(off + HEAD + h.len); }
        off = up4k(off + HEAD + h.len);
    }
    s_seq = newest + 1;
    if (s_wp >= s_end) s_wp = 0;
    ESP_LOGI(TAG, "%d tiles kept, %u KB of %u KB", s_n, (unsigned)(total / 1024), (unsigned)(s_end / 1024));
    return 1;
}

#if RADAR_BIG || RADAR_DESK3D
const esp_partition_t *tiles_desk_room(uint32_t *off, uint32_t *size)
{
    if (!s_part || s_end == s_part->size) {
        return NULL;
    }
    *off = s_end;
    *size = s_part->size - s_end;
    return s_part;
}
#endif

int tiles_have(const tile_id_t *t)
{
    lock();
    const int have = find(t) >= 0;
    unlock();
    return have;
}

void tiles_drop(const tile_id_t *t)
{
    lock();
    int i = find(t);
    if (i >= 0) {
        /* its header's magic cleared in the flash (a write turns bits from 1 to 0 without an erase): the
         * scan at power on passes it by, so it is not kept again after a restart either */
        const uint32_t zero = 0;
        esp_partition_write(s_part, s_kept[i].off, &zero, sizeof zero);
        forget(i);
    }
    unlock();
}

#if RADAR_TUBE
uint8_t *tiles_copy(const tile_id_t *t, uint8_t *room, uint32_t size, uint32_t *len)
{
    uint8_t *png = NULL;
    lock();
    const int i = s_part ? find(t) : -1;
    if (i >= 0) {
        *len = s_kept[i].len;
        png = *len <= size ? room : heap_caps_malloc(*len, MALLOC_CAP_SPIRAM);
        if (png && !from_flash(s_kept[i].off + HEAD, png, *len)) {
            if (png != room) {
                free(png);
            }
            png = NULL;
        }
    }
    unlock();
    return png;
}
#endif

int tiles_open(const tile_id_t *t, tile_src_t *s)
{
    int i = find(t);
    if (i < 0) return 0;
    *s = (tile_src_t){ s_kept[i].off + HEAD, s_kept[i].len, 0 };
    return 1;
}

int tiles_read(void *src, uint8_t *buf, int cap)
{
    tile_src_t *s = src;
    uint32_t n = s->len - s->at;
    if (n > (uint32_t)cap) n = (uint32_t)cap;
    if (!n || !from_flash(s->off + s->at, buf, n)) return 0;
    s->at += n;
    return (int)n;
}

/* --- writing one as it downloads --- */

typedef struct { uint32_t start, at, erased; int bad, big; } writer_t;   // big: past MAX_TILE

/* tiles too big to keep, the last few: not asked for again. one was downloaded whole every 15 s, said "came
 * broken" and held back every tile after it in the plan (the 2026-11-27 review) */
#define BIG_KEPT 8
static tile_id_t s_big[BIG_KEPT];
static int       s_nbig;

static int is_big(const tile_id_t *t)
{
    for (int i = 0; i < s_nbig && i < BIG_KEPT; i++)
        if (s_big[i].z == t->z && s_big[i].x == t->x && s_big[i].y == t->y) return 1;
    return 0;
}

// the room for a tile: from the write point, or from the start when the end is too near
static void w_begin(writer_t *w)
{
    if (s_wp + HEAD + MAX_TILE > s_end) s_wp = 0;
    *w = (writer_t){ s_wp, s_wp + HEAD, s_wp, 0, 0 };
}

static int w_put(writer_t *w, const void *data, uint32_t n)
{
    if (w->bad) return 0;
    if (w->at + n > w->start + HEAD + MAX_TILE) { w->bad = w->big = 1; return 0; }
    while (w->erased < w->at + n) {                    // the next sector, and the tiles in it go
        lock();
        for (int i = s_n - 1; i >= 0; i--)
            if (s_kept[i].off < w->erased + SECTOR && s_kept[i].off + HEAD + s_kept[i].len > w->erased) forget(i);
        unlock();                                      // nobody finds them now, and who was reading one is done
        if (esp_partition_erase_range(s_part, w->erased, SECTOR) != ESP_OK) { w->bad = 1; return 0; }
        w->erased += SECTOR;
    }
    if (esp_partition_write(s_part, w->at, data, n) != ESP_OK) { w->bad = 1; return 0; }
    w->at += n;
    return 1;
}

static int w_end(writer_t *w, const tile_id_t *t)
{
    uint32_t len = w->at - w->start - HEAD;
    if (w->bad || len < 8) return 0;
    head_t h = { MAGIC, t->z, t->x, t->y, len, s_seq++, { 0, 0 } };
    if (esp_partition_write(s_part, w->start, &h, sizeof h) != ESP_OK) return 0;
    lock();
    keep(&h, w->start);
    unlock();
    s_wp = up4k(w->at);
    if (s_wp >= s_end) s_wp = 0;
    return 1;
}

/* the tile server said no (HTTP 403 or 429): none asked of it for a while, a minute the first time and twice as long
 * at each no after it, half an hour at most. its policy asks a client it refused to back off
 * (operations.osmfoundation.org/policies/tiles). a tile that comes ends it. the fetch task's alone */
#define NO_FIRST_MS 60000u
#define NO_MOST_MS  1800000u
static uint32_t s_no_ms, s_no_at;                      // the wait (0: none) and when it began

int tiles_fetch(const tile_id_t *t, int n, int (*next)(int got))
{
    if (!s_part || !net_up()) return 0;
    static char url[96], buf[1024];
    esp_http_client_handle_t h = NULL;
    const uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
    int got = 0, fresh = 0, stop = s_no_ms && now - s_no_at < s_no_ms;   // refused a while ago: the kept ones counted
    for (int k = 0; k < n; k++) {
        if (tiles_have(&t[k])) { got++; continue; }
        if (next && !next(got)) break;
        if (stop || is_big(&t[k]) || !map_url(&t[k], url, sizeof url)) continue;   // after a stop the rest are counted, not asked for
        int status = 0, whole = 0, big = 0;
        for (int attempt = 0; attempt < 2; attempt++) {    // the server may have closed the kept connection
            if (h && esp_http_client_set_url(h, url) != ESP_OK) {
                /* the new address not taken (no memory for it): the client would ask for the last tile
                 * again, and that one would be kept under this tile's name for good. a new client */
                esp_http_client_close(h);
                esp_http_client_cleanup(h);
                h = NULL;
            }
            if (!h) {
#if RADAR_TUBE
                net_let_go();                          // the planes' connections: under an open app a tile found no 17 KB beside them
#endif
                esp_http_client_config_t c = {
                    .url = url,
                    .crt_bundle_attach = esp_crt_bundle_attach,
                    .timeout_ms = 9000,
                    .user_agent = NET_USER_AGENT,
                    .buffer_size = 2048,
                    .buffer_size_tx = 1024,
                    .keep_alive_enable = true,
                };
                h = esp_http_client_init(&c);
                if (!h) return got;
                esp_http_client_set_header(h, "Accept", "image/png");
            }
            whole = 0;
            status = 0;
            writer_t w;
            int64_t length;
            int came = 0;                                   // the tile's bytes, for the desktop's OSM line
            const uint32_t asked = net_note_ask(NSRC_OSM, (int)strlen(url) + (int)strlen(NET_USER_AGENT) + 80);
            if (esp_http_client_open(h, 0) == ESP_OK && (length = esp_http_client_fetch_headers(h)) >= 0) {
                status = esp_http_client_get_status_code(h);
                if (status == 200 && length > (int64_t)MAX_TILE) {
                    /* too big by its own Content-Length (0: not said, chunked): known before a byte is read. it was
                     * known only after 160 KB came over TLS and as many of the kept tiles' sectors were erased,
                     * after every restart again (the review of 2026-12-02). the connection goes, the body unread */
                    big = 1;
                    s_big[s_nbig++ % BIG_KEPT] = t[k];
                    ESP_LOGW(TAG, "%s is %lld bytes, over %u KB: left out", url, (long long)length, MAX_TILE / 1024u);
                } else if (status == 200) {
                    w_begin(&w);
                    int r;
                    while (!w.bad && (r = esp_http_client_read(h, buf, sizeof buf)) > 0) {
                        w_put(&w, buf, (uint32_t)r);
                        came += r;
                    }
                    whole = !w.bad && esp_http_client_is_complete_data_received(h) && w_end(&w, &t[k]);
                    big = w.big;
                    if (whole) { got++; fresh++; s_no_ms = 0; }
                    else if (big) {
                        s_big[s_nbig++ % BIG_KEPT] = t[k];
                        ESP_LOGW(TAG, "%s is over %u KB: left out", url, MAX_TILE / 1024u);
                    } else {
                        ESP_LOGW(TAG, "%s came broken", url);
                    }
                } else {
                    esp_http_client_flush_response(h, NULL);
                    ESP_LOGW(TAG, "%s: HTTP %d", url, status);
                }
            }
            net_note_answer(NSRC_OSM, status, came, asked);
            /* anything but a whole tile: a new connection for the next one. a tile cut short (the
             * memory short for TLS) leaves TLS without its buffers, and the next request written into
             * it crashed the 3.5" (LoadProhibited, a memcpy to NULL) */
            if (!whole) {
                esp_http_client_close(h);
                esp_http_client_cleanup(h);
                h = NULL;
            }
            if (status) break;                              // no answer at all: once more, on the new one
        }
        if (!status || (status == 200 && !whole && !big) || status == 403 || status == 429) {
            /* no answer twice, a tile cut short, or the server says no: the rest wait for the next round.
             * asked one by one, a server that said nothing cost 18 s a tile and held the planes back for
             * minutes, and on the 3.5" each tile cut short (TLS short of memory) cost two handshakes more */
            ESP_LOGW(TAG, "a tile did not come (HTTP %d): the others wait for the next round", status);
            stop = 1;
            if (status == 403 || status == 429) {
                s_no_ms = !s_no_ms ? NO_FIRST_MS : s_no_ms < NO_MOST_MS / 2u ? s_no_ms * 2u : NO_MOST_MS;
                s_no_at = (uint32_t)(esp_timer_get_time() / 1000);
                ESP_LOGW(TAG, "the tile server said no: none asked of it for %u s", (unsigned)(s_no_ms / 1000u));
            }
        }
    }
    if (h) {
        esp_http_client_close(h);
        esp_http_client_cleanup(h);
    }
    if (fresh) ESP_LOGI(TAG, "%d new tiles, %d kept in all", fresh, s_n);
    return got;
}
