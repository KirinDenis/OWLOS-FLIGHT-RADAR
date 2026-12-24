# Decomposition

The OWLOS firmwares taken apart: each folder here is one idea cut out of a big project into a small one, with its own
build, small enough to read in an evening. A skill says why and what was learned; the folder here is the code that does
it, and the skill points to the file to look at.

Each one is a copy, not a library. Take the folder, change it, make it yours. When the big project moves on, the idea
is cut out again; nothing links the two.

Each says how sure it is, with the same words as the skills: measured, built, docs, reasoned.

How one is made, from picking the idea to copying it into a repository: the rules in
[esp32-project-playbook](../skills/esp32-project-playbook/SKILL.md), "How one is made".

- [gfx-three-targets](gfx-three-targets/README.md): graphics built at once for a board, a PC and a web page. One
  renderer in C draws the same picture on an ESP32 board's screen, into PNG files on a PC and in a browser, and the PC
  checks the strips pixel for pixel. Two scenes: the basics (boxes, lines, text, a cube) and an aquarium. Boards: the
  2.8" and 3.5" CYDs (ESP32) and the round 1.28" CrowPanel (ESP32-C3). Skills:
  [esp32-ui-drawing](../skills/esp32-ui-drawing/SKILL.md) and its
  [living-scenes.md](../skills/esp32-ui-drawing/references/living-scenes.md),
  [pc-preview-tool.md](../skills/esp32-ui-drawing/references/pc-preview-tool.md) and
  [frame-and-speed.md](../skills/esp32-ui-drawing/references/frame-and-speed.md);
  [touch-alignment.md](../skills/esp32-lcd-touch/references/touch-alignment.md) for the touch.
- [settings-over-usb](settings-over-usb/README.md): a board's settings from a web page over the USB cable, as plain
  text lines, kept in NVS through updates and downgrades. The same C answers on the board, on a PC that checks every
  hard line, and in the page as a twin behind a pretend serial port whose cable can be broken on purpose. Any ESP32,
  C3 or S3, nothing but the USB cable. Skills: [esp32-flash-and-settings](../skills/esp32-flash-and-settings/SKILL.md) and its
  [usb-console.md](../skills/esp32-flash-and-settings/references/usb-console.md),
  [nvs-settings.md](../skills/esp32-flash-and-settings/references/nvs-settings.md) and
  [fake-board-testing.md](../skills/esp32-flash-and-settings/references/fake-board-testing.md).
- [tube-look](tube-look/README.md): a graphics library that draws in light, one number a pixel, and makes colours
  only at the end, through one of three looks (SCI-FI, EMERALD, AMBER) with a 4x4 dither, as the 7" Flight Radar does.
  Keys, numbers, a chart of the frame time and four classic demos (a tesseract, stars, a plasma, a fire), laid out by
  the golden section; only the parts that changed go to the glass. The 2.8" CYD with no PSRAM, a PC that checks every
  frame, and a page. Skills: [esp32-ui-drawing](../skills/esp32-ui-drawing/SKILL.md) and its
  [themes-and-palettes.md](../skills/esp32-ui-drawing/references/themes-and-palettes.md),
  [data-screens.md](../skills/esp32-ui-drawing/references/data-screens.md) and
  [living-scenes.md](../skills/esp32-ui-drawing/references/living-scenes.md).
- [one-code-every-screen](one-code-every-screen/README.md): one small program built for five kinds of screen, and the
  build is the point. A board is a line in `boards.txt`: the chip, the screen's size and shape, the one driver file
  (SPI, the S3's RGB bus or e-paper), its block of pins and its settings come from it. A plain test card shows a wrong
  colour order, inversion or a picture the wrong way round; the 2.8" CYD's three screens go round with BOOT. The
  round CrowPanel (C3), the 2.8" and 3.5" CYDs (ESP32), the CrowPanel Advance 5" (S3, RGB) and the 4.2" e-paper (S3),
  and a PC that checks the card at every board's size. Skills: [esp32-boards](../skills/esp32-boards/SKILL.md) and its
  [board-code.md](../skills/esp32-boards/references/board-code.md);
  [esp32-lcd-touch](../skills/esp32-lcd-touch/SKILL.md) and its [bus-spi-strips.md](../skills/esp32-lcd-touch/references/bus-spi-strips.md)
  and [bus-rgb.md](../skills/esp32-lcd-touch/references/bus-rgb.md).
- [data-from-the-web](data-from-the-web/README.md): a 2.8" CYD with no PSRAM asks Open-Meteo over HTTPS and shows the
  weather now and the next 24 hours. Round the one question: the WiFi joined and its failures said, the network typed
  into the serial monitor and kept in NVS, a new connection each time, the memory the TLS handshake takes measured and
  shown, the answer held whole and refused when cut, too big or not a forecast, the wait after a forecast, a 429 or
  misses, and an old forecast not shown as now. A PC checks it on a recorded answer cut at every byte. Skills:
  [esp32-data-sources](../skills/esp32-data-sources/SKILL.md) and its
  [https-client.md](../skills/esp32-data-sources/references/https-client.md).

## Next, talked about

Not built yet. The maintainer picks which comes next: building every board in GitHub Actions and keeping the
artifacts; a flasher page on GitHub Pages with a beta channel; reading a big JSON on a small board; tools that bake
fonts and pictures into C; the aquarium's sound.
