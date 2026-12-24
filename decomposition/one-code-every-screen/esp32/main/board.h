/* the boards' pins and parts, one block a board. the build picks the block (CMakeLists.txt sets BOARD_<NAME> from
 * the board's line in boards.txt), and with it the screen's size (GFX_W, GFX_H), shape and driver file. pins and
 * screen start-ups are OWLOS Flight Radar's for the same boards (firmware/main/board.h there), where each has run.
 * the touch is left out on purpose: this is about the screens */
#pragma once

#if BOARD_ROUND
/* Elecrow CrowPanel 1.28" round: an ESP32-C3, one RISC-V core and no floating point unit. the GC9A01 240x240 on
 * SPI; its reset and the backlight on a PI4IOE5V6408 I2C expander */
#define LCD_KIND_GC9A01 1
#define PIN_LCD_SCLK   6
#define PIN_LCD_MOSI   7
#define PIN_LCD_MISO   (-1)
#define PIN_LCD_DC     2
#define PIN_LCD_CS     10
#define PIN_LCD_BL     (-1)       /* on the expander */
#define LCD_SPI_HZ     (80 * 1000 * 1000)   /* the C3's IOMUX pins. snow on the screen: try 40 */
#define LCD_MADCTL     0x68       /* MV|MX|BGR */
#define STRIP_ROWS     24
#define PIN_I2C_SDA    4
#define PIN_I2C_SCL    5
#define IOEX_ADDR      0x43
#define IOEX_BIT_BL    (1 << 2)
#define IOEX_BIT_TRST  (1 << 3)   /* the touch's reset, let go with the screen's */
#define IOEX_BIT_RST   (1 << 4)   /* the screen's reset */
#define KEY_PINS       { 9 }      /* BOOT on the C3 */

#elif BOARD_CYD28
/* ESP32-2432S028R, the 2.8" "cheap yellow display". a classic ESP32, no PSRAM. sold in three revisions with three
 * screens behind the same pins: lcd_spi.c has a start-up for each, and BOOT goes from one to the next */
#define LCD_KIND_CYD   1
#define PIN_LCD_SCLK   14
#define PIN_LCD_MOSI   13
#define PIN_LCD_MISO   (-1)       /* write only: leave strapping pin 12 alone */
#define PIN_LCD_DC     2
#define PIN_LCD_CS     15
#define PIN_LCD_BL     21         /* the backlight, PWM */
#define LCD_SPI_HZ     (40 * 1000 * 1000)
#define LCD_MADCTL     0xE8       /* landscape: MY|MX|MV|BGR */
#define STRIP_ROWS     24         /* 240 / 24 = 10 strips a frame */
#define KEY_PINS       { 0 }      /* BOOT */

#elif BOARD_CYD35
/* ESP32-3248S035, the 3.5" CYD: a classic ESP32, no PSRAM, the ST7796 480x320 on SPI */
#define LCD_KIND_ST7796 1
#define PIN_LCD_SCLK   14
#define PIN_LCD_MOSI   13
#define PIN_LCD_MISO   (-1)       /* only its touch would read it */
#define PIN_LCD_DC     2
#define PIN_LCD_CS     15
#define PIN_LCD_BL     27         /* the backlight, PWM */
#define LCD_SPI_HZ     (40 * 1000 * 1000)
#define LCD_MADCTL     0xE8       /* landscape: MY|MX|MV|BGR */
#define STRIP_ROWS     20         /* 480 wide: lower strips than the 2.8"'s */
#define KEY_PINS       { 0 }      /* BOOT */

#elif BOARD_CROWADV5
/* Elecrow CrowPanel Advance 5.0" HMI: an ESP32-S3 N16R8, 800x480 IPS on the S3's 16-bit RGB bus. no commands and no
 * window: the chip reads a whole frame out of the PSRAM all the time. the backlight is behind a chip of the board's
 * own on I2C, each version of the board its own way (lcd_rgb.c) */
#define PIN_LCD_HSYNC  40
#define PIN_LCD_VSYNC  41
#define PIN_LCD_DE     42
#define PIN_LCD_PCLK   39
#define LCD_RGB_DATA   21, 47, 48, 45, 38,  9, 10, 11, 12, 13, 14,  7, 17, 18, 3, 46   /* blue, green, red, lowest bit first */
#define LCD_RGB_HZ     (16 * 1000 * 1000)
#define LCD_RGB_H_PULSE 4
#define LCD_RGB_H_BACK  8
#define LCD_RGB_H_FRONT 8
#define LCD_RGB_V_PULSE 4
#define LCD_RGB_V_BACK  8
#define LCD_RGB_V_FRONT 8
#define STRIP_ROWS     16         /* 800 wide: a 16-row strip is 51 KB of the internal RAM */
#define PIN_I2C_SDA    15
#define PIN_I2C_SCL    16
#define KEY_PINS       { 0 }      /* BOOT */

#elif BOARD_EPAPER42
/* Elecrow CrowPanel e-paper 4.2": an ESP32-S3 N8R8, the SSD1683 400x300 bit-banged, four greys. no touch: a dial
 * (up, down, pressed) and two keys on its side, and BOOT */
#define EPD_PIN_SCK    12
#define EPD_PIN_MOSI   11
#define EPD_PIN_RES    47
#define EPD_PIN_DC     46
#define EPD_PIN_CS     45
#define EPD_PIN_BUSY   48
#define EPD_PIN_PWR    7          /* the panel's power, high */
#define STRIP_ROWS     20
#define KEY_PINS       { 0, 1, 2, 4, 5, 6 }   /* BOOT, EXIT, MENU, the dial down, pressed, up */

#else
#error "no board: the build sets BOARD_<NAME> from boards.txt (CMakeLists.txt)"
#endif
