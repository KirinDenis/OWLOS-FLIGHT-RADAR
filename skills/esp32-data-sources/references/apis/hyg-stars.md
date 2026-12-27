# A star map with no network: the HYG catalogue and Schlyter's sums

The SKY window of OWLOS Flight Radar shows the stars, the constellations, the sun, the moon and five planets over the
owner's home. Nothing is fetched: the stars are a table in the firmware, the rest is worked out from the time and the
place.

How sure: on boards from the 2.8" CYD to the 7" S3 [measured]; the sums against a worked example and an almanac's rises
and settings on the PC [PC test].

## The stars

- HYG database 4.4 by David Nash, `hyg_v44.csv.gz` from codeberg.org/astronexus/hyg, **CC BY-SA 4.0**: the table made
  from it stays under that licence and its header says so, with the credit in the project's list of credits. [docs]
- Taken: place, own motion, magnitude, colour (B-V), Bayer letter and constellation of the stars down to magnitude 4.0,
  and of the fainter ones the figures need: **673 stars**. Two nearer than 4 minutes of arc are one dot, their light
  added.
- Kept as unit vectors in 16-bit numbers, moved to the equinox of 2030: right to a sixth of a degree for a dozen years
  either way.
- The figures (527 lines, 88 constellations) and which names to write first (182 of them) are the project's own, strung
  from the letters. Other programs' figure files have licences of their own.
- Made by a small tool on the PC (C#) that writes a `.c` and a `.h`. Not one star is typed by hand.

## Sun, moon, planets

Paul Schlyter's "How to compute planetary positions", the low precision sums: a few minutes of arc for the sun and the
planets, a quarter of a degree for the moon. Plenty for a dot on a small dome. [docs, PC test]

- Days are counted from 2000 January 0.0 UT, not from the usual epoch.
- The moon is near: lower its height by its parallax, or it stands up to a degree too high.
- Rise and set are the moment a body crosses a height: -0.8333 degrees for the sun's upper edge, -0.5667 for a star or
  planet, -18 for the full dark; the moon's from its parallax. "It does not cross today" is an answer of its own in the
  far north.
- Doubles in software cost: work the curves out once a minute, not a frame.

## What it needs

The time (NTP) and a home. A home that is wrong shows a wrong sky at once, a good test. A turning dome of some 680 marks
costs 38 ms a core on the S3: 22 pictures a second while turned, 34 standing. [measured]

## What people see

Stars fade in with the dusk of the place; by day the same dome is a star chart in the theme's colour. A person holds a
star chart over the head, so east is on the left when south is down: offer "the way you face" and let a finger turn the
rim.
