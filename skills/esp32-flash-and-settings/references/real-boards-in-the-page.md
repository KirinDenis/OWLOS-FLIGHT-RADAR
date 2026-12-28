# The page against real boards, with no hand on the mouse

A fake board shows that the page is right about the board one imagines. A real one also loses bytes, answers late,
restarts and is changed by its owner's finger. An agent's browser has no way past the browser's port picker, so the page
gets a `navigator.serial` of its own whose ports are the real ones: a small program on the PC joins each COM port to a
WebSocket, and a script put before the page's own makes ports out of them.

How sure: measured on 2026-12-27 with five boards at once (a classic ESP32 at 2.8" and 3.5", the round C3, a 4.2"
e-paper S3 and a 7" S3): 442 settings turned from the site and compared, 428 fast presses, 459 checks of another page.
The four files below were cleaned after that and tried again on one board.

## The rig: `../files/rigs/page-bridge/`

- `Bridge.cs`: `Bridge.exe 8899 60` serves `ws://localhost:8899/COM5` for 60 minutes. Bytes both ways, nothing kept,
  nothing printed. Only pages of this PC may join (it looks at the Origin). Both lines off when the port opens, so the
  board is not started again. Built with the C# compiler every Windows has.
- `cable.js`: the pretend `navigator.serial`. `page.html?ports=COM5,COM7`. A port also remembers what the page sent, the
  board's last settings, its crashes and its ERR lines: `cables[0].cfg`, `.sent`, `.bad`, `.errors`, `await
  cables[0].ask()`.
- `guard.js`: refuses every call outside this PC, so a test costs no weather service, no tile server and no visitor
  counter.
- `serve.js`: serves the site's folder and puts the two scripts first into every page as it goes out. The folder itself
  is not changed, so nothing of the test can be published by mistake.

## The order

1. **Who is there.** Ask every port `OWLOS HELLO` and note port, build and version (never the MAC). COM numbers move:
   see below.
2. **A snapshot of every board's settings before the first click.** `GET` each, keep the JSON on this PC only, and at
   the end compare and print the **names** of what differs. Some state is not in GET at all (which app is open, which
   page of it): ask for it by its own line and put it back too. Opening an app may itself save it as the board's start.
3. **Know the view before a tap.** A tap script aimed at the start screen landed on the settings page the last run had
   left and changed the owner's units. Read which view the board is on first, tap only when it is the one meant, and
   restore a changed thing with the same control that changed it.
4. **Turn everything the page offers**, one setting after the other: click, wait for the board's own GET to say it,
   compare, put back. A panel must be open before a script clicks in it.
5. **Then the hard way**: the longest settings lines while the board makes a map (new ranges make it write flash), ten
   presses in a row, the cable closed in the middle.
6. **Compare with the snapshot.** 0 differences, or name them and say so.

## What only the real boards showed

- A long line of settings lost, 1 in 40 while a map was made: `usb-console.md`, "A long line lost while the flash is
  written". The fake board had passed the same test for a month.
- The page sent a board its twin's look the moment it was joined, over the owner's own. The first thing to go anywhere
  is the board's settings to the page, never the other way.
- The twin kept planes that the board had let go, because the board said nothing when its list became empty. An empty
  list is a message too.
- Two boards without PSRAM answered a setting after 2.5 s, which looked like a broken button.
- Five boards behind one address ask a free server too often and get HTTP 429: a board without planes is no fault then.

## Many boards on one hub

- A USB chip with a serial number of its own (the CH343 here; the S3's and C3's own USB has the MAC for it [docs]) keeps
  its COM number in any socket. A CH340 has none: Windows gives it a number **per socket**, so the board and its number
  part when it is plugged in elsewhere.
- Ask, do not remember. `HELLO` answers with the build; two boards of one model differ only in the MAC, which nobody can
  see on the board: let one of them blink its LED, or put a sticker with the port on it.
- Boards of 5" and more want a hub with its own supply.
- The page's permission for a port belongs to the address it was given on: `localhost:8834` and `127.0.0.1:8834` are
  two.
