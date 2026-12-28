# Drawing it, and staying fast on a weak PC

three.js (r170 here), plain ES modules, no build step. The aim: nothing costs anything while nothing moves.

## One small WebGL picture paints all plates

The first sketch drew the whole panel as one 3D scene: 22 to 25 ms for a moved switch on a weak graphics card, 45 ms for
the whole, 113 MB of textures, and every further panel another scene. What replaced it [measured]:

- **One renderer with a small canvas nobody sees.** It draws a piece of a plate, at most 128 mm, and that piece is
  copied onto the plate's own 2D canvas, where it stays.
- A plate that slides is only a canvas that moves: free.
- A switch that moves draws its own few square centimetres: 8 ms. A whole panel: 40 ms, once.
- Ten devices need no more of the graphics card than one, and a browser allows only a small number of WebGL contexts at
  a time [docs].
- 41 MB instead of 113, 60 pictures a second throughout, five cockpits open 16.7 ms a frame.

So that a piece drawn later fits its neighbours drawn before:

- the camera nearly parallel (a long way off, 5 degrees) and always the same;
- the shadow's picture moved by **whole points of its own** only;
- the light, the mirror picture and the noise of the paint fixed to the plate, not to the piece.

## What costs memory

- **The letters.** Maps of a plate at 10 px a millimetre were 86 of the first 113 MB. Paint a plate's colour at the
  screen's own pixels instead, one picture a size, made again when the size changes.
- A new kind of control costs about 0.4 MB: shapes are cheap. Make one of a kind and stamp it.
- Paint a plate when it is first shown, let its pictures go a minute after it is closed.

## Letters that stay sharp

- One pixel of the plate's picture to one of the screen's. Pictures made for a big size and shrunk went soft, and that
  was seen at once [verdict].
- Engraved strokes at least 1.8 px apart, or they run together: widen the gap between letters as the size falls.
- **A dial's face is drawn anew for its size**, no letter under 7.5 px; leave numbers out rather than shrink them. Look
  at the drawing four times a pixel and average.
- By night the letters are lit from behind: a second picture of the light only.

## Glass

- A needle dial stands under a dome: a small shader that bends what is mirrored. That bent shine is what people fall for
  [verdict].
- What is mirrored: **one soft band of sky**. A window with bars was asked about at once: "what window is that in a
  plane?" [verdict]
- The glare follows the mouse a little. That is worth its cost; draw only the glass again for it.
- The glare never lies over the number that is read.

## Day and night

- Day: a broad light from the upper left; five lamps close together make its shadow soft.
- Night: a dim warm lamp, letters and dials lit from behind, lamps at two thirds of their light, their halo twice as
  strong. Look at the night as long as at the day: it is half of why such a panel is liked.
- Paints: four were tried; let the visitor choose, the product's own as the default.
- Tone mapping (ACES) for the whole; colours of lamps chosen **after** it, on the screen.

## three.js, what bit

- `renderer.debug.checkShaderErrors = false` on the finished page: asking for each shader's errors held the first press
  for 150 ms. Then draw one plate in an idle moment before anybody asks. [measured]
- A lost graphics context comes back: listen for it, make the mirror pictures again, draw every plate again. Test it
  with the `WEBGL_lose_context` extension.
- No WebGL at all: the module throws as it is loaded; catch that, and show the device with its plain settings.
- Load three.js **after** the page: the devices and their pictures come first.
- `matrixWorldAutoUpdate = false` and one's own updates, when only one thing in hundreds moves.
- Do not draw what is off the screen or in a hidden tab.
