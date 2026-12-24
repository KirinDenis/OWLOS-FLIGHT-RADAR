/* Copyright (c) 2026 Michael Caldwell-Waller (chipguyhere). MIT License, see LICENSE in the repository root. */
/*
 * the Waveshare ESP32-S3-Touch-LCD-7 / -7B through chipguyhere's library (components/chipguy_lcd7_7b),
 * as a few C calls for lcd_wave7.c. by chipguyhere. the 5" CrowPanels through it too since the 0.17
 * beta (board.h DISP_RGB_LAYER): the library's other board (fork addition), with board.h's panel
 */
#include "board.h"
#if DISP_S3_LAYER

#include "ESP32S3_Touch_LCD_7_7B_Board.h"
#include "chipguy_ESP32S3_Touch_LCD_7_7B_display.h"
#include "esp_log.h"
#include "esp_timer.h"
extern "C" {
#include "i2c_bus.h"
}

static const char *TAG = "wave7";

static ESP32S3_Touch_LCD_7_7B_Board s_board;
// no scroll padding: the frame's rows lie one after the other, as the strips are packed
static ESP32S3_Touch_LCD_7_7B s_disp(s_board, 0, 0);

// the library's I2C goes over the firmware's bus (i2c_bus.c), which the GT911 in touch.c shares
extern "C" i2c_master_bus_handle_t arduino_shim_i2c_bus(int sda, int scl)
{
    (void)sda;
    (void)scl;
    return i2c_bus_get();
}

#if DISP_RGB_LAYER
/* the panel as board.h has it for this board: what lcd_rgb.c starts it with up to 0.16 */
static const int8_t PANEL_DATA[16] = { LCD_RGB_DATA };   // blue, green, red, lowest bit first
static ESP32S3_Touch_LCD_7_7B_Board::Other s_other = {
    RADAR_BOARD, GFX_PW, GFX_PH,
    LCD_RGB_H_PULSE, LCD_RGB_H_BACK, LCD_RGB_H_FRONT, LCD_RGB_V_PULSE, LCD_RGB_V_BACK, LCD_RGB_V_FRONT,
    LCD_RGB_HZ,
#ifdef LCD_RGB_SYNC_IDLE_LOW
    true,
#else
    false,
#endif
    PIN_LCD_DE, PIN_LCD_VSYNC, PIN_LCD_HSYNC, PIN_LCD_PCLK,
    { LCD_RGB_DATA },
};

// the colour order, before w7_begin: the second one trades the two groups of five, as lcd_rgb.c does
extern "C" void w7_profile(int p)
{
    for (int i = 0; i < 16; i++) {
        s_other.data[i] = PANEL_DATA[i];
    }
    if (p) {
        for (int i = 0; i < 5; i++) {
            s_other.data[i] = PANEL_DATA[11 + i];
            s_other.data[11 + i] = PANEL_DATA[i];
        }
    }
}
#endif

extern "C" int w7_begin(int model, int w, int h, ESP32S3_Touch_LCD_7_7B::RasterFn overlay,
                        ESP32S3_Touch_LCD_7_7B::RasterFn prepare, ESP32S3_Touch_LCD_7_7B::OverlayWantFn want,
                        ESP32S3_Touch_LCD_7_7B::OverlaySrcFn src)
{
#if DISP_RGB_LAYER
    s_board.setOther(&s_other);                        // no Waveshare expander to look for: the panel above
#endif
    /* the library's own GDMA fill copies each chunk from the PSRAM; the fill task sleeps till it has
     * landed and then puts the moving layer over it (setOverlay). a CPU copy of every chunk took the
     * whole core at 1024x600 (tried: thousands of late chunks). the DMA reads behind the cache, so
     * every strip packed into a frame is written back from it (w7_written) */
    if (!s_disp.begin(0, 0)) {
        ESP_LOGE(TAG, "the panel did not start, the library says why above");
        return 0;
    }
    if (!s_disp.allocateSecondFramebuffer()) ESP_LOGW(TAG, "no second frame: the background is drawn where it shows");
    s_board.touchReset();                              // the GT911 at 0x5D, before tp_init looks for it (the other board: done already, lcd_rgb.c)
    s_disp.setRangeWriteBack(true);                    // the strips are written back as they are packed: no whole-cache write-back at a flip
    /* the moving layer only on the glass this build is for (model, w x h): it is asked for this build's rows and chunks.
     * the model is the expander's address that answered (the library's begin), and an answer can be missed: a -7 taken
     * for a 7B ran its panel at 1024x600, the layer was asked for rows past its 480, and the fill task crashed (once on
     * the bench, 2026-12-23, as the board came up after a flash). lcd_wave7.c then starts the board again */
    if (overlay && s_board.model() == model && s_disp.width() == w && s_disp.height() == h) {
        s_disp.setOverlay(overlay, nullptr, prepare, want, src);
    }
    return s_board.model();
}

extern "C" void w7_written(const void *addr, size_t len) { s_disp.writeBackRange(addr, len); }
extern "C" int w7_width(void) { return s_disp.width(); }
extern "C" int w7_height(void) { return s_disp.height(); }
extern "C" uint16_t *w7_fb(int idx) { return s_disp.framebufferByIndex((uint8_t)idx); }
extern "C" int w7_active(void) { return s_disp.activeFramebuffer(); }
extern "C" int w7_pending(void) { return s_disp.pendingFramebuffer(); }
extern "C" void w7_show(int idx) { s_disp.setActiveFramebuffer((uint8_t)idx, false); }
#if RADAR_TUBE
extern "C" void w7_third(void *fb) { s_disp.lendThirdFramebuffer((uint16_t *)fb); }
extern "C" uint32_t w7_frames(void) { return s_disp.frameCount(); }
extern "C" uint32_t w7_late(void) { return g_bbDmaLate; }          // fills done after the panel had reached their rows
extern "C" void w7_pace(void) { s_disp.paceWrites(); }
#endif
/* the light the radar last asked for, said again by w7_log. the library lights it full at the start */
static volatile int s_bl_last = 100;

/* the 7B's expander is a small MCU of its own, running Waveshare's IO extension firmware. an owner's board
 * had every one of its lines go low in the middle of backlight changes while the chip still answered
 * (issue #21): the panel's supply off, the panel's and the touch's resets held, so a black screen and no
 * touch until the power went off. so the lines it keeps for us are read back, after each change of the
 * light and in w7_log. when they are not where they were put, they are set again from the library's copy
 * and the panel and the touch are started over, at most once in 5 s. the radar's UI task only */
typedef ESP32S3_Touch_LCD_7_7B_Board W7B;
static const uint8_t KEPT = (1 << W7B::EXIO_TOUCH_RST) | (1 << W7B::EXIO_LCD_RST) | (1 << W7B::EXIO_LCD_VDD_EN);
static unsigned s_pins_lost;
static int64_t  s_pins_at;

static uint8_t w7_pins(void)
{
    uint8_t io = s_board.exioReadAll();
    uint8_t want = KEPT;
    if (s_bl_last > 0) want |= 1 << W7B::EXIO_LCD_BL;         // the backlight's enable, while it is lit
    if ((io & want) != want) io = s_board.exioReadAll();       // a read that failed is 0 too: only twice is it so
    if ((io & want) == want) return io;
    const int64_t now = esp_timer_get_time();
    if (s_pins_lost && now - s_pins_at < 5000000) return io;  // started over not long ago: not again yet
    s_pins_at = now;
    s_pins_lost++;
    ESP_LOGW(TAG, "the expander had lost its lines (0x%02x, %u times since power on): set again, the panel and "
                  "the touch started over", io, s_pins_lost);
    s_board.lcdPower(true);                                    // the whole output byte from the library's copy, then
    s_board.exioPinMode(W7B::EXIO_LCD_VDD_EN, OUTPUT);         // the whole mode byte: begin()'s order, no glitch
    s_board.lcdReset();                                        // the RGB panel's whole bring-up, 110 ms
    s_disp.setBacklight(s_bl_last);                            // its PWM and the enable line
    s_board.touchReset();                                      // the GT911 back at 0x5D, INT low through it, 210 ms
    return s_board.exioReadAll();
}

extern "C" void w7_backlight(int percent)
{
    const int was = s_bl_last;
    s_bl_last = percent;
    if (s_board.model() != W7B::MODEL_7B) {
        s_disp.setBacklight(percent);
        return;
    }
    /* brighter or dimmer only: the PWM alone, as the enable line is on already. the library writes the
     * enable too, the whole output byte every time: half the writes to the chip that lost its lines in the
     * middle of them. main.c does not fade the 7B: one write a change */
    if (percent > 0 && was > 0) {
        s_board.setBacklightBrightness((uint8_t)(percent > 100 ? 100 : percent));
    } else {
        s_disp.setBacklight(percent);
    }
    w7_pins();
}
extern "C" uint32_t w7_period_us(void) { return s_disp.framePeriodUs(); }
extern "C" const char *w7_model_name(void) { return s_board.modelName(); }

extern "C" void w7_log(void)
{
    /* the backlight, said again (it was seen to go dim on its own, 2026-11-11, and not come back), at the
     * level the radar last set: written full, it undid SET's BACKLIGHT on the 7B every 10 s (issue #14).
     * did the expander take it, are its lines where they should be, and the supply the battery ADC
     * sees. a sag there when it dims points at the power, not the firmware */
    if (s_board.model() == ESP32S3_Touch_LCD_7_7B_Board::MODEL_7B) {
        const int pct = s_bl_last;
        const bool ok = pct > 0 && s_board.setBacklightBrightness((uint8_t)(pct > 100 ? 100 : pct));
        const uint8_t io = w7_pins();                          // and set again if they were lost
        ESP_LOGI(TAG, "backlight %d%%: %s; expander pins 0x%02x (backlight %s, panel reset %s, panel supply %s); "
                      "battery input %.2f V; lines lost %u times",
                 pct, pct <= 0 ? "off, not written" : ok ? "written ok" : "NOT ACKNOWLEDGED", io,
                 io & (1 << 2) ? "on" : "OFF", io & (1 << 3) ? "released" : "HELD",
                 io & (1 << 6) ? "on" : "OFF", s_board.batteryVoltage(), s_pins_lost);
    }
    static uint32_t skipped0, q0[4], dma0;
    static uint32_t early0;
    ESP_LOGI(TAG, "of the late rows, %u waited on the copy; %u copies started early", (unsigned)(g_ovlSkipDma - dma0),
             (unsigned)(g_ovlEarly - early0));
    dma0 = g_ovlSkipDma;
    early0 = g_ovlEarly;
    uint32_t q[4];
    for (int i = 0; i < 4; i++) { q[i] = g_ovlSkipQ[i] - q0[i]; q0[i] = g_ovlSkipQ[i]; }
    ESP_LOGI(TAG, "layer rows skipped for being late: %u (by quarter, top first: %u %u %u %u)",
             (unsigned)(g_ovlRowsSkipped - skipped0), (unsigned)q[0], (unsigned)q[1], (unsigned)q[2], (unsigned)q[3]);
    skipped0 = g_ovlRowsSkipped;
    static uint32_t prep0, spin0, fr0, all0;
    const uint32_t fr = s_disp.frameCount(), nf = fr - fr0 ? fr - fr0 : 1;
    ESP_LOGI(TAG, "fill a frame: prepare %u us, waiting on the copy %u us, overlay all told %u us",
             (unsigned)((g_ovlPrepCycles - prep0) / 240u / nf), (unsigned)((g_ovlSpinCycles - spin0) / 240u / nf),
             (unsigned)((g_ovlCycles - all0) / 240u / nf));
    prep0 = g_ovlPrepCycles; spin0 = g_ovlSpinCycles; fr0 = fr; all0 = g_ovlCycles;
    static uint32_t chunks0, cyc0;
    const uint32_t chunks = g_ovlChunks, cyc = g_ovlCycles;
    const uint32_t p = s_disp.framePeriodUs();
    ESP_LOGI(TAG, "panel %.1f Hz; layer: %u chunks, %u with a late row (all told), worst %u us (bounce period %u us), %u us a chunk; "
                  "fills dropped %u, desyncs %u",
             p ? 1e6 / p : 0.0, (unsigned)(chunks - chunks0), (unsigned)g_ovlLate, (unsigned)g_ovlMaxUs,
             (unsigned)g_bbPeriodUs, (unsigned)(chunks != chunks0 ? (cyc - cyc0) / 240u / (chunks - chunks0) : 0),
             (unsigned)g_bbDroppedCount, (unsigned)g_bbDesyncCount);
    chunks0 = chunks;
    cyc0 = cyc;
    g_ovlMaxUs = 0;
}

#endif
