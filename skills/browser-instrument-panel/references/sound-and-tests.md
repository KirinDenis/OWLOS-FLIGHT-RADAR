# Sound, tests, and the real device

## Sound

Without good sound the panel dies at the first click: the owner found the picture serious and heavy, and with the
synthetic clicks under it the whole effect gone [verdict]. What helped:

- **Recordings of real mechanisms**, not a synthesizer. Reload sounds of weapons are full of small steel clicks: the
  free game Soldat's sounds (github.com/Soldat/base, content CC BY 4.0: name the authors and say that you changed them).
  Kenney's RPG Audio (kenney.nl, CC0) for latches, cloth and dull thumps. Kenney's metal impacts are ringing tones: no
  use for a switch.
- A click is two or three layers: a short tick, the click itself some 12 ms later, and a dull thump of the plate under
  it (a low-pass at 400 Hz), all of 40 to 100 ms.
- Up and down differ: the same recording played 5 to 15 % slower for down.
- A knob ticks at each place, softly; a slider ticks rarely; a cover has three sounds: lifted, stopped, shut.
- Where the control stands left or right on the screen, a little of it in the stereo.
- Decode all of them before the first click. A browser gives sound only after a hand's first press: `resume()` then.
- **An agent cannot hear.** Give the person numbered choices on the control itself (TOGGLE 1 to 4, KNOB 1 to 4) and let
  them click and pick. One round was enough [verdict].
- A key for sound off, remembered.

## Tests with a real mouse

Drive a headless browser over its DevTools with mouse events at places, never by calling the page's functions: half the
faults were in what a hand does.

- After each press: the setting changed, the control shows it, the device's picture shows it.
- **Wait for the end of the slide, not a fixed time.**
- **Ask what is computed, not what was set.** A style that was not valid passed a test that read the element's class,
  and nothing showed on the screen.
- Letters over one another: take each word's box from the list and look for overlaps, at each size.
- Sharpness: the contrast between neighbouring pixels inside a word, compared with the big size.
- Cost: time each move and each panel; the page's frame time with all devices open; memory before, and a minute after
  everything is closed.
- Look at the pictures yourself, day and night, big and small. The numbers never found an ugly thing.

460 checks over five panels take some minutes in parts; run no more than three browsers at once on a weak PC.

## Against the real device

- On joining, the device's settings go to the panel and **nothing** the other way. A panel that sent its own view on
  joining changed the owner's device [measured].
- Send 200 ms after the hand rests, only what it changed, and wait for the device's OK; send again when none comes.
- What the device changes by itself moves the control **and is not said back**.
- A setting the device's firmware does not know: its letters stay dark and the control does nothing. Older firmware is
  the normal case.
- In a test, listen for the device's own words first and ask for its settings once. Asked eight times a second the cable
  was full, its log came seconds late and the test called a working slider broken [measured].
- The panel never sends what it does not own: passwords, keys, the home, erase, flash.
- One page to a port. Say so when the port is taken.
- When the cable goes, the made-up data comes back **as it was before**, marked as made up.

A pretend device in the page finds most faults, the real one the rest: `esp32-flash-and-settings`, fake-board-testing.md
and real-boards-in-the-page.md.

## Begin the test where the board may stand

A key that goes back to "the last window with the planes" worked in every test and failed at its owner's: the page had been
opened while the board stood on another window, so there was no last one, and the press ended in an error nobody saw
[measured]. So a test opens the page anew with the board on each of its windows, and presses each key first of all. And a
remembered place is asked whether it still is what it was: a map that had planes may show ships by now.
