/* Copyright (c) 2026 Michael Caldwell-Waller (chipguyhere). MIT License, see LICENSE in the repository root. */
/*
 * the Waveshare ESP32-S3-Touch-LCD-7 and -7B (chipguyhere). chipguyhere's library feeds the panel
 * from a frame in the PSRAM (lcd_wave7_panel.cpp); here that frame is the background: everything
 * but what moves, drawn strip by strip as time allows into the frame that does not show, and shown
 * from the next panel frame on once it is whole. what moves goes over it as the panel is fed (ovl.c).
 * the 5" CrowPanels too since the 0.17 beta (board.h DISP_RGB_LAYER): the same library on another
 * maker's board, its panel's pins and clocks from board.h, its backlight and the touch's waking
 * lcd_rgb.c's. experimental: written without such a board at hand
 */
#include "display.h"
#if DISP_S3_LAYER

#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ovl.h"
#include "sdkconfig.h"
#include "store.h"

/* sdkconfig.defaults.layer is read only when a build folder's sdkconfig is first made: a folder built
 * before it (or for another board) keeps the old settings, and the board then runs out of internal
 * RAM and hangs on a dark screen after the WiFi starts. seen on the -7, 2026-11-11 */
#if !CONFIG_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY || CONFIG_MBEDTLS_HARDWARE_AES || CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL > 1024
#error "this build folder's sdkconfig predates sdkconfig.defaults.layer: delete the folder (or its sdkconfig) and build again"
#endif

static const char *TAG = "lcd";

int         w7_begin(int model, int w, int h, void (*overlay)(uint16_t *, int, int, uint32_t, void *),
                     void (*prepare)(uint16_t *, int, int, uint32_t, void *), bool (*want)(int, int, uint32_t, void *),
                     const uint16_t *(*src)(int, int, uint32_t, void *));
int         w7_width(void);
int         w7_height(void);
uint16_t   *w7_fb(int idx);
int         w7_active(void);
int         w7_pending(void);
void        w7_show(int idx);
void        w7_backlight(int percent);
uint32_t    w7_period_us(void);
const char *w7_model_name(void);
void        w7_log(void);
void        w7_written(const void *addr, size_t len);
void        w7_profile(int p);
void        w7_third(void *fb);
uint32_t    w7_frames(void);
uint32_t    w7_late(void);
void        w7_pace(void);

static int s_ok, s_flip, s_draw = 1, s_two;

#if DISP_RGB_LAYER
#define WANT_MODEL 0xFF                                 // the library's other board: the panel board.h has
#define OTHER_BUILD "right"
#elif RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600
#define WANT_MODEL 0x7B
#define OTHER_BUILD "wave7"
#else
#define WANT_MODEL 0x07
#define OTHER_BUILD "wave7b"
#endif

// the background's row py as it will show from the next panel frame (the one put up, if one is waiting
// to be), for the rows and chunks the moving layer makes beforehand (ovl.c)
static const uint16_t *shown_row(int py)
{
    const uint16_t *fb = w7_fb(w7_pending());
    return fb ? fb + (size_t)py * GFX_PW : NULL;
}

#if DISP_RGB_LAYER
static int s_profile, s_started;
static const char *const PROFILE_NAME[LCD_PROFILES] = { "RGB", "BGR" };   // as lcd_rgb.c's
#endif

/* the library tells a -7 from a 7B by which of the expander's addresses answers, and an answer can be missed (a -7 taken
 * for a 7B once on the bench, 2026-12-23, after a flash). the library cannot start its panel again, so the board starts
 * again, START_TRIES boots in a row at most, counted in the flash (on the -7 a restart ends in the RTC watchdog's reset,
 * which clears the RTC memory). a board that really is another one then stays dark, its console up, and says why; so
 * does one whose flash cannot count the tries (its settings' room full): else it would start again for ever */
#define START_TRIES 3

static void start_again(int model)
{
    const int tries = store_load_screen_tries();
    if (tries >= START_TRIES) {
        return;
    }
    if (!store_save_screen_tries(tries + 1)) {
        ESP_LOGE(TAG, "the screen's tries cannot be counted in the flash: the board is not started again");
        return;
    }
    if (model) {
        ESP_LOGW(TAG, "the board answered as a %s (%dx%d), this build is for a %dx%d glass: starting again, %d of %d",
                 w7_model_name(), w7_width(), w7_height(), GFX_PW, GFX_PH, tries + 1, START_TRIES);
    } else {
        ESP_LOGW(TAG, "the panel did not start: starting again, %d of %d", tries + 1, START_TRIES);
    }
    vTaskDelay(pdMS_TO_TICKS(300));                    // the line out first
    esp_restart();
}

void disp_init(void)
{
#if DISP_RGB_LAYER
    s_started = 1;
    rgb_board_start();                                 // the board's own chip or light pin, the touch awake
    w7_profile(s_profile);                             // the colour order the panel starts with
#endif
    const int layer = ovl_init();
    const int model = w7_begin(WANT_MODEL, GFX_PW, GFX_PH, layer ? ovl_chunk : NULL, layer ? ovl_prepare : NULL,
                               layer ? ovl_want : NULL, layer ? ovl_src : NULL);
    if (!model) {
        start_again(model);
        return;
    }
    if (model != WANT_MODEL || w7_width() != GFX_PW || w7_height() != GFX_PH) {
        start_again(model);                            // back here once the tries are spent
        ESP_LOGE(TAG, "this build is for a %dx%d glass, the board is a %s (%dx%d): flash the %s build. the screen stays dark",
                 GFX_PW, GFX_PH, w7_model_name(), w7_width(), w7_height(), OTHER_BUILD);
        return;
    }
    if (store_load_screen_tries()) {
        store_save_screen_tries(0);                    // up as this build's: a later boot that is not gets its tries again
    }
    s_two = w7_fb(2) != NULL;
    ovl_source(shown_row);
    ovl_writeback(w7_written);
    s_draw = s_two ? 2 : 1;
    s_ok = 1;
    ESP_LOGI(TAG, "%s, %dx%d, %s, the moving layer %s", w7_model_name(), GFX_PW, GFX_PH,
             s_two ? "two frames" : "one frame", layer ? "over it" : "NOT THERE");
#if DISP_RGB_LAYER
    ESP_LOGI(TAG, "the moving layer on this board is experimental (0.17 beta): the colours %s, the panel at %d MHz",
             PROFILE_NAME[s_profile], LCD_RGB_HZ / 1000000);
#endif
}

#if DISP_RGB_LAYER
void disp_backlight(int percent) { if (s_ok) rgb_board_light(percent); }
#elif RADAR_BL_GPIO6
/* the Waveshare 7: the expander turns the light on and off (EXIO2, the panel's DISP line too), and with an
 * owner's mod (config.h RADAR_BL_GPIO6, issue #15: a wire from GPIO 6 to the feedback test point of the AP3032
 * backlight driver, nothing taken off, EXIO2 left on) PWM on GPIO 6 dims it. the duty is the light, as the
 * owner measured on the board: SET's 10% is 10% duty, 100% is GPIO 6 held high. 25 kHz, above hearing: at
 * 5 kHz the coil sang while dimmed (issue #15, 2026-11-29) */
#define BL_PIN 6
#define BL_HZ  25000
/* the least duty the AP3032 stays lit at, %: under it the driver stops and the glass goes dark. measured by the
 * owner (issue #15, 2026-12-01): 1% and 2% (10 and 20 of 1024) dark, 5% lit. SET's steps are every board's
 * (core/ui.h), so a step under this one lights as this one here: two steps alike on this board, none dark */
#define BL_LOWEST 5
static int s_bl_pwm, s_bl_pct;                         // 0 till the first disp_backlight: dark, then the ramp, no flash at the start

static uint32_t bl_level(void)                         // the duty for s_bl_pct: the more light, the more duty
{
    const int pct = s_bl_pct > 0 && s_bl_pct < BL_LOWEST ? BL_LOWEST : s_bl_pct;   // 0 stays 0: the expander turns it off
    return (uint32_t)(1024 * pct / 100);               // 10 bits: 1024 held high, 0 held low
}

static void bl_duty(void)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, bl_level());
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void disp_bl_pwm(int on)
{
    on = on ? 1 : 0;
    if (on == s_bl_pwm) return;
    if (on) {
        const ledc_timer_config_t t = { .speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT,
                                        .timer_num = LEDC_TIMER_0, .freq_hz = BL_HZ, .clk_cfg = LEDC_AUTO_CLK };
        const ledc_channel_config_t c = { .gpio_num = BL_PIN, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
                                          .timer_sel = LEDC_TIMER_0, .duty = bl_level(), .hpoint = 0 };   // no flash of dark
        if (ledc_timer_config(&t) != ESP_OK || ledc_channel_config(&c) != ESP_OK) {
            ESP_LOGE(TAG, "no PWM on GPIO %d: the light stays on and off", BL_PIN);
            return;
        }
        s_bl_pwm = 1;
        bl_duty();
        ESP_LOGI(TAG, "the light dims by PWM on GPIO %d (the backlight mod), %d Hz, not under %d%%", BL_PIN, BL_HZ, BL_LOWEST);
    } else {
        ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
        gpio_reset_pin(BL_PIN);                        // not driven any more, as the J8 connector's sensor pin is
        s_bl_pwm = 0;
        ESP_LOGI(TAG, "GPIO %d let go: the light only on and off", BL_PIN);
    }
}

void disp_backlight(int percent)
{
    if (!s_ok) return;
    s_bl_pct = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    if (s_bl_pwm) bl_duty();
    w7_backlight(s_bl_pct);                            // the expander: on, or off at 0 (the panel's DISP with it)
}
#else
void disp_backlight(int percent) { if (s_ok) w7_backlight(percent < 0 ? 0 : percent > 100 ? 100 : percent); }
#endif

int disp_bg_ready(void) { return !s_ok || !s_two || w7_active() == w7_pending(); }

void disp_bg_begin(void)
{
    if (s_two) s_draw = w7_active() == 1 ? 2 : 1;     // the one that does not show
}

void disp_strip(const canvas_t *cv)
{
    if (!s_ok) return;
    uint16_t *fb = w7_fb(s_draw);
    if (!s_flip) {
        gfx_pack565(cv, fb + cv->y0 * GFX_PW);
        w7_written(fb + cv->y0 * GFX_PW, (size_t)cv->h * GFX_PW * sizeof(uint16_t));   // the DMA reads the PSRAM, not the cache
        return;
    }
    static CORE_BIG uint16_t line[GFX_PW];                      // turned over: last row first, each back to front
    for (int r = 0; r < cv->h; r++) {
        const canvas_t one = { cv->px + r * GFX_PW, cv->y0 + r, 1, 0, 0, 0, 0 };
        gfx_pack565(&one, line);
        uint16_t *to = fb + (GFX_PH - 1 - one.y0) * GFX_PW;
        for (int x = 0; x < GFX_PW; x++) to[GFX_PW - 1 - x] = line[x];
        w7_written(to, GFX_PW * sizeof(uint16_t));
    }
}

void disp_frame_end(void) { if (s_ok && s_two) w7_show(s_draw); }   // from the next panel frame on

uint32_t disp_frame_us(void)
{
    uint32_t p = s_ok ? w7_period_us() : 0;
    return p ? p : 30000;
}

void disp_log(void) { if (s_ok) w7_log(); }

/* the frame the panel shows, for OWLOS SHOT (main.c): the background alone, what moves (ovl.c) is put over it as the
 * panel is fed and is not in it. flipped: it holds the picture turned 180 degrees (disp_flip) */
const uint16_t *disp_shown(int *flipped)
{
    if (flipped) *flipped = s_flip;
    return s_ok ? w7_fb(w7_active()) : NULL;
}

void disp_flip(int on)
{
    s_flip = on ? 1 : 0;
    ovl_flip(on);
}

#if RADAR_TUBE
int       disp_tube_ready(void) { return s_ok && s_two; }     // turned over too: the tube writes its frames turned (tube.c)
void      disp_tube_third(void *fb) { w7_third(fb); }
uint16_t *disp_tube_frame(int k) { return w7_fb(k); }
int       disp_tube_shown(void) { return w7_active(); }
int       disp_tube_next(void) { return w7_pending(); }
void      disp_tube_show(int k) { w7_show(k); }
void      disp_tube_written(const void *at, size_t bytes) { w7_written(at, bytes); }
uint32_t  disp_tube_frames(void) { return w7_frames(); }
uint32_t  disp_tube_late(void) { return w7_late(); }
void      disp_tube_pace(void) { w7_pace(); }
#endif

#if DISP_RGB_LAYER
/* the two colour orders, BOOT in the first seconds or the site, as lcd_rgb.c has them. before disp_init: the
 * pins the panel starts with. after: the library cannot start its panel again, so the board starts again in
 * the other colours (main.c pick_screen has saved the choice by then) */
int disp_profiles(void) { return LCD_PROFILES; }
const char *disp_profile_name(void) { return PROFILE_NAME[s_profile]; }
void disp_profile(int p)
{
    p = p >= 0 && p < LCD_PROFILES ? p : 0;
    if (!s_started) {
        s_profile = p;
        return;
    }
    if (p == s_profile) return;
    ESP_LOGW(TAG, "the screen starts as %s from now on: restarting", PROFILE_NAME[p]);
    vTaskDelay(pdMS_TO_TICKS(300));                    // the log line and the console's answer out first
    esp_restart();
}
#else
int disp_profiles(void) { return 1; }
void disp_profile(int p) { (void)p; }
const char *disp_profile_name(void) { return "RGB"; }
#endif
void disp_pack_under(const canvas_t *under) { disp_strip(under); }
void disp_strip2(const canvas_t *cv, int under_rows) { (void)under_rows; disp_strip(cv); }
int disp_rows(int rows) { (void)rows; return 1; }
uint32_t disp_frame_ms(void) { return 0; }
void disp_full_next(void) { }
uint32_t disp_lost(void) { return 0; }
void disp_wait_idle(void) { }

#endif
