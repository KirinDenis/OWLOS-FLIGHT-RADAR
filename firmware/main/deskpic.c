/* the desk's picture on the big face (0.19): the site's 3D map of home as the browser draws it, packed there (format
 * 0x03: a palette of at most 255 colours, then the pixels' numbers in LZ4 blocks of 4096; site/map/js/deskpic.js),
 * sent on the console a line at a time, each answered so the sender waits for it:
 *   OWLOS DESKPIC SIZE               what the desk wants                   OWLOS DESKPIC SIZE w h room kept n crc len day here
 *   OWLOS DESKPIC BEGIN w h bytes    room for it                           OWLOS DESKPIC OK 0
 *   OWLOS DESKPIC at crc <base64>    the part from byte at, its CRC-32      OWLOS DESKPIC OK <bytes so far>
 *   OWLOS DESKPIC END                unpacked, under the desk               OWLOS DESKPIC SHOWN <ms> <PSRAM free KB>
 *   OWLOS DESKPIC OFF                the desk's own map again, none kept    OWLOS DESKPIC OFF
 *   OWLOS DESKPIC GET at             the kept one back, a part a time      OWLOS DESKPIC PART at crc <base64>
 *   OWLOS DESKPIC GET CAM            its camera                            OWLOS DESKCAM, as it is sent here
 *   OWLOS DESKPIC GET GND j          its ground's row j                    OWLOS DESKGND, as it is sent here
 *   OWLOS DESKPIC SHOTS 1|0          a test's: its planes on the background too, for OWLOS SHOT
 * and after it the camera it was drawn with, so the planes can be put on it (ui.h bigcam_t):
 *   OWLOS DESKCAM crc m0 .. m15 k    projection times view, three.js's; k the scene's units a km (the site's perKm:
 *                                    1 at zoom 13, less for a board's wider range)          OWLOS DESKCAM OK
 *   OWLOS DESKGND n x0 z0 step j crc <base64>   the ground's row j of n, n int16 low byte first
 *                                                                           OWLOS DESKGND OK j
 * at the ground's last row the planes come on and the picture is kept with its camera: OWLOS DESKPIC KEPT bytes, or
 * OWLOS DESKPIC NOT KEPT why. the camera's CRC is over its numbers as they are written, the row's over its bytes; a
 * line that came wrong is OWLOS ERR DESKCAM AGAIN or OWLOS ERR DESKGND AGAIN, and is sent again.
 * an error is OWLOS ERR DESKPIC and why; a part that came short or changed (the UART drops bytes while the tiles are
 * written to the flash), or not the one wanted next, is OWLOS ERR DESKPIC AT <bytes so far>: the sender goes on from
 * there. the CRC is zlib's (hex). room: the most a packed frame may be to be kept, 0 none; kept: 1 if one is; n: the
 * most points a side the ground's grid may have (BIGCAM_N). crc, len, day: the kept one's, 0 none; here: 1 if it was made
 * for home as it is now. by them a page that has not sent it knows it has it not, and asks for it for its twin.
 * it is kept in the tiles' partition, its last sectors (tiles.c tiles_desk_room): DESK_HEAD with the camera and a
 * header, written last so a picture cut short is never taken for one, the packed frame after it. at power on it goes
 * under the desk again if home is still the one it was made for, and the desk shows it only while home is that one.
 * BEGIN's last word may be DAY: the map drawn by day keeps its own colours, under darker glass (ui_bigdesk.c); without
 * it the picture is the night's, which the 7" paints in the board's colour. a board from before DAY reads the three
 * numbers and leaves the word. its blocks are unpacked by lz4_block.c */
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

#if RADAR_BIG

static const char *TAG = "deskpic";

#define BLOCK  4096                                     /* the pixels' numbers an LZ4 block, as deskpic.js packs them */
#define MOST   (1024 * 1024)                            /* a packed frame bigger than this is not a picture of ours */
#define SECTOR 4096u
#define GIVES  720u                                     /* the picture's bytes a line, given back: 960 of base64 */
#define MAGIC  0x43495044u                              /* "DPIC" */

static uint8_t  *s_in;                                  /* the packed frame as it comes, or as it is read back */
static size_t    s_len, s_got;
static int       s_w, s_h;
static float     s_lat, s_lon;                          /* the home it is for */
static int       s_day, s_day_in;                       /* drawn by day: the picture shown, the one coming (BEGIN's DAY) */
static uint32_t *s_pic;                                 /* 256 colours (0x00RRGGBB), then w * h numbers. never let go:
                                                           the other core may be drawing the desk from it */
static int       s_pic_n;                               /* the numbers it has room for */
static uint32_t *s_frost;                               /* the picture frosted (core bigdesk_frost), as s_pic never let go */
static CORE_BIG bigcam_t s_cam;                         /* the camera, handed on at its ground's last row */

/* what the room's first sector keeps, written last */
typedef struct {
    uint32_t magic;
    uint32_t w, h, len, crc;                            /* the packed frame from the room's second sector on, its CRC-32 */
    float    lat, lon;                                  /* the home it was made for */
    bigcam_t cam;
    uint32_t day;                                       /* 1: drawn by day. a header from before it has the erased 0xFFFFFFFF */
} kept_t;
static CORE_BIG kept_t s_kept;
_Static_assert(sizeof(kept_t) <= DESK_HEAD, "the header and its camera in the room's head");
static int s_frame_kept;                                /* this picture's frame is in the flash: its header may follow */

static void say_err(const char *why)
{
    printf("OWLOS ERR DESKPIC %s\n", why);
}

/* a colour of the palette, RGB565 as the site sends it, as the canvas has one */
static uint32_t wide(int c)
{
    const int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    return (uint32_t)(((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2));
}

/* a packed picture, format 0x03, into the palette and the numbers, n of them: NULL, or why not */
static const char *unpack(const uint8_t *p, size_t len, uint32_t *pal, uint8_t *idx, int n)
{
    if (len < 4 || p[0] != 0x03) {
        return "not a picture 0x03";
    }
    const int np = p[1];
    size_t o = 2;
    if (np == 0 || o + (size_t)np * 2 + 2 > len) {
        return "cut short in the palette";
    }
    for (int k = 0; k < 256; k++) {
        pal[k] = 0;
    }
    for (int k = 0; k < np; k++) {
        pal[k] = wide(p[o] << 8 | p[o + 1]);
        o += 2;
    }
    const int blocks = p[o] | p[o + 1] << 8;
    o += 2;
    if (blocks != (n + BLOCK - 1) / BLOCK) {
        return "its blocks are not this picture's";
    }
    for (int b = 0; b < blocks; b++) {
        if (o + 2 > len) {
            return "cut short at a block";
        }
        const int f = p[o] | p[o + 1] << 8, size = f & 0x7FFF;
        const int want = n - b * BLOCK < BLOCK ? n - b * BLOCK : BLOCK;
        o += 2;
        if (o + (size_t)size > len) {
            return "cut short in a block";
        }
        uint8_t *dst = idx + (size_t)b * BLOCK;
        if (f & 0x8000) {                               // a block kept as it was: packed it would not have been smaller
            if (size != want) {
                return "a block kept whole of the wrong size";
            }
            memcpy(dst, p + o, (size_t)size);
        } else if (lz4_block_decompress(p + o, size, dst, want) != want) {
            return "a block that does not unpack";
        }
        o += (size_t)size;
    }
    for (int i = 0; i < n; i++) {
        if (idx[i] >= np) {
            return "a pixel past the palette";
        }
    }
    return NULL;
}

/* the packed frame in s_in into the picture under the desk, frosted for the windows' glass: NULL, or why not */
static const char *show(void)
{
    const int n = s_w * s_h;
    uint32_t *p = s_pic;
    if (!p || s_pic_n < n) {
        p = heap_caps_malloc(256 * sizeof(uint32_t) + (size_t)n, MALLOC_CAP_SPIRAM);
        if (!p) {
            return "no room for the picture";
        }
    }
    /* the one shown off the glass first, and the frames under way drawn: a frame drawn while its memory or its
     * frost's was written showed the old picture and the new one in bits */
    if (s_pic) {
        bigdesk_picture(NULL, NULL, 0.0f, 0.0f, 0);
        main_drawn();
    }
    if (p != s_pic) {                                   // a bigger one: the old one is kept, not let go (see s_pic)
        s_pic = p;
        s_pic_n = n;
    }
    if (!s_frost) {
        s_frost = heap_caps_malloc((size_t)bigdesk_frost_size() * sizeof(uint32_t), MALLOC_CAP_SPIRAM);
    }
    const char *why = unpack(s_in, s_len, s_pic, (uint8_t *)(s_pic + 256), n);
    if (why) {
        bigdesk_picture(NULL, NULL, 0.0f, 0.0f, 0);
        return why;
    }
    if (s_frost) {
        bigdesk_frost(s_pic, s_frost);
    }
    bigdesk_picture(s_pic, s_frost, s_lat, s_lon, s_day);
    return NULL;
}

/* n bytes from the partition's at, 4 KB at a time: the driver reads into the PSRAM by way of the internal RAM */
static int room_read(const esp_partition_t *p, uint32_t at, uint8_t *to, uint32_t n)
{
    for (uint32_t k = 0; k < n; k += SECTOR) {
        if (esp_partition_read(p, at + k, to + k, n - k < SECTOR ? n - k : SECTOR) != ESP_OK) {
            return 0;
        }
    }
    return 1;
}

/* the frame as it came into the room's sectors after the first, each erased as the writing reaches it. the old header
 * goes first: a cut between here and the camera leaves no picture, never a wrong one. NULL, or why it is not kept */
static const char *keep_frame(void)
{
    s_frame_kept = 0;
    uint32_t off = 0, size = 0;
    const esp_partition_t *p = tiles_desk_room(&off, &size);
    if (!p) {
        return "no room for it in the flash";
    }
    if (DESK_HEAD + s_len > size) {
        return "bigger than its room in the flash";
    }
    if (esp_partition_erase_range(p, off, DESK_HEAD) != ESP_OK) {
        return "the flash would not erase";
    }
    for (uint32_t at = 0; at < s_len; at += SECTOR) {
        const uint32_t n = s_len - at < SECTOR ? (uint32_t)(s_len - at) : SECTOR;
        if (esp_partition_erase_range(p, off + DESK_HEAD + at, SECTOR) != ESP_OK ||
            esp_partition_write(p, off + DESK_HEAD + at, s_in + at, n) != ESP_OK) {
            return "the flash would not take it";
        }
    }
    s_kept.magic = 0;
    s_kept.w = (uint32_t)s_w;
    s_kept.h = (uint32_t)s_h;
    s_kept.len = (uint32_t)s_len;
    s_kept.crc = esp_rom_crc32_le(0, s_in, (uint32_t)s_len);
    s_kept.lat = s_lat;
    s_kept.lon = s_lon;
    s_kept.day = (uint32_t)s_day;
    s_frame_kept = 1;
    return NULL;
}

/* the header and the camera, now the ground has come: the picture is kept */
static void keep_header(void)
{
    if (!s_frame_kept) {
        printf("OWLOS DESKPIC NOT KEPT its picture is not in the flash\n");
        return;
    }
    uint32_t off = 0, size = 0;
    const esp_partition_t *p = tiles_desk_room(&off, &size);
    s_kept.cam = s_cam;
    s_kept.magic = MAGIC;
    // erased with the frame; a second camera for the same picture finds it written, so it is erased again
    if (!p || esp_partition_erase_range(p, off, DESK_HEAD) != ESP_OK || esp_partition_write(p, off, &s_kept, sizeof s_kept) != ESP_OK) {
        printf("OWLOS DESKPIC NOT KEPT the flash would not take it\n");
        return;
    }
    ESP_LOGI(TAG, "the picture kept, %u bytes, with its camera", (unsigned)s_kept.len);
    printf("OWLOS DESKPIC KEPT %u\n", (unsigned)s_kept.len);
}

/* whether a picture is kept, for any home: the header's magic */
static int kept_now(void)
{
    uint32_t off = 0, size = 0;
    const esp_partition_t *p = tiles_desk_room(&off, &size);
    uint32_t magic = 0;
    return p && esp_partition_read(p, off, &magic, sizeof magic) == ESP_OK && magic == MAGIC;
}

/* the kept one's header, if it is whole: what is given back is read from the flash by it */
static const kept_t *kept_whole(void)
{
    return s_kept.magic == MAGIC && s_kept.cam.n >= 2 && s_kept.cam.n <= BIGCAM_N && kept_now() ? &s_kept : NULL;
}

static uint8_t s_part[800];                             /* a console line's base64 is at most 760 bytes */
static CORE_BIG char s_said[1024];                      /* a part given back, in base64; the camera's numbers */

/* n bytes of s_part after head, with their CRC-32, as the site sends them */
static void say_part(const char *head, uint32_t n)
{
    size_t got = 0;
    if (mbedtls_base64_encode((unsigned char *)s_said, sizeof s_said, &got, s_part, n)) {
        say_err("a part too long");
        return;
    }
    printf("%s %08lx %s\n", head, (unsigned long)esp_rom_crc32_le(0, s_part, n), s_said);
}

/* GET at, GET CAM, GET GND j: the picture and its camera go back the way they came */
static void give(const char *a)
{
    const kept_t *k = kept_whole();
    uint32_t off = 0, size = 0;
    const esp_partition_t *p = tiles_desk_room(&off, &size);
    char head[112];
    if (!k || !p) {
        say_err("none is kept");
        return;
    }
    if (!strcmp(a, "CAM")) {
        int n = 0;
        for (int i = 0; i <= 16; i++) {
            n += snprintf(s_said + n, sizeof s_said - (size_t)n, "%s%.9g", i ? " " : "", (double)(i < 16 ? k->cam.m[i] : k->cam.per_km));
        }
        printf("OWLOS DESKCAM %08lx %s\n", (unsigned long)esp_rom_crc32_le(0, (const uint8_t *)s_said, (uint32_t)n), s_said);
        return;
    }
    if (!strncmp(a, "GND ", 4)) {
        const int j = atoi(a + 4), n = k->cam.n;
        if (j < 0 || j >= n) {
            say_err("no such row");
            return;
        }
        for (int i = 0; i < n; i++) {
            const uint16_t y = (uint16_t)k->cam.y[j * n + i];
            s_part[2 * i] = (uint8_t)y;
            s_part[2 * i + 1] = (uint8_t)(y >> 8);
        }
        snprintf(head, sizeof head, "OWLOS DESKGND %d %.9g %.9g %.9g %d", n, (double)k->cam.x0, (double)k->cam.z0, (double)k->cam.step, j);
        say_part(head, (uint32_t)n * 2);
        return;
    }
    const uint32_t at = (uint32_t)strtoul(a, NULL, 10);
    const uint32_t n = at >= k->len ? 0 : k->len - at < GIVES ? k->len - at : GIVES;
    if (!n || esp_partition_read(p, off + DESK_HEAD + at, s_part, n) != ESP_OK) {
        say_err("no such part");
        return;
    }
    snprintf(head, sizeof head, "OWLOS DESKPIC PART %lu", (unsigned long)at);
    say_part(head, n);
}

/* OFF: none at the next power on either. the magic cleared where it is, as tiles_drop does (a 1 bit may go to 0) */
static void forget(void)
{
    uint32_t off = 0, size = 0;
    const esp_partition_t *p = tiles_desk_room(&off, &size);
    s_frame_kept = 0;
    if (p && kept_now()) {
        const uint32_t magic = 0;
        esp_partition_write(p, off, &magic, sizeof magic);
    }
}

static void end(void)
{
    if (!s_in || s_got != s_len) {
        say_err("END before all of it came");
        return;
    }
    main_home(&s_lat, &s_lon);                          // the home it is for: the board's now, which the site drew
    s_day = s_day_in;
    bigdesk_camera(NULL);                              // the old camera is not this picture's: no planes till its own
    const int64_t t0 = esp_timer_get_time();
    const char *why = show();
    const int ms = (int)((esp_timer_get_time() - t0) / 1000);
    const char *not_kept = why ? NULL : keep_frame();   // into the flash while it is already on the glass
    heap_caps_free(s_in);
    s_in = NULL;
    if (why) {
        say_err(why);
        return;
    }
    if (not_kept) {
        ESP_LOGW(TAG, "the picture is not kept: %s", not_kept);
    }
    const unsigned free_kb = (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
    const unsigned big_kb = (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 1024);
    ESP_LOGI(TAG, "the desk's picture%s: %dx%d from %u bytes, unpacked in %d ms; PSRAM %u KB free, %u KB in one",
             s_day ? ", by day" : "", s_w, s_h, (unsigned)s_len, ms, free_kb, big_kb);
    printf("OWLOS DESKPIC SHOWN %d %u\n", ms, free_kb);
}

void deskpic_init(void)
{
    uint32_t off = 0, size = 0;
    const esp_partition_t *p = tiles_desk_room(&off, &size);
    if (!p || esp_partition_read(p, off, &s_kept, sizeof s_kept) != ESP_OK || s_kept.magic != MAGIC) {
        return;
    }
    float lat = 0.0f, lon = 0.0f;
    main_home(&lat, &lon);
    if (fabsf(lat - s_kept.lat) > 1e-4f || fabsf(lon - s_kept.lon) > 1e-4f) {
        ESP_LOGI(TAG, "a picture is kept for another home: the desk's own map");
        return;
    }
    if (!bigdesk_fits((int)s_kept.w, (int)s_kept.h) || s_kept.len < 4 || DESK_HEAD + s_kept.len > size || s_kept.cam.n < 2 ||
        s_kept.cam.n > BIGCAM_N) {
        ESP_LOGW(TAG, "the kept picture is not this glass's");
        return;
    }
    s_in = heap_caps_malloc(s_kept.len, MALLOC_CAP_SPIRAM);
    if (!s_in) {
        ESP_LOGW(TAG, "no room to read the kept picture");
        return;
    }
    const int64_t t0 = esp_timer_get_time();
    const char *why = !room_read(p, off + DESK_HEAD, s_in, s_kept.len) || esp_rom_crc32_le(0, s_in, s_kept.len) != s_kept.crc
                    ? "it does not read whole" : NULL;
    if (!why) {
        s_w = (int)s_kept.w;
        s_h = (int)s_kept.h;
        s_len = s_got = s_kept.len;
        s_lat = s_kept.lat;
        s_lon = s_kept.lon;
        s_day = s_kept.day == 1;                        // a header from before DAY: the night's
        s_kept.day = (uint32_t)s_day;
        why = show();
    }
    heap_caps_free(s_in);
    s_in = NULL;
    if (why) {
        ESP_LOGW(TAG, "the kept picture is not put up: %s", why);
        return;
    }
    s_cam = s_kept.cam;
    bigdesk_camera(&s_cam);
    s_frame_kept = 1;                                   // the same frame stays: a camera sent again is kept with it
    ESP_LOGI(TAG, "the kept picture under the desk again%s, %ux%u from %u bytes, in %d ms", s_day ? ", by day" : "",
             (unsigned)s_kept.w, (unsigned)s_kept.h, (unsigned)s_kept.len, (int)((esp_timer_get_time() - t0) / 1000));
}

/* OWLOS DESKCAM crc m0 .. m15 [k]: 1 if it came whole */
static int cam_line(const char *a)
{
    char *e = NULL;
    const unsigned long crc = strtoul(a, &e, 16);
    if (!e || *e != ' ') {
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
    bigdesk_camera(NULL);                              // no planes on it till its ground has come
    memcpy(s_cam.m, m, sizeof m);
    s_cam.per_km = e != q && per_km > 0.0f ? per_km : 1.0f;
    return 1;
}

/* OWLOS DESKGND n x0 z0 step j crc <base64>: its row j, or -1 if it came wrong */
static int ground_line(const char *a)
{
    char *e = NULL;
    const long n = strtol(a, &e, 10);
    const float x0 = strtof(e, &e), z0 = strtof(e, &e), step = strtof(e, &e);
    const long j = strtol(e, &e, 10);
    const unsigned long crc = strtoul(e, &e, 16);
    if (!e || *e != ' ' || n < 2 || n > BIGCAM_N || j < 0 || j >= n || !(step > 0.0f)) {
        return -1;
    }
    uint8_t row[BIGCAM_N * 2];
    size_t got = 0;
    if (mbedtls_base64_decode(row, sizeof row, &got, (const unsigned char *)e + 1, strlen(e + 1)) || got != (size_t)n * 2 ||
        esp_rom_crc32_le(0, row, (uint32_t)got) != (uint32_t)crc) {
        return -1;
    }
    s_cam.n = (int)n;
    s_cam.x0 = x0;
    s_cam.z0 = z0;
    s_cam.step = step;
    for (int i = 0; i < n; i++) {
        s_cam.y[j * n + i] = (int16_t)(row[2 * i] | row[2 * i + 1] << 8);
    }
    if (j == n - 1) {
        bigdesk_camera(&s_cam);
        ESP_LOGI(TAG, "the picture's camera and its ground, %ldx%ld: the planes on it", n, n);
    }
    return (int)j;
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
        if (j == s_cam.n - 1) {
            keep_header();
        }
        return 1;
    }
    if (strncmp(line, "OWLOS DESKPIC", 13)) {
        return 0;
    }
    const char *a = line + 13;
    if (!strcmp(a, " SIZE")) {
        uint32_t off = 0, size = 0;
        const esp_partition_t *p = tiles_desk_room(&off, &size);
        const kept_t *k = kept_whole();
        float lat = 0.0f, lon = 0.0f;
        main_home(&lat, &lon);
        printf("OWLOS DESKPIC SIZE %d %d %u %d %d %08lx %lu %d %d\n", GFX_PW, GFX_PH, p ? (unsigned)(size - DESK_HEAD) : 0u, kept_now(), BIGCAM_N,
               k ? (unsigned long)k->crc : 0ul, k ? (unsigned long)k->len : 0ul, k && k->day == 1,
               k && fabsf(lat - k->lat) <= 1e-4f && fabsf(lon - k->lon) <= 1e-4f);
        return 1;
    }
    if (!strncmp(a, " GET ", 5)) {
        give(a + 5);
        return 1;
    }
    if (!strncmp(a, " BEGIN ", 7)) {
        int w = 0, h = 0;
        unsigned long len = 0;
        char look[8] = "";
        const int got = sscanf(a + 7, "%d %d %lu %7s", &w, &h, &len, look);
        if (got < 3 || len < 4 || len > MOST) {
            say_err("BEGIN wants w h bytes");
            return 1;
        }
        if (!bigdesk_fits(w, h)) {
            say_err("not this glass's size");
            return 1;
        }
        heap_caps_free(s_in);
        s_in = heap_caps_malloc((size_t)len, MALLOC_CAP_SPIRAM);
        if (!s_in) {
            say_err("no room for it to come");
            return 1;
        }
        s_len = (size_t)len;
        s_got = 0;
        s_w = w;
        s_h = h;
        s_day_in = got == 4 && !strcmp(look, "DAY");
        printf("OWLOS DESKPIC OK 0\n");                // the old picture stays with its planes till END
        return 1;
    }
    if (!strcmp(a, " END")) {
        end();
        return 1;
    }
    if (!strcmp(a, " SHOTS 1") || !strcmp(a, " SHOTS 0")) {
        bigdesk_planes_shot(a[7] == '1');
        printf("OWLOS DESKPIC SHOTS %c\n", a[7]);
        return 1;
    }
    if (!strcmp(a, " OFF")) {
        bigdesk_picture(NULL, NULL, 0.0f, 0.0f, 0);
        bigdesk_camera(NULL);
        forget();
        printf("OWLOS DESKPIC OFF\n");
        return 1;
    }
    if (a[0] != ' ' || !s_in) {
        say_err("no BEGIN before it");
        return 1;
    }
    char *e = NULL;
    const unsigned long at = strtoul(a + 1, &e, 10);
    const unsigned long crc = e && *e == ' ' ? strtoul(e + 1, &e, 16) : 0;
    if (!e || *e != ' ') {
        say_err("a part wants at crc base64");
        return 1;
    }
    size_t got = 0;
    const int bad = at != s_got || mbedtls_base64_decode(s_part, sizeof s_part, &got, (const unsigned char *)e + 1, strlen(e + 1)) ||
                    esp_rom_crc32_le(0, s_part, (uint32_t)got) != (uint32_t)crc;
    if (bad) {
        printf("OWLOS ERR DESKPIC AT %u\n", (unsigned)s_got);
        return 1;
    }
    if (got > s_len - s_got) {
        say_err("more than BEGIN said");
        return 1;
    }
    memcpy(s_in + s_got, s_part, got);
    s_got += got;
    printf("OWLOS DESKPIC OK %u\n", (unsigned)s_got);
    return 1;
}

#elif !RADAR_DESK3D                                     /* the small boards' is deskpic_small.c */

int deskpic_line(const char *line)
{
    (void)line;
    return 0;
}

void deskpic_init(void)
{
}

#endif
