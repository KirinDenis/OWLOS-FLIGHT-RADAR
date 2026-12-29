# A picture from the page to the board, over the cable

A browser can draw what a board never will: a 3D map of the owner's home with relief, by day or night. So the page draws
it once, packs it and sends it over the same USB console the settings use, and the board shows it under its windows and
keeps it for its next start. In OWLOS Flight Radar 0.19 this is "3D MAP TO BOARD", for the S3 boards with an 800x480 or
1024x600 screen. Source there: `site/map/js/deskpic.js` (packs), `site/link.js` `deskPicture` (sends),
`firmware/main/deskpic.c` (receives, keeps), `firmware/main/lz4_block.c` (unpacks).

How sure: measured on a Waveshare 7": 180 KB, 252 lines, 26 s at 115200 baud, unpacked in 46 ms. The other boards of the
group are built.

## Pack it

- **At most 255 colours, then LZ4.** The palette by an octree over the colours as the glass shows them (RGB565); then
  each pixel's number, in blocks of 4096, each LZ4 packed on its own or stored when that is no smaller. The board needs
  4 KB of scratch and no whole frame. 750 KB of pixels became 165 to 186 KB by night, 213 KB by day.
- **No dithering.** It made the frame half as big again (165 to 246 KB) and the picture no truer.
- Byte layout: `03`, the number of colours, the colours as RGB565 high byte first, the number of blocks, then each block
  with its size (bit 15: stored as it is). No library on either side.
- Too big for the board's room: the page packs it again in fewer colours and tries again. The board says its room first.
- Reading a WebGL canvas: it is cleared after it is shown, so read it inside an animation frame, and look whether it
  holds any colours at all before packing.

## Send it a line at a time

Each line is answered before the next goes:

```
page   OWLOS DESKPIC SIZE                      what it wants and how much room it has
board  OWLOS DESKPIC SIZE 800 480 room kept n
page   OWLOS DESKPIC BEGIN 800 480 180213
board  OWLOS DESKPIC OK 0
page   OWLOS DESKPIC <from byte> <CRC-32> <base64 of 720 bytes>
board  OWLOS DESKPIC OK <bytes so far>         or OWLOS ERR DESKPIC AT <bytes so far>
page   OWLOS DESKPIC END
board  OWLOS DESKPIC SHOWN <ms> <PSRAM free>   then KEPT bytes, or NOT KEPT why
```

- **Every line carries its place and its CRC.** The UART loses bytes now and then (one line in 250, when the board
  writes its flash). The board answers with how far it has got and the page goes on from there. A plain stream would
  have been broken nearly every time.
- 720 bytes a line, because the console takes lines of 1023 letters and base64 makes 960 of them.
- Limits so it can never hang: 3 s for an answer, three silent lines in a row end it, 40 lost lines end it, and the page
  says why in words.
- Baud 115200 was kept: it is what every cable and chip of these boards takes. 26 s with a bar is bearable once.

## What goes with the picture

- **The camera.** The sixteen numbers of projection times view, and a grid of the ground's heights (97 x 97 points, a
  row a line). With them the board puts moving things on the picture where the camera would: `esp32-ui-drawing`,
  maps-on-a-small-screen.md, "A 3D picture under moving things".
- **The place it was made for.** The board shows it only while its home is that place.
- **Day or night**, as the last word of BEGIN, so an older firmware reads the numbers before it and leaves the word.

## Keep it

- The last 256 KB of the map tiles' partition. The header with the camera goes in **last**, so a picture cut short is
  never taken for one. No new partition, so the update keeps the settings.
- The browser keeps the last picture it sent each board, by its MAC, in IndexedDB, and shows it under the board's twin:
  the board never sends it back (that would be another 26 s). One sent from another browser cannot be shown there.
- Copy the owner's kept picture (a read of that part of the flash) before a test sends another over it.

## Name the button by what it does

It was called WALLPAPER first. Nobody knew what pressing it did. "3D MAP TO BOARD" says what goes and where.

## And back again

A browser remembers a picture it sent only for its own address. On another computer, or on a copy of the site at another
port, the twin showed the old desk while the board had the new one, and its owner took it for an old version [seen]. So the
board gives the picture back:

- Its answer about the size also says the kept picture's CRC, its length, and whether it is for home as it is now. The page
  compares the CRC with what it has, and asks only when it is another or none.
- The page asks for one part at a time, 720 bytes each, and the board answers with the place, the CRC and the base64. What
  the board says in between comes through, and a garbled part is asked for again.
- The camera and the ground's rows go back in the same lines they came in. Floats are printed with nine digits, so they are
  the same number again.

180,868 bytes with 97 rows of ground took 32 seconds at 115200 [measured on a 7" ESP32-S3]. The second time the page
opened it asked for nothing. The board drew 34 frames a second before, 17 to 18 while the picture went out and 19 after; the
window on its screen had changed in between, so how much of that is the cable's is not known [measured once].
