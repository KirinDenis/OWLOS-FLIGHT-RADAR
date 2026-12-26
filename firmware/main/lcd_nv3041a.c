/*
 * NV3041A on the Guition JC4827W543 (4.3", 480x272 lying down), on QSPI. no DC pin: a command is a
 * QSPI write, 0x02 on one line, then the register as a 24 bit address (reg << 8) and its bytes on
 * one line. the pixels go as 0x32 with the address 0x3C << 8 (memory write, go on) and the data on
 * all four lines, after a 0x2C of their own that puts the chip at the window's start.
 * the start-up values are Arduino_GFX's (moononournation, Arduino_NV3041A.h), the library the maker's
 * own demos run; pins in board.h.
 *
 * the glass lies as the picture does, so a strip is packed (gfx_pack565) straight into one of two
 * DMA buffers and queued, and the next one is drawn while it goes out.
 * run on one 2026-12-21 at 32 MHz: the picture steady and the right way up
 */
#include "display.h"
#if DISP_NV3041A

#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "lcd";

_Static_assert(GFX_PW == 480 && GFX_PH == 272, "the NV3041A's glass is 480x272");
_Static_assert(GFX_PW * DISP_STRIP * 2 <= 32768, "a strip is one SPI transfer, 32 KB at most on the S3");

#define QSPI_CMD_1LINE 0x02
#define QSPI_CMD_4LINE 0x32

#define MADCTL_UP   0xC0         // MY|MX: the maker's rotation 0
#define MADCTL_OVER 0x00         // and the same turned 180 degrees

static spi_device_handle_t   s_spi;
static uint16_t             *s_dma[2];
static spi_transaction_ext_t s_t[2];
static int                   s_cur, s_busy;
static int                   s_flip, s_flip_sent = -1;   // -1: the panel has not been told yet
static int                   s_profile, s_inv_sent = -1;  // the inversion: LCD_PROFILES, board.h
static uint32_t              s_lost;

static const char *const PROFILE_NAME[LCD_PROFILES] = { "NORMAL", "INVERTED" };

uint32_t disp_lost(void) { return s_lost; }
uint32_t disp_frame_ms(void) { return 0; }
void disp_frame_end(void) { }
void disp_full_next(void) { }

/* one register and up to 4 bytes, all on one line. waits till it is out. the bytes go in the
 * transaction itself: no buffer for the driver to copy, none to run out of */
static void reg(uint8_t c, const uint8_t *d, int n)
{
    spi_transaction_t t;
    memset(&t, 0, sizeof t);
    t.flags = n ? SPI_TRANS_USE_TXDATA : 0;            // a command alone with it set is refused
    t.cmd = QSPI_CMD_1LINE;
    t.addr = (uint32_t)c << 8;
    t.length = (size_t)n * 8;
    for (int i = 0; i < n && i < 4; i++) t.tx_data[i] = d[i];
    if (spi_device_polling_transmit(s_spi, &t) != ESP_OK) s_lost++;
}

static void reg1(uint8_t c, uint8_t v) { reg(c, &v, 1); }

/* 1: no strip in flight. one that is not out in 200 ms counts as lost and stays in flight: its
 * buffer is still the DMA's, so the caller sends nothing and the next call waits for it again */
static int wait_sent(void)
{
    if (!s_busy) return 1;
    spi_transaction_t *done;
    if (spi_device_get_trans_result(s_spi, &done, pdMS_TO_TICKS(200)) != ESP_OK) {
        s_lost++;
        return 0;
    }
    s_busy = 0;
    return 1;
}

void disp_wait_idle(void) { wait_sent(); }

/* register, value. 0xFF 0xA5 opens the maker's own registers, 0xFF 0x00 shuts them */
static const uint8_t INIT[][2] = {
    { 0xFF, 0xA5 },
    { 0x36, MADCTL_UP },
    { 0x3A, 0x01 },                                                    // 16-bit pixels, 5-6-5
    { 0x41, 0x03 },                                                    // Arduino_GFX: "03-16bit"
    { 0x44, 0x15 }, { 0x45, 0x15 },                                    // rows before and after a frame
    { 0x7D, 0x03 }, { 0xC1, 0xBB }, { 0xC2, 0x05 }, { 0xC3, 0x10 },    // the panel's voltages and their clocks
    { 0xC6, 0x3E }, { 0xC7, 0x25 }, { 0xC8, 0x11 }, { 0x7A, 0x5F },
    { 0x6F, 0x44 }, { 0x78, 0x70 }, { 0xC9, 0x00 }, { 0x67, 0x21 },
    { 0x51, 0x0A }, { 0x52, 0x76 }, { 0x53, 0x0A }, { 0x54, 0x76 },    // gate timing
    { 0x46, 0x0A }, { 0x47, 0x2A }, { 0x48, 0x0A }, { 0x49, 0x1A },    // source timing
    { 0x56, 0x43 }, { 0x57, 0x42 }, { 0x58, 0x3C }, { 0x59, 0x64 },
    { 0x5A, 0x41 }, { 0x5B, 0x3C }, { 0x5C, 0x02 }, { 0x5D, 0x3C },
    { 0x5E, 0x1F }, { 0x60, 0x80 }, { 0x61, 0x3F }, { 0x62, 0x21 },
    { 0x63, 0x07 }, { 0x64, 0xE0 }, { 0x65, 0x02 },
    { 0xCA, 0x20 }, { 0xCB, 0x52 }, { 0xCC, 0x10 }, { 0xCD, 0x42 },    // charge pump timing
    { 0xD0, 0x20 }, { 0xD1, 0x52 }, { 0xD2, 0x10 }, { 0xD3, 0x42 },
    { 0xD4, 0x0A }, { 0xD5, 0x32 },
    { 0x80, 0x00 }, { 0xA0, 0x00 }, { 0x81, 0x07 }, { 0xA1, 0x06 },    // gamma, plus and minus in pairs
    { 0x82, 0x02 }, { 0xA2, 0x01 }, { 0x86, 0x11 }, { 0xA6, 0x10 },
    { 0x87, 0x27 }, { 0xA7, 0x27 }, { 0x83, 0x37 }, { 0xA3, 0x37 },
    { 0x84, 0x35 }, { 0xA4, 0x35 }, { 0x85, 0x3F }, { 0xA5, 0x3F },
    { 0x88, 0x0B }, { 0xA8, 0x0B }, { 0x89, 0x14 }, { 0xA9, 0x14 },
    { 0x8A, 0x1A }, { 0xAA, 0x1A }, { 0x8B, 0x0A }, { 0xAB, 0x0A },
    { 0x8C, 0x14 }, { 0xAC, 0x08 }, { 0x8D, 0x17 }, { 0xAD, 0x07 },
    { 0x8E, 0x16 }, { 0xAE, 0x06 }, { 0x8F, 0x1B }, { 0xAF, 0x07 },
    { 0x90, 0x04 }, { 0xB0, 0x04 }, { 0x91, 0x0A }, { 0xB1, 0x0A },
    { 0x92, 0x16 }, { 0xB2, 0x15 },
    { 0xFF, 0x00 },
};

void disp_backlight(int percent)
{
    if (!s_dma[0]) percent = 0;                        // no strips can be sent (disp_init): dark, not the panel's raw memory lit
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)(1023 * percent / 100));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

/* the picture turned 180 degrees: the panel is told before the next frame's first strip */
void disp_flip(int on) { s_flip = on ? 1 : 0; }

int disp_profiles(void) { return LCD_PROFILES; }
const char *disp_profile_name(void) { return PROFILE_NAME[s_profile]; }

/* before disp_init or after: the panel is told before the next frame's first strip, as the flip */
void disp_profile(int p) { s_profile = p >= 0 && p < LCD_PROFILES ? p : 0; }

void disp_init(void)
{
    // the light dark till main.c turns it up
    ledc_timer_config_t tcfg = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&tcfg));
    ledc_channel_config_t ccfg = {
        .gpio_num = PIN_LCD_BL,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ccfg));

#ifdef PIN_SD_CS
    // the SD slot shares the touch's wires: its chip select up, so a card in it keeps quiet
    gpio_config_t sd = { .pin_bit_mask = 1ULL << PIN_SD_CS, .mode = GPIO_MODE_OUTPUT };
    gpio_config(&sd);
    gpio_set_level(PIN_SD_CS, 1);
#endif

    const size_t strip_bytes = (size_t)GFX_PW * DISP_STRIP * sizeof(uint16_t);
    spi_bus_config_t bus = {
        .data0_io_num = PIN_LCD_D0,
        .data1_io_num = PIN_LCD_D1,
        .data2_io_num = PIN_LCD_D2,
        .data3_io_num = PIN_LCD_D3,
        .sclk_io_num = PIN_LCD_SCLK,
        .data4_io_num = -1,
        .data5_io_num = -1,
        .data6_io_num = -1,
        .data7_io_num = -1,
        .max_transfer_sz = (int)strip_bytes,
        .flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_QUAD,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    spi_device_interface_config_t dev = {
        .command_bits = 8,
        .address_bits = 24,
        .mode = 0,
        .clock_speed_hz = LCD_SPI_HZ,
        .spics_io_num = PIN_LCD_CS,
        .flags = SPI_DEVICE_HALFDUPLEX,
        .queue_size = 2,
    };
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &s_spi));

    for (int i = 0; i < 2; i++) s_dma[i] = heap_caps_malloc(strip_bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_dma[0] || !s_dma[1]) {                      // both or none: disp_backlight and disp_strip look at the first
        ESP_LOGE(TAG, "no DMA memory for the strips: the screen stays dark");
        heap_caps_free(s_dma[0]);
        heap_caps_free(s_dma[1]);
        s_dma[0] = s_dma[1] = NULL;
    }

    reg(0x01, NULL, 0);                                // software reset: the panel's own reset is on the chip's
    vTaskDelay(pdMS_TO_TICKS(120));
    for (size_t i = 0; i < sizeof INIT / sizeof INIT[0]; i++) reg1(INIT[i][0], INIT[i][1]);
    reg1(0x11, 0x00);                                  // sleep out
    vTaskDelay(pdMS_TO_TICKS(120));
    reg(s_profile ? 0x21 : 0x20, NULL, 0);             // inversion on or off
    s_inv_sent = s_profile;
    reg1(0x29, 0x00);                                  // display on
    vTaskDelay(pdMS_TO_TICKS(100));
    if (s_lost) ESP_LOGE(TAG, "%u of the panel's start-up commands did not go out", (unsigned)s_lost);
    ESP_LOGI(TAG, "NV3041A %dx%d on QSPI %d MHz, %d-row strips", GFX_PW, GFX_PH, LCD_SPI_HZ / 1000000, DISP_STRIP);
}

void disp_strip(const canvas_t *cv)
{
    if (!s_dma[0]) return;
    uint16_t *d = s_dma[s_cur];       // this one went out two strips ago and was waited for
    gfx_pack565(cv, d);

    if (!wait_sent()) return;         // the window may change only once the strip before is out
    if (cv->y0 == 0 && s_flip != s_flip_sent) {
        reg1(0x36, s_flip ? MADCTL_OVER : MADCTL_UP);
        s_flip_sent = s_flip;
    }
    if (cv->y0 == 0 && s_profile != s_inv_sent) {
        reg(s_profile ? 0x21 : 0x20, NULL, 0);
        s_inv_sent = s_profile;
    }
    const int x1 = GFX_PW - 1, y0 = cv->y0, y1 = cv->y0 + cv->h - 1;
    reg(0x2A, (const uint8_t[]){ 0, 0, x1 >> 8, x1 & 255 }, 4);
    reg(0x2B, (const uint8_t[]){ y0 >> 8, y0 & 255, y1 >> 8, y1 & 255 }, 4);
    reg(0x2C, NULL, 0);

    spi_transaction_ext_t *t = &s_t[s_cur];
    memset(t, 0, sizeof *t);
    t->base.flags = SPI_TRANS_MODE_QIO;
    t->base.cmd = QSPI_CMD_4LINE;
    t->base.addr = 0x3C << 8;         // memory write, go on
    t->base.length = (size_t)GFX_PW * cv->h * 16;
    t->base.tx_buffer = d;
    if (spi_device_queue_trans(s_spi, &t->base, pdMS_TO_TICKS(200)) == ESP_OK) {
        s_busy = 1;
        s_cur ^= 1;
    } else {
        s_lost++;
    }
}

#endif
