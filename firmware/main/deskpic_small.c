/* the small boards' desk picture (0.20, config.h RADAR_DESK3D): the site's 3D map of home under the desk, on a board with
 * no memory for it. it goes into the flash part by part as it comes, still packed, and is drawn from there: a strip of the
 * screen unpacks the blocks it touches (core/ui_smalldesk.c). nothing of it stays in the memory but where its blocks are.
 * the console's words are the big face's (deskpic.c has them all, and what each answers); what differs here:
 *  - BEGIN takes the old picture off the glass: the new one is written over it. one cut short leaves none, and the desk
 *    has its own floor then
 *  - END checks what lies in the flash, block by block, before it is shown
 *  - the ground's rows go to the flash as they come, and the header last: a picture with no header is none
 * the room is the last of the tiles' partition (tiles.c tiles_desk_room): DESK_HEAD for the header and the ground, then
 * the packed frame (site/map/js/deskpic.js: 0x03, the colours, LZ4 blocks of 4096 pixels). all of it is mapped for
 * reading once, at power on */
#include "deskpic.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "mbedtls/base64.h"
#include "gfx.h"
#include "lz4_block.h"
#include "tiles.h"
#include "ui.h"

#if RADAR_DESK3D

static const char *TAG = "deskpic";

#define BLOCK   4096                                   /* the pixels' numbers an LZ4 block */
#define BLOCKS  ((GFX_PW * GFX_PH + BLOCK - 1) / BLOCK)
#define SECTOR  4096u
#define GIVES   720u                                   /* the picture's bytes a line, given back: 960 of base64 */
#define MAGIC   0x53504944u                            /* "DIPS" */
#define HEIGHTS 256u                                   /* the ground's rows, from here in the room's head */

typedef struct {
    uint32_t magic;                                    /* written last */
    uint32_t w, h, len, crc;                           /* the packed frame, DESK_HEAD on from the room's start */
    float    lat, lon;                                 /* the home it was made for */
    uint32_t day;
    uint32_t n;                                        /* the ground: n x n heights from HEIGHTS on, int16 */
    float    x0, z0, step, per_km, m[16];
} head_t;
_Static_assert(sizeof(head_t) <= HEIGHTS, "the header before the ground");
_Static_assert(HEIGHTS + BIGCAM_N * BIGCAM_N * 2 <= DESK_HEAD, "the ground in the room's head");

static const esp_partition_t *s_part;
static uint32_t       s_off, s_size;                   /* the room in it */
static const uint8_t *s_map;                           /* and mapped: NULL, no room for a picture */
static head_t         s_head;                          /* the picture there now; len 0: none that is whole */
static uint32_t       s_at[BLOCKS];                    /* where its blocks start in the frame, at their two bytes of size */
static smallpic_t     s_show;

static uint32_t s_len, s_got, s_crc, s_erased;         /* the one coming: its bytes, those here, their CRC, the room cleared */
static int      s_day;

static uint8_t s_part_in[800];                         /* a console line's base64 is at most 760 bytes */
static char    s_said[1024];

static const uint8_t *frame(void) { return s_map + DESK_HEAD; }
static uint32_t two(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }

static void say_err(const char *why)
{
    printf("OWLOS ERR DESKPIC %s\n", why);
}

/* --- the desk's side: the picture read out of the flash (ui.h smallpic_t) --- */
static void colours(uint32_t pal[256])
{
    const uint8_t *p = frame();
    const int np = p[1];
    memset(pal, 0, 256 * sizeof pal[0]);
    for (int k = 0; k < np; k++) {
        const int c = p[2 + 2 * k] << 8 | p[3 + 2 * k], r = c >> 11 & 31, g = c >> 5 & 63, b = c & 31;
        pal[k] = (uint32_t)((r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2));
    }
}

static int block(int b, uint8_t *to)
{
    const int want = b < BLOCKS - 1 ? BLOCK : GFX_PW * GFX_PH - (BLOCKS - 1) * BLOCK;
    const uint8_t *p = frame() + s_at[b];
    const uint32_t f = two(p), size = f & 0x7FFFu;
    if (f & 0x8000u) {                                 // kept as it was: packed it would not have been smaller
        memcpy(to, p + 2, (size_t)want);
        return want;
    }
    return lz4_block_decompress(p + 2, (int)size, to, want) == want ? want : 0;
}

/* the frame in the flash walked through, each block unpacked once: NULL and s_at filled, or what is wrong with it */
static const char *check(uint32_t len)
{
    const uint8_t *p = frame();
    if (len < 4 || p[0] != 0x03 || !p[1]) {
        return "not a picture 0x03";
    }
    const int np = p[1];
    uint32_t o = 2u + 2u * (uint32_t)np;
    if (o + 2 > len || two(p + o) != BLOCKS) {
        return "its blocks are not this picture's";
    }
    o += 2;
    for (int b = 0; b < BLOCKS; b++) {
        s_at[b] = o;
        if (o + 2 > len) {
            return "cut short at a block";
        }
        o += 2 + (two(p + o) & 0x7FFFu);
        if (o > len) {
            return "cut short in a block";
        }
    }
    uint8_t *to = malloc(BLOCK);
    if (!to) {
        return "no memory to check it";
    }
    const char *why = NULL;
    for (int b = 0; b < BLOCKS && !why; b++) {
        const int n = block(b, to);
        if (!n) {
            why = "a block that does not unpack";
        }
        for (int i = 0; i < n && !why; i++) {
            if (to[i] >= np) {
                why = "a pixel past the palette";
            }
        }
    }
    free(to);
    return why;
}

/* off the glass, and no frame drawn from it any more: what it lies in may be written over */
static void hide(void)
{
    smalldesk_picture(NULL);
    main_drawn();
}

/* the picture s_head tells of under the desk, its planes with it once its ground is there */
static void show(int grounded)
{
    s_show = (smallpic_t){ .colours = colours, .block = block, .lat = s_head.lat, .lon = s_head.lon, .day = (int)s_head.day,
                           .x0 = s_head.x0, .z0 = s_head.z0, .step = s_head.step, .per_km = s_head.per_km,
                           .n = grounded ? (int)s_head.n : 0, .y = (const int16_t *)(s_map + HEIGHTS) };
    memcpy(s_show.m, s_head.m, sizeof s_show.m);
    smalldesk_picture(&s_show);
}

/* --- the flash --- */
static int kept(void)
{
    return s_map && ((const head_t *)s_map)->magic == MAGIC;
}

static int for_home(void)
{
    float lat = 0.0f, lon = 0.0f;
    main_home(&lat, &lon);
    return fabsf(lat - s_head.lat) <= 1e-4f && fabsf(lon - s_head.lon) <= 1e-4f;
}

/* no picture in the room from now on: the header's magic to 0 where it is (a 1 bit may go to 0 without clearing) */
static void forget(void)
{
    const uint32_t none = 0;
    if (kept()) {
        esp_partition_write(s_part, s_off, &none, sizeof none);
    }
    s_head.len = 0;
}

static void begin(const char *a)
{
    int w = 0, h = 0;
    unsigned long len = 0;
    char look[8] = "";
    const int got = sscanf(a, "%d %d %lu %7s", &w, &h, &len, look);
    if (got < 3 || len < 4) {
        say_err("BEGIN wants w h bytes");
        return;
    }
    if (w != GFX_PW || h != GFX_PH) {
        say_err("not this glass's size");
        return;
    }
    if (!s_map || len > s_size - DESK_HEAD) {
        say_err("bigger than its room in the flash");
        return;
    }
    hide();
    forget();
    s_len = (uint32_t)len;
    s_got = s_crc = s_erased = 0;
    s_day = got == 4 && !strcmp(look, "DAY");
    printf("OWLOS DESKPIC OK 0\n");
}

/* a part of it: at crc base64. each sector is cleared as the writing reaches it */
static void part(const char *a)
{
    char *e = NULL;
    const unsigned long at = strtoul(a, &e, 10);
    const unsigned long crc = e && *e == ' ' ? strtoul(e + 1, &e, 16) : 0;
    if (!e || *e != ' ') {
        say_err("a part wants at crc base64");
        return;
    }
    size_t got = 0;
    if (at != s_got || mbedtls_base64_decode(s_part_in, sizeof s_part_in, &got, (const unsigned char *)e + 1, strlen(e + 1)) ||
        esp_rom_crc32_le(0, s_part_in, (uint32_t)got) != (uint32_t)crc) {
        printf("OWLOS ERR DESKPIC AT %u\n", (unsigned)s_got);
        return;
    }
    if (got > s_len - s_got) {
        say_err("more than BEGIN said");
        return;
    }
    while (s_erased < s_got + got) {
        if (esp_partition_erase_range(s_part, s_off + DESK_HEAD + s_erased, SECTOR) != ESP_OK) {
            say_err("the flash would not erase");
            return;
        }
        s_erased += SECTOR;
    }
    if (esp_partition_write(s_part, s_off + DESK_HEAD + s_got, s_part_in, got) != ESP_OK) {
        say_err("the flash would not take it");
        return;
    }
    s_crc = esp_rom_crc32_le(s_crc, s_part_in, (uint32_t)got);
    s_got += (uint32_t)got;
    printf("OWLOS DESKPIC OK %u\n", (unsigned)s_got);
}

static void end(void)
{
    if (!s_len || s_got != s_len) {
        say_err("END before all of it came");
        return;
    }
    const int64_t t0 = esp_timer_get_time();
    const char *why = esp_rom_crc32_le(0, frame(), s_len) != s_crc ? "it does not read back as it came" : check(s_len);
    const uint32_t len = s_len;
    s_len = 0;                                         // another needs its own BEGIN
    if (why) {
        say_err(why);
        return;
    }
    s_head = (head_t){ .w = GFX_PW, .h = GFX_PH, .len = len, .crc = s_crc, .day = (uint32_t)s_day };
    main_home(&s_head.lat, &s_head.lon);               // the home it is for: the board's now, which the site drew
    show(0);
    const int ms = (int)((esp_timer_get_time() - t0) / 1000);
    const unsigned free_kb = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024);
    ESP_LOGI(TAG, "the desk's picture%s: %dx%d from %u bytes, checked in %d ms, %u KB free", s_day ? ", by day" : "", GFX_PW, GFX_PH,
             (unsigned)len, ms, free_kb);
    printf("OWLOS DESKPIC SHOWN %d %u\n", ms, free_kb);
}

/* OWLOS DESKCAM crc m0 .. m15 [k]: 1 if it came whole. the room's head is cleared for it and for its ground */
static int cam_line(const char *a)
{
    char *e = NULL;
    const unsigned long crc = strtoul(a, &e, 16);
    if (!s_head.len || !e || *e != ' ') {
        return 0;
    }
    const char *q = e + 1;
    if (esp_rom_crc32_le(0, (const uint8_t *)q, (uint32_t)strlen(q)) != (uint32_t)crc) {
        return 0;
    }
    float m[16];
    for (int k = 0; k < 16; k++) {
        m[k] = strtof(q, &e);
        if (e == q) {
            return 0;
        }
        q = e;
    }
    const float per_km = strtof(q, &e);                // none (a test's sender): zoom 13's, a unit a km
    hide();                                            // the ground its planes stand on goes
    if (esp_partition_erase_range(s_part, s_off, DESK_HEAD) != ESP_OK) {
        return 0;
    }
    memcpy(s_head.m, m, sizeof m);
    s_head.per_km = e != q && per_km > 0.0f ? per_km : 1.0f;
    s_head.n = 0;
    show(0);
    return 1;
}

/* OWLOS DESKGND n x0 z0 step j crc <base64>: its row j, into the flash, or -1 if it came wrong */
static int ground_line(const char *a)
{
    char *e = NULL;
    const long n = strtol(a, &e, 10);
    const float x0 = strtof(e, &e), z0 = strtof(e, &e), step = strtof(e, &e);
    const long j = strtol(e, &e, 10);
    const unsigned long crc = strtoul(e, &e, 16);
    if (!s_head.len || *e != ' ' || n < 2 || n > BIGCAM_N || j < 0 || j >= n || !(step > 0.0f)) {
        return -1;
    }
    size_t got = 0;
    if (mbedtls_base64_decode(s_part_in, sizeof s_part_in, &got, (const unsigned char *)e + 1, strlen(e + 1)) || got != (size_t)n * 2 ||
        esp_rom_crc32_le(0, s_part_in, (uint32_t)got) != (uint32_t)crc ||
        esp_partition_write(s_part, s_off + HEIGHTS + (uint32_t)(j * n) * 2u, s_part_in, got) != ESP_OK) {
        return -1;
    }
    s_head.n = (uint32_t)n;
    s_head.x0 = x0;
    s_head.z0 = z0;
    s_head.step = step;
    return (int)j;
}

/* the ground's last row: the header after it, its magic the last of all, and the planes on the picture */
static void keep(void)
{
    s_head.magic = 0xFFFFFFFFu;                        // as cleared: what is written over it after
    const uint32_t magic = MAGIC;
    if (esp_partition_write(s_part, s_off, &s_head, sizeof s_head) != ESP_OK ||
        esp_partition_write(s_part, s_off, &magic, sizeof magic) != ESP_OK) {
        printf("OWLOS DESKPIC NOT KEPT the flash would not take it\n");
        return;
    }
    s_head.magic = MAGIC;
    show(1);
    ESP_LOGI(TAG, "the picture kept, %u bytes, with its camera", (unsigned)s_head.len);
    printf("OWLOS DESKPIC KEPT %u\n", (unsigned)s_head.len);
}

/* --- given back, for the board's twin on the site --- */
static void say_part(const char *head, const uint8_t *p, uint32_t n)
{
    size_t got = 0;
    if (mbedtls_base64_encode((unsigned char *)s_said, sizeof s_said, &got, p, n)) {
        say_err("a part too long");
        return;
    }
    printf("%s %08lx %s\n", head, (unsigned long)esp_rom_crc32_le(0, p, n), s_said);
}

static void give(const char *a)
{
    char head[112];
    if (!kept() || !s_head.len) {
        say_err("none is kept");
        return;
    }
    if (!strcmp(a, "CAM")) {
        int n = 0;
        for (int i = 0; i <= 16; i++) {
            n += snprintf(s_said + n, sizeof s_said - (size_t)n, "%s%.9g", i ? " " : "", (double)(i < 16 ? s_head.m[i] : s_head.per_km));
        }
        printf("OWLOS DESKCAM %08lx %s\n", (unsigned long)esp_rom_crc32_le(0, (const uint8_t *)s_said, (uint32_t)n), s_said);
        return;
    }
    if (!strncmp(a, "GND ", 4)) {
        const int j = atoi(a + 4), n = (int)s_head.n;
        if (j < 0 || j >= n) {
            say_err("no such row");
            return;
        }
        snprintf(head, sizeof head, "OWLOS DESKGND %d %.9g %.9g %.9g %d", n, (double)s_head.x0, (double)s_head.z0, (double)s_head.step, j);
        say_part(head, s_map + HEIGHTS + j * n * 2, (uint32_t)n * 2);
        return;
    }
    const uint32_t at = (uint32_t)strtoul(a, NULL, 10);
    if (at >= s_head.len) {
        say_err("no such part");
        return;
    }
    snprintf(head, sizeof head, "OWLOS DESKPIC PART %lu", (unsigned long)at);
    say_part(head, frame() + at, s_head.len - at < GIVES ? s_head.len - at : GIVES);
}

void deskpic_init(void)
{
    s_part = tiles_desk_room(&s_off, &s_size);
    esp_partition_mmap_handle_t handle;
    const void *p = NULL;
    if (!s_part || esp_partition_mmap(s_part, s_off, s_size, ESP_PARTITION_MMAP_DATA, &p, &handle) != ESP_OK) {
        ESP_LOGW(TAG, "no room for the desk's picture");
        return;
    }
    s_map = p;
    if (!kept()) {
        return;
    }
    const int64_t t0 = esp_timer_get_time();
    memcpy(&s_head, s_map, sizeof s_head);
    const char *why = s_head.w != GFX_PW || s_head.h != GFX_PH || s_head.len > s_size - DESK_HEAD || s_head.n < 2 || s_head.n > BIGCAM_N ?
                      "it is not this glass's" : esp_rom_crc32_le(0, frame(), s_head.len) != s_head.crc ? "it does not read whole" : check(s_head.len);
    if (why) {
        ESP_LOGW(TAG, "the kept picture is not put up: %s", why);
        s_head.len = 0;
        return;
    }
    show(1);                                           // for another home the desk leaves it alone (ui_smalldesk.c)
    ESP_LOGI(TAG, "the kept picture under the desk again%s, from %u bytes, in %d ms", s_head.day ? ", by day" : "", (unsigned)s_head.len,
             (int)((esp_timer_get_time() - t0) / 1000));
}

int deskpic_line(const char *line)
{
    if (!strncmp(line, "OWLOS DESKCAM ", 14)) {
        printf(cam_line(line + 14) ? "OWLOS DESKCAM OK\n" : "OWLOS ERR DESKCAM AGAIN\n");
        return 1;
    }
    if (!strncmp(line, "OWLOS DESKGND ", 14)) {
        const int j = ground_line(line + 14);
        if (j < 0) {
            printf("OWLOS ERR DESKGND AGAIN\n");
            return 1;
        }
        printf("OWLOS DESKGND OK %d\n", j);
        if (j == (int)s_head.n - 1) {
            keep();
        }
        return 1;
    }
    if (strncmp(line, "OWLOS DESKPIC", 13)) {
        return 0;
    }
    const char *a = line + 13;
    if (!strcmp(a, " SIZE")) {
        const int have = kept() && s_head.len;
        printf("OWLOS DESKPIC SIZE %d %d %u %d %d %08lx %lu %d %d\n", GFX_PW, GFX_PH, s_map ? (unsigned)(s_size - DESK_HEAD) : 0u, have, BIGCAM_N,
               have ? (unsigned long)s_head.crc : 0ul, have ? (unsigned long)s_head.len : 0ul, have && s_head.day == 1, have && for_home());
    } else if (!strncmp(a, " GET ", 5)) {
        give(a + 5);
    } else if (!strncmp(a, " BEGIN ", 7)) {
        begin(a + 7);
    } else if (!strcmp(a, " END")) {
        end();
    } else if (!strcmp(a, " OFF")) {
        hide();
        forget();
        printf("OWLOS DESKPIC OFF\n");
    } else if (a[0] != ' ' || !s_len) {
        say_err("no BEGIN before it");
    } else {
        part(a + 1);
    }
    return 1;
}

#endif
