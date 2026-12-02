/*
 * ST77922 on the Freenove FNK0104N (3.5", 320x480 standing), on QSPI. no DC pin: every command
 * is a QSPI write, 0x02 on one line then the register as a 24 bit address (reg << 8) and its
 * bytes on one line; the pixels go as 0x32, the address 0x2C << 8, and the data on all four lines.
 * the start-up is Freenove's (their TFT_eSPI 2.5.43, ST77922.cpp), pins there and in board.h.
 *
 * the glass stands, and Freenove's own driver turns its landscape in software (MADCTL stays
 * standing), so that is what this does too: a strip of the lying picture is a band of columns on
 * the standing glass. each strip is packed (gfx_pack565), turned into one of two DMA buffers, and
 * queued; the next one is drawn and turned while it goes out.
 * run on one 2026-11-28 at 40 MHz: picture and colours right
 */
#include "display.h"
#if DISP_ST77922

#include <string.h>
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "lcd";

#define PANEL_W 320      // the glass standing: GFX_H across
#define PANEL_H 480      // and GFX_W down

_Static_assert(GFX_W == PANEL_H && GFX_H == PANEL_W, "the FNK0104N's picture is its glass lying down");

#define QSPI_CMD_1LINE 0x02
#define QSPI_CMD_4LINE 0x32

static spi_device_handle_t   s_spi;
static uint16_t             *s_pack;      // the strip as drawn, GFX_W x DISP_STRIP row by row
static uint16_t             *s_dma[2];    // the strip turned to the standing glass
static spi_transaction_ext_t s_t[2];
static int                   s_cur, s_busy, s_flip;
static uint32_t              s_lost;

uint32_t disp_lost(void) { return s_lost; }
uint32_t disp_frame_ms(void) { return 0; }
void disp_frame_end(void) { }
void disp_full_next(void) { }

/* one register and its bytes, all on one line. waits till it is out */
static void reg(uint8_t c, const uint8_t *d, int n)
{
    spi_transaction_ext_t t;
    memset(&t, 0, sizeof t);
    t.base.flags = SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
    t.base.cmd = QSPI_CMD_1LINE;
    t.base.addr = (uint32_t)c << 8;
    t.command_bits = 8;
    t.address_bits = 24;
    t.base.length = (size_t)n * 8;
    t.base.tx_buffer = n ? d : NULL;
    /* counted with the strips lost: the driver copies a buffer not fit for DMA into one of its own, and with the heap
     * short that copy fails, the command with it (a window's, and a strip lands where the last one did) */
    if (spi_device_polling_transmit(s_spi, &t.base) != ESP_OK) s_lost++;
}

/* the strip in flight is out. max 200 ms, then it counts as lost */
static void wait_sent(void)
{
    if (!s_busy) return;
    spi_transaction_t *done;
    if (spi_device_get_trans_result(s_spi, &done, pdMS_TO_TICKS(200)) != ESP_OK) s_lost++;
    s_busy = 0;
}

void disp_wait_idle(void) { wait_sent(); }

typedef struct {
    uint8_t cmd;
    uint8_t len;
    uint8_t delay_ms;
    uint8_t data[16];
} init_cmd_t;

/* Freenove's ST77922 start-up, as it is. 0x21 inverts the colours, the panel wants that */
static const init_cmd_t INIT[] = {
    { 0xF1, 1, 0, { 0x00 } },
    { 0x60, 3, 0, { 0x00, 0x00, 0x00 } },
    { 0x65, 1, 0, { 0x80 } },
    { 0x79, 1, 0, { 0x06 } },
    { 0x7B, 3, 0, { 0x00, 0x08, 0x08 } },
    { 0x80, 11, 0, { 0x55, 0x62, 0x2F, 0x17, 0xF0, 0x52, 0x70, 0xD2, 0x52, 0x62, 0xEA } },
    { 0x81, 4, 0, { 0x26, 0x52, 0x72, 0x27 } },
    { 0x84, 2, 0, { 0x92, 0x25 } },
    { 0x87, 6, 0, { 0x10, 0x10, 0x58, 0x00, 0x02, 0x3A } },
    { 0x88, 15, 0, { 0x00, 0x00, 0x2C, 0x10, 0x04, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x06 } },
    { 0x89, 3, 0, { 0x00, 0x00, 0x00 } },
    { 0x8A, 11, 0, { 0x13, 0x00, 0x2C, 0x00, 0x00, 0x2C, 0x10, 0x10, 0x00, 0x3E, 0x19 } },
    { 0x8B, 9, 0, { 0x15, 0xB1, 0xB1, 0x44, 0x96, 0x2C, 0x10, 0x97, 0x8E } },
    { 0x8C, 13, 0, { 0x1D, 0xB1, 0xB1, 0x44, 0x96, 0x2C, 0x10, 0x50, 0x0F, 0x01, 0xC5, 0x12, 0x09 } },
    { 0x8D, 1, 0, { 0x0C } },
    { 0x8E, 6, 0, { 0x33, 0x01, 0x0C, 0x13, 0x01, 0x01 } },
    { 0xB3, 2, 0, { 0x00, 0x30 } },
    { 0xF1, 1, 0, { 0x00 } },
    { 0x71, 1, 0, { 0xD0 } },
    { 0x66, 2, 0, { 0x02, 0x3F } },
    { 0xBE, 3, 0, { 0x26, 0x00, 0x9D } },
    { 0x70, 12, 0, { 0x01, 0xA0, 0x11, 0x40, 0xE0, 0x00, 0x11, 0x69, 0x11, 0x00, 0x00, 0x1A } },
    { 0x90, 9, 0, { 0x04, 0x04, 0x55, 0x74, 0x00, 0x40, 0x43, 0x27, 0x27 } },
    { 0x91, 9, 0, { 0x04, 0x04, 0x55, 0x75, 0x00, 0x40, 0x42, 0x27, 0x27 } },
    { 0x92, 10, 0, { 0x04, 0x44, 0x55, 0xC0, 0x06, 0x00, 0x07, 0x05, 0x90, 0x27 } },
    { 0x93, 10, 0, { 0x04, 0x43, 0x11, 0x00, 0x00, 0x00, 0x00, 0x05, 0x90, 0x27 } },
    { 0x94, 6, 0, { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { 0x95, 5, 0, { 0x96, 0x16, 0x00, 0x00, 0xFF } },
    { 0x96, 12, 0, { 0x44, 0x53, 0x03, 0x12, 0x23, 0x24, 0x06, 0x05, 0x94, 0x27, 0x00, 0x44 } },
    { 0x97, 12, 0, { 0x44, 0x53, 0x47, 0x56, 0x20, 0x20, 0x02, 0x01, 0x94, 0x27, 0x00, 0x44 } },
    { 0xBA, 5, 0, { 0x55, 0x94, 0x2D, 0x94, 0x27 } },
    { 0x9A, 7, 0, { 0x40, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00 } },
    { 0x9B, 7, 0, { 0x00, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00 } },
    { 0x9C, 13, 0, { 0x5C, 0x12, 0x00, 0x00, 0x10, 0x12, 0x00, 0x00, 0x10, 0x02, 0x00, 0x00, 0x00 } },
    { 0x9D, 8, 0, { 0x8A, 0x51, 0x00, 0x00, 0x00, 0x80, 0x1E, 0x01 } },
    { 0x9E, 7, 0, { 0x51, 0x00, 0x00, 0x00, 0x80, 0x1E, 0x01 } },
    { 0xB4, 12, 0, { 0x1D, 0x1C, 0x1E, 0x0B, 0x14, 0x02, 0x13, 0x09, 0x1E, 0x00, 0x1E, 0x10 } },
    { 0xB5, 12, 0, { 0x1D, 0x1C, 0x1E, 0x0A, 0x15, 0x03, 0x11, 0x08, 0x1E, 0x01, 0x1E, 0x12 } },
    { 0xB6, 7, 0, { 0x77, 0x77, 0x00, 0x0A, 0xFF, 0x0A, 0xFF } },
    { 0x86, 14, 0, { 0xCD, 0x04, 0xB1, 0x02, 0x58, 0x12, 0x58, 0x0C, 0x13, 0x01, 0xA5, 0x00, 0xA5, 0xA5 } },
    { 0xB7, 16, 0, { 0x07, 0x0A, 0x0E, 0x06, 0x05, 0x03, 0x2B, 0x03, 0x03, 0x42, 0x07, 0x10, 0x10, 0x2E, 0x3F, 0x0D } },
    { 0xB8, 16, 0, { 0x07, 0x0A, 0x0D, 0x05, 0x05, 0x02, 0x2B, 0x02, 0x03, 0x42, 0x06, 0x10, 0x0F, 0x2E, 0x3F, 0x0D } },
    { 0xB9, 2, 0, { 0x23, 0x23 } },
    { 0xBF, 6, 0, { 0x10, 0x14, 0x14, 0x0B, 0x0B, 0x0B } },
    { 0xF2, 1, 0, { 0x00 } },
    { 0x73, 5, 0, { 0x04, 0xDA, 0x12, 0x54, 0x47 } },
    { 0x77, 5, 0, { 0x6B, 0x5B, 0xFD, 0xC3, 0xC5 } },
    { 0x7A, 2, 0, { 0x15, 0x27 } },
    { 0x7B, 2, 0, { 0x04, 0x57 } },
    { 0x7E, 2, 0, { 0x01, 0x0E } },
    { 0xBF, 1, 0, { 0x36 } },
    { 0xE3, 2, 0, { 0x40, 0x40 } },
    { 0xF0, 1, 0, { 0x00 } },
    { 0xD0, 1, 0, { 0x00 } },
    { 0x2A, 4, 0, { 0x00, 0x00, (PANEL_W - 1) >> 8, (PANEL_W - 1) & 255 } },
    { 0x2B, 4, 0, { 0x00, 0x00, (PANEL_H - 1) >> 8, (PANEL_H - 1) & 255 } },
    { 0x21, 0, 0, { 0 } },                 // inversion on
    { 0x11, 0, 120, { 0 } },               // sleep out
    { 0x29, 0, 0, { 0 } },                 // display on
    { 0x2C, 0, 0, { 0 } },
    { 0x3A, 1, 0, { 0x01 } },              // Freenove's pixel format value, kept as it is
    { 0x36, 1, 0, { 0x00 } },              // MADCTL: standing, the turning is done here
    { 0x35, 1, 20, { 0x01 } },             // tearing line on
};

void disp_backlight(int percent)
{
    if (!s_pack) percent = 0;                          // no strips can be sent (disp_init): dark, not the panel's raw memory lit
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)(1023 * percent / 100));
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

/* the picture turned 180 degrees. the strips are turned here, so the next one goes the other way */
void disp_flip(int on) { s_flip = on ? 1 : 0; }

void disp_init(void)
{
    // the light dark till main.c turns it up, a BSS138 on the pin: high is lit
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

    const size_t strip_px = (size_t)GFX_W * DISP_STRIP;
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
        .max_transfer_sz = (int)(strip_px * sizeof(uint16_t)) + 16,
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

    s_pack = heap_caps_malloc(strip_px * sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    for (int i = 0; i < 2; i++) s_dma[i] = heap_caps_malloc(strip_px * sizeof(uint16_t), MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!s_pack || !s_dma[0] || !s_dma[1]) {
        /* all three or none: one that came was 15 KB of internal RAM kept for nothing, as no strip goes out without
         * the others (the review of 2026-12-02). s_pack NULL keeps the light off too (disp_backlight) */
        ESP_LOGE(TAG, "no DMA memory for the strips: the screen stays dark");
        heap_caps_free(s_pack);
        heap_caps_free(s_dma[0]);
        heap_caps_free(s_dma[1]);
        s_pack = s_dma[0] = s_dma[1] = NULL;
    }

    for (size_t i = 0; i < sizeof INIT / sizeof INIT[0]; i++) {
        reg(INIT[i].cmd, INIT[i].data, INIT[i].len);
        if (INIT[i].delay_ms) vTaskDelay(pdMS_TO_TICKS(INIT[i].delay_ms));
    }
    if (s_lost) ESP_LOGE(TAG, "%u of the panel's start-up commands did not go out", (unsigned)s_lost);
    ESP_LOGI(TAG, "ST77922 %dx%d on QSPI %d MHz, turned in software, %d-row strips", GFX_W, GFX_H,
             LCD_SPI_HZ / 1000000, DISP_STRIP);
}

/* a strip of the lying picture, rows y0 .. y0 + h - 1, is a band of h columns on the standing glass,
 * all of its 480 rows. as Freenove's rotation 1: the picture's (x, y) is the glass's (319 - y, x);
 * turned over, as their rotation 3: (y, 479 - x) */
void disp_strip(const canvas_t *cv)
{
    if (!s_pack || !s_dma[0] || !s_dma[1]) return;
    const int h = cv->h;
    gfx_pack565(cv, s_pack);
    uint16_t *d = s_dma[s_cur];       // this one went out two strips ago and was waited for
    int x0;
    if (!s_flip) {
        x0 = PANEL_W - cv->y0 - h;
        for (int py = 0; py < PANEL_H; py++) {
            const uint16_t *src = s_pack + (size_t)(h - 1) * GFX_W + py;
            uint16_t *o = d + (size_t)py * h;
            for (int k = 0; k < h; k++, src -= GFX_W) o[k] = *src;
        }
    } else {
        x0 = cv->y0;
        for (int py = 0; py < PANEL_H; py++) {
            const uint16_t *src = s_pack + (GFX_W - 1 - py);
            uint16_t *o = d + (size_t)py * h;
            for (int k = 0; k < h; k++, src += GFX_W) o[k] = *src;
        }
    }
    const int x1 = x0 + h - 1;

    wait_sent();                      // the window may change only once the strip before is out
    reg(0x2A, (const uint8_t[]){ x0 >> 8, x0 & 255, x1 >> 8, x1 & 255 }, 4);
    reg(0x2B, (const uint8_t[]){ 0, 0, (PANEL_H - 1) >> 8, (PANEL_H - 1) & 255 }, 4);

    spi_transaction_ext_t *t = &s_t[s_cur];
    memset(t, 0, sizeof *t);
    t->base.flags = SPI_TRANS_MODE_QIO | SPI_TRANS_VARIABLE_CMD | SPI_TRANS_VARIABLE_ADDR;
    t->base.cmd = QSPI_CMD_4LINE;
    t->base.addr = 0x2C << 8;         // memory write, from the window's start
    t->command_bits = 8;
    t->address_bits = 24;
    t->base.length = (size_t)PANEL_H * h * 16;
    t->base.tx_buffer = d;
    if (spi_device_queue_trans(s_spi, &t->base, pdMS_TO_TICKS(200)) == ESP_OK) s_busy = 1;
    else s_lost++;
    s_cur ^= 1;
}

#endif
