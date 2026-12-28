# Glass plates over a picture, by day and by night

Windows that let the picture behind them through, on a start screen of 800x480: a map (or a 3D picture of the owner's
home) with plates of frosted glass over it, words and small instruments on them. How they were made to be readable, to
look right by day as well as by night, and to be fast enough on an ESP32-S3.

How sure: (M) measured on a Waveshare 7", (P) on the PC preview. The verdicts are one owner's, on the glass, over
several rounds.

## The plate

- The picture behind, **frosted once** (made small, smoothed, made big again) and kept; the plate lays its colour over
  the frost. Nothing is blurred while the page is drawn (M).
- **Opacity 158 of 255**, the golden section: 62 % plate, 38 % picture. Day and night the same. At 219 the plates were
  safe and dull; words stay readable at 158 because the frost has no sharp edges.
- Round corners of one size for windows, a smaller one for keys, anti-aliased. Cut corners belong to small instrument
  screens; on a big glass they looked borrowed.
- Everything on the picture is glass, or nothing: a few keys and rings left in solid paint looked like stickers.
- Things that move behind a plate (planes) are shown at a third of their light there. Things of the background (ships)
  lie under the glass.
- Large divisions by 0.618 and 0.382: of the screen, of the columns, of the window. Say the numbers before drawing.

## Day is not night with the colours turned round

- Plates light, with a **soft shadow** under each (its corners from a small table): without it a light plate on a light
  map has no edge.
- Words dark, and the state colours (green, amber, red) darkened for them: the night's green is unreadable on white.
- Round scopes were black by night. On the light plates black discs looked like holes; pure white killed the beam,
  because a beam that only **adds** light cannot be seen on white. They became the day's sky, RGB 150, 195, 235 at 210
  of 255: the beam's edge is white on it and its trail light blue.
- **Never swap the global theme for a light one while something else draws.** Another task or the other core takes half
  a frame in the wrong colours. Hand the light theme down as an argument.
- Day or night comes from the picture behind when there is one, not from the clock.

## Fast enough

The page of settings is nearly all plate: 267,000 pixels a frame. 717 ms at first, 269 at the end (M):

- the plate's own paint (a slow gradient) worked out every 8th pixel, every 16th on wide plates, the ones between by
  adding;
- corners by whole-number squares, only in the corner's own rows;
- the rim's pixels and the inside in loops of their own; the frost row read without a bound test a pixel;
- no `fminf`, `fmaxf`, `floorf` or float divide in a loop.

About 100 cycles a pixel remain. What would come next: a premultiplied blend, both cores on the page, or plates without
see-through where nothing is behind them. A press answers at once anyway: only the stripe under the finger is drawn
again (50 ms).

## Live tabs, and icons

A settings page explains itself best with a small moving picture of what it sets: the scope with its beam for the
radar's page, a lamp for the light's, the start screen in small for the screen's. Icons of 16 theme colours (4 bits a
pixel) from one sheet drawn on the PC. (M)

## One colour for the whole board

Three colours for everything (a blue green, a green, an amber), picked once. A colour of its own for each window looked
scattered, and nobody could say what it was for. A picture of the map takes the colour too: each of its 256 palette
entries by its light along the theme's ramp, nothing decoded again. (M)

## A tap on the picture

Any tap that hits no window hides the windows, the next brings them back, and the board keeps it. The button for it was
not found; the map itself is what a hand touches. The 4 s hold for the touch alignment still works there. (M)
