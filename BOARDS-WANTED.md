# Boards people asked for

Asked for in the groups after the first posts. Each one needs its screen and touch chips and their
pins, and a board here to try or someone with one who tests a build. Built means a build of its own
on the site; none of the built ones here has been run on that board yet unless it says so.

## An ESP32-C5 board, model not named

- Asked: will it work on the C5 board?
- The chip is no problem: the NM-CYD-C5 below is built for it. ESP-IDF 5.5.0 still calls the C5 a
  preview target (BUILD.BAT passes --preview), the later 5.5 releases the site is built with do not.
- If it is the NM-CYD-C5, that build. Another C5 board found: Waveshare ESP32-C5-Touch-LCD-2.8, an
  ST7789 with its reset and backlight behind a CH32V003 co-processor and a CST3530 touch: not built.
- Missing: which board it is.

## NM-CYD-C5: built 2026-11-03, first run by a tester 2026-11-06

- A 2.8" board in the CYD's form: ESP32-C5-WROOM-1 N16R8 (16 MB flash, 8 MB quad PSRAM), ST7789
  320x240, XPT2046 resistive touch, two USB-C: one through a CH340C to UART0 (TX 11, RX 12), one the
  C5's own USB (D- 13, D+ 14).
- Its maker's repository RockBase-iot/NM-CYD-C5 is gone from GitHub; its forks keep it, with the
  schematic SCH_NM-CYD-C5-v1.0 (for one, github.com/michaelhenry/NM-CYD-C5, Documention/2-sch).
  The same pins in Bruce's port (github.com/BruceDevices/firmware, boards/nm-cyd-c5) and in other
  projects on it.
- Screen on SPI: SCLK 6, MOSI 7, MISO 2, CS 23, DC 24, reset on the chip's own, backlight 25 (high =
  lit). The touch on the same bus: CS 1, its pen interrupt on 3 by the schematic (most ports ask the chip
  instead). The SD card on the same bus too: CS 10, held up by the firmware. BOOT is GPIO 28.
- Built with: no inversion (every source agrees), landscape MADCTL 0xA0, RGB first and BGR as the
  second screen profile (the maker's own demos disagree), SPI at 30 MHz (one project saw stripes at
  40 on this shared bus). The console listens on both USB ports.
- First run on a real board, 0.6 from the site: the screen stopped with "not enough memory for the
  screen", about 35 KB of the chip's own RAM left and the 8 MB of PSRAM nearly empty. For 0.7 the map's
  picture, TLS and the WiFi's buffers went to the PSRAM. That build has not run on one yet.
- Not driven yet: the WS2812 LED on GPIO 27 (GRB), the AHT20 sensor on I2C 9/8, the speaker on 26.
- The one who asked has the board and offered to test a build. To learn from it: RGB or BGR, which
  landscape is upright, whether the touch's pen interrupt is there, whether 30 MHz stays clean.

## ZLX-ESP32-2: asked 2026-11-19 (GitHub issue #13), built 2026-11-22 as `zlx2`, not run on one yet

- Asked in issue #13, with the pins from the maker's manual. The asker offered to test a build: the
  screen's orientation, its colours, the touch after the 5 cross alignment, the planes over WiFi. Their
  photo shows the board in its case lying down, on a firmware of its own.
- An ESP32-C5 board: ESP32-C5-WROOM-1U-N8R8 (8 MB flash, 8 MB PSRAM, a socket for an outside antenna),
  ST7789 2.8" 240x320, XPT2046 resistive touch, a TF slot, a speaker amplifier (SC8002B), a socket for a
  GT-U7 GPS, a green LED, a battery input. The maker's repository:
  github.com/qmaakdfq/ESP32-C5-Series-Development-Board (GPIO_Pinout_CN_EN.md, factory tests with their
  pins.h and config.h).
- Not the NM-CYD-C5: the same chips, other pins. That build on this board holds this board's screen
  select (10) up as its SD card's, so the screen stays dark, and drives its screen's DC on this board's
  amplifier enable (24).
- Pins, the same in the issue and in the maker's pins.h. Screen on SPI: SCLK 6, MOSI 7, MISO 2 (only the
  SD card answers on it), CS 10, DC 14, reset on the chip's own, backlight 13 (high = lit). Touch on pins
  of its own, bit-banged as on the 2.8" CYD: CLK 4, DIN 5, DOUT 3, CS 23, pen interrupt 25 (the maker's
  test turns its pull-up on). SD card CS 27, on the screen's bus. Amplifier enable 24 (high = on), its
  PWM 8. GPS on UART RX 0, TX 9. Battery on ADC 1 through 100k/100k. Green LED 26 (high = lit). BOOT 28.
- The maker's factory test (TFT_eSPI 2.5.43): ST7789 BGR, no inversion, rotation 1, that is MX|MV
  (MADCTL 0x68 with the BGR bit), SPI at 40 MHz. Its touch: 2 MHz, X and Y swapped, raw 220 to 3880 both
  ways. The 5 cross alignment finds the touch's axes anyway.
- The C5's own USB pins (13, 14) are the backlight and the DC here, so its USB goes through a USB to
  serial chip on UART0 (11, 12, left out of the maker's list). Which chip is not said.
- The build (board.h DISPLAY_ZLX2_320x240) is pins only, with chips the firmware has: the NM-CYD-C5's
  ST7789 and C5 settings (strips of 12 rows, TLS in the PSRAM), the 2.8" CYD's bit-banged XPT2046, the
  4 MB layout on its 8 MB of flash. New for it: the amplifier held off (24 low from the start of
  app_main), the pen interrupt's pull-up on (PIN_T_IRQ_PULLUP), the C5's own USB left alone
  (NO_CHIP_USB). The SD card's select is held up as on the NM-CYD-C5. MADCTL 0x60, BGR first and RGB
  behind BOOT, 40 MHz, no inversion. The green LED is not used.
- New in the beta 0.16.2, so the site flashes it the beta only (flow.js inStable).
- To learn from the tester: which landscape is upright (SET's FLIP turns it over), BGR as the maker
  says, the pen interrupt, whether 40 MHz is clean.

## LCDWIKI ES3C28P: built 2026-11-03, not run on one yet

- In the asker's words: same form factor as the CYD, with more RAM. They flashed a basic ESP32-2432S
  from a Chromebook with no trouble, then this one could not be flashed: the site had no S3 build, and
  ESP Web Tools turns down a chip no build is for.
- 2.8", ESP32-S3R8 (8 MB octal PSRAM) with 16 MB flash, ILI9341V 240x320 IPS, FT6336G capacitive touch.
- Pins, from LCDWIKI's pin table and schematic (https://www.lcdwiki.com/2.8inch_ESP32-S3_Display) and
  the same in Bruce's port (boards/ES3C28P, said to be run on one): LCD CS 10, DC 46, SCLK 12, MOSI 11,
  MISO 13, backlight 45 (high = lit), reset on the chip's own; touch at 0x38 on I2C SDA 16, SCL 15,
  INT 17, RST 18. BOOT is GPIO 0.
- Its USB-C is the S3's own USB, no bridge chip: the console listens there too now.
- Built with: BGR and colours inverted (LCDWIKI's own start-up and both ports agree, the CYD's v2),
  landscape MADCTL 0x28 (Bruce's), the CYD's three profiles behind BOOT in case, SPI at 40 MHz.
- Not driven yet: the WS2812 LED on GPIO 42 (GRB), the ES8311 codec and the speaker (amp enable on 1,
  low = on), the SD card, the battery on 9.
- The one who asked was asked whether they would try a test build.

## Elecrow CrowPanel Advance 2.8": built 2026-11-04, not run on one yet

- Asked for twice, the second time with its Amazon page: "ELECROW ESP32 Display 320x240, 2.8" HMI
  Advanced ESP32-S3 IPS Touch Display, Support AI Speech Interaction". Elecrow's own name: CrowPanel
  Advance 2.8 HMI ESP32 AI Display. Not the plain CrowPanel 2.8 HMI (classic ESP32, ILI9341V, XPT2046).
- ESP32-S3-WROOM-1 N16R8 (16 MB flash, 8 MB octal PSRAM), ST7789 240x320 IPS, FT6336U capacitive touch,
  two USB-C: one through a CH340K to UART0, one the S3's own USB.
- Pins from Elecrow's repository (github.com/Elecrow-RD/CrowPanel-Advance-2.8-HMI-ESP32-AI-Display-320x240):
  its working LovyanGFX setup (example/V1.0/Arduino_Code/lesson-03) and the nets of the V1.2
  schematic agree. Screen on SPI: SCLK 42, MOSI 39, no MISO, CS 40, DC 41, reset by the board's own
  circuit, backlight 38 (high = lit). Touch at 0x38 on I2C SDA 15, SCL 16, INT 47, RST 48. BOOT is
  GPIO 0. The same pins on V1.0, V1.1 (new amplifier, its mute on 21) and V1.2 (new buttons).
- Built with: colours inverted and BGR (Elecrow's invert = true and rgb_order = false, which is
  LovyanGFX's BGR bit), RGB as the second screen profile; landscape MADCTL 0xA0 (LovyanGFX's rotation
  3, the one Elecrow's demos run); SPI at 40 MHz (Elecrow runs 80). The S3 LCD boards' sdkconfig.
- Doubts: a GT911 at 0x5D is started in one of Elecrow's sketches, left over from another board: the
  touch there is read through LovyanGFX's FT5x06 at 0x38, and the wiki says 0x38. If a board has no
  touch at all, that is the first thing to look at. GPIO 14 is a TFT_PWR net on the schematic, Elecrow's
  examples never drive it, so neither does this build.
- Not driven: no user LED on it; the speaker (NS4168, I2S 11 12 13), the microphone (9 and 10 behind a
  switch on 45), the buzzer on 8, the SD card (4 5 6 7), the wireless module socket.
- To learn from whoever tries it: colours right as it starts, which landscape is upright, the touch.

## Elegoo ESP32-32E 2.8" (LCDWIKI E32R28T)

- Asked: sold on Amazon as "ESP32 ILI9341", can it take the 2.8" ESP32-2432S028R build?
- It should, nothing to build: from https://www.lcdwiki.com/2.8inch_ESP32-32E_Display the screen
  (ILI9341V, CS 15, DC 2, SCLK 14, MOSI 13, backlight 21, reset on EN) and the touch (XPT2046 on its own
  pins, CLK 25, MOSI 32, MISO 39, CS 33, IRQ 36) are on exactly the 2.8" CYD's pins. Colours and
  mirroring: BOOT in the first seconds goes through the screen variants. Not run on one here.
- One difference: the RGB LED's red is on IO22, not IO4 (green 16, blue 17 the same). IO4 on this board
  enables the speaker's amplifier, low is on. Now a setting: RED ON in SET's LED tab, `led_red` on the
  site, GPIO 4 by default.
- LCDWIKI's 3.5" twin, E32R35T, is the same story: every pin as the 3.5" build, red on IO22. The 3.5"
  here turned out to be one: red lit with GPIO 22 alone held low (2026-11-03).

## "Bruce CYD 2432S028" kits on AliExpress

- Asked 2026-11-04: a listing "ESP32 Bruce CYD 2432S028 ... NFC PN532 GNSS ATGM336H". It reads as the
  plain 2.8" CYD sold for the Bruce firmware, with add-on modules: the 2.8" CYD build, nothing to build.
  Not run on one here, and the listing does not say R (resistive) or C (capacitive): the build is for R.
- Bruce's own setup (boards/CYD-2432S028) has the PN532 on I2C 27/22, which the radar leaves alone, and
  the GPS on TX/RX, GPIO 1 and 3: the UART of the USB port. A GPS plugged in there talks over the
  flashing and over step 2, so it comes off for both. The radar uses neither module.

## A bigger screen on an ESP32-S3: the Guition built, the ILI9488 built 2026-12-12 as `ili9488s3`

- Asked 2026-11-04 in the group: can it run on an ESP32-S3 with a larger TFT? Named: "ILI9488 TFT's or a
  Guition ESP32-S3 JC8048W550", and "it works great, just needs a bigger display size option". Which
  one the asker owns, and whether they would test, is not known yet.
- ILI9488, 480x320: the 3.5" CYD's picture size, so the screens are drawn already. The asker has one
  wired to an ESP32-S3 and will rewire it if we want other pins. From their drawing, a small picture,
  so not sure of every digit: 3.3V, GND, CS 10, RST 15, D/C 9, SDI 11, SCK 12, BL 8; XPT2046 touch TCK 14,
  TCS 18, TDI 17, TDO 47; SDO and PEN not connected; the SD card's wires go off the picture.
- Built 2026-12-12 as `ili9488s3` in the 0.18 beta, on the pins above, not run on one yet. New in the
  firmware for it: 18-bit pixels over SPI (3 bytes a pixel, not 2), the screen's reset on a GPIO, the
  XPT2046 with no pen interrupt pin. Its S3 settings are the other LCD S3s' (4 MB layout, octal PSRAM if
  there is any). Still to learn: the digits confirmed, which S3 board (flash, PSRAM), 3.5" or 4.0",
  whether they would test.
- Guition JC8048W550, 5", 800x480: built 2026-11-05, experimental, not run on one yet. ESP32-S3 N16R8,
  ST7262, CH340. The same code as the CrowPanel Advance 5.0 below, the pins from one source so far,
  JC8048W550C.json in rzeldent/platformio-espressif32-sunton, the same as its ESP32-8048S050C: HSYNC 39,
  VSYNC 41, DE 40, PCLK 42 at 16 MHz, porches 8, pulse 4, back 8 both ways; data lines lowest first 8 3
  46 9 1, 5 6 7 15 16 4, 45 48 47 21 14; backlight 2; GT911 on I2C SDA 19, SCL 20, reset 38, INT 18.
  That file names the low five red, ESPHome's page for the plain CrowPanel 5.0 has those same pins blue;
  the bus's low five are blue, so they go in as listed, with BGR behind BOOT in case. SDA and SCL are the
  S3's own USB pins, so the console stays off that USB here. Missing: a second source. One manual
  lists a version without touch.

## Guition 4.3": asked 2026-11-07; ESP32-4827S043 named 2026-11-08, its C built 2026-11-09

- Asked: will one of the binaries work with the older Guition 4.3" ESP32 modules? No 4.3" build exists.
- An 800x480 RGB one (Sunton ESP32-8048S043 and its kin) may take the JC8048W550 build, not tried and its
  pins not checked. The 480x272 JC4827W543 (QSPI NV3041A) needs a new build (it has one since 2026-12-21, below). Missing: the exact model.
- Asked 2026-11-08, maybe the same person: "my display is not one you have firmware for... The display
  is an ESP32-4827S043". Tried a couple of builds: no picture; the 5" one shows a picture that "spills
  over", as an 800x480 frame on a 480x272 glass would.
- The ESP32-4827S043: ESP32-S3, 4.3" 480x272 on the RGB bus, so lcd_rgb.c as on the 5" boards with its
  own pins and timing. Sold as C (capacitive, GT911), R (resistive, XPT2046) and N (no touch). New for
  the firmware: 272 rows, fewer than the 3.5" layout's 320, so the pages go smaller, not bigger as on
  the 5". Pins not looked up yet. Missing: which letter, flash and PSRAM, whether they would test.
- Answered 2026-11-09: no letter printed on the board, but it is a touch screen, so C or R. Would test a
  build. Has two: one ran openHASP before, the other is untouched. Asked for a photo of the back (touch
  chip, module label). Missing: C or R, flash and PSRAM.
- Then: "I believe the version I have is a capacitive type", not 100% sure.
- BUILT 2026-11-09 for the C, experimental, not run on one: esp4827s043, RADAR_DISPLAY 13. Pins and
  timing from rzeldent/platformio-espressif32-sunton esp32-4827S043C.json: the data, sync and touch
  pins are the JC8048W550's, which is why that build showed a picture on this board; 8 MHz, HSYNC
  4/43/8 and VSYNC 4/12/8 (pulse, back, front). That file also says N16R8, and the 5" build (octal
  PSRAM, frame in it) did show its picture here, so the S3 RGB settings stay as they are. A layout of
  its own at 480x272, one to one: every size switch in core/ asks GFX_H >= 320, so it takes the 2.8"'s
  letters and rows with a wider panel (PC preview shots/esp4827s043, all pages fit). Bounce buffers of 8
  rows: 272 does not divide by the 5"'s 10, and esp_lcd refuses a frame that does not.
- To learn from the owner: a picture at all; colours (BOOT swaps RGB and BGR); the touch alignment
  and taps landing; shake while the map loads. If touch is dead it may be the R: then the XPT2046 on
  its own SPI is the next build.

## Guition JC4827W543 4.3": built 2026-12-21 as `jc4827w543` in the 0.19 beta, run on a C

- One family: C capacitive, R resistive, N no touch. An owner took theirs for an R; its XPT2046 never answered and a
  GT911 did, so the build asks for the GT911 first and then takes the XPT2046. ESP32-S3-WROOM-1 N4R8, 480x272 IPS, NV3041A on QSPI, an SD slot, an NS4168 speaker amplifier. The
  versions are sold under one label: one owner of an R found the C's firmware gave a picture and no touch.
- Pins: screen SCLK 47, D0 21, D1 48, D2 40, D3 39, CS 45, backlight 1, no reset. The C's GT911 SDA 8, SCL 4,
  reset 38, INT 3. The R's XPT2046 SCLK 12, MOSI 11, MISO 13,
  CS 38, pen 3. SD CS 10 on the touch's wires.
- Sources: the maker's demos (github.com/profi-max/JC4827W543_4.3inch_ESP32S3_board), and calint/JC4827W543R,
  geeksville/touchy-pad (its jc4827w543r) and clackups/draftling (the C). They agree on every pin.
- Built with: a driver of its own, `lcd_nv3041a.c`, with Arduino_GFX's start-up values; inversion off, on behind BOOT (the maker's
  demos and calint have it on, and that was a negative on the C run here); 32 MHz, as touchy-pad saw wrong pixels from 40 up; the 2.8" CYD's bit-banged touch; the
  ESP32-4827S043C's layout; the S3 LCD sdkconfig, whose 4 MB layout is this board's whole flash.
- Not driven: the amplifier, the SD slot (its chip select is held up).
- Run on a C 2026-12-21: the picture steady, the right way up with the USB on the left, 8 fps on the desktop, 86 KB of RAM free, the
  touch right after the five crosses.
- The colours right with the inversion off, the WiFi and live planes. To learn: anything at all from an R.

## Elecrow CrowPanel Advance 5.0": built 2026-11-05, experimental, runs on a viewer's V1.3

- Asked 2026-11-05: "Any chance for a 5" board like an elecrow advanced 5"?" The second ask for 800x480,
  after the Guition above. Whether the asker has one, and would test, is not known yet.
- Elecrow's name: CrowPanel Advance 5.0-HMI ESP32 AI Display, DIS02050A. Not the plain CrowPanel 5.0
  (DIS07050H): that one is `crow50`, built from the pins a P2000 firmware already runs.
- ESP32-S3-WROOM-1 N16R8 (16 MB flash, 8 MB octal PSRAM), 800x480 IPS on a 16-bit RGB bus, ST7262, GT911
  capacitive touch at 0x5D, USB-C through a CH340K to UART0. BOOT is GPIO 0.
- Pins from Elecrow's repository
  (github.com/Elecrow-RD/CrowPanel-Advance-5-HMI-ESP32-S3-AI-Powered-IPS-Touch-Screen-800x480), its
  LovyanGFX setups for V1.0 and V1.2, the same but for the clock. Blue 21 47 48 45 38, green 9 10 11 12
  13 14, red 7 17 18 3 46, DE 42, VSYNC 41, HSYNC 40, PCLK 39. Porches 8, pulse 4, back 8 both ways, the
  clock idle high. 21 MHz on V1.0, 16 MHz in the V1.2 and V1.3 examples, Arduino and IDF. Touch on I2C
  SDA 15, SCL 16, polled; its INT net is on GPIO 1. The V1.3 folder's hardware guide agrees and says a
  model compiled it, so the code is the source here, not the guide.
- The backlight and the touch's reset are not on the S3's pins, and it goes by board version, printed
  on the board. V1.0: a PCA9557. V1.1: an STC8H1K28 at 0x30 on the same I2C, 0x05 off to 0x10 brightest,
  and 0x10 must go first. V1.2 and V1.3: the same chip, 0 brightest to 245 off. A guess to try: 0x10
  lights both V1.1 and V1.2 on. When 0x30 or 0x5D does not answer, Elecrow's examples send 250 to 0x30,
  hold GPIO 1 low for 120 ms, let it go and wait 100 ms.
- Built with: firmware/main/lcd_rgb.c, a frame of 768,000 bytes in PSRAM with bounce buffers as in
  Elecrow's IDF example, 16 MHz, RGB and BGR behind BOOT. V1.0 is told by its PCA9557 answering at 0x18;
  from V1.1 the chip at 0x30 gets 0x19 and 250 to wake the touch when it is silent, five times at most,
  and 0x10 for the light, so there is no dimming. Elecrow's demos wait for ever, this goes on and says
  so in the log.
- The screens: the 3.5"'s layout half as big again (config.h GFX_SCALED, layout 534x320, glass 800x480).
  core/gfx.c turns the layout's numbers into the glass's pixels, the disc and the map are drawn in the
  glass's own, the fonts are baked half as big again (core/font_glass_*.c). tools/preview takes it:
  BUILD.BAT crowadv50.
- Doubt: on this bus the picture is read from PSRAM all the time, so WiFi and flash writes (the map's
  tiles, the settings) can shake it. Whether they do here shows only on a real board. Elecrow's IDF
  example runs PSRAM at 80 MHz; the repository also carries an Arduino build with it at 120.
- No board here, and nothing here has this bus: the picture was seen in tools/preview, the driver only
  compiled. Once it runs, the other 800x480 boards below are mostly pins.
- Speed is a guess too: a frame has 2.5 times the pixels of the 3.5"'s. The second core draws in the radar
  look only, as on the 3.5"; the maps may want it too.
- Not driven: the speaker, the microphone and the SD card (GPIO 4 5 6 19 20, shared, picked by a switch
  on the board), the buzzer, the RTC, the wireless socket.
- The asker has one and sent a photo of its back, 2026-11-05: SKU DIS02050A, V1.3, the newest version, one
  USB-C marked USB-5V-IN. Its silkscreen agrees with the build: I2C on 15 and 16 (the RTC at 0x51 on
  them), UART0 on 43 and 44. The switch S1 S0 picks the microphone, speaker, wireless or SD card only.
- First run on it, 2026-11-05: the picture and the touch work, 3 fps and 280 ms a frame on the radar
  (disc 151, panel 39, packing into the frame 52), 14 fps on SET. The second core never started: no
  room in the RAM for its strip. Opening the WiFi page restarted the board: the event task's stack ran
  into the event queue's lock (firmware/main/net.c says how). That scan also found 0 networks, reason
  not known; the build after it logs a failed scan and the free RAM, and keeps the WiFi's buffers in
  the PSRAM.
- To learn from the asker: does the list of networks come now, does it join, are the colours right, does
  the picture shake while the map loads.
- 2026-11-29: an owner runs 0.16 on an IDEAQUX 5" ESP32 Display 800x480, which they say is the same as
  the Elecrow; which build they flashed is not known yet. They found the sweep much jerkier than on the
  2.8", even with no planes. The cause is the whole 800x480 picture drawn again for every frame. The
  0.17 beta gives both 5" CrowPanel builds the moving layer of the Waveshare 7" boards (firmware/
  CMakeLists.txt RADAR_RGB_LAYER), experimental. To learn: which build, does the picture come up, how
  smooth, the 10 s log's panel Hz and late rows.

## M5Stack Tab5: built 2026-11-08, experimental, runs on its author's

- Not asked for: Paris Pitts brought it in, pull request #7, and runs it on a Tab5 with the ST7121
  panel (board V1.0): the WiFi, planes, the map and the touch.
- ESP32-P4 (16 MB flash, 32 MB PSRAM), 720x1280 IPS on MIPI-DSI, the WiFi on an ESP32-C6 over SDIO with
  ESP-Hosted. Espressif's board package (espressif/m5stack_tab5) tells the three panels apart at power
  on: ILI9881C with a GT911, ST7123, ST7121 with its own touch. The other two not seen.
- No BOOT reaches the P4; the console is the chip's own USB. The fonts are the 5" boards' 3/2 ones, a 9/4
  bake is to come.
- To learn from anyone with one: which panel it has, does the flash from the site go through, does the
  WiFi join.

## Elecrow CrowPanel 7": asked 2026-11-09, built 2026-11-10 (crow70, 0.11), not run yet

- Asked in the group: "ELECROW CrowPanel 7" ESP32 Display Touchscreen 800x480 ... ESP32-S3 240MHz,
  800x480 IPS Touchscreen", would it be suitable. The asker has one.
- Elecrow sells two 7" boards, and a shop title does not tell them apart. The plain CrowPanel 7.0:
  ESP32-S3-WROOM-1 N4R8, a TN panel by Elecrow's spec (many shops call it IPS), its pins on the S3. The
  CrowPanel Advance 7.0: N16R8, IPS, SC7277, a swappable radio socket; likely a chip for the backlight
  as on the Advance 5.0, not checked.
- 800x480, so the 5" boards' layout as it is; a new build for the pins and the clocks. 4 MB of flash is
  enough: the S3 RGB builds use partitions.csv. Missing: which one (the back: SKU, version), would they test.
- The asker's photo of the back, 2026-11-09: "ESP32 Display-7 inch, SKU:DIS08070H", V3.0, so the plain
  7.0, not the Advance. The backlight on GPIO 2 by Elecrow's wiki. On V3.0 a PCA9557 at 0x18 holds the
  GT911's reset and INT, as on the Advance 5.0 V1.0 (lcd_rgb.c has that code); an ESPHome draft says
  driving it broke the touch there, Elecrow's own examples do drive it. I2C on 19 and 20, the S3's USB
  pins, as on the Guition. RGB pins and clocks: from Elecrow's 7.0 examples and a second source.
- 2026-11-10 the asker flashed the CrowPanel Advance 5" build on it: the WiFi set up and the planes on
  the site, the screen dark. As expected: other pins for the screen and the backlight. They will test
  a build of its own.
- The build, crow70: the pins from Elecrow's V3.0 examples (crowpanel-esp32-7.0.ino, Course/LVGL_Arduino7.0)
  and its V3.0 hardware guide; ESPHome's setups have the same sync pins. Rows and frames 48/40/40 and
  31/13/1 in both examples, the clock 15 MHz in one and 24 in the other, 16 here. The PCA9557 is left
  alone unless the touch is silent, then the touch's reset as Elecrow does it. GPIO 0 is the panel's
  clock and BOOT: no button read.

## ESP32-2432S032, the 3.2" CYD: asked 2026-11-25, built the same day as `esp2432s032` (0.17 beta), not run on one yet

- Asked under a post, with two photos: the board's back with the marking ESP32-2432S032 and a CYD
  logo, USB-C. They flashed the 3.5" CYD build on it and got a garbled, flickering screen, and asked
  for the right build. They did not say C, R or N.
- 2026-11-26 they answered "32R", and sent the seller's box: its label says "ESP32 3.2-inch capacitive
  touch display board Wi-Fi + BLE, LVGL", that is a C. One of the two is wrong; the build asks for the
  GT911 first and falls back to the XPT2046, so it runs either way, and which one answered settles it.
  The box's leaflet points to the maker's downloads, pan.jczn1688.com (Sunton's): the second source for
  the pins, read the same day, below.
- The 3.5" CYD's pins exactly, another screen. From the raw board JSONs of
  github.com/rzeldent/platformio-espressif32-sunton (esp32-2432S032C, R and N, read 2026-11-25 beside
  esp32-3248S035R): the screen on SPI MOSI 13, MISO 12, SCLK 14, CS 15, DC 2, no reset, backlight 27.
  R: an XPT2046 on the screen's bus, CS 33, pen interrupt 36. C: a GT911 at 0x5D on SDA 33, SCL 32,
  reset 25, interrupt 21. N: no touch. RGB LED 4, 16, 17, speaker 26, light sensor 34, SD card on 5,
  23, 18, 19. The 3.5" build has these pins, and already asks for a GT911 first and falls back to the
  XPT2046 (TOUCH_GT911_TOO).
- The screen is an ST7789 240x320 IPS, RGB, where the 3.5" has an ST7796 480x320, BGR. So the 3.5" build
  sends it start-up commands it half knows and a picture twice its size: garbled [reasoned]. No harm to
  the board: the same pins, used the same way.
- rzeldent drives this ST7789 in SPI mode 3 at 24 MHz, the radar's ST7789 boards run mode 0 at 40.
- The build (board.h DISPLAY_2432S032_320x240 = 20) is pins only, with chips the firmware has: the
  ST7789 as on the CrowPanel Advance 2.8 (IPS, LCD_INVERT 1), RGB first and BGR behind BOOT, MADCTL 0xA0,
  40 MHz; the 2.8" CYD's picture size and memory (320x240, strips of 24, the second core on half of each,
  no PSRAM); the 3.5"'s pins and touch. Built here with ESP-IDF 5.5 on 2026-11-25, 1.2 MB, 41% of the app
  partition free.
- 2026-11-26, the second source: the maker's downloads (pan.jczn1688.com, "ESP32 module",
  3.2inch_ESP32-2432S032.zip, 119 MB, read in the browser by its table of contents, nothing kept). Its
  schematics (ESP32-2432S032-MCU and -LCM V1.0) give every pin above: the screen on 13, 12 (through 0
  ohm), 14, 15, DC 2, its reset the ESP32's EN, the backlight through an AO3402 MOSFET on 27 (high is on,
  10K pull-down). XPT2046 on 14, 33 (CS), 13, 12, pen IRQ 36 with a 10K pull-up. GT911's six-pin FPC:
  SDA 33, SCL 32 (4.7K pull-ups), reset 25, INT 21 through 0 ohm; 21 also goes to the 4-pin CN1 with a
  10K pull-up (with 22), so the GT911 may wake at 0x14: touch.c asks both. RGB LED 17, 4, 16 to 3.3 V
  through 1K (low is lit). Speaker 26 through an FM8002A, light sensor 34, SD 5, 23, 18, 19, BOOT 0, a
  lithium battery connector with a charger, a DHT11 socket, P3 with 21, 22, 35. The spec sheet: ST7789,
  240x320, IPS, 64.8 x 48.6 mm shown (square pixels), sold as N, R, C. The demos: Arduino_GFX's
  ST7789 with IPS, rotation 3 (MADCTL MY|MV, RGB: 0xA0, the build's guess) and SPI mode 3 on an ESP32,
  at 80 MHz; one TFT_eSPI User_Setup.h says BGR at 80 MHz, but its header is copied from an ILI9341 file.
  So the build now runs the screen's bus in mode 3 (board.h LCD_SPI_MODE, lcd_spi.c, 0 on every other
  board) and keeps RGB first.
- To learn from a tester: colours (RGB or BGR, inversion), which landscape is upright, C or R, whether
  40 MHz is clean.

## Freenove FNK0104N 3.5": asked 2026-11-26 (issue #16), written by the asker, in the 0.17 beta as `fnk0104n`

- Asked in issue #16 with Freenove's page; the asker offered to test. ESP32-S3R8, ST77922 320x480 on
  QSPI, the screen chip's own touch, a WS2812, USB-C on the S3's own USB.
- 2026-11-29: the asker wrote it themselves and opened pull request #17 against main with a photo of it
  running: picture, colours and touch right at 40 MHz. Its number 20 is the 3.2" CYD's on the 0.17 branch,
  so it went into 0.17 as 21, the code as written, with the site's registration added.
- 2026-11-29 the asker agreed in the pull request ("by all means include the code as you see fit") and
  asked to be named LazyManJoe. To learn: does the site's beta build behave as their own did; 80 MHz, as
  Freenove run it.

## LCDWIKI ES3C35P 3.5": asked 2026-12-03, the FNK0104N's pins, nothing to build

- Asked in a message, with photos of the board and its box: is there anything that works on it? Their own
  code put nothing on the screen, though the serial log said the writes went through. The box:
  ESP32-S3_3.5inch, ST77922, IPS, 320x480, CTP, SKU ES3C35P.
- LCDWIKI's page (https://www.lcdwiki.com/3.5inch_ESP32-S3_Display): ESP32-S3 N16R8 (16 MB flash, 8 MB
  octal PSRAM), ST77922 320x480 IPS on QSPI, touch built into the screen on I2C, USB-C on the S3's own USB.
  ES3C35P comes with a speaker, ES3C35P-NS without.
- Its pin table is the `fnk0104n` build's, every pin: QSPI CS 10, SCLK 12, D0 11, D1 13, D2 14, D3 9, the
  screen's reset on EN, backlight 41 (high = lit); touch I2C SDA 38, SCL 39, reset 48, INT 47; the RGB LED
  with its own IC on 40; BOOT 0. So the 0.17 beta's `fnk0104n` should run it as it is (docs, not run on
  one). The touch chip's I2C address is not on the page: the build asks 0x55, the ST77922's own.
- Not driven by that build: the amplifier's enable on 1 (low = on), the I2S audio (17, 18, 15, 21, 16),
  the SD card on SDIO (5, 4, 6, 7, 2, 3), the battery on 8, the extra pins 45 and 46.
- Why their own code shows nothing, reasoned: the ST77922 has no DC pin, every command goes as a QSPI
  write (0x02, the register as a 24-bit address), so a setup for a 4-wire SPI panel prints success and the
  glass stays dark; the backlight on 41 must be driven high; the reset is EN, no pin for it.
- 2026-12-03, the asker: the `fnk0104n` beta works on it. Colours and touch not yet reported.

## ESP32-2424S012C 1.28": built and tested 2026-12-04 as `2424s012c` on 0.18

- ESP32-C3-MINI-1U, 4 MB flash, GC9A01 240x240 round IPS display, CST816-family capacitive touch.
- Display: SPI, SCLK GPIO 6, MOSI GPIO 7, CS GPIO 10, DC GPIO 2, no MISO, reset tied to EN.
  Backlight GPIO 3, active high. SPI at 40 MHz.
- Touch: I2C, SDA GPIO 4, SCL GPIO 5, interrupt GPIO 0, reset GPIO 1, address 0x15.
  BOOT button GPIO 9.
- Build name `2424s012c`, display number 22, ESP32-C3 target. Uses a board-specific 4 MB flash
  configuration.
- Built successfully with ESP-IDF 5.5.6. Tested on real hardware: display, touch, startup calibration,
  Wi-Fi configuration and live aircraft data all working. Around 28-29 fps reported during operation.
- Port and hardware testing by johntheweegie.

## Wireless-Tag WT32S3-28S PRO (ZX2D80CE02S-V10, sold as AITRIP 2.8" ESP32-S3): asked 2026-12-11 (issue #26), built 2026-12-12 as `wt32s3`, not run on one yet

- Asked in issue #26, with the pins from the maker's datasheet.
- ESP32-S3-WROOM-1-N8R2 (8 MB flash, 2 MB quad PSRAM), ST7789 240x320 IPS on an 8-bit 8080 parallel bus,
  FT6336U (the FT5x06 family) capacitive touch on I2C at 0x38.
- Screen: D0 to D7 on 16, 40, 15, 7, 41, 42, 2, 1; WR 17, DC 18, no RD, CS tied low on the board, reset 3
  (the touch's reset too), backlight 47 (high = lit).
- Touch: SDA 8, SCL 9, INT 48, its reset the screen's on 3.
- Built 2026-12-12 in the 0.18 beta: lcd_spi.c drives the screen on esp_lcd's i80 bus, the same commands
  and strips as on SPI. The touch chip is the ES3C28P's. One reset for both: the screen starts first, the
  touch is asked after. Its own sdkconfig file puts the PSRAM on four lines.
- Missing: a second source for the pins, and someone with one to test the build.

## An ESP32 board with a 1.9" screen, HW-656 V0.0.1 on its back: shown 2026-12-12, built the same day as `hw656`, not run on one yet

- Shown in a short video sent privately: the board on a cable beside the site, its screen dark.
- An ESP32 module (a WROOM-32 by its shape, no PSRAM seen, flash size not known), a 1.9" 170x320 IPS
  screen on SPI, an ST7789 by its size and pins, no touch. EN and BOOT buttons, USB-C with a 16-pin
  USB serial chip, a battery socket with a charger, a red and a blue LED.
- Screen pins, printed by its connector on the board: RST 4, SDA (MOSI) 23, SCL 18, CS 15, DC 2. The
  backlight goes through a transistor, on GPIO 32 by a forum sketch for a board with the same pins
  (forum.arduino.cc/t/esp32-development-board-1-9in/1405296); not seen on this one.
- The page in the video says a 2.8" CYD build with no WiFi is on the cable: likely the CYD's build
  flashed onto it. That build drives its screen on other pins, so the glass stays dark.
- Built 2026-12-12 in the 0.18 beta: a layout for 320x170, smaller than any the radar had (the weather's
  panel without buttons on a glass this short), BOOT alone as on the RPi LCD, the 170 rows 35 in, in the
  chip's 240, the backlight on 32. A twin of its size on the site.
- Missing: the backlight pin confirmed, the flash size, and whether the asker wants the radar on it.

## Waveshare ESP32-S3-Touch-LCD-1.28: built 2026-12-17 as `wave128` in the 0.18.5 beta, not run on one yet

- Looked up for the bench here: a round 1.28" on an ESP32-S3, sold in the EU. Two boards under one
  name, without touch (ESP32-S3-LCD-1.28) and with it (ESP32-S3-Touch-LCD-1.28); the -B of each is the
  same board in a metal case. The one with touch is built.
- Both: ESP32-S3R2 (2 MB of PSRAM on four lines, in the chip), 16 MB flash, a GC9A01A 240x240 round IPS
  on SPI, a QMI8658 6-axis IMU, a Li-ion charger with the battery's voltage on GPIO 1 (200K over 100K),
  BOOT on GPIO 0, and a CH343P USB serial chip on UART0 (TX 43, RX 44): the site and the flashing work
  as on the CYDs.
- ESP32-S3-LCD-1.28, no touch: screen DC 8, CS 9, SCLK 10, MOSI 11, reset 12, backlight 40. The IMU on
  I2C SDA 6, SCL 7, its interrupts on 47 and 48. Two 2x10 1.27 mm headers bring out 32 GPIOs.
- ESP32-S3-Touch-LCD-1.28: screen DC 8, CS 9, SCLK 10, MOSI 11, MISO 12, reset 14, backlight 2. A CST816S
  touch and the IMU on one I2C, SDA 6, SCL 7; the touch's interrupt 5, its reset 13; the IMU's
  interrupts 4 and 3. Waveshare's table gives 4 and 5 a second use too, two MOSFET lines to the battery
  holder for a motor or the like.
- Sources: Waveshare's pages (docs.waveshare.com/ESP32-S3-LCD-1.28 and /ESP32-S3-Touch-LCD-1.28) and
  NuttX's page for both (nuttx.apache.org, boards esp32s3-ws-lcd128), which reads the schematics. For the
  touch board also Zephyr's board file (zephyrproject-rtos/zephyr, boards/waveshare/esp32s3_touch_lcd_1_28):
  the same pins, the backlight by PWM with high lit, the touch at 0x15 with its reset on 13, the screen's
  colours inverted. They agree on every pin. NuttX warns that the plain board's pinout picture numbers
  one header the wrong way round; its signal names are right.
- Built with the `2424s012c`'s chips: the GC9A01 with its start-up and inversion, MADCTL 0x68 as on both
  round boards, strips of 16 rows, the CST816 asked at 0x15 every frame (its INT on 5 is not used). New
  for it: the touch's reset on 13 pulled at the start, as Waveshare's and Zephyr's drivers do (board.h
  `CST816_RESET`, off for the other boards); the screen's reset on 14 (`LCD_HW_RESET`, as `ili9488s3`);
  the light by PWM on 2. SPI at 40 MHz: SCLK 10 is not the S3's own SPI pin, so it goes through the GPIO
  matrix. The S3 LCD sdkconfig with the PSRAM on four lines: `sdkconfig.defaults.wt32s3` is now
  `sdkconfig.defaults.s3quad`, for both. It has the round desk, as the other round boards.
- Not driven: the QMI8658, the battery's voltage, the MOSFET lines.
- The plain board is not built. Its screen's reset is on 12 and its light on 40, and with BOOT alone it
  would be the first round build without touch: no desk, BOOT steps through the planes and held turns the
  range, as on the RPi LCD and the HW-656. The touch build on it most likely shows nothing, and drives only
  free header pins there (2, 13, 14).
- To learn from the first one run: a picture and light; the colours (a negative is the inversion); which
  way is up against the USB (SET's upside down turns it over, a quarter turn would be another MADCTL); the
  touch ("CST816 at 0x15" in the log at start) and the 5 crosses; no stripes at 40 MHz.

## Others on sale, nobody asked yet

Looked up 2026-11-03 to see what else people build things like this on. Pins are in the board JSONs
of github.com/rzeldent/platformio-espressif32-sunton, in Bruce's boards/ and the makers' wikis;
check each against a second source before a build. From the easiest port to the hardest:

- Pins only, chips the firmware knows: Guition JC2432W328C (the capacitive 2.8" CYD, ESP32, ST7789 or
  ILI9341 by batch, CST816/CST820 at 0x15 on SDA 33 SCL 32, backlight 27, looks the most common now);
  ESP32-2432S024 C/R/N (2.4", ILI9341, CST820 or XPT2046); ESP32-2432S032 C/R/N (3.2", ST7789, GT911 or
  XPT2046; asked 2026-11-25, above); Elecrow CrowPanel 2.8 and 2.4 ESP32 HMI, the plain ones (ILI9341V, XPT2046 on the LCD
  bus, CS 33); the CrowPanel Advance 2.4 (S3, Elecrow's examples are shared with the 2.8's);
  WT32-SC01 (3.5"
  ST7796, FT6336, ESP32 with PSRAM); LilyGO T-Deck (S3, ST7789 320x240, keyboard).
- A new touch chip, a power chip or an IO expander in the way: Waveshare ESP32-S3-Touch-LCD-2.8
  (CST328), Waveshare ESP32-C5-Touch-LCD-2.8 (CST3530, reset and backlight on a CH32V003), M5Stack
  Core2 (AXP192), CoreS3 (AXP2101, AW9523; built as `cores3` in the 0.19 beta and run on a CoreS3 SE), Waveshare ESP32-S3-Touch-LCD-3.5 (TCA9554, AXP2101),
  Elecrow CrowPanel 3.5 (ILI9488 takes 18-bit pixels over SPI).
- Another bus, esp_lcd has it: LilyGO T-Display S3 (8-bit parallel, 170x320, very common),
  ESP32-2432S022C (8-bit parallel), Guition JC3248W535 (3.5" QSPI AXS15231B, cheap and common, some
  batches ignore the window commands: whole frames from PSRAM), JC4827W543 (QSPI NV3041A).
- RGB parallel 800x480 from PSRAM: Sunton ESP32-8048S043/050/070, JC8048W550C. 480x272: ESP32-4827S043
  (its C built 2026-11-09, above).
