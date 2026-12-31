/*
 * pins and parts of every board, picked by RADAR_DISPLAY (core/config.h).
 * wiring is the same as in ViewOwl's firmware for that display, change pins only here.
 * what is checked on hardware and what is not, is written next to each board.
 */
#pragma once
#include "config.h"

/* how the picture gets out:
 *   DISP_LCD_SPI   esp_lcd SPI panel IO, 8 bit commands (ILI9341, ST7796, GC9A01)
 *   DISP_LCD_RGB   a frame in the PSRAM on the S3's 16-bit RGB bus (the 5" boards, lcd_rgb.c)
 *   DISP_ILI9486   raw SPI, every byte padded to 16 bits (RPi LCD with shift registers)
 *   DISP_ST77922   QSPI, the glass standing and the picture turned in software (Freenove FNK0104N, lcd_st77922.c)
 *   DISP_NV3041A   QSPI, the glass lying as the picture does (Guition JC4827W543, lcd_nv3041a.c)
 *   DISP_EPD       SSD1683 e-paper, bit-banged, 1 bit a pixel (core/paper.c)
 *   DISP_LCD_DSI   a frame in the PSRAM on the P4's MIPI-DSI, the panel standing (the Tab5, lcd_dsi.c)
 *   DISP_WAVE7     the Waveshare 7/7B through chipguyhere's library, the moving layer over it (lcd_wave7.c)
 *   DISP_RGB_LAYER another maker's S3 RGB board through the same library, with its pins and clocks from
 *                  here (the 5" CrowPanels, since the 0.17 beta: firmware/CMakeLists.txt RADAR_RGB_LAYER)
 *   DISP_S3_LAYER  either of the two
 *   DISP_JC8012    the Guition JC8012P4A1C through chipguyhere's library, the panel standing, the moving
 *                  layer over it by columns (lcd_jc8012.c)
 * touch: TOUCH_XPT_BITBANG, TOUCH_XPT_SPI (on the LCD bus), TOUCH_CST816, TOUCH_FT6336, TOUCH_GT911,
 * TOUCH_BSP (the board package's, the Tab5), TOUCH_JC8012 (the GSL3680 through chipguyhere's library),
 * or none */

#if RADAR_DISPLAY == DISPLAY_ILI9341_320x240
/* ESP32-2432S028R "cheap yellow display". the one this was written on, all of it works */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ILI9341 1
#define PIN_LCD_SCLK  14
#define PIN_LCD_MOSI  13
#define PIN_LCD_MISO  (-1)      // write only, leave strapping pin 12 alone
#define PIN_LCD_DC     2
#define PIN_LCD_CS    15
#define PIN_LCD_RST   (-1)      // tied high, so software reset only
#define PIN_LCD_BL    21        // backlight, PWM
#define LCD_SPI_HZ    (40 * 1000 * 1000)   // 80 MHz APB / 2. ViewOwl asks for 50, the divider ends up here anyway
#define LCD_MADCTL    0xE8      // landscape for this panel: MY|MX|MV|BGR, same as ViewOwl
#define DISP_STRIP    24        // rows a strip: 240 / 24 = 10 strips
/* the second core draws the lower half of every strip while this one draws the upper (main.c). a
 * strip of its own and twice the DMA buffers, as the 3.5" has them, would take ~60 KB this board
 * does not have to spare: this way it costs its stack */
#define DISP_HELPER   1
#define DISP_HELPER_HALF 1
/* XPT2046 has its own pins here, we bit-bang it, cheap and the LCD bus stays free.
 * 36 and 39 are input only pins */
#define TOUCH_XPT_BITBANG 1
#define PIN_T_CLK     25
#define PIN_T_MOSI    32
#define PIN_T_MISO    39
#define PIN_T_CS      33
#define PIN_T_IRQ     36
#define PIN_BUTTON     0        // BOOT
// TODO: board speaker for geiger like clicks while hunting
/* the same name is sold in three revisions with the same pins and three different screens
 * (rzeldent/platformio-espressif32-sunton, esp32-2432S028R / Rv2 / Rv3):
 *   v1  micro USB      ILI9341, BGR, our MADCTL 0xE8, no inversion. the one this was written on
 *   v2  USB-C          ILI9341 with its own power and gamma values, colour inversion on
 *   v3  "7789"         ST7789, RGB, mirrored on one axis against v1, inversion on
 * nobody knows which one he has, so all three are in this build (lcd_spi.c, LCD_PROFILES; the
 * list keeps v1 first, boards save its index). a board that never picked one starts as v2: most
 * of them sold are v2. BOOT goes v2 -> v1 -> v3 and round again, see main.c */
#define LCD_PROFILES   3
#define LCD_ORDER      { 1, 0, 2 }

#elif RADAR_DISPLAY == DISPLAY_ST7796_480x320
/* ESP32-3248S035 (3.5" ST7796), ViewOwl's 480x320 build. runs (2026-10-13): ~8 fps, 24 KB
 * heap left. the touch is the R version, XPT2046 on the LCD bus (CS 33), works */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ST7796 1
#define PIN_LCD_SCLK  14
#define PIN_LCD_MOSI  13
#define PIN_LCD_MISO  12        // only the touch reads it
#define PIN_LCD_DC     2
#define PIN_LCD_CS    15
#define PIN_LCD_RST   (-1)
#define PIN_LCD_BL    27
#define LCD_SPI_HZ    (40 * 1000 * 1000)
#define LCD_MADCTL    0xE8      // MY|MX|MV|BGR, ViewOwl lcd_init.c
/* 480 wide and no PSRAM: low strips, the map's picture needs the heap. 6, not 8, since the weather
 * came (2026-11-18): 8 left the tile reader too little room on the square map after a while, and
 * each row less is 3.8 KB less for the strip and its DMA buffers, and as much less for the second core */
#define DISP_STRIP    6
/* twice the 2.8"'s pixels on the same chip: in the radar and the weather looks, and on their pages,
 * the second core draws every other strip (main.c). the square maps leave it be: their picture wants
 * the memory, and there the SPI is what a frame waits for */
#define DISP_HELPER   1
#define TOUCH_XPT_SPI 1
#define PIN_T_CS      33
#define PIN_T_IRQ     36
#define PIN_BUTTON     0
/* the C version (ESP32-3248S035C) has the same screen and a capacitive GT911 on I2C instead,
 * SDA 33 SCL 32 (rzeldent/platformio-espressif32-sunton). touch.c asks for it first and gives
 * the pins back when nobody answers: on the R version 33 is the XPT2046's chip select.
 * NOT run on a C version here */
#define TOUCH_GT911_TOO 1
#define PIN_I2C_SDA   33
#define PIN_I2C_SCL   32

#elif RADAR_DISPLAY == DISPLAY_2432S032_320x240
/* ESP32-2432S032, the 3.2" CYD: classic ESP32, no PSRAM, ST7789 240x320 IPS. every pin is the 3.5"'s
 * above, only the screen differs (rzeldent/platformio-espressif32-sunton, esp32-2432S032C/R/N.json,
 * read 2026-11-25 beside esp32-3248S035R.json; checked 2026-11-26 against the maker's own schematics,
 * ESP32-2432S032-MCU and -LCM V1.0, and demos: every pin the same). the 3.5" build on it: garbled and
 * flickering, its owner says. NOT run on one here: a viewer asked for it and has one. sold as R
 * (XPT2046 on the screen's bus), C (GT911) and N (no touch): touch.c asks for the GT911 first, as on
 * the 3.5". the screen's reset is the ESP32's EN, the backlight a MOSFET: 27 high is on */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ST7789 1
#define PIN_LCD_SCLK  14
#define PIN_LCD_MOSI  13
#define PIN_LCD_MISO  12        // only the touch reads it
#define PIN_LCD_DC     2
#define PIN_LCD_CS    15
#define PIN_LCD_RST   (-1)
#define PIN_LCD_BL    27
/* SPI mode 3, as the maker's demos (Arduino_GFX's ST7789 on an ESP32) and rzeldent drive it; the
 * radar's other ST7789s run 0. 40 MHz: the maker's demos ask 80, rzeldent 24 */
#define LCD_SPI_MODE   3
#define LCD_SPI_HZ    (40 * 1000 * 1000)
#define LCD_MADCTL    0xA0      // MY|MV, RGB: the maker's demos' landscape (rotation 3). FLIP turns it over
/* the 2.8" CYD's size on the same chip: its strips and the second core on half of each (see there) */
#define DISP_STRIP    24
#define DISP_HELPER   1
#define DISP_HELPER_HALF 1
/* an IPS panel, inverted (rzeldent: DISPLAY_IPS, the maker's Arduino_GFX demos: IPS). RGB in the JSONs
 * and the maker's Arduino_GFX demos, BGR in its one TFT_eSPI file: RGB first, BGR behind BOOT */
#define LCD_INVERT     1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_XPT_SPI 1
#define PIN_T_CS      33
#define PIN_T_IRQ     36
#define PIN_BUTTON     0
/* the C: GT911 at 0x5D on SDA 33 SCL 32 (its reset 25 and interrupt 21 left alone, as on the 3.5") */
#define TOUCH_GT911_TOO 1
#define PIN_I2C_SDA   33
#define PIN_I2C_SCL   32

#elif RADAR_DISPLAY == DISPLAY_ILI9486_480x320
/* Waveshare RPi LCD (A) 3.5" on the OWLOSAirQuality board, ViewOwl's ILI9486 build.
 * NOT run on hardware yet. no touch wired that ViewOwl knows of, BOOT button only */
#define DISP_ILI9486   1
#define PIN_LCD_SCLK  18
#define PIN_LCD_MOSI  23
#define PIN_LCD_MISO  19
#define PIN_LCD_DC     2
#define PIN_LCD_CS    15        // driven by hand, CS has to go up after every padded byte
#define PIN_LCD_RST    4
#define LCD_SPI_HZ    (20 * 1000 * 1000)   // the 74HC shift registers on the board top out here
#define LCD_MADCTL    0x28      // MV|BGR, ViewOwl's sweep found this one
#define DISP_STRIP    8         // low, the map's picture needs the heap. the 3.5" went to 6 with the weather: not run here with it yet
#define PIN_BUTTON     0

#elif RADAR_DISPLAY == DISPLAY_GC9A01_240x240
/* Elecrow CrowPanel 1.28" round, ESP32-C3 (4 MB on the one here). ViewOwl's C3 build.
 * runs (2026-10-13): ~8 fps, 31 KB heap left. reset and backlight are on a PI4IOE5V6408
 * I2C expander, not on GPIOs. the touch chip is not named anywhere in ViewOwl, CST816 at
 * 0x15 was a guess and it answered; touch.c still goes on without touch if nothing does */
#define DISP_LCD_SPI   1
#define LCD_CHIP_GC9A01 1
#define PIN_LCD_SCLK   6
#define PIN_LCD_MOSI   7
#define PIN_LCD_MISO  (-1)
#define PIN_LCD_DC     2
#define PIN_LCD_CS    10
#define PIN_LCD_RST   (-1)      // on the expander
#define LCD_SPI_HZ    (80 * 1000 * 1000)   // C3 IOMUX pins, ViewOwl runs 80. snow on screen = go to 40
#define LCD_MADCTL    0x68      // MV|MX|BGR, ViewOwl's lcd_gc9a01.c (0x28 came out mirrored)
#define DISP_STRIP    16        // 15 strips: the C3's heap is small, room for the map and TLS
#define PIN_I2C_SDA    4
#define PIN_I2C_SCL    5
#define IOEX_ADDR      0x43
#define IOEX_BIT_BL    (1 << 2)
#define IOEX_BIT_TRST  (1 << 3)  // touch reset
#define IOEX_BIT_RST   (1 << 4)  // LCD reset
#define TOUCH_CST816   1
#define CST816_ADDR    0x15
#define PIN_BUTTON     9        // BOOT on the C3

#elif RADAR_DISPLAY == DISPLAY_2424S012C_240x240
/* ESP32-2424S012C: ESP32-C3, direct GPIO backlight, GC9A01, CST816 */
#define DISP_LCD_SPI   1
#define LCD_CHIP_GC9A01 1
#define PIN_LCD_SCLK   6
#define PIN_LCD_MOSI   7
#define PIN_LCD_MISO  (-1)
#define PIN_LCD_DC     2
#define PIN_LCD_CS    10
#define PIN_LCD_RST   (-1)      // LCD reset connected to ESP32 EN
#define PIN_LCD_BL     3        // direct active-high backlight
#define LCD_SPI_HZ    (40 * 1000 * 1000)
#define LCD_MADCTL    0x68
#define DISP_STRIP    16
#define PIN_I2C_SDA    4
#define PIN_I2C_SCL    5
#define PIN_T_RST      1
#define PIN_T_IRQ      0
#define TOUCH_CST816   1
#define CST816_ADDR    0x15
#define PIN_BUTTON     9        // BOOT on the C3

#elif RADAR_DISPLAY == DISPLAY_WAVE128_240x240
/* Waveshare ESP32-S3-Touch-LCD-1.28, and its -B, the same in a metal case: ESP32-S3R2 (2 MB of PSRAM on four
 * lines), 16 MB flash, GC9A01A 240x240 round IPS, CST816S touch, USB-C through a CH343P to UART0. pins from
 * Waveshare's pages; NuttX's esp32s3-ws-lcd128 (read from the schematics) and Zephyr's esp32s3_touch_lcd_1_28
 * say the same. NOT run on one here. the 2424S012C's chips on other pins. its QMI8658, its battery on GPIO 1 and
 * the two MOSFET lines on 4 and 5 are left alone. the one without touch, ESP32-S3-LCD-1.28, has the screen's
 * reset on 12 and its light on 40: not this build */
#define DISP_LCD_SPI   1
#define LCD_CHIP_GC9A01 1
#define PIN_LCD_SCLK  10
#define PIN_LCD_MOSI  11
#define PIN_LCD_MISO  (-1)      // its SDO is on 12: written only
#define PIN_LCD_DC     8
#define PIN_LCD_CS     9
#define PIN_LCD_RST   14
#define LCD_HW_RESET   1        // lcd_spi.c pulls it low a moment at the start
#define PIN_LCD_BL     2        // high = lit, PWM (Zephyr drives it so)
#define LCD_SPI_HZ    (40 * 1000 * 1000)   // SCLK 10 is not the S3's own SPI pin: through the GPIO matrix
#define LCD_MADCTL    0x68      // MV|MX|BGR, the other two round boards'. which way is up against its USB: not known yet
#define DISP_STRIP    16        // as on the other two round boards
#define PIN_I2C_SDA    6        // its QMI8658 is on this bus too, left alone
#define PIN_I2C_SCL    7
#define TOUCH_CST816   1
#define CST816_ADDR    0x15     // its INT is 5: touch.c asks the chip instead
#define PIN_T_RST     13
#define CST816_RESET   1        // touch.c pulls it, as Waveshare's and Zephyr's drivers do
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_ES3C28P_320x240
/* LCDWIKI ES3C28P, 2.8": ESP32-S3 N16R8, ILI9341V 240x320 IPS, FT6336G capacitive touch. pins
 * from LCDWIKI's pin table and schematic (lcdwiki.com/2.8inch_ESP32-S3_Display), the same in
 * Bruce's port (BruceDevices/firmware, boards/ES3C28P, said to be run on one). NOT run on one
 * here: a viewer asked for it and has one. its USB-C is the S3's own USB, no bridge chip: the
 * site talks to it there (console.c) */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ILI9341 1
#define PIN_LCD_SCLK  12
#define PIN_LCD_MOSI  11
#define PIN_LCD_MISO  13
#define PIN_LCD_DC    46
#define PIN_LCD_CS    10
#define PIN_LCD_RST   (-1)      // on the chip's own reset
#define PIN_LCD_BL    45        // high = lit
#define LCD_SPI_HZ    (40 * 1000 * 1000)   // what LCDWIKI's and Bruce's setups use
#define LCD_MADCTL    0x28      // MV|BGR: Bruce's landscape. the other one is the screen turned over
#define DISP_STRIP    24
/* BGR with the colours inverted, in LCDWIKI's own start-up and in both ports: the CYD's v2 is
 * that. the CYD's three start-ups stay in the build all the same, BOOT in the first seconds goes
 * through them as on the CYD, in case this panel is another */
#define LCD_PROFILES   3
#define LCD_ORDER      { 1, 0, 2 }
#define TOUCH_FT6336   1
#define FT6336_ADDR    0x38
#define PIN_I2C_SDA   16
#define PIN_I2C_SCL   15
#define PIN_T_RST     18
#define PIN_BUTTON     0        // BOOT
#define PIN_LED_WS2812 42       // one WS2812B, green red blue (Bruce's order)

#elif RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240
/* NM-CYD-C5, 2.8" in the CYD's form: ESP32-C5-WROOM-1 N16R8, ST7789 320x240, XPT2046 resistive.
 * pins from its maker's schematic SCH_NM-CYD-C5-v1.0 (RockBase-iot/NM-CYD-C5, gone from GitHub,
 * kept in its forks), the same in Bruce's port (boards/nm-cyd-c5) and in other projects on it.
 * NOT run on one here: a viewer asked for it and has one. two USB-C: one through a CH340 to
 * UART0, one the C5's own USB, the site talks to it on either (console.c). the screen, the touch
 * and the SD card share one SPI bus */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ST7789 1
#define PIN_LCD_SCLK   6
#define PIN_LCD_MOSI   7
#define PIN_LCD_MISO   2        // the touch reads it
#define PIN_LCD_DC    24
#define PIN_LCD_CS    23
#define PIN_LCD_RST   (-1)      // on the chip's own reset
#define PIN_LCD_BL    25        // high = lit
#define PIN_SD_CS     10        // the SD slot on the same bus: held up, so a card in it keeps quiet
/* the maker's demos run 20 MHz, one project saw stripes at 40 on this shared bus and runs 30,
 * another runs 40. 30 asked, the SPI driver takes the nearest it can make below */
#define LCD_SPI_HZ    (30 * 1000 * 1000)
#define LCD_MADCTL    0xA0      // MY|MV, RGB: the landscape most of them use, the other is the screen turned over
/* 20 strips. at 24 rows they took 60 KB of the chip's own RAM and left none for the AES: with TLS
 * in the PSRAM it decrypts through a buffer of up to 1.6 KB in that RAM, and every answer failed
 * ("esp-aes: Failed to allocate memory", a tester's log). 12 gives back 30 KB */
#define DISP_STRIP    12
/* no inversion, every source agrees. RGB or BGR they do not: RGB in the maker's Arduino setup and
 * in most ports, BGR in its MicroPython demo. both are in the build, RGB first, BOOT in the first
 * seconds switches (lcd_spi.c) */
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_XPT_SPI  1
#define PIN_T_CS       1
#define PIN_T_IRQ      3        // on the schematic; most ports ask the chip instead, touch.c finds out
#define PIN_BUTTON    28        // BOOT
#define PIN_LED_WS2812 27       // one WS2812C behind a level shifter, green red blue (Bruce's order)

#elif RADAR_DISPLAY == DISPLAY_ZLX2_320x240
/* ZLX-ESP32-2, 2.8": ESP32-C5-WROOM-1U N8R8 (a socket for an outside antenna), ST7789 240x320,
 * XPT2046 resistive. pins from its maker's pin list and factory test (qmaakdfq/ESP32-C5-Series-
 * Development-Board: GPIO_Pinout_CN_EN.md, pins.h, config.h), the same in GitHub issue #13. NOT run
 * on one here: a viewer asked for it and has one. not the NM-CYD-C5: the same chips on other pins.
 * one USB-C, through a USB to serial chip on UART0: the C5's own USB pins are the backlight and the
 * screen's DC here. the screen and the SD card share one SPI bus, the touch has pins of its own */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ST7789 1
#define PIN_LCD_SCLK   6
#define PIN_LCD_MOSI   7
#define PIN_LCD_MISO  (-1)      // its 2 is wired, but only the SD card answers there
#define PIN_LCD_DC    14
#define PIN_LCD_CS    10
#define PIN_LCD_RST   (-1)      // on the chip's own reset
#define PIN_LCD_BL    13        // high = lit
#define PIN_SD_CS     27        // the SD slot on the same bus: held up, so a card in it keeps quiet
#define NO_CHIP_USB    1        // its pins, 13 and 14, are the backlight and the DC
#define LCD_SPI_HZ    (40 * 1000 * 1000)   // what the maker's factory test runs
/* the maker's landscape: TFT_eSPI's rotation 1, MX|MV. the other one is the screen turned over */
#define LCD_MADCTL    0x60
#define DISP_STRIP    12        // as the NM-CYD-C5, the same chip: 24 left no RAM for the AES
/* no inversion; BGR in the maker's setup, so BGR first, RGB behind BOOT in case */
#define LCD_PROFILES   2
#define LCD_ORDER      { 1, 0 }
#define TOUCH_XPT_BITBANG 1
#define PIN_T_CLK      4
#define PIN_T_MOSI     5
#define PIN_T_MISO     3
#define PIN_T_CS      23
#define PIN_T_IRQ     25
#define PIN_T_IRQ_PULLUP 1      // the maker's test turns the chip's pull-up on: none on the board
#define PIN_BUTTON    28        // BOOT
#define PIN_AMP_EN    24        // the speaker's amplifier (SC8002B), high = on: held off, the radar is silent

#elif RADAR_DISPLAY == DISPLAY_CROWADV28_320x240
/* Elecrow CrowPanel Advance 2.8" HMI, ESP32-S3-WROOM-1 N16R8, ST7789 240x320 IPS, FT6336U
 * capacitive touch. pins from Elecrow's repository (Elecrow-RD/CrowPanel-Advance-2.8-HMI-ESP32-AI-
 * Display-320x240): its LovyanGFX setup in example/V1.0/Arduino_Code/lesson-03, checked against
 * the nets of its V1.2 schematic, the same from V1.0 to V1.2. NOT run on one here: two viewers
 * asked for it. two USB-C: one through a CH340K to UART0, one the S3's own USB, the site talks
 * to it on either (console.c). the screen has its bus to itself, the SD card is on other pins */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ST7789 1
#define PIN_LCD_SCLK  42
#define PIN_LCD_MOSI  39
#define PIN_LCD_MISO  (-1)      // not wired, the screen is only written
#define PIN_LCD_DC    41
#define PIN_LCD_CS    40
#define PIN_LCD_RST   (-1)      // a reset circuit of its own on the board
#define PIN_LCD_BL    38        // high = lit, through a transistor
/* Elecrow runs 80 MHz; these pins go through the GPIO matrix, 40 is what the other S3 runs */
#define LCD_SPI_HZ    (40 * 1000 * 1000)
#define LCD_MADCTL    0xA0      // MY|MV: Elecrow's landscape (LovyanGFX rotation 3), the other is the screen turned over
#define DISP_STRIP    24
/* an IPS panel: colours inverted, as Elecrow's setup has it (invert = true). BGR there too
 * (rgb_order = false is LovyanGFX's BGR bit), so BGR first, RGB behind BOOT in case */
#define LCD_INVERT     1
#define LCD_PROFILES   2
#define LCD_ORDER      { 1, 0 }
#define TOUCH_FT6336   1
#define FT6336_ADDR    0x38
#define PIN_I2C_SDA   15        // the touch and the I2C socket on the side
#define PIN_I2C_SCL   16
#define PIN_T_RST     48        // TP_RST on the schematic; its TP_INT is 47, touch.c asks the chip instead
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_CORES3_320x240
/* M5Stack CoreS3 and CoreS3 SE, 2": ESP32-S3 with 16 MB of flash and 8 MB of PSRAM on four lines, ILI9342 320x240
 * IPS lying as the picture does, FT6336U capacitive touch. pins and start-up from M5Stack's own library (M5GFX,
 * board_detect/m5). the screen's light is an output of the power chip and the resets are on an IO expander:
 * cores3.c. its USB-C is the S3's own USB. no button reaches the chip. left alone: the microphones, the speaker
 * (its amplifier held in reset), the camera and the sensors of the CoreS3, the clock chip */
#define BOARD_CORES3   1        // cores3.c
#define DISP_LCD_SPI   1
#define LCD_CHIP_ILI9342 1      // the C or the E: asked at the start
#define PIN_LCD_SCLK  36
#define PIN_LCD_MOSI  37
#define PIN_LCD_MISO  (-1)      // the SD slot's is 35, the screen's DC: written only
#define PIN_LCD_DC    35
#define PIN_LCD_CS     3
#define PIN_LCD_RST   (-1)      // on the expander
#define PIN_LCD_BL    (-1)      // the power chip's
#define LCD_SPI_HZ    (40 * 1000 * 1000)   // M5Stack's
#define LCD_MADCTL    0x08      // BGR, the glass's own way: the USB socket to the left
#define DISP_STRIP    24
#define PIN_SD_CS      4        // the SD slot is on the screen's bus: held off it
#define TOUCH_FT6336   1        // its reset is on the expander too: let out with the screen's
#define FT6336_ADDR    0x38
#define PIN_I2C_SDA   12        // the power chip, the expander and the touch
#define PIN_I2C_SCL   11
#define PIN_BUTTON    (-1)

#elif RADAR_DISPLAY == DISPLAY_ILI9488S3_480x320
/* an ILI9488 3.5" module (480x320, XPT2046 resistive touch) wired by hand to an ESP32-S3, as a group member
 * has one. the pins read from their drawing, a small picture (BOARDS-WANTED.md). NOT run on one here. the
 * ILI9488 takes no 16-bit pixels over SPI: 18 bits in 3 bytes (lcd_spi.c), 1.5 times the bytes of a 16-bit
 * screen. the screen and the S3's SPI2 on its own pins, 10 to 12 */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ILI9488 1
#define PIN_LCD_SCLK  12
#define PIN_LCD_MOSI  11
#define PIN_LCD_MISO  (-1)      // its SDO is not wired
#define PIN_LCD_DC     9
#define PIN_LCD_CS    10
#define PIN_LCD_RST   15
#define LCD_HW_RESET   1        // lcd_spi.c pulls it low a moment at the start
#define PIN_LCD_BL     8        // the module's LED pin, high = lit
/* 27 MHz: what TFT_eSPI's ILI9488 setups run, and wires by hand. the S3 divides 80 MHz to 26.7. a frame is
 * 460 KB here, about 7 a second at most */
#define LCD_SPI_HZ    (27 * 1000 * 1000)
#define LCD_MADCTL    0x28      // MV|BGR: TFT_eSPI's landscape (rotation 1). FLIP turns it over
#define DISP_STRIP    16        // 320 / 16 = 20 strips, as the Freenove 3.5" on its S3
#define LCD_PROFILES   2        // BGR first, RGB behind BOOT
#define LCD_ORDER      { 0, 1 }
/* the XPT2046 on four pins of its own, bit-banged; its PEN is not wired, so every sample asks it (touch.c) */
#define TOUCH_XPT_BITBANG 1
#define PIN_T_CLK     14
#define PIN_T_MOSI    17        // TDI on the drawing
#define PIN_T_MISO    47        // TDO
#define PIN_T_CS      18
#define PIN_BUTTON     0        // the S3 board's BOOT

#elif RADAR_DISPLAY == DISPLAY_WT32S3_320x240
/* Wireless-Tag WT32S3-28S PRO (ZX2D80CE02S-V10, also sold as AITRIP 2.8"): ESP32-S3-WROOM-1-N8R2, ST7789
 * 240x320 IPS on an 8-bit 8080 parallel bus, FT6336U capacitive touch. pins from the maker's datasheet as
 * issue #26 gives them. NOT run on one here. lcd_spi.c drives it: the same commands and strips as on SPI, on
 * esp_lcd's i80 bus */
#define DISP_LCD_SPI   1
#define LCD_BUS_I80    1
#define LCD_CHIP_ST7789 1
#define LCD_DATA_PINS { 16, 40, 15, 7, 41, 42, 2, 1 }   // D0 to D7
#define PIN_LCD_WR    17
#define PIN_LCD_DC    18
#define PIN_LCD_CS    (-1)      // tied low on the board; no RD wired either
#define PIN_LCD_RST    3        // the touch's reset too: lcd_spi.c lets both out, touch.c waits for the touch
#define LCD_HW_RESET   1
#define PIN_LCD_BL    47        // high = lit
#define LCD_I80_HZ    (20 * 1000 * 1000)   // 2 bytes a pixel on 8 lines: a 320x240 frame in about 8 ms
#define LCD_MADCTL    0xA0      // MY|MV, the other ST7789 boards' landscape; FLIP turns it over
#define DISP_STRIP    24
/* an IPS panel: inverted. RGB first, BGR behind BOOT */
#define LCD_INVERT     1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_FT6336   1
#define FT6336_ADDR    0x38
#define PIN_I2C_SDA    8
#define PIN_I2C_SCL    9        // its INT is 48, touch.c asks the chip instead
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_HW656_320x170
/* an ESP32 board with a 1.9" 170x320 IPS screen and no touch, "HW-656 V0.0.1" on its back, as a viewer has
 * one: an ESP32 module (no PSRAM seen), a USB serial chip, a battery charger. the screen's pins are printed
 * by its connector on the board; the backlight is behind a transistor, on 32 by a forum sketch for a board
 * with the same screen pins (BOARDS-WANTED.md), not seen on this one. NOT run on one here. an ST7789 by its
 * size: the 170 rows sit 35 in, in its 240 (TFT_eSPI's and Adafruit's offsets). BOOT alone, as on the RPi LCD */
#define DISP_LCD_SPI   1
#define LCD_CHIP_ST7789 1
#define PIN_LCD_SCLK  18
#define PIN_LCD_MOSI  23
#define PIN_LCD_MISO  (-1)      // write only
#define PIN_LCD_DC     2
#define PIN_LCD_CS    15
#define PIN_LCD_RST    4
#define LCD_HW_RESET   1
#define PIN_LCD_BL    32        // through a transistor, high = lit, PWM
#define LCD_SPI_HZ    (40 * 1000 * 1000)   // through the GPIO matrix, written only: 40 is fine there
#define LCD_MADCTL    0x60      // MX|MV: TFT_eSPI's and Adafruit's landscape (rotation 1). FLIP turns it over
#define LCD_Y_OFF     35        // (240 - 170) / 2, the same either way up
#define DISP_STRIP    17        // 170 / 17 = 10 strips
/* the 2.8" CYD's chip: the second core on the lower half of each strip */
#define DISP_HELPER   1
#define DISP_HELPER_HALF 1
/* the 1.9" IPS panels ask for inversion (Adafruit's and TFT_eSPI's ST7789 start-ups). RGB first, BGR behind BOOT */
#define LCD_INVERT     1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_CROWADV50_800x480
/* Elecrow CrowPanel Advance 5.0" HMI (DIS02050A), ESP32-S3-WROOM-1 N16R8, 800x480 IPS on the RGB bus
 * (ST7262), GT911 capacitive touch. pins from Elecrow's repository (Elecrow-RD/CrowPanel-Advance-5-
 * HMI-ESP32-S3-AI-Powered-IPS-Touch-Screen-800x480): its LovyanGFX setups for V1.0 and V1.2, the
 * same but for the clock, 21 MHz and 16; 16 in the V1.2 and V1.3 examples, Arduino and IDF. a
 * viewer's V1.3 runs it (2026-11-05): picture, touch, 3 fps on the radar with one core. V1.0 to
 * V1.2 not seen yet. the backlight and the touch's reset are behind a chip of the board's own,
 * lcd_rgb.c. its speaker, microphone and SD card are on pins shared through a switch on the board,
 * none of them is driven here. since the 0.17 beta the moving layer, experimental: not run on one yet */
#if RADAR_RGB_LAYER
#define DISP_RGB_LAYER 1        // chipguyhere's 7/7B library feeds the panel with the pins below, the moving layer over it
#define DISP_STRIP     4        // rows a strip of the background, drawn on the second core (main.c bg_task), as on the Waveshare 7
#else
#define DISP_LCD_RGB   1        // up to 0.16, and when firmware/CMakeLists.txt takes the layer away
#define DISP_STRIP    12        // 16 left no room in the RAM for the second core's strip, on a V1.3
#define DISP_HELPER   1
#endif
#define LCD_RGB_DATA   21, 47, 48, 45, 38,  9, 10, 11, 12, 13, 14,  7, 17, 18, 3, 46   // blue, green, red, lowest bit first
#define PIN_LCD_HSYNC 40
#define PIN_LCD_VSYNC 41
#define PIN_LCD_DE    42
#define PIN_LCD_PCLK  39
#define LCD_RGB_HZ    (16 * 1000 * 1000)
#define LCD_BOARD_CHIP 1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_GT911    1
#define PIN_I2C_SDA   15        // the touch, the board's own chip, a clock, the I2C socket
#define PIN_I2C_SCL   16
#define PIN_T_INT      1        // the touch's reset is on the board's own chip, this line only helps it wake
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_CROW50_800x480
/* Elecrow CrowPanel 5.0" plain (DIS07050H), not the Advance. pins from the P2000 firmware that
 * already runs on this board: backlight is GPIO 2, high, and the touch is I2C on 19 and 20 with a
 * PCA9557 at 0x18. the Advance's 15 and 16 are green bits of the picture here. since the 0.17 beta
 * the moving layer, experimental: not run on one yet */
#if RADAR_RGB_LAYER
#define DISP_RGB_LAYER 1        // chipguyhere's 7/7B library feeds the panel with the pins below, the moving layer over it
#define DISP_STRIP     4        // rows a strip of the background, drawn on the second core (main.c bg_task), as on the Waveshare 7
#else
#define DISP_LCD_RGB   1        // up to 0.16, and when firmware/CMakeLists.txt takes the layer away
#define DISP_STRIP    12
#define DISP_HELPER   1
#endif
#define LCD_RGB_DATA   8, 3, 46, 9, 1,  5, 6, 7, 15, 16, 4,  45, 48, 47, 21, 14   // blue, green, red, lowest bit first
#define PIN_LCD_HSYNC 39
#define PIN_LCD_VSYNC 41
#define PIN_LCD_DE    40
#define PIN_LCD_PCLK   0        // BOOT is the panel's clock: no button the firmware can read
#define LCD_RGB_HZ    (10 * 1000 * 1000)
#define LCD_RGB_H_PULSE 1
#define LCD_RGB_H_FRONT 8
#define LCD_RGB_H_BACK  32
#define LCD_RGB_V_PULSE 1
#define LCD_RGB_V_FRONT 8
#define LCD_RGB_V_BACK  8
#define LCD_RGB_SYNC_IDLE_LOW 1
#define PIN_LCD_BL     2        // high = lit
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_GT911    1
#define GT911_STOP     1        // this panel wants a stop between the register and the read
#define I2C_BUS_HZ     100000
#define TOUCH_PCA9557_BOOT 0x18 // the reset sequence the P2000 firmware runs before it asks the touch
#define PIN_I2C_SDA   19        // the S3's own USB pins: this board has a CH340, they are free
#define PIN_I2C_SCL   20
#define NO_CHIP_USB    1
#define PIN_BUTTON    (-1)

#elif RADAR_DISPLAY == DISPLAY_JC8048W550_800x480
/* Guition JC8048W550C, 5": ESP32-S3 N16R8, 800x480 on the RGB bus (ST7262), GT911, a CH340. pins from
 * one source so far, rzeldent/platformio-espressif32-sunton, JC8048W550C.json: the same as its
 * ESP32-8048S050C. that file calls the low five data lines red, and every other setup for those
 * pins has them blue: the bus's low five are blue, so these go in as listed. NOT run on one:
 * experimental, a viewer asked for it. a version without touch is sold too */
#define DISP_LCD_RGB   1
#define LCD_RGB_DATA   8, 3, 46, 9, 1,  5, 6, 7, 15, 16, 4,  45, 48, 47, 21, 14   // blue, green, red, lowest bit first
#define PIN_LCD_HSYNC 39
#define PIN_LCD_VSYNC 41
#define PIN_LCD_DE    40
#define PIN_LCD_PCLK  42
#define LCD_RGB_HZ    (16 * 1000 * 1000)
#define PIN_LCD_BL     2        // high = lit
#define DISP_STRIP    12        // as the CrowPanel's
#define DISP_HELPER   1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_GT911    1
#define PIN_I2C_SDA   19        // the S3's own USB pins: this board has a CH340, they are free
#define PIN_I2C_SCL   20
#define PIN_T_RST     38
#define PIN_T_INT     18
#define NO_CHIP_USB    1
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_CROW70_800x480
/* Elecrow CrowPanel 7.0" HMI (DIS08070H), the plain one: ESP32-S3-WROOM-1 N4R8, 800x480 TN on the RGB
 * bus, GT911, a CH340C. pins and timing from Elecrow's repository (Elecrow-RD/CrowPanel-7.0-HMI-ESP32-
 * Display-800x480): its V3.0 examples, Arduino with LovyanGFX, and its hardware guide from the V3.0
 * schematic. a second source, an ESPHome setup said to work well (Home Assistant's forum, "Elecrow
 * CrowPanel 7" with ESPHome"): the same pins, 15 MHz, the sync polarity esp_lcd's own. the clock is
 * 15 MHz in one of Elecrow's examples and 24 in the other, the rows and frames round it the same in
 * both: 16 here, as the 5" boards run it out of the PSRAM. BOOT is on GPIO 0, the panel's clock: no
 * button the firmware can read, and pressing it while the screen runs shorts the clock. a PCA9557 at
 * 0x18 has the touch's reset (touch.c). an owner's V3.0 ran the CrowPanel Advance 5" build: WiFi and
 * planes, the screen dark. this one NOT run on one yet: experimental, its owner tests it */
#define DISP_LCD_RGB   1
#define LCD_RGB_DATA   15, 7, 6, 5, 4,  9, 46, 3, 8, 16, 1,  14, 21, 47, 48, 45   // blue, green, red, lowest bit first
#define PIN_LCD_HSYNC 39
#define PIN_LCD_VSYNC 40
#define PIN_LCD_DE    41
#define PIN_LCD_PCLK   0
#define LCD_RGB_HZ    (16 * 1000 * 1000)
#define LCD_RGB_H_PULSE 48
#define LCD_RGB_H_BACK  40
#define LCD_RGB_H_FRONT 40
#define LCD_RGB_V_PULSE 31
#define LCD_RGB_V_BACK  13
#define LCD_RGB_V_FRONT  1
#define PIN_LCD_BL     2        // high = lit, an MT9201's enable
#define DISP_STRIP    12        // as the 5" boards'
#define DISP_HELPER   1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_GT911    1
#define TOUCH_RESET_PCA9557 0x18 // only when the GT911 does not answer: touch.c
#define PIN_I2C_SDA   19        // the S3's own USB pins: this board has a CH340C, they are free
#define PIN_I2C_SCL   20
#define NO_CHIP_USB    1
#define PIN_BUTTON   (-1)       // BOOT is the panel's clock, see above

#elif RADAR_DISPLAY == DISPLAY_WAVE7_800x480 || RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600
/* Waveshare ESP32-S3-Touch-LCD-7 (800x480, ESP32-S3-WROOM-1 N8R8) and -7B (1024x600, N16R8). added by
 * chipguyhere, driven by chipguyhere's 7/7B library, vendored in components/chipguy_lcd7_7b, which owns
 * the panel, its pins and timing, and the board's I2C expander (panel reset and supply, backlight,
 * the GT911's reset). lcd_wave7.c. the panel is fed from the PSRAM through two bounce buffers by
 * the library's fill task, and the moving layer (ovl.c) is put over each chunk as it lands.
 * one library for both boards, but the layout is built for one glass: each has its own build, and
 * the wrong one says so in the log. a -7B ran it here (2026-11-11); the -7 not yet */
#define DISP_WAVE7     1
#define DISP_STRIP     4        // rows a strip of the background, drawn on the second core (main.c bg_task): 16 KB of RAM
#define TOUCH_GT911    1        // its reset goes through the expander: lcd_wave7.c does it before tp_init
#define PIN_I2C_SDA    8        // the expander, the touch, the I2C header
#define PIN_I2C_SCL    9
#define PIN_BUTTON   (-1)       // BOOT is GPIO0, a panel data line

#elif RADAR_DISPLAY == DISPLAY_4827S043_480x272
/* ESP32-4827S043C, 4.3": ESP32-S3 N16R8, 480x272 on the RGB bus, GT911, a CH340. pins and timing from
 * rzeldent/platformio-espressif32-sunton, esp32-4827S043C.json: the pins are the JC8048W550's, and an
 * owner's 4827S043 showed that build's picture, too big for its glass. the panel's timing is its
 * own: 8 MHz, 43 clocks before a row and 12 rows before a frame. NOT run on one: experimental, its
 * owner tests it. the R version has a resistive XPT2046 instead, not in this build */
#define DISP_LCD_RGB   1
#define LCD_RGB_DATA   8, 3, 46, 9, 1,  5, 6, 7, 15, 16, 4,  45, 48, 47, 21, 14   // blue, green, red, lowest bit first
#define PIN_LCD_HSYNC 39
#define PIN_LCD_VSYNC 41
#define PIN_LCD_DE    40
#define PIN_LCD_PCLK  42
#define LCD_RGB_HZ    (8 * 1000 * 1000)
#define LCD_RGB_H_BACK 43
#define LCD_RGB_V_BACK 12
#define LCD_RGB_BOUNCE 8        // rows a bounce buffer: 272 divides by it, not by the 5"'s 10
#define PIN_LCD_BL     2        // high = lit
#define DISP_STRIP    16        // 17 strips
#define DISP_HELPER   1
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_GT911    1
#define PIN_I2C_SDA   19        // the S3's own USB pins: this board has a CH340, they are free
#define PIN_I2C_SCL   20
#define PIN_T_RST     38
#define PIN_T_INT     18
#define NO_CHIP_USB    1
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_TAB5_1280x720
/* M5Stack Tab5: ESP32-P4 (16 MB flash, 32 MB PSRAM), a 5" 720x1280 IPS panel standing on MIPI-DSI,
 * capacitive touch, Wi-Fi through an ESP32-C6 on SDIO (sdkconfig.defaults.esp32p4). three revisions
 * of the panel exist (ILI9881C with a GT911, ST7123, ST7121 with its own touch): Espressif's board
 * package (espressif/m5stack_tab5, main/idf_component.yml) tells them apart at power on and brings
 * up the one it finds, so no panel or touch pins are named here, and the I2C bus is its. no BOOT
 * button reaches the P4: the power button is the charger chip's. no LED. written on one with the
 * ST7121 (board V1.0), lcd_dsi.c */
#define DISP_LCD_DSI   1
#define DISP_STRIP    12        // 60 strips: at 1280 wide the strip, its turned copy and the two cores' canvases have to share 346 KB of RAM
#define DISP_HELPER   1
#define TOUCH_BSP      1        // the package's esp_lcd_touch, whichever chip it found
#define PIN_BUTTON    (-1)      // none

#elif RADAR_DISPLAY == DISPLAY_JC8012_1280x800
/* Guition JC8012P4A1C, 10.1": ESP32-P4 (16 MB flash, 32 MB PSRAM), an 800x1280 JD9365 panel standing on
 * 2-lane MIPI-DSI, a GSL3680 touch, Wi-Fi through an ESP32-C6 on SDIO (sdkconfig.defaults.jc8012). added by
 * chipguyhere, driven by chipguyhere's JC8012P4A1C library, vendored in components/chipguy_jc8012, which
 * owns the panel, the backlight, the touch and the I2C bus (GPIO 7 / 8). lcd_jc8012.c. the background
 * is turned into the standing frame as it is drawn (the PPA); the panel's rows are the picture's
 * columns, and those the moving layer touches are fed through two bounce buffers by the library's
 * raster band, with the layer put on as they are filled (ovl.c by columns). the rest are read from the
 * frame. BOOT (GPIO 35) is a button */
#define DISP_JC8012    1
#define DISP_STRIP    80        // rows a strip of the background (main.c bg_task), drawn in the PSRAM (no such room in the
                                // RAM, and the background has no deadline). tall, so each PPA turn writes 160 bytes a
                                // panel row: 8-row strips (16 bytes a row, 100 turns a frame) made the fill's fetches slow.
                                // a PPA turn (measured at boot, 2026-11-13): ~12 ms at 16 rows, ~27 at 80, ~42 at 128, then
                                // ~190 ms at 160 and ~925 ms for the whole picture: 80 is the cheapest a page (~270 ms)
#define TOUCH_JC8012   1
#define PIN_BUTTON    35        // BOOT, pulled up on the board

#elif RADAR_DISPLAY == DISPLAY_FNK0104N_480x320
/* Freenove FNK0104N, 3.5": an ESP32-S3R8 (8 MB octal PSRAM), ST77922 320x480 IPS on QSPI with its
 * own touch, an ES8311 codec, a WS2812, an SD slot. pins from Freenove's library for it
 * (github.com/Freenove/Freenove_ESP32_S3_Display, Libraries/FNK0104N/TFT_eSPI_v2.5.43.zip:
 * ST77922.h, ST77922_Touch.h) and its schematic, the LED's and BOOT's from their sketches. its
 * USB-C is the S3's own USB. run on one 2026-11-28: picture, colours and touch right. the touch
 * reports again only once its whole table is read (touch.c). brought in by LazyManJoe (pull
 * request #17, issue #16), who wrote it and ran it on the board; numbered 21 here, 20 is the 3.2" CYD */
#define DISP_ST77922   1
#define PIN_LCD_SCLK  12        // all on SPI2's own pins
#define PIN_LCD_D0    11
#define PIN_LCD_D1    13
#define PIN_LCD_D2    14
#define PIN_LCD_D3     9
#define PIN_LCD_CS    10
#define PIN_LCD_BL    41        // through a BSS138, high = lit. no reset pin
/* Freenove run it at 80 MHz. 40 is plenty for a 480x320 frame on four lines (about 15 ms) and
 * leaves room: try 80 here if it stays clean */
#define LCD_SPI_HZ    (40 * 1000 * 1000)
#define DISP_STRIP    16        // 320 / 16 = 20 strips, every one the same width on the glass
#define TOUCH_ST77922  1
#define ST77922_TP_ADDR 0x55
#define PIN_I2C_SDA   38
#define PIN_I2C_SCL   39
#define I2C_BUS_HZ    100000    // Freenove's speed for it
#define PIN_T_RST     48
#define PIN_T_IRQ     47        // not used: the chip is asked
#define PIN_BUTTON     0        // BOOT
#define PIN_LED_WS2812 40       // one WS2812B, green red blue (Freenove's TYPE_GRB)

#elif RADAR_DISPLAY == DISPLAY_JC4827W543_480x272
/* Guition JC4827W543, 4.3": ESP32-S3-WROOM-1 N4R8 (4 MB of flash, 8 MB octal PSRAM), NV3041A 480x272
 * IPS on QSPI, an SD slot, a speaker amplifier (NS4168). the C version has a capacitive GT911, the R a
 * resistive XPT2046, sold under one label, and this build is for both: touch.c asks for the GT911 first.
 * run on a C by its owner, 2026-12-21: the picture steady and the right way up with the USB on the left,
 * the touch works. NOT run on an R.
 * the pins from the maker's demos (profi-max/JC4827W543_4.3inch_ESP32S3_board on GitHub), the same in
 * three ports: calint/JC4827W543R and geeksville/touchy-pad for the R, clackups/draftling for the C. not
 * the ESP32-4827S043, whose panel is on the RGB bus. the amplifier (I2S on 42, 2, 41) is left alone: with
 * no clock it is silent. the panel's tearing line is on GPIO 0 with BOOT, and stays off */
#define DISP_NV3041A   1
#define PIN_LCD_SCLK  47
#define PIN_LCD_D0    21
#define PIN_LCD_D1    48
#define PIN_LCD_D2    40
#define PIN_LCD_D3    39
#define PIN_LCD_CS    45
#define PIN_LCD_BL     1        // high = lit. no reset pin
#define LCD_SPI_HZ    (32 * 1000 * 1000)   // no faster: touchy-pad saw wrong pixels at 40 and more at 50
#define DISP_STRIP    16        // 272 / 16 = 17 strips
/* inversion off first: on the C run here the colours were a negative with it on, as the maker's demos have
 * it. on is behind BOOT, for a panel of another batch */
#define LCD_PROFILES   2
#define LCD_ORDER      { 0, 1 }
#define TOUCH_XPT_BITBANG 1
#define PIN_T_CLK     12
#define PIN_T_MOSI    11
#define PIN_T_MISO    13
#define PIN_T_CS      38
#define PIN_T_IRQ      3
#define PIN_T_IRQ_PULLUP 1      // no source says there is one on the board
/* the C's GT911: its reset and INT are the R's chip select and pen line */
#define TOUCH_GT911_TOO 1
#define PIN_I2C_SDA    8
#define PIN_I2C_SCL    4
#define PIN_GT_RST    38
#define PIN_GT_INT     3
#define PIN_SD_CS     10        // the SD slot on the touch's wires: held up, so a card in it keeps quiet
#define PIN_BUTTON     0        // BOOT

#elif RADAR_DISPLAY == DISPLAY_EPD_400x300 || RADAR_DISPLAY == DISPLAY_EPD_792x272
/* Elecrow CrowPanel e-paper 4.2" (400x300) and 5.79" (792x272), ESP32-S3 N8R8. panel pins and command
 * sequences are ViewOwl's (ViewOwl.ESP32_EPD.Client). the 4.2" runs this radar (2026-11-22, 4 greys,
 * drawn on top in 1.2 s); its keys are the same as the 5.79"'s in Elecrow's 4.2" wiki and in
 * Mischianti's pinout of it, all pressed here since: the dial, OK, MENU and EXIT. on the site since 0.17
 * (2026-12-06), after weeks on a desk. the 5.79" ran the WiFi radar, not this one: it is built, not on
 * the site */
#define DISP_EPD       1
#define EPD_PIN_SCK   12
#define EPD_PIN_MOSI  11
#define EPD_PIN_RES   47
#define EPD_PIN_DC    46
#define EPD_PIN_CS    45
#define EPD_PIN_BUSY  48
#define EPD_PIN_PWR    7        // panel power, has to be high
#define DISP_STRIP     8        // 792 x 24 rows x 4 bytes was 76 KB in one piece, not there after wifi. paper is slow anyway
#define PIN_KEY_UP     6        // dial up
#define PIN_KEY_DOWN   4        // dial down
#define PIN_KEY_OK     5        // dial pressed
#define PIN_KEY_MENU   2
#define PIN_KEY_BACK   1
#define PIN_BUTTON     0

#endif

#ifndef PIN_LCD_BL
#define PIN_LCD_BL (-1)
#endif

/* the RGB LED on the back of the 2.8" and the 3.5" CYD, each colour pulled to ground = lit. the same
 * pins on both (rzeldent/platformio-espressif32-sunton); on the 2.8" the Thermo Relay drives them.
 * red is GPIO 4 there and GPIO 22 on LCDWIKI's ESP32-32E boards (lcdwiki.com, E32R28T, E32R35T),
 * whose GPIO 4 switches the speaker's amplifier: the user picks, core/light.h LIGHT_RED_.
 * the 3.5" here is one of those (2026-11-03: red lit on 22 alone). the boards with a WS2812 name
 * its one pin above, PIN_LED_WS2812 */
#if RADAR_HAS_LED && !defined(PIN_LED_WS2812)
#define PIN_LED_G     16
#define PIN_LED_B     17
#endif
#ifndef BOARD_CORES3
#define BOARD_CORES3 0
#endif
#ifndef DISP_HELPER
#define DISP_HELPER 0
#endif
#ifndef DISP_HELPER_HALF
#define DISP_HELPER_HALF 0      // 0: the second core's strips are its own, under this core's (main.c)
#endif

/* chipguyhere's 7/7B library feeds an S3 RGB panel, the moving layer over it (lcd_wave7.c): the Waveshare
 * 7/7B on their own board, the 5" CrowPanels with their pins and clocks from above */
#ifndef DISP_WAVE7
#define DISP_WAVE7 0
#endif
#ifndef DISP_RGB_LAYER
#define DISP_RGB_LAYER 0
#endif
#define DISP_S3_LAYER (DISP_WAVE7 || DISP_RGB_LAYER)
#if RADAR_RGB_LAYER && !DISP_RGB_LAYER
#error "firmware/CMakeLists.txt gives this board the moving layer (RADAR_RGB_LAYER), and its board.h block has no DISP_RGB_LAYER"
#endif

/* the clocks round a row and a frame on the RGB bus: the 5" panels' unless the board names its own */
#if DISP_LCD_RGB || DISP_RGB_LAYER
#ifndef LCD_RGB_H_PULSE
#define LCD_RGB_H_PULSE 4
#endif
#ifndef LCD_RGB_H_BACK
#define LCD_RGB_H_BACK 8
#endif
#ifndef LCD_RGB_H_FRONT
#define LCD_RGB_H_FRONT 8
#endif
#ifndef LCD_RGB_V_PULSE
#define LCD_RGB_V_PULSE 4
#endif
#ifndef LCD_RGB_V_BACK
#define LCD_RGB_V_BACK 8
#endif
#ifndef LCD_RGB_V_FRONT
#define LCD_RGB_V_FRONT 8
#endif
#endif

/* the CST816's reset on a GPIO touch.c pulls (the Waveshare 1.28). 0: something else lets it out, the round
 * CrowPanel's expander or the board itself (the ESP32-2424S012C) */
#ifndef CST816_RESET
#define CST816_RESET 0
#endif

// raw touch units across the screen, for the sanity check of a stored alignment
#if TOUCH_CST816
#define TOUCH_RAW_SPAN 240
#elif TOUCH_FT6336
#define TOUCH_RAW_SPAN 320      // it counts screen pixels, 240x320 standing (320x240 lying on the CoreS3)
#elif TOUCH_ST77922
#define TOUCH_RAW_SPAN 480      // the glass's pixels, 320x480 standing: the long way is the picture's width
#elif TOUCH_GT911
#define TOUCH_RAW_SPAN GFX_PW   // so does this one, lying down
#elif TOUCH_BSP || TOUCH_JC8012
#define TOUCH_RAW_SPAN GFX_PW   // the Tab5's counts the standing glass's pixels, 720 x 1280: the long way is the picture's width
#else
#define TOUCH_RAW_SPAN 3700
#endif
