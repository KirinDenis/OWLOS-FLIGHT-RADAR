# Moving a panel into a page that exists

A panel that works in a page of its own still has to take the place of the settings a real page has, with its windows,
its console and its people. What went wrong there, and what held. [measured on one page: five kinds of panel, 16 of its
26 boards]

## Before the old settings go

- **Write down everything the old form did, buttons too, and tick it off.** Three things had no control on the panel and
  were gone without a word: the device's name, "this is another board than the page thinks", and "flash it again". A
  list of the settings alone did not show them: they are not settings. The quickest way to see it: read the removed
  lines of the change for `addEventListener` and `<button`.
- **Keep the old form.** A device with no panel, one on older firmware, a window too narrow for the letters and a
  browser without WebGL all need it. Test each of the four.
- What a panel has no switch for goes in plain words in the line over it, shown while the panel it belongs to is out.
- Hints that were true for the old demo are not for the new one ("drag inside to zoom" on a screen that has - and +).

## The page round it

- **Something that floats at a place counted from the page's flow moves when a panel opens above it.** Two windows that
  lay over the map slid down onto the panel. Count their place from what does not move, and correct it as the flow
  grows (a `ResizeObserver` on the body).
- **The clear edge of a photograph takes the mouse.** A picture of a board with a transparent margin lay over two buttons:
  they were seen and could not be pressed. `pointer-events: none` on the case, `auto` on the screen in it. Ask
  `document.elementFromPoint` at the middle of every button.
- An open device does not jump to the top of the page again each time it comes back on its cable.
- One panel needs a page some 980 pixels wide before its letters can be read, two beside each other 1700. Narrower:
  the old form.

## What it costs a visitor who has no device

Nothing should come before the page stands: the panel's modules, three.js and the sounds are loaded when a device's tile
is there. Measured before and after: first paint 108 and 96 ms, 426 and 461 KB. With a device 28 files more, 400 KB, all
of them after the first paint. Make the panel in an idle moment, so that it is there when SETTINGS is pressed.

## Staying one with the device

- **A change the device refused goes back on the panel.** Ask the device for its settings after a refusal, and only when
  the sending is over: asked while it still ran, the answer was held back and the switch stayed where the hand left it.
- Settings that arrive while a hand is on a control are older than the hand: pass them by, ask again after.
- A finger on the picture of the screen changes things too: compare what the device had with what the picture says, and
  send that.
- The console, the panel and the picture are three doors to one setting. A test for each pair, both ways.
- A password typed on the panel leaves its field when the device has taken it.

## Tests

- **A key that springs back has no state to set.** A test that called the control's own `set(1)` on such a key did
  nothing at all, and said the device had kept nothing. Press those with the mouse, at their place on the plate.
- Compare words as words: a value that is a name, taken as a number, is never equal to itself.
- Take the device's settings before the first press and compare them after the last, whatever the test found.
