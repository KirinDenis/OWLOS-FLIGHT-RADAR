# The picture and the assembly

How the slides and a board's screens are drawn is in project-showcase (release-film.md) and esp32-ui-drawing
(films-and-stills.md). This file is how `files/assemble.sh` puts the picture together with the sound.

## The film's folder

```text
script.txt     01|My Weather Station 1.2|Meet my weather station, version one point two.
subs.txt       01|Meet my weather station, version 1.2.
beats.txt      02|0.6|1.4|smoothleft          lead, tail, the transition into the beat (optional)
cues.txt       02|1.20|tap|-13                an effect: beat, seconds into it, sound, dB (optional)
places.txt     02|448 60 1440 960             a clip's room on its slide: x y w h (optional)
voice/01.wav   slides/01.png   clips/02.mp4   audio/music.wav   audio/sfx/tap.wav
```

`files/example/` holds the text files of a three-beat film. Run the script in the film's folder:

```bash
FFMPEG=/path/ffmpeg FFPROBE=/path/ffprobe NAME=myfilm /path/assemble.sh .
```

It prints the total length, each beat's start, length and transition, and where the sections start.

## The clock

Nothing is placed by hand. From the voice files:

```text
D = lead + voice + tail, rounded UP to a whole frame       the beat's length
T = the previous T + the previous D - 0.5                  where it starts (0.5 s: the crossfade)
voice at T + lead
```

- lead 0.6 s and tail 0.8 s by default. Longer tails where there is something to read or watch (1.4 to 1.8 s in the
  radar films), the end card 5 or 6 s, long enough to scan its QR code.
- A length rounded up to a whole frame keeps every cut on a frame [reasoned].
- A beat whose transition is not `fade` starts a **section**. The script prints the sections' starts (the middle of each
  crossfade): that is where the music should change (music.md), and where a whoosh belongs (effects.md).

## A beat's picture

One segment a beat, picture only, near lossless (x264, crf 11, veryfast, 30 fps): the final encode is the only one
that has to look good.

- **A clip on a slide**: the clip is scaled into its room (`places.txt`) and overlaid in planar RGB (`gbrp`), so sharp
  screen colours are not smeared by a 4:2:0 step before the last one [reasoned]. For a board's pixel screen, scale the
  clip to its room yourself with nearest neighbour first, so the pixels stay square; the script uses lanczos, right for
  smooth pictures.
- **A clip alone** is fitted to 1920x1080 with bars where its shape differs.
- A clip shorter than its beat holds its last frame (`tpad=stop_mode=clone`).
- **A still slide** stands still, or with `PUSH=1` moves in 2.2% over the beat. Not with `zoompan`: it moves in whole
  pixels, so the picture stood still for about nine frames and then jumped a pixel. The maintainer: "the frames shake,
  as if watching film" [his word; measured]. Instead `perspective` with its corners as expressions of the frame number
  (`eval=frame`, cubic), on a 4K copy, scaled back to 1080: about 0.07 px of movement every frame [measured].
- Keep a slide with a QR code still: a moving QR code is harder to scan [reasoned].

## The join

One filter graph: every segment with `settb=AVTB,setpts=PTS-STARTPTS` (xfade needs the same time base on both sides),
chained by `xfade` at offset T, with the beat's transition (`fade` between beats, `smoothleft` or another where a
section starts). **No fade at the start**: frame 0 is the first slide, a full picture. A 1.5 s fade out at the end.

The final encode: libx264, preset slow, crf 18, yuv420p, 30 fps; AAC 192 kb/s; `-movflags +faststart`, so a player
starts before the whole file is down.

## An opening of one take

The radar's 0.18 film opened on 29.6 s drawn frame by frame by one program: the news appearing one by one, a pause, the
big reveal, then the camera flying into the product. For the script that is one beat: its clip is the opening, its
voice one WAV. When the opening has several lines at fixed moments, lay them into that one WAV at their times first:

```bash
ffmpeg -i l1.wav -i l2.wav -i l3.wav -filter_complex \
  "[0:a]adelay=900|900,apad=whole_dur=29.6[a];[1:a]adelay=5750|5750,apad=whole_dur=29.6[b];[2:a]adelay=11150|11150,apad=whole_dur=29.6[c];[a][b][c]amix=inputs=3:normalize=0" voice/01.wav
```

with `lead` 0 for that beat, so its voice starts with its picture. Things met making it [measured]:

- Draw all of a program's scenes in one run when a clock or a count on screen must go on from clip to clip; scenes
  drawn in separate runs jumped back between clips.
- A program that writes a film says "exit 0" even when it drew only part of what was asked: check each clip's length
  with ffprobe, not the exit code.

## Running it again

```bash
KEEP=1 assemble.sh .                  # keep the segments already made: a sound change costs seconds
SOUND=1 assemble.sh .                 # the sound and the captions only
REMUX=old.mp4 assemble.sh .           # new sound under an old picture, the picture not encoded again
```

A three-beat film of 23 s took 48 s in all here; the sound alone of a 139 s film took 35 s [measured].
