# The history window

OWLOS Flight Radar's site shows how the project grew, at the bottom of its page, in one window with three views
and a menu. Built 2026-11-24 with the maintainer, turn by turn; the code is `files/site/` (copied from the radar's
`site/` on main, 2026-11-25). This file says what it is, why each part looks as it does, and how it was tested.

## What it is

One window of the site's own window system (`win.js`, below), docked in a `<section id="history">` at the bottom of
the page. Inside, a grid: the picture on the left with three tabs over it, the menu on the right.

- **TOWER** (`tower.js`, WebGL with three.js r170, loaded only when the tab is first opened): the history as a tower
  of time. The floor is the radar's own dial cut into the product's parts (history-from-git.md); the height is time,
  a commit a step up (3.4 units). A file is a thread rising from the commit that brought it to the one that took it
  away, thicker the more of its lines were ever changed. A commit is a bead on the axis with curved light to each
  file it touched, gathered through its part's gate, so what changed together shows. A version is a glass floor
  with its number. Hovering a bead says the commit's own words and its lines added and taken out per part.
- **CODE** (`growth.js`, canvas 2D): the files growing commit by commit in the manner of Gource. A folder is a
  branch held to its parent and apart from the others by springs; its files sit round it in a sunflower (each file
  at the golden angle, 2.39996 rad, from the last); a file's colour is its kind; whoever wrote a commit flies to the
  files it touched and lights them. Bloom by a blurred copy (`ctx.filter = 'blur(5px)'`) added over the picture.
- **BOARDS** (`history.js`, SVG): the versions on the radar's dial. A ring a version, the first in the middle and the
  newest at the edge; a board a line at a bearing of its own, from the version that brought it to the last one it
  is in, coloured by its chip and nothing else.
- **The menu** (`#histpanel.histmenu`, right of the picture): the version shown, its summary line and its points,
  the version buttons, the PARTS chips (ALL and one a part), and SHOW ALL AGAIN once anything was picked or moved.
  On a phone the menu goes under the picture; in a maximized window on a phone it is hidden.

The window starts playing when it is first scrolled into view (an IntersectionObserver), a version at a time, and
stops on the newest. Nothing moves when nothing plays: the loop sleeps until something wakes it [built, measured in
the pane].

## The road the design took

Each turn below is the maintainer's reaction, in their words translated, and what it changed. The lessons are the
point: they hold for any picture of a project.

1. **The first try was a radial dial of versions**, because the radar is radial. Liked: "very informative, the
   palette is good". But: "more smoothing, animation, halftones, blur, it's a radar; when you hover or click the
   numbers there is no animation, no physics, linear code". So the dial got a spring (zeta 0.72) to a picked
   version, a glow filter, half-tone gradients, a sweep with line flares. *Lesson: a still diagram of a living
   thing reads as dead; motion with physics is part of the information.*
2. **"I thought of something like Gource, analysing the history and drawing it."** The CODE view was added beside
   the dial (the maintainer picked "Gource plus the dial" over Gource alone). Seen running: "exactly what was
   needed, now the project itself shows how it grows."
3. **"Gource was interesting in its time, but today it can be done more interesting and clearer: graphs, maybe 3D,
   OpenGL in browsers is no problem."** The TOWER: the same history with time as height, so the whole life of the
   project stands at once and each version is a floor.
4. **"By the end it is very much and very bright, nothing can be told apart, just white dots."** Two causes: all
   light was added (additive blending), and every thread was lit at once. Fixed by:
   - plain blending for threads and beads, so a dense place does not burn white;
   - **one version lit at a time**: while playing, the version being written; after it, the one picked. The rest
     of the tower stands dim as context;
   - the threads cut at version starts, so only that version's stretch of a file lights;
   - a part's name on the floor isolates that part, the others hidden;
   - the bloom only for what is bright enough (a threshold), so the dim tower stays sharp.
   *Lesson: light that adds saturates where it is dense. Light the one thing being looked at and dim the rest.*
5. **"Now too dim"**, and **"picked one, can't get back"**. The dim level went up until the context read: LIT 1,
   DIM 0.36, bloom threshold 0.38. Every pick can be let go: the same version picked again goes back to all, a part
   picked again goes back to ALL, and SHOW ALL AGAIN appears whenever anything is picked, zoomed or moved. A double
   click on the picture does the same. *Lesson: tune brightness between two complaints, and never make a state
   without a visible way back.*
6. **"Full screen, I meant our window system: maximize its windows. And you made two windows, it is one; where the
   version is chosen is just a menu inside this window, on the right."** A FULL SCREEN button with the browser's
   requestFullscreen had been added; it went. The history became one `Win` of the site's own desk, with the menu
   inside it, maximized by the window's own button like every other window on the site. *Lesson: use the product's
   own interface for a new thing before inventing a control; read "full screen" in the product's words.*

## The window system (win.js)

The site's windows: dragged by the title, on top when touched, minimize, maximize and close. They lie as tiles under
the picture, and on a phone they follow each other as a page does [built, used by every window of the site].

```js
const win = desk.make('history', 'How it grew, version by version', {
  className: 'history',
  dock: document.getElementById('history'),   // a place of its own on the page instead of a tile; not dragged
  onResize: () => { /* the views measure themselves again */ },
  onClose: () => { /* show the button that opens it again */ },
  onFront: () => {},
});
win.body.append(document.querySelector('.historygrid'));
win.show();
```

- `dock` was added for this window: a docked window lives in its section, is not dragged, and is maximized like the
  others.
- Maximized, it is fixed over the page with a 12 px margin (6 px on a phone); its body is a flex box, the picture
  takes what the menu leaves.
- The picture's height in a maximized window is measured, not guessed: the body's bottom minus 14, minus the
  picture's top, the tabs, the hint line and 22 px. A first guess made the canvas taller than the window [measured].
- Closing it leaves a small button in the section to open it again.

## Controls

The same in TOWER and CODE, so one habit works for both:

- drag turns the tower (or pans the code); shift or the right button lifts the tower up and down;
- the wheel comes closer only in a maximized window or with ctrl, so the page still scrolls under the mouse;
- two fingers pinch closer; one finger on the page only turns, so the page still scrolls;
- double click: everything back, as SHOW ALL AGAIN;
- the CODE view zooms to the cursor, not to the middle.

A hint line under the picture says them in words, a different line when maximized.

### Ways of looking at it (OWLOS Git Tower, 2026-11-26)

Turning a tower by hand is easy once learned and hard for someone who has never seen one [the maintainer]. So a
column of buttons left of the picture (a row under it on a phone), keys 1 to 5 while the pointer is over the tower,
each a place to stand, the camera gliding there on its springs (the elevation on a spring too):

- **SIDE**: the whole tower, as before. A click on a commit or a file keeps its light and its words on; a second
  click, or a click on nothing, lets it go. It does not cut the tower down to that commit: going there from the side
  was a surprise (all above it gone).
- **ALONG**: above the commit of the moment, close, looking down at its light running out to its files. The wheel and
  the arrows go a commit at a time (50 units of wheel a commit, so a touchpad's small steps add up); ctrl and the
  wheel still come closer. Low beside the spine, the threads in front hid it: from above it reads.
- **SLICE**: down onto the glass of now; the wheel moves it through time. A thread seen end on is nothing, so each
  file living at that moment is a flat dot in its part's colour, the ones the commit changed bigger, and only that
  commit's light is drawn. A map of the repository on a date.
- **FOLLOW**: the camera on the top as it grows, going round by itself; a drag holds it six seconds.
- **RESET**: back to SIDE and everything lit.

### The spine says how big each commit was, and a click holds one (2026-11-26)

The maintainer: the spine's beads were only bright, they should say how many files each commit changed, and a click
on one is one of the most important moves there are: "not only to see the history but to touch it".

- **A rod, not beads.** Each commit is its own stretch of a rod on the axis, from halfway to the commit before to
  halfway to the one after, with a small gap at each end. Beads sized by the room to their neighbours were specks
  where commits come thick (most of a small repository), and beads bigger than that made one bar; a rod of stretches
  reads at any distance, a thick time as one coloured stretch, a quiet one as separate ones.
- **Its colour by the files changed**, on a log scale from 1 to 64 and more: blue, cyan, green-yellow, near white.
  The OKLCH lightness rises all the way (a test checks it rises at every step for normal, protan, deutan and tritan
  eyes, simulated as for the palette), so it reads as more or less for everyone; red stays only for a file taken out,
  and a test checks the red stays apart from every step. The first try, from a dark blue, rose too little between 16
  and 24 files for protan eyes and the test caught it; and its one-file end was lost on the dark background. A key
  under the parts shows the scale. The rod is drawn brighter than 1 so the bloom takes it.
- **A click holds a commit** (from the side): its light to its files and its files' beads stay on whatever version
  is lit, its stretch of the rod is thicker, and the camera comes close to that stretch, so a drag turns round it.
  A second click, a click on nothing, or a double click lets it go and the camera goes back. Beside the spine and in
  the slice the commit of the moment is the one held.
- **The commit at the top of the menu**: its short hash and how many files, who and when, its words, OPEN THIS COMMIT
  ON GITHUB, and its files in their parts' colours, each a link to the file as that commit left it (a file taken out
  has no link), with its lines added and taken out. Forty at most, the rest on GitHub.

The hint line under the picture changes with the view and says what the mouse does in it. The view chosen is kept
in the browser; the film is always made from the side and the view comes back after it.

### The width says how many files there were (2026-11-26)

The maintainer: the tower has a width too, use it for the files added. A file now stands out from the spine by when
it came: the files sorted by their first commit, the k-th of N at `R0 + (R - R0) * (0.06 + 0.94 * sqrt(k / N))` (the
square root, so they cover the floor's area evenly, not crowd the edge). The angle stays its part's and its name's.
So at any height the files reach as far out as there were files then, and the tower's outline is the count of files
over time: a narrow bottom, a step out where a big folder came in [seen on OWLOS Flight Radar's 52 commits: narrow
at 0.3, wide by 0.16]. What follows from it:

- `reach[i]`, how far the files come by commit i, sizes each version's glass floor (at its last commit) and the glass
  of now, which follows it on a spring as the tower plays.
- A faint skin, 24 lines up the tower at `reach`, drawn in time order so `setDrawRange` shows only what has grown.
- A repository whose files almost all came in its first commits (lukeed/clsx) stays a cylinder, which is true.
- While the history comes in from the API (coarse versions, commits still coming), a file can be first seen taken
  out, its adding not read yet: it has no life, and `lives[0].from` broke the whole tower on e2002/yoradio [the
  maintainer's console]. Its birth is then its first touch; a test builds a tower from such a history.
- "Spread evenly" in the settings puts the files where their names put them, the old dense cylinder; the choice is
  kept in the browser and the tower is built again from the model it has (`tower.options({ width, skin })`).

## The page is the picture (OWLOS Git Tower, 2026-11-26)

The window inherited from the radar's site made it narrow: "in this program the main thing is the picture; give the
model as much screen as it can, even under the buttons". And: "hide the fine settings under a SETTINGS button, there
will be many, by a catalogue; for someone the first time, a simple happy path: show a repository; many requests, give
a token or wait; here is your model, here the views, here the button to make a video."

- The tower's box is `position: fixed; inset: 0` with a class `fill`; the tower then takes its height from the box
  (`stage.clientHeight`) instead of working it out from the width. The page does not scroll; the wheel is the tower's.
- Over it, each where the eye looks for it: a thin bar on top (the name, the repository, one line of what it is
  doing, MAKE THE VIDEO, SETTINGS), the ways of looking on the left, the time bar at the bottom with the hint over
  it, the commit held top right. The caption keeps clear of the ways on the left and the card on the right.
- The first visit is one card in the middle: a field, SHOW, two examples and three steps (show, look, make the
  video). Nothing else is on the screen to choose from.
- The hour's requests used up: a card asks once a repository, by itself: a token (with how to make a safe one), or
  I WILL WAIT. While it still reads with only 60 an hour, a chip on the bar, FASTER WITH A TOKEN, opens the same card.
- SETTINGS is a panel from the right with a catalogue of `<details>`: Repository (what was read, stop reading),
  Versions and parts, Tower (the width, the skin, the hint line), Video (shape and length; the button itself is on
  the bar with those defaults), GitHub access, History file, Mouse and keys, About. Esc closes it.
- On a phone the bar wraps to two rows, the repository field goes (the name leads back to the start), the ways are a
  row over the time bar. A caption under a wrapped bar collided with its status line: measure the bar's bottom on a
  phone after any change to it [measured, 375 px].
- The video's words (how far, the file to save) are a toast over the time bar, closed by its x.

*Lesson: a tool whose point is a picture gives the picture the screen and lays the few controls a newcomer needs
over it, each where it is used; everything else waits behind one button.*

### One layer lit, or the whole tower (2026-11-26)

"Sometimes the whole tower glows, sometimes it is grey with only the top lit; I cannot catch when." The rule was
one version lit, the rest dim, and two things made it look random: a repository without versions has every commit in
"no version", which counted as lit, so all of it glowed; and read from the API, the tags come after the commits, so
the tower glowed whole until they came and then went grey. The maintainer: "studying a layer, it must be lit alone;
the whole view, and a video even more, want all of it lit". Now:

- while it grows, the version being written is lit; when it has grown, the whole tower lights up over 1.2 s;
- a floor, a person or a held commit lights that alone (the whole fades out in 0.5 s); letting it go lights all again;
- with the whole lit, the arcs are only the newest commit's while growing and none at rest, so it is not a haze; all
  beads are shown;
- in a film the whole tower is lit while it grows; settings for each: while growing, when grown, in the video.

Measured on the radar's 52 commits (bright pixels of the picture): grown 32 700, a floor picked 7 500, let go 32 700.

Then the maintainer: "a switch after all: light all, or leave the active; growing turns the switch off, grown turns
it on, a click on the spine turns it off, then by hand I turn it on when I want". So the rule became a visible
switch, ALL LIT (key L), last among the views, filled when on: the tower moves it (off when growing starts, on when
grown, off when a commit is held, a floor or a person picked, on with SHOW ALL AGAIN) and the person moves it by hand
at any time; on by hand lets go of a floor or a person picked, a held commit stays held with all lit round it.
*Lesson: an automatic state the person cannot see is a puzzle; the same state as a switch they see move, and can
move themselves, is a tool.*
*Lesson: a state that changes by itself, on data arriving, reads as a bug; tie what is lit to what the person did.*

### The people, the look, and the settings as a file (2026-11-26)

With the fine settings out of the way, new ones cost the newcomer nothing, so they went in freely.

- **Names in the air.** While it plays, the name of whoever wrote the commit that just came stands beside the spine
  at that commit's height, in the person's colour, and fades 3.2 s after their last commit. The same person again
  moves their name up instead of adding one, so a run of one person's work is one name rising with the tower. Five
  at most; names pushed apart by 18 px so two never sit on each other. `marks()` gives them to the video, which
  draws them on a dark plate in the same place [seen in a 16:9 frame].
- **A person's colour** by their place among the people, the most commits first: OKLCH lightness 0.8, chroma 0.13,
  the hue a golden angle (137.5 degrees) on from the last, so neighbours in the list are far apart. By colour alone
  people are not told apart for every kind of eyes, so the name always goes with it.
- **People** in the settings: each with their commits; a click lights that person's commits alone (their files'
  stretches, their beads, their stretches of the spine), the arcs off, since a person's light runs through every
  version. SHOW ALL AGAIN lets them go. The spine can be coloured by person instead of by files changed.
- **The look**: glow, what glows (the bloom's threshold as a uniform), how bright the tower out of light stands, how
  fast it turns, the background (the video's too, so the picture has no edge in it), the beam, the sparks, the names
  of floors and parts, the caption, and each part's colour, kept by the part's name, so a look made for one
  repository colours another's parts of the same names. Only what changes the model (width, outline, part colours)
  builds the tower again; the rest is a uniform or a flag on the next frame.
- **The settings as a file**: SAVE THE SETTINGS gives `owlos-git-tower-settings.json`
  (`{ kind, version, settings }`); LOAD reads one back, BACK TO THE FIRST LOOK resets. A loaded file is checked
  value by value against the first look's own kinds: an unknown key, a wrong kind or a colour that is not `#rrggbb`
  is dropped, a file over 100 kB refused, so an old, hand-made or hostile file does no harm [tested: `width: "round"`
  and an unknown key with markup in it were dropped, five good settings applied]. A file is a whole look: what it
  does not say goes back to the first look, not to what was there.

### On another site, as a frame (2026-11-26)

The maintainer asked for the tower as a frame with its repository set, and a token asked for if needed. What was
built, and why the token is not the main way:

- **The token is the wrong fix in a frame.** GitHub's 60 requests an hour are each visitor's own, and a frame's
  storage is partitioned by the site it sits on (Chrome, Firefox, Safari; Safari also clears it after a week without
  a visit), so every visitor of a blog reads the repository from nothing. Asking a blog's visitors for a token also
  teaches people to paste tokens into frames on strange sites. So the frame never opens the token card by itself;
  only a chip asks.
- **The repository's own history.txt is the right one.** `.github/history.sh` gained two lines a commit, `H <hash>`
  and `T <tag>` (a tag on a merge goes to the last commit it brought, `git rev-list -n 1 --no-merges`); readers pass
  over a letter they do not know, so the radar's own page reads it unchanged [checked: its parsers match letters].
  Without CHANGES.md versions the page makes floors from the T lines, else a floor a year, as from the API.
  `embed/tower-history.yml` runs it in the owner's repository and force-pushes the file alone to an orphan branch,
  `tower-history` (`git switch --orphan` drops the tracked files; committed with an empty email, which git takes).
  The frame reads `raw.githubusercontent.com/<owner>/<name>/tower-history/history.txt` in one request: no token,
  none of the API's hour, any size, any number of visitors.
- **`?embed=1`**: no field for another repository, OPEN FULL to the whole page in a new tab, a one-line bar; the wheel
  is the host page's (not `preventDefault`) until the tower is clicked or ctrl is held, with a toast saying so; a
  finger scrolls the host (`touch-action: pan-y`). `?history=` (https, or the page's own server), `?view=`, and
  `?look=` (the changed settings as base64url JSON, not kept in the browser, so a frame shows its maker's look).
- **SETTINGS, Embed** writes the frame's code from what is on the screen, the history.txt address guessed as a
  placeholder.
- **A README takes no frames** (GitHub strips iframes and scripts). The same place saves a PNG of the tower as it
  stands (`draw()` then `toBlob` in the same task, so the buffer is still there without `preserveDrawingBuffer`
  [measured: 19 000 lit pixels, not black]) and the Markdown of a picture that links to the tower.
- **The showcase and the top** (the maintainer: "keep our own few repositories' histories; with no link show the
  radar, with a link to OWLOS beside it; and go to the top of the history to see whether anything new came"):
  `showcase.json` lists them; the Pages workflow clones each (`jq` over the list, names in lower case) and writes
  `showcase/<owner>/<name>/history.txt` beside the page, daily by `schedule` and on every push. A `?repo=` that is
  in the list reads that file; none named opens the first; the others are links on the bar (ALSO). Every history
  read from a file then goes to the top (`data/topup.js`): the repository (kept a day), the newest hundred commits
  (kept an hour), and the files of each commit above the newest hash the file knows (kept for good), merges left
  out, each new one in the last version or a year of its own. A file written yesterday ends today for two requests,
  none again within the hour [measured: a copy cut 4 commits short got the 2 GitHub's main had past it, by hash].
- Tested in the pane on a host page with the frame: the radar's history.txt read in one request (52 commits, 15
  versions, hashes), the wheel not taken until a click, ctrl and the wheel taken.

## What visitors from a post saw (2026-11-26)

A post linked to a repository read through the API. Visitors wrote: "just a plain cylinder ... no indication", and
"wants me to donate tokens or something". The tower stood bare (the commits came, their files did not yet) with only
a small line on the bar, and when the hour's 60 requests were used the token card opened by itself. People behind
one address (a phone network, an office) share those 60.

- The token card never opens by itself now; the chip on the bar offers it.
- Over the tower, until each version's changes are in: what it reads, in a few plain words, or, when the hour is
  used up, that the tower is not finished, when it goes on by itself, and that a token makes it sooner.
- A repository a post links to goes into `showcase.json` with `"also": false`: the workflow writes its history beside
  the page, it opens in one request with nothing asked of the API, and it is not offered beside our own projects.
- Measured as a stranger (an empty cache, a whole hour): e2002/yoradio, 341 commits and 60 tags, had its first files
  at 2.3 s and its whole first picture at 10.4 s, 28 of 56 requests used. So the bare tower came from the hour
  being used before the files: by an address shared with others, or by a big repository's list (a hundred commits a
  request, 6000 commits the whole hour). Without a token the list now stops while the first picture (about 32
  requests) still fits; the bar says "the newest N commits", and the older ones come on a later visit, which goes
  on back from the oldest kept.
- Test a link the way a stranger meets it: a fresh browser, and an address whose hour is whole. The maintainer's
  own browser had its answers kept and showed the full tower.

## Speed and the frame loop

- The frame time is clamped: `dt = max(0, min(0.05, (ms - last) / 1000 || 0.016))`. Without the `max(0, ...)` a frame
  stamped before the loop woke gave a negative dt, and the tower's springs went NaN; found while filming with time
  stepped by hand (capture-in-a-hidden-pane.md) [measured], fixed in all three views.
- Threads, beads and hubs are three `InstancedMesh`es, one draw call each; the curves are `CatmullRomCurve3` through
  the part's gate [built].
- **A big history** (rust-lang/rust: 239 thousand commits, 187 thousand files, 1.4 million changes) builds its model
  in 5.5 s, draws a frame in about 50 ms and takes 1.3 GB in the tab [measured, the pane]. Two things broke first.
  `Math.max(...all)` over the files overflowed the stack; it is a loop now. The commits' lights, at 18 pieces an arc,
  were 25 million pieces and took the tab down. Now the arcs share about 3 million pieces (at least 2 an arc) and go
  straight into typed arrays. A curve is made again when a spark wants it, not kept for each touch.
  - Rust's own line only (from its first root, 177 thousand commits, 157 thousand files) for the film: the
    subtrees' commits put their own folders at the top.
  - With no tree, the parts come from the files living at the end. Counted over every file ever, rust-lang/rust was
    src/ and tests/ only (its home before 2020), and compiler/ and library/ were lost in "the rest".
  - Many arcs lit at once are each fainter (`uLitK`, full light up to 1500 lit arcs). Still, a picked version's
    arcs meet at the axis in a bright knot, and the bloom turned the tops of 100 thousand threads into a white lid.
  - A step (not the drawing) was 0.6 s: every frame set each thread's and bead's matrix and colour, 1.4 million of
    them. Now they are all set only when what decides them changes (a part, the mode, a commit held, a person,
    going back in time). Going on in time sets only the commits that came, a change of version only that
    version's commits and the last one's, and every step only what moves: the open threads' tops, the newest
    beads' flash, the spine's top. A whole recolour writes the colours' array itself with a colour made once a
    part. Rust while growing: 8 to 10 ms a step, 33 ms on a new version [measured]. Checked by drawing the old
    and the new tower side by side through twelve moments (playing, a floor picked, back in time, a part alone,
    the slice, all lit, played again): not one pixel apart.
  - A trap met: the new `place()` was quietly replaced by an older function of the same name further down (the
    labels' `place()`), so nothing was placed at all. Function declarations in one scope: the last one wins.
- **Floors a year go by the newest date so far.** In history order the dates jump back (a change written long
  before it was merged), and by each commit's own date rust-lang/rust read through the API got 2025, 2026, 2025...,
  a floor at each jump: six floors called 2026 [the maintainer's screenshot].
- A browser without WebGL gets `null` from `startTower`, and the page keeps its other two views.
- A view that was hidden when the window opened measures itself again when its tab is shown (`setActive` calls
  `refit()`); the CODE view had stayed fitted to a zero size [measured].

## How it was tested

- A test copy of the site with the files beside it (CHANGES.md, fw/versions.json, history.txt) on a local server,
  driven by the agent in its browser pane (esp32-flash-and-settings: fake-board-testing.md).
- The pane is often hidden from the agent: its requestAnimationFrame runs about twice a second and CSS animations
  stand still, so a screenshot shows a frozen or half-drawn state [measured]. For checks, step time by hand; for
  pictures, save frames through a local sink (capture-in-a-hidden-pane.md).
- The maintainer saw it on the local server at each turn; nothing went to the live site until they committed.

## Carrying it to another project

1. Add `history.sh` to the site's workflow (history-from-git.md), with `fetch-depth: 0`.
2. Put a summary line under each heading of CHANGES.md.
3. Copy `history.js`, `growth.js`, `tower.js` and three.js r170's `three.module.js` (MIT, credit it in the footer).
   Change PARTS in `tower.js` to your product's parts and KINDS in `growth.js` to your file kinds; check the colours
   for colour-blind eyes.
4. If the site has no window system, take `win.js` or dock the grid in a plain section; the views only need a box
   to draw in.
5. The BOARDS dial is the radar's own (its boards and chips from fw/versions.json); another project draws its own
   third view from what it ships, or keeps two.
