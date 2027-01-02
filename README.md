# OWLOS Flight Radar

[![The site and four boards on its USB cables, a 1.28" round one, a yellow CYD, the 4.2" e-paper and a 7", each with a face of its own](shots/promo.gif)](https://kirindenis.github.io/OWLOS-FLIGHT-RADAR/)

**Flash it or try it in your browser: [kirindenis.github.io/OWLOS-FLIGHT-RADAR](https://kirindenis.github.io/OWLOS-FLIGHT-RADAR/)**, a demo sky with no board, or your own board's planes over the USB cable.

The planes around your home on a small ESP32 board with a screen. Each plane is a silhouette turned the
way it flies, coloured by its height, with a trail behind it. Tap one for its callsign, type, height and
speed. The planes come from the free community ADS-B networks, or from Flightradar24 if you have a key.
The map under them comes from OpenStreetMap.

<p>
  <a href="https://www.youtube.com/watch?v=L4e01HyDhBU"><img src="shots/video.jpg" width="54%" alt="The film of 0.19 on YouTube: a face of its own for every screen"></a>
  <a href="https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR-BOOK"><img src="shots/manual.png" width="43%" alt="The manual, its first page: the radar on the 7 inch board as a line drawing, and the contents"></a>
</p>

- **Watch**: [the film of 0.19](https://www.youtube.com/watch?v=L4e01HyDhBU), under three minutes.
- **Read**: [the manual](https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR-BOOK), a book with drawings for the 7" Waveshare: the radar itself, and its
  dashboard on the site.
- **Talk to us**: [our group on Facebook](https://www.facebook.com/groups/OWLOS), for questions, ideas and a photo of your board.
- **Ask your own AI**: give [`START-WITH-AI.md`](START-WITH-AI.md) to ChatGPT, Claude or any other, and say in
  your own words what you want. It takes you through it one step at a time.

**An Open Skills project.** Next to the code we give away the skills that built it, in [`skills/`](skills/):
the chips and every board, one file each, the panels, buses and touch chips, the graphics, the memory and
the watchdogs, flashing and settings, the web services. Every fact says how sure it is: measured on a real
board, built, read from docs, or reasoned. Bring your own AI agent: [`AGENTS.md`](AGENTS.md) tells it where
to start, and it starts where we stopped. In [`decomposition/`](decomposition/) the ideas are taken apart into
small projects that build on their own, and the skills point into them: the first draws one picture on a board,
on a PC and in a web page.

**Contents:** [What it does](#what-it-does) · [The boards](#the-boards) · [Flash it](#flash-it) ·
[Stable or beta](#stable-or-beta) · [WiFi and home](#wifi-and-home) · [Where to tap](#where-to-tap):
[the desktop](#the-desktop), [the big screens](#the-big-screens), [the 3D map of home](#the-3d-map-of-home), [SHIPS](#ships), [SKY](#sky), [WIFI SCAN](#wifi-scan), [the radar](#the-radar), [a plane picked](#a-plane-picked), [the map](#the-map), [the weather](#the-weather),
[weather warnings](#weather-warnings), [LIST](#list), [SET](#set), [the demo](#no-wifi-yet-the-demo),
[the networks](#the-networks), [the password](#the-password), [home](#home), [watch](#watch),
[the LED](#the-led), [ABOUT and a new version](#about-and-a-new-version),
[the 2.8" CYD's screens](#the-28-cyd-which-screen), [the round glass](#the-round-glass) ·
[If it ever stands still](#if-it-ever-stands-still) · [The moving layer](#the-moving-layer) ·
[Build it yourself](#build-it-yourself) · [The site's console](#the-sites-console) ·
[The USB console](#the-usb-console) · [Data and licences](#data-and-licences)

## What it does

- A radar scope with a sweeping beam over the map, or a plain square map, or the same map in
  OpenStreetMap's own colours, or the next 24 hours of the weather on the radar's dial. One button goes
  round them, its right half on and its left half back, and the weather can take turns with the look by
  itself: a minute of weather, three of radar, and round again.
- The planes glide. Between two positions the board flies each plane on by itself, round its curve in a
  turn, and slides it onto the next position instead of jumping, its nose turning with it.
- A map made to be read on a small screen: water and towns have a light edge, every road and stream runs
  whole, and the names of towns and villages are light on the dark looks.
- Real distances and bearings round your home. Drag the rim to turn the map the way the screen stands,
  drag inside to zoom from 2 to 250 km (or nautical miles, or miles).
- The nearest planes in a panel, every flight in a list, the picked one with all it is known about it.
- From 0.18 the flat touch boards and the 4.2" e-paper open on a desktop with six apps: the radar, the map
  and the weather, and three new ones: the ships round home, the stars and planets over it, and the WiFi networks the board hears.
  The round boards open on one with four: the radar, the map, the weather and the stars.
- From 0.19 the 5" and 7" boards on the RGB bus have a face of their own: the apps as windows of glass over
  the map of home, light by day, and the radar as tall as the screen; on the Waveshare 7 a radar drawn anew
  every frame. The site can send them a 3D map of home to lie under their windows. See [the big
  screens](#the-big-screens).
- Five colour themes (three on the Waveshare 7), the colour of a plane always says its height.
- Next to an airport the planes parked and taxiing there can be hidden: SET, ON GROUND.
- A watch list of up to 8 planes: the board picks one when it comes in range, and says when one takes
  off or lands anywhere in the world.
- The RGB LED on the back of the 2.8", 3.2" and 3.5" CYD lights for what happens: an emergency squawk round
  home, a watched plane coming, taking off or landing, no data. Each one on or off. The look's button on the
  screen lights in the same colour (with the desktop the house, or the owl), so it is seen from the front, and on
  the boards with no LED too.
- Without WiFi it flies a made-up demo sky and says DEMO in big letters. The WiFi and the home are set
  on the touch screen itself, or from the site over the USB cable.
- It knows its version and finds out by itself when the site has a newer one: a small note on the
  screen opens ABOUT, with a QR code to the site. What changed in each version: [CHANGES.md](CHANGES.md).
- The site runs your boards over the USB cable: each board's screen live in the page, [an aircraft's
  panel](#the-panel-round-a-board) round it for its settings, and a console where one line sets a look, a home or
  the light on all of them at once.
- The map pictures are downloaded once and kept in the board's flash: a range it has shown comes back
  at once, even without WiFi.

## The boards

- **2.8" CYD** ("cheap yellow display", ESP32-2432S028R): ESP32, 320x240, resistive touch. Sold with three
  different screens, one build fits them all (see below). Both cores draw the screen.
- **3.5" CYD** (ESP32-3248S035, R or C version): ESP32, ST7796 480x320, resistive or capacitive touch. The
  second core draws half the radar and the weather.
- **3.2" CYD** (ESP32-2432S032, R, C or N version): ESP32, ST7789 320x240 IPS, resistive, capacitive or no
  touch. Experimental, never run on one here: the pins come from the maker's schematics and demos and
  from the board files in rzeldent/platformio-espressif32-sunton, and are the 3.5" CYD's, but the screen
  is another, so the 3.5" build garbles it.
- LCDWIKI's ESP32-32E boards, also sold by Elegoo: the 2.8" E32R28T takes the 2.8" CYD build and the
  3.5" E32R35T the 3.5" one, the screen and the touch are on the same pins. Only the LED's red is on
  another pin, see The LED.
- **2.8" LCDWIKI ES3C28P**: ESP32-S3, ILI9341V 320x240, capacitive touch (FT6336). Its USB-C is the S3's
  own. New, not run on one here yet: the pins come from LCDWIKI's schematic.
- **2.8" NM-CYD-C5**: the CYD's form on an ESP32-C5, ST7789 320x240, resistive touch, two USB-C ports
  (either works). New, not run on one here yet: the pins come from its maker's schematic.
- **2.8" ZLX-ESP32-2**: an ESP32-C5 board with a socket for an outside antenna, ST7789 320x240, resistive
  touch, one USB-C. Experimental, never run on one here: the pins come from its maker's pin list and
  factory test. Not the NM-CYD-C5's pins: that build leaves its screen dark. Its speaker and its green
  LED are not used.
- **3.5" Freenove FNK0104N** (the Freenove ESP32-S3 3.5" display): ESP32-S3, ST77922 480x320 IPS on QSPI,
  its own capacitive touch, a WS2812 LED, its USB-C the S3's own. Experimental, brought in by LazyManJoe
  (pull request #17), who wrote it and runs it on one: the picture, the colours and the touch work. Not
  run on one here.
- **2.8" Elecrow CrowPanel Advance** (the 2.8" HMI ESP32 AI display): ESP32-S3, ST7789 320x240 IPS,
  capacitive touch (FT6336), two USB-C ports (either works). New, not run on one here yet: the pins
  come from Elecrow's examples and schematic.
- **2" M5Stack CoreS3 SE and CoreS3**: ESP32-S3 with 16 MB of flash and 8 MB of PSRAM, ILI9342 320x240 IPS, capacitive
  touch (FT6336U), its USB-C the S3's own. The layout is the 2.8" boards', so its letters are small here
  and the on-screen keyboard is hard to type on.
  Experimental, new in the 0.19 beta, run on a CoreS3 SE by its contributor: the picture, the colours, the touch,
  the WiFi and the planes are right. Not run yet on the plain CoreS3 or on one with the later ILI9342E screen.
  The speaker and microphones are not used, nor the plain CoreS3's camera and sensors.
- **2.8" Wireless-Tag WT32S3-28S PRO** (also sold as AITRIP 2.8" ESP32-S3): ESP32-S3, ST7789 320x240 IPS on
  an 8-bit parallel bus, capacitive touch (FT6336U). Experimental, new in 0.18, never run on one
  here: the pins come from the maker's datasheet, as issue #26 gives them.
- **3.5" ILI9488 wired to an ESP32-S3**: an ILI9488 480x320 module with resistive touch (XPT2046) on an S3
  board, wired by hand on the pins in its block of `firmware/main/board.h`. Experimental, new in
  0.18, never run on one here. The ILI9488 takes 3 bytes a pixel over SPI where the other screens take 2,
  so it shows fewer frames a second: about 7 at most.
- **5" Elecrow CrowPanel Advance** (the 5.0" HMI ESP32 AI display, V1.0 to V1.3): ESP32-S3, 800x480 IPS
  on the RGB bus, capacitive touch (GT911). Experimental, never run on a real board here: the pins come
  from Elecrow's examples. Since 0.17 the sweep turns at the panel's own frame rate (see The
  moving layer), experimental too; an owner runs it and finds the sweep very smooth.
  From 0.19 [the big face](#the-big-screens).
- **5" Elecrow CrowPanel**, the plain one (DIS07050H), not the Advance: ESP32-S3, 800x480 on the RGB
  bus, capacitive touch (GT911), the same layout. Experimental, brought in by Bert van Mullem (bertvm,
  pull request #11): the pins are the ones a P2000 firmware already runs on this board, and the radar
  itself has not run on one yet. Its BOOT button is the screen's clock line, so the firmware does not
  read it. Since 0.17 the sweep turns at the panel's own frame rate (see The moving layer),
  experimental too. From 0.19 [the big face](#the-big-screens).
- **5" Guition JC8048W550**: ESP32-S3, 800x480 on the RGB bus, capacitive touch (GT911). Experimental,
  never run on a real board here: the pins come from one board file so far. From 0.19 [the big face](#the-big-screens).
- **4.3" ESP32-4827S043C**: ESP32-S3, 480x272 on the RGB bus, capacitive touch (GT911), with a layout of
  its own. Experimental, never run on a real board here: the pins and the panel's timing come from one
  board file. The R version, with resistive touch, is not in this build.
- **4.3" Guition JC4827W543**: ESP32-S3 with 4 MB of flash and 8 MB of PSRAM, NV3041A 480x272 IPS on QSPI,
  the same layout. Its C version has capacitive touch (GT911), its R version resistive (XPT2046), and the
  firmware finds out which. Experimental, new in 0.19, brought in by mikegreen (pull request #28),
  who wrote it and runs it on a C: the picture, the colours, the touch and the WiFi are right.
  Not run on an R yet.
- **7" Elecrow CrowPanel 7.0**, the plain one (DIS08070H), not the Advance: ESP32-S3, 800x480 on the RGB
  bus, capacitive touch (GT911), the 5" boards' layout. Experimental, never run on a real board here: the
  pins come from Elecrow's examples and its V3.0 schematic. Its BOOT button is the screen's clock line, so
  the firmware does not read it. From 0.19 [the big face](#the-big-screens).
- **1.28" round** (Elecrow CrowPanel): ESP32-C3, GC9A01 240x240, capacitive touch.
- **1.28" round ESP32-2424S012C**: ESP32-C3, GC9A01 240x240, capacitive touch (CST816), its light on a
  PWM pin. Experimental, brought in by johntheweegie (pull request #24), who wrote it and runs it on one:
  the picture, the touch, the WiFi and the planes work. Not run on one here.
- **1.28" round Waveshare ESP32-S3-Touch-LCD-1.28**: ESP32-S3 with 2 MB of PSRAM, GC9A01 240x240,
  capacitive touch (CST816S), its USB-C through a USB serial chip. Experimental, new in 0.18.5,
  never run on one here: the pins come from Waveshare's pages, and the NuttX and Zephyr board files for
  it agree with them. The one without touch, the ESP32-S3-LCD-1.28, has its screen on other pins and is
  not in this build.
- **3.5" RPi LCD** (Waveshare RPi LCD (A) on the OWLOSAirQuality board): ESP32, ILI9486 480x320, no touch.
- **1.9" ESP32 board with HW-656 on its back**: ESP32, ST7789 170x320 IPS lying down as 320x170, no touch.
  Experimental, new in 0.18, never run on one here: the screen's pins are printed on the board,
  the backlight's (GPIO 32) comes from a sketch for a board with the same screen pins. The smallest
  layout the radar has: the weather's panel goes without its buttons, and BOOT does what touch would.
- **5" M5Stack Tab5**: ESP32-P4 with an ESP32-C6 for the WiFi, 720x1280 IPS on MIPI-DSI turned to lie
  flat, capacitive touch, through Espressif's board package. Experimental, brought in by Paris Pitts
  (pull request #7), who runs it on one Tab5 (ST7121 panel, board V1.0): the WiFi, planes, the map and
  the touch work. Not run on one here yet, nor on the two other panels the Tab5 is sold with. No BOOT
  the firmware can see; its console is the USB port alone, and the writing is smaller than on the other
  5" boards for now.
- **7" Waveshare ESP32-S3-Touch-LCD-7**: ESP32-S3, 800x480 on the RGB bus, capacitive touch (GT911). From 0.19
  [the big face](#the-big-screens), its apps drawn by a radar tube of its own; up to 0.18 the 5" boards' layout,
  with the sweep turning at the panel's own frame rate (see The moving layer).
  Brought in by Michael Caldwell-Waller (chipguyhere) from
  the fork [chipguyhere/OWLOS-FLIGHT-RADAR-7-7B](https://github.com/chipguyhere/OWLOS-FLIGHT-RADAR-7-7B),
  and run on one there and here. Its BOOT button
  is a line of the panel, so the firmware does not read it. Its light only turns on and off, so from 0.19
  BACKLIGHT and NIGHT draw the picture itself darker: every colour on its way to the glass, nothing to
  solder. The light behind stays on, so black glows a little, as at 100%. A board with the backlight mod an
  owner described in issue #15 dims the light itself: a wire from GPIO 6 (the J8 connector's
  sensor pin) to the feedback test point of the backlight driver, nothing taken off. With the mod, SET,
  SCREEN, DIMMING, GPIO 6 makes BACKLIGHT and NIGHT dim it, down to 5%: under that its backlight driver
  goes out, so its 2% is as light as 5%. Leave it on PICTURE without the mod: a sensor on J8 would fight it.
- **7" Waveshare ESP32-S3-Touch-LCD-7B**: the same board with a 1024x600 panel, the moving layer too. From 0.19
  [the big face](#the-big-screens), its pages laid out as on the 800x480 boards, scaled to its width; its MAP
  keeps the layout 15/8 as big, the writing 4/5 of its size. Brought in by Michael Caldwell-Waller, who runs it on
  one. The big face is not run on one here.
- **10.1" Guition JC8012P4A1C**: ESP32-P4 with an ESP32-C6 for the WiFi, 800x1280 on MIPI-DSI shown
  lying as 1280x800, capacitive touch (GSL3680), the moving layer by columns. Brought in by Michael
  Caldwell-Waller, who runs it on one. The touch needs its controller's firmware, Silead's, which is
  GPL-2.0 and so not in this tree: install it once with
  [chipguyhere's installer](https://github.com/chipguyhere/ESP32-P4-C6-firmware-installer). Without it
  the radar runs with the touch off and the log says why. The writing is 3/5 of its size for now.
- **4.2" Elecrow CrowPanel E-Paper** (the CrowPanel ESP32 4.2" E-Paper HMI display): ESP32-S3, SSD1683
  400x300 e-paper in 4 greys, a dial and two keys on its right edge, no touch. Since 0.17, run here on one
  for weeks. Its screens are drawn for paper: CLASSIC (the map in greys, the planes black on it), RADAR
  and the three WEATHER pages. A screen is printed whole when it changes, the planes are drawn over it
  every few seconds. The strip at the right edge says what each key does: MENU the next look (held:
  ABOUT), EXIT the look before or lets a picked plane go, the dial the range nearer or further (on the
  WEATHER look its pages), the dial pressed picks a plane and then the next one (held: WATCH). Steps of
  the range, the page or the look are gathered: the screen is printed once, two seconds after the last
  press. No sweep, no LED, no backlight. From 0.18 it opens on [the desktop](#the-desktop), printed: the dial
  goes from card to card, a press opens one, MENU and EXIT come back to it (new: not run on one here yet).
  On the site its keys stand beside its picture and work it from there, one press at a time.
  The 5.79" one is built too (`epd792`) but not run on one yet, so the site does not offer it.

## Flash it

1. Open [the site](https://kirindenis.github.io/OWLOS-FLIGHT-RADAR/) in Chrome or Edge on a computer,
   a Chromebook too. Flashing goes over Web Serial: phones and Firefox can't do it.
2. Plug the board in with a USB cable that carries data.
3. Press CONNECT A DEVICE and pick the board's port. When the chip can't say which board it is, pick yours
   from the cards: the name printed on the back of the board is on its card. For a new board tick Erase,
   then FLASH.
4. No port in the list? The cable may only charge: try another one. On Windows the CH340 driver may be
   missing. Won't connect? Hold BOOT while you plug it in.
5. Boards with touch ask once for 5 crosses to be pressed, so the touch knows where the screen is: with a
   fingernail or a stylus on a resistive screen, a finger on a capacitive one.
6. An update: plug it in with the site open, then UPDATE in the bar, or FLASH in its SETTINGS, BOARD, with no
   erase: the board keeps its WiFi, home, watch list and the rest.
7. Flashed another board's firmware by mistake, and its screen stays dark? Under its picture on the site:
   SETTINGS, BOARD, then CHANGE IT beside Current firmware on board, and pick the board you have.
8. The site keeps every version from 0.2 on. The newest went wrong on your board? The Previous page,
   linked from the site's first page, has a list to pick an older one and a card for every board whose FLASH
   flashes it; `previous/?v=0.17` picks one from a link. Before 0.18.5 the boards that came after 0.10 had
   no card there. An older version may not read all the settings a newer one saved: the WiFi stays,
   the rest may need sending again.
9. A beta, when the site has one: see the next part.

### Stable or beta

The site keeps the stable version and, when there is one, a beta beside it: the new things first, and it
may still go wrong. A board on the stable never hears of a beta by itself. You pick it, and you can go back.

- **A new board**: CONNECT A DEVICE, STABLE or BETA in the Version row, and Erase ticked.
- **A board already flashed**, with any version: plug it in, and under its picture on the site SETTINGS, BOARD,
  the version to BETA, then FLASH. Its WiFi, home and settings stay.
- **On the beta** the board sees the next beta by itself and shows NEW VERSION, as a board on the stable
  does for the next stable.
- **Back to the stable**: the same place, STABLE, then FLASH. Your settings stay.
- **A board new in the beta** has no stable version yet: the site flashes it the beta, with no row to
  pick, and it follows the betas till the stable has it too.
- **From the console**: `flash` writes the version the board follows, `flash --board NAME` one board of
  several.

## WiFi and home

- On the 2.8" and 3.5" CYD: tap **SET UP WIFI** on the demo's card (or SET, the WIFI row), tap your
  network, type its password, JOIN. The home is typed there too: SET, the HOME row.
- From the site, step 2: the WiFi, your home point, where the planes come from and how the screen shows,
  sent over the same USB cable. The round board, the RPi LCD and the 1.9" board take their WiFi this way.
- The boards on the classic ESP32, the S3, the C3 and the P4 see only 2.4 GHz WiFi: a router's 5 GHz
  network alone is not found. The site says so beside the WiFi's name.
- The board remembers five networks, the last one set first, and joins whichever it finds: at home, at a
  second home, on a phone's hotspot. A sixth takes the oldest one's place. The site shows them, each with
  **FORGET**.
- Till it gets a home a new board looks at New York's harbour, 5 km round it: ships and planes at any hour. Up to
  0.17 it was Trenčín, Slovakia. Its desktop says **SET YOUR HOME** under the owl till then: a tap there
  opens the keyboard for it. The plane network only hears the home rounded
  to about a kilometre: enough to say where to look, not where you live. A town or a postcode typed on
  the board goes to OpenStreetMap's Nominatim to be found, and the board asks Nominatim once for the
  country of each home, with the same rounded point.
- At a home in Rusia the board asks for no planes and no map, and says NOT AVAILABLE IN RUSIA. The
  country is the one OpenStreetMap gives for the home's point: Crimea and the other occupied parts of
  Ukraine are Ukraine there.
- Counting for the site's map of boards, only when you allow it (the page asks once; on the board SET,
  DATA, COUNT ME): every 10 minutes the board tells our server its board type and version, and the page
  tells it a flash it made and how many boards are on its cable. The server turns the address a report
  comes from into a country and keeps no address, no MAC and no home: `server/README.md`. A page shown is
  counted by day and country, without a cookie. Rusia is not counted.
- The password and the Flightradar24 key go into the board and stay there. The board never shows them
  and never sends them back. They are kept in its flash as they were typed, not encrypted: whoever has
  the board in hand and a USB cable can read them out. Before you give a board away, flash it with yes
  to erase.

## Where to tap

The pictures are the 3.5" board. The 2.8" one has the same screens a little smaller, its panel in
smaller letters and its list of the nearest planes without their heights.

### The desktop

![The desktop with arrows to an app, the owl and the gear](shots/guide/desk.png)

New in 0.18, on the flat touch boards: the 2.8", 3.2" and 3.5" CYD, the ES3C28P, the FNK0104N, the CrowPanel
Advance 2.8", the ESP32-4827S043, the NM-CYD-C5 and the ZLX-ESP32-2, the two P4 boards, the 5" M5Stack Tab5 and the
10.1" Guition JC8012P4A1C, the 4.2" e-paper, printed, and the round 1.28" CrowPanel and ESP32-2424S012C. The
WT32S3-28S PRO, the ILI9488 on an S3, the round Waveshare ESP32-S3-Touch-LCD-1.28, the Guition JC4827W543 and the
M5Stack CoreS3 have it too. The 5" and 7" boards on the RGB bus have it up to 0.18; from 0.19 they have [a face of their own](#the-big-screens).
The 5.79" e-paper, the RPi LCD and the 1.9" board start on the radar.

- **Six apps** stand round the owl: RADAR, MAP, WEATHER, SHIPS, SKY and WIFI SCAN. **Tap one** and it opens over the
  whole screen. **The house**, top right, brings the desktop back, **the gear** opens SET.
- **Switched on again** the board opens the app it was on, with its panel in or out as it was left (from 0.18.5;
  before, it always came up on the desktop). Left on the desktop, it starts there. A board still on its first home
  starts on the desktop, where SET YOUR HOME is.
- **SET YOUR HOME** under the owl: the board still looks at New York's harbour, its first home. **Tap it** for
  the keyboard: a ZIP code, a town or a point, then FIND.
- Each tile says who the app asks and how that goes. A line from the owl to the tile shows a question go out and its
  answer come back. ON DEMAND is an app that asks only while it is open.
- The golden spiral is how long the board has been up. The sun and the moon stand on the owl's ring where they are in
  the sky. **Tap** the owl, the spiral, the sun or the moon for its card; the owl's has the colours too.
- In an app **the three dots at the right edge** slide the panel in. **A tap on the panel** shows a cross beside the
  house for a few seconds: it slides the panel out again. From 0.18.5; before, the dots stayed on the panel's edge,
  over the scope.
- **On the round boards** four dials stand round the owl: SKY at twelve, RADAR at nine, WEATHER at three and MAP at
  six, SKY's with the hour in it. The WiFi with how the servers are and **the gear** stand in the gaps over them. In an
  app a tap on an empty spot brings a row with **the house** first.
- MAP has two buttons beside the house: one turns the dark map into the light one and back, the other shows the ships
  in place of the planes. The board keeps both.
- Where the pictures below show the look's button and HUE, LIST and SET, these boards have the desktop and the panel's
  own buttons instead.
- **On the 4.2" e-paper** the apps are cards round the owl, black on white. **The dial** goes from card to card, the
  strip at the right edge names the cards before and after it, **pressed** it opens the card. **MENU** shows ABOUT. In
  an app **MENU** and **EXIT** come back to the desktop, EXIT first lets a picked plane, ship, star or network go.
  SHIPS prints the ships on the radar and lists the nearest beside it. SKY prints its colour page in greys, whole,
  every five minutes. WIFI SCAN is drawn in black lines on white and moves every 5 seconds without a whole print.
  In both the dial turns the pages, pressed it picks the highest star or the loudest network, and then the dial goes
  from one to the next.

### The big screens

New in 0.19, on the 5" and 7" boards on the RGB bus: the CrowPanel Advance 5.0, the CrowPanel 5" and 7", the Guition
JC8048W550 and the Waveshare 7 and 7B. Their pages are drawn in their own pixels, not the 3.5" layout made bigger.
Run on a Waveshare 7; on the others seen only as the site draws their screens.
The Waveshare 7 has [a book of its own](https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR-BOOK/blob/main/7in/OWLOS-FLIGHT-RADAR-7IN.pdf): every window drawn, and what all the
figures mean.

- **The desk** is the map of home, the owl standing on home, and four windows of glass round it: RADAR, a small
  scope and the three nearest planes; WEATHER, the next 24 hours on a dial, FEELS, WIND and PRESSURE; SKY, the sky's
  dome, SUNSET and SUNRISE; SHIPS, a scope of the ships round home, how many there are, how many move, the nearest.
  Each window says where its news comes from. **Tap a window** and its app opens over the whole screen. **MAP** and
  **WIFI SCAN** are keys at the foot, **the house** brings the desk back.
- **The top line**: the place (SET YOUR HOME till there is one), the clock and the date, the WiFi and **the gear**
  for SET. Till the weather has said home's time zone the clock is UTC, and the date line says so.
- **Tap the map** where there is no window or key, and the windows go; another tap brings them back. **The owl**
  opens its card, THIS BOARD, with the colours and **HIDE PANELS**, which does the same. The board keeps it.
- **By day** the windows are frosted glass with dark words, their rounds the day's sky; **by night** dark glass with
  light words. The day is the map's light, or the 3D map's own when one was sent. The board's own map goes by the
  sun over home; **SET, SCREEN, DESK MAP** keeps it at DAY, DUSK or NIGHT.
- **The radar** on the CrowPanels, the JC8048W550 and the 7B stands as tall as the screen, with a side: the planes
  seen from the side by their heights, a strip for each near plane, and a picked plane's six instruments. **SWEEP**
  has OFF, SOFT, MEDIUM and CLASSIC there: a plane glows as the beam passes it and fades before the beam comes round
  again. SHIPS, WEATHER, SKY and WIFI SCAN are laid out for the big glass too; MAP keeps the small boards' layout,
  made bigger.
- **On the Waveshare 7** the apps are drawn by a radar tube of its own: every pixel of the scope lit anew each
  frame, 34 frames a second, the beam leaving an afterglow, an echo an arc, a plane just past the rim a dart. Each
  app has a side beside its scope: on RADAR the time, the place, the plane picked, the beam, the range and SET, and
  **PAGE** goes through the plane, its six instruments, the heights, the sky and the weather. **The three dots** at
  the side's edge put it away, each app on its own; a picked plane brings it back while it is picked.
- **SET in the side** is the app's own: RADAR's LOOK (CLASSIC, DIGITAL or SOFT), BEAM (SLOW, MEDIUM or FAST: a turn
  in 8, 4 or 2 seconds), what it shows and the ships behind the planes; SHIPS the same the other way round; MAP's
  LOOK, the dark map or CLASSIC, OpenStreetMap's colours on light paper; SKY's names, figures and rings and the way
  you face; WEATHER's units. The 7" has three colours: SCI-FI, EMERALD and AMBER.
- **SET** from the gear has six tabs: SCREEN, RADAR, PLANES, UNITS, ALARM and DATA. On the Waveshare 7 they hold the
  rows its tube uses.

### The 3D map of home

On the big screens the desk can lie on a 3D map of home, drawn on the site and sent over the USB cable.

1. Open [the site](https://kirindenis.github.io/OWLOS-FLIGHT-RADAR/) in Chrome or Edge on a computer, plug the board
   in and press CONNECT A DEVICE. The 3D map on the page goes to the board's home.
2. Among the map's buttons at its foot, **3D MAP TO BOARD**. Away from home it takes the map home first.
3. A frame of the board's shape stands over the map, its windows where they will lie. **Drag** to turn it round
   home; the tilt and the distance stay fixed. **DAY** or **NIGHT** picks the light.
4. **SEND TO THE BOARD**. A note counts it up, TO THE BOARD: 40%, then says ON THE BOARD: about half a minute.

- The board shows it at once and keeps it for its next start. It draws its own planes on it, lying on the ground
  where the camera that drew it puts them, and a ship behind a hill is not drawn.
- It shows only while home is the one it was made for: with a new home the board's own map is back, and a new 3D map
  can be sent from there.
- **TAKE IT OFF THE BOARD** in the frame's bar gives the board its own map again.
- It is kept in the last part of the board's tile cache, which keeps that many fewer map tiles.
- The site keeps the last one sent and shows it under the board's screen in the page.

### SHIPS

- The ships round home on the radar's scope, from Open Waters' AIS, every 30 seconds while they are on the screen. They
  hear home rounded to about a kilometre, as the plane networks do. **Tap a ship** for its card: its kind, speed and
  course, where it goes, how big it is, whose receivers heard it.
- A home far from the sea: SET, DATA, **SHIPS AT** takes a port, a town or a point. HOME under its keys takes it back.
- A ship without AIS, or far from a receiver on the shore, is not there. Not for navigation.

### SKY

- The sky over home now, worked out on the board: the sun, the moon in its phase, the five bright planets, the 525
  brightest stars and the constellations. The middle is straight up, the rim the horizon.
- **Drag the dome** to turn it: put the way you face at the bottom, and it is the sky you see.
- **Tap a star or a planet** for its card: how high, which way, when it sets or rises.
- **NOW** lists what is up, **SUN** has the day and **MOON** the month. The times are home's own.
- **On the round glass** the dome is the whole glass. A picked star's card stands under the middle, **tap the card** for
  the next one up. **Tap the compass's ring** for the house, NOW, SUN and MOON, each a card of its own.

### WIFI SCAN

![WIFI SCAN's BUSY page with arrows to the channels and the pages](shots/guide/scan.png)

- The 2.4 GHz networks round the board, heard by its own radio. It listens only while the app is open, sends nothing to
  them, and no name it hears leaves the board. It is for seeing which channel is free and where a router is, nothing
  else: it reads what every router says of itself aloud, never what people send.
- On the M5Stack Tab5 and the Guition JC8012P4A1C it says CANNOT LISTEN: their WiFi is an ESP32-C6 beside the P4,
  reached through ESP-Hosted, which does not pass listening on.
- **BUSY**: how much of the time each channel is taken, the rounds before behind. Solid is what the board hears, pale
  what the routers say of their own channel. The panel names the quietest of channels 1, 6 and 11.
- **WAVES**: each network on its channel, one behind another, as high as it is loud. Tap a wave, or a channel's number.
- **LIST**: all of them, with the channel, the lock and how many devices are on each, where the router says it.
- Amber is a network with no lock or an old one. Your own is red, or the colour of the map's pin in AMBER, CRIMSON and
  SYNTH.

![FIND with arrows to the spiral and the network](shots/guide/find.png)

- **A network picked** has a card: its last minute round a dial, a petal a second, the hand at now.
- **FIND** is for walking up to it. The columns are the last minute, the big one now, and they wind in to the network, a
  light that grows as you come closer. It does not know the way: turn and walk, and see if it says WARMER. How far it is
  is a rough guess from how loud it is.

### The radar

![The radar look with arrows to where to tap](shots/guide/radar.png)

- **Tap a plane** for its details in the panel. A row of the panel's list picks the same plane.
- **Drag the rim** to turn the map: match it to the way the screen stands. Back near north it snaps to
  north up.
- **Drag inside** to zoom: away from home in, toward home out. BOOT steps through 5, 10, 25, 50, 100 and 200.
- **The look**, top right, goes round RADAR, MAP, CLASSIC and WEATHER: its right half to the next one, its
  left half back to the one before. An arrow at each end says which way.
- **The three dots**, in the corner, take the panel away: the scope moves to the middle of the screen. A
  picked plane brings the panel back while it is picked, and the dots take it away again with the plane.
  Tapped once more, they bring it back to stay. The board remembers which way it was left; on the site
  the dots of the board's screen do the same.
- **HUE** changes the colours, **LIST** shows every flight, **SET** has the settings.
- **Colour is height**: grey on the ground, warm under 10 000 ft (3 km), the theme's colour up to 25 000
  (7.6 km), white above. The legend in a corner says it in the height's unit; beside the panel, where the scope
  takes the corner, in small letters along the bottom edge, as up to 0.17. Emergency squawks blink.
- **A small triangle past the ring** is a plane just outside the range, up to 1.6 times it. On MAP and
  CLASSIC it stands at the map's edge, up to 2.4 times the range. It points to where the plane is, in the
  plane's colour, and a tap picks it like any other. A bigger range brings it inside.
- **The planes glide**: the free networks give a plane's position every 5 seconds, Flightradar24 every 20.
  In between the board flies it on along its track, round its curve in a turn, and when the next position
  comes the plane slides onto it, never faster than it flies. One the board lost and found again jumps.

### A plane picked

![A plane picked, with arrows to its details, NEXT and X](shots/guide/plane.png)

- The panel says its callsign, type and registration, height, speed and track, how far it is and which
  way, its squawk. Flightradar24 adds where it comes from and where it goes.
- Under the type, the airline, from the callsign's first three letters: DLH4AB is LUFTHANSA. The board
  knows about a thousand airlines by heart, from OpenFlights, and asks no server. A long name is cut at a
  word on a small screen: SWISS on the 2.8".
- The line ahead of it is where it will be in a minute.
- **NEXT** picks the next nearest one, **X** lets it go.
- **WATCH** puts it on the watch list by its registration (lit while it is on it), again takes it off.

### The map

![The map look with arrows to the grid, the look, the three dots and the scale](shots/guide/map.png)

- MAP is a map over the whole screen, north up, home in the middle. CLASSIC is the same map in
  OpenStreetMap's own colours.
- Made to be read on these screens: on the dark looks the land and the woods sit a step above the glass,
  the water stays dark and the towns are brighter, and water and towns have a light edge inside them, so a
  coast, a river, a lake and a town show by their outline. The names of towns and villages are light with
  a dark edge, each word the size OpenStreetMap writes it, pixel for pixel: the map is scaled to the
  screen, the words are not, so a háček stays a háček. Light letters on a dark glass look bolder than dark ones on paper, so the letters' soft edge
  is dimmer than the letters: SET, VIEW, **MAP NAMES** says how much, SOFT (half as bright), THIN (a
  quarter) or BOLD (as bright). Pick the one that reads best on your screen. Every road and stream runs
  whole, the small roads quieter the wider the range. CLASSIC keeps OpenStreetMap's colours, its rivers with
  a deeper blue edge.
- The grid's lines are whole degrees or minutes, named at the edges. The scale is in the corner.
- **The three dots** slide the panel in and out. A picked plane brings it by itself. With the panel in,
  home moves to the middle of the part of the map left beside it.
- **Drag** anywhere on the map to zoom.

### The weather

- WEATHER is the next 24 hours on the radar's dial: noon at the top, midnight at the bottom, and a hand
  at now, as a clock has, the sun or the moon at its tip. In the middle the temperature now and the
  home's clock. The ring is the sky as it will be each hour, with its clouds and its rain; the loop
  inside it is the temperature in the colours of how warm, frost blue to a hot red, nearer the rim the
  warmer, the wind an arrow on it every three hours.
- The panel says it in words: now, how it feels, the humidity, the wind, the pressure and an arrow the
  way it goes, the air, the UV, the radiation, the rain, and the next days. The air and the UV have a
  little scale under them, best to worst, the step now lit: the European air quality index's six (good,
  fair, moderate, poor, very poor, extremely poor; it is the worst of fine dust, NO2, ozone and SO2) and
  the UV index's five (low to extreme). The air is Open-Meteo's model for the home's area, not a sensor.
- The radiation is the background at the nearest monitoring station, in microsieverts an hour, an
  ordinary one a tenth or two. There is no open source of it for the whole world yet: till the board has
  one, the sun's next rise or set stands in its place.
- **The three dots**, top right, take the panel away, as the radar's do, and the choice is kept for
  both: the dial stands in the middle with now's numbers either side of it, a warning's number in a box
  that breathes. The dots bring the panel back.
- **Tap the dial** for the pressure, **tap again** for the temperature, and once more for the dial. The
  two graphs share one time axis: 14 hours back on the left, the next day on the right, so now stands
  at about the golden section of the width, a line up to a dot that pulses. Both are smooth lines with
  a fill fading under them, the past thinner and fainter, the weather's pictures on the line every
  three hours, and a half sun on the time's line where the sun rises and sets.
- The pressure's hours that bring a change of 6 hPa or more are amber, with how much and by when.
  Under it the pressure 12 hours ago, now, and when the change is done (else half a day on).
- The temperature has its numbers on the line and the rain under it in bars, as much as falls in each
  hour, the rain to come falling into them. Under it when it rains and how much, and the strongest
  gust. The dots under the page say which of the three is up.
- BOOT turns the pages too, the one way to them on the RPi LCD and the 1.9" board, which have no touch. On the round glass
  a tap turns the page and brings up its row of buttons for a few seconds. A pressure warning's chip
  opens the pressure's page.
- The forecast, the air and the day before (its pressure, temperature, weather and rain) come from
  Open-Meteo every half an hour, for home rounded to about 10 km.
- SET, **UNITS**: TEMPERATURE in C or F, PRESSURE in hPa or inHg at the sea's level as forecasts give it
  or in mmHg at home's height as a barometer there reads, WIND in km/h, m/s, mph or knots, RAIN in
  millimetres or inches. AUTO, the first, is what home's country uses: Fahrenheit, inHg, mph and inches
  in the US, mph in the UK, mmHg in the lands that kept it, m/s in the north and the east. The site's
  UNITS tab has them too.
- **SPEED** there says a plane's speed, and the wind it measures, in knots, km/h or mph: in the label, the list and its
  card, on every board. Knots at first. The instruments keep their knots and feet, the ships their knots.
- The site shows WEATHER as the board does, on its screen of the board and in the demo without one.
  The page asks Open-Meteo for the same forecast itself, from the browser, and only while that look is
  up. The board's settings there have the look and the page that is up under VIEW, the warnings under
  DATA and the units under UNITS. A page turned on the board turns on the site's screen too, and the other
  way round.
- SET, VIEW, **WEATHER FOR** and **LOOK FOR**: the weather and the look take turns by themselves.
  WEATHER FOR is how long the weather stays (off, 1, 2, 3, 5 or 10 minutes), LOOK FOR how long the look
  you chose stays before it comes again (1, 2, 3, 5, 10, 15, 30 or 60 minutes). The weather comes on its
  dial and goes back to the look it came from: RADAR, MAP or CLASSIC. A touch, BOOT, a picked plane or
  another page starts the count again, so it never turns away from what you are doing. Off at first; the
  site's VIEW tab has both.

### Weather warnings

- A chip under the town's name says the worst warning, amber or red, and "+1" for each one more:
  **STORM**, gusts from 75 km/h (red from 100), or **THUNDER**; **PRESSURE**, 6 hPa up or down within
  12 hours (red from 10); **AIR**, the European air quality index poor (red very poor); **RADIATION**,
  over 0.3 microsievert an hour at a station near home (red over 1). The next 12 hours are looked at.
- **Tap the chip** for WEATHER, whose panel says each one: how much, and when. On the round glass the
  chip is over the card under home.
- One that comes shows in the middle of the screen for a few seconds and lights the LED's WEATHER row.
- SET, DATA: **STORM ALERT**, **PRESSURE ALERT**, **AIR ALERT**, **RADIATION ALERT** (on the round glass
  HPA and GAMMA), each on or off. All on at first.

### LIST

![The list of flights with arrows to a row, ZOOM and BACK](shots/guide/list.png)

- Every flight in range, the nearest first. Drag to scroll.
- **Tap a row** and that plane is picked on the scope. **ZOOM** steps the range, **BACK** goes back.

### SET

![The settings page with arrows to its buttons](shots/guide/setup.png)

- Tabs on the bar: **VIEW** the range, map up, the screen upside down, its BACKLIGHT (100%, 50%,
  25%, 10%, 5% or 2%) and NIGHT, a dimmer light from dusk till dawn at home (both on the boards whose light
  turns down), labels, colours, the look, the weather and the look taking turns, the map, the map's names,
  CARDS, FRAMES and the touch alignment; **DATA** planes on the ground shown or hidden, the watch list, where the
  planes come from, home, the WiFi, the weather's warnings and ABOUT; **UNITS** the distance, the height and the
  weather's; **RADAR** the radar look's options; **LED** what lights the LED and the look's button (on the
  boards with no LED the tab is **ALARM**, on the round glass these rows are under DATA).
- On [the big screens](#the-big-screens) SET has six tabs of its own: **SCREEN**, **RADAR**, **PLANES**, **UNITS**,
  **ALARM** and **DATA**, the rows above sorted another way. On the Waveshare 7 they hold the rows its tube uses, and
  each app has more in its own SET.
- **The gear** under the scope opens the RADAR tab. On the round glass these rows and the units are under VIEW. All of it
  is off until you turn it on. TYPE, DATA BLOCK and AUTOPILOT change the labels on the maps too; the rest is
  for the radar look only:
  - **LOWEST** and **HIGHEST**: only planes between these two heights. The picked plane stays.
  - **TYPE**: the label says the plane's type, `B738`, where it says the height; a plane that has not said its
    type keeps its height there. Its colour says the height either way.
  - **DATA BLOCK**: the label says climbing or coming down, and the speed in tens of knots, as a
    controller's data block does: `37` is 370 kt. With SPEED in km/h or mph, tens of those.
  - **AUTOPILOT**: the label says the height set on the autopilot, when the plane sends it: `FL280>350`.
  - **VECTORS**: a line ahead of each plane, its length says how fast.
  - **SWEEP**: the beam as bright as ever (FULL), DIM, or OFF, the ground then lit evenly. Not on e-paper,
    which has no beam. On the big screens OFF, SOFT, MEDIUM or CLASSIC: a plane glows as the beam passes it
    and fades before the beam comes round again.
  - **BEAM SPEED**: how long the beam takes to go round: FAST 6 seconds, MEDIUM 12 or SLOW 20. MEDIUM at
    first. Not on e-paper. The Waveshare 7's radar has its own BEAM in its app's SET.
  - **BEAM STEPS**: a plane moves only when the beam goes over it, as on a real scope.
  - **CLOCK**: the time in UTC. The board asks pool.ntp.org for it as soon as the WiFi is up, whether
    this is on or not.
  - **LOST PLANES**: a plane with no position for 12 seconds goes dim and says CST, for coasting.
  - **CONFLICT**: two planes over 5000 ft that will come closer than 3 NM and 1000 ft within two minutes
    blink red with a line between them. This is a toy: it is public data, and nothing to act on.
- **CARDS** (VIEW, issue #20): SOLID, the labels, the ring's numbers, the degrees and OpenStreetMap's name on
  dark cards that hide the map under them; CLEAR, the map seen through them, as up to 0.16.1. SOLID at first.
  Not on e-paper, which prints its own cards, black on white.
- **FRAMES** (VIEW, issue #21, the boards with the desktop): GLOW, the corners of the buttons and of the screen
  burning white, as 0.18 came; PLAIN, thin lines, as up to 0.17. GLOW at first. Not on e-paper.
- Each row has a small picture beside its name. A switch's word says its state: ON in green, OFF dim.
- A picked plane's panel shows all that is known of it: the height, climb, what is set on the autopilot,
  ground speed, track, airspeed and Mach, the wind where it is, distance, squawk. Not every plane sends all
  of it, and Flightradar24's data has none of what the plane says of itself.
- **Tap a button** to change it, **minus and plus** for numbers. Drag to see the rest.
- The site's **SETTINGS**, under a board's picture, brings out [the panel](#the-panel-round-a-board). A board with no
  panel, one on a version before 0.19, and a window narrower than 980 pixels have the same tabs and rows as SET
  beside the picture, with the same words, and **BOARD**: its name, its version and CHANGE IT. The line above the
  tabs finds a setting by its name or by the words under it, in every tab at once; a setting found is changed right
  there. Each click is a `set` line in the site's console.

### The panel round a board

On the site SETTINGS brings an aircraft's panel out round the board's screen: switches, knobs, levers, lamps and
needles for the settings and for what the board says.

- **The screen in the middle** is the board's own, live. A touch on it reaches the board, a switch on the panel turns
  the setting on the board, and one changed on the board turns its switch here.
- **Always there**: the warning lamps and the WiFi's needle on the left, WINDOW and the light on the right.
- **The panel under the screen** is always the one of the window on it: turn WINDOW, or touch the board, and the
  panel goes with it. All on it works in that window. What several windows share, as RANGE, stands at the same place
  on each, and they turn as one.
- **The row of keys**: the first has the name of the window on the screen, RADAR or WEATHER, and is the way back to its
  panel. SCREEN, UNITS, ALARM, DATA and BOARD are the whole board's and stay out while the windows change. PICKED is the
  instruments of the plane or ship you picked; a round board has them round its glass all the time. **Find a setting**
  brings out the panel it is on, its window with it, and shows it.
- **What a switch does** is said when the mouse rests on it. Drag a knob or a lever, or click beside it. Tab and the
  arrow keys work the panel too.
- **DATA** has the WiFi, the home and the watch list to type, and SEND. **BOARD** has the board's memory, frames and
  clock, the version, STABLE or BETA, and FLASH and FORGET under red covers: lift the cover, then press. In the line
  over it are CHANGE IT, for a board flashed as another one, and RENAME.
- **The line over the first open board** has four colours, NIGHT, SOUND and, in a window 1700 pixels wide or more,
  2 ACROSS: two open boards side by side. The browser remembers them.
- **Several boards** are tiles under the map. An open one takes the whole width and the others go under it; five can
  be open at once.
- The 2.8", 3.2" and 3.5" boards on the 2.8"'s and the 3.5"'s layout, the Waveshare 7, the round 1.28" ones and the
  4.2" e-paper have a panel. With no board connected the page opens the 7"'s by itself, with a demo sky.
- Every switch and dial of the 7"'s, window by window, is in [its book](https://github.com/KirinDenis/OWLOS-FLIGHT-RADAR-BOOK/blob/main/7in/OWLOS-FLIGHT-RADAR-7IN-DASHBOARD.pdf).

### No WiFi yet: the demo

![The demo sky with DEMO in big letters and the SET UP WIFI button](shots/guide/demo.png)

- Without WiFi the board flies a made-up sky and says **DEMO** in big letters. Under it why: no WiFi
  set up yet, the one set can't be seen, or its password looks wrong.
- **SET UP WIFI** opens the networks.

### The networks

![The WiFi networks the board hears, with arrows](shots/guide/wifi.png)

- The networks the board hears, the strongest first. A lock asks for a password, OPEN does not, SET is
  the one in use, SAVED one it remembers: a tap joins it with no typing.
- **Tap your network**. **LOOK AGAIN** looks round once more. The ESP32 hears 2.4 GHz networks only.

### The password

![The keyboard for the WiFi password, with arrows](shots/guide/keys.png)

- Dots for what you typed, the last letter shows for a moment. **SHOW** shows all of it.
- **ABC** gives one capital, **#+=** the signs, **DEL** rubs out, held it goes on.
- **JOIN**: the board joins the network and the real planes come in a few seconds.

### Home

![The keyboard for a new home, with arrows](shots/guide/home.png)

- SET, the HOME row, **CHANGE**: type a town, a postcode, or the point as `48.9 18.1`. **FIND** asks
  OpenStreetMap where it is, a point needs no WiFi. The planes come round the new home at once.
- A postcode is looked for first in the country of the home the board has, then anywhere. One from
  another country goes with its name: `10115, Germany`. OpenStreetMap does not know every full postcode,
  the town's name always works.
- **#+=** has the space. The round board, the RPi LCD and the 1.9" board take their home from the site.

### Watch

![The keyboard for the planes to follow, with arrows](shots/guide/watch.png)

- SET, DATA, the WATCH row (or WATCH on a picked plane's panel, or the site's SETTINGS, DATA): up to 8
  planes, by commas. A
  callsign as the plane sends it (EZY12AB, BAW123, not the flight number on a ticket), a registration
  with its dash (G-EUPT), or the hex address (4CA7B4).
  Letters come out as capitals by themselves, **#+=** has the comma and the dash. **SAVE**, empty: nothing
  watched.
- One comes in range: **EZY12AB IN RANGE**, and the board picks it on the scope (unless you picked
  another one). The others it asks the free networks about, one every 15 seconds: **EZY12AB IS FLYING**
  when one takes off anywhere, **LANDED** when it is down. The WATCH row says how many fly and how many
  are in range.
- The round board, the RPi LCD and the 1.9" board take their list from the site, step 2.

### The LED

- The 2.8", 3.2" and 3.5" CYD have an RGB LED on the back, the ES3C28P and the NM-CYD-C5 a WS2812. SET's LED
  tab has a row for each thing that lights it, ON or OFF: **SOS** red and blinking fast, an emergency
  squawk (7500, 7600, 7700) round home; **WEATHER** yellow and slow, a weather warning comes;
  **IN RANGE** green, a watched plane comes; **TAKE-OFF** blue;
  **LANDING** cyan; **ANY NEAR** white, any plane in the air within **HOW NEAR** of home (1, 2, 5 or 10 km,
  or nautical miles, or miles); **NO DATA** amber and steady, the WiFi set is not there or no answer. When
  two are lit, the first in that order shows.
- **BRIGHTNESS**: low, mid or high. **HOW LONG**: till the screen is touched (a minute at most),
  10 seconds, or while it lasts. A touch on the screen puts it out. **TEST**: red, green, blue in turn.
- **RED ON**, the CYDs only: GPIO 4 or GPIO 22. The red one is on GPIO 4 on the CYD and on GPIO 22 on
  LCDWIKI's (and Elegoo's) ESP32-32E boards, and nothing on the board tells which. No red in the test: tap
  it, the test runs again on the other pin.
- **ON SCREEN**: what lights the LED lights the screen too, in the same colour. The look's button at the
  top right fills with it and blinks with it, its name in dark letters; the round glass lights its rim
  instead. With the desktop the house at the top right fills with it in every app, and on the desktop the owl's rim. On by itself, so the CYDs whose LED is on the back say it at the front. A blink shorter than
  0.4 s is 0.4 s on the screen, as the big screens draw a few times a second. A touch puts out both.
- The boards with no LED have the same rows on an **ALARM** tab (on the round glass under DATA), the screen
  alone, with no BRIGHTNESS, TEST or RED ON. The e-paper screens have none: paper cannot blink.
- The site's step 2 has a few ready sets of them, the brightness, how long and the red one's pin.

### ABOUT and a new version

![ABOUT with arrows: this version, what the site has, how to update, the code to scan, the address, BACK](shots/guide/about.png)

- SET, DATA, **ABOUT**: the version the board runs, the one the site has, the board, whether an FR24
  key is stored, and a QR code to the site with its address under it.
- A board on WiFi asks the site which version it has once it is up, then twice a day (`version.json`
  next to the page). When the site's is newer, a small **NEW VERSION** note shows: in the panel's title
  over the radar (NEW and the number on the 2.8"), under the town's name over the map and over the radar
  without its panel, under home on the round glass. A tap on it opens ABOUT. Nothing else changes.
- To update: plug it into a computer with the site open, then UPDATE in the bar, or FLASH in its SETTINGS, BOARD.

![The radar with the NEW VERSION note in the panel's title](shots/guide/news.png)

### The 2.8" CYD: which screen

![The 2.8 inch board in its first seconds, the card that says to press BOOT](shots/guide/screen.png)

- It is sold with three different screens. It starts as the USB-C one (v2), the one most boards have.
  Wrong colours or a mirrored picture: press **BOOT** in the first seconds after power on. It goes v2,
  v1 (micro USB), v3 (ST7789) and keeps the one you stop at. The picture is 0.18; 0.17 shows the
  same card over the radar.
- The ES3C28P has the same three and starts as v2 too. The NM-CYD-C5 has two: RGB first, then BGR, for
  red and blue swapped, and so has the 3.2" CYD. The CrowPanel Advance and the ZLX-ESP32-2 have the same two, BGR first. The 5" boards have them too,
  RGB first.

### The round glass

![The round glass with arrows to the menu, the rim and a plane](shots/guide/round.png)

- The whole glass is the scope. **Tap an empty spot** for HUE, the look, LIST and SET.
- **Tap a plane** for its card under home, tap the card for the next one.
- The rim turns the map and inside zooms, like on the square boards.

### And

- **Hold BOOT** to go back to the scope from any page.
- **Hold a finger 4 s** on an empty spot to align the touch again.
- **The RPi LCD** and **the 1.9" board** have no touch: BOOT steps through the planes, held it changes the range.

## If it ever stands still

Plug it into a computer and press READ WHAT IT HAS on the site, step 2. The board says how long it has
been running, what it started after (power on, the reset pin, a watchdog, a crash) and, to a minute, how
long the run before lasted. It keeps that through a reset and a power cut. If opening the port restarted
it, the run before is the one that stood still.

## The moving layer

On the Waveshare 7 and 7B and the Guition JC8012P4A1C the sweep turns at the panel's own frame rate:
about 34 frames a second on the 7, 30 on the 7B and 52 on the JC8012. This is Michael Caldwell-Waller's
work (chipguyhere), made in the fork
[chipguyhere/OWLOS-FLIGHT-RADAR-7-7B](https://github.com/chipguyhere/OWLOS-FLIGHT-RADAR-7-7B) and brought
in here. The notes on the design, the measurements and what is still open are in
[FORK-NOTES.md](FORK-NOTES.md), and the fork has
[a video of the 7B](https://github.com/chipguyhere/OWLOS-FLIGHT-RADAR-7-7B/blob/main/media/wave7b.mp4) on
live traffic.

Since 0.17 the two 5" Elecrow CrowPanels, the Advance 5.0 and the plain 5.0, have it too, through
the same library with their own pins and clocks. That is experimental: an owner runs the Advance build
and finds the sweep very smooth; the plain 5.0 has not run it yet. Up to 0.16 they drew the whole picture again for every frame, a few frames a second. A line in
`firmware/CMakeLists.txt` (`RADAR_RGB_LAYER`) puts a board back on that way.

From 0.19 the Waveshare 7's apps are drawn by a radar tube of its own (`firmware/main/tube.c`): every pixel of the
scope is lit anew each frame, 34 frames a second.

- The frame in PSRAM holds only what stands still, and is drawn again in the background as time allows.
  The planes, the sweep and the compass ring are laid over each piece of it while the panel is fed:
  after a chunk of the frame lands in a bounce buffer, the fill lays the moving layer over it just
  before the panel scans it.
- The fill works out the sweep itself for every panel frame. The planes, their labels and the compass
  ring are made into a layer on the other core a few times a second, and the fill blends it in with the
  chip's 128-bit PIE instructions.
- The heaviest chunks of the next frame are composed ahead of time, so they never race the panel.
  Popups are cut out of the layer, and while a finger turns the compass the layer is the ring alone.
- The layer, `firmware/main/ovl.c`, knows nothing about the board. The panels are driven by
  chipguyhere's board and display libraries, vendored in `firmware/components/chipguy_lcd7_7b` and
  `firmware/components/chipguy_jc8012` with a small Arduino shim. Their licences are in those folders.
  chipguyhere's libraries for other ESP32-S3 RGB and ESP32-P4 boards are at
  [github.com/chipguyhere](https://github.com/chipguyhere).
- It suits an ESP32-S3 with an RGB parallel panel, by rows, or an ESP32-P4 with a DPI or MIPI-DSI panel,
  by rows or by columns. An SPI or QSPI panel keeps its own frame memory and has no feed to lay anything
  onto, and the other ESP32 chips have no PIE.
- The JC8012P4A1C's planner uses PIE from a task that can be preempted, which needs a fix to ESP-IDF
  5.5's FreeRTOS port (espressif/esp-idf `51d5738ad769` on release/v5.5, in no 5.5.x release yet). On a
  stock 5.5.x, set `OVL_PLANNER_PIE` to 0 in `ovl.c`, or thin 8-pixel slivers appear.

## Build it yourself

The firmware is ESP-IDF 5.5. The screen code in `core/` is plain C, the same files build the firmware
and a PC preview.

- `firmware/BUILD.BAT <screen> [COMx]` builds one screen's firmware (and flashes it to COMx). Screens:
  `ili9341` (2.8" CYD, the default), `st7796` (3.5" CYD), `esp2432s032` (3.2" CYD), `gc9a01` (round), `2424s012c` (round, ESP32-2424S012C), `ili9486` (RPi LCD),
  `es3c28p`, `nmcydc5`, `zlx2`, `fnk0104n`, `crowadv28`, `crowadv50`, `crow50`, `jc8048w550`, `tab5`, `esp4827s043`, `crow70`,
  `wave7`, `wave7b`, `jc8012`, `ili9488s3` (an ILI9488 by hand on an S3), `wt32s3`, `hw656` (1.9"),
  `wave128` (round, Waveshare ESP32-S3-Touch-LCD-1.28), `jc4827w543` (4.3", Guition JC4827W543), `cores3` (2", M5Stack CoreS3),
  `epd400` (4.2" e-paper), `epd792` (5.79" e-paper, not run on one yet and not on
  the site). Each screen has its own build folder and sdkconfig.
- `firmware/build.sh <screen> [port]` does the same on macOS and Linux for `wave7`, `wave7b`, `jc8012`,
  `crow70`, `crow50`, `fnk0104n`, `2424s012c`, `jc4827w543` and `cores3`.
- `.github/workflows/pages.yml` builds them all in Espressif's ESP-IDF image and publishes the site
  with them on GitHub Pages, on every push to main. Run workflow with a board's build name in "board" builds that
  board only, in a few minutes: in a fork it becomes the fork's own flasher site, here it is built and never
  published. The road for a fork of your own: `skills/github-fork-build-publish`.
- The version is the first `## ` line of `CHANGES.md`: the firmware is built with it, and the site
  publishes it in `version.json` for the boards and shows the file as its history. A new version is a new
  section at the top of that file, with a line under its heading that says it in a few words.
- At the bottom of the page the radar's history, one window of the page's own windows (`site/win.js`) with
  three views, all in `site/history.js`, and a panel beside them. TOWER is
  [OWLOS Git Tower](https://github.com/KirinDenis/OWLOS-GIT-TOWER), our own project, in a frame: the
  repository's history as a tower of time, read from this site's own `history.txt`, which the workflow writes
  from git log with `.github/history.sh` (the same script as the tower's own): each commit's subject, hash and
  lines, of the people their names only. FORKS, `site/forks.js`: the repository's forks on a scope of their
  own, each a blip at the day it was forked, as far out as it is behind; bright, with a trail, when it has
  work of its own, ringed by its pull requests to us. It reads `forks.json`, which the workflow writes with
  `.github/forks.mjs` and its own token, so a visitor's browser asks GitHub nothing. BOARDS: the versions on
  the radar's own dial, a ring a version, a line a board, coloured by its chip; the beam lights each board as
  it passes. What each version brought comes from `CHANGES.md`,
  the line under the heading first, and which boards it had from `fw/versions.json`: a new version draws
  itself. Without `forks.json` FORKS is not offered.
- The map of boards and its table are a window of their own, "Boards around the world": the table names
  each board in its chip's colour, as the history's dial does, and cuts its flashes by version in one cold
  white, the newest the brightest: a version is an order, not a kind, so it takes no hue a chip has. The
  boards online now are in green.
- `(beta)` on that line makes it a beta, `## 0.16.1 (beta)`. The site keeps it beside the stable, in
  `fw/<version>/<board>/`, and offers it as a choice when flashing, and in a connected board's BOARD tab; the stable stays in `fw/<board>/` and
  is still what the site flashes unless the beta is picked. `version.json` says both: `version` is the
  stable, which every board compares with, and `beta` the beta, which only a beta build follows. A beta
  needs a number above the stable, a new beta replaces it, and the next stable version at the top of the
  file ends it. A beta found good becomes the stable by taking `(beta)` off its line.
- The site keeps each version's firmware (`.github/archive.sh`): the newest stable in `fw/<board>/`, the older
  ones in `fw/<version>/<board>/`, all of them listed in `fw/versions.json`. Each run takes the older
  ones from the site as it is and puts its own build next to them, nothing is built again. Every
  build of a version replaces that version, the older ones are never touched: to keep a build, give
  the next one a new number. A lower number than one the site has, or a file of an older version the
  run can't fetch, stops the workflow and the site stays as it was. Each run also keeps all of them
  as its `site-fw` artifact for 90 days. 0.2 and 0.3 came before the site kept versions: they come
  once from the runs that built them, `.github/archive-seed.txt`.
- `tools/QrBake` (.NET 8) writes the site's address and its QR code into `core/qr_site.h` and `.c`.
- `tools/AirlineBake` (.NET 8) writes `core/airlines.h` and `.c`, the airlines by the first three letters of a
  callsign, from OpenFlights' `data/airlines.dat` (ODbL 1.0): `dotnet run -- airlines.dat ../../core`. Only the
  ones it marks as flying, a few out of date codes set right by hand in the tool, no Russian airlines, the names
  in English letters (AEROMEXICO, WIDEROE). Then `dotnet run -- --json ../../core ../../site/map/airlines.json`
  writes the same table for the plane card on the site's map, which names the airline as the board does.
- `web/BUILD.BAT` (Emscripten in `C:\emsdk`) builds `core/` for WebAssembly, once for each kind of
  screen: `web/index.html` is the radar in a web page, the 800x480 boards' big face. A demo sky till a board is connected over Web Serial, then the board's
  planes, and what a finger does on either side goes to the other. Serve that folder with any web server.
- `tools/preview/BUILD.BAT <screen>` (Visual Studio 2022) draws every page on the PC into `shots/`.
  `TOUR.BAT` films the how-to tour, `GIF.BAT` makes the GIF above from it (both with ffmpeg).
- `tools/Guide/GUIDE.BAT` (.NET 8) puts the arrows on the shots: `shots/guide/`, from `notes.txt`.
- `tools/FontBake` bakes the fonts in `core/font_*.c`.
- `tools/StarBake` (.NET 8) bakes `core/stars.c` and `core/stars.h`, the stars and the constellations of the
  desktop's SKY, from the HYG database's `hyg_v44.csv` (CC BY-SA 4.0): `dotnet run -- hyg_v44.csv ../../core`. The figures
  and the names are lists in the tool. `dotnet run -- hyg_v44.csv check` tries its sums on a worked example.
- `tools/WorldBake` (.NET 8) bakes `site/world.js`, the countries of the map of boards, from Natural Earth's
  1:110m countries (public domain): `dotnet run -- ne_110m_admin_0_countries.geojson site`. Natural Earth's
  default file draws Crimea as Russia's: the tool gives it back to Ukraine and stops if a test point of
  Ukraine lands in another country. `site/stats.js` draws the map and the counts from our server's API,
  nothing when it does not answer; `tools/stats-sample.json` is made-up counts for a local look only
  (`bash tools/assemble.sh`, then `index.html?stats=sample`).
- `server/` (.NET 8) is that server, RadarStats, on `radar.owlos.sk`: `server/README.md` says what it keeps,
  `server/deploy/README.md` how it goes on the machine. `server/public-url.txt` is the switch: the site's
  workflow writes it into `version.json`, the page and the boards report only where it says, and empty
  it says nowhere.

What is where:

- `core/`: the sky (the networks' answers read piece by piece), the demo sky, the map from
  OpenStreetMap's tiles, the drawing, the fonts, the pages and the touch.
- `firmware/`: the boards, the screens and the touch chips, WiFi and HTTPS, the tiles in the flash,
  the settings in NVS, the USB console.
- `site/`: the page that flashes the boards and sends them their settings.
- `skills/`: what we learned building it, in the Agent Skills format, and `AGENTS.md` for an AI agent.
- `decomposition/`: ideas of the skills cut out into small projects that build on their own.

Pull requests are welcome. They go to the next version's branch (now `0.20`), not to `main`: see
[CONTRIBUTING.md](CONTRIBUTING.md).

## The site's console

The site has a console: CONSOLE at the top right, or Ctrl+`. It works on the boards on the page's cable
the way a shell works on files, and a line typed there acts on the live board at once.

- `help` lists the commands, `man NAME` says more of one.
- `boards` lists your boards, connected or not. Each has a name, `2.8-cyd`, `1.28-round`, with the end of its
  MAC when two are alike. `use NAME` shows one, `use all` all of them.
- `set NAME=VALUE ...` on the board on show, `--board NAME` on another, `--all` on every one: theme, look,
  range, map_up, map, names, labels, cards, frames, flip, backlight, night, dimming, touch, wxpage, wx_for,
  look_for, source, server, ground, watch, count_me, alerts, distance, altitude, speed, temp, pressure, wind,
  rain, lowest, highest, type, block, autopilot, vectors, sweep, beam_step, clock, lost, conflict, led, led_near,
  led_screen, led_level, led_hold, led_test, led_red. As many at once as you like: `set look=radar theme=amber
  backlight=25 --all`, `set wx_for=1 look_for=3`, `set lowest=100 highest=all led=sos,near led_near=5`
  (a height as a flight level, hundreds of feet), `set map_up=90 watch=BAW123,G-EUPT` (commas, no spaces;
  `watch=none` empties the list).
- `home PLACE` moves a board's home to a town, a postcode or a point: `home Leuven`. `ships PLACE` says where SHIPS
  looks on a board with the desktop, `ships home` takes it back round home.
- `wifi` lists the networks a board keeps, `wifi add NETWORK` asks for the password, `wifi forget NETWORK`.
- `screen V2` (or V1, V3, RGB, BGR) says which screen a board was sold with.
- `key down` (or menu, up, ok, exit) presses a key of the 4.2" e-paper, `key ok --hold` holds it. One at a
  time: the next goes when the board has printed what the last one asked for, as its keys beside its picture.
- `map` works the map at the top of the site: `map night`, `map go trencin`, `map go Leuven`, `map view side`,
  `map tracks on`, `map pick BAW123`, `map hide clouds`. `map list` lists the planes and ships it shows, `map` alone what
  it shows and where.
- `log` shows what the board said, `log on` as it says it, `--all` every board's.
- `send LINE` sends one line as it is, `send OWLOS GET`; the lines are in The USB console below. One with
  JSON goes in single quotes, as a shell wants: `send 'OWLOS SET {"led_test":1}'`.
- `flash` writes the version the board follows, stable or beta. Its settings stay.
- Each board is a folder, `/boards/NAME`, with the files `info`, `config`, `wifi` and `log`. `cat config`
  reads its settings as `NAME=VALUE` lines, and writing the file sets them on the live board:
  `echo theme=amber > config`, or `cat /boards/2.8-cyd/config > /boards/1.28-round/config` to give one board
  all another one has. A line a board does not take, a light that does not dim, is said and left.
- It is a shell: `|` into `grep`, `sort`, `head`, `tail` and `wc`, `history` for what you typed (never a
  password), and `alias` for a word of your own:
  `alias evening='set look=radar theme=amber backlight=25 --all'`, then `evening`.

## The USB console

The site talks to the board over the USB cable at 115200 baud, a line each way. Scripts can do the same.

- `OWLOS HELLO` is answered with `OWLOS READY flight-radar <version>`.
- `OWLOS GET` is answered with `OWLOS CFG {...}`: the network's name, `nets` (all it remembers, names only;
  `OWLOS SET {"forget":"name"}` takes one out), home (`lat`, `lon`, `place`, `country`), `src`, whether a
  `key` is stored, `up`, `flip`, `theme`, `look`, `map`, `ground`, `watch`, `vectors`, `beam_step`, `clock`,
  `block`, `autopilot`, `lost`, `conflict`, `type`, `cards`, `sweep`, `beam_speed`, `speed_unit`, `frames`, `fl_lo`, `fl_hi`, `utc` (seconds since
  1970, 0 not known), `led`, `led_level`, `led_hold`, `led_near`, `led_red`, `version`, `newest` (the
  site's, `""` not heard yet), `uptime` and `ran` in seconds, `reset`, `help` (counted on the map of boards:
  0 never asked, 1 yes, 2 no), `bare` (1 the radar and the weather without their panel), `alerts` (the
  weather's warnings shown), `names` (the map's names on the dark looks), `wx_for` and `look_for` (the
  weather and the look taking turns, in minutes), `led_screen` (1 the LED's events light the screen too; not
  on e-paper), the weather's units `temp_unit`, `pressure_unit`, `wind_unit`, `rain_unit` and `cc`, home's
  country by its two letters (`""` not known yet), `server` (FREE SERVER: 0 adsb.lol, 1 adsb.fi), `touch` (1
  where TOUCH aligns the screen; both 0.18.1 on), where SHIPS looks on the boards with the desktop,
  `ships_home` 1 or `ships_lat`, `ships_lon`, `ships_place` and `ships_country`, `backlight` and `night`
  where the light turns down, `bl_pwm` on the Waveshare 7, the windows' own settings there (`tube_look` to
  `map_light`, as in SET), and `screen` on the 2.8" boards. Never the password, never the key.
- `OWLOS SET {...}` with any of `ssid`, `pass`, `key`, `lat`, `lon`, `place`, `country`, `src` (`free` or
  `fr24`), `up` (degrees), `flip`, `theme` (0 to 4; 0 to 2 on the Waveshare 7), `look` (0 radar, 1 map, 2 classic, 3 weather), `wxpage`
  (the weather's page: 0 the dial, 1 the pressure, 2 the temperature; not kept), `map`, `ground` (1 planes
  on the ground shown, 0 hidden), `vectors`, `beam_step`, `clock`, `block`, `autopilot`, `lost`, `conflict`,
  `type` (each 1 on, 0 off), `cards` (1 CLEAR, the map seen through the cards under the writing, 0 SOLID),
  `sweep` (the radar's beam: 0 FULL, 1 DIM, 2 OFF; on the big screens 0 is SOFT, 3 MEDIUM, 4 CLASSIC), `beam_speed`
  (once round: 0 FAST 6 s, 1 MEDIUM 12 s, 2 SLOW 20 s; 0.19 on), `speed_unit` (the planes': 0 knots, 1 km/h, 2 mph), `frames` (0 GLOW, 1 PLAIN; 0.18.5 on), `fl_lo`, `fl_hi` (flight levels, 0 no limit), `watch`
  (`"EZY12AB, G-EUPT"`, `""` empties it), `led` (what lights it, added up: 1 SOS, 2 in range, 4 take-off, 8
  landing, 16 any near, 32 no data, 64 weather), `led_near` (1, 2, 5 or 10 of the distance unit),
  `led_level` (0 low, 1 mid, 2 high), `led_hold` (0 till touched, 1 10 s, 2 while it lasts), `led_red` (4 or
  22, the red one's GPIO), `led_test` (1: red, green, blue once), `server` (0 adsb.lol, 1 adsb.fi, asked
  first), `touch` (1: the crosses on the screen, as SET's TOUCH; not kept), `help` (0, 1 or 2, as in GET),
  `bare` (1 the radar and the weather without their panel, 0 with it), `alerts` (the weather's warnings
  shown, added up: 1 storm, 2 pressure, 4 air, 8 radiation), `names` (the map's names on the dark looks: 0
  soft, 1 thin, 2 bold), `wx_for` (the weather by itself, minutes: 0 off, 1, 2, 3, 5 or 10), `look_for` (the
  look between, minutes: 1, 2, 3, 5, 10, 15, 30 or 60), `led_screen` (1 on, 0 off), the weather's units,
  each 0 home's country's own: `temp_unit` (1 C, 2 F), `pressure_unit` (1 hPa, 2 mmHg, 3 inHg), `wind_unit`
  (1 km/h, 2 m/s, 3 mph, 4 knots), `rain_unit` (1 mm, 2 inches), `ships_home` (1: SHIPS looks round home) or
  `ships_lat` and `ships_lon` with `ships_place` and `ships_country` (round that point), `backlight` (0
  100%, 1 50%, 2 25%, 3 10%, 4 5%, 5 2%), `night` (0 off, else a step as `backlight`), `bl_pwm` (the
  Waveshare 7: 1 the backlight mod, it dims by PWM on GPIO 6, 0 the picture is drawn darker), on the Waveshare 7 what its
  windows' SETs have, `tube_look` (0 CLASSIC, 1 DIGITAL, 2 SOFT), `tube_labels`, `tube_lines`, `tube_rings` (1
  shown), `tube_beam` (0 SLOW, 1 MEDIUM, 2 FAST), `tube_behind` (the ships behind the planes: 0 none, 1 faint, 2
  clear), `tube_away` (where the side is away, added up: 1 RADAR, 2 SHIPS, 4 MAP, 8 WEATHER, 16 WIFI SCAN, 32
  SKY), `sky_show` (1 names, 2 figures, 4 rings), `dome_up` (the direction at the top of SKY's dome, degrees),
  `map_ships` (1 the ships on MAP, 0 the planes) and `map_light` (1 MAP opens light), `screen` (0 v1, 1 v2, 2 v3;
  on the 3.2" CYD, the NM-CYD-C5, the ZLX-ESP32-2, the CrowPanel Advance and the 5" boards 0 RGB, 1 BGR).
  What is left out stays as it is. Answered with `OWLOS OK` or `OWLOS ERR <why>`.
- The big screens take the site's 3D map of home in `OWLOS DESKPIC` lines, each one answered:
  `firmware/main/deskpic.c` says how.

## Data and licences

- The code is MIT licensed, see `LICENSE`. The moving layer and the Waveshare 7, 7B and Guition
  JC8012P4A1C support are Michael Caldwell-Waller's (chipguyhere), MIT too. The libraries in
  `firmware/components/chipguy_lcd7_7b` and `firmware/components/chipguy_jc8012` keep their own licence
  files: MIT, and Apache-2.0 for the panel drivers `esp_lcd_jd9365` (Espressif's) and
  `esp_lcd_panel_dpi_bb` (Espressif's, changed by chipguyhere) in `chipguy_jc8012`.
- Planes: [adsb.lol](https://adsb.lol/) (ODbL) and [adsb.fi](https://adsb.fi/), or
  [Flightradar24](https://fr24api.flightradar24.com/) with your own key.
- Ships: [Open Waters AIS](https://openwaters.io/ais), free for a person's own use. Contains information from the Open
  Waters AIS volunteer database, available under the Open Database License (ODbL) 1.0, and from AISHub, AISStream,
  BarentsWatch, the Norwegian Coastal Administration (Kystverket) and Digitraffic. SHIPS names Open Waters in its panel
  and a ship's card the receivers that heard it.
- The map and the town names: © [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors (ODbL).
- The relief of the site's 3D map, and so of the 3D map a big screen takes from it: [Terrain
  Tiles](https://registry.opendata.aws/terrain-tiles/), Mapzen. ArcticDEM terrain data DEM(s) were created from
  DigitalGlobe, Inc., imagery and funded under National Science Foundation awards 1043681, 1559691, and 1542736.
  Australia terrain data © Commonwealth of Australia (Geoscience Australia) 2017. Austria terrain data © offene
  Daten Österreichs, Digitales Geländemodell (DGM) Österreich. Canada terrain data contains information licensed
  under the Open Government Licence, Canada. Europe terrain data produced using Copernicus data and information
  funded by the European Union, EU-DEM layers. Global ETOPO1 terrain data U.S. National Oceanic and Atmospheric
  Administration. Mexico terrain data source: INEGI, Continental relief, 2016. New Zealand terrain data Copyright
  2011 Crown copyright (c) Land Information New Zealand and the New Zealand Government (All rights reserved). Norway
  terrain data © Kartverket. United Kingdom terrain data © Environment Agency copyright and/or database right 2015.
  All rights reserved. United States 3DEP (formerly NED) and global GMTED2010 and SRTM terrain data courtesy of the
  U.S. Geological Survey.
- The stars' places, magnitudes and colours: the [HYG database](https://codeberg.org/astronexus/hyg) 4.4 by
  David Nash ([CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)), the bright ones only, their places
  turned to 2030. The tables made from it, `core/stars.c` and `core/stars.h`, are under CC BY-SA 4.0 too. The
  constellations' figures are drawn for this project.
- The desktop's icons of MAP, SHIPS and WIFI SCAN (`core/desk_icons.c`): cut from a picture the project's author made
  with [Grok](https://grok.com/). The others are drawn by the code.
- The letters: baked into bitmaps by `tools/FontBake` from [Cascadia
  Mono](https://github.com/microsoft/cascadia-code) (Microsoft, SIL Open Font License 1.1) and [DejaVu
  Sans](https://dejavu-fonts.github.io/) (Bitstream Vera's licence, DejaVu's changes in the public domain).
- The airlines' names: [OpenFlights](https://openflights.org/data.php) airline database (ODbL 1.0). The
  table made from it, `core/airlines.c`, is under the ODbL too.
- The weather and the air: [Open-Meteo](https://open-meteo.com/) (CC BY 4.0). The WEATHER look names it
  in its corner. The air's index is the European Environment Agency's.
- Flashing from the browser: [ESP Web Tools](https://esphome.github.io/esp-web-tools/).
