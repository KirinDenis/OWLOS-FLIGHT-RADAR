/*
 * what the M5Stack CoreS3 has round its screen (board.h DISPLAY_CORES3_320x240): the power chip, an AXP2101,
 * feeds the screen's light, and an IO expander, an AW9523B, holds the resets of the screen, the touch and the
 * speaker's amplifier. both are on the touch's I2C bus. the screen itself is lcd_spi.c's.
 * the values are M5Stack's own (M5GFX 0.2, src/board_detect/m5/pmic_ops.hpp and M5GFX.cpp, MIT)
 */
#include "cores3.h"
#include "board.h"
#if BOARD_CORES3

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "cores3";

#define AXP_ADDR 0x34
#define AW_ADDR  0x58

static i2c_master_dev_handle_t s_axp, s_aw;

static void put(i2c_master_dev_handle_t d, uint8_t reg, uint8_t v)
{
    if (i2c_master_transmit(d, (const uint8_t[]){ reg, v }, 2, 100) != ESP_OK)
        ESP_LOGE(TAG, "%s: register %02x not written", d == s_axp ? "AXP2101" : "AW9523B", reg);
}

/* some bits of a register, the others as they are. a register that could not be read is left alone */
static void bits(i2c_master_dev_handle_t d, uint8_t reg, uint8_t clear, uint8_t set)
{
    uint8_t v = 0;
    if (i2c_master_transmit_receive(d, &reg, 1, &v, 1, 100) != ESP_OK) {
        ESP_LOGE(TAG, "%s: register %02x not read", d == s_axp ? "AXP2101" : "AW9523B", reg);
        return;
    }
    put(d, reg, (uint8_t)((v & ~clear) | set));
}

void cores3_power_on(void)
{
    s_aw = i2c_dev(AW_ADDR);
    s_axp = i2c_dev(AXP_ADDR);
    bits(s_axp, 0x23, 0x1F, 0);                        // a dip on USB does not turn the board off
    bits(s_axp, 0x90, 0x80, 0);                        // the light off till there is a picture: the chip keeps it over a restart
    /* the expander's outputs: P0_0 the touch's reset, P0_2 the amplifier's, P1_0 the camera's, P1_1 the
     * screen's. all held low, and the amplifier stays so: the radar is silent. P0_1, P0_5 and P1_7 switch
     * the 5 V of the sockets: as they are */
    bits(s_aw, 0x02, 0x05, 0);
    bits(s_aw, 0x03, 0x03, 0);
    put(s_aw, 0x04, 0x18);                             // which pins are inputs
    put(s_aw, 0x05, 0x0C);
    put(s_aw, 0x11, 0x10);                             // port 0 drives both ways
    put(s_aw, 0x12, 0xFF);                             // pins, not LED drivers
    put(s_aw, 0x13, 0xFF);
    bits(s_axp, 0x90, 0, 0x3F);                        // the 3.3 V and 1.8 V rails
    put(s_axp, 0x94, 28);                              // the camera's and the SD slot's, 3.3 V
    put(s_axp, 0x95, 28);
    vTaskDelay(pdMS_TO_TICKS(20));
    bits(s_aw, 0x02, 0, 0x01);                         // the touch and the screen out of reset
    bits(s_aw, 0x03, 0, 0x03);
    vTaskDelay(pdMS_TO_TICKS(120));
}

/* the light is the power chip's DLDO1, 2.5 to 3.3 V in steps of 0.1 (M5Stack's range: under it the LED is
 * dark). nine steps, so written only when the step changes */
void cores3_backlight(int percent)
{
    static int was = -1;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    const int step = percent ? 20 + (percent * 8 + 50) / 100 : 0;
    if (step == was || !s_axp) return;
    if (step) put(s_axp, 0x99, (uint8_t)step);
    if (!step || was <= 0) bits(s_axp, 0x90, step ? 0 : 0x80, step ? 0x80 : 0);
    was = step;
}

/* --- which screen --- the CoreS3 came with an ILI9342C and later with an ILI9342E, whose start-up is
 * another. the E gives back what is written to its register DDh, the C has none, and says 9342 at D3h once
 * its own key is in. asked by hand on the screen's pins before the SPI driver takes them: the answer comes
 * back on MOSI */
static void clk(void)
{
    esp_rom_delay_us(1);
    gpio_set_level(PIN_LCD_SCLK, 1);
    esp_rom_delay_us(1);
    gpio_set_level(PIN_LCD_SCLK, 0);
    esp_rom_delay_us(1);
}

static void send(int dc, uint8_t v)
{
    gpio_set_level(PIN_LCD_DC, dc);
    for (int i = 7; i >= 0; i--) {
        gpio_set_level(PIN_LCD_MOSI, v >> i & 1);
        clk();
    }
}

static void writen(uint8_t c, const uint8_t *v, int n)
{
    gpio_set_level(PIN_LCD_CS, 0);
    send(0, c);
    for (int i = 0; i < n; i++) send(1, v[i]);
    send(0, 0x00);
    gpio_set_level(PIN_LCD_CS, 1);
}

static void write1(uint8_t c, uint8_t v) { writen(c, &v, 1); }

static uint8_t read_par(uint8_t c, uint8_t index)
{
    uint8_t v = 0;
    write1(0xD9, 0x10 | index);                        // which byte of the answer
    gpio_set_level(PIN_LCD_CS, 0);
    send(0, c);
    gpio_set_level(PIN_LCD_DC, 1);
    gpio_set_direction(PIN_LCD_MOSI, GPIO_MODE_INPUT);
    clk();
    for (int i = 0; i < 8; i++) {
        esp_rom_delay_us(1);
        v = (uint8_t)(v << 1 | gpio_get_level(PIN_LCD_MOSI));
        gpio_set_level(PIN_LCD_SCLK, 1);
        esp_rom_delay_us(1);
        gpio_set_level(PIN_LCD_SCLK, 0);
    }
    gpio_set_level(PIN_LCD_CS, 1);
    gpio_set_direction(PIN_LCD_MOSI, GPIO_MODE_OUTPUT);
    send(0, 0x00);
    return v >> 1 & 0x7F;                              // it comes a clock early
}

int cores3_screen_is_e(void)
{
    gpio_config_t out = {
        .pin_bit_mask = 1ULL << PIN_LCD_SCLK | 1ULL << PIN_LCD_MOSI | 1ULL << PIN_LCD_DC | 1ULL << PIN_LCD_CS,
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_set_level(PIN_LCD_CS, 1);
    gpio_set_level(PIN_LCD_SCLK, 0);
    gpio_config(&out);
    write1(0xD9, 0x00);
    write1(0xDD, 0x01);
    write1(0xCB, 0x1C);
    const uint8_t dd = read_par(0xDD, 1), cb = read_par(0xCB, 1);
    write1(0xD9, 0x00);
    if (dd == 0x01 && cb == 0x1C) {
        ESP_LOGI(TAG, "the screen is an ILI9342E");
        return 1;
    }
    writen(0xC8, (const uint8_t[]){ 0xFF, 0x93, 0x42 }, 3);
    const uint8_t hi = read_par(0xD3, 2), lo = read_par(0xD3, 3);
    write1(0xD9, 0x00);
    if (hi == (0x93 & 0x7F) && lo == 0x42)             // the top bit is lost in the reading
        ESP_LOGI(TAG, "the screen is an ILI9342C");
    else
        ESP_LOGW(TAG, "the screen says neither (%02x %02x, %02x %02x), taken for an ILI9342C", dd, cb, hi, lo);
    return 0;
}
#endif
