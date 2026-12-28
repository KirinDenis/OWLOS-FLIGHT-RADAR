# Code and constants in the PSRAM: count the pages

An ESP32-S3 or P4 with an RGB or DSI panel usually runs with `CONFIG_SPIRAM_XIP_FROM_PSRAM=y`: at start the chip copies
the program's code (text) and its constants (rodata: fonts, tables, words) from the flash into the PSRAM and runs from
there. A flash write then no longer stops the panel's feed. The price is easy to miss: both are taken in **pages of
64 KB**, and a build that grows by a few hundred bytes can take a whole page more out of the heap.

How sure: measured on a Waveshare 7" (S3, 8 MB PSRAM, ESP-IDF 5.5), four times in one week, where another word does not
stand. The tool: `../files/bench/psram-pages.js`.

## What happened

The big screen's apps there live in what the pages leave, 30 to 55 KB of slack. Each of these cost a page, and with it
every app that wanted its buffers:

- 320 bytes of new code: "no memory", every window fell back to the start screen.
- A settings page with new words: rodata, not code. Only the code had been checked.
- 552 bytes of a new setting, found before it reached a board, by counting.
- And once no page at all: a small picture of 37 KB kept for good after one look at a settings tab. The log blamed the
  internal RAM, the PSRAM was what was short. Say both numbers when an allocation fails.

Nothing in the build's output shows it. The size of the app grows by 0.02 % and the board loses 64 KB.

## Count them after every build

```
node psram-pages.js <the chip's nm> build/app.elf
instruction  22 pages, 22080 bytes left in the last
rodata       6 pages, 2992 bytes left in the last
```

The four symbols are `_instruction_reserved_start`, `_instruction_reserved_end`, `_rodata_reserved_start` and
`_rodata_reserved_end`; pages = ceil(end / 64 KB) - floor(start / 64 KB). Look at **both** lines. A board test alone is
not enough: apps opened from the start screen worked, the same apps after a visit to the settings did not.

## The levers, by what they gave

- `-Os` for one cold file (settings pages, no pixel loops): `set_source_files_properties(... COMPILE_OPTIONS "-Os")`
  took one file from 88,733 to 63,385 bytes of code. The best lever by far.
- `CONFIG_MBEDTLS_TLS_CLIENT_ONLY=y`: about 6 KB of code. A board that only asks is never a TLS server.
- `MBEDTLS_AES_FEWER_TABLES` as a compile definition, where the AES is done in software: about 6 KB of rodata, the
  other tables are rotations of the first.
- Measuring single files: compile one source with the build's own command line and read its text and rodata, before
  and after. Three small rewrites of one function won back 844 bytes that way.
- Not tried: `-Os` for the cold parts of ESP-IDF (lwIP, mbedTLS, the WPA supplicant) [reasoned].
- Defaults are read only when a build folder's `sdkconfig` is made: after a new line in `sdkconfig.defaults` the old
  folder keeps the old settings. Edit its `sdkconfig` too, or delete it.

## A restart loop from eight bytes (ESP-IDF 5.5)

The room between the end of the rodata and its page's end is given to the heap. When it is **212 to 219 bytes**, the
allocator builds its control block there, finds the pool too small and prints about it before the locks exist. The board
restarts every second, before `app_main`:

```
assert failed: check_lock_nonzero locks.c:319
```

with `tlsf_add_pool` and `multi_heap_register_impl` in the backtrace. Any change that moves the rodata by more than
eight bytes cures it, and so a test build with one more word in it "fixes" the bug and hides it. On that assert compute
the room first; the tool above says it. It cost two builds and a wrong theory before the backtrace was read.
