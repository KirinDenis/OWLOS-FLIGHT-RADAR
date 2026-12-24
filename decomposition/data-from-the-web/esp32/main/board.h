/* the board: ESP32-2432S028R, the 2.8" "cheap yellow display". a classic ESP32 with no PSRAM: about 300 KB of RAM in
 * all, and with the WiFi up and TLS in a handshake the least of it is what this folder is about. sold in three
 * revisions with three screens behind the same pins: lcd_spi.c has a start-up for each, and BOOT goes from one to the
 * next. pins as OWLOS Flight Radar's for this board (firmware/main/board.h there) */
#pragma once

#define BOARD_CYD28    1
#define LCD_KIND_CYD   1
#define PIN_LCD_SCLK   14
#define PIN_LCD_MOSI   13
#define PIN_LCD_MISO   (-1)       /* write only: leave strapping pin 12 alone */
#define PIN_LCD_DC     2
#define PIN_LCD_CS     15
#define PIN_LCD_BL     21         /* the backlight, PWM */
#define LCD_SPI_HZ     (40 * 1000 * 1000)
#define LCD_MADCTL     0xE8       /* landscape: MY|MX|MV|BGR */
#define STRIP_ROWS     24         /* 240 / 24 = 10 strips a frame: 2 x 15 KB of DMA memory, the strip 30 KB */
#define PIN_BOOT       0
