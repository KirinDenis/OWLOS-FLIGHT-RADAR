/* config.h - which display this build is for (the same set of screens as OWLOS WiFi Radar).
 * pick one here, or pass it from the build: BUILD.BAT <display> does -DRADAR_DISPLAY=...
 * pins and drivers for each one are in firmware/main/board.h */
#pragma once

#define DISPLAY_ILI9341_320x240  1   // ESP32-2432S028R "cheap yellow display", every revision (v1 v2 v3: board.h)
#define DISPLAY_ST7796_480x320   2   // 3.5" ST7796 on classic ESP32 (ViewOwl 480x320)
#define DISPLAY_ILI9486_480x320  3   // Waveshare RPi LCD (A) 3.5" on OWLOSAirQuality board
#define DISPLAY_GC9A01_240x240   4   // round 1.28", ESP32-C3
#define DISPLAY_EPD_400x300      5   // e-paper 4.2" SSD1683, ESP32-S3
#define DISPLAY_EPD_792x272      6   // wide e-paper 5.79", two SSD1683, ESP32-S3
#define DISPLAY_ES3C28P_320x240  7   // LCDWIKI ES3C28P 2.8": ESP32-S3, ILI9341V, FT6336 touch
#define DISPLAY_NMCYDC5_320x240  8   // NM-CYD-C5 2.8": ESP32-C5, ST7789, XPT2046 touch
#define DISPLAY_CROWADV28_320x240 9  // Elecrow CrowPanel Advance 2.8": ESP32-S3, ST7789 IPS, FT6336 touch
#define DISPLAY_CROWADV50_800x480 10 // Elecrow CrowPanel Advance 5.0": ESP32-S3, RGB bus, GT911 touch
#define DISPLAY_JC8048W550_800x480 11 // Guition JC8048W550 5": ESP32-S3, RGB bus, GT911 touch
#define DISPLAY_TAB5_1280x720   12   // M5Stack Tab5 5": ESP32-P4, 720x1280 standing on MIPI-DSI, its touch, through Espressif's board package
#define DISPLAY_4827S043_480x272 13  // ESP32-4827S043C 4.3": ESP32-S3, 480x272 on the RGB bus, GT911 touch
#define DISPLAY_CROW70_800x480  14   // Elecrow CrowPanel 7.0" (the plain one, not the Advance): ESP32-S3, RGB bus, GT911 touch
#define DISPLAY_WAVE7_800x480   15   // Waveshare ESP32-S3-Touch-LCD-7: RGB bus, GT911, chipguy's 7/7B driver (chipguyhere)
#define DISPLAY_WAVE7B_1024x600 16   // Waveshare ESP32-S3-Touch-LCD-7B: 1024x600, the same driver (chipguyhere)
#define DISPLAY_JC8012_1280x800 17   // Guition JC8012P4A1C 10.1": ESP32-P4, 800x1280 standing on MIPI-DSI, GSL3680, chipguy's driver (chipguyhere)
#define DISPLAY_CROW50_800x480  18   // Elecrow CrowPanel 5.0" plain (DIS07050H), not the Advance: ESP32-S3, RGB bus, GT911, backlight on GPIO 2
#define DISPLAY_ZLX2_320x240    19   // ZLX-ESP32-2 2.8": ESP32-C5, ST7789, XPT2046 touch on its own pins
#define DISPLAY_2432S032_320x240 20  // ESP32-2432S032 3.2" CYD: ESP32, ST7789 IPS, the 3.5" CYD's pins and touch
#define DISPLAY_FNK0104N_480x320 21  // Freenove FNK0104N 3.5": ESP32-S3, ST77922 on QSPI, its own touch (LazyManJoe)
#define DISPLAY_2424S012C_240x240 22  // ESP32-2424S012C 1.28": ESP32-C3, GC9A01, CST816 touch, its light on a PWM pin (johntheweegie)
#define DISPLAY_ILI9488S3_480x320 23  // an ILI9488 3.5" wired to an ESP32-S3 by hand: 18-bit pixels over SPI, XPT2046 with no pen wire
#define DISPLAY_WT32S3_320x240   24   // Wireless-Tag WT32S3-28S PRO 2.8": ESP32-S3, ST7789 on an 8-bit parallel bus, FT6336U touch
#define DISPLAY_HW656_320x170    25   // an ESP32 board with a 1.9" ST7789 170x320 and no touch, HW-656 on its back
#define DISPLAY_WAVE128_240x240  26   // Waveshare ESP32-S3-Touch-LCD-1.28: ESP32-S3, GC9A01, CST816 touch, the 2424S012C's chips on other pins
#define DISPLAY_JC4827W543_480x272 27 // Guition JC4827W543 4.3": ESP32-S3, NV3041A on QSPI, GT911 (C) or XPT2046 (R) touch
#define DISPLAY_CORES3_320x240   28   // M5Stack CoreS3 and CoreS3 SE 2": ESP32-S3, ILI9342C or E, FT6336 touch, its light on the power chip

#ifndef RADAR_DISPLAY
#define RADAR_DISPLAY DISPLAY_ILI9341_320x240
#endif

#if RADAR_DISPLAY == DISPLAY_ILI9341_320x240 || RADAR_DISPLAY == DISPLAY_ES3C28P_320x240 || \
    RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240 || RADAR_DISPLAY == DISPLAY_CROWADV28_320x240 || \
    RADAR_DISPLAY == DISPLAY_ZLX2_320x240 || RADAR_DISPLAY == DISPLAY_2432S032_320x240 || \
    RADAR_DISPLAY == DISPLAY_WT32S3_320x240 || RADAR_DISPLAY == DISPLAY_CORES3_320x240
#define GFX_W 320
#define GFX_H 240
#elif RADAR_DISPLAY == DISPLAY_HW656_320x170
#define GFX_W 320                    // the 1.9" lying: its panel's 170 columns are the rows
#define GFX_H 170
#elif RADAR_DISPLAY == DISPLAY_ST7796_480x320 || RADAR_DISPLAY == DISPLAY_ILI9486_480x320 || \
      RADAR_DISPLAY == DISPLAY_FNK0104N_480x320 || RADAR_DISPLAY == DISPLAY_ILI9488S3_480x320
#define GFX_W 480
#define GFX_H 320
#elif RADAR_DISPLAY == DISPLAY_GC9A01_240x240 || RADAR_DISPLAY == DISPLAY_2424S012C_240x240 || \
      RADAR_DISPLAY == DISPLAY_WAVE128_240x240
#define GFX_W 240
#define GFX_H 240
#define RADAR_ROUND 1                // glass is a circle, nothing may sit in the corners
#elif RADAR_DISPLAY == DISPLAY_EPD_400x300
#define GFX_W 400
#define GFX_H 300
#define RADAR_EPAPER 1               // slow refresh, 4 greys, no animation
#elif RADAR_DISPLAY == DISPLAY_EPD_792x272
#define GFX_W 792
#define GFX_H 272
#define RADAR_EPAPER 1
#elif RADAR_DISPLAY == DISPLAY_CROWADV50_800x480 || RADAR_DISPLAY == DISPLAY_JC8048W550_800x480 || \
      RADAR_DISPLAY == DISPLAY_CROW70_800x480 || RADAR_DISPLAY == DISPLAY_CROW50_800x480 || \
      RADAR_DISPLAY == DISPLAY_WAVE7_800x480
/* the 5" boards and the 7": the 3.5"'s layout, everything half as big again on an 800x480 glass.
 * GFX_W and GFX_H stay the layout's: the pages, the touch and every number in them go on as they are, and
 * core/gfx.c puts it on the glass in the glass's own pixels (GFX_Z). 534 and not 533: its middle
 * is the glass's middle, and the half pixel past the edge is clipped */
#define GFX_W 534
#define GFX_H 320
#define GFX_PW 800
#define GFX_PH 480
#define GFX_SCALED 1
#define GFX_SCALE_NUM 3              // the glass's pixels for one of the layout's: 3/2
#define GFX_SCALE_SHIFT 1
#define RADAR_RGB_BUS 1              // a frame in memory read out by the chip: its own byte order
#elif RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600
/* the Waveshare 7B: the same layout 15/8 as big on a 1024x600 glass. 547 and not 546: 1024 / 1.875 =
 * 546.1, the half pixel past the edge is clipped. the fonts are the 5" boards' 3/2 ones, as on the
 * Tab5: the writing is 4/5 of its size */
#define GFX_W 547
#define GFX_H 320
#define GFX_PW 1024
#define GFX_PH 600
#define GFX_SCALED 1
#define GFX_SCALE_NUM 15             // 15/8
#define GFX_SCALE_SHIFT 3
#define RADAR_RGB_BUS 1
#elif RADAR_DISPLAY == DISPLAY_TAB5_1280x720
/* the Tab5: the same layout 9/4 as big on a 1280x720 glass (the panel stands, 720x1280: the
 * driver turns it, firmware/main/lcd_dsi.c). 569 and not 568: 1280 / 2.25 = 568.9, the half
 * pixel past the edge is clipped. the fonts are the 5" boards' 3/2 ones for now, so the writing
 * is two thirds of its size: a 9/4 bake of them is to come */
#define GFX_W 569
#define GFX_H 320
#define GFX_PW 1280
#define GFX_PH 720
#define GFX_SCALED 1
#define GFX_SCALE_NUM 9              // 9/4
#define GFX_SCALE_SHIFT 2
#define RADAR_RGB_BUS 1
#elif RADAR_DISPLAY == DISPLAY_JC8012_1280x800
/* the Guition JC8012P4A1C (chipguyhere): the same layout 5/2 as big on a 1280x800 glass, lying on a
 * panel that stands (800x1280: firmware/main/lcd_jc8012.c turns it). 512 x 5/2 is 1280 exactly. the
 * fonts are the 5" boards' 3/2 ones, as on the Tab5 and the 7B: the writing is 3/5 of its size */
#define GFX_W 512
#define GFX_H 320
#define GFX_PW 1280
#define GFX_PH 800
#define GFX_SCALED 1
#define GFX_SCALE_NUM 5              // 5/2
#define GFX_SCALE_SHIFT 1
#define RADAR_RGB_BUS 1
#elif RADAR_DISPLAY == DISPLAY_4827S043_480x272 || RADAR_DISPLAY == DISPLAY_JC4827W543_480x272
/* the 4.3" 480x272: a layout of its own, one pixel one pixel. the 2.8"'s choices where they go by the
 * height (the pages, the keyboard, the gear), as everything under 320 rows takes. its panel, 219 wide,
 * takes the wide panels' letters (PANEL_WIDE), in rows a little shorter */
#define GFX_W 480
#define GFX_H 272
#if RADAR_DISPLAY == DISPLAY_4827S043_480x272
#define RADAR_RGB_BUS 1              // the JC4827W543's panel is on QSPI, its bytes go the SPI screens' way round
#endif
#else
#error "unknown RADAR_DISPLAY, see config.h"
#endif

/* the glass: on every other screen one pixel of the layout is one pixel of it */
#ifndef GFX_SCALED
#define GFX_SCALED 0
#define GFX_PW GFX_W
#define GFX_PH GFX_H
#endif
#ifndef RADAR_RGB_BUS
#define RADAR_RGB_BUS 0
#endif

/* the moving layer (chipguyhere): the planes, the sweep and the compass ring are not drawn into
 * the frame in memory but put over it as the panel is fed, every panel frame (firmware/main/
 * lcd_wave7.cpp). the frame in memory holds the rest and is drawn again only as time allows.
 * RADAR_RGB_LAYER: the boards on the S3's RGB bus that have it too (the 5" CrowPanels, since the 0.17
 * beta), given by firmware/CMakeLists.txt. 0 where nothing gives it: the PC preview, the twin */
#ifndef RADAR_RGB_LAYER
#define RADAR_RGB_LAYER 0
#endif
#if RADAR_DISPLAY == DISPLAY_WAVE7_800x480 || RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600 || RADAR_DISPLAY == DISPLAY_JC8012_1280x800 || \
    RADAR_RGB_LAYER
#define RADAR_OVERLAY 1
#else
#define RADAR_OVERLAY 0
#endif
/* the JC8012P4A1C's panel stands and the picture lies: the panel is fed a column of the picture at a
 * time, so the moving layer is kept and put on by columns (firmware/main/ovl.c) */
#if RADAR_DISPLAY == DISPLAY_JC8012_1280x800
#define RADAR_OVERLAY_COLS 1
#else
#define RADAR_OVERLAY_COLS 0
#endif
/* the big face (0.19): the S3 boards with an RGB panel of 800x480 and more draw their own pages in the glass's own
 * pixels, laid out in 800ths of the 7"'s width and scaled for the 7B (ui_bigdesk.c), not the 3.5"'s layout put on the
 * glass half as big again. a page not made for it yet keeps the scaled layout meanwhile. the 4.3" 480x272 and the P4
 * boards stay as they are */
#define RADAR_BIG (RADAR_DISPLAY == DISPLAY_CROWADV50_800x480 || RADAR_DISPLAY == DISPLAY_JC8048W550_800x480 || \
                   RADAR_DISPLAY == DISPLAY_CROW70_800x480 || RADAR_DISPLAY == DISPLAY_CROW50_800x480 || \
                   RADAR_DISPLAY == DISPLAY_WAVE7_800x480 || RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600)

/* its radar as a tube draws one, every pixel of the scope lit anew each frame (firmware/main/tube.c), with its side of
 * pages and instruments (tube_side.c, tube_pages.c, tube_six.c): the Waveshare 7" so far, which has the third frame and
 * the time for it. the others have ui_bigradar.c's */
#define RADAR_TUBE (RADAR_DISPLAY == DISPLAY_WAVE7_800x480)

/* the small boards' desk (0.20): the site's 3D map of home under four square tiles and a row of keys (ui_smalldesk.c).
 * its picture stays packed in the flash, and a strip unpacks the part it needs (firmware/main/deskpic_small.c): these
 * boards have no memory for it. the CYDs so far */
#define RADAR_DESK3D (RADAR_DISPLAY == DISPLAY_ILI9341_320x240 || RADAR_DISPLAY == DISPLAY_ST7796_480x320)

#ifndef RADAR_ROUND
#define RADAR_ROUND 0
#endif
/* the e-paper boards' keys' strip at the right edge (ui_paper.c), a third of the height for each key: what is drawn
 * on the paper keeps left of it. here: the colour pages printed in greys keep left of it too (ui_int.h PW) */
#define PAPER_KEYS_W 28
#ifndef RADAR_EPAPER
#define RADAR_EPAPER 0
#endif

/* boards with touch. all of them go thru the 5 cross alignment once: the resistive ones
 * need it anyway, and on the round one it finds out how the touch chip's axes sit */
#define RADAR_TOUCH_CAL (RADAR_DISPLAY == DISPLAY_ILI9341_320x240 || RADAR_DISPLAY == DISPLAY_ST7796_480x320 || \
                         RADAR_DISPLAY == DISPLAY_GC9A01_240x240 || RADAR_DISPLAY == DISPLAY_2424S012C_240x240 || \
                         RADAR_DISPLAY == DISPLAY_WAVE128_240x240 || \
                         RADAR_DISPLAY == DISPLAY_ES3C28P_320x240 || \
                         RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240 || RADAR_DISPLAY == DISPLAY_CROWADV28_320x240 || \
                         RADAR_DISPLAY == DISPLAY_ZLX2_320x240 || RADAR_DISPLAY == DISPLAY_2432S032_320x240 || \
                         RADAR_DISPLAY == DISPLAY_FNK0104N_480x320 || \
                         RADAR_DISPLAY == DISPLAY_ILI9488S3_480x320 || RADAR_DISPLAY == DISPLAY_WT32S3_320x240 || \
                         RADAR_DISPLAY == DISPLAY_4827S043_480x272 || RADAR_DISPLAY == DISPLAY_JC4827W543_480x272 || \
                         RADAR_DISPLAY == DISPLAY_CORES3_320x240 || \
                         GFX_SCALED)

/* the RPi LCD and the 1.9" HW-656 have no touch: BOOT does what it can there, the site sends the rest */
#define RADAR_HAS_TOUCH RADAR_TOUCH_CAL

/* the RGB LED: on three pins on the back of the 2.8", the 3.2" and the 3.5" CYD, a WS2812 on one pin on
 * the ES3C28P, the NM-CYD-C5 and the Freenove FNK0104N (firmware/main/board.h has the pins) */
#define RADAR_HAS_LED (RADAR_DISPLAY == DISPLAY_ILI9341_320x240 || RADAR_DISPLAY == DISPLAY_ST7796_480x320 || \
                       RADAR_DISPLAY == DISPLAY_2432S032_320x240 || \
                       RADAR_DISPLAY == DISPLAY_ES3C28P_320x240 || RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240 || \
                       RADAR_DISPLAY == DISPLAY_FNK0104N_480x320)
/* the CYDs' red is on one of two pins and nothing tells which: the user picks (core/light.h) */
#define RADAR_LED_RED_PIN (RADAR_DISPLAY == DISPLAY_ILI9341_320x240 || RADAR_DISPLAY == DISPLAY_ST7796_480x320 || \
                           RADAR_DISPLAY == DISPLAY_2432S032_320x240)

/* a BOOT button the firmware can read: every board but the Tab5, whose buttons go to its power
 * chip and its C6, not the P4, the CoreS3, whose two are the power chip's and the reset, and the plain CrowPanel 5.0 and the CrowPanel 7.0, whose BOOT is
 * the screen's clock line. the pages say what BOOT does only where there is one */
#define RADAR_HAS_BUTTON (RADAR_DISPLAY != DISPLAY_TAB5_1280x720 && RADAR_DISPLAY != DISPLAY_CROW70_800x480 && \
                          RADAR_DISPLAY != DISPLAY_CROW50_800x480 && RADAR_DISPLAY != DISPLAY_CORES3_320x240 && \
                          RADAR_DISPLAY != DISPLAY_WAVE7_800x480 && RADAR_DISPLAY != DISPLAY_WAVE7B_1024x600)   // the Waveshare 7/7B: BOOT is GPIO0, a panel data line

/* the screen's light turns down (SET's BACKLIGHT): a PWM pin, or a driver that dims it. not the RPi LCD
 * (its light is wired to the power), the round board (a bit of its expander), the CrowPanel Advance 5.0
 * (its own chip only turns it on) or e-paper */
#define RADAR_HAS_DIM (!RADAR_EPAPER && RADAR_DISPLAY != DISPLAY_ILI9486_480x320 && \
                       RADAR_DISPLAY != DISPLAY_GC9A01_240x240 && RADAR_DISPLAY != DISPLAY_CROWADV50_800x480)
/* the Waveshare 7 turns its light only on and off, through its expander. with an owner's mod (issue #15:
 * a wire from GPIO 6 to the feedback test point of the backlight driver, nothing taken off) it dims by
 * PWM on GPIO 6, the duty the light (lcd_wave7.c). off until set on the board (SET, VIEW, DIMMING) or by SET bl_pwm: without the mod GPIO 6 is
 * the J8 connector's sensor input, and a sensor plugged in there would fight it */
#define RADAR_BL_GPIO6 (RADAR_DISPLAY == DISPLAY_WAVE7_800x480)
/* and without the wire the picture itself is drawn darker: every colour on its way to the glass by gfx.h gfx_k, as SET's
 * BACKLIGHT and NIGHT have it. the light behind the glass stays on, so its black gets no darker */
#define RADAR_DIM_PICTURE (RADAR_DISPLAY == DISPLAY_WAVE7_800x480)

/* WIFI SCAN listens to the air through the chip's own radio (firmware/main/air_radio.c). the P4 boards' WiFi is an
 * ESP32-C6 beside the P4, reached through ESP-Hosted, which passes no listening on: there the app says it cannot */
#define RADAR_AIR_LISTEN (RADAR_DISPLAY != DISPLAY_TAB5_1280x720 && RADAR_DISPLAY != DISPLAY_JC8012_1280x800)

#define RADAR_NAME "OWLOS FLIGHTS"

/* the board, as ABOUT says it */
#if RADAR_DISPLAY == DISPLAY_ILI9341_320x240
#define RADAR_BOARD "2.8\" CYD, 320x240"
#elif RADAR_DISPLAY == DISPLAY_ST7796_480x320
#define RADAR_BOARD "3.5\" CYD, ST7796 480x320"
#elif RADAR_DISPLAY == DISPLAY_2432S032_320x240
#define RADAR_BOARD "3.2\" CYD, ST7789 320x240"
#elif RADAR_DISPLAY == DISPLAY_FNK0104N_480x320
#define RADAR_BOARD "3.5\" Freenove FNK0104N, S3"
#elif RADAR_DISPLAY == DISPLAY_ILI9486_480x320
#define RADAR_BOARD "3.5\" RPI LCD, ILI9486 480x320"
#elif RADAR_DISPLAY == DISPLAY_GC9A01_240x240
#define RADAR_BOARD "1.28\" ROUND, GC9A01"
#elif RADAR_DISPLAY == DISPLAY_2424S012C_240x240
#define RADAR_BOARD "1.28\" ROUND, ESP32-2424S012C"
#elif RADAR_DISPLAY == DISPLAY_WAVE128_240x240
#define RADAR_BOARD "1.28\" ROUND, WAVESHARE S3"
#elif RADAR_DISPLAY == DISPLAY_ES3C28P_320x240
#define RADAR_BOARD "2.8\" ES3C28P, ESP32-S3"
#elif RADAR_DISPLAY == DISPLAY_ILI9488S3_480x320
#define RADAR_BOARD "3.5\" ILI9488, ESP32-S3"
#elif RADAR_DISPLAY == DISPLAY_WT32S3_320x240
#define RADAR_BOARD "2.8\" WT32S3-28S PRO, S3"
#elif RADAR_DISPLAY == DISPLAY_HW656_320x170
#define RADAR_BOARD "1.9\" ESP32 HW-656, 320x170"
#elif RADAR_DISPLAY == DISPLAY_NMCYDC5_320x240
#define RADAR_BOARD "2.8\" NM-CYD-C5, ESP32-C5"
#elif RADAR_DISPLAY == DISPLAY_ZLX2_320x240
#define RADAR_BOARD "2.8\" ZLX-ESP32-2, ESP32-C5"
#elif RADAR_DISPLAY == DISPLAY_CROWADV28_320x240
#define RADAR_BOARD "2.8\" CrowPanel Advance, S3"
#elif RADAR_DISPLAY == DISPLAY_CORES3_320x240
#define RADAR_BOARD "2\" M5STACK CORES3, S3"
#elif RADAR_DISPLAY == DISPLAY_CROWADV50_800x480
#define RADAR_BOARD "5\" CrowPanel Advance, S3"
#elif RADAR_DISPLAY == DISPLAY_CROW50_800x480
#define RADAR_BOARD "5\" CrowPanel, S3"
#elif RADAR_DISPLAY == DISPLAY_JC8048W550_800x480
#define RADAR_BOARD "5\" Guition JC8048W550, S3"
#elif RADAR_DISPLAY == DISPLAY_TAB5_1280x720
#define RADAR_BOARD "5\" M5STACK TAB5, ESP32-P4"
#elif RADAR_DISPLAY == DISPLAY_4827S043_480x272
#define RADAR_BOARD "4.3\" ESP32-4827S043, S3"
#elif RADAR_DISPLAY == DISPLAY_JC4827W543_480x272
#define RADAR_BOARD "4.3\" Guition JC4827W543, S3"
#elif RADAR_DISPLAY == DISPLAY_CROW70_800x480
#define RADAR_BOARD "7\" CrowPanel 7.0, S3"
#elif RADAR_DISPLAY == DISPLAY_WAVE7_800x480
#define RADAR_BOARD "7\" Waveshare S3-Touch-LCD-7"
#elif RADAR_DISPLAY == DISPLAY_WAVE7B_1024x600
#define RADAR_BOARD "7\" Waveshare S3-Touch-LCD-7B"
#elif RADAR_DISPLAY == DISPLAY_JC8012_1280x800
#define RADAR_BOARD "10.1\" Guition JC8012P4A1C, P4"
#elif RADAR_DISPLAY == DISPLAY_EPD_400x300
#define RADAR_BOARD "4.2\" CrowPanel E-PAPER, S3"
#elif RADAR_DISPLAY == DISPLAY_EPD_792x272
#define RADAR_BOARD "5.79\" CrowPanel E-PAPER, S3"
#else
#define RADAR_BOARD "E-PAPER"
#endif
