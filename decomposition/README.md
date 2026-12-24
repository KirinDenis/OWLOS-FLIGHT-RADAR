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

## Next, talked about

Not built yet. The maintainer picks which comes next: building every board in GitHub Actions and keeping the
artifacts; a flasher page on GitHub Pages with a beta channel; reading a big JSON on a small board; tools that bake
fonts and pictures into C; the aquarium's sound.
