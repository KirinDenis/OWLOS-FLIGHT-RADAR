# The scheme and the controls

## One list

Every control is a line: its plate, x, y, its kind, the setting's name in the device's own words, the values, the
letters over and under it. From that one list come the flat scheme, the metal, the keyboard order and the tests ("every
setting of the device has a control, and every control a setting"). Things that act on one another (a view and its
panel, a unit and its dial) are a second short list. [measured: 105 controls and 15 links for a 2.8" board, 121 for a 7"
one]

## Sizes, in millimetres

Work in millimetres of the real thing and choose the pixels to a millimetre last. 1 mm = 3.7 px is about life size on a
common monitor. That was too big; half of it too small; **62 %** right for a single panel [verdict].

- A push button is smaller than a toggle, a needle dial is the biggest thing on the plate. With all of one size the
  panel looks like a toy [verdict].
- Plates divided by 0.618: side plates, the middle, the row that is always there, the panel that slides out.
- Letters: capitals 3.4 mm for a title, 3.3 for a name, 3 for a value, 2.6 for the small print. None under 7.5 px on the
  screen, whatever the size.
- Everything on one plate has one scale. Screws too.
- Leave the device's own picture the same size with the panels open and shut, or the page jumps.

**Two sizes for two kinds of eyes.** One panel across the whole width for most people (many are over 40), and a key for
two across on wide screens (from 1700 px). It was the owner's idea, and "just what is needed" when it stood there
[verdict].

## Many devices on one page

Draggable windows were chaos with five devices, even for the one who built them. Tiles instead, three a row; an open one
takes the whole row and the others go under it. [verdict]

## What each kind must show

- **Toggle**: a small lamp in its tip, green for on, red for off, **white where neither place is "off"** (METRES or
  FEET). By night the tips alone tell the whole panel.
- **Circuit breaker** (in or out): nobody can read it by itself. A small green jewel over each.
- **Lit caption** (a word that lights): dark it must still be readable, grey on black, or people do not know what is
  missing.
- **Guarded switch**: the red cover opens, the switch lies under it. Seen straight from the front like everything else:
  a cover drawn in perspective among flat things confused people.
- **Lamp**: one jewel of cut glass, one glint, a bright metal rim. More glints made it a sticker.
- **Alert panel**: a new alert blinks four times, then stands. Blinking for good is noise.
- **Needle dials**: one or two needles, rolling drums, a compass card, a striped flag when there is no data. A dial
  whose value is not known hides its needle or shows the flag; a needle at zero is a lie.
- **Rotary knob**: click left or right of it, the wheel, a drag round it. It has clicks that hold: near a place the hand
  moves it less, half way it jumps.
- **Slider**: a ribbed block on two rails, broad enough to look as if it would not break.

Variety is wanted: two or three more kinds of controls than needed, and instruments under glass that only show things.
People like them for no reason they can name [verdict].

## Where things belong

- **A double knob needs its values beside it, in words.** Two knobs on one axis were not understood at all, and loved once
  they were [seen]. Beside it now, for each half: a name, a small lit window with its value (3 MIN, OFF, ALWAYS) and a lamp
  for the half that is at work. The small one turned while the big one is OFF turns the big one on: no half does nothing.
- **A lamp has the colour of what it tells of.** A row of seven alerts with seven green lamps said only on and off; with each
  alert's own colour, the same as its lit word and the board's LED, the row reads in the dark [built].
- **The unit's switch stands beside the number**: KM, NM, MI in the title of the range knob; metres and feet by the
  altimeter. On a page called UNITS the owner of the project himself did not find them [verdict].
- **A name over every knob of units.** KM/H, M/S, KT, HPA alone mean nothing to many.
- **The view and its panel go together, both ways.** Weather on the device's screen brings the weather's panel; opening
  that panel brings the weather to the screen. Panels that fit any view (light, data, the board) go with all. Without it
  one gets lost [verdict].
- A thing picked on the screen brings its instruments out by itself; let go, the panel from before comes back.
- Two keys must not have one name for two things (RADAR the view and RADAR the settings).
- The search of the old settings page stays, in the row of keys.

## Keyboard

Tab goes from plate to plate, the left and right arrows from control to control, up and down turn or switch it, Enter
and Space press it. A picture says nothing to a screen reader: over each control lies a button with no look of its own
that has the focus, its frame, and the name and value it says; the mouse goes through it to the plate. [measured in the
mock, not with a screen reader]

## A panel that slides

A panel comes in 260 ms. **The one that leaves takes no press**: a fast hand hit the old panel through the new one
[measured].

## Two controls for one thing

A panel had the screen's BACKLIGHT at the right and its NIGHT level in another bay, and the switch that says how the
screen dims in a third. Its owner asked three times which one works, then threw the switch and thought the board was
broken [seen]. What cured it:

- All that changes one thing stands in one block under one title.
- A lamp under the one that counts now. Dark letters say "does nothing", and that was not true: it could still be turned.
- One is the other's ceiling: the slider stops there, and turning the first down takes the second along. The handle stays
  at its stop, wherever the hand goes.
- A choice that needs something soldered cannot be checked by the board. So a plate CHECK GPIO 6 lights when it is chosen
  and the light is turned down, and blinks at each turn. Its words say what to do.

## A switch that comes and goes

A row of four switches stood on a board's desk only while its own map was under it, and went when a picture was sent. Its
owner saw the row on the twin, not on the board, and took the twin for an old one [seen]. The twin was right about its
state, and still it read as a fault. So a setting does not live on the picture: it has a row in the board's settings and a
control on the panel.

This page used to say: where it has nothing to do, its letters are dark and a word says why. That changed. See below.

## A control that is seen works

A board with seven windows had panels by theme: the picture, the planes, one plane, the weather. Its owner, who knows every
feature, got lost in it [seen]: the look switch did nothing on the map, a plane's instruments stood under a picture of ships.
Dark letters did not say why, and a lit UNAVAILABLE beside the switch raised more questions than it answered. What worked:

- **The panel is the window's.** Under the picture is always the panel of the window on the board's screen, whoever changed
  it: the knob, a finger on the board, the twin. All that does anything in that window is on it, and nothing else [built].
- **Find out what works where, do not guess.** Turn each control in each window and count the pixels that changed, against a
  still run of the same length. One switch thought to be for two windows worked in five [measured].
- **One setting on several panels** stands at the same place on each. They are one: a hand on one moves the others, a word
  from the board moves them all, and one line goes to the board, not one for each [built].
- **What is the whole board's stands apart**: alerts and brightness at the sides, units and data behind keys of their own.
  Such a panel stays out while the windows change by themselves; a hand on the window's knob brings that window's panel.
- **Keep it as one rule, in one place.** After every word from the board and after every beat: is this panel the window's?
  If not, change it. Written into each event it was forgotten in one of them.
- **A search crosses windows with care**: panels that can be out now first; for another window's setting the board goes there
  only when the typing rests.
- **Test it with a random hand**: any key, any control that is out, the board changing its window in between. After each rest
  the panel is the window's, twins of a control agree, and the board has what the panel shows.

### The same rule on five kinds of board

- **One store of controls, one of blocks, a short list for each board.** A control's words, values and setting are written once;
  a block (the range, the map's switches, the planes') says where they stand; a board's file only says which blocks each window
  has and from which millimetre [built]. The first board's panel, made again from the blocks, came out equal line by line: a
  dump of both lists compared is the proof.
- **What a window cannot do leaves a place. Fill it with an instrument, not a switch**: the nearest planes in falling letters,
  ships in sight, a clock. A control that is missing on one window and is there on the next stands at its own place still, so
  the hand does not look for it.
- **Ask of each list, before any browser**: has every setting of the board a place, does nothing lie over another, does every
  tie name what is there. Forty lines of script, a second to run.
- **Run all the tests on every kind.** The search worked on four boards and died on the fifth: a field in that board's class had
  the name of a method below it [measured]. Look for such pairs with a script when classes are stacked.
- **Every key has its own word over it, the way back too.** The key to the window's panel had no name, a display beside it
  said RADAR under ON THE SCREEN. The owner of the board read both as a lamp and a sign, went to SCREEN and found no way back
  [seen]. Now the first key of the row is called RADAR, WEATHER or whatever the window is, and its word is cut anew when the
  window changes. A display next to a key does not name it.
