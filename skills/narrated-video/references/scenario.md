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
