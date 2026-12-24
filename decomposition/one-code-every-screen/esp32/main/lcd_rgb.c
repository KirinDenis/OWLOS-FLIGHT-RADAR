/* the screen on the S3's 16-bit RGB bus: an 800x480 panel with no commands and no window. the chip reads a whole frame
 * out of memory all the time, so a strip is only put into that frame. the frame lies in the PSRAM and goes out
 * through two small buffers in the internal RAM (esp_lcd's bounce buffers, as Elecrow's IDF examples do), which ride
 * out what else the PSRAM is busy with. the code runs from the PSRAM too (boards/crowadv5.defaults): a write to the
 * flash does not stop the picture then.
 * two screen start-ups: the sources name the pins of red and blue differently, and a bus has nothing to ask. the
 * second trades the two groups of five, lowest bit first. BOOT goes from one to the other.
 * cut down from OWLOS Flight Radar's firmware/main/lcd_rgb.c (MIT), where a viewer's CrowPanel Advance 5" V1.3 runs
 * it; the touch's waking is left out */
#include <string.h>
#include "display.h"
#include "i2c_bus.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "lcd";

#define BOUNCE_ROWS 10                          /* the frame's rows must divide by it, or esp_lcd takes no panel */
_Static_assert(GFX_H % BOUNCE_ROWS == 0, "the frame's rows must divide by the bounce buffer's");

static const char *const PROFILE_NAME[2] = { "RGB", "BGR" };

static esp_lcd_panel_handle_t s_panel;
static uint16_t *s_fb;                          /* the frame, row by row. NULL: no panel, the rest goes on */
static int s_profile, s_ready;

static void panel_up(void)
{
    esp_lcd_rgb_panel_config_t cfg = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .timings = {
            .pclk_hz = LCD_RGB_HZ,
            .h_res = GFX_W,
            .v_res = GFX_H,
            .hsync_pulse_width = LCD_RGB_H_PULSE,
            .hsync_back_porch = LCD_RGB_H_BACK,
            .hsync_front_porch = LCD_RGB_H_FRONT,
            .vsync_pulse_width = LCD_RGB_V_PULSE,
            .vsync_back_porch = LCD_RGB_V_BACK,
            .vsync_front_porch = LCD_RGB_V_FRONT,
            .flags.pclk_active_neg = 1,
        },
        .data_width = 16,
        .bits_per_pixel = 16,
        .num_fbs = 1,
        .bounce_buffer_size_px = GFX_W * BOUNCE_ROWS,
        .dma_burst_size = 64,
        .hsync_gpio_num = PIN_LCD_HSYNC,
        .vsync_gpio_num = PIN_LCD_VSYNC,
        .de_gpio_num = PIN_LCD_DE,
        .pclk_gpio_num = PIN_LCD_PCLK,
        .disp_gpio_num = -1,
        .data_gpio_nums = { LCD_RGB_DATA },
        .flags.fb_in_psram = 1,
    };
    if (s_profile) {
        for (int i = 0; i < 5; i++) {
            const int t = cfg.data_gpio_nums[i];
            cfg.data_gpio_nums[i] = cfg.data_gpio_nums[11 + i];
            cfg.data_gpio_nums[11 + i] = t;
        }
    }
    s_fb = NULL;
    /* a board without PSRAM, or with it asleep, ends here: said in the log, and the rest runs */
    esp_err_t e = esp_lcd_new_rgb_panel(&cfg, &s_panel);
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "no RGB panel: %s", esp_err_to_name(e));
        s_panel = NULL;
        return;
    }
    void *fb = NULL;
    e = esp_lcd_panel_reset(s_panel);
    if (e == ESP_OK) {
        e = esp_lcd_panel_init(s_panel);
    }
    if (e == ESP_OK) {
        e = esp_lcd_rgb_panel_get_frame_buffer(s_panel, 1, &fb);
    }
    if (e != ESP_OK) {
        ESP_LOGE(TAG, "the RGB panel did not start: %s", esp_err_to_name(e));
        return;
    }
    memset(fb, 0, GFX_W * GFX_H * sizeof(uint16_t));
    s_fb = fb;
}

/* the CrowPanel Advance 5.0 keeps its backlight off the S3's pins, each version of it its own way (printed on the
 * board). V1.0: a PCA9557 at 0x18, bit 1 the backlight, bit 2 the touch's reset. from V1.1: an STC8H1K28 at 0x30
 * that takes a byte, 0x10 bright on V1.1 and very nearly on V1.2 and V1.3. nothing tells those apart, and this is
 * all it sends */
#define EXPANDER_ADDR 0x18
#define STC_ADDR      0x30

static void board_light(void)
{
    vTaskDelay(pdMS_TO_TICKS(50));
    if (i2c_probe(EXPANDER_ADDR)) {
        i2c_master_dev_handle_t ex = i2c_dev(EXPANDER_ADDR);
        const uint8_t dir[2] = { 3, 0xE1 }, on[2] = { 1, 0x06 };   /* bits 1 to 4 outputs; the light, out of reset */
        i2c_master_transmit(ex, dir, 2, 50);
        i2c_master_transmit(ex, on, 2, 50);
        ESP_LOGI(TAG, "a PCA9557 at 0x%02x: board V1.0", EXPANDER_ADDR);
        return;
    }
    for (int tries = 0; tries < 5; tries++) {    /* the board's chip wakes a moment after the S3 */
        if (i2c_probe(STC_ADDR)) {
            const uint8_t v = 0x10;
            i2c_master_transmit(i2c_dev(STC_ADDR), &v, 1, 50);
            ESP_LOGI(TAG, "the board's chip at 0x%02x: board V1.1 or later", STC_ADDR);
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    ESP_LOGW(TAG, "nothing answers for the backlight: the screen stays dark");
}

void disp_init(void)
{
    panel_up();
    s_ready = 1;
    board_light();
    ESP_LOGI(TAG, "RGB bus %s, %dx%d, %d MHz, frame %s", PROFILE_NAME[s_profile], GFX_W, GFX_H, LCD_RGB_HZ / 1000000,
             s_fb ? "in the PSRAM" : "NOT THERE");
}

int disp_profiles(void)
{
    return 2;
}

const char *disp_profile_name(void)
{
    return PROFILE_NAME[s_profile];
}

/* before disp_init: only picked. after: the panel again with the other pins, between frames */
void disp_profile(int p)
{
    s_profile = p == 1 ? 1 : 0;
    if (!s_ready) {
        return;
    }
    if (s_panel) {
        esp_lcd_panel_del(s_panel);
    }
    panel_up();
    ESP_LOGI(TAG, "screen started as %s", PROFILE_NAME[s_profile]);
}

void disp_strip(const canvas_t *cv)
{
    if (s_fb) {
        gfx_pack565(cv, s_fb + cv->y0 * GFX_W, 0);   /* in the chip's own byte order: nothing to swap on this bus */
    }
}

void disp_frame_end(void)
{
}
