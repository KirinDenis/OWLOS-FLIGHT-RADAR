/* the board: two tasks and the view between them.
 *
 *   the fetch task (core 0, with the WiFi)   asks Open-Meteo when pace.c says so, one question at a time, reads the
 *                                            answer (core/forecast.c) and puts what it learned into the view
 *   the screen task (core 1)                 copies the view once a pass and draws it again when it changed, and
 *                                            once a second for the ages. a TLS handshake on core 0 does not hold it
 *
 * the memory is the point of the right column: free now, the least since start, and what the last question took at
 * its worst, the TLS handshake mostly. ESP-IDF watches the least for the length of one question
 * (heap_caps_monitor_local_minimum_free_size_start). every question says it all in the log too.
 * BOOT: the 2.8" CYD's next screen start-up, kept in NVS */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "answer.h"
#include "display.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "forecast.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "keys.h"
#include "net.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "pace.h"
#include "screen.h"

static const char *TAG = "main";

/* the place: Flight Radar's own default, a town in Slovakia. put yours here: it goes out rounded to a tenth of a
 * degree, about 10 km, and nothing more of where the board is */
#define PLACE_NAME "TRENCIN"
#define PLACE_LAT  48.8945f
#define PLACE_LON  18.0444f

#define WX_BUF 4096                   /* the answer is about 1.3 KB: room for a longer one, refused when fuller */

static SemaphoreHandle_t s_lock;
static view_t   s_view;
static uint32_t s_view_rev;           /* one up for every change the screen should see at once */

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static int kb(size_t bytes)
{
    return (int)(bytes / 1024u);
}

static void fetch_task(void *arg)
{
    (void)arg;
    static char buf[WX_BUF];
    static char url[400];
    pace_t pace;
    pace_init(&pace);
    forecast_url(url, sizeof url, PLACE_LAT, PLACE_LON);
    for (;;) {
        const uint32_t now = now_ms();
        const int net = net_state();
        char name[33];
        net_name(name, sizeof name);
        if (net == NET_UP && pace_due(&pace, now)) {
            xSemaphoreTake(s_lock, portMAX_DELAY);
            s_view.asking = 1;
            s_view_rev++;
            xSemaphoreGive(s_lock);

            answer_t a;
            answer_start(&a, buf, sizeof buf);
            const size_t free0 = heap_caps_get_free_size(MALLOC_CAP_8BIT);
            heap_caps_monitor_local_minimum_free_size_start();
            const uint32_t t0 = now_ms();
            int status = 0;
            const int got = net_get(url, &a, &status);
            const uint32_t ms = now_ms() - t0;
            const size_t least = heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT);
            heap_caps_monitor_local_minimum_free_size_stop();

            forecast_t fc;
            const int read = status == 200 && got >= 0 && answer_fits(&a) && forecast_parse(buf, &fc);
            pace_done(&pace, t0, read ? ASK_READ : status == 429 ? ASK_TOO_MANY : ASK_MISSED);
            ESP_LOGI(TAG, "Open-Meteo: HTTP %d, %d bytes in %u ms, %s%s. heap %u KB before, %u KB at the least, it took "
                          "%u KB. stack left %u bytes. again in %u s",
                     status, a.n, (unsigned)ms, read ? "read" : "NOT read", answer_fits(&a) ? "" : ", bigger than the buffer",
                     (unsigned)kb(free0), (unsigned)kb(least), (unsigned)kb(free0 - least),
                     (unsigned)uxTaskGetStackHighWaterMark(NULL), (unsigned)(pace.wait / 1000u));

            xSemaphoreTake(s_lock, portMAX_DELAY);
            s_view.asking = 0;
            s_view.asked++;
            s_view.last_http = status;
            s_view.last_read = read;
            s_view.last_bytes = a.n;
            s_view.last_ms = (int)ms;
            s_view.ask_took_kb = kb(free0 - least);
            if (read) {
                s_view.fc = fc;               /* a copy under the lock: the screen never sees half of one */
                s_view.has_forecast = 1;
                s_view.got_ms = now_ms();
            }
            s_view_rev++;
            xSemaphoreGive(s_lock);
        }
        xSemaphoreTake(s_lock, portMAX_DELAY);
        if (s_view.net != net || strcmp(s_view.net_name, name)) {
            s_view_rev++;
        }
        s_view.net = net;
        memcpy(s_view.net_name, name, sizeof name);
        s_view.rssi = net_rssi();
        s_view.next_ms = pace_left(&pace, now_ms());
        s_view.heap_free_kb = kb(heap_caps_get_free_size(MALLOC_CAP_8BIT));
        s_view.heap_least_kb = kb(heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT));
        s_view.heap_biggest_kb = kb(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        xSemaphoreGive(s_lock);
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

/* --- the screen --- */

static uint32_t s_px[GFX_W * STRIP_ROWS];       /* one strip, drawn and sent, then the next */

static int saved_screen(void)
{
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open("screen", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "profile", &v);
        nvs_close(h);
    }
    return v < disp_profiles() ? v : 0;
}

static void save_screen(int p)
{
    nvs_handle_t h;
    if (nvs_open("screen", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "profile", (uint8_t)p);
        nvs_commit(h);
        nvs_close(h);
    }
}

static void screen_task(void *arg)
{
    (void)arg;
    static view_t v;
    uint32_t drawn_rev = 0xFFFFFFFFu, drawn_at = 0;
    int screen = saved_screen();
    int boot_was = 1;
    for (;;) {
        const uint32_t now = now_ms();
        const int boot = gpio_get_level(PIN_BOOT);
        if (!boot && boot_was) {                   /* BOOT pressed: the next screen start-up */
            screen = (screen + 1) % disp_profiles();
            disp_profile(screen);
            save_screen(screen);
            drawn_rev = 0xFFFFFFFFu;
            ESP_LOGI(TAG, "BOOT: screen %s", disp_profile_name());
        }
        boot_was = boot;
        xSemaphoreTake(s_lock, portMAX_DELAY);
        const uint32_t rev = s_view_rev;
        v = s_view;
        xSemaphoreGive(s_lock);
        if (rev != drawn_rev || now - drawn_at >= 1000u) {
            screen_frame(&v, now);
            for (int y0 = 0; y0 < GFX_H; y0 += STRIP_ROWS) {
                canvas_t cv = { s_px, y0, y0 + STRIP_ROWS <= GFX_H ? STRIP_ROWS : GFX_H - y0 };
                screen_strip(&cv);
                disp_strip(&cv);
            }
            disp_frame_end();
            drawn_rev = rev;
            drawn_at = now;
        }
        vTaskDelay(pdMS_TO_TICKS(50));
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
    gpio_config_t in = { .pin_bit_mask = 1ULL << PIN_BOOT, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE };
    ESP_ERROR_CHECK(gpio_config(&in));

    s_lock = xSemaphoreCreateMutex();
    s_view.place = PLACE_NAME;
    s_view.heap_free_kb = s_view.heap_least_kb = s_view.heap_biggest_kb = s_view.ask_took_kb = -1;
    ESP_LOGI(TAG, "heap at start: %u KB free, the biggest piece %u KB",
             (unsigned)kb(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
             (unsigned)kb(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));

    disp_profile(saved_screen());
    disp_init();
    xTaskCreatePinnedToCore(screen_task, "screen", 4096, NULL, 3, NULL, 1);

    char ssid[33], pass[65];
    keys_load(ssid, sizeof ssid, pass, sizeof pass);
    net_start(ssid, pass);
    memset(pass, 0, sizeof pass);
    keys_start();
    ESP_LOGI(TAG, "heap with the WiFi up: %u KB free, the biggest piece %u KB",
             (unsigned)kb(heap_caps_get_free_size(MALLOC_CAP_8BIT)),
             (unsigned)kb(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)));
    /* 8 KB, as ESP-IDF's own HTTPS examples: the handshake's sums run on this stack. the log says what is left */
    xTaskCreatePinnedToCore(fetch_task, "fetch", 8192, NULL, 4, NULL, 0);
}
