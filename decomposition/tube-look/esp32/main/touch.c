/* the touch: the XPT2046, resistive, bit-banged on its own pins. the pressure is read first, a light press counts as
 * nothing, or the panel invents taps; then five reads an axis and the middle one. a press counts once two reads in
 * a row say so: one alone was found to be the chip's noise.
 * cut from the first decomposition, gfx-three-targets/esp32/main/touch.c, itself from OWLOS Flight Radar's
 * firmware/main/touch.c (MIT) */
#include "touch.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"

static const char *TAG = "touch";

#define Z_MIN 350                   /* below this it is not a press */

static void chip_select(int on)
{
    gpio_set_level(PIN_T_CS, !on);
}

/* a command byte out, then 16 bits in: a busy bit, 12 data bits, 3 zeros */
static int xfer(uint8_t cmd)
{
    for (int i = 7; i >= 0; i--) {
        gpio_set_level(PIN_T_MOSI, (cmd >> i) & 1);
        esp_rom_delay_us(1);
        gpio_set_level(PIN_T_CLK, 1);
        esp_rom_delay_us(1);
        gpio_set_level(PIN_T_CLK, 0);
    }
    gpio_set_level(PIN_T_MOSI, 0);
    unsigned v = 0;
    for (int i = 0; i < 16; i++) {
        esp_rom_delay_us(1);
        gpio_set_level(PIN_T_CLK, 1);
        esp_rom_delay_us(1);
        v = (v << 1) | (unsigned)gpio_get_level(PIN_T_MISO);
        gpio_set_level(PIN_T_CLK, 0);
    }
    return (int)((v >> 3) & 0xFFF);
}

static int median5(int *v)
{
    for (int i = 1; i < 5; i++) {
        for (int j = i; j > 0 && v[j - 1] > v[j]; j--) {
            int t = v[j];
            v[j] = v[j - 1];
            v[j - 1] = t;
        }
    }
    return v[2];
}

void tp_init(void)
{
    gpio_config_t out = {
        .pin_bit_mask = (1ULL << PIN_T_CLK) | (1ULL << PIN_T_MOSI) | (1ULL << PIN_T_CS),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&out);
    gpio_config_t in = {
        .pin_bit_mask = (1ULL << PIN_T_MISO) | (1ULL << PIN_T_IRQ),
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&in);
    gpio_set_level(PIN_T_CLK, 0);
    gpio_set_level(PIN_T_CS, 1);
    chip_select(1);
    xfer(0xD0);                       /* power down with the pen interrupt on */
    chip_select(0);
    ESP_LOGI(TAG, "XPT2046 on its own pins");
}

int tp_read(int *rx, int *ry)
{
    static int was;                   /* the read before said pressed */
    /* the chip pulls its pen interrupt low while the panel is pressed: high, and nothing was before, there is no
     * need to ask it */
    if (gpio_get_level(PIN_T_IRQ) && !was) {
        return 0;
    }
    chip_select(1);
    int z1 = xfer(0xB1);
    int z2 = xfer(0xC1);
    int pressed = z1 > 0 && z1 + 4095 - z2 >= Z_MIN;
    if (pressed) {
        int xs[5], ys[5];
        for (int i = 0; i < 5; i++) {
            xs[i] = xfer(0xD1);
        }
        for (int i = 0; i < 5; i++) {
            ys[i] = xfer(0x91);
        }
        *rx = median5(xs);
        *ry = median5(ys);
        pressed = *rx > 50 && *rx < 4050 && *ry > 50 && *ry < 4050;   /* the very edge is junk */
    }
    xfer(0xD0);                       /* power down, the pen interrupt on again */
    chip_select(0);
    const int sure = pressed && was;
    was = pressed;
    return sure;
}
