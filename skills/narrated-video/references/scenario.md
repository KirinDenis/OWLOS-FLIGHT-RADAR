# The scenario

A film is a list of beats. Each beat is a picture and a line of voice, a few seconds long. The scenario is agreed
before anything is made, because a changed scenario after the music is written costs a new score, and a changed one
after the maintainer has seen the film costs his trust in the next one.

## The file

`script.txt`, one line a beat: `id|caption|spoken words`.

```text
01|My Weather Station 1.2|Meet my weather station, version one point two.
02|It shows the rain coming|Tap the cloud, and it shows the rain coming, an hour before it starts.
```

- The id names the files: `voice/02.wav`, `slides/02.png`, `clips/02.mp4`, `seg/02.mkv`.
- The caption is the slide's heading, drawn by the slide maker.
- The spoken words are what the voice reads, spelled for the ear (voice.md).

`subs.txt`, one line a beat: `id|written words`, the same sentences spelled for the eye, for the captions:

```text
01|Meet my weather station, version 1.2.
```

## In chat, before the yes

Each beat is given with a short note of what is seen, in the maintainer's own language, and the English line that is
said. The maintainer answers beat by beat; nothing is built before the whole list is agreed. When there is a choice to
make (end on what is coming next or not, show a board that was only built or not), give it as two options and take the
one picked.

## The lines

- One or two sentences a beat. Every sentence under about 150 characters: longer ones lose their tune in a local voice
  [measured with Piper; `voice.sh` warns over 150].
- Plain words before feature names: "Tap a tile, and the app fills the screen", not "the tile launcher".
- Numbers and names spelled the way they are said (voice.md).
- Only what is true today. A board that was built but never run is "built for", never "runs on". A coming version is
  named only when the maintainer has decided it.

## The forms that worked

- **The news one by one, then the tour.** The 0.18 beta film was the maintainer's own idea in his words: meet 0.18,
  and then appear one by one the stars, the WiFi scanner, "aaand SHIPS". It became an opening of one take (29.6 s): the
  title, the star figures drawn, a city with WiFi waves standing over it, the dark, "And...", then "Ships!" with a drum
  stroke and a ship's horn over a harbour, then the camera flies into the desktop. After it, a beat for every part of
  the desktop and every new app. The maintainer watched it twice and called it "this is SKILL": the form to keep for a
  release with a few big new things [his word, 2026-12-10].
- **Before, then now.** The map film, the maintainer's idea in his words: a few seconds of boredom, the old page and
  a polite explainer voice, then the freeze, "BUT NOW", the new thing unfolds, a quick list of what it can do, then the
  details, calmly; "not too long on the boring start". The first cut: 7.9 s of the old page with its voice cut off
  mid-sentence, the picture freezing, going grey and falling away, "But now" at 8.4 s, then a word a picture on a
  1.2 s grid, seven places of the map one after another. The maintainer [his word, 2026-12-16]: the start was right,
  the turn sickening (the sudden stop, something falling); in the fast cuts he lost the thread between the words, the
  pictures and the music; the first line took for granted that the viewer knows the diagram; "But now" said nothing;
  nothing said it is a website. The second cut, 28.2 s, which he called brilliant [his word on the opening check,
  2026-12-16]:
  - the old page inside a plain browser window, its address showing, the camera gliding in until the window's frame
    leaves the picture; the voice says what it was: "Until now, the site opened on this diagram: how ... works";
  - the narrator leads into the turn: "And now, the site opens on something new.";
  - a circle opens in the old page with the new map seen through it, as the 0.18 film's circle did;
  - one map, one camera floating slowly round the scene, the voice naming a thing every 1.6 s and a ring drawn on it
    where it is; the weather comes on, the light turns while "Day and night" is said;
  - the camera moves to a plane only after a visible click on it, the card opening, the board's window showing the
    same plane;
  - a dip to dark with the chapter's title, "Now, slowly", and the calm part begins.
  The music turns with it (music.md), and the film gets a cover of its own (captions-and-checks.md).
- **One scene, one camera.** A list of what a thing can do is shown on one scene: the camera floats round it, a
  little higher, lower, nearer, and each thing is marked where it is as it is named. Jumping between places for each
  word loses the viewer [his word, 2026-12-16]. A camera moves only for a reason the viewer sees or hears first: a
  click, a search typed, "let us follow this plane".
- **Say where we are.** The first line names the place and the thing ("Until now, the X site opened on ..."): a
  viewer who has never seen the site must know in the first seconds that it is a website and whose [his word,
  2026-12-16; the practice: say what the product is within about ten seconds].
- **The pause before the last item is a beat of its own.** "And..." is a line by itself (1.2 s of voice), and the
  music stops dead under it (music.md, the stop).
- **A release film is about what is new.** The 0.17 film first told the story of the whole project; the maintainer:
  for newcomers it looks like the story of the whole system, it should be the description of the version. So: the
  version on the first frame, the release first, then "also new since" the last one, then thanks and links.
- **A console on camera is one session**: opened once, every command in turn, nothing cleared (project-showcase,
  release-film.md).
- **Thanks without names is just "thank you".** Never "you asked us not to name you": not everyone asked.
- **The end card**: the QR code, the site, the source, the group, the data credits, held long enough to scan (6 s of
  tail in the 0.18 film).

## The description beside the film

Written at the same time, in the same plain English: a title, a short text for a post, a long one with what is new and
chapters (`0:00 Meet 0.18`, `0:29 The desktop`, and so on, read from the assembly's printed times). Say in it that the
planes, ships and networks on screen are made up, when they are.

- **Chapters on YouTube** need the first at 0:00, at least three, and every one at least 10 seconds long; one short
  chapter turns them all off [docs, YouTube's help on video chapters]. Take each chapter's time from its beat's start
  (`timeline.json`, T rounded down), so a click lands in the crossfade just before the words, and check every gap. The
  map film's "Ships" ran 9 s before "Weather": the two became one chapter, "Ships and weather" [built, 2026-12-16].
- **When beats move** (a longer opening), every chapter after them moves by the same amount; read them again from
  the new `timeline.json`, not by adding to the old ones by hand.
