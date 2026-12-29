# Settings over USB: the board's line protocol

A firmware on a public page is the same file for everyone, so it cannot carry anyone's WiFi. The board takes
its settings over the cable it was flashed with and keeps them in NVS. Text lines at 115200, so a script or any
terminal can do what the page does. The site's shell on top of these lines is in `site-console.md`.

Real files: `../files/flight-radar/console.c`, `console.h` (the board), `site/link.js` (the page since 0.8),
`../files/rigs/cfgrig.ps1` (the same from PowerShell). The handler `on_line()` is in the Flight Radar's
`firmware/main/main.c`; the 0.4 page's `class Board` lives on in its `site/previous/index.html`.

The same lines cut down to a small program that builds on its own:
[decomposition/settings-over-usb](../../../decomposition/settings-over-usb/README.md). Its `core/line.c` (bytes into
lines, a line too long dropped to its end), `core/json.c` (the reader with its fixes), `core/console.c` (HELLO, GET,
SET all or none), `esp32/main/main.c` (both ports, READY last) and `web/link.js` (the page's side).

How sure: UART0 through a CH340 is measured on the bench boards with `cfgrig.ps1`, and by people on the live
site. The USB-Serial-JTAG path is built: boards with only that port are on the site (the ES3C28P, the Tab5),
but it was not measured on such a board here.

## The protocol

One line each way, the log runs on the same line, the page skips what does not start with `OWLOS `:

```
board  OWLOS READY flight-radar <version> <build> <mac>   at power on, and as the answer to OWLOS HELLO
page   OWLOS HELLO
page   OWLOS SET {"ssid":"..","pass":"..","lat":51.5,"lon":-0.1,"look":1}
board  OWLOS OK                               or OWLOS ERR <why>
page   OWLOS GET
board  OWLOS CFG {"ssid":"..","nets":[".."],"lat":..,"key":true,"version":"0.16.2","newest":"0.15",...}
board  OWLOS ALIGN 1                          its screen waits for the touch alignment, 0: no more
page   OWLOS SKIP                             leave the touch alignment, as holding BOOT does
```

- The word after READY is the firmware's name. The page tells "another OWLOS firmware is on this board" from
  it: "This board runs other OWLOS firmware (...). Flash the Flight Radar first, step 1."
- `<build>` and `<mac>` came in 0.8: the build name (`ili9341`, `tab5`) and the MAC as 12 hex digits, no colons.
  A page that knows several boards tells them apart by the MAC. An older board says only the version, and the
  page asks the person which board it is. The README of the Flight Radar still shows READY with the version
  only: the firmware is the truth.
- Every field of SET may be left out, what is left out stays as it is.
- **The password and the key go in, never out.** GET has no `pass` field and `key` is true or false. The log
  line after SET names the network only. Keep it that way when adding a secret.
- Unknown lines are ignored without an answer, as the log and reset junk come through there too.

The list of settings is in the README, so scripts can use them. The Flight Radar's, as an example of the form:

- GET: the network's name, `nets` (all it remembers, names only), home (`lat`, `lon`, `place`, `country`),
  `src`, whether a `key` is stored, `up`, `flip`, `theme`, `look`, `map`, `ground`, `watch`, the radar options
  `vectors`, `beam_step`, `clock`, `block`, `autopilot`, `lost`, `conflict`, `type`, `cards`, `sweep` (0 FULL,
  1 DIM, 2 OFF; 0.17 on), `fl_lo`, `fl_hi`, `utc` (seconds
  since 1970, 0 not known), `led`, `led_level`, `led_hold`, `led_near`, `led_red`, `version`, `newest` (the
  site's, `""` not heard yet), `uptime` and `ran` in seconds, `reset`, `help` (counted on the map of boards: 0
  never asked, 1 yes, 2 no), `bare`, `alerts`, `names`, `wx_for` and `look_for` (minutes), `led_screen` (the
  LED's events on the screen too; not on e-paper), the weather units `temp_unit`, `pressure_unit`,
  `wind_unit`, `rain_unit`, `cc` (home's country, `""` not known yet), `backlight`, `night`, `server` (the
  free server asked first) and `touch` (1 where the screen's touch can be aligned; both 0.18.1 on), and `screen`
  on the boards sold with several screens.
- SET: any of `ssid`, `pass`, `forget` (a network out of the five kept), `key`, `lat`, `lon`, `place`,
  `country`, `src` (`free` or `fr24`), `up` (degrees), `flip`, `theme` (0 to 4), `look` (0 radar, 1 map, 2
  classic, 3 weather), `wxpage` (not kept), `map`, `ground`, the radar options (each 1 on, 0 off; `fl_lo`,
  `fl_hi` flight levels, 0 no limit), `watch` (`""` empties it), `led` (bits: 1 SOS, 2 in range, 4 take-off,
  8 landing, 16 any near, 32 no data, 64 weather), `led_near` (1, 2, 5, 10), `led_level` (0 to 2), `led_hold`
  (0 till touched, 1 10 s, 2 while it lasts), `led_red` (4 or 22), `led_test` (1: run it once), `server` (0 or
  1), `touch` (1: the crosses on the screen, nothing kept), `help`,
  `bare`, `alerts` (bits: 1 storm, 2 pressure, 4 air, 8 radiation), `names` (0 to 2), `wx_for` (0 off, 1, 2, 3, 5, 10) and `look_for` (1, 2, 3, 5, 10, 15, 30, 60), minutes,
  each only one of its steps, `led_screen` (1 on, 0 off), the four units (each 0:
  home's country's own), `backlight` (0 100%, 1 50%, 2 25%, 3 10%, 4 5%, 5 2%), `night` (0 off, else a step), `screen` (0 v1,
  1 v2, 2 v3 on the 2.8" CYD; 0 RGB, 1 BGR on the boards sold with two screens).
- A new home without `place` and `country`: the board asks OpenStreetMap what it is called.
- A network sent goes first in the five it remembers.

`uptime`, `ran` and `reset` are there for "it hung" reports: how long it runs, how long the run before lasted,
what it started after. A person presses READ WHAT IT HAS and the answer tells whether it restarted by itself.

Lines for the page's live screen of the board (the twin, `fake-board-testing.md`):

```
page   OWLOS SKY ON                 every 30 s while the page shows the board; 60 s unheard and it stops
board  OWLOS SKY BEGIN <server>     then one OWLOS PLANE {json} a plane, in the networks' own words
board  OWLOS SKY END <count>
page   OWLOS SKY OFF                the page went away
page   OWLOS PICK <hex>             a plane tapped on the page, 0: let go
board  OWLOS SEL <hex>              a plane tapped on the board
board  OWLOS WXPAGE <n>             the weather page turned on the board; also once at SKY ON and after a GET
```

A board with the desktop (0.18.2 on) says more, so the twin shows its desktop and goes where it goes:

```
page   OWLOS APP <word>             the twin opened DESK, RADAR, SKY, WEATHER, SHIPS, SCAN or MAP: the board too
board  OWLOS APP <word>             opened on the board; also after a GET. a settings page says nothing
board  OWLOS NET <wifi> <set up> <demo> <rssi> <bytes in> <bytes out>, then for each server
                                    <http> <ms> <asked, ms ago> <answered, ms ago> (-1 never): the tiles' lines.
                                    on a change, else every 5 s
board  OWLOS SEA BEGIN <made up> <lat> <lon>   after each answer of ships while they are on its screen,
board  OWLOS SHIP {Feature}         one a ship in Open Waters' GeoJSON words, read back with the board's reader
board  OWLOS SEA END <count>
```

The ages, not the board's clock: the twin places them on its own. The ship goes out in the words its reader
reads (a writer beside the reader, `sea_feature_json`), so the twin needs no second parser, and a test writes
one, reads it back and compares every field. SHIPS' own point is already in the CFG line (`ships_lat`).

Two more pairs came with 0.19, so that a page turned on one side turns on the other:

```
both   OWLOS SIDE <a> <b> <c> <d>   the page of the side panel in each of four apps (the 7" only)
both   OWLOS AIR AT <page> <find> <channel> <number>   where the WiFi scanner's picture stands
both   OWLOS SEASEL <mmsi>          the ship picked, by its radio's number, 0: none. since 2026-12-29
board  OWLOS AIR NEW|ROW|NET|NOW ..  what the scanner hears, while a page is there: a network by a number and its name,
                                    never by its address. the names are the neighbours': no script prints or keeps them
```

The board says SIDE and AIR AT back, with where it then is, since 2026-12-27 (SIDE in 20 to 50 ms on the 7", measured). They
went once and without an answer before, and a lost one left the page and the board on different pages for good. **Every
line that changes something wants an answer**, a short one too.

SEASEL goes the same way, and three things about it hold for any pick. The board says it **after** its APP line: opening a
window lets the pick go, so said before it the pick was lost at once. The page gets the board's pick before it has the
ships, and only the nearest 24 of them: a picture that has no ship for the pick shows none, but does not tell the board to
let go; it is shown when its line comes (tested with a fake board). And the board takes a pick only after the window that
came before it on the cable is open. The page sends it only to a board that has said SEASEL itself, so an older one is not
asked three times for an answer it does not have.

**The page's line has a setting of a window only when it was changed on the page.** The twin's settings go as one line, and
a value just changed on the board, its CFG still on the way, was put back by the next touch on the twin. The marks go when
the board takes the line, or says the value itself. Then nothing else may read that value out of the line: the panel's own
switch did, and stood still until it got the value from the twin's state (2026-12-29, tested).

GET and SET got `beam_speed` (0 fast, 1 medium, 2 slow), `speed_unit` (0 knots, 1 km/h, 2 mph), and on the 7" what its
windows' own settings hold (`tube_look`, `tube_labels`, `tube_lines`, `tube_rings`, `tube_beam`, `tube_behind`,
`tube_away`, `sky_show`, `dome_up`, `map_ships`, `map_light`). An older firmware ignores a line or a field it does not
know, so the page may send it; and a control whose field is not in the board's GET is shown dark, or not at all.

**An empty list is said too.** The board said its planes only after a good answer, so when the server failed and the
board let its old planes go, the twin kept them for good. `SKY BEGIN` and `SKY END 0` with nothing between is a message
(2026-12-27).

**The first thing after READY goes to the page.** A page that sends its own look or range as it joins puts its idea over
the owner's. Read CFG, take it, and from then on send only what a hand changed [measured, a page of ours did it].

Neither side echoes what the other told it. The firmware has a few more lines for tests on the bench (a kept
test sky, a key as if pressed, the e-paper's grey tables): keep such lines out of the public list, or mark
them TEMP and take them out.

## The board side: console.c

Two ports, one handler:

```c
static console_line_fn s_fn;
static SemaphoreHandle_t s_one;                        // one line at a time, whichever port it came on

typedef struct { char line[1024]; int n, drop; } line_t;   // drop: a line too long, thrown away up to its end

static void take(line_t *l, uint8_t ch)
{
    if (ch == '\r') return;
    if (ch == '\n') {
        if (l->drop) {                                 // the end of the one too long: the next line is a line again
            l->drop = 0;
            l->n = 0;
            return;
        }
        l->line[l->n] = 0;
        /* from "OWLOS " on: a reset (opening the port does one) leaves a few stray bytes in the
         * UART, and glued to the front of the first line they hid its command */
        const char *at = strstr(l->line, "OWLOS ");
        if (l->n && s_fn) {
            xSemaphoreTake(s_one, portMAX_DELAY);
            s_fn(at ? at : l->line);
            xSemaphoreGive(s_one);
        }
        wipe(l->line, (size_t)l->n);                   // a SET's password and key not left here (volatile, kept)
        l->n = 0;
        return;
    }
    if (l->drop) return;
    if (l->n < (int)sizeof l->line - 1) l->line[l->n++] = (char)ch;
    else {                                             // too long for anything we know: all of it goes, to its end
        wipe(l->line, (size_t)l->n);
        l->n = 0;
        l->drop = 1;
        printf("OWLOS ERR a line longer than %d bytes, not read\n", (int)sizeof l->line - 1);   // the page waits for OK or ERR
    }
}
```

- A buffer per port (`static line_t l` in each task), the mutex around the handler only. Both tasks can feed
  bytes at once, the handler touches NVS and shared state.
- Empty lines are skipped (`if (l->n && ...`): this is what lets the page send a `\n` first.
- Finding `OWLOS ` inside the line came from a contributor (chipguyhere) in 0.14: stray bytes from a restart
  no longer hide the first command, even from a page that sends no `\n` first.
- 1023 bytes a line. A longer one is dropped to its end, with a line in the log. Until 0.18 only its front went,
  and the rest of the same line came in as a line of its own and was run (a code review, 2026-12-12; reasoned,
  and run on the PC). The FR24 key is up to 590: watch the sum when adding fields. Since 2026-12-16 a line too
  long is answered `OWLOS ERR`, and the buffer is wiped after every line: a SET's password stayed in it till a
  longer line came over it (a code review; run on the PC).

**UART0**: install the driver with an RX buffer only. The log keeps writing as it always did:

```c
if (uart_driver_install(UART_NUM_0, 2048, 0, 0, NULL, 0) != ESP_OK) { ... }
xTaskCreate(uart_task, "console", 4096, NULL, PRIO, NULL);   // 5 on one core or without PSRAM, else 3 (below)
...
if (uart_read_bytes(UART_NUM_0, &ch, 1, pdMS_TO_TICKS(1000)) == 1) take(&l, ch);
```

- Only when the console is on a UART (`#if CONFIG_ESP_CONSOLE_UART`). On the Tab5 (P4) the console is the
  chip's USB alone (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`): UART0 was never started there, and the UART
  driver waiting for it to answer held the core till the watchdog bit (from the code's note; the Tab5 runs on
  the site; `../../esp32-boards/references/boards/tab5.md`).
- On the JC8012 and the Waveshare 7 the console task's stack goes in PSRAM
  (`xTaskCreateWithCaps(..., MALLOC_CAP_SPIRAM)`): no deadline, and with code run from PSRAM nothing in it runs
  with the cache off (chipguyhere).
- The console task has 4096 bytes and runs `say_cfg` on every GET; a bench note says little room is left
  (reasoned: check the stack before adding to GET).

**USB-Serial-JTAG** (the chip's own USB, S3, C3, C5, C6, P4): read the FIFO with the low-level functions and
**no driver**. Installing `usb_serial_jtag_driver_install` takes over the log's way out too.

```c
#define CHIP_USB (SOC_USB_SERIAL_JTAG_SUPPORTED && !NO_CHIP_USB)   // the Guition 5" uses its pins for I2C
#if CHIP_USB
#include "hal/usb_serial_jtag_ll.h"

/* no driver: it would take over the log's way out too. the chip holds the host back while its
 * 64 bytes are full, so looking every 10 ms loses nothing */
static void usb_task(void *arg)
{
    (void)arg;
    static line_t l;
    for (;;) {
        uint8_t buf[64];
        int n = usb_serial_jtag_ll_rxfifo_data_available() ? (int)usb_serial_jtag_ll_read_rxfifo(buf, sizeof buf) : 0;
        for (int i = 0; i < n; i++) take(&l, buf[i]);
        if (!n) vTaskDelay(pdMS_TO_TICKS(10));
    }
}
#endif
```

A board that uses the chip's USB pins for something else sets `NO_CHIP_USB` in its board file, and the USB
task is not built: the S3 boards with an RGB panel and a CH340 (crow50, crow70, jc8048w550, esp4827s043: I2C
on GPIO 19 and 20, the S3's USB pins) and the ZLX-ESP32-2 (C5: its USB pins 13 and 14 are the backlight and
the screen's DC). Reading those pins as USB would fight the I2C or the screen (from `board.h`).

**The answers** go out with plain `printf`. On chips with USB-Serial-JTAG the IDF default
`CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG=y` sends stdout to that port as well as UART0 (it is in each
build's sdkconfig with nothing asking for it; read from `components/esp_system/Kconfig`, whose help says output
only). So nothing else is needed, and it is why the input must be done by hand. The console is the primary on
UART0, `CONFIG_ESP_CONSOLE_UART_DEFAULT=y`. Boards with both USB ports should work on either (built, not run
here). The JC8012 sets UART0 as its console on purpose: its CH340 port is the one to upload and watch on.

`console_start(on_line)` and the first READY come **last** in `app_main`, see the traps below.

Task priority 3 is under the fetch task's 4. During a TLS handshake the console waits: **HELLO was answered about 2.7 s
late** (measured). Since 2026-12-27 the console has the screen's priority, 5, on boards with one core or without PSRAM,
where a setting pressed on the page took 2 to 2.5 s to be answered while a map was made and now takes 63 to 72 ms
(measured on both CYDs; on the round C3 seven presses in a row took 16 s, now 3). With PSRAM it stays 3. The page still
retries, for the boards out there that run an older firmware.

### A flat JSON reader, no library

`json_str()` and `json_num()` in `console.c`: find `"key":` in a flat object, skipping the inside of other
strings. `\uXXXX` goes back to UTF-8 (a letter written as its number), `\n \t \\ \"` are handled. Used for
SET, for `version.json` and for OpenStreetMap's answers. Fine for what we send, not a general parser. The
other way, `json_esc()` in `main.c` escapes `"` and `\` and turns control characters into `?`.

Seven fixes it needed, all from the code:

- `\u` reads up to four hex digits and no further. A text cut short after `\u` (Nominatim's answer is cut at
  2 KB) was read past its end, and a short one like `\u12"` took the closing quote with it. `\u` with no digit
  is left out.
- `json_num` answers "not found" for NaN and infinity (`isfinite`): a NaN home passed every range check and was
  kept.
- A letter past the first 65536 comes as two `\u` (a surrogate pair): joined into one UTF-8 letter of four bytes.
  Each half was written as a letter of its own, six bytes that are no UTF-8. A half alone and `\u0000`, which
  would end the text there, are left out (0.18, a code review; run on the PC).
- `json_num` wants a digit, and in tens: `-` alone read as 0 and took a home to the equator, and `strtod` reads
  `0x10` as 16 (0.18, the same review; run on the PC).
- `json_str` wants the closing quote: a string with none is not a value. It read to the end of the buffer and
  answered "found", so a SET cut inside a password kept the front of it (2026-12-16, a code review; run on the
  PC).
- Cut to its field, a string ends at a letter's end and `json_str` answers 2, not 1: a 33-byte network name
  ended in half a letter, and a letter as its number that did not fit was skipped while a shorter one after it
  went in, a hole. The handler answers ERR for a name, a password or a key cut so (the same review; run on the
  PC).
- `\r \b \f` go back to their bytes, as `JSON.stringify` writes them: they came in as the letters r, b and f,
  and a network's name may hold any byte (the same review; run on the PC).

### The handler, in order

```c
static void on_line(const char *line)
{
    if (!strncmp(line, "OWLOS HELLO", 11)) { say_ready(); return; }
    if (!strncmp(line, "OWLOS GET", 9)) { say_cfg(); return; }
    if (!strcmp(line, "OWLOS SKIP")) { s_skip_align = 1; return; }
    /* SKY ON / OFF, PICK, and the test lines */
    if (strncmp(line, "OWLOS SET ", 10)) return;
    /* all of it or none: json_whole() says every string and bracket is closed, nothing after the last one */
    if (!json_whole(line + 10)) { printf("OWLOS ERR the settings came cut short, send them again\n"); return; }
    const char *j = line + 10;
    /* copy the current settings under the lock, overwrite what the line has */
    /* range-check each field: bad values are skipped, one that matters answers: */
    if (c.lat < -90 || c.lat > 90 || c.lon < -180 || c.lon > 180) { printf("OWLOS ERR home is not on Earth\n"); return; }
    store_save_secrets(&sec);
    store_save_cfg(&c);
    /* into the live state under the lock, then */
    if (wifi) net_reconnect(&sec);
    ESP_LOGI(TAG, "settings from the site: network \"%s\", ...", sec.ssid, ...);   /* never the password */
    printf("OWLOS OK\n");
    xTaskNotifyGive(s_fetch);                          // a new setting cuts the wait short
}

static void say_ready(void)
{
    uint8_t m[6] = { 0 };
#if CONFIG_IDF_TARGET_ESP32P4
    esp_read_mac(m, ESP_MAC_BASE);     // the WiFi's MAC is the C6's: the P4's own base one, as fixed to this board
#else
    esp_read_mac(m, ESP_MAC_WIFI_STA);
#endif
    printf("OWLOS READY flight-radar %s %s %02x%02x%02x%02x%02x%02x\n", FLIGHT_VERSION, board_name(), m[0], m[1], m[2], m[3], m[4], m[5]);
}
```

Save, then apply, then OK: OK means it is in flash. Every way out of the handler says OK or ERR once, and the
page waits for one of them (`sendSet` below).

## The page side since 0.8: class Link

`../files/flight-radar/site/link.js`. Web Serial, Chrome or Edge, https or localhost, and a click: only a person
can pick a port, but a port the browser allowed before comes back with `navigator.serial.getPorts()`.

- `open()`: `port.open({ baudRate: 115200, bufferSize: 65536 })`. A port that does not open says why:
  "Another tab or program may have it: the previous page, a serial monitor. Or its USB chip stopped answering:
  take the cable out and put it back".
- Then the signals: the browser opens a port with DTR and RTS both on. **RTS goes off first, then DTR**: on the
  usual two-transistor circuit EN is never pulled low that way, and on the chip's own USB the line state never
  passes through "reset". So opening does not restart the board. DTR first did, on every open, and on the
  chip's own USB under Windows, whose driver may not send an RTS change alone, it could hold the chip in reset:
  a dark screen until the cable came out. (Read from source: the fix and its note in `link.js`. The older
  measurement, that opening a port restarts a CYD even with DTR and RTS off, was made with both dropped at
  once, and by .NET's SerialPort, which opens with both up; it still holds for those.)
- `pump()`: a reader loop. `\r` and ANSI colours are stripped (IDF's log is coloured), and since 2026-12-16
  every other control sequence and control letter but the tab: a board's line with `ESC [2J` in it cleared the
  site's console, as its own clear does, the errors being read in it too (a code review; read from the code).
  A line that starts `OWLOS ` and is not a PLANE or SKY line goes to a queue of 64 for `expect`; every line goes
  to `onLine` for the log. A `BreakError`, `BufferOverrunError`, `FramingError` or `ParityError` breaks only the read: a new
  reader carries on. A restarting board is full of them; a CP210x reports them, a CH340 hardly ever. Any other
  error is the port going away.
- `send(line)`: a newline first, `\n` + line + `\n` (bytes garbled while the board restarts would otherwise
  glue onto the command). One writer at a time, chained; a write that failed fails alone. A write the cable has
  not taken in 2 s is aborted: a USB chip that stopped answering would otherwise hold the writer for ever, and a
  port with a writer on it can never close again.
- `hello(tries = 8)`: HELLO, then 800 ms for READY, up to eight times; returns `{ version, build, mac }`, or
  null for another firmware.
- `config()`: GET, 3 s for CFG, `JSON.parse` of it. So `json_esc` on the board has to be right for odd network
  names. A CFG line that does not parse (noise while the board starts) is asked for once more: the throw let
  the board go (2026-12-16, a code review).
- `sendSet(json)`: SET, then up to 5 s for `OWLOS OK` or `OWLOS ERR why`, null for nothing. An answer to an
  earlier SET nobody waited for is dropped first. Without it the form said "Sent" over an ERR or over silence
  (the same review). The settings form and the console's `wifi`, `home`, `ships` show what the board said.
- `keepSet(text)` (2026-12-27), for the settings pressed on the page: SET, 3 s for the board's OK, sent again up to
  three times. `text` is a function, asked when the line goes: presses that come while one is on its way wait and go as
  **one** line with the last state, not as ten. Until then the page sent and forgot, and one long line in forty was
  lost. In 428 presses on five boards afterwards 3 lines were sent again and none was lost (measured). Not taken three
  times, it asks GET, so the page shows what the board has and not what was pressed.
- `keepPage(word, text)`, the same for SIDE, AIR AT and SEASEL: 1.5 s for the board's line, three times at most, a row of
  turns as one. While a newer turn waits to go, what the board says of the older one is not shown: the picture would
  jump back and forth (tested with a fake board that loses two lines).
- `close()`: SKY OFF if the board was sending planes, every write done or dropped, the reader cancelled within
  1 s, the port closed within 2 s. One link per port (a `WeakMap`): a port left open by a try that failed is let
  go before the next try.

The page's own log of what it sent masks the secrets: `"pass"` and `"key"` values show as `***`. The console's
history keeps no line with them at all, not even in the page: `history` said it held no secret, and a typed
`send OWLOS SET {"pass":..}` stayed in it and in `localStorage` for good (2026-12-16, a code review).

## The settings form (the 0.4 page, now at previous/)

The same lines, from a `class Board` that opened the port at 115200, dropped DTR and RTS together
(`setSignals({ dataTerminalReady: false, requestToSend: false })`: "the board runs; on the CYD this may restart it,
it then says READY anyway"), and sent HELLO 14 times 800 ms apart, 11 s in all ("a board that just restarted needs
a second or two"). Its `connect()` said each failure in words:

- no `serial` in `navigator`: "This browser has no Web Serial. Use Chrome or Edge on a computer or a Chromebook."
- `NotFoundError`: "No port was picked."
- `InvalidStateError` or `NetworkError`: "The port is busy: close the flasher's window (or any serial monitor) and
  try again."
- anything else: "Could not open the port: <message>".
- no READY: the wrong port, or nothing flashed. READY of another name: other firmware.

A line starting `OWLOS ` went to the queue `expect` reads; the rest into a `<details>` called What the board says,
and to `onlog`. What it did with the answers is still the model for a settings form:

```js
b.onlog = line => {
  let m;
  if ((m = line.match(/WiFi up, ([\d.]+)/))) { up = true; /* On the WiFi as ... */ }
  else if ((m = line.match(/WiFi lost \(reason (\d+)\)/)) && !up && ++fails >= 3) finish('The board can\'t join the WiFi: ' + wifi_why(+m[1]) + '.', 'bad');
  else if ((m = line.match(/: HTTP (\d+), \d+ bytes in \d+ ms, (\d+) planes in it/))) { /* 200: done, N planes */ }
};
function wifi_why(code) {
  if ([15, 202, 204].includes(code)) return 'the password looks wrong';
  if ([201, 210, 211].includes(code)) return 'the network is not found: is it 2.4 GHz, and is the name exact?';
  return 'reason ' + code;
}
```

- After a SET with a new WiFi, `onlog` reads **the firmware's own log text** to tell the person how it went. So
  those `ESP_LOGI` lines are part of the protocol. Reword one and the page goes quiet. 40 s timeout.
- SET, then `expect(['OWLOS OK', 'OWLOS ERR'], 5000)`: no answer is "The board did not confirm the settings",
  ERR is "The board refused: <why>". Then GET, said back in words, then the WiFi watch above.
- One `busy` flag and a `finally` that closes the port: the port is held only during a job, so the flasher can
  have it in between.
- Fields left empty are NOT sent: "keep as it is" is a select option with value `""`, an empty WiFi keeps the
  WiFi set on the board's own screen. A list that must be emptied has a word: `none` becomes `""`.
- Lengths checked in **UTF-8 bytes** with `TextEncoder`, the board's arrays are bytes: SSID 32, password 8 to
  63, town 39, country 31. `clip()` cuts a found name to fit.
- Round the numbers: `Math.round(lat * 1e5) / 1e5`.
- The form has `autocomplete="off"`, the password is `type=password`. The page keeps nothing.
- Extra READYs from the HELLO retries stay in the queue and hurt nothing, `expect` looks by prefix.

## The traps here, as they were met

**A setting sent the moment READY came was lost.** `app_main` printed READY and started the console BEFORE the
fetch task existed. The site sends SET the moment it reads READY: the SET was lost (no console yet) or hit
`assert xTaskGenericNotify (xTaskToNotify)` and reset the board (SW_CPU_RESET on 0.2). Fix: `console_start` and
READY last in `app_main`, READY about 1.0 s after reset instead of 0.5. Rule: READY is a promise, say it when
everything it promises exists. ViewOwl's flasher met the same: settings sent early were lost, and it waits for
its READY.

**Junk from the reset glued onto the first command.** Opening the port resets a CYD; garbled bytes from the
restart sit in the board's line buffer, and `garbageOWLOS GET` is not a command. Measured with the rig: GET at
READY worked 2 of 6, with `\n` sent first 6 of 6. Both 0.2 and 0.3 skip empty lines, so the fix was on the page
alone. Since 0.14 the board also finds `OWLOS ` inside the line.

**HELLO answered about 3 s late.** During TLS, see above. The old page sent HELLO 14 times, 800 ms apart, 11 s
in all; the new one 8 times.

**Opening the port restarts the board**, with the lines dropped together. The CH340 line's EN reset also clears
RTC memory: the run record moved to NVS once a minute. The old page said "it may restart it, it then says READY
anyway". The new page drops RTS first (above).

**The flasher still holds the port.** ESP Web Tools closes it when its dialog closes. The busy error says so.

**A board on its own USB said hello before the port was open.** ESP32 Web Flasher: the page sends `status` after
connect. And such a board's port vanishes on each restart: the read loop ends with an error, the page says press
CONNECT again, or (the new page) finds it again by its MAC when the browser's `connect` event comes.

**A NaN home was kept**, and **a cut `\u` read past the end**: the JSON reader fixes above.

**A long line lost while the flash is written.** The settings of the radar go as one line of some 285 letters. On all
five boards of the bench about one in forty of them was lost or came cut short, only while map tiles were being kept,
and the board stayed as it was with nothing said (measured, 2026-12-27; 2,766 lines under 128 letters in the same test:
none lost). Cause: the UART's FIFO holds 128 bytes, 11 ms at 115200 baud; a flash sector erase stops all code that lies
in flash, the driver's interrupt too, for about 20 ms; the FIFO runs over and the driver throws all of it away. Fixes,
all three:

- the page waits for OK and sends again (`keepSet`), which helps every firmware already out there;
- `CONFIG_UART_ISR_IN_IRAM=y` on the classic ESP32: 547 long lines after it, none lost. It takes 3.3 KB of IRAM, which
  is free there; on the C3 and the S3 the same bytes come out of the heap, so not there;
- the board refuses a line that is not whole (the next story) instead of taking its front.

Keep lines under 128 letters where you can. For more, give each line its place and its CRC: `picture-over-usb.md`.

**"No memory" for a setting, for a moment.** The handler wanted a few KB while a map was being made. It waits for them
now, 50 ms at a time, before it says ERR (measured on the CYDs): 3 s at first, 2.4 s since. **The board's patience must
end before the page's**, or the page has sent the line again when the answer to the first comes.

**One bad value threw away all the others.** A SET with one number out of its range was dropped whole for the 7"'s own
settings, and answered OK. Now each value is judged alone: the bad one stays as it was, the rest are taken, and the
board says its state back, so the page shows what it has (built).

**A press undone by the board's older settings.** The board's CFG came while presses still waited to go: the page put
the twin back to it, and the press went out as the old value. Two of about fifteen quick rows were lost so on the round
C3 and as many on the e-paper, the two that answer slowest; the CYDs lost none. Now a CFG that comes while a setting is
on its way is not shown, and the board is asked again right after it: 830 presses on five boards, none lost (measured,
2026-12-28).

**A twin that sent settings nobody touched.** The page's SET carried all of the 7"'s own settings each time, as the twin
had them, so one changed on the board a moment before was set back. They go only when one of them was changed on the
page, and the mark for it goes down when the board said OK to a line that has them as they are now: one changed since
still goes with the next line (measured on the 7", 2026-12-28).

**A SET cut short was run whole, by the next page.** The line buffer outlives a page: a tab closed, or the
cable pulled, while a SET went leaves its front in it. The page sends a newline first, and that newline ran
what was there. The reader takes a field wherever it stands and took a string with no closing quote, so
`{"ssid":"HomeNet","pass":"corr` saved the password `corr`, joined with it and said OK, and `{"lat":48.1` moved
home with the old longitude. Fix: `json_whole()` before a SET, the closing quote in `json_str`. Read in a code
review of 2026-12-16 and run on the PC with the reader as it is; not seen on a board.

## A test rig with no browser

`../files/rigs/cfgrig.ps1` does what the page does from PowerShell: opens the port, HELLO till READY, sends
lines, keeps CFG in a file, prints only field NAMES that differ, masks every setting a person typed. `-Mac`
sends nothing unless READY names that MAC.

```powershell
& .\cfgrig.ps1 -Port <port> -Mac aa:bb:cc:dd:ee:ff -Send @('OWLOS GET') -SaveCfg before.json -Seconds 8
# flash the new version, no erase
& .\cfgrig.ps1 -Port <port> -Mac aa:bb:cc:dd:ee:ff -Send @('OWLOS GET') -CompareCfg before.json -Seconds 8
```

Run it in-process with `&`. Through `powershell -File` the JSON loses its quotes. The rule behind the masking:
the board holds a real person's WiFi and home, and the test output goes into a chat.

The compare leaves out what changes by itself: `uptime`, `ran`, `reset`, `version`, `newest` (empty after a
flash till the board asks the site again), `utc`, and `cc`. Home's country is asked from OpenStreetMap at every
start and kept in RAM only; after several quick restarts OpenStreetMap refuses for 5 to 10 minutes, and a
difference in `cc` alone right after flashing is that, not lost settings (measured on the round board).

## The minimal form

ESP32 Web Flasher does the same with three typed words and no JSON: `ssid NAME`, `pass PASSWORD`, `join`,
`forget`, `status`, in any terminal. The board echoes `pass ********`, always eight stars, not even the length
goes back. `../files/web-flasher/firmware.ino`, `index.html`. Take this form for a new project with few
settings, the OWLOS line form when a page must read the answers.

## A firmware's own file protocol (FusionEdge)

FusionEdge, an internet radio, keeps its WiFi list in a file on LittleFS, and its firmware already speaks a
serial file protocol of its own. Its flasher page sends the WiFi through that (`site/wifi.js` of the fork):

- 460800 baud, the firmware's own `Serial.begin`. Lines start `MRSPIFS|`: `HELLO` (answered
  `MRSPIFS|OK|HELLO`), `BEGIN`, `READ|0|/data/wifi.csv` (`READ_BEGIN`, `DATA` lines, `OK|READ_END`),
  `WRITE_BEGIN|0|<file>|<length>`, `WRITE_DATA|0|<base64>`, `WRITE_END`, then `REBOOT`.
- The file is `name<TAB>password` a line, five kept, a name kept to 29 bytes and a password to 39 by the
  firmware: the page checks those. The new network goes first, the others stay.
- After REBOOT the page waits up to 60 s for `Web UI: http://<address>/` or `Running in AP mode` and shows the
  address.
- The same rules as here: RTS off, then DTR off, at open; a newline before each line; the line errors of a
  restart are not the port going away. The name and password go to the board on the cable and nowhere else.

How sure: built and on that project's live page; not run end to end here. Use a firmware's own protocol when it
has one, rather than adding a second console.
