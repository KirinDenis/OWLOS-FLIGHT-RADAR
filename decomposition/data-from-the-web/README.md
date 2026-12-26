# Data from the web

A 2.8" CYD with no PSRAM asks a web API over HTTPS and shows what it learned: the weather now and the next 24 hours,
from Open-Meteo, which needs no key. What this folder shows is everything round that one question:

- joining the WiFi and joining it again, and saying on the screen why not
- the network's name and password typed into the serial monitor and kept in NVS, never built into the firmware
- one question at a time, a new connection for each, the common root certificates in the firmware
- what the question costs in memory, measured each time and shown: on a classic ESP32 that is the TLS handshake
- the answer held whole in a fixed buffer and read by name with no JSON library, and refused when it is cut, too big
  or not a forecast
- when to ask again: after a forecast, after a 429, after misses in a row
- an answer that is old said to be old, and one too old not shown as now

![The forecast on the 2.8" CYD's screen, from the PC](pictures/forecast.png)

The skills that explain it: [esp32-data-sources](../../skills/esp32-data-sources/SKILL.md), its "Three ways to read an answer
in little memory" (this is the second, held whole), "Rate limits and pacing" and "When a source is down", and
[https-client.md](../../skills/esp32-data-sources/references/https-client.md) for the client and the memory TLS takes.

Cut from OWLOS Flight Radar 0.19 (beta): `firmware/main/net.c` (the WiFi's events, the retry, `get_raw` for the boards
without PSRAM), `core/wx_parse.c` (the Open-Meteo reader, cut down to now and the hours), `to_text` and the weather's
timing from `firmware/main/main.c`, and the TLS and WiFi memory lines of its `sdkconfig.defaults`. The renderer, the 3x5
font and the PC's PNG writer are copied as they are from [gfx-three-targets](../gfx-three-targets/README.md), the
screen driver from [one-code-every-screen](../one-code-every-screen/README.md). MIT licence. Weather data by
[Open-Meteo](https://open-meteo.com), CC BY 4.0: the screen says whose it is.

## What is in here

```
core/            no hardware: the PC checks every file here
  forecast.c     the question and the reading of its answer
  answer.c       the answer collected piece by piece into a fixed buffer
  pace.c         when to ask again
  screen.c       the picture, from a view_t and the time
  gfx.c micro.c  the renderer and the 3x5 font
desktop/         the PC: the checks, ok or FAIL, and the screen's shots
  answers/       what Open-Meteo really answered: a forecast, and an error
esp32/           the board: ESP-IDF 5.5, the 2.8" CYD
  main/net.c     the WiFi and the HTTPS question
  main/keys.c    the network typed in, kept in NVS
  main/main.c    the fetch task, the screen task, the memory
pictures/        the screen as the PC draws it, for this page
```

## One question, start to end

The fetch task asks when `pace.c` says it is time and the WiFi is up:

1. `forecast_url()` writes the question. The place goes out rounded to a tenth of a degree, about 10 km.
2. `net_get()` opens a new connection with the common root certificates (`esp_crt_bundle_attach`), names the board
   in the User-Agent, and reads the body in pieces of 1 KB into the answer's buffer.
3. An answer that broke off in the middle is no answer: chunked or with a length, it must have come whole.
4. `answer_fits()`: an answer bigger than the 4 KB buffer is refused, not read in part. The forecast is about 1.3 KB.
5. `forecast_parse()` reads it by name with `strstr` and `strtof`, in place. A null is "not given", never 0. Every
   array must close and the answer must end with its brace. 24 hours of each, or no answer at all.
6. `pace_done()` sets the next question from how this one went, and the view is changed under a lock, whole.

The connection is closed after each question. A connection kept open holds TLS's memory between questions, and a board
with no PSRAM has none to spare for it. A board with PSRAM keeps one (Flight Radar's big boards ask every 5 s).

## The memory

The right column of the screen, and a line in the log after every question:

```
Open-Meteo: HTTP <status>, <n> bytes in <ms> ms, read. heap <a> KB before, <b> KB at the least, it took <a - b> KB.
stack left <s> bytes. again in <w> s
```

- FREE: the heap free now.
- BIGGEST: the biggest piece of it. TLS wants pieces of several KB at once: free memory in small pieces is no help.
- LEAST: the least it has been since the start.
- TLS: what the last question took at its worst, the handshake mostly. ESP-IDF 5 watches the least for the length of
  one question: `heap_caps_monitor_local_minimum_free_size_start()` before it, `heap_caps_get_minimum_free_size()` and
  `..._stop()` after.

What makes room for TLS on a classic ESP32, from Flight Radar's settings (`esp32/sdkconfig.defaults`, its comments as
they are there): TLS buffers only while they are used and the certificates let go after the handshake
(`CONFIG_MBEDTLS_DYNAMIC_BUFFER` and its two friends), the server's certificate not kept after the handshake, 5 WiFi
receive buffers instead of 10, the WiFi's code left in flash.

The screen takes its share too: a 24-row strip is 30 KB and its two DMA buffers 15 KB each. The log says the heap at
the start, with the WiFi up, and the fetch task's stack left after each question.

## When to ask

`core/pace.c`, checked on the PC:

- After a forecast: in 30 minutes, as Flight Radar asks it. The free tier asks for under 10,000 questions a day for
  the whole application; this is 48.
- After 429, too many questions: the last wait times 3, 5 minutes at least, 2 hours at most.
- After no answer, an error or an answer that does not read: 1 minute, then 2, 4, 8, 16, then 30 minutes from then on.
  A server that is down is not asked every minute for hours. Flight Radar waits a flat minute; the doubling is new here.

The board's clock is the milliseconds since start. It wraps after 49 days, and the sums are made so that a wrap on the
way changes nothing.

## What the screen says

Each of these is a shot from the PC, the same code the board runs:

- NO WIFI SET, and what to type. JOINING, with the network's name. WRONG PASSWORD, or NO NETWORK in reach, from the
  reason the WiFi gave when it dropped.

  ![No WiFi set](pictures/no-wifi-set.png)

- ASKING, the first time. Then the forecast, UPDATED 3 MIN AGO under it.
- HTTP 429 in amber, NO ANSWER or HTTP 5xx in red, and NEXT 15 MIN: the forecast stays, with its age.

  ![Told to wait](pictures/told-to-wait.png)

- Two hours after the last forecast came, it is TOO OLD and no longer shown as now, its hours neither.

The hours on the chart go on from the hour now. No NTP: the time now is the answer's own `current` time plus what the
board counted since, which is all an hourly chart needs. HTTPS here does not check the certificate's dates either, so a
network that blocks NTP still gets its forecast.

## The network's name and password

Typed into the serial monitor after flashing, kept in NVS:

```
wifi                       then the network's name, Enter, then its password, Enter (nothing for an open network)
forget                     the network kept is forgotten
```

The password is echoed as stars and never logged or shown. Nothing secret is built into the firmware, so its .bin can be
given to anyone. A firmware for other people takes these from a web page over the same cable:
[settings-over-usb](../settings-over-usb/README.md).

## The place

`PLACE_NAME`, `PLACE_LAT` and `PLACE_LON` in `esp32/main/main.c`: Flight Radar's own default, Trencin in Slovakia. Put
yours there. It goes out rounded to a tenth of a degree, and nothing else about the board goes with it.

## The PC

Windows with Visual Studio 2022 (C++), or Linux and macOS with any C compiler:

```
desktop\BUILD.BAT          the checks, the shots in desktop\shots\
./desktop/build.sh         the same on Linux and macOS
```

27 checks, each ok or FAIL, and one FAIL fails the run:

- the recorded forecast is read, every number where it should be
- it is read the same in pieces of 1, 2, 3, 7, 64, 500 and 1024 bytes and whole
- cut at each of its 1304 bytes, each cut is refused or read the same as the whole (only the very last brace cut is
  read, and the same)
- an answer bigger than the buffer is refused
- the server's own error answer, nothing, `{}`, a web page and a forecast with one hour are refused
- 23 temperatures for 24 hours are refused, not each hour an hour early
- a null now and in the third hour is read as not given, and the chart draws a gap
- the waits after a forecast, after 429s and after misses in a row, and across the clock's wrap
- the screen in seven moments of a made-up session: the same in strips of any height, every word on the glass, none
  over another

Each cut is put in a buffer of its own size, so a read past its end is a read past the end of the memory it has.

The answers in `desktop/answers/` are what Open-Meteo sent for the place above. Ask again for a fresh one with the
question the board asks (`forecast_url()`); the checks of exact numbers are for this recorded one. Its units carry a
degree sign in UTF-8: the reader steps over them, it never reads the units.

## The board

ESP-IDF 5.5:

```
esp32\BUILD.BAT            built, in esp32\build
esp32\BUILD.BAT COM5       built, flashed to COM5, its log shown (Ctrl+] leaves it). type wifi there
./esp32/build.sh /dev/ttyUSB0   the same on Linux and macOS
```

BOOT starts the 2.8" CYD's screen the next way: the board is sold with three screens under one name
([one-code-every-screen](../one-code-every-screen/README.md) says more).

## Where this differs from Flight Radar

- One network, typed in. The radar keeps a list, set from its site, and goes round them.
- The weather only, and of it only now and the hours. The radar asks the forecast, the air and the day before.
- A null is "not given" here; the radar reads a null hour as 0. Every array must close and the answer must end with
  its brace: with only the buffer's check, a body cut after `6.` would give 6.0 for the last hour, if the HTTP client
  did not catch it first.
- Misses double the wait; the radar waits a flat minute.
- The TLS record memory the radar holds through an answer on its 2.8" map (`TLS_HOLD`) is left out: there is no map
  here to fight it for the heap.

## How sure this is

- Measured on the PC: 27 checks pass (MSVC 2022, /W3). Not run with `build.sh`: there is no gcc or clang on the PC this
  was made on. The answers were asked of Open-Meteo for this folder.
- Built: the board with ESP-IDF 5.5, no warnings. The program is 937 KB, 38% of the 1.5 MB app partition free; the
  build's sdkconfig was read back for the partition table and the TLS and WiFi memory lines.
- On a board: this program has not run on one yet. Flight Radar's `net_get` and weather reader run on its 2.8" boards
  every day, and the TLS and WiFi memory lines are measured there.
- Reasoned: the parts that are new here, the serial keys and the doubling, and what the memory numbers will be on a
  board.
