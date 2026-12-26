/* the board: the same loop on every one. it draws the card strip by strip (core/card.c), hands each strip to the
 * screen (display.h, the one driver file the build put in), and reads the keys. nothing here knows which screen it
 * is: the build says it, through boards.txt.
 *
 *   glass   a frame as fast as it goes, the frames a second on the card and in the log every 5 s. on a board with
 *           more than one screen start-up, BOOT goes to the next, it is kept in NVS, and the BOOT card shows for 8 s
 *           after start and after each press
 *   paper   one print at start; any key prints it again, the count one higher */
#include <stdio.h>
#include "card.h"
#include "display.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "card";

static uint32_t s_px[GFX_W * STRIP_ROWS];       /* one strip, drawn and sent, then the next */
static const int KEYS[] = KEY_PINS;             /* the first is BOOT */
#define NKEYS ((int)(sizeof KEYS / sizeof KEYS[0]))

static uint32_t now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void keys_init(void)
{
    for (int i = 0; i < NKEYS; i++) {
        gpio_config_t in = {
            .pin_bit_mask = 1ULL << KEYS[i],
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,   /* a key pulls its pin to the ground */
        };
        ESP_ERROR_CHECK(gpio_config(&in));
    }
}

/* the keys down now, a bit each, BOOT the lowest */
static unsigned keys_down(void)
{
    unsigned down = 0;
    for (int i = 0; i < NKEYS; i++) {
        if (gpio_get_level(KEYS[i]) == 0) {
            down |= 1u << i;
        }
    }
    return down;
}

/* the screen start-up last chosen with BOOT: NVS, namespace "card", key "screen" */
static int saved_screen(void)
{
    nvs_handle_t h;
    uint8_t v = 0;
    if (nvs_open("card", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "screen", &v);
        nvs_close(h);
    }
    return v;
}

#if !GFX_PAPER
static void save_screen(int p)
{
    nvs_handle_t h;
    if (nvs_open("card", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, "screen", (uint8_t)p);
        nvs_commit(h);
        nvs_close(h);
    }
}
#endif

static void draw_frame(void)
{
    for (int y0 = 0; y0 < GFX_H; y0 += STRIP_ROWS) {
        canvas_t cv = { s_px, y0, y0 + STRIP_ROWS <= GFX_H ? STRIP_ROWS : GFX_H - y0 };
        card_strip(&cv);
        disp_strip(&cv);
    }
    disp_frame_end();
}

void app_main(void)
{
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        e = nvs_flash_init();
    }
    ESP_ERROR_CHECK(e);
    keys_init();

    int screen = saved_screen();
    if (screen >= disp_profiles()) {
        screen = 0;
    }
    disp_profile(screen);
    disp_init();
    card_init(BOARD_TITLE, BOARD_CHIP, BOARD_DRIVER);
    ESP_LOGI(TAG, "%s: %s, %dx%d %s, %s, screen %s", BOARD_TITLE, BOARD_CHIP, GFX_W, GFX_H,
             GFX_ROUND ? "round" : GFX_PAPER ? "paper" : "rect", BOARD_DRIVER, disp_profile_name());

#if GFX_PAPER
    int prints = 1;
    for (;;) {
        card_frame(now_ms(), prints, disp_profile_name(), 0);
        draw_frame();
        while (keys_down()) {                     /* let go of the key that printed it */
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        while (!keys_down()) {
            vTaskDelay(pdMS_TO_TICKS(20));
        }
        prints++;
    }
#else
    const int many = disp_profiles() > 1;
    uint32_t hint_from = now_ms(), window = now_ms(), last_log = now_ms();
    int frames = 0, fps10 = 0;
    unsigned was = keys_down();
    for (;;) {
        const uint32_t now = now_ms();
        const unsigned down = keys_down();
        if (many && (down & 1) && !(was & 1)) {   /* BOOT pressed: the next screen start-up */
            screen = (screen + 1) % disp_profiles();
            disp_profile(screen);
            save_screen(screen);
            hint_from = now;
            ESP_LOGI(TAG, "BOOT: screen %s", disp_profile_name());
        }
        was = down;

        const uint32_t shown = now - hint_from;
        const uint32_t hint = many && shown < CARD_HINT_MS ? CARD_HINT_MS - shown : 0;
        card_frame(now, fps10, disp_profile_name(), hint);
        draw_frame();

        frames++;
        if (now - window >= 1000) {
            fps10 = (int)(frames * 10000u / (now - window));
            frames = 0;
            window = now;
        }
        if (now - last_log >= 5000) {
            ESP_LOGI(TAG, "%d.%d frames a second", fps10 / 10, fps10 % 10);
            last_log = now;
        }
        vTaskDelay(1);                            /* the idle task's moment: the watchdog wants it */
    }
#endif
}
