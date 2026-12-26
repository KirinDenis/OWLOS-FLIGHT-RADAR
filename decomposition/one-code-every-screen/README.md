# One code, every screen

The same small program builds for five boards with five kinds of screen: a round one on an ESP32-C3, the 2.8" and the
3.5" CYDs on a classic ESP32, a 5" panel on the RGB bus of an ESP32-S3, and e-paper on another S3. The picture is a
plain test card. What this folder shows is the build: a board is one line in `boards.txt`, and from that line come the
chip, the screen's size and shape, the one file that drives the screen, the pins and the settings. The drawing code
does not know which board it is on.

![The card on the 5" board's screen, from the PC](pictures/crowadv5.png)

Flight Radar builds nineteen boards this way. Here it is small enough to read in an evening: five boards, three driver
files, one card.

The skills that explain it: [esp32-boards](../../skills/esp32-boards/SKILL.md), "How a board is described", and its
[board-code.md](../../skills/esp32-boards/references/board-code.md) for the screen start-ups and the backlights behind other
chips; [esp32-lcd-touch](../../skills/esp32-lcd-touch/SKILL.md) for the three buses, its
[bus-spi-strips.md](../../skills/esp32-lcd-touch/references/bus-spi-strips.md) and
[bus-rgb.md](../../skills/esp32-lcd-touch/references/bus-rgb.md).

Cut from OWLOS Flight Radar 0.19 (beta): `firmware/main/lcd_spi.c` (by way of
[gfx-three-targets](../gfx-three-targets/README.md)), `lcd_rgb.c`, `epd.c`, `display.h` and the board blocks of
`board.h`, and `core/paper.h` for the four grey codes. The renderer, the 3x5 font, the I2C bus and the PC's PNG writer
are copied as they are from gfx-three-targets. MIT licence.

## What is in here

```
boards.txt          the boards, one a line: every build reads it
core/               no hardware: the renderer (gfx), the 3x5 font (micro), the test card (card), the four greys (paper)
desktop/            the PC: the card at every board's size, its shots as PNG, its checks ok or FAIL
esp32/              the board: one ESP-IDF project for all five
  CMakeLists.txt    reads the board's line, sets the chip, the definitions and the settings
  main/board.h      one block of pins a board
  main/display.h    the one face every screen driver has
  main/lcd_spi.c    a screen with commands on SPI: the round one, both CYDs
  main/lcd_rgb.c    a screen on the S3's RGB bus: the 5"
  main/epd.c        e-paper
  main/main.c       the same loop for every board
  sdkconfig.defaults*   for every board, then for each chip
  boards/           a board's own settings, where it has any
pictures/           the card as the PC draws it, for this page
```

## One line a board

```
round     esp32c3  240  240  round  lcd_spi  CROWPANEL 1.28 ROUND
cyd28     esp32    320  240  rect   lcd_spi  CYD 2.8
cyd35     esp32    480  320  rect   lcd_spi  CYD 3.5
crowadv5  esp32s3  800  480  rect   lcd_rgb  CROWPANEL ADVANCE 5
epaper42  esp32s3  400  300  paper  epd      CROWPANEL E-PAPER 4.2
```

The name, the chip, the screen's width and height, its shape, the file that drives it, and the rest of the line what
the card calls it. Every build reads this file: `esp32/CMakeLists.txt` for the board being built, `esp32\BUILD.BAT all`
and `esp32/build.sh all` for the list of boards, `desktop\BUILD.BAT` and `desktop/build.sh` to build the PC once
for each.

What `esp32/CMakeLists.txt` does with the line, all before `project()`:

- The chip becomes `IDF_TARGET`. Each board builds in a folder of its own, `esp32\build\<name>`, with its own
  `sdkconfig` there, so two chips never share one.
- The size and the shape become `GFX_W`, `GFX_H`, `GFX_ROUND` and `GFX_PAPER`, compile definitions for every file of
  the build, `core/` too. Not a header: a size that one file knows and another does not draws into the wrong rows.
- The name becomes `BOARD_CYD28=1` (and so on), which picks the board's block of pins in `main/board.h`.
- The driver names `main/<driver>.c`, and `main/CMakeLists.txt` builds that one file and no other screen code. The
  name goes there as a build property: ESP-IDF reads a component's CMakeLists.txt twice, the first time in a pass that
  sees the build's properties and none of the top file's variables.
- The settings: `sdkconfig.defaults` for every board, then `sdkconfig.defaults.<chip>`, which ESP-IDF reads after it by
  itself, then `boards/<name>.defaults` where the board has one. Only the 5" has one: its PSRAM and its RGB bus.

## The one face of every screen

`main/display.h`, seven calls. `main.c` draws a frame in strips of rows and hands each strip over; what a driver does
with it is the whole difference between the buses:

- `lcd_spi.c`, a screen with its own memory behind SPI (ILI9341, ST7789, ST7796, GC9A01): the strip is turned into
  RGB565 and sent by DMA while the next one is drawn. The first strip of a frame sets the window and starts with RAMWR
  (`2C`), the rest go on with RAMWRC (`3C`).
- `lcd_rgb.c`, a screen with no memory and no commands on the S3's 16-bit RGB bus: the chip reads a whole frame out of
  the PSRAM all the time, and a strip is only written into that frame. 800 x 480 x 2 bytes is 750 KB.
- `epd.c`, e-paper: the strip becomes four greys, 2 bits a pixel, collected into a frame of 30 KB, and
  `disp_frame_end()` prints it in about 3 seconds.

The card's 32-bit strip is the same on all three. So is `main.c`, with one difference it has to know: paper does not
draw frame after frame, it prints once and waits for a key.

## The card

![The card on the round glass, from the PC](pictures/round.png)

Simple on purpose, and every part of it says something about the screen:

- The board's name, its chip and its driver file, the size and shape, the screen start-up in use, the frames a second.
  On paper, how many times it has been printed.
- Eight bars with their letters under them, R G B W C M Y K. A bar over R that shows blue: red and blue are the wrong
  way round. A black bar that shows white: the panel's inversion is wrong.
- Eight grey steps from black to white. On glass the 565 dither shows between them; on paper they come out as the four
  greys the panel can print.
- A frame at the edge, a ring on the round glass, and a mark at the top middle: a picture that is cut, moved or upside
  down shows it.
- A ball that bounces, on glass only: a frame that tears or stalls shows in it.

The layout comes from the screen's size alone, by the golden section: the words take 0.618 of the height, the bars and
the steps the rest, and they share it 0.618 to 0.382 again. On the round glass all of it lies in the square inside the
circle. The text's scale goes with the shorter side: 2 on 240 rows, 3 on 300 and 320, 4 on 480.

![The same card on e-paper, the four greys as they print](pictures/epaper42.png)

## BOOT, and the 2.8" CYD's three screens

The 2.8" CYD is sold under one name with three different screens behind the same pins, and the seller does not say
which. `lcd_spi.c` has a start-up for each (ILI9341 v2, ILI9341 v1, ST7789 v3). For the first 8 seconds after start
the card says so:

![SCREEN WRONG? PRESS BOOT](pictures/cyd28-boot.png)

BOOT starts the screen the next way, the card shows again for 8 seconds, and the board keeps the choice in NVS for
the next start. The words are big and white on dark so that they can be read on a screen that is started the wrong
way, upside down or in the wrong colours. The 5" works the same with its two colour orders, RGB and BGR, since its
sellers name the red and blue pins both ways. The boards with one start-up show no BOOT card.

On paper any key prints the card again, BOOT and the dial and the two keys on its side.

## The PC

Windows with Visual Studio 2022 (C++), or Linux and macOS with any C compiler:

```
desktop\BUILD.BAT              every board in boards.txt
desktop\BUILD.BAT cyd35        one
./desktop/build.sh             the same on Linux and macOS
```

It builds the PC program once for every line of `boards.txt`, with that board's `GFX_W`, `GFX_H`, `GFX_ROUND` and
`GFX_PAPER` and the very `core/` files the board builds, runs it, and writes its shots to `desktop\shots\`. Each check
says ok or FAIL, and one FAIL fails the run:

- the card comes out the same, pixel for pixel, in 24, 16 and 7-row strips and as one: the boards draw in strips of
  their own heights
- every word is on the glass, on the round one inside the circle, and none lies over another
- the same with the BOOT card over the card, on glass
- on paper, the eight steps print black first and white last, none darker than the one before

The PC writes PC where a board writes its screen start-up, and a dash for the frames a second.

## The boards

ESP-IDF 5.5:

```
esp32\BUILD.BAT cyd28          one board, its build in esp32\build\cyd28
esp32\BUILD.BAT cyd28 COM5     built, flashed to COM5, its log shown (Ctrl+] leaves it)
esp32\BUILD.BAT all            every board, one after another, ok or FAIL and the size of each
./esp32/build.sh all           the same on Linux and macOS
```

`all` is what to run after a change: one file of `core/` or one driver changed is five boards to build again. Every 5
seconds the log says the frames a second; e-paper says how long a print took.

## A new board

1. A line in `boards.txt`.
2. A block in `main/board.h`, its pins and its parts, copied from the nearest board.
3. A driver only if it is a new kind of screen. A new screen chip on SPI is a start-up and a profile in `lcd_spi.c`.
4. `boards/<name>.defaults` only if the chip's file does not fit it.
5. `esp32\BUILD.BAT all` and `desktop\BUILD.BAT`: the new board and every other one.

## Where this differs from Flight Radar

- Flight Radar puts every driver file in the build, and each compiles to nothing unless `board.h` picks it: a new board
  touches no list of sources. Here CMake picks the one file, so that the build shows what it chose.
- Flight Radar numbers its boards (`RADAR_DISPLAY`), and its `BUILD.BAT` maps names to numbers. Here the name is all.
- Left out: the touch (in [gfx-three-targets](../gfx-three-targets/README.md)), e-paper's quick print on top of the
  last one, the second core drawing half of each strip, WiFi, and boards 6 to 19.

## How sure this is

- Measured on the PC: every board's card passes every check, 19 checks over the five boards (MSVC 2022, /W3). Not
  run with `build.sh`: there is no gcc or clang on the PC this was made on.
- Built: all five boards with ESP-IDF 5.5, no warnings. The program is 236 KB (e-paper) to 287 KB (the 5"), about
  three quarters of a 1 MB app partition free. Each build's sdkconfig was read back: the chip, the flash size and the
  CPU speed each board's layers ask for, and the PSRAM on the 5" only.
- On boards: this program has not run on one yet. The drivers are Flight Radar's, and there each has run: the round
  CrowPanel, the 3.5" (on an LCDWIKI E32R35T) and the 4.2" e-paper measured on the desk; the 2.8" with its v1 start-up
  measured on an LCDWIKI E32R28T, the v2 and v3 start-ups built; the 5" run by a tester on their V1.3 board, V1.0 to
  V1.2 not seen.
- Reasoned: the cuts. `lcd_rgb.c` lost the touch chip's waking and `epd.c` lost its quick print, and neither touches
  what is left. The 5"'s colour order and the 2.8"'s start-up are the ones Flight Radar starts with.
