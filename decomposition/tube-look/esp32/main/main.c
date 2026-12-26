/* the board: the scene on the 2.8" CYD's own screen, its touch as the finger.
 *
 *   a frame: scene_frame(now, took), then each part that changed goes to the glass as one window, in strips from
 *   its top down. a strip is drawn in light into a small buffer, packed into the look's colours straight into a DMA
 *   buffer, and sent while the next one is drawn. the second core draws and packs the lower half of every strip at
 *   the same time: a strip only reads what scene_frame left, so two halves may be drawn at once
 *   took: from the frame's start until its last pixel is on the glass. the numbers and the chart show it
 *   the touch: read after every strip, so a quick tap is not lost inside a frame, and handed to the scene between
 *   frames, never while strips draw. the chip's numbers go through the alignment (align.c) into scene_touch. the
 *   alignment runs by itself on the first start, and again when BOOT is held 2 s; while it runs every part is sent
 *   every frame, its veil is over all of them
 *   BOOT pressed: the next of the three screen start-ups, for a board that shows wrong colours or stands on its
 *   head. what was picked is kept in NVS
 *   every 5 s the log says the frames a second and where the time went */
#include <stdio.h>
#include <string.h>
#include "board.h"
#include "scene.h"
#include "lcd.h"
#include "touch.h"
#include "align.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "nvs.h"

static const char *TAG = "main";

#define LONG_PRESS_MS 2000
#define WIDEST (DEMO_W > SIDE_W ? DEMO_W : SIDE_W)

static uint16_t *s_light;             /* the strip being drawn, in light: WIDEST * STRIP_ROWS */
static align_t   s_align;             /* the touch chip's numbers to the screen's pixels */
static int       s_screen;            /* the screen start-up in use */

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* --- what the board remembers: NVS, its own space --- */

static int load(const char *key, void *v, size_t n)
{
    nvs_handle_t h;
    if (nvs_open("tube", NVS_READONLY, &h) != ESP_OK) {
        return 0;
    }
    size_t len = n;
    int ok = nvs_get_blob(h, key, v, &len) == ESP_OK && len == n;
    nvs_close(h);
    return ok;
}

static void save(const char *key, const void *v, size_t n)
{
    nvs_handle_t h;
    if (nvs_open("tube", NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    nvs_set_blob(h, key, v, n);
    nvs_commit(h);
    nvs_close(h);
}

/* --- a strip: the scene in light, the alignment's veil over it while it runs, then the look's colours --- */

typedef struct {
    light_t lt;
    uint16_t *out;                    /* where its colours go in the DMA buffer */
} half_t;

static void draw_half(half_t *h)
{
    scene_draw(&h->lt);
    align_draw(&h->lt);
    scene_pack(&h->lt, h->out, 1);    /* high byte first, as the panel takes it */
}

/* the second core: told which rows to draw, draws them, says it is done */
static SemaphoreHandle_t s_go, s_back;
static half_t s_lower;

static void helper(void *arg)
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_go, portMAX_DELAY);
        draw_half(&s_lower);
        xSemaphoreGive(s_back);
    }
}

static void draw_strip(int x, int y, int w, int h, uint16_t *out)
{
    const int top = h / 2;
    s_lower = (half_t){ { s_light + top * w, x, y + top, w, h - top }, out + top * w };
    xSemaphoreGive(s_go);
    half_t upper = { { s_light, x, y, w, top }, out };
    draw_half(&upper);
    xSemaphoreTake(s_back, portMAX_DELAY);
}

/* --- BOOT and the finger --- */

static void button(uint32_t now)
{
    static int held, long_done;
    static uint32_t since;
    const int down = gpio_get_level(PIN_BUTTON) == 0;
    if (down && !held) {
        held = 1;
        long_done = 0;
        since = now;
    } else if (down && !long_done && now - since >= LONG_PRESS_MS) {
        long_done = 1;
        ESP_LOGI(TAG, "aligning the touch");
        align_start();
    } else if (!down && held) {
        held = 0;
        if (!long_done && now - since >= 30) {   /* a press, not a bounce */
            s_screen = (s_screen + 1) % lcd_profiles();
            lcd_profile(s_screen);
            const uint8_t b = (uint8_t)s_screen;
            save("screen", &b, 1);
            scene_all();                     /* the start-up cleared the glass: all of it again */
        }
    }
}

/* the touch as read between strips, in order, waiting for the frame's end */
typedef struct {
    int down, rx, ry;
    uint32_t at;
} sample_t;
#define MAX_SAMPLES 48
static sample_t s_q[MAX_SAMPLES];
static int s_nq;

static void sample(void)
{
    if (s_nq < MAX_SAMPLES) {
        sample_t *s = &s_q[s_nq++];
        s->down = tp_read(&s->rx, &s->ry);
        s->at = now_ms();
    }
}

/* between frames: every sample, in the order it was read, to the alignment or to the scene. a tap that came and
 * went inside one frame still reaches the scene as a press and a lift */
static void hand_over(void)
{
    static int was;
    static int last_x, last_y;
    for (int i = 0; i < s_nq; i++) {
        const sample_t *s = &s_q[i];
        if (align_active()) {
            align_t a;
            if (align_touch(s->down, s->rx, s->ry, s->at, &a)) {
                s_align = a;
                save("align", &s_align, sizeof s_align);
                ESP_LOGI(TAG, "touch aligned");
                scene_all();                 /* the veil has gone: the parts that stood still under it too */
            }
            was = 0;
        } else if (s->down) {
            int x, y;
            align_apply(&s_align, s->rx, s->ry, &x, &y);
            last_x = x < 0 ? 0 : (x >= SCREEN_W ? SCREEN_W - 1 : x);
            last_y = y < 0 ? 0 : (y >= SCREEN_H ? SCREEN_H - 1 : y);
            if (!was) {                      /* where a tap landed: the alignment can be checked in the log */
                ESP_LOGI(TAG, "tap at %d,%d", last_x, last_y);
            }
            scene_touch(last_x, last_y, 1);
            was = 1;
        } else if (was) {
            scene_touch(last_x, last_y, 0);
            was = 0;
        }
    }
    s_nq = 0;
}

/* a part to the glass: its window, then its strips */
static void send_part(int p)
{
    const rect_t *r = &PART_AT[p];
    lcd_window(r->x, r->y, r->w, r->h);
    for (int y = r->y; y < r->y + r->h; y += STRIP_ROWS) {
        const int h = y + STRIP_ROWS <= r->y + r->h ? STRIP_ROWS : r->y + r->h - y;
        draw_strip(r->x, y, r->w, h, lcd_buffer());
        sample();                            /* the touch between drawing a strip and sending it */
        lcd_send(r->w * h);
    }
}

void app_main(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);

    uint8_t screen = 0;
    if (load("screen", &screen, 1)) {
        s_screen = screen;
    }
    lcd_init(s_screen);
    tp_init();
    gpio_config_t btn = {
        .pin_bit_mask = 1ULL << PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&btn);

    /* the memory the scene draws with: no PSRAM here, all of it internal. the window's glow 47 KB, the look's
     * table 32 KB, the strip in light 9 KB; the two DMA buffers lcd_init took, 19 KB */
    uint8_t *glow = heap_caps_malloc(SCENE_GLOW_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    look_table_t *col = heap_caps_malloc(sizeof(look_table_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    s_light = heap_caps_malloc(WIDEST * STRIP_ROWS * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!glow || !col || !s_light) {
        ESP_LOGE(TAG, "no memory for the glow, the look or the strip");
        return;
    }
    if (!load("align", &s_align, sizeof s_align) || !align_sane(&s_align)) {
        align_start();                       /* the first start: the touch is aligned before it is used */
    }
    s_go = xSemaphoreCreateBinary();
    s_back = xSemaphoreCreateBinary();
    xTaskCreatePinnedToCore(helper, "helper", 4096, NULL, 5, NULL, 1);
    scene_init(glow, *col);
    ESP_LOGI(TAG, "%s in %s on the %s, %dx%d, two cores drawing, %u bytes free", scene_demo(), scene_look(),
             BOARD_NAME, SCREEN_W, SCREEN_H, (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT));

    uint32_t took = 0;
    uint32_t frames = 0;
    int64_t world_us = 0, parts_us = 0;
    uint32_t stat_at = now_ms();
    for (;;) {
        const uint32_t now = now_ms();
        button(now);
        hand_over();
        const int64_t t0 = esp_timer_get_time();
        scene_frame(now, took);
        const int64_t t1 = esp_timer_get_time();
        const unsigned changed = align_active() ? (1u << PARTS) - 1 : scene_changed();
        for (int p = 0; p < PARTS; p++) {
            if (changed & 1u << p) {
                send_part(p);
            }
        }
        lcd_wait_idle();                     /* the last strip on the glass: that is when the frame is done */
        const int64_t t2 = esp_timer_get_time();
        took = (uint32_t)((t2 - t0 + 500) / 1000);
        world_us += t1 - t0;
        parts_us += t2 - t1;
        frames++;
        if (now - stat_at >= 5000) {
            const float secs = (float)(now - stat_at) / 1000.0f;
            ESP_LOGI(TAG, "%s %s: %.1f frames a second, the world %d ms, the parts %d ms a frame, %u strips late",
                     scene_demo(), scene_look(), frames / secs, (int)(world_us / frames / 1000),
                     (int)(parts_us / frames / 1000), lcd_late());
            frames = 0;
            world_us = parts_us = 0;
            stat_at = now;
        }
        vTaskDelay(1);                       /* the idle task's turn: the watchdog checks that it gets one */
    }
}
