/* the screen on e-paper: the SSD1683 of the 4.2" CrowPanel, 400x300, bit-banged, four greys. the strips are turned
 * into 2-bit codes (core/paper.c) and collected into a frame; disp_frame_end prints it with a full 4-grey refresh,
 * about 3 s, the panel flashing as it does. nothing is drawn on top here: the card is printed whole every time.
 * codes: 3 white, 2 light grey, 1 dark grey, 0 black. RAM 0x24 gets bit 0 of the code, RAM 0x26 bit 1.
 * cut down from OWLOS Flight Radar's firmware/main/epd.c (MIT), where this panel runs; its start-up and its grey
 * waveform are ViewOwl's, the greys moved to the middle on the radar's bench. the partial refresh is left out */
#include <string.h>
#include "display.h"
#include "paper.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_rom_sys.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "epd";

#define SPI_DELAY_US    1         /* half a clock: the panel is happy well under 1 MHz */
#define BUSY_TIMEOUT_MS 10000

static uint8_t *s_frame;          /* 2-bit codes, 4 pixels a byte, the left one on top */
#define FRAME_BYTES (PAPER_STRIDE * GFX_H)

/* --- bit-banged, CS up after every byte as in ViewOwl --- */

static void wr_bus(uint8_t d)
{
    gpio_set_level(EPD_PIN_CS, 0);
    for (int i = 0; i < 8; i++) {
        gpio_set_level(EPD_PIN_SCK, 0);
        gpio_set_level(EPD_PIN_MOSI, (d & 0x80) ? 1 : 0);
        esp_rom_delay_us(SPI_DELAY_US);
        gpio_set_level(EPD_PIN_SCK, 1);           // sampled on the rising edge
        esp_rom_delay_us(SPI_DELAY_US);
        d <<= 1;
    }
    gpio_set_level(EPD_PIN_CS, 1);
}

static void wr_cmd(uint8_t c)
{
    gpio_set_level(EPD_PIN_DC, 0);
    wr_bus(c);
    gpio_set_level(EPD_PIN_DC, 1);
}

static void wr_data(uint8_t d)
{
    wr_bus(d);                                    // DC is already high
}

static void wait_busy(void)
{
    int waited = 0;
    while (gpio_get_level(EPD_PIN_BUSY) == 1) {   // high = busy
        vTaskDelay(pdMS_TO_TICKS(10));
        if (esp_task_wdt_status(NULL) == ESP_OK) {
            esp_task_wdt_reset();                 /* a refresh takes seconds: it is not a hang */
        }
        waited += 10;
        if (waited >= BUSY_TIMEOUT_MS) {
            ESP_LOGE(TAG, "BUSY stuck high for %d ms, check GPIO%d", waited, EPD_PIN_BUSY);
            return;
        }
    }
}

/* the 2-bit code of pixel x, y of the frame */
static inline uint8_t code_at(int x, int y)
{
    return (uint8_t)((s_frame[y * PAPER_STRIDE + (x >> 2)] >> (6 - 2 * (x & 3))) & 3);
}

/* 8 pixels from x0 on, one bit of each code (bit 0 for RAM 0x24, bit 1 for 0x26) */
static uint8_t plane8(int x0, int y, int bit)
{
    uint8_t out = 0;
    for (int k = 0; k < 8; k++) {
        out = (uint8_t)(out << 1 | ((code_at(x0 + k, y) >> bit) & 1));
    }
    return out;
}

static void load_lut(const uint8_t *lut)
{
    wr_cmd(0x32);                                 // grey waveform, 227 bytes
    for (int i = 0; i < 227; i++) {
        wr_data(lut[i]);
    }
    wr_cmd(0x3F); wr_data(lut[227]);              // LUT end option
    wr_cmd(0x03); wr_data(lut[228]);              // gate voltage
    wr_cmd(0x04); wr_data(lut[229]); wr_data(lut[230]); wr_data(lut[231]);   // source VSH1/VSH2/VSL
    wr_cmd(0x2C); wr_data(lut[232]);              // VCOM
}

/* ViewOwl's (Waveshare's 4.2" V2), the two greys moved to the middle. a grey is the third group,
 * repeated 5 times: frames towards white, then towards black. as it came the greys were 8:3 and 8:5,
 * 220 and 50 of 255, the light one not to be seen on the glass. a frame more or less of white each
 * on the radar's bench, and a photo of the printed bands had four tones */
static const uint8_t LUT_4GRAY[233] = {
    0x01, 0x0A, 0x1B, 0x0F, 0x03, 0x01, 0x01,
    0x05, 0x0A, 0x01, 0x0A, 0x01, 0x01, 0x01,
    0x05, 0x08, 0x03, 0x02, 0x04, 0x01, 0x01,
    0x01, 0x04, 0x04, 0x02, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x0A, 0x1B, 0x0F, 0x03, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x48, 0x03, 0x82, 0x84, 0x01, 0x01,
    0x01, 0x84, 0x84, 0x82, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x0A, 0x1B, 0x8F, 0x03, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x49, 0x83, 0x82, 0x04, 0x01, 0x01,     // dark grey: 9 frames white to 5 black (was 8, it came out all but black)
    0x01, 0x04, 0x04, 0x02, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x8A, 0x1B, 0x8F, 0x03, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x47, 0x83, 0x02, 0x04, 0x01, 0x01,     // light grey: 7 frames white to 3 black (was 8, it came out all but white)
    0x01, 0x04, 0x04, 0x02, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x8A, 0x9B, 0x8F, 0x03, 0x01, 0x01,
    0x05, 0x4A, 0x01, 0x8A, 0x01, 0x01, 0x01,
    0x05, 0x48, 0x03, 0x42, 0x04, 0x01, 0x01,
    0x01, 0x04, 0x04, 0x42, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x02, 0x00, 0x00, 0x07, 0x17, 0x41, 0xA8,
    0x32, 0x30,
};

static void reset(void)
{
    gpio_set_level(EPD_PIN_RES, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(EPD_PIN_RES, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(EPD_PIN_RES, 1);
    vTaskDelay(pdMS_TO_TICKS(10));
}

static void window_all(void)
{
    wr_cmd(0x44); wr_data(0); wr_data((GFX_W - 1) >> 3);          // X in bytes
    wr_cmd(0x45); wr_data(0); wr_data(0); wr_data((GFX_H - 1) & 255); wr_data((GFX_H - 1) >> 8);
    wr_cmd(0x4E); wr_data(0);
    wr_cmd(0x4F); wr_data(0); wr_data(0);
}

static void init_4gray(void)
{
    reset();
    wait_busy();
    wr_cmd(0x12);                                 // soft reset
    wait_busy();
    wr_cmd(0x21); wr_data(0x00); wr_data(0x00);   // display update control 1
    wr_cmd(0x3C); wr_data(0x03);                  // border
    wr_cmd(0x0C); wr_data(0x8B); wr_data(0x9C); wr_data(0xA4); wr_data(0x0F);   // booster soft start
    load_lut(LUT_4GRAY);
    wr_cmd(0x11); wr_data(0x03);                  // X+, Y+
    window_all();
    wait_busy();
}

static void push(void)
{
    init_4gray();
    for (int bit = 0; bit < 2; bit++) {
        window_all();
        wr_cmd(bit ? 0x26 : 0x24);
        for (int y = 0; y < GFX_H; y++) {
            for (int x = 0; x < GFX_W; x += 8) {
                wr_data(plane8(x, y, bit));
            }
        }
    }
    wr_cmd(0x22);
    wr_data(0xCF);                                /* show it with the grey waveform */
    wr_cmd(0x20);
    wait_busy();
}

void disp_init(void)
{
    gpio_config_t out = {
        .pin_bit_mask = (1ULL << EPD_PIN_SCK) | (1ULL << EPD_PIN_MOSI) | (1ULL << EPD_PIN_RES) |
                        (1ULL << EPD_PIN_DC) | (1ULL << EPD_PIN_CS) | (1ULL << EPD_PIN_PWR),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&out));
    gpio_config_t in = { .pin_bit_mask = 1ULL << EPD_PIN_BUSY, .mode = GPIO_MODE_INPUT };
    ESP_ERROR_CHECK(gpio_config(&in));
    gpio_set_level(EPD_PIN_PWR, 1);               /* the panel's power */
    gpio_set_level(EPD_PIN_CS, 1);
    gpio_set_level(EPD_PIN_RES, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
    s_frame = heap_caps_malloc(FRAME_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);   /* 30 KB: no PSRAM wanted */
    if (!s_frame) {
        ESP_LOGE(TAG, "no memory for the frame");
        return;
    }
    memset(s_frame, 0xFF, FRAME_BYTES);
    ESP_LOGI(TAG, "e-paper %dx%d, 4 greys", GFX_W, GFX_H);
}

void disp_strip(const canvas_t *cv)
{
    if (s_frame) {
        paper_pack(cv, s_frame);
    }
}

void disp_frame_end(void)
{
    if (!s_frame) {
        return;
    }
    const int64_t t0 = esp_timer_get_time();
    push();
    ESP_LOGI(TAG, "printed with 4 greys in %d ms", (int)((esp_timer_get_time() - t0) / 1000));
}

int disp_profiles(void)
{
    return 1;
}

const char *disp_profile_name(void)
{
    return "SSD1683";
}

void disp_profile(int p)
{
    (void)p;
}
