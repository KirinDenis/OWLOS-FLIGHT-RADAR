# A film of a live page

How to film a web page while it works: the mouse goes to a knob and turns it, a device's screen beside the page does
the same, the camera comes near, a voice says what happens, every click is heard at its picture. For a video manual, a
tutorial, or "this is new on the site". Nobody records a screen: a script moves the page a picture at a time.

It was learned on the video manual of OWLOS Flight Radar's dashboard (2:19, eleven takes, 4180 pictures, 2026-12-29).
The scripts in `files/page-film/` are that film's, made plain and cut loose from it. `files/page-film/example/` is a
small page of a lamp and its film of two takes: run it first [measured: it was shot and finished as told here].

How sure each fact is, as everywhere in this collection: **measured**, **built**, **docs**, **reasoned**.

## Why not a screen recorder

- A recorder films the PC as well: a slow graphics card drops pictures. Here the page's clock waits for the camera, so
  a weak PC makes the same film, only later. About 0.13 s a picture for the example, 0.25 for a page with a 3D map in
  it, on an old desktop card [measured].
- A take can be shot again, and nothing else moves: the same mouse, the same time on the page's clock.
- The times of the clicks are known to the picture, so their sound is laid exactly.
- Nothing private gets in: an empty browser, a pretend device, made-up names.

## The example, in five commands

Node 22 or newer, for the WebSocket built into it (22.16 here), ffmpeg, Edge or Chrome (Edge here), and the voice
program of [voice.md](voice.md). From a copy of the example's folder, never in the collection:

```bash
cp -r files/page-film/example ~/lamp && cd ~/lamp
bash make-sounds.sh                                    # three short sounds of our own
KS=/path/to/Say bash /path/to/files/voice.sh           # script.txt into voice/*.wav
node /path/to/files/page-film/shoot.js .               # the takes into out/
bash /path/to/files/page-film/finish.sh . light name   # film.mp4 and film.srt
```

`EVERY=6 node shoot.js . light` takes each sixth picture only: a quick look before the real one. With no voice made
yet, the length of a line is guessed from its letters, so takes can be tried first.

## The film's folder

```text
film.json      which site, which page, how big, the address on the drawn window, a canvas shown beside it
takes.js       the takes: each a function that loads the page, waits, lets the film roll and tells what happens
script.txt     a1|caption|spoken words         the voice's lines, as in every film of this skill
subs.txt       a1|written words                the captions' words
sounds/        click.wav key.wav tap.wav       a sound by its name (levels.txt: key|0.5, when one is too loud)
audio/music.wav                                optional
end.html       optional: the end card, laid over the stage by D.go({ end: 1 }, 700)
```

`film.json`'s keys and what they are when left out stand at the top of `shoot.js`.

## A take

```js
async light(D) {
  await D.load({ at: 0 });               // the page, its clock running with the PC's. at: where the take stands in the film
  await D.ready('window.lamp');          // whatever must be there before the first picture
  await D.roll();                        // the clock stops; from here it moves a picture at a time
  D.words('The lamp and its page', 'Pull <b>LIGHT</b> down');
  D.say('a2');                           // the voice begins, and is not waited for
  D.camera(700, 520, 1.25);              // the camera begins to move, and is not waited for
  await D.drag('#knob', [900, 420]);     // the mouse does its work meanwhile
  await D.said(0.4);                     // the line is over, and 0.4 s more
}
```

- A place is a CSS selector (its middle), `[selector, across, down]`, or the page's own pixels. The pointer stays on it
  while the camera moves.
- The mouse is the browser's own, sent through its debugging port: hover, focus, drags and pointer capture work as for
  a person, with nothing in the page changed [measured].
- `D.finger` draws a finger on the device's screen. It is only drawn: tell the page what it did (`D.page('...')`).
- `D.stepTill('js')` lets the film run until something is so: an answer that came, a panel that is out.

## The rules

- **What a person wants, and what they turn for it.** Not a walk round every control: that is the manual's work. One
  want, one move, one short sentence, one place to look.
- **The voice first.** The takes take their lengths from its files.
- **One picture throughout**: the device at the left, the page at the right, two lines of words. The eye learns the
  place once.
- **The camera moves for a reason** the viewer has seen or heard, and comes back to the whole.
- **Almost no music** (-39 LUFS here against a voice at -16), so the clicks are heard [measured levels; the ear is the
  maintainer's].
- **The page itself, as it is.** Say in the description what is made up (the planes, the names) and what is real.
- **One browser at a time.** Two at once took a small graphics card to its end, on a PC somebody was using [measured].
- **Agree first, then shoot.** The scenario is approved in words. The takes are looked at as contact sheets.

## A site that needs a device, a login or a server

- **A pretend device.** `"before": ["pretend.js"]` runs a script ahead of the page's own: put in place of
  `navigator.serial` (or a WebSocket, or `fetch`) an object that answers as the device does. The browser's own port
  chooser cannot be filmed; the radar's film drew one over the page and answered `requestPort` itself [built].
- **A file of the site in another version**: `"replace": { "/sound.js": "sound-log.js" }`.
- **Sounds**: the replaced file calls `filmSound(name, side)`; the page stays silent and the mix lays the sound.
- **No request leaves the PC** but to the hosts in `"allow"`: a filmed page must not count a visit or send a form. If
  the page needs a map or a forecast, name those hosts, and put their credit into the film and its description.
- **Something kept in localStorage** ("seen this tip") is set in the `before` script: every take has an empty browser.

## The traps [measured, all met on the radar's film]

- **An unseen layer catches the mouse.** A window at opacity 0 over the page took every click, and nothing told why.
  Whatever lies over the page has `pointer-events: none`. When a click does nothing, log `pointerdown` on the stage.
- **A missing `await`** makes two things step the film at once: twice the speed, or pictures out of order. The director
  stops with a message when it happens.
- **The browser of the take before.** A device it remembered kept the site's demo from opening, and the take waited in
  vain. Each take has a new, empty profile.
- **Clocks that jump between takes.** Every take gets its `at`; every take of a film has the same `start`. A page whose
  local time comes from a service shows UTC until the answer is there: wait for it in `D.ready`.
- **Pictures lost on the disk.** 14 of a take's 463 pictures were gone from a temp folder, the cause never found.
  `finish.sh` counts them against the take's log and stops. Shoot into a folder no cleaner visits.
- **A take that stopped** leaves `out/NAME-stopped.jpg`: look at it before reading code.
- **What the clock does not hold**: a video or audio element, a worker's own timers, a game that counts messages.
  Those run on the PC's time [reasoned].

## Before anyone sees it

`finish.sh` says how many pictures the film has against how many were taken, whether a stretch is black, and the
loudness (it must say Linear). Look at `mix/first.png`: a full picture, since the networks take it for the cover. Look
at `mix/sheet.png` for a private name, a wrong clock, words over a wrong picture. Then the code on the end card:

```bash
node qr-read.js film.mp4 137        # reads it off that second of the finished film
```

It reads the short codes films carry (versions 1 to 4) [measured on made codes of all four at level M, still and
encoded]. The rest of the checks are in [captions-and-checks.md](captions-and-checks.md), the voice in
[voice.md](voice.md), the levels in [mix.md](mix.md).
