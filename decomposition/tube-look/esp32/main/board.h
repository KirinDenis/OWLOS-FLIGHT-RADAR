/* the 2.8" CYD, ESP32-2432S028R, the "cheap yellow display": its pins and parts. a classic ESP32, two cores with a
 * floating point unit, 4 MB of flash and no PSRAM. the screen on SPI, the resistive touch on pins of its own.
 * pins and screen start-ups are OWLOS Flight Radar's for the same board (firmware/main/board.h there), where it runs */
#pragma once

#define BOARD_NAME     "2.8in CYD"
#define PIN_LCD_SCLK   14
#define PIN_LCD_MOSI   13
#define PIN_LCD_MISO   (-1)       /* write only: leave strapping pin 12 alone */
#define PIN_LCD_DC     2
#define PIN_LCD_CS     15
#define PIN_LCD_BL     21         /* the backlight, PWM */
#define LCD_SPI_HZ     (40 * 1000 * 1000)
#define LCD_MADCTL     0xE8       /* landscape: MY|MX|MV|BGR */
#define STRIP_ROWS     24         /* a part goes out in strips this high: the demo's window in 10 */
/* the XPT2046 bit-banged on its own pins: cheap, and the screen's bus stays the screen's. 36 and 39 are input only */
#define PIN_T_CLK      25
#define PIN_T_MOSI     32
#define PIN_T_MISO     39
#define PIN_T_CS       33
#define PIN_T_IRQ      36
#define PIN_BUTTON     0          /* BOOT */
