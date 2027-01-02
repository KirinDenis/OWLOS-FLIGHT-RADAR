# M5Stack CoreS3 SE and CoreS3 2" (build `cores3`)

An ESP32-S3 in M5Stack's 54 mm case: an ILI9342 320x240 IPS screen on SPI, FT6336U capacitive touch, a power chip
(AXP2101) that feeds the screen's light and an IO expander (AW9523B) that holds the resets.

- Build: `cores3`, `RADAR_DISPLAY` 28 (`DISPLAY_CORES3_320x240`), target esp32s3. New in the 0.19 beta, so the site
  flashes it the beta only (flow.js `inStable`).
- How sure: run on a CoreS3 SE by its contributor on 2026-12-31. The picture, the colours, the touch, the WiFi and live planes
  work [measured]. Its screen is the ILI9342C: the ILI9342E's start-up is built, not run, and the plain CoreS3 was not tried.

## Chip, flash, PSRAM, USB

ESP32-S3 ([esp32-s3](../chips/esp32-s3.md)): 16 MB flash, 8 MB PSRAM on four lines (quad). `sdkconfig.defaults.s3lcd`
(its 4 MB layout runs on the 16 MB as it is), then `sdkconfig.defaults.s3quad`. App 1,484,307 bytes, 29% of the 2 MB
slot free (built). Its USB-C is the S3's own USB.

## Power, light and resets

`cores3.c`, on the touch's I2C bus. The values are M5GFX's.

- AXP2101 at 0x34: DLDO1 is the screen's light, 2.5 to 3.3 V in steps of 0.1 (register 0x99, on and off in 0x90 bit
  7). Below 2.5 V the LED is dark [docs].
- AW9523B at 0x58: P0_0 the touch's reset, P0_2 the speaker amplifier's, P1_0 the camera's (the plain CoreS3 has one), P1_1 the screen's. The
  amplifier stays in reset.

## Screen

ILI9342C or ILI9342E, `lcd_spi.c` with `LCD_CHIP_ILI9342`, 40 MHz. `cores3_screen_is_e()` asks which before the SPI
driver takes the pins: the answer comes back on MOSI. `LCD_MADCTL 0x08` (BGR), the glass's own way, which lies as the
picture does.

The C does not take RAMWRC 0x3C as going on [measured]: with it only the first strip of a frame showed, the rest grey,
while the log said all was well. Each strip sets its own first row and starts with 0x2C. The log cannot see the glass:
ask for a photo of a new board's screen first.

The layout is the 2.8" boards', on 2": its small letters are hard to read and its keyboard is hard to
type on [measured].

## Touch

The touch chip is an FT6336U at I2C address 0x38. Its interrupt pin (GPIO 21) is not used: the firmware asks the chip
for touches instead.

At power-on `touch.c` sets the same two registers as M5Stack's library does. Touch works with them set [measured]. They are in
[ft6336](../../../esp32-lcd-touch/references/touch/ft6336.md).

Its touch positions already match the screen's pixels, so this board skips the alignment page (the five crosses) at the
first start. ALIGN in SET still opens it.

## Pins

LCD SCLK 36, MOSI 37, DC 35, CS 3. SD CS 4, on the screen's bus, held up. I2C SDA 12, SCL 11. Touch INT 21.
GPIO 35 is the SD slot's MISO and the screen's DC, so the screen is only written.

## board.h

```c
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
```

In core/config.h it joins the 320x240 boards and `RADAR_TOUCH_CAL`; in core/ui_int.h `WX_HUD`.

## To learn

The ILI9342E's picture and colours; the plain CoreS3, and how long it runs on its battery.
