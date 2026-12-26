# Settings over USB

A board's settings from a web page, over the cable that flashed it. Plain text lines at 115200 baud: the page asks,
the board answers, and keeps what it was sent in its flash. The very C that answers on the board also answers in the
page, as a twin behind a pretend serial port, so the page can be tried and tested with no board on the desk.

![The page with the twin, on a phone-wide screen](pictures/the-twin-in-a-phone-wide-page.jpg)

Why over the cable: a firmware on a public page is the same file for everyone, so it cannot carry anyone's WiFi. The
cable it was flashed with is already there and goes nowhere else. And plain text, so a terminal, a script or a model
can do what the page does.

Cut from OWLOS Flight Radar 0.19 (beta): `firmware/main/console.c` (the line and the JSON reader), the handler
`on_line()` and the store `store.c`, cut down to a few settings of each kind, `site/link.js` (the page's link to one
board) and the ways a cable breaks from `tools/fakeserial.js`. Changed on the way, and why:

- A SET is all of it or none: any value out of its range answers ERR and nothing of that SET is taken. One rule is
  easier to read, test and trust than "bad values are skipped".
- The CFG line writes a control letter as `\u00XX`, so any byte of a network's name comes back as it went.
- A zero byte from a restart is dropped from the line: kept, it ended the text before its command.
- The fake board is not a second copy of the answers in JavaScript: it is the board's own code (`web/twin.c` around
  `core/`), so it cannot drift from the firmware.

The skill that explains it: [esp32-flash-and-settings](../../skills/esp32-flash-and-settings/SKILL.md), its
[usb-console.md](../../skills/esp32-flash-and-settings/references/usb-console.md) for the lines and the page,
[nvs-settings.md](../../skills/esp32-flash-and-settings/references/nvs-settings.md) for the store and
[fake-board-testing.md](../../skills/esp32-flash-and-settings/references/fake-board-testing.md) for the twin.

## What is in here

```
core/        no hardware, built as it is by all three targets:
  port.h       what a target gives the core: a line out, the build, the MAC, the WiFi
  line.c       bytes into lines: a newline ends one, a line too long is dropped to its end, junk before OWLOS skipped
  json.c       a flat JSON reader with every fix it needed, and a writer for texts
  settings.c   the settings, their checks, and the CFG object
  store.c      the settings kept and read back, an older version over the defaults, a newer one survived
  kv.h         the contract of the store: NVS's own rules
  kv_mem.c     those rules in memory, for the PC and the twin
  console.c    the handler: HELLO, GET, SET
desktop/     the PC: every hard line through the handler, each check ok or FAIL
esp32/       the board: ESP-IDF, UART0 and the chip's own USB, NVS, the WiFi joined with what was sent
web/         the page: link.js (one board on one cable), page.js (the form), twin.c and twinport.js (the twin),
             check.js (the page tried against the twin)
pictures/    the shot on this page
```

No file is copied between the targets. The PC, the board and the page each build `core/` as it is; only `port.h` and
`kv.h` are given differently by each.

## The lines

```
page   OWLOS HELLO
board  OWLOS READY settings-over-usb 0.1 <build> <mac>   at power on, and to HELLO
page   OWLOS GET
board  OWLOS CFG {"name":"owl","lat":0.00000,...,"ssid":"","pass_kept":false,"wifi":"off","ip":"","version":"0.1"}
page   OWLOS SET {"name":"Porch owl","bright":4}          any of the settings, the rest stays as it is
board  OWLOS OK                                           all of it is kept in flash
board  OWLOS ERR <why>                                    none of it was taken
board  OWLOS WIFI JOINING | UP <address> | DOWN <reason> | OFF   when its WiFi changes
```

- Every line the page sends starts with a newline: bytes garbled while a board restarts would glue onto the command.
  The board skips empty lines, and finds `OWLOS ` inside a line when junk came before it.
- The board answers each SET once, OK or ERR, and the page waits for one of them.
- The password goes in and never comes out: CFG says only `pass_kept`, the log names the network only, the page's
  own log shows `***`, and the line the password came in is wiped when it is done.
- Any other line gets no answer: the log and the junk of a restart come on the same cable.
- OK means kept: the board saves first, then uses the settings, then says OK.

## The settings, one of each kind

- **A group that changes together, as one blob with a version**: `cfg_t` (theme, units, home, name, brightness).
  Version 1 had no brightness; its 36 bytes are read over the defaults, and a `_Static_assert` pins that size. Fields
  only ever go at the end. The comment in `store.c` says why the next one cannot do the same (the padding).
- **The secrets, texts on keys of their own**: `ssid` and `pass`. An older firmware that cannot read a newer blob
  starts on the defaults; the WiFi must survive that, or the person has no way back.
- **A setting added later, on its own key**: `every`. It needs no version: a key that is not there reads as its
  default.

Reading checks every value as a SET would: a value a newer version kept and this one does not know falls back to its
default, and the rest stays.

## The PC

Windows with Visual Studio 2022 (C++), or Linux and macOS with any C compiler:

```
desktop\BUILD.BAT          builds and runs: a line ok or FAIL for each check, the run fails on a FAIL
./desktop/build.sh         the same on Linux and macOS
```

What it checks, with core/ as it is and NVS's rules in memory: READY and HELLO; the defaults; a SET that keeps the
rest; letters written as their numbers, a pair past 65536, quotes, a backslash and control letters out and back; a
SET cut short inside a password or after a number; a home not on Earth, NaN, a minus alone, hex, infinity, a number
sent as text; every setting's range; a password too short, a network name too long or cut inside a letter, a
password with no network; the WiFi told to join, and not restarted by a SET without it; the password in no line and
wiped from the line buffer; junk before a command, empty lines and CR LF, a line too long with a SET hidden at its
end; a restart, a version 1 blob, a newer blob, a kept value it does not know, a flash that takes nothing, an erased
flash; and 20000 random lines, each SET answered once and the settings never out of range.

## The board

ESP-IDF 5.5, any board of the chip: nothing but its USB cable is used.

```
esp32\BUILD.BAT                 a classic ESP32 (a CH340 or CP210x on the board: the CYDs, most dev boards)
esp32\BUILD.BAT esp32c3         an ESP32-C3
esp32\BUILD.BAT esp32s3         an ESP32-S3
esp32\BUILD.BAT esp32 COM5      built, flashed to COM5, its log shown (Ctrl+] leaves it)
./esp32/build.sh esp32c3 /dev/ttyUSB0   the same on Linux and macOS
```

- The console is read on UART0, and on the C3 and S3 on the chip's own USB as well, with the low-level FIFO
  functions and no driver: the driver would take the log's way out. Both ports' lines go through one lock.
- READY comes last in `app_main`, when everything a SET needs exists.
- The WiFi driver keeps no copy of the network in its own NVS (`WIFI_STORAGE_RAM`): the password lives in one place.
  With a password it joins nothing below WPA2. It tries again every 5 seconds, for ever.
- Any serial terminal at 115200 does what the page does: type `OWLOS GET` and Enter.

## The page

Emscripten for the twin, then any static web server (a page opened as a file cannot load WebAssembly, and Web Serial
wants http on localhost or https):

```
web\BUILD.BAT              twin.js and twin.wasm, in web\
npx http-server web        then open http://localhost:8080
```

- **CONNECT A BOARD**: Chrome or Edge on a computer. The browser asks which port; only a person can pick one.
- **TRY THE TWIN**: the board's own code, in the page. It joins two pretend networks: `OWL-TEST` with the password
  `owls-fly-at-night`, and `OWL-OPEN`, open. Any other name is not found, a wrong password fails as on a board. Its
  flash is the page's memory: a restart keeps the settings, a reload forgets them, so nothing a person types into it
  is kept anywhere.
- Only what changed is sent. Lengths are counted in UTF-8 bytes, as the board counts them.
- After a SET with a network the page reads the board's WIFI lines and says how it went: on the WiFi, the password
  looks wrong, or the network is not found.
- The twin's cable can be broken on purpose, each the way a real one breaks: MUTE (nothing comes back), STUCK (the
  USB chip takes nothing, a write ends after 2 s), NOISE (a framing error, as a restart makes), RESTART (junk, then
  the boot), ERASE, UNPLUG.
- `index.html?check` runs the page's own check (`web/check.js`): every way the page is used and every way the
  cable breaks, a line ok or FAIL for each, in the page and in the console. About a minute.
- For a test of your own: `window.twinPort` is the twin's port (`twinPort.mute = true`), `window.page.link` the link
  (`page.link.sendSet({lat: 91})`).

## Make it yours

A new setting:

1. A key of its own, read in `store_load` with a range check and a default, saved in `store_save`. Or, for a group
   that changes together, a field at the end of `cfg_t`, `CFG_VERSION` + 1, and a branch in `load_cfg` for the
   version before, read at its kept size.
2. Its check in `settings_apply`, its field in `settings_json`.
3. A field on the page, a line in `changes()`, and a check in `desktop/main.c`.

## How sure this is

- Measured on the PC: the checks above, all passing, with MSVC 2022 and `/W3`. Four mutations of `core/` were run to
  see the checks bite: no `json_whole`, no wipe, no version 1 branch, hex taken as a number. Each failed the checks
  meant for it, and the untouched `core/` passed them all. The random lines: 20000, of them 14932 SETs, each answered once, 1371
  taken, the settings never out of range.
- Measured in a Chromium browser, `index.html?check`, all 22 passing: connect, a SET with a name past English, a home, a theme
  and a brightness, nothing sent when nothing changed, a name too long refused before sending, the WiFi with the
  right password (on it) and a wrong one (three DOWNs, then "the password looks wrong"), the password in no line of
  the page's log and nowhere in the browser's storage, a restart keeping everything, a framing error carried over,
  MUTE (no settings said), STUCK (said in words, no error left uncaught), a SET cut short and a home off Earth
  refused, UNPLUG (said, the form put away) and a connect after it, ERASE.
- Built: the board for the ESP32, the C3 and the S3, with ESP-IDF 5.5; the twin with Emscripten and `-Wall -Wextra`,
  no warnings.
- Not run on a board here yet. The console's way of reading both ports, READY last and the newline first are the
  Flight Radar's, measured there on the bench (docs, from the skill); this firmware's own run is still to come.
- What a twin cannot prove: the browser's real port picker, a real USB chip's timing, a real router.
