# Terrain Tiles: heights for a 3D map

Relief for a map in the browser, or for anything that wants the height of the ground: the Terrain Tiles set on AWS Open
Data, plain PNGs with no key. The 3D map on OWLOS Flight Radar's site raises its land from them. The board itself does
not read them.

How sure: used by the site every day [measured]; the licence lines [docs].

## URL shape and the number

```
https://s3.amazonaws.com/elevation-tiles-prod/terrarium/<z>/<x>/<y>.png
metres = red * 256 + green + blue / 256 - 32768
```

Web Mercator, the same z, x, y as OpenStreetMap's tiles, 256 x 256. Two zooms under the map's own is enough for relief:
a sixteenth of the tiles.

- In a page: draw into a canvas and read the pixels back; the server allows it (CORS) [measured]. Draw a tile at its own
  size: a red byte off by one is 256 m [reasoned].
- Between two pixels: bilinear on the **metres**, never on the colours.

## Failures met

- **Needles**: single pixels or small groups far off, off Hong Kong six of them from 231 to 1257 m in a sea 20 m deep,
  elsewhere one of 2174 m. A 3 x 3 median left two of the six. What worked (Hampel's way): only where a pixel's 3 x 3
  spans more than 300 m, take the median of its 5 x 5 and the median distance from it; a pixel farther off than 4.45 of
  those, and 150 m at least, becomes the median. Real summits stay: the slopes round them are as far off. [measured]
- **The sea is 0 at zoom 11 and has its depths at zoom 10** (Monaco: down to 2206 m). For blues that follow the depth
  take the sea from zoom 10 and the land from 11. [measured]
- **A tile that does not come leaves an empty square, and empty reads as -32768 m.** The canvas says it by its fourth
  number: a pixel nobody drew has alpha 0. Take zoom 10's height there, and 0 with neither. Judging by the height alone
  ("below the deepest sea is 0") gave a flat sea where land was, though zoom 10 had it. [measured, 2026-12-27: the
  page's own code run with a tile taken out]

## Terms

Open data collected by Mapzen from many public surveys, each with a credit of its own: the list is in the set's
documentation (github.com/tilezen/joerd, docs/attribution.md). Put a line for it among the project's credits. [docs]
