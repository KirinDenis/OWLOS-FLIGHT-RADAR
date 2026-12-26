# The tube look

A small graphics library that draws in light, not in colours: one number a pixel, from 0 to 1023, how much light.
Only on its way to the glass does the light become colours, through one of three looks, SCI-FI, EMERALD or AMBER, as
a tube's phosphor gives its own colour to whatever the beam draws. Keys, numbers, a chart and four classic demos are
all drawn that way. The same C runs on the 2.8" CYD, which has no PSRAM, on a PC and in a web page.

![VECTOR in SCI-FI: a tesseract turning, its edges glowing and leaving a trail](pictures/vector-in-sci-fi.png)
![STARS in SCI-FI: the stars rushing out from the middle](pictures/stars-in-sci-fi.png)
![PLASMA in EMERALD: the rings of the plasma's levels](pictures/plasma-in-emerald.png)
![FIRE in AMBER: flames rising from the floor](pictures/fire-in-amber.png)

Why light. The code that draws a key, a word or a flame never names a colour, so one table changes the whole screen.
A glow that fades to the glass's dark fades smoothly, because the table spreads the 1024 steps of light over a 4x4
dither and the panel's 32 steps of red and blue do not band. And a look stays one look: every part of the screen
gets its colours from the same ramp, so nothing can be the wrong blue.

Cut from OWLOS Flight Radar 0.19 (beta), where the 7" board draws its pages so: `core/tube_side.c` (lines, rings,
discs, keys and text in light), `core/tube_ink.h` (the inks), `firmware/main/tube.c` (`make_luts` and the `DIG`
ramps of the three looks), `core/font.h`, `core/font_glass_tiny.c` and `core/font_large.c` (Cascadia Mono, baked by
the radar's `tools/FontBake`). From the first decomposition, [gfx-three-targets](../gfx-three-targets/README.md),
copied, not linked: `core/micro.c` (the 3x5 letters), `desktop/png.c`, and `esp32/main/lcd.c`, `touch.c` and
`align.c` (the CYD's screen, touch and touch alignment). Changed on the way, and why:

- The 7" keeps its tube pages in PSRAM; the CYD has none. Here a part of the screen is drawn in strips of light into
  a 9 KB buffer and packed into the look's colours straight into the DMA buffer, and a part that did not change is not
  drawn at all.
- The screen driver sends a window for each part (`CASET` and `RASET` round the part, then `RAMWR` and `RAMWRC`), not
  strips the width of the screen.
- The touch alignment is drawn in light: its veil is the scene's light divided by four.
- New here: the glow (a phosphor for the demo's window, one byte a pixel), the four demos, the numbers and the chart.

`light.h` here is the picture's light. The radar's own `core/light.h` is another thing, its RGB LED.

The skill that explains it: [esp32-ui-drawing](../../skills/esp32-ui-drawing/SKILL.md), its
[themes-and-palettes.md](../../skills/esp32-ui-drawing/references/themes-and-palettes.md) for the looks,
[data-screens.md](../../skills/esp32-ui-drawing/references/data-screens.md) for the numbers and the chart and
[living-scenes.md](../../skills/esp32-ui-drawing/references/living-scenes.md) for the demos.

## What is in here

```
core/        no hardware, built as it is by all three targets:
  screen.h     the screen and its four parts, laid out by the golden section
  light.c      drawing in light: bars, lines, rings, discs, keys, text, each clipped to the piece being drawn
  look.c       the three looks: a ramp of five colours made into a table of 16 x 1024 RGB565, dithered 4x4
  glow.c       the demo window's phosphor: lines and dots add light, every frame it fades by the afterglow's time
  font.h       the two baked fonts: font_tiny.c (10 px) and font_large.c (26 px, the big figures)
  micro.c      the 3x5 letters, for small figures (Cascadia's dotted zero fills in at 10 px)
  hud.c        the column: the numbers, the chart of the frame time, the keys
  scene.c      the demo and the column together: what a target calls, and which parts changed
demos/       four classic demos, each a file: vector.c, stars.c, plasma.c, fire.c. demo.h is what one is
desktop/     the PC: a fixed session of taps and drags, shots as PNG files, each check ok or FAIL
esp32/       the 2.8" CYD: ESP-IDF, the screen by windows, the touch, its alignment, two cores drawing
web/         the page: the scene in WebAssembly, the pointer as the finger
pictures/    the shots on this page
```

No file is copied between the targets. The PC, the board and the page each build `core/` and `demos/` as they are.

## The screen, by the golden section

```
320 x 240     demo 198 x 240  |  numbers  122 x 57
                              |  chart    122 x 91
                              |  keys     122 x 92
```

The demo takes 0.619 of the width. The column beside it is cut 0.617 and 0.383 down: the numbers and the chart above,
the keys below. The upper piece is cut again, 0.385 and 0.615: the numbers, then the chart. `PHI_OF(v)` in
`screen.h` gives all of them from the screen's size. The keys are 53 x 40 and the `-` and `+` 34 x 40, at least
6 x 7 mm on the 2.8" glass.

- **The numbers:** the frames a second, big, and the milliseconds a frame takes, both of the last half second.
- **The chart:** the time each frame took over the last 10 s, the slowest of each slice, "now" a dot at its right. Its
  top is the next of 20, 50, 100, 200 ms above the slowest frame shown, with room to spare, and says so.
- **The keys:** the demo (a tap, the next one), the look (the next one), and `-` and `+` round the demo's own knob.
  A key acts when the finger lifts on it; a finger that slides off does nothing. A pressed key's lamp burns.

A data screen stands still: the numbers change twice a second, the chart a slice at a time, a key when it is
touched. Only what changed goes to the glass.

## The light and the looks

The inks, in `light.h`: `GROUND` 10 (the glass where nothing is), `QUIET` 90 (a hairline), `FACE` 118 (a key's
face), `DIM` 400 (what says what a number is), `LIT` 690 (a lit key's lamp), `TEXT` 820, `BRIGHT` 1010.

The looks, in `look.c`: five colours along the light at the stops 0, 0.14, 0.42, 0.72 and 1, the 7"'s own. A table
of 16 x 1024 colours is made from a ramp once, when the look changes (32 KB). A pixel's colour is
`col[bayer(x, y)][light]`: no sum, no multiply, one read.

## The demos

- **VECTOR**, its knob **SPIN**: a four-dimensional cube, the tesseract, turning in two planes at once and seen in
  perspective twice, from four dimensions into three and from three onto the glass. Its edges glow, the near ones
  brighter, and leave a trail. A finger turns it.
- **STARS**, **SPEED**: stars rushing out from the middle, each drawn as the streak from where it was. A finger
  steers where they come from.
- **PLASMA**, **FLOW**: four waves added up, the last ringing out from a point that wanders, drawn as a scope would
  draw the levels of a map. It keeps no glow: every pixel is worked out again every frame, from the time alone. A
  finger moves the point.
- **FIRE**, **HEAT**: the old demos' fire. The floor burns in patches that drift; each pixel takes the mean of those
  under it, a hair cooler, so the heat rises in tongues. HEAT is how little it cools. A finger throws sparks.

Each moves in fixed ticks (10 ms, the fire 15 ms) with its own seeded random numbers, so the same session gives the
same pixels on every target.

## What goes to the glass

A frame asks `scene_changed()` which parts to send: the demo's window every frame, the numbers twice a second, the
chart once a slice (10 s in 106 slices), the keys when touched. On the CYD's 40 MHz bus the window is 95 KB, 19 ms a
frame; the whole column would be 59 KB more, 12 ms, and is almost never sent [reasoned].

## The PC

```
desktop\BUILD.BAT         Windows, Visual Studio 2022's C tools
desktop/build.sh          Linux or macOS, cc
```

It runs a fixed session of taps, holds and drags through all four demos and the three looks, writes the shots into
`desktop/shots/`, and checks, each line ok or FAIL:

- the golden section of the layout, and every key at least 6 x 7 mm on the glass;
- each look brighter all the way up, in steps too small to see;
- every part the same drawn in 24-row strips (the CYD's), 12-row halves (its two cores'), 7-row strips (a height
  nothing else uses) and whole;
- every frame, the whole screen drawn again and compared with what was sent: a part that changed without saying so
  shows up;
- the keys: the next demo and look, the knob stopping at 1 and 5, a finger slid off doing nothing, both keys going
  round, a demo chosen again starting with its own knob;
- 25 ms a frame shown as 40.0 FPS and 25 MS;
- the same session twice giving the same pixels in every frame.

The PC makes the board's frame times up (30 to 40 ms, now and then 25 ms more), so the chart has something to show.

## The board

The 2.8" CYD, ESP32-2432S028R, with ESP-IDF 5.5:

```
esp32\BUILD.BAT           built, in esp32\build
esp32\BUILD.BAT COM5      built, flashed to that port, its log shown (Ctrl+] leaves it)
esp32/build.sh [port]     the same on Linux or macOS, after . $IDF_PATH/export.sh
```

- **BOOT pressed:** the next of the three screen start-ups. The CYD is sold in three revisions under one name
  (ILI9341 v1 and v2, ST7789 v3); one that shows wrong colours or stands on its head wants another. What was picked is
  kept in NVS.
- **BOOT held 2 s:** the touch is aligned again, five crosses. The first start does it by itself.
- **The memory:** all internal, there is no PSRAM. The glow 47 KB, the look's table 32 KB, the strip in light 9 KB,
  the two DMA buffers 19 KB.
- **The log**, every 5 s: the demo, the look, the frames a second, the time of the world and of the parts a frame,
  and strips that waited too long for the bus.

## The page

```
web\BUILD.BAT             Windows, Emscripten in C:\emsdk or in EMSDK
web/build.sh              with emcc on the PATH
```

Then serve `web/` over http (any static server) and open `index.html`; a page opened as a file cannot load the wasm.
A click or a tap is the finger. "Outline what is sent each frame" draws a frame round each part as it goes, so the
still column shows. The page packs every part to RGB565 with the look's dither, as the board does, and shows that:
the board's colours, dither and all. Its numbers and chart are the browser's.

## Make it yours

- **A demo:** a file in `demos/` with a `demo_t` (its name, its knob's name, where the knob starts, and `start`,
  `frame`, `draw`, `touch`), its `extern` in `demo.h`, and its place in `DEMOS[]` in `scene.c`. One that keeps a
  picture draws into the glow and lets it fade; one that makes the whole picture again keeps none.
- **A look:** a row in `RAMP` and a name in `NAME` in `look.c`, and `LOOKS` grows by itself.
- **Another screen size:** `SCREEN_W` and `SCREEN_H` for every file; the parts follow from `screen.h`. The keys are
  laid out from the column's size, but check them on the glass.

## How sure this is

- Measured on the PC: the 24 checks above, all passing, with MSVC 2022 and `/W3`. The shots on this page are its
  shots.
- Measured in a Chromium browser, the page served over http: it loads with no error, a pressed key lights while the
  finger is on it and the demo changes when it lifts, the look key turns the glass from SCI-FI to EMERALD, and the
  outlines of what is sent show.
- Built: the board for the ESP32 with ESP-IDF 5.5, no warnings, 270 KB, a quarter of the app partition; the page with
  Emscripten and `-Wall -Wextra`, no warnings.
- Not run on a board here yet. The screen start-ups, the touch and its alignment are the first decomposition's, and
  those are the Flight Radar's for the same board, run there [docs, from the skill]. That the memory fits beside the
  rest is worked out, not seen [reasoned]; the frames a second on the board are not measured.
- `build.sh` for the PC was not run here (no gcc or clang on this PC); the same files build with clang inside emcc.
