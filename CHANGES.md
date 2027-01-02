# Versions

What changed in each version of OWLOS Flight Radar, the newest first. The first `## ` line below is the
version: the firmware is built with it, the site publishes it, and a board compares its own with it.
The site keeps the firmware of each version: a new number here keeps the one before it as it was.
A version marked (beta) is offered on the site beside the stable one, which stays what the site flashes
unless the beta is picked. Only a board that runs a beta hears of a newer beta.
The line under each heading says the version in a few words, for the dial of versions on the site.

## 0.20 (beta)

A new desk for the 2.8" and 3.5" CYD: the site's 3D map of home with the planes over it, four square tiles, every app under ALL, and a line along the top with the whole date and the time.

- The CYDs' desk drawn anew, on the 2.8" (ESP32-2432S028R) and the 3.5" (ST7796): RADAR, WEATHER, SKY and SHIPS as square
  tiles, each with its picture and its word now, keys for MAP and WIFI SCAN, and ALL, a sheet of every app.
- The site's 3D map of home goes under it, by night or by day, as it does on the 7": 3D MAP TO BOARD on the map sends it
  on the cable, and the board keeps it. The planes stand over it where they are, each with a line down to the ground
  under it. Until a map is sent the desk has a floor of its own, the range's rings round home.
- A tap on the map between the tiles puts them away, and the planes get their names; another brings them back.
- The line along the top has the day, the whole date, the time, the WiFi and the gear. The owl stands in its corner: a
  tap on it opens THIS BOARD, with the version, the time up, what came in and went out, and the free memory. A plane that
  calls for help takes the whole line, red, and a tap on it opens the radar with that plane picked. A weather warning
  stands in the middle of it, and a tap on it opens WEATHER.

## 0.19

A board's settings on the site are an aircraft's panel round its live screen. A new face for the 5" and 7" S3 boards: the apps as windows over the map of home or the site's 3D map of it, light by day; the radar as tall as the screen, on the 7" drawn anew every frame; the beam's speed in SET.

- The stable version after 0.18.1: what the betas 0.18.2 to 0.18.5 brought, each under its own heading below, is in it
  too. A board with the 0.19 beta has the same number and shows no NEW VERSION: flash it again, its settings stay.
- A new face for the six boards with an 800x480 or 1024x600 screen on the RGB bus: the Elecrow CrowPanel Advance
  5.0, the CrowPanel 5" and 7", the Guition JC8048W550 and the Waveshare 7 and 7B. Their pages are drawn in the
  glass's own pixels, not the 3.5" layout made half as big again. The desk is the map of home, the owl standing on
  home, and four windows of glass round it, each saying where its news comes from: RADAR, a small scope and the
  three nearest planes; WEATHER, the next 24 hours on a dial with FEELS, WIND and PRESSURE; SKY, the sky's dome
  with SUNSET and SUNRISE; SHIPS, a scope of the ships round home with how many there are, how many move and the
  nearest. A tap on a window opens its app over the whole screen, MAP and WIFI SCAN are keys at the foot, and the
  house brings the desk back. The top line has the place (SET YOUR HOME till there is one), the clock and the
  date, the WiFi and the gear. The board's own map is light by day and dark by night, by
  the sun over home; SET, SCREEN, DESK MAP keeps it at DAY, DUSK or NIGHT (`desk_light`). Till the weather has said
  home's time zone the clock is UTC, and the date line says so. The owl's card, THIS BOARD, says how the board is doing, as on the small desks, and has the
  colours and HIDE PANELS. SET has six tabs there: SCREEN, RADAR, PLANES, UNITS, ALARM and DATA. The 4.3" 480x272
  boards and the P4 boards keep 0.18's desktop.
- A tap on the desk's map, where there is no window or key, hides the windows, and another brings them back. The
  board keeps it, as HIDE PANELS, and the board and its twin on the site go together: GET and SET call it `desk_bare`.
- By day the desk's windows are frosted glass, as paper: light, a soft shadow under each, their words dark, and as
  much of the map seen through them as by night. Their rounds are the day's sky, with dark lines. By night dark
  glass with light words. The day is the 3D map's own when one was sent, else the light of the board's map. Run on
  a 7".
- The 3D map of home under the desk, from the site. On the site's map, with one of these boards on the cable, 3D
  MAP TO BOARD among the map's buttons opens a frame of the board's shape over it, the board's windows where they
  will stand. Turn the map, pick DAY or NIGHT, then SEND TO THE BOARD: the board shows it under its windows at
  once and keeps it for its next start. The board draws its planes on it where the camera that drew it puts them,
  lying on the ground as the camera's tilt shortens it, and a ship behind a hill is not drawn. Away from home the
  button takes the site's map home first. The picture goes packed: about 180 KB took 26 seconds over the cable,
  each line with its place and its CRC, so a line lost on the way is sent again; a picture too big for the board's
  room is packed again in fewer colours. It is kept in the last part of the board's tile cache (256 KB on the 7"),
  which keeps that many fewer map tiles: on its first start 0.19 lets go of the tiles that were there. It is shown
  only while home is the one it was made for, and TAKE IT OFF THE BOARD gives the board its own map again. The
  board's twin on the site has it too: a browser that did not send it takes it from the board, once, 177 KB in half
  a minute, and keeps it. Run on a 7".
- On the CrowPanels, the JC8048W550 and the 7B the radar stands as tall as the screen, with a side: the planes
  seen from the side by their heights, a strip for each near plane, and a picked plane's six instruments. SWEEP
  has SOFT, MEDIUM and CLASSIC there, and OFF: a plane glows as the beam passes it and fades before the beam comes
  round again. SHIPS, WEATHER, SKY and WIFI SCAN are laid out for the big glass too; MAP keeps 0.18's layout, made
  bigger. Seen in their twins; not run on these boards here.
- On the Waveshare 7 the apps are drawn by a radar tube of its own (`firmware/main/tube.c`): every pixel of the
  scope is lit anew each frame, 34 frames a second, none late. The beam leaves an afterglow as a scope's phosphor
  does, an echo is an arc, and a plane just past the rim is a dart, up to 1.6 times the range. RADAR, SHIPS, MAP,
  WEATHER, SKY and WIFI SCAN each have a side beside the scope: on RADAR the time, the place, the plane picked,
  the beam, the range and SET, and PAGE goes through the plane, its six instruments, the heights, the sky and the
  weather. The three dots at the side's edge put it away, each app on its own, and the board keeps it; a picked
  plane brings it back while it is picked. Each app has a SET of its own: RADAR's LOOK, CLASSIC, DIGITAL or SOFT,
  its BEAM, SLOW, MEDIUM or FAST (a turn in 8, 4 or 2 seconds), what it SHOWS (labels, lines, rings) and the ships
  behind the planes (none, faint, clear); SHIPS the same the other way round; MAP's LOOK, the dark map or CLASSIC,
  OpenStreetMap's colours on light paper; SKY's names, figures and rings and the way you face; WEATHER's units.
  The gear's SET has the big face's six tabs with the rows the tube uses. The 7" has three colours for the whole
  board, SCI-FI, EMERALD and AMBER: a 7" that had another takes SCI-FI or EMERALD. The OpenStreetMap credit stands
  in a corner of RADAR, SHIPS and MAP. An app with too little memory left to open says NOT ENOUGH MEMORY, and the
  desk stays. Run on a 7".
- SET, RADAR, BEAM SPEED: how long the beam takes to go round, FAST 6 seconds, MEDIUM 12 or SLOW 20. MEDIUM at
  first, so after the update the beam goes round half as fast as up to 0.18, till FAST is picked. On every board
  with a beam; the 7"'s own radar has BEAM in its app's SET. GET and SET call it `beam_speed`: 0 FAST, 1 MEDIUM, 2
  SLOW. The site's settings do not have it.
- SET, UNITS, SPEED: a plane's speed, and the wind it measures, in knots, km/h or mph. It was in knots alone, beside
  heights in metres. Knots at first, on every board: the label, the list, the plane's card. The instruments keep
  their knots and feet, the ships their knots. GET and SET call it `speed_unit`: 0 knots, 1 km/h, 2 mph.
  The site's settings have it under UNITS too, and its console: `set speed=kmh`.
- On the Waveshare 7 the first 0.19 beta opened no app after a look at the gear's SET, SCREEN: NOT ENOUGH MEMORY, till
  a restart. SET's small picture of the desk kept its memory for good; now it gives it back when an app opens. The
  version stays 0.19: a 7" with the beta takes this by being flashed again.
- The Waveshare 7 dims with nothing soldered. Its light only turns on and off, so BACKLIGHT and NIGHT draw the
  picture itself darker: the map, the beam, the planes, the instruments and the desk. The light behind stays on, so
  black glows a little. SET, SCREEN, DIMMING says PICTURE; GPIO 6 is for a board with the backlight mod, as before,
  and dims the light itself. GET says `dim_pic` where the firmware can.
- On the Waveshare 7 a new range or place on RADAR and MAP has its map sooner: the tiles of a range already left are
  no longer waited for, the map shows what has come every 2 seconds, and the rest of it comes before the weather and
  the ships. Where a tile has not come yet the map is the last range's, larger or smaller: on slow WiFi there were holes
  the shape of the tiles in it.
- On the Waveshare 7 it is seen that the WiFi is gone: after 10 seconds without it every window has NO WIFI on a lit plate
  over its picture and in the corner of its side, and the planes are half as bright, as they only go on the way they went.
  It was one of the quiet words in the corner, and not there in SKY and WIFI SCAN.
- The Waveshare 7 and its twin on the site keep the same page on the side: PAGE pressed on one turns the other
  (`OWLOS SIDE`). The same for what each window's SET has, the side put away and the way SKY faces: GET and SET call
  them `tube_look`, `tube_labels`, `tube_lines`, `tube_rings`, `tube_beam`, `tube_behind`, `tube_away`, `sky_show`,
  `dome_up`, `map_ships` and `map_light`.
- WIFI SCAN on a board's twin shows what the board itself hears, the networks and how busy each channel is, and its page
  and the network picked go together too (`OWLOS AIR`): between the board and the page only, as all on the cable is.
  BUSY's front row is the channels' last round, all of it at once, and stands still till the next. On the Waveshare 7
  the columns' shades no longer ripple: its two cores, a strip each, took one's colours for the other's.
- On the site a board's SETTINGS is an aircraft's panel round its screen: toggles, knobs, levers, lamps and needles,
  with the board's own screen, live, in the middle. A switch turned there turns the setting on the board, one changed
  on the board turns its switch. The panel under the screen is always the one of the window on it, with all that works
  there; a setting several windows share is on each of their panels, and they turn as one. Keys bring out what is the
  whole board's, SCREEN, UNITS, ALARM, DATA and BOARD, the picked plane or ship, and the first of them, with the
  window's own name on it, the window's panel again. A ship picked on the panel, on the picture or on the board is
  picked on all three, as a plane is. Needles and lamps show what the board says: the WiFi, the memory, the frames,
  the alerts, the weather, a picked plane's instruments, the nearest planes and ships, how busy each WiFi channel is.
  Day or night, four colours, sounds on or off, and one or two boards across on a wide screen: the browser remembers
  them. For the 2.8", 3.2" and 3.5" boards, the Waveshare 7, the round 1.28" ones and the 4.2" e-paper, from 0.19 on;
  the others, and a narrow window, keep the list of settings beside the picture. While a hand works there the weather
  and the look do not take turns: they are counted from the last change on.
- The boards on the site are tiles under the map, no longer windows to drag about: an open one takes the whole width
  and the others go under it. The windows of the map, a plane's card and the weather, are dragged as before. Try it
  without a board shows the 7" now. FLASH AGAIN is under SETTINGS, BOARD.
- The site opens with half the download. The radar in the page starts when it is asked for, the flasher and the
  history of versions come after the rest, and the map's files are asked for all at once. A link to the site shows a
  picture of it in a chat, and its tab has the owl.
- Every board has a screen twin of its own on the site, built with its firmware, so the picture beside a board is
  its own pages; a board on an older version gets the twin of that version. The 7"'s twin runs the 7"'s own tube.
  The radar in a page, `/radar/`, is now the big face. The board list shows a picture of each kind of screen.
- A build for the 4.3" Guition JC4827W543 (`jc4827w543`), experimental: ESP32-S3, an NV3041A 480x272 screen on
  QSPI, with the ESP32-4827S043C's layout. One build for its C version (capacitive, GT911) and its R version
  (resistive, XPT2046): the firmware asks which touch is there. Written and run on a C by mikegreen (pull request
  #28): the picture, the colours, the touch and the WiFi work there; not run on an R yet. The other boards'
  firmware does not change with it.
- A build for the 2" M5Stack CoreS3 SE and CoreS3 (`cores3`), experimental: ESP32-S3, an ILI9342 320x240 screen on SPI, FT6336U
  touch, with the 2.8" boards' layout. The screen's light comes from the board's power chip and its resets from an
  IO expander, so it has a file of its own (`firmware/main/cores3.c`). The touch counts the picture's own pixels, so
  there are no crosses to press first. Run on a CoreS3 SE by its contributor: the picture, the colours, the
  touch, the WiFi and the planes work there; not run yet on the plain CoreS3 or on the later ILI9342E screen.
- On every touch board a tap on the title line of the WiFi list, the keyboard and ABOUT goes back, as its arrow
  says. It took no touch before; only the key at the foot did.
- A planes answer cut off on the way was taken for the whole sky, so the planes of its first part stood for all of
  them till the next answer. Now only a whole answer counts. Every board.
- When the WiFi driver refused a join outright, nothing asked again till a scan or a new setting. Now the board
  tries again in 2 seconds. Every board.
- When the map's tile server says no (HTTP 403 or 429), the board asks it for no tile for a minute, then twice as
  long after each no, half an hour at most, as OpenStreetMap's policy asks; a tile that comes ends the wait.
  Nominatim is asked at most once a second, and after each 429 in a row the board waits twice as long. Every
  board.
- The Waveshare 7 and 7B: the panel's library tells one from the other by which chip answers, and an answer can be
  missed: a 7" taken for a 7B crashed at start. The moving layer now starts only when the model and the size are
  the build's; else the board starts again, three times in a row at most, and a board that really is the other one
  then stays dark with its USB console up, its log saying why. One whose room for settings is full, so it cannot
  count the tries, stays dark too, where it would have started again for ever. Seen once on a 7".
- An answer broken off on the way now closes its connection and counts as no answer. Kept as a good one, the next
  question on it could crash the 7". The boards with the moving layer: the Waveshare 7 and 7B, the JC8012 and the
  5" CrowPanels.
- A setting pressed on the site is no longer lost on its way. The radar's settings go to the board as one long line,
  and a board writing a map tile to its flash reads nothing from the cable for a moment: now and then the line came cut
  short or not at all, and the board stayed as it was. Now the site waits for the board's word and sends the line again
  when it did not take it, whatever version the board runs. The boards with a plain ESP32 read the cable while they
  write, too. Run on five boards.
- The boards with one core or without PSRAM answer the site's settings at once. Seven presses in a row took the round
  ESP32-C3 16 seconds, now 3; the 2.8" and the 3.5" CYD took two seconds for one while a map was made, now a tenth.
- When the planes' server gives no answer, the planes a board lets go after half a minute leave its twin and the site's
  map too. They stayed there till the next answer.
- On the Waveshare 7 a LOOK picked just before another app opens is kept. It went back to the one before.
- On the Waveshare 7 the map of a new place comes whole. With RADAR or MAP open the memory left was too short for a tile's
  answer, 17 KB in one piece, and each round of tiles stopped after a few. Now the planes' connections are closed before
  the tiles are asked for, and a server's certificate is not kept once it was checked. 52 new tiles at four ranges came
  with none broken. And the desk's map of a new place is made once: after an app was left it was begun and given up
  again and again.
- The round 1.28" boards do not keep the certificate either, for more free memory. One was down to 192 bytes in a night
  and started again by itself, once in 13 hours.

## 0.18.5 (beta)

The 4.2" e-paper's keys on the site; a plane's card that reads at any size; the round Waveshare 1.28"; a board starts where it was left; the Tab5's screen no longer stalls; the 7"'s picture is clean.

- The 4.2" e-paper can be worked from the site. Its keys stand beside its picture, where they are on the
  board: MENU at the top, the dial turned up, pressed and turned down in the middle, EXIT at the bottom. OK
  and MENU held for a second are held on the board too. Before, its picture here took no clicks and its keys
  were on the board only. Paper takes a second to print a key and six seconds to print a new screen, and a
  key sent meanwhile took the place of the one before it, so the site sends one at a time: its keys are off,
  the one sent lit, until the board says its picture is out. On the desktop the card the dial is on is framed
  in the site's picture as on the board. The console has them too: `key down`, `key ok --hold`. A board on
  an older version takes the keys as well, eight seconds apart. Run on the 4.2" board over its cable: a step of
  the dial is out in two seconds, a new screen in nine; the site's side tried in the browser with a made-up board.
  The board's free memory and its frame time are as on 0.18.4.
- A plane's card on the map reads in a small window too. Its instruments draw no word or figure smaller than
  9 pixels of the page: the warning lights' legends grow and are no longer squeezed (a light too small for two
  lines says one: 7700, CLOSE, LOST), the drums grow, and what has no room to grow, MACH, the bank's figures and
  the pressure window, waits for a bigger window. Under the instruments two columns: what the plane is (call
  sign, airline, type, registration, ICAO address, squawk) and how it flies. Before, its call sign was only on
  the window's bar, its address nowhere and its airline only on the board. The airline comes from the call sign
  as on the board, from the same OpenFlights table: `site/map/airlines.json`, written from `core/airlines.c`
  by `tools/AirlineBake --json`.
- The card's figures are sharp as the page's own letters. They are in a face made to be read small (DIN on
  Windows, its cousins on other systems), whose 0 is plain: the site's own letters put a dot in the 0, and at
  ten pixels 400 read as 488. The drums' digits are painted at the size they are seen, as bright as the dial's;
  painted big and brought down they were thin and grey. On a small dial the glow at night is off and the window
  in the glass by day fainter: the glow filled the holes of 0, 6 and 8, and the window took the figures' contrast.
  At night a figure's edge stays lit, so it keeps its shape. The warning lights take the face's narrow cut.
- A board with the desktop starts where it was left: switched on again it opens the app it was on, with
  its panel in or out as it was, and on the desktop only when it was left there (issue #21). 0.18 always came
  up on the desktop, and the radar with its list needed two taps after every power cut. The board keeps where
  it is once it has stayed there three seconds, so an app passed through on the way is not kept. A board
  still on its first home starts on the desktop, where SET YOUR HOME is.
- The panel's tab no longer sits over the scope (issue #21). While the panel is out, a tap on it shows a
  cross beside the house for four seconds, and the cross slides the panel away; the three dots at the right
  edge bring it back, as before. On the 2.8" the panel's title steps aside for the cross those seconds.
- SET's VIEW has FRAMES (issue #21): GLOW, the corners of the buttons and of the screen burning white as 0.18
  came, or PLAIN, thin lines as up to 0.17. GLOW at first. The site's settings and console have it too
  (`set frames=plain`). On the boards with the desktop; not on e-paper.
- The radar with its panel out has its height legend again (issue #21). Since 0.18 it showed only where its
  row cleared the scope's rim, which beside the panel it never does; there it is now in the small letters
  along the bottom edge, as up to 0.17.
- The Tab5's screen stood still 5 seconds in every 7 once its WiFi chip went quiet, and taps were lost (issue
  #23). The desktop's WiFi bars asked the WiFi chip from the screen's task each 2 seconds; on the P4 boards
  that chip is an ESP32-C6 reached over SDIO, and a quiet one held the question 5 seconds. The bars now take
  what the tasks that ask the servers heard last. The JC8012 reaches its C6 the same way and had the same
  stall. And a C6 with an older firmware, which says no version, sent the P4 reads longer than it was ready
  for, and the link fell out of step: the P4 now takes reads of up to 21 KB from such a C6. Built, not run on
  a Tab5 here.
- The 7"'s screen showed pieces of its rows in the wrong place: a bar across a letter, a second dot over a full
  stop, dashes under the words, coming and going and changing when another screen opened. The panel is fed
  through two buffers of 10 rows, one filled while the other goes out. One fill late by a millisecond, at the
  start or under load, and the driver went on asking for the buffer that was going out, so the start of every
  band showed rows from 10 rows away. chipguyhere's display library finds that and fills the other buffer,
  but it was built without it here; it is on now, and the log's desyncs count it. Run on a 7": one fill late
  in the first 10 seconds, every fill after it turned, the picture clean; the frame time and the free memory
  as before. The 7B and the 5" CrowPanels with the moving layer use the same library: built, not run here.
- The 7" could restart when an app opened from the desktop, since 0.18. On the boards whose background the
  second core draws on its own (the 7", the 7B, the JC8012, the 5" CrowPanels with the moving layer) that core
  may still be drawing the desktop from a frame before when an app opens, and the desktop's picture was freed
  under it. These boards keep it now. Run on a 7": 160 apps opened and closed at uneven gaps, no restart.
  Going back to the desktop from the radar had the same fault with the radar's table of angles, freed while
  that core was still drawing the disc: rare without WiFi, where the disc alone is drawn quickly, and 2
  restarts in 120 apps opened on WiFi, where the map under it makes the pass long. These boards keep it too.
  Run on a 7" on WiFi: 200 apps opened and closed, no restart; the radar 19 fps with 12 planes, the free
  memory as before.
- The Previous page has a card for every board again (issue #14): 13 boards that came after 0.10 had none
  there, so their older versions could not be flashed from the site.
- A build for the round Waveshare ESP32-S3-Touch-LCD-1.28 (`wave128`): ESP32-S3 with 2 MB of PSRAM, GC9A01
  240x240, CST816S touch, the desktop as a watch face as on the other round boards. Experimental, never run on
  one here: the pins come from Waveshare's pages, and the NuttX and Zephyr board files for it agree with them.
  Its touch's reset is on a pin of its own, which the firmware now pulls at the start on this board only. The
  one without touch, the ESP32-S3-LCD-1.28, has its screen on other pins and is not in it. Nothing changes for
  the other boards.

## 0.18.4 (beta)

Settings cut short on their way to the board are refused, and the site says what the board answered to them.

- Fixes from a code review of the 0.18.3 beta. Settings cut short on their way to the board are refused: a
  tab closed or a cable pulled while the site sent them left their front on the board, and the next page to
  connect ran it as it was, so a password cut to its first letters was kept and joined with, or a new home
  took a new latitude with the old longitude. The board now takes settings only when they came whole, and
  answers ERR otherwise. A network name over 32 bytes, a password over 64 or a key longer than the board
  keeps is refused too, where it was cut and kept; a name cut to its field ends at the end of a letter, and
  the control letters JSON writes as `\b`, `\f` and `\r` come in as they are. The line of settings, its
  password with it, is wiped from the board's memory once read, and a line too long is answered ERR. A plane
  whose callsign, registration or type has a quote in it is no longer dropped from the site, and an LED
  setting out of range is checked before it is read. Run on the PC with the board's own code for the line of
  settings; the boards are built with it, not run on one here yet.

- The site waits for the board's answer to settings and shows it. The form under a board, and the console's
  wifi, home and ships, said "Sent" whatever the board answered, an error too; now they say what it said, or
  that it said nothing. They check a network name and a password before they go. A town that OpenStreetMap
  does not answer for (it takes one search a second) no longer stops the form with nothing said: it says that
  nothing was sent, and why. A line from a board can no longer clear the console, a garbled settings line no
  longer drops the board, and a line typed with a password in it is no longer kept in the console's history,
  where the browser kept it for good. The firmware's parts are asked of the site each time, so a beta built
  again under the same number cannot come as an old list with new parts. Tried in the browser with a made-up
  board.

- TOUR.BAT, which makes the how-to film, builds again: it lacked the files of the desktop, the dome, the air
  and the e-paper. The skills' copies of the site's and the firmware's files are taken again: those of the
  site's link and flasher were from before two fixes of 2026-11-27. The skill on WiFi joins at WPA2 first, as
  the firmware has since 0.18.1; it still taught WEP for every network.

## 0.18.3 (beta)

A picked plane is followed past the edge of the screen; on the site's map its card has a cockpit's instruments, and the card and the weather are windows of the page.

- A picked plane is followed past the edge of the screen. It went off the board's list once it flew farther
  than the board asks its servers about, and its card went with it, on the board and on the site's map. Now
  the picked plane stays on the list however far it flies, and when it gets to the edge of the screen, nine
  tenths of the range from the middle, the board moves the middle half a range ahead of it, at most every 10
  seconds: it asks for the planes round there and makes its map there, which takes a few seconds. Home stays
  home: the distances and bearings shown are from home and the lists go from the nearest to home, home's mark
  is where home is, and the LED's plane near is near home and its emergency round home. What the LED lit for
  them stays lit while the middle is far from home. The watch list waits for home's sky meanwhile, so a
  watched plane near the followed one does not come IN RANGE. A plane picked on the site's map is picked on
  the board too, one picked on the board is followed on the map, and the board's window on the site goes where
  the board goes, on a page opened or opened again meanwhile too. Let go, or a new home set, and the screen is
  round home again. A watched plane that the board picks by itself as it comes is shown, not followed, till a
  person picks it. On the map Esc leaves the whole window first and closes the card after. Hiding the planes
  there leaves the board's pick as it is, and so does a click on the map, Esc or HOME after that. Tried on the
  core on the PC and in the browser with a made-up board, the boards built with it: not run on one here yet.

- A setting changed on the board, a zoom or a look, no longer lets its picked plane go while the site is open.
  The board's window on the site emptied its sky each time the board said its settings, found the picked plane
  gone and told the board to let it go.

- A plane's card on the map has its instruments, as a cockpit's panel has them: the airspeed, the attitude,
  the altitude, the heading and the vertical speed, with warning lights in the sixth place. They show what the
  board sends of the plane: its altitude, its climb, its track and its speed, and its airspeed and Mach where
  its source has them. No source the board reads sends a plane's bank or pitch, so the card works them out
  from its turn and its climb, as it works out the airspeed from the ground speed where that is not sent, and
  says so under them. The lights show an emergency code, a close pass, a plane on the ground and a signal
  lost: a red one lights MASTER WARNING and an amber one MASTER CAUTION till it is pressed. Half a minute with
  no word of a board's plane drops the instruments' red flags, a minute where the board reads Flightradar24,
  which answers every 20 seconds or more. They follow the map's units and its night, when their marks are lit
  from behind. On a short map they shrink and the card scrolls. Tried in Chrome on a PC and at a phone's size,
  with the made-up planes and a made-up board's.

- On the site a picked plane's card and the weather are windows of the page, as its other windows are. They
  open over the map where the map has them, are dragged anywhere on the page by their bar, put away in the
  corner or made big, and made big the instruments fill the window. Scrolled out of sight, the map keeps them
  going and does nothing else meanwhile. With the map over the whole window, and on a phone, they are the
  map's own again. On the map alone the card is dragged by its head, and a double click there takes it back to
  its corner. The map alone is the whole window already, so its button for the whole window did nothing there:
  now it takes the whole screen, and Esc gives it back. The instruments are drawn on the screen's own pixels,
  one for one, their figures on whole pixels and those of the airspeed and the climb a size bigger, so they
  stay sharp at any size of the card and any zoom of the page, and a closed card no longer leaves them drawing
  for no plane. With no board the map says that a board is what shows one's own planes. Tried in Chrome on a
  PC and at a phone's size, the whole screen with the browser's side of it made up.

## 0.18.2 (beta)

A board's window on the site shows its desktop and goes from app to app with the board, both ways.

- A board's window on the site shows the desktop as the board does, and the app the board is on: open SKY
  on the board and the window opens SKY, tap SHIPS in the window and the board opens SHIPS too, the house
  brings both back to the desktop. The board tells the site which app it is on, the lines to its servers
  that the desktop's tiles show (what was asked, what came back, how long ago) and the ships it has, so the
  window draws the board's own ships, not made-up ones. WIFI SCAN stays on the board: what its radio
  hears is not sent, and the window says it is on the board only. A board on 0.18.1 or older keeps the
  window of its own version, on the radar as before. Tried in the browser against made-up boards (the
  2.8" CYD and the 4.2" e-paper), and run on the 4.2" e-paper here over its cable: it says its app, after a
  GET too, takes the one the page opens without saying it back, sends its servers' lines and its ships. The
  touch boards are built with it, not run on one here.

- The 3.5" RPi LCD (ILI9486 on OWLOSAirQuality) gets a window of its own: it has no touch, so no desktop,
  and the window it shared with the 3.5" CYD now has one.

- The radar on the site without a board has the desktop too: the house in its corner opens it, and SHIPS
  there shows made-up ships round the demo sky, as a board without WiFi does.

- A board still on its first home, New York's harbour, says so. The word under the owl on the desktop is
  SET YOUR HOME in place of ALL ANSWERING, and a tap on it opens the keyboard for the home: a ZIP code, a
  town or a point, then FIND. FIND or CANCEL show SET's DATA with the HOME row, BACK the desktop. An owner
  of a 7" CrowPanel could not find where the home is set and saw the planes and the weather of New York.
  No WiFi, or a server that fails, still says that first. The round boards say SET HOME beside the WiFi's
  bars and take their home from the site, as before; the 4.2" e-paper says SET HOME under the owl. The
  site's demo without a board does not say it: its home is no one's. Drawn on the PC for the 3.5" CYD, the
  5" Advance, the round 1.28" and the 4.2" e-paper, tried in the browser with a made-up board, and the 7"
  CrowPanel built with it: not run on one here yet.

- The site opens on a map of home: the planes, helicopters and ships round it in 3D, by night or by day,
  with the weather in a window of its own, the sun, the moon and the stars. Without a board it shows New
  York's harbour or Trenčín with made-up planes and ships; with one it goes to the board's home and shows
  the board's own planes and ships, and the plane picked on the board. A click on a plane or a ship gives
  its card, and a board's real ones can be looked up from there: adsb.lol, ADS-B Exchange, Flightradar24,
  Planespotters, MarineTraffic, VesselFinder or Google. The left mouse button turns the map, the right one
  moves it, the wheel comes nearer once the map has been clicked (on the whole window at once); on a phone
  a finger turns it. The map is as wide as the board's range: some 8 km round home at 5 km, some 300 km
  at 200. A plane or a ship followed out to the map's edge takes the map along with it, and a click on the
  map brings it home again. The console's `map` command does it all too. The map steps its effects down on
  a slow graphics card. The picture of the way from a plane to a board, that stood at the top, is under How
  it works, a window to move. Tried in Chrome on a PC and at a phone's size, with a made-up board.

## 0.18.1

A desktop of six apps on the flat touch boards and the 4.2" e-paper, and of four on the round touch boards: ships, the stars and a WiFi scanner join the radar, the map and the weather. One more round board, and three boards people asked for.

- The flat touch boards open on a desktop. Six apps stand on tiles round the owl, each with the server it
  asks and how that server is doing: RADAR, MAP, WEATHER, SHIPS, SKY and WIFI SCAN. A line from the owl to
  each tile shows every question go out and every answer come back, the golden spiral measures how long
  the board has been up, and the sun and the moon stand on the owl's compass. A tap opens an app on the
  whole screen, the house in the top right corner brings the desktop back, the gear opens SET. Run on
  the 2.8" and the 3.5" CYD here. The other flat touch boards (the 3.2" CYD, ES3C28P, FNK0104N,
  CrowPanel Advance 2.8", ESP32-4827S043, NM-CYD-C5, ZLX-ESP32-2) are built with it, not run on one here.

- The desktop on the 5", 7" and 10.1" boards too: the CrowPanel Advance 5.0, the CrowPanel 5" and 7", the
  Guition JC8048W550 and JC8012P4A1C, the M5Stack Tab5 and the Waveshare 7 and 7B. The same desktop and
  apps as on the 3.5", drawn half as big again or more, the radar's sweep still on the moving layer. New:
  not run on one here yet. On the Tab5 and the JC8012P4A1C WIFI SCAN says it cannot listen: their WiFi is
  an ESP32-C6 beside the P4, reached through ESP-Hosted, which does not pass listening on.

- The desktop on the 4.2" e-paper too, the colour desktop thought again for paper in the panel's four greys.
  The ground is the owl's light: white round the owl, falling off to the golden ellipse and darker past it,
  each tone a fine pattern of the two greys either side. Each app is white glass in an instrument's bezel
  ruled in whole pixels, straight edges and 45 degree cuts so no edge goes in steps: a black rule, a light
  grey band, a black rule, the band black at the corners, a black step standing out on two edges; what is
  round or curved and the letters have their edges in the greys. The pictures are the colour desktop's
  drawings in the four greys, the sky a dark dome with white stars. The owl is a halftone ball on its compass
  with the sun and the moon. What changes is black and white on white, which the panel draws without a whole
  print: the app the dial is on (the rule round its glass three deep, its line black, the owl looks at it),
  what came, the planes, the clock, the gold the time up has lived. Each app says its server and how it is
  doing. The dial goes from app to app and the strip at the right edge names the apps before and after it, a
  press opens one, MENU shows ABOUT. In an app MENU and EXIT go back to the desktop; EXIT first lets a picked
  plane, ship, star or network go. MAP is the printed CLASSIC map. SHIPS prints the ships black on the radar,
  their list beside it, the dial pressed picks the nearest and then the next. SKY is its colour page printed
  in greys: as a partial refresh cannot print greys it is printed whole, every five minutes and after a key.
  WIFI SCAN is drawn for paper in black lines on white: the waves a range of ridges, the busy channels boxes
  in lines with what the board heard solid, the list and the picked network's dial in black. It moves every
  5 seconds drawn on top, no whole print but for another page and every 10 minutes. The dial turns the pages
  of both, a press picks the highest star or the loudest network. Tried here on a 4.2": the desktop printed,
  the dial from app to app, the radar opened and closed, WIFI SCAN's pages and its card, each printed whole
  once and then drawn on top with no grey left wrong.

- The desktop on the round touch boards too, the 1.28" CrowPanel and the ESP32-2424S012C, as a watch face:
  the owl in the middle and four dials round it, SKY at twelve, RADAR at nine, WEATHER at three and MAP at
  six. Each dial has its name over its picture and what its server says under it, SKY the hour, its rim
  in that server's colour, burning at its four corners. The golden spiral and the ring through the dials
  measure the time up; in the gaps over the top dials stand the WiFi over how the servers are in a word,
  and the gear. The owl's card holds the colours, so in an app the row a tap on nothing brings starts with
  a house now, the way back to the desktop; holding BOOT goes back too. The buttons wear the desktop's
  glass. SHIPS and WIFI SCAN come to the round glass later; till then the round boards ask no server for
  ships.
  Run here on a 1.28" CrowPanel: the desktop, RADAR, WEATHER, MAP and SET opened and closed by touch. The
  ESP32-2424S012C is built with it, not run on one here.

- The round desktop draws four times as fast on the 1.28" CrowPanel, about 5 frames a second, was 1.5. Its
  ESP32-C3 has no floating point unit, so on it the lines and the rings work out their pixels in whole
  numbers; the curves have half the pieces on the round glass, and each dial's frame is worked out once
  when the desktop opens. The apps on it draw faster too. The NM-CYD-C5 and the ZLX-ESP32-2 have no
  floating point unit either and get the same lines and rings. Every other board draws as it did.

- SKY on the round glass: the dome is the whole glass, the compass round it. A tap on a star or a planet
  brings its card under the zenith, or over it when the one picked stands low; a tap on the card goes to
  the next one up. On the dome a finger always finds a star, so a tap on the compass's ring brings the
  row: the house, then NOW, SUN and MOON, each a card with what the panel says on the flat boards. A
  finger turns the dome, and the board keeps the way it was turned. Run here on a 1.28" CrowPanel, the
  taps said on its console: about 5 frames a second. The round boards' app is 72 KB bigger with the
  stars; the 1.28" CrowPanel has 100 KB of its 1.5 MB left.

- The round 1.28" CrowPanel keeps 448 KB of map tiles in its flash, was 640: its app has 1.5 MB now, was
  1.31, for what 0.18 adds. Tiles it kept before are found again where they were.

- SHIPS: the ships round home on the radar's scope, from Open Waters' AIS (open data, no key, named on
  the screen). They are asked only while SHIPS is open, every 30 seconds, and a tap on one shows its
  card. Between answers a ship under way moves on along its course for a minute at most, and when the
  next answer comes it slides to its new place, so it never jumps back. Run on the 2.8" and the 3.5"
  CYD here.

- SHIPS can look round a point of its own, for a home far from the sea: SET's SHIPS AT takes a port, a
  town or a point on the keyboard, and HOME under the keys takes it back round home. The site's settings
  and its console (ships PLACE, ships home) set it too; the map and the name in the corner follow it.
  While SHIPS looks round home the two share one scope: on SHIPS the planes stand faint under the ships,
  and on RADAR and MAP the ships stand faint under the planes, asked every 30 seconds while those are
  open. Round a home with no ships near it they are asked every 10 minutes. A board short of memory for
  that second question does not ask it. An answer cut short is not taken for the whole: the ships before
  stay, said to be old. Run on the 2.8" and the 3.5" CYD here.

- SKY: the sky over home now, worked out on the board from its clock and home alone, no server asked.
  A round chart with the zenith in the middle and the horizon its rim, north up and east on the left as
  on a star chart: held over your head, or turned so the way you face is at the bottom, it is the sky
  you see. On it the sun, the moon in its phase, the five bright planets and the ecliptic. The dome
  takes the sky's colour at the hour, blue by day, the sun's glow low down at dusk and dawn, dark at
  night, and a planet shows as bright as it can be seen then. The panel says what part of the day it
  is, how long till sunset, the dark or sunrise, the moon's phase and what is up now; a tap on a body
  or its row shows how high it stands, which way, when it sets or rises and how far it is. The places
  agree with JPL Horizons to a few minutes of arc, the risings and settings with a scan of the sky
  minute by minute to half a minute; far north and south a moonrise or a moonset is missing on a day or
  two a year. Run on the 2.8" and the 3.5" CYD here.

- SKY has the stars: the 525 brightest of the whole sky, to magnitude 4, about half of them up at any
  time, each as big as it is bright and in its own colour, and the figures of 74 constellations between
  them. They come out as the sky darkens, the bright ones first, and a bright moon takes the faint ones
  away; by day the brightest stay, paler, where they stand behind the blue. The best known
  constellations have their names on the dome. A tap on a star lights its constellation and shows its
  name, how high it stands, which way, when it sets or rises and how bright it is, and NOW lists the
  brightest stars that can be seen under the planets. Worked out on the board, no server asked: the
  places agree with the US Naval Observatory's almanac to a twentieth of a degree. The places and
  magnitudes are from the HYG database (CC BY-SA 4.0), the figures are our own. Run on the 2.8" and the 3.5" CYD here.

- SKY's dome turns under a finger, so the way you face can stand at the bottom; the board keeps it
  turned, and let go within a few degrees of north it is north up again. Three buttons under the panel:
  NOW, what is up now as before; SUN, the day's sunrise and sunset, how long the day is and how much
  longer or shorter than the day before, noon and how high the sun stands then, dawn, dusk and full
  dark, and a strip of the day from midnight to midnight in the sky's colours with now marked on it;
  MOON, its phase, how much of it is lit, its age, its rising and setting, the next full and new moons,
  and the moon drawn as it is now. The times are in home's own clock once the forecast has told it,
  in UTC till then. A new console line for tests, OWLOS DRAG x0 y0 x1 y1, draws a finger across the
  screen as OWLOS TAP taps it. Run on the 2.8" and the 3.5" CYD here.

- WIFI SCAN: the 2.4 GHz air round the board, from its own radio. It only listens while the app is open,
  sends nothing to the networks it hears, and no name it hears leaves the board. The board stays on its
  own WiFi meanwhile: it goes to one channel for an eighth of a second, comes back, and goes to the
  next, all 13 in about three seconds, and the planes keep coming, an answer a second or so slower.
  It opens on BUSY, a column a channel, how much of the time it is taken, with the rounds before standing
  in rows behind: solid is what the board hears itself, pale what the routers there say of their own
  channel. WAVES stands every network on its channel, one behind another, as high as it is loud and as
  wide as the channels it takes; a tap on a wave picks its network, a tap on a channel's number shows who
  is on it. LIST has them all, with the channel, the lock, the WiFi's number and how many devices are on
  it where the router says. The panel names the quietest of channels 1, 6 and 11 and where your own
  network is. Networks with no lock or an old one (WEP, WPA) are amber, your own has the
  colour of the map's pin. A picked network's card has its last minute round a dial,
  a petal a second, with a hand at now. FIND is for walking up to it: the last minute is a golden spiral
  of columns, now the nearest, that winds in to the network itself, a light with its name over it that
  grows as you come closer, with how loud it is in big figures and warmer or colder. How far it is is a rough guess from
  how loud it is. Run on the 2.8" and the 3.5" CYD here.

- On the boards with the desktop the grid behind the screen stops at the side panel, so its lines no
  longer run through the words. WEATHER, with words all round its dial, has none.

- The labels of the planes and the ships on CLASSIC, the light map, are paper as everything else there: a white card,
  with a bar and the name in the colour of the height or of the ship's kind, deep enough to read. The picked one's card is
  that colour. They were black cards.

- A new board looks at New York's harbour till it gets a home, 5 km round it, where there are ships and planes at any
  hour. It was Trenčín, Slovakia, which has no sea. The first home set on it starts at 50 km, as before. A board keeps the
  home it has; one that never had a home nor any setting changed moves to New York.

- The pin on home is red on the maps, on every board, in the themes ARCTIC and PHOSPHOR. It was magenta.

- SET's ON SCREEN on the boards with the desktop: what lights the LED lights the house at the top right in
  every app, and on the desktop the owl's rim. They have no look's button.

- The moon is drawn as it is seen south of the equator too, a growing one lit on the left: on WEATHER, on
  every board, as on the desktop and in SKY.

- A watched plane that comes in range while WEATHER is up is no longer picked behind it. The weather's LIST
  button was that plane's WATCH then, and a tap on it took the plane off the list.

- MAP on the desktop is dark or light: a button beside the house turns the dark map into CLASSIC, the
  light one, and back. The board keeps which, so the MAP tile opens the one left up even after RADAR or
  WEATHER was open between; CLASSIC chosen on the site counts the same. Before, CLASSIC came up only
  when it had been the last look, and once RADAR was open it was gone from the board. Run on the 2.8"
  and the 3.5" CYD here.

- MAP shows the planes or the ships: a second button, left of the dark and light one, turns one into the
  other. With the ships on it the planes stand faint under them, the panel lists the ships and a tap on
  one shows its card, as in SHIPS; the button shows what a tap brings, a ship or a plane. The board
  keeps the choice, and the MAP tile opens it. On the light map the ships have a dark edge, and whichever
  stands faint is dark there: it was too pale to see. Run on the 2.8" and the 3.5" CYD here.

- The desktop, SKY and WEATHER let the map go while it is not on the screen, and RADAR, MAP and SHIPS
  make it again from the kept tiles as they open, in two to four seconds, a little longer right after
  power on. The map is most of the memory a board without PSRAM has, and held under the desktop it left a
  request too little: on the 3.5" CYD six planes requests in four minutes failed, and the WiFi ran out
  of buffers while the ships came. The table of the radar's beam is now kept only while the radar is shown,
  the ships are asked for only as far as the map shows, and the classic ESP32 boards check a server's
  certificate as before but no longer keep it while the answer is read. Over a round of all the apps the
  least free memory on the 3.5" CYD was under 1 KB and is now 10 KB. Run on the 2.8" and the 3.5" CYD here.

- The map's PNG reader borrows the planes reader's buffer while it reads a tile, idle just then: a tile
  needs 27 KB of the heap instead of 37 KB on the boards without PSRAM.

- The M5Stack Tab5's WiFi radio no longer sleeps between the router's beacons, as on the Waveshare 7"
  boards (issue #23). An owner's Tab5 joined the network and had its address, but never had an answer
  when it looked a name up, so no map, planes or weather came. Its radio is a second chip, an ESP32-C6,
  and the log now says whether it took the setting. Not run on a Tab5 here.

- When no server has answered for two minutes while the WiFi says it is up, the board leaves the
  network and joins it again, asking the router for its address and DNS once more. The next time it
  waits twice as long, up to half an hour, so a network whose way out is down is not left every two
  minutes. An owner's Tab5 on the 0.18 beta had planes for 20 seconds, then every name lookup failed
  and it never joined again (issue #23). Every board has it. Tried here on a 2.8" CYD whose every name
  lookup was made to fail: it left the network, was back on it in 6 seconds, waited twice as long the
  second time, and had planes as soon as the names answered again. Not run on a Tab5 here.

- A build for the 1.28" round ESP32-2424S012C (`2424s012c`): ESP32-C3, GC9A01 240x240 IPS, the CST816's
  capacitive touch, its light on a PWM pin. Written and run on the board by johntheweegie (pull request
  #24, issue #22): the picture, the touch and its alignment, the WiFi and the planes work there.
  Experimental, not run on one here.

- A build for the 2.8" Wireless-Tag WT32S3-28S PRO (`wt32s3`, issue #26), also sold as AITRIP 2.8" ESP32-S3:
  ESP32-S3 (N8R2, its PSRAM on four lines), ST7789 320x240 IPS on an 8-bit parallel bus, FT6336U capacitive
  touch. The radar's first screen on a parallel bus: the same commands and strips as on SPI, through
  esp_lcd's i80 bus. The screen and the touch share one reset, so the touch is asked only after the screen
  has let it out. The pins come from the maker's datasheet, as the issue gives them. Experimental, not run
  on one here.

- A build for an ILI9488 3.5" wired by hand to an ESP32-S3 (`ili9488s3`), as a member of the group has
  one: 480x320, the XPT2046's resistive touch on four pins of its own. The ILI9488 takes no 16-bit pixels
  over SPI, so the picture goes out in 3 bytes a pixel, 18 bits; the screen's reset is a GPIO the firmware
  now pulls; the touch has no pen wire, so every sample asks it. BGR first, RGB behind BOOT. The pins are
  read from the asker's drawing. Experimental, not run on one here: at 27 MHz about 7 frames a second at
  most.

- A build for an ESP32 board with a 1.9" ST7789 170x320 IPS screen and no touch, HW-656 on its back
  (`hw656`): 320x170 lying down, the smallest layout the radar has. Its 170 rows sit 35 in, in the chip's
  240. BOOT alone, as on the RPi LCD. On a glass this short the weather's panel has no buttons, its rows
  go down to the foot with the UV only when it is high, and the pressure page's title and boxes leave out
  what does not fit; every other board's picture is pixel for pixel what it was. The site connects it
  through a twin of its own size. The screen's pins are printed on the board; the backlight on GPIO 32
  comes from a sketch for a board with the same screen pins, not seen on this one. Experimental, not run
  on one here.

- The Waveshare 7B's screen and touch come back when its expander loses its lines (issue #21). An
  owner's log showed the small chip that holds the panel's supply, its reset and the touch's reset
  set all of them low in the middle of backlight changes while it still answered: a black screen and
  no touch until the power went off. The radar now reads those lines back after each change of the
  light and every 10 seconds, and when they are lost it sets them again and starts the panel and the
  touch over; the log counts how often. A change of the light also writes that chip half as often.
  Not run on a 7B here.

- On the Waveshare 7B a new BACKLIGHT is set at once, in one write, not faded in 10% steps (issue #21).
  The owner's log on the beta: the chip answered every step of a fade and still left some undone, so the
  light came late or stayed where it was. Not run on a 7B here.

- Fixes from a code review of the beta. SHIPS' keyboard has its own heading, SHIPS: it read past the end
  of a list and showed CANCEL there. On the boards without PSRAM an answer that breaks off half way is no
  longer taken for all of it: the planes, the weather and the ships keep what they had and ask again, as
  the boards with PSRAM did. A WiFi network with a password is joined at WPA2 or better, so an access point
  of the same name with weaker security beside the router is not taken; a router that has only WEP or the
  first WPA still is, a few seconds later, once it has said so. A SET whose home is not on the Earth now
  changes nothing; before, what came ahead of that check was kept. A console line longer than 1023 bytes
  is dropped to its end, where its tail ran as a line of its own. A letter past the first 65536 in a name
  comes in whole, `\u0000` is left out, and a number in a SET must be a number in tens. The log says when
  the flash refused a setting. Run here on the round ESP32-C3: it joined at WPA2, and a build made to ask a
  WPA2 router for WPA3 heard the refusal, let the router in at what it has and joined; a SET whose home was
  off the Earth and a line of 1100 bytes changed nothing on it.
- The site, for people new to these boards. The first page names the board most people start with. The
  browser's list of ports closed with none picked says why that may be: a cable that only charges, the
  CH340 driver, BOOT to hold. A board that does not answer, or a flash that stops, says to hold BOOT while
  plugging it in. The cards say the names printed on the 2.8" and 3.5" CYDs, and that the name is on the
  back of the board. Erase says to tick it for a new board. A board flashed with another board's firmware,
  its screen dark, was taken for that board, and only BOOT held while plugging it in brought the cards: its
  BOARD tab has Current firmware on board and CHANGE IT, the cards of its chip at once. The note under a
  board's picture says how to press the crosses (a fingernail on a resistive screen, a finger on a
  capacitive one), where the WiFi goes, and when a board has not joined its WiFi to check the password and
  that the network is 2.4 GHz; SETUP says it beside the WiFi's name. VIEW says in a few words what each
  look and switch does. STABLE and BETA are told apart in a line wherever both are offered. The cable's
  USB chip left the bar, and PORT is MESSAGES. Tried in the browser against made-up boards: a 2.8" CYD
  picked again as the 1.9" HW-656 let its cable go and the flasher took the port.
- The site's settings in the board's own tabs: VIEW, DATA, UNITS, RADAR, LED (ALARM on a board without one)
  and BOARD, a row a setting with the board's words under its name. DATA has the WiFi, home and SHIPS that
  were SETUP. The rows the site did not have are there now, each a `set` word in its console too: MAP UP,
  TOUCH, LOWEST and HIGHEST, AUTOPILOT, BEAM STEPS, LOST PLANES, MAP, LABELS, ON GROUND, where the planes
  come from, FREE SERVER, WATCH, COUNT ME, the distance and height units, and the LED's events, HOW NEAR,
  BRIGHTNESS, HOW LONG, TEST and RED ON. A line above the tabs finds a setting by its name or the words
  under it, in every tab at once. The window made big shows every tab side by side and the picture keeps its
  size. Tried in the browser against made-up boards: a 2.8" CYD with its LED, a round board with ALARM, and
  the demo.
- The firmware says FREE SERVER and whether TOUCH aligns its screen (`server`, `touch` in GET), and takes
  them in SET: `server` picks the free server asked first, `touch` shows the crosses, as SET's own rows do.
  Run on the 2.8" CYD and the 1.28" round: after `server` 1 the next request went to adsb.fi, after 0 to
  adsb.lol, and `touch` showed the crosses until SKIP.
- FREE SERVER, the board's own row too, did nothing until a restart: the board kept asking the server that
  answered last and read the setting only once. Now the one picked is asked at once, and when it fails the
  other backs it up, as before.
- A board's window on the site shows its screen with the radar of the version the board runs, not the
  newest one for every board. The site keeps each version's radar as it keeps their firmware, 0.17 the first.
  A board on a version it has none of gets the next one's, and its window says so. Tried in the browser
  against made-up boards on 0.16, 0.17 and 0.18.1, and one moved from 0.17 to 0.18.1 and back.

## 0.17

A page beside the weather's dial, the plane's type in its label, a smooth sweep on the 5" CrowPanel Advance, looks that take turns, three new boards, one of them e-paper.

- The weather's dial has a new page beside it on the 2.8" and 3.5" boards, in place of the panel: a
  column that follows the circle's curve. The clock and the date at its top, then how it feels, the
  humidity, the air and the next sunrise or sunset; a warning in the one bright colour, a storm ahead;
  a barometer, its needle at now, a thin hand where it stood a day ago, a mark where the forecast takes
  it, and in red how far it falls by when. On the 3.5" a wind rose of the next day beside it and the coming days
  at the foot; the 2.8" fits the same into less room, the wind as a row. On every colour board the
  clouds round the dial are puffs, as many as the sky has.
- The plane's type in its label (issue #12): SET, RADAR, TYPE puts `B738` where the label said the height.
  A plane that has not said its type keeps its height there, and its colour says the height either way.
  Off until set; GET and SET `type`, a chip on the site's VIEW tab and its console's `set`. Kept on the
  board by itself: a board flashed back to an older version keeps its other radar options.
- The sweep turns smoothly on the 5" CrowPanels (an owner's report), the Advance 5.0 (`crowadv50`) and the
  plain 5.0 (`crow50`): they have the moving layer Michael Caldwell-Waller (chipguyhere) wrote for the
  Waveshare 7" boards. What stands still is drawn only now and then, and the sweep, the planes and the
  compass ring go over it as the panel is fed, so the sweep turns at the panel's own rate. Up to 0.16
  these boards drew the whole picture again for every frame, a few frames a second, and the sweep moved
  in steps. Experimental: no such board here. An owner runs the Advance build and finds the sweep very
  smooth; the plain 5.0 has not run it yet. The touch keeps the alignment
  it had, the colours their order; picking the other order by BOOT or from the site now restarts the
  board. The Guition 5", the 7" CrowPanel and the 4.3" keep the old way for now.
- The Waveshare 7" dims with the backlight mod an owner described (issue #15): a wire from GPIO 6, the J8
  connector's sensor pin, to the feedback test point of the backlight driver, nothing taken off. SET, VIEW,
  DIMMING, GPIO 6 (or SET `bl_pwm`) puts a 25 kHz PWM there, above hearing, and BACKLIGHT and NIGHT then
  dim the screen: the duty is the light, SET's 10% is 10%. The expander still turns it on and off. Off until
  set, and only on the Waveshare 7 build: without the mod GPIO 6 is a sensor's input. The first beta build
  had it inverted and at 5 kHz, where the coil sang; the mod's owner ran it and set it right.
- BACKLIGHT and NIGHT go down to 5% and 2% as well, for a dark room (issue #15: 10% was still too
  bright at night). On every board whose light turns down; the steps a board has kept stay as they were.
  The first build had 1%, where the Waveshare 7's light went out; its owner asked for 2%, and it went
  out there too. So on the Waveshare 7 the light never goes under 5%, what its backlight driver holds:
  its 2% is as light as its 5%. The other boards keep 2%.
- On the Waveshare 7B the light keeps SET's BACKLIGHT (issue #21). A check every 10 seconds, left from the
  first 7B tests, wrote it full again, so a step held for a few seconds and then jumped.
- A build for the 3.2" CYD, ESP32-2432S032 (`esp2432s032`): ESP32, ST7789 320x240 IPS, in its R, C and N
  versions. Experimental: the pins come from the maker's schematics and demos and from the board files in
  rzeldent/platformio-espressif32-sunton, and it has not run on one yet. They are the 3.5" CYD's pins
  with another screen, so the 3.5" build gave a garbled, flickering picture on it. RGB first, BGR behind
  BOOT, inverted as an IPS panel is, the screen's bus in SPI mode 3 as the maker drives it.
- A build for the 3.5" Freenove FNK0104N (`fnk0104n`): ESP32-S3, ST77922 480x320 IPS on QSPI, the screen
  chip's own touch, a WS2812 LED. Written and run on the board by LazyManJoe (pull request #17, issue #16):
  the picture, the colours and the touch work there. The glass stands, so each strip of the picture is
  turned on its way to it. The touch reads its whole table every time, and counts a finger lifted only
  after 80 ms of nothing, or one tap gave two letters. Experimental, not run on one here.
- The 4.2" Elecrow CrowPanel E-Paper (`epd400`) on the site: ESP32-S3, SSD1683 400x300 e-paper in 4 greys,
  a dial and two keys. Its screens are drawn for paper: CLASSIC with the map in greys, RADAR, and the
  WEATHER's three pages, printed whole when the screen changes, the planes over it every few seconds.
  The strip at the right edge says what each key does. Run here on one for weeks; its build was in the
  0.17 beta's code, now the site flashes it, with its own picture beside the settings. The 5.79" one
  (`epd792`) is built too and not run on one yet: not on the site.
- The look's button goes both ways (an owner's idea): its right half to the next look, its left half back
  to the one before, an arrow at each end. Going back is one tap, not a whole round. The button is a
  little wider, to the left, so WEATHER and CLASSIC keep their size beside the arrows. Boards without
  touch keep the button as it was.
- The weather and the look take turns by themselves (the same owner's idea): SET, VIEW, WEATHER FOR (off,
  1, 2, 3, 5 or 10 minutes) and LOOK FOR (1 to 60 minutes). The weather comes on its dial for its
  minutes, then the look that was up, RADAR, MAP or CLASSIC, for its own, and round again. A touch,
  BOOT, a key, a picked plane or another page starts the count again; a look changed by hand, on the
  board or from the site, is the one it goes back to. Without a forecast yet the look stays. Off until
  set; GET and SET `wx_for` and `look_for`, the site's VIEW tab and its console's `set` too. Kept on
  the board by themselves: a board flashed back to an older version keeps every other setting.
- The LED lights again. Since 0.16 a counter named like the brightness hid it: each event's colour went
  out at its place in the order instead, an emergency at nothing and the rest at 1 to 6 of 255, and
  only TEST lit it.
- What lights the LED lights the screen too (an owner's idea: the CYDs' LED is on the back, out of
  sight): the look's button fills with the event's colour and blinks with it, its name in dark letters;
  the round glass lights its rim. SET, LED, ON SCREEN, on by itself; GET and SET `led_screen`, a chip
  on the site's VIEW tab and its console's `set`. The boards with no LED get the same rows on an ALARM
  tab (the round glass under DATA), so their screens say an emergency, a watched plane or a weather
  warning now too. A blink shorter than 0.4 s is 0.4 s on a screen. Not on e-paper.
- SET has a small picture beside each setting, drawn in lines as the radar is, so a row is found before it is
  read: rings for RANGE, a sun for BACKLIGHT, a moon for NIGHT, a plane on the ground for ON GROUND. Each is in the
  theme's colour with one accent from the site's palette, fitted to the board: the site's five colours brought to
  one lightness, a little under the theme's own, a red in place of the pink. A switch says its state in its word:
  ON in green, OFF dim, an LED event's ON in the event's own colour. A light's percent has a bar under it, plus is
  red and minus blue. The round glass keeps its rows as they were, it reads well as it is; e-paper keeps its greys.
- SET, VIEW, CARDS (issue #20): SOLID keeps the cards under the writing on the map dark and whole, as since 0.16.2;
  CLEAR shows the map through them as up to 0.16.1: the planes' labels, the degrees, OpenStreetMap's name, and the
  ring's numbers on no card at all. SOLID at first. GET and SET `cards`, a chip on the site's VIEW tab and its
  console's `set cards=on`. Kept on the board by itself, as TYPE is.
- From an owner's notes (issue #14): TYPE, DATA BLOCK and AUTOPILOT change the labels on MAP and CLASSIC too,
  where up to 0.16 they said the height alone and the options seemed lost. On the square maps, the panel slid
  in moves home to the middle of the part left beside it, as the radar's scope does; it stayed under the
  panel's edge. SET, RADAR, SWEEP: the radar's beam FULL as up to 0.16, DIM (its line, its glow and the
  ground it lights at about a third) or OFF, the ground lit evenly and the planes steady. GET and SET `sweep`,
  chips on the site's VIEW tab and its console's `set sweep=dim`. Kept on the board by itself, as TYPE is.
  Not on e-paper, which has no beam.
- The picked plane's panel names its airline under the type, from the callsign's first three letters: DLH4AB
  is LUFTHANSA (issue #14). About a thousand airlines, the ones OpenFlights' airline database (ODbL 1.0)
  marks as flying, a few out of date codes set right by hand, no Russian ones, the names in English letters;
  kept on the board, no server asked. A long name is cut at a word on a small screen, SWISS on the 2.8". `tools/AirlineBake` makes the
  table, `core/airlines.c`; about 20 KB of flash.
- The site's history at the bottom of the page: TOWER is now OWLOS Git Tower, our own project, in a frame,
  reading the site's own history; FORKS takes the place of CODE, the repository's forks on a scope of their
  own, how far each is behind, its own commits and its pull requests. The map of boards opens in a window of
  its own, and its table colours each board by its chip, its flashes by version from the newest, the
  brightest, to the oldest, and the boards online now.
- The picture at the top of the site on a phone: the history window's frosted glass, placed against the page
  instead of its window, lay over it and blurred it; a page opened in a tab behind, with no size yet, left it
  empty for good; and it made its boards' little screens again about 120 times a second while in view. All
  three mended.
- A pass over all the code before the beta, and what it found mended:
  - A map tile whose row said a filter PNG has not wrote past the end of the decoder's row. The tile is
    kept, so a broken or made-up one crashed the board at every start. It is now refused like any bad tile,
    and the decoding stops as soon as the picture is out.
  - The site checks that a build is for the chip on the cable before it writes anything: picked from the
    list of all boards, an S3 build could be written into an ESP32, and the board stayed dark.
  - What a device says when the site asks who it is is taken only in its own shape. A device could put
    markup there, and the page kept and ran it at every visit.
  - FORGET on the site's SETUP tab quotes the network's name: one with an apostrophe failed, and a name
    with a `;` in it ran what came after it in the site's console.
  - The forecast's reader stopped on a cut answer only after stepping past its end. A forecast without all
    its days is refused (the one before stays), as is a pressure outside 800 to 1200 hPa or rain under 0.
  - A plane with no number for its place (NaN, infinity) held its slot for good and lit ANY NEAR. Such
    numbers are now taken as not heard.
  - On the 5.79" e-paper the map was refused tile by tile and every tile was downloaded again each 15 s.
    The 10.1" and the Tab5 left the edges of the square map empty at some ranges: up to 64 tiles now.
  - A tile over 160 KB was downloaded whole every 15 s and held back the tiles after it. It is left out.
  - After 49.7 days on, the board's millisecond clock comes round: the first seconds after power on came
    back (BOOT then switched the 2.8" CYD's screen and kept it), the touch went deaf for a moment, an old
    alarm lit again, and how long the board had run was written to its flash every 10 seconds. None of
    that now.
  - The demo, after days with WiFi, stepped every 5 seconds of them when the WiFi went, all at once.
  - The round glass's alarm rim is drawn as two spans a row, not as a circle of 90 lines in every strip.
  - A forecast more than two hours old is shown as none. With the WiFi or the weather's server gone for
    hours, the warnings spoke of hours already past and NOW stood an hour or more wrong.
  - The map kept 22 rows of a tile while it gathered the names, and walked 3 rows past them, into the
    newest rows' places: holes in tall names, lost accents, bits of letters 22 pixels off. It keeps 25.
  - A setting sent from the site wrote all the settings back as they were when it came, and so undid what
    happened meanwhile: the home's town just found, or a network just picked on the screen, which was
    then gone after a restart. Now it changes only what it names.
  - After the WiFi is lost the board waits 2 seconds before it tries again on a timer, not in the WiFi's
    own task: the other WiFi news no longer waits behind it.
  - The picked plane's conflict line could join two other planes for a second after a plane went.
  - The plane list scrolled past its last row, when planes went, showed an empty page till a drag.
  - The site: the password question of `wifi add` goes with Escape or Ctrl+C (the next line typed went
    to the board as the password); flashing all the boards stops and says so when one fails; a second
    flash waits for the first; a board's picture is not drawn while it is scrolled out of sight, and a
    board's twin starts only when it is wanted (16 MB each); a map tile that never comes is given up
    after 15 s; the page is not published without the radar picture it connects boards through.
  - The map of boards counts a flash only for a version the site has published, and an IPv6 address by
    its /64 in its limit: made-up versions could fill the counts and stop real ones being counted.
  - The 5" Tab5 takes its 92 KB of spare strips only when its picture turner is not there; the RPi
    LCD no longer writes to nothing when its strip found no memory at the start.
  - Faster: the board's settings line is made under the lock and printed after it, and the USB line
    has a 4 KB buffer of its own, so printing no longer holds a core while the cable takes it at
    115200 baud; the weather dial works the sun out for 25 hours, not 360 degrees, every minute; the
    barometer, and every plane, is passed over in the strips of the screen it is not in; the radar
    disc's two tables are made once, not in every strip; on the big boards the watch list's server
    keeps a connection of its own; the 3.5" no longer tries every frame to give its second core
    memory it has not got in one piece.
  - Smaller: the WiFi page and its keyboard are not built where they can't be reached (the round
    glass, the RPi LCD, e-paper), nor the e-paper's keys where there are none: 5.6 KB of the round
    board's short flash.
  - On the boards without PSRAM (the 2.8" and 3.5" CYDs, the round C3) that faster printing and the
    settings line had taken 9 KB of memory for good, and a map tile needs a 16 KB block of it to come
    in: in a busy area the 2.8"'s map never came (an owner's report on the first beta build). There the
    USB line has no buffer again, and the settings line and a SET's copy of the secrets are taken only
    while they are used: 7.5 KB back, and while the tiles come about as much is left free as in 0.16.

## 0.16

WEATHER, the fourth look, your own units, a screen that dims at night, planes that glide, a clearer map.

- A fourth look, WEATHER: the next 24 hours on the radar's own dial, noon at the top and midnight at
  the bottom, a hand at now as a clock has, and in the middle the temperature now over the home's clock.
  Round the edge the sky as it will be each hour, by the sun's height the board works out, the night
  with its stars; inside it the temperature as a loop in the colours of how warm, frost blue to a hot
  red, the clouds, the rain and the wind. The day is there whole from the first moment: no beam goes
  round it, the weather is for reading, and what moves is the weather itself, the rain, the wind, the
  stars. The panel says it in words: now, how it feels, the humidity, the wind, the pressure and which
  way it goes, the air, the UV, the radiation, the rain and the next days, the air and the UV each with
  a little scale under it, best to worst, the step now lit. Its three dots are the radar's, kept for
  both looks: without the panel the dial stands in the middle with those numbers either side of it, a
  warning's in a box that breathes. The forecast and the air are Open-Meteo's, asked every half an hour
  for the home rounded to about 10 km, no key needed. The radiation has no open source for the whole
  world yet: till it has one, the sun's next rise or set stands in its place.
- SET has a UNITS tab: the distance and the height from VIEW, and the weather's, TEMPERATURE in C or
  F, PRESSURE in hPa or inHg at the sea's level or in mmHg at home's height as a barometer there reads,
  WIND in km/h, m/s, mph or knots, RAIN in millimetres or inches. AUTO, the first, is home's country's
  own: the US's Fahrenheit, inHg, mph and inches, the UK's mph, mmHg where it is kept, m/s in the north
  and the east. The board keeps them; the site's VIEW tab and the console (`temp_unit`, `pressure_unit`,
  `wind_unit`, `rain_unit`) set them too. On the round glass they are under VIEW.
- The site has WEATHER too, on its screen of a board and in the demo without one, drawn by the same
  code as on the board. The page asks Open-Meteo for the forecast itself, as the board does, and only
  while that look is up. The board's VIEW tab there has WEATHER beside the other looks, which of its
  pages is up, the warnings and the units. A page turned on the board turns on the site too, and the
  other way round: the board says `OWLOS WXPAGE` and the page's number. A board before 0.16 keeps its
  three looks there.
- Back to 0.15 from 0.16: a board left on WEATHER shows MAP there, and the LED's settings start
  from their defaults. Everything else stays, and flashed to 0.16 again the board has all of it back.
- Behind the dial two more pages, a tap on it to each, or BOOT: the pressure and the temperature as
  graphs on one time axis, 14 hours back on the left and the next day on the right, so now stands at
  about the golden section of the width, in the same place on both, a line up to a dot that pulses.
  Each line is a smooth curve through the hours that never swings past the values it joins, a fill
  fading under it, the past thinner and fainter than what is to come, the weather's pictures on it
  every three hours (six on the round glass), and a half sun on the time's line where the sun rises and
  sets. The pressure's hours of a coming change of 6 hPa or more are amber, with the pressure 12 hours
  ago, now and when the change is done under it. The temperature has its numbers on the line and the
  rain under it in bars, the rain to come falling into them, then when it rains and the strongest gust.
  The day before is a third short question to Open-Meteo, some 2 KB: its pressure, temperature, weather
  and rain. A pressure warning's chip opens its page. WEATHER draws at 17 to 20 frames a second on the
  2.8", its graphs at 20 to 25; on the 3.5" at 8 to 10 and 9 to 11.
- Weather warnings on every look, each one on at first and each one the person's to switch off (SET,
  DATA, or the board's VIEW tab on the site): a storm, gusts from 75 km/h or thunder; the pressure 6 hPa
  up or down within 12 hours, the change the body feels; the air poor or worse; radiation over 0.3
  microsievert an hour near home. A chip under the town's name says the worst of them, amber or red,
  and a tap on it opens WEATHER, where the panel says each in full. One that comes says so on the
  screen for a few seconds and lights the LED's new WEATHER row, yellow. The radiation's waits for a
  source of the nearest station's reading.
- The round board draws its discs in whole numbers: its ESP32-C3 has no floating point unit, and the
  WEATHER look's clouds took half its frame.
- The second core draws half of every look and every page now, not of the radar's only: the weather,
  the two maps, the list, SET and the rest, on the boards that have it: the 3.5", the 4.3", the 5" and
  7" boards and the Tab5 (those four are not run on one here). The 2.8" CYD has it now too: there it
  draws the lower half of each strip of the picture, which wants no memory but its own 7 KB, and the
  radar goes from 9 to 12 frames a second, MAP from 16 to 19 and CLASSIC from 13 to 15. The 3.5" draws
  WEATHER with both cores too, once its maps are read. Its maps stay on one core: they want the
  memory, and their frames wait for the cable to the screen rather than for the drawing. There the
  second core takes its memory only when there is room.
- The screen's light can be turned down: SET, VIEW, BACKLIGHT, in four steps, 100%, 50%, 25% and 10%,
  or from the site, on the board's VIEW tab. The board keeps it. Not on the boards whose light only
  goes on: the round one, the RPi LCD and the CrowPanel Advance 5.0.
- SET, VIEW, NIGHT: the light goes down to 50%, 25% or 10% from dusk till dawn, by the sun over the
  board's home: from when it is 3 degrees under the horizon, about a quarter of an hour after sunset,
  till as long before sunrise. The board works the sun out itself, with the time from the network, so
  no time zone is needed. It never makes the screen brighter than BACKLIGHT. Off at first.
- Fixed: on the 3.5" the square map now and then came up empty for 15 seconds. There was memory
  enough, but in pieces too small for the tile reader, which now takes smaller ones, and 2 KB less of
  it: it keeps a tile's last two rows as long as that tile's rows are, not as long as the widest
  picture's could be. And the 3.5" draws its picture in strips of 6 rows instead of 8, which leaves
  the maps 7 KB more: in 20 minutes of looks and ranges changed every 5 seconds, 153 maps of 153
  came whole. MAP and CLASSIC draw a little slower for it there, 10 and 9 frames a second instead of
  12 and 11.
- Fixed: the 2.8" and 3.5" CYD's touch now and then took one noisy read of its chip for a tap. Now and
  then after a restart the 3.5" went on to the next look by itself, as if its look button had been
  touched. Sometimes it also stopped trusting its pen interrupt and read the chip every frame from then on.
  Now a press counts once two reads in a row say it, 15 ms later than before. On every board the glass
  is not read in the first second and a half after power on, and a press held from then on counts only
  once it has lifted.
- Fixed: on the 5", 7" and 10" boards and the Tab5 a slash in the small capitals lost its top pixel
  where a strip of the picture began just under it: there the slash stands a pixel over the capitals.
- Fixed: when the site knew two boards of one kind, two 2.8" CYDs say, a button in one's window could
  go to the other, often one not on the cable, and nothing happened: its settings, a network to forget,
  its screen, the touch's crosses. The console names such boards with the end of their MAC now, like
  2.8-cyd-1a2b, and every window's buttons reach their own board.
- A board already on the site picks its version too: in its window SETTINGS, BOARD, Version, STABLE or
  BETA, then FLASH, its settings kept. Before, only a new board could pick the beta as it was flashed,
  and a board on the beta had no button back to the stable.
- The planes move smoothly. The board hears where each plane is every 5 seconds from the free networks
  and every 20 from FR24, and flies it on by itself in between; when the next position came, a plane
  that had gone a little wrong jumped to it. Now it slides there, eased at both ends, in two seconds, or
  longer where two would be faster than the plane itself flies: a light one circling does not swim half
  a kilometre sideways. Its nose turns to the new heading as smoothly, where it snapped round. One that
  stood still on the screen, unheard for longer than a guess goes, still jumps to where it is, and so
  does one more than 3 km from where the board had it.
- Each position is placed at the moment the server made its answer. The free networks write that moment
  in each answer, and the board took the moment it asked instead: an answer is made somewhere in a
  question of 2.5 to 4 seconds, never at the same point of it, so each new position came a hundred
  metres or so ahead or behind, and a plane sped up and slowed down with every answer. FR24's positions
  are placed by their own times.
- A plane in a turn flies on round its curve for 5 seconds, and its shape turns with it: how fast it
  turns comes from its last two positions. Then straight on: a turn is often over by the time two
  positions show it, and one flown on further turned the noses more than the planes turned.
- On FR24 the planes stood still for a moment before each answer and then jumped ahead: a guess went 20
  seconds at most, and FR24's answers come 20 seconds apart and a little more. Now they fly on till the
  next one comes, and through one that does not come, 60 seconds, where they went and came back. The
  RADAR look's LOST greys a plane on FR24 after 32 seconds, not 12: it greyed them all between two
  answers.
- Measured on 12 minutes of real sky round a busy airport, replayed through the board's own code as the
  free networks give it: a plane steps back a pixel 0.6 times a minute where the 0.16.1 beta did 6.6
  times, no frame moves it more than 17 m off the way it flew where that beta jumped up to 600 m, and it is
  drawn 54 m from where it is on average, 289 m before. At FR24's pace that beta jumped up to 2.3 km; now
  17 m.
- The map is easier to see on the dark looks. On these screens the land was one or two steps of 32 above
  black and the woods three, where the glass shows next to nothing, least of all from the side: the
  steps of its kinds are now even to the eye, the land and the woods lifted, the water left dark. Water
  and towns have a bright edge inside them, so a coast, a river, a lake and a town stand out by their
  outline: the eye reads where things end more than what fills them. The woods have none, the country is
  woods in pieces and every piece outlined rippled over the whole map. The classic look keeps its own
  colours and outlines only the water, a deeper blue.
- A road, a river or a stream one pixel wide on the map's tiles came out dashed: a point of the map is up
  to 1.4 pixels of a tile and was read at one of them. Now it keeps whichever of its pixels would be lost,
  the road and not the field beside it, and the lines run whole. The names on the classic look no longer
  lose letters the same way.
- The map's own names, the towns and villages, read on the dark looks. The tiles write them dark in a
  light halo, made for a light map, and here they were a dark hole with a glow round it: now the letters
  are near white and the halo dark. They are found by their colours, which OpenStreetMap keeps the same:
  a grey under 100 is a letter, a lighter grey within three pixels of one is its soft edge; read one
  pixel at a time they went to a town, a road or a rail, and a name came out eaten. A letter comes before
  anything else under it, as it does on the tiles.
- Each name is copied word by word, pixel for pixel, as the tiles write it; only where it stands is
  scaled. The tiles write a town's name some 9 pixels high for their own scale, and stretched or shrunk to
  the screen's a stroke came out one pixel here and two there: "Trenčín" read "Trenć'n", its háček an
  accent and its í gone. The thin stem of an í, a lighter grey with no dark pixel of its own, is now part
  of its word, and a name split between two tiles meets itself again. The classic look gets the same.
  The words are gathered in a buffer the board already had for asking OpenStreetMap a town's name, now
  1.1 KB bigger; taken from the free memory beside the tile's own, they cost the 2.8" a third of its maps.
- Light letters on the dark glass looked fatter than the same letters dark on paper, and a small name ran
  into a blot: the soft edge was as bright as the letter. Now it is dimmer, and SET, VIEW, **MAP NAMES**
  says how much: SOFT, half as bright (what a board starts with), THIN, a quarter, or BOLD, as bright. The site's console
  says it as `names`. The classic look is as it was.
- The height legend in the corner of the map and the radar says the height's unit: in metres (SET, UNITS)
  it reads <3KM and <7.6KM, where it read <10K and <25K whatever was set. The colours stay where they
  were, at 10 000 and 25 000 ft.
- The plain greys of a town were taken for an airport's apron and lit up as runways: they are a town now.
- The small roads are quieter the wider the range: from 25 km out the tiles have every lane in the
  country, and whole they were a net over the map.
- The cards under the writing on the map, the planes' names, the degrees, the ring's numbers on the
  radar, the place on the round glass, are solid: the map showed through the letters, more so now it is
  brighter.
- The outlines take some 5 ms a frame on the 3.5" in the MAP and CLASSIC looks, 10 frames a second to 9,
  and nothing to speak of in RADAR; on the round glass a few ms of a frame of 250 or more.
- The site's console writes a board's config as it reads it: each line NAME=VALUE goes to the live board as
  `set` sends it. `echo theme=amber > config` sets one thing, and `cat /boards/a/config > /boards/b/config`
  gives one board all another one has. A line a board does not take, a light that does not dim, is said and
  left; the rest are set. The other files of a board, its info, wifi and log, only show what it says.
- The console's `set` takes as many settings as are given: `set look=radar theme=amber backlight=25 --all`.
  An alias of it is a whole setup in one word.
- A build for the ZLX-ESP32-2 (`zlx2`): an ESP32-C5 board, ST7789 320x240, resistive touch. Experimental:
  the pins come from its maker's pin list and factory test, and it has not run on one yet. Its speaker's
  amplifier is held off.

## 0.15

The plain CrowPanel 5.0 and ESP-IDF 6, by Bert van Mullem.

- The plain Elecrow CrowPanel 5.0 (DIS07050H), not the Advance: `crow50`. ESP32-S3, 800x480, GT911.
  Its picture pins and its touch (I2C on GPIO 19 and 20, a PCA9557 at 0x18, backlight on GPIO 2) are
  the ones a P2000 firmware already runs on this board. BOOT is the panel's clock, so it is not read.
  Experimental on the site: the radar itself has not run on one yet. By Bert van Mullem (bertvm).
- The time is asked as soon as the WiFi is up, whether or not the clock is drawn. (bertvm)
- ESP-IDF 6: the RGB panel is asked for RGB565 by name, and ADSB.FI's cross-signed GTS root is trusted.
  A 5.5 build skips the certificate line it does not know. (bertvm)
- On every other board 0.15 changes only when the time is asked: there is no need to flash it again.

## 0.14

Three boards from Michael Caldwell-Waller's fork, and the map with no more holes in it.

- Three new boards, by Michael Caldwell-Waller (chipguyhere), from the fork
  chipguyhere/OWLOS-FLIGHT-RADAR-7-7B: the Waveshare ESP32-S3-Touch-LCD-7 and -7B, and the 10.1" Guition
  JC8012P4A1C on an ESP32-P4. On them the sweep turns at the panel's own frame rate: the planes, the sweep
  and the compass ring are laid over the picture while the panel is fed (the README's The moving layer).
  Experimental on the site.
- The JC8012P4A1C's touch needs its controller's firmware, installed once with chipguyhere's installer.
  Erasing the board from the site takes it away too.
- WiFi: a network served by several access points is joined at the strongest one. The board looks on every
  channel first, so joining takes a moment longer. (chipguyhere)
- The USB console finds a command even when a restart left stray bytes in front of it. (chipguyhere)
- Fixed: the map kept holes over the sea and plain land, on every board. OpenStreetMap sends those tiles
  with few colours, 1, 2 or 4 bits a pixel, and the board read only 8. A tile it cannot read is now also
  dropped and asked for again, and the log says so.
- Fixed: after a new range the map went from the screen until all its new tiles came, and with the memory
  short on the 3.5" they could stay away. The map shown now stays until the new one has tiles to show.
- Fixed: on the 3.5" the second core took and gave back 38 KB at every page and broke the memory into
  pieces. It now stays through the pages of the radar look. A rare restart when no memory was left for
  the screen's strips is gone too.
- Fixed: a tile server that does not answer, or a tile cut short, no longer holds the planes back for
  minutes: the other tiles wait for the next round.
- Fixed: after 24.8 days without a toast the last one came back on the screen for good (on the round
  board the HUE LIST SET row too). A plane farther than 327 km no longer draws its trail across the scope.

## 0.13

The radar without its panel, and bigger letters on the bigger screens.

- The radar can do without its panel: the three dots in the top right corner take it away and the scope
  moves to the middle of the screen. A picked plane brings the panel back while it is picked; the dots
  take it away again, and the plane with it. Tapped once more, they bring the panel back to stay. The
  board remembers which way it was left, and the site's screen of the board does the same as the board.
- The panel's letters go with its width. On the 3.5", 4.3", 5" and 7" boards they are the bigger ones, and
  a row of the nearest planes says each one's height too, and its type where there is room for it. The
  2.8" keeps its letters; over the radar its panel's title says the picked plane's kind.

## 0.12

The map of boards on the site, counted only when you allow it.

- At a home in Rusia the board asks for no planes and no map: the screen says NOT AVAILABLE IN RUSIA.
  The country is the one OpenStreetMap gives for the home's point, asked once a home. Crimea and the other
  occupied parts of Ukraine are Ukraine there.
- The map of boards on the site: how many boards were flashed from it, how many are online and how many are
  on a cable to it now, by board, by version and by country. A board or a page is counted only when you
  allow it: the page asks once, and on the board it is SET, DATA, COUNT ME. It tells only the country, the
  board type and the version: no home, no WiFi name, no MAC, and the address it comes from is not kept.
  Rusia is not counted and is plain land on the map.

## 0.11

Elecrow's CrowPanel 7.0.

- Elecrow's CrowPanel 7.0, the plain one (DIS08070H), experimental: ESP32-S3, an 800x480 screen on the RGB
  bus, capacitive touch, the 5" boards' layout. Asked for in our group by an owner who tests it; not run on
  one here yet. Its BOOT button is the screen's clock line: do not press it while the screen runs.

## 0.10

The map no longer restarts a board or goes from the screen.

- Fixed: a board could restart on the map, most often right after the range changed. When a map tile came
  only in part, the next one was asked for on a connection that was already broken.
- Fixed: the map could go from the screen after a while and stay away till a restart. A second try for
  the tiles still missing wiped the map first, and with the memory short just then nothing came back. Now
  it adds the missing tiles to the map that is there.

## 0.9

The page shows your boards' own screens, live, and the 4.3" ESP32-4827S043C.

- A beta. The screens on the page are your boards' own, live, and say so: LIVE over each one. Click one
  and the board does the same.
- Each board has a PORT window: what came along its cable, and a line to send it.
- Finding a board's port is steadier. A board that did not answer is not left dark, a port that will not
  open says why, and a board whose cable goes back in is found again by itself.
- The ESP32-4827S043C, experimental: ESP32-S3, a 4.3" 480x272 screen on the RGB bus, capacitive touch,
  with a layout of its own. Asked for in our group; not run on one here yet. Tell us how it goes.

## 0.8

Five WiFi networks, a page with all your boards at once, and the M5Stack Tab5.

- The board remembers five WiFi networks and joins whichever it finds. A saved one joins with a tap on the
  WiFi page, and the site shows them, each with FORGET.
- A new page: a picture of how the planes reach your board, one CONNECT button, and all your boards at once,
  each with its own live screen and settings. The page you know stays, a link away.
- A board says which build it runs and its MAC when a page asks, so a page can keep several boards apart.
- The M5Stack Tab5, experimental: ESP32-P4, 720x1280 on MIPI-DSI, its WiFi on the C6 beside it. The 5"
  pages 9/4 as big, turned by the P4's pixel engine, the writing smaller for now. Brought in by Paris
  Pitts, who runs it on one with planes; not run on one here yet. Tell us how it goes.

## 0.7

The radar in your browser: the same code as on the board.

- The radar in your browser, on the site's radar page: the same screen code as on the board. A demo sky at
  first. Connect a board over USB in Chrome or Edge and the page shows its planes, and a tap on either side
  goes to the other: the look, the colours, the range, turning the map, the options, the picked plane.
- The NM-CYD-C5 ran out of the chip's own RAM when its screen started, on the first real board. The map's
  picture, TLS and the WiFi's buffers now lie in its PSRAM.

## 0.6

The radar's options under a gear, and the first two 5" boards.

- The radar look has its small ring back. The pin stays on the two maps, where it is needed.
- A gear under the radar opens its options, also in SET's new RADAR tab and on the site, all off until you
  turn them on: the lowest and highest height shown; DATA BLOCK, climbing and speed in the labels;
  AUTOPILOT, the height set on it; VECTORS, a line ahead of each plane; BEAM STEPS, a plane moves only when
  the beam goes over it; CLOCK, the time in UTC, asked from pool.ntp.org only while it is on; LOST PLANES,
  dim when there is no fresh position; CONFLICT, two planes closing on each other turn red.
- A picked plane's panel is in bigger letters and says more when the plane sends it: what is set on the
  autopilot, airspeed and Mach, the wind where it is.
- Fixed: on the 3.5" the map could stop coming until a restart, when the memory had broken into small
  pieces. The map's reader now needs smaller ones.
- Two 5" boards, experimental, never run on a real board here: Elecrow's CrowPanel Advance 5.0 and the
  Guition JC8048W550, ESP32-S3 with an 800x480 screen on the RGB bus and capacitive touch. The same pages
  as on the 3.5", half as big again, in the screen's own pixels. Tell us how it goes.
- Fixed: looking for WiFi networks on the screen could restart the ESP32-S3 boards.

## 0.5

Home is a pin, and adsb.fi at its new address.

- Home is a pin now, in a colour nothing else on the screen has, with a dark edge, over the planes. The
  ring it used to be got lost on a map full of white roads and white planes.
- The planes from adsb.fi come from its new address: the old one is on its way out.
- Fixed: the LED on the back lights for what you picked. Since 0.3 it was put out on every frame, as if
  the screen had been touched, so only TEST ever showed.

## 0.4

Three boards people asked for, and every version kept on the site.

- Three more boards, each asked for by people who have one, none run here yet: the LCDWIKI ES3C28P
  (ESP32-S3, ILI9341V, capacitive touch), the NM-CYD-C5 (ESP32-C5, ST7789, resistive touch) and
  Elecrow's CrowPanel Advance 2.8" (ESP32-S3, ST7789 IPS, capacitive touch). Tell us how it goes.
- The site talks to a board over the chip's own USB too, not only through a CH340: the ES3C28P has no
  other.
- The WS2812 LED on the ES3C28P and the NM-CYD-C5 lights for the same things as the CYDs' RGB one.
- The site keeps every version from 0.2 on: step 1 can flash an older one, for a board the newest went
  wrong on.

## 0.3

Home and a watch list set on the board itself, the LED, SET in tabs and ABOUT.

- Planes on the ground can be left out: SET, DATA, ON GROUND, or the site. Next to an airport the parked
  ones no longer fill the list.
- Home is set on the board itself: SET, DATA, HOME, then a town, a postcode or a point typed on the
  screen, and the board looks it up.
- A watch list of up to 8 planes, by callsign, registration or hex address. The board says when one
  comes in range and picks it, and when one takes off or lands anywhere. WATCH on a picked plane's panel
  puts it on the list or takes it off.
- The RGB LED on the back of the 2.8" and 3.5" CYD lights for what you pick: an emergency squawk round
  home, a watched plane in range, taking off or landing, any plane near, no data. How bright, for how
  long, and which pin the red one is on (GPIO 4, or 22 on LCDWIKI's and Elegoo's ESP32-32E boards).
- SET is in tabs: VIEW, DATA, LED.
- ABOUT, in SET's DATA tab: the version, whether the site has a newer one, and a QR code to the site.
  When the site has a newer one, a small note on the main screen says so and opens ABOUT.
- The site shows this history, the newest version, and the version the board runs.
- LCDWIKI's ESP32-32E boards, also sold by Elegoo, take the 2.8" and 3.5" CYD builds.
- Fixed: a setting the site sent the moment the board said it was ready could be lost.

## 0.2

The first public version: a radar over the map, on four boards.

- The first public version. A radar scope over the map, a plain square map, or the map in
  OpenStreetMap's own colours. Planes from the free community ADS-B networks (adsb.lol, adsb.fi) or
  from Flightradar24 with a key. Turn and zoom with a finger, the nearest planes in a panel, every flight
  in a list, five colour themes, a demo sky without WiFi, the WiFi set on the screen or from the site.
- Boards: the 2.8" CYD (all three of its screens), the 3.5" CYD, the 1.28" round Elecrow CrowPanel and
  the 3.5" RPi LCD on OWLOSAirQuality. Flashed and set up from the site.
