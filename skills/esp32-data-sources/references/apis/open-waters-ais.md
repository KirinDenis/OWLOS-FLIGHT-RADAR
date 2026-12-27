# Open Waters AIS: ships

Ships say by radio (AIS) who they are, where they are and where they go; receivers on the shore hear them, and Open
Waters AIS (openwaters.io/ais) gathers them and answers plain HTTPS. The source of the SHIPS window of OWLOS Flight
Radar since 0.18.

How sure: run on the boards against the real server, from a 2.8" CYD with no PSRAM to a 7" S3. [measured] The terms were
read 2026-12-09. [docs]

## URL shape

```
https://ais.openwaters.io/v1/vessels?bbox=<S>,<W>,<N>,<E>&kind=vessel,aton,sar&max_age=1h
```

- Degrees with three decimals, south first. No key, no token.
- The box at most 100 square degrees without a token; the board stays under 90 and shrinks both sides alike when it
  would be more.
- `max_age`: a ship at anchor speaks every 3 minutes, one silent for an hour has switched off or left the receivers'
  reach.
- The middle is rounded to 0.01 degree before it leaves the board, as for the planes.

## Fields used

A GeoJSON FeatureCollection; a Feature is about 450 bytes:

- `geometry.coordinates`: longitude first.
- `mmsi` (the key), `name`, `destination` (as the crew typed it), `flag` (two letters), `kind` (vessel, aton a buoy or
  beacon, sar a distress beacon), `type` (the ITU ship type), `nav_status`.
- `sog` knots, `cog` the course, `heading` where the bow points: they differ in wind and current, draw both.
- `length`, `beam`, `draught` in metres; `to_bow`, `to_port` where the receiver stands on the hull.
- `seen` (ISO time in UTC), `source` (whose receivers), at the end `attribution` and `truncated` (there were more than
  500).

**"Not said" comes as numbers too**: 102.3 knots, a course of 360, a heading of 511. Leave them out, do not draw them. A
length over 460 m is a set that was never set up (a clipper said 512 m). [measured]

## Limits and terms

Free for a person's own use, a User-Agent that names the application, and whose receivers heard the ship must be said:
the card of a ship names its source. [docs, 2026-12-09]

Asked every 30 s and **only while the ships are on the screen**; a new range or place at once, but never sooner than 5
s. Under the planes a place with no ships in its box is asked every 10 minutes. A big port every 90 s, and only the
square that shows.

## Size and parsing

- A quiet coast: a few KB. Rotterdam: 1433 ships in the box, 460 KB. So it is read as it streams, a Feature at a time in
  a buffer of 1 KB, and only the nearest are kept. [measured]
- The nearest 24 on a small board: two tables of 4.5 KB in all, made at the first question and given back a minute after
  the ships left the screen.
- The nearest 24 round a port are one heap at a pier. A board with memory keeps 96 and thins them as it reads: the one
  closest to another goes. For the screen those under way first, then the long ones, standing apart. [measured on London
  and Rotterdam]
- On a board with no PSRAM it is a second TLS question beside the map's: under the planes only with 40 KB free, or it
  took 30 s and the planes waited behind it. [measured, 2.8"]

## Between two answers

Reports are minutes old: in a busy port half of them more than 5.5 minutes. A ship under way is moved on along its
course for 60 s at most; ten minutes drew a ferry 4.7 km past where the next report had it. A new answer slides each
ship to its place in 5 s. [measured]

## Checked on

2.8" and 3.5" CYD and the Waveshare 7", by the logs kept; the other boards that have the window are [built]. Places:
London, New York, Hong Kong, Rotterdam.

## The first plan, and why not

aisstream.io streams AIS over a WebSocket with a key. Its site said on 2026-12-09 that it shuts down on 2026-12-31 and
gives no new keys. [docs] A stream also keeps TLS open for good, 20 to 40 KB, which only a board with PSRAM can give.
