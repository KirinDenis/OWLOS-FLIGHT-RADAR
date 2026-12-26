/* display - one face for every screen. main.c draws a frame strip by strip and hands
 * each strip over, the driver sends it (LCD) or collects it for the next refresh (e-paper).
 * only one driver file is compiled in, see main/CMakeLists.txt */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "gfx.h"
#include "board.h"

void     disp_init(void);
void     disp_backlight(int percent);     // 0..100, does nothing where there is no backlight
// a strip of the frame, top to bottom. last strip of a frame may be shorter
void     disp_strip(const canvas_t *cv);
// frame done. e-paper refreshes here (seconds), LCDs have nothing to do
void     disp_frame_end(void);
// how often a new frame is worth drawing, ms. 0 = as fast as it goes
uint32_t disp_frame_ms(void);
// e-paper: make the next refresh a full one (new screen). LCDs ignore it
void     disp_full_next(void);
#if DISP_EPD
/* e-paper, finding its greys (OWLOS EPDTEST, OWLOS EPDLUT on the console): the four greys and two dot
 * screens in bands, held 10 minutes; a byte of the grey waveform changed till the next start, v < 0 all back */
void     disp_grey_test(void);
void     disp_lut_poke(int i, int v);
#endif
// strips that never got the done callback (LCD), refreshes that timed out (e-paper)
uint32_t disp_lost(void);
/* SPI LCDs only (lcd_spi.c): screen start-up profiles. one on most boards, the 2.8" CYD has
 * three (board.h LCD_PROFILES). disp_profile before disp_init picks, after it restarts the screen */
int         disp_profiles(void);
void        disp_profile(int p);
const char *disp_profile_name(void);
// LCDs only: the picture turned 180 degrees, for a screen mounted upside down
void        disp_flip(int on);
/* SPI LCDs only: wait till the strip in flight is out. the 3.5" CYD's touch shares the screen's
 * bus and asks for it only then, never against a strip on its way */
void        disp_wait_idle(void);
/* DISP_HELPER boards (lcd_spi.c): the second core packs its strip under the next one
 * (disp_pack_under), then both go in one transfer (disp_strip2 with its rows); the DMA buffers
 * sized for that (rows = 2 * DISP_STRIP) or back (DISP_STRIP), 0: no memory. DISP_HELPER_HALF
 * boards use none of the three: there the second core draws the lower half of this core's strip,
 * and the strip goes out as any other */
#if DISP_LCD_DSI
/* the Tab5 (lcd_dsi.c): the board package's I2C bus and the power switches on its IO expanders,
 * the radio's among them. before anything asks for the WiFi, from app_main */
void        disp_board_up(void);
#endif
#if RADAR_BL_GPIO6
/* the Waveshare 7's backlight mod (config.h, lcd_wave7.c): 1 the light dims by PWM on GPIO 6 from now on, 0 GPIO 6
 * let go and the light only on and off, through the expander. disp_backlight puts the light on it */
void        disp_bl_pwm(int on);
#endif
#if DISP_LCD_RGB || DISP_RGB_LAYER
/* the board's own part of the S3 RGB boards (lcd_rgb.c), whoever feeds the panel: the backlight and the
 * touch's waking up, before the panel; the light, 0..100 (the CrowPanel Advance's chip: on, once, at the first) */
void        rgb_board_start(void);
void        rgb_board_light(int percent);
#endif
#if DISP_S3_LAYER || DISP_JC8012
/* the Waveshare 7/7B and the 5" CrowPanels (lcd_wave7.c), and the JC8012P4A1C (lcd_jc8012.c): the background goes into the frame that does not show. a new one
 * may start when disp_bg_ready says the last one is up; disp_bg_begin picks the frame, the strips
 * follow, disp_frame_end shows it from the next panel frame on. the moving layer is ovl.h's */
int         disp_bg_ready(void);
void        disp_bg_begin(void);
uint32_t    disp_frame_us(void);      // the panel's frame, as measured
void        disp_log(void);           // the panel's and the layer's counters, for the 10 s log
#endif
#if DISP_S3_LAYER
const uint16_t *disp_shown(int *flipped);   // the frame showing now, RGB565 (OWLOS SHOT); NULL: no panel
#if RADAR_TUBE
/* whole pictures, one after another (tube.c): three frames, 1 to 3. a picture goes into one that is neither shown nor
 * waiting to be, is written back out of the cache piece by piece, and is then put up from the next panel frame on */
int         disp_tube_ready(void);          // 0: no two frames, or the picture is turned over
void        disp_tube_third(void *fb);      // the third frame, in memory of the caller's, 64-byte aligned; NULL: there is none again. not while it is shown
uint16_t   *disp_tube_frame(int k);
int         disp_tube_shown(void);          // the one on the panel
int         disp_tube_next(void);           // the one that is there from the next panel frame on
void        disp_tube_show(int k);
void        disp_tube_written(const void *at, size_t bytes);
uint32_t    disp_tube_frames(void);         // the panel's frames so far
uint32_t    disp_tube_late(void);           // the panel's fills that came late so far: those rows shown as they were
void        disp_tube_pace(void);           // before a piece of a frame written in bulk: waits while the panel's fill is short of time
#endif
#endif
void        disp_pack_under(const canvas_t *under);
void        disp_strip2(const canvas_t *cv, int under_rows);
int         disp_rows(int rows);
