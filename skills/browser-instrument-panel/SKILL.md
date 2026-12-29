---
name: browser-instrument-panel
description: Real-looking instrument panels in a web page as the controls of a device: metal plates with engraved letters, toggle switches with a lamp in the tip, guarded switches, rotary knobs, push buttons, sliders, jewel lamps, needle dials under glass, day and night light, real recorded sounds, in three.js without a build step. Use when a page's settings should feel like an aircraft cockpit, a studio desk or an old receiver instead of web forms, when a panel must follow a device over USB and back, or when such a panel is slow, blurred, unreadable or sounds cheap. Covers the scheme before the code, proportions in millimetres, one small WebGL picture painting every plate, cost on a weak graphics card, letters that stay sharp, glass and glare, what each control must show, where units and settings belong, keyboard use, sound choice and licences, and the tests.
---

# An instrument panel in the browser

Settings of a device shown as a panel of real-looking hardware: toggles, knobs, lamps, needles under glass. People click
such a panel for the pleasure of it, and find settings they never opened in a form. It is also easy to do badly: a slow
page, blurred letters, a switch whose state nobody can tell. This is what worked, with the numbers.

It was learned on cockpits for five small ESP32 boards (55 to 121 controls each), a mock run against made-up and real
boards, made and judged in December 2026. Each cockpit stands round a live picture of its
board's screen. How sure: **measured** (on a PC with a very weak graphics card, a GT 710), **verdict** (what the owner
of the project said on seeing it), **reasoned**.

## The order that worked

1. **A scheme, not code.** One list of controls in one file: plate, place and size in millimetres, the setting it works,
   its words. A flat drawing made from that list, clicked through, shows where everything is and whether it fits. The
   first two were drawn over at little cost; the third was "this is it" [verdict]. The metal is built later from the
   **same list**.
2. **Place by use**: what one looks at or touches all the time is always there; the rest in panels that slide out by a
   row of keys.
3. **One panel in metal**, day and night, with every kind of control once. Then the others.
4. **Sounds last, by ear**, from recordings.
5. Join it to the device, then test with a real mouse and a real device.

## The files

- [references/the-scheme-and-the-controls.md](references/the-scheme-and-the-controls.md): the list, sizes and
  proportions, what each kind of control must show, units, names, which panel goes with which view, sizes for eyes over
  40, keyboard.
- [references/drawing-it-fast.md](references/drawing-it-fast.md): one small WebGL picture for all plates, what costs
  memory, letters, dials, glass, light by day and night, a lost graphics context, no WebGL at all, the numbers.
- [references/sound-and-tests.md](references/sound-and-tests.md): where the sounds came from and under what licence, how
  to let a person choose, the tests that found faults and those that lied, the panel against a real device.
- [references/into-a-page-that-exists.md](references/into-a-page-that-exists.md): the panel in place of a real page's
  settings: what the old form did that no switch does, what floats or lies over it, the load, staying one with the
  device.

## Rules that held

- **Figures and words are readable before any effect.** Glare, dirt, bloom give way to a number.
- **A control moves by what a hand would take**: the slider by its block, the knob by its edge or the wheel. The first
  thing tried was to pull the block, and it did not move [verdict].
- **Whatever a control is set to can be seen without touching it**, in day and night.
- **The visitor's own things are the visitor's**: colour of the paint, day or night, sound on or off, size. Never the
  page's decision, always remembered.
- **Never more clicks than the plain form needed.**
- **Something dangerous has a guard**: a red cover to lift first. It takes the place of "are you sure?".
- **The device wins.** On joining, the panel takes the device's state; only what a hand changed is sent.
- **Photographs of real panels are for learning**, for arrangement and proportion. They do not go on the page.
