---
name: narrated-video
description: How to make a narrated film (a release film, a promo, a tutorial, a video manual) with no microphone and no video editor. A scenario approved first; the voice by a local text-to-speech model, its program included; music and effects under free licences or made in a free synthesizer; an ffmpeg script that sets every time from the voice's lengths, ducks the music, normalises to -14 LUFS, writes captions and encodes; and a set of scripts that film a live web page a picture at a time, with a real mouse, a camera, a device's screen beside it and every click heard at its picture. Learned on the OWLOS Flight Radar films, with the levels that worked and why. Use when a film needs a voice, music, effects, a mix or an ffmpeg assembly, when a web page or a device's dashboard must be shown at work in a video, when a mix sounds wrong (music too loud, pumping), or when a slow zoom shakes. Not tied to ESP32.
---

# A narrated film, made from files

A film here has no recorded voice and no edited timeline. It is a folder of small text files (the beats, the words,
the effects) and media (slides, clips, voice WAVs, a music file, effect WAVs), and one script makes the film from them.
Change a line of the scenario, read that line again, run the script: every time after it moves, and the music, the
effects and the captions move with it.

It was learned on the OWLOS Flight Radar films (the release films from 0.12 on, the video manual of its dashboard):
what is said here about levels, voices and traps was met there. The script in `files/` belongs to no film: the film is its folder.

How sure each fact is, as in every skill of this collection: **measured** (seen or heard happen here), **built** (in
the code, not checked by itself), **docs** (read), **reasoned** (worked out, not tried). The maintainer's ear is a
measurement too: when the maintainer said what was wrong, the fix is a number, and the note says so.

## The order of work

1. **The scenario**, beat by beat, approved before anything is made ([scenario.md](references/scenario.md)).
2. **The picture**: a slide a beat, a clip on it or alone ([picture-and-assembly.md](references/picture-and-assembly.md)).
   A web page at work, with a mouse and a camera, goes another way from here on: [live-page.md](references/live-page.md).
3. **The voice**: one WAV a beat, with a local text-to-speech; which one to choose ([voice.md](references/voice.md)).
4. **The clock**: every beat's length comes from its voice; `assemble.sh` computes every time from those lengths and
   prints where the sections start.
5. **The music**: downloaded, or made in a synthesizer to those times; where and which ([music.md](references/music.md)).
6. **The effects**: downloaded or generated, placed at the picture's moments ([effects.md](references/effects.md)).
7. **The mix**: levels, ducking under the voice, a limiter, a linear loudness pass ([mix.md](references/mix.md)).
8. **The captions** from the written words, and **the checks** before anyone sees the film
   ([captions-and-checks.md](references/captions-and-checks.md)).

## The rules

- **Scenario first.** Nothing is drawn, spoken or composed before the maintainer says yes to the beats.
- **The voice drives the clock.** A beat lasts its lead, its voice and its tail, rounded up to a whole frame. The
  music's changes, the effects and the captions are placed from the same numbers.
- **Two texts.** `script.txt` holds what the voice says ("zero point eighteen", "Owlos"), `subs.txt` what the captions
  write ("0.18", "OWLOS"). A local voice reads "0.18" as "zero point one eight" and spells "OWLOS" letter by letter
  [measured with Kokoro].
- **The levels that worked**: the voice at -16 LUFS, the music at -30 LUFS under it and ducked 4:1 while the voice
  speaks, effects at -13 to -21 dB from a -6 dBFS peak, the whole at -14 LUFS integrated, true peak -1.5 dB. The last
  loudness pass must say **Linear** (mix.md says why). Under a run of short words the music is written quiet and not
  ducked (`DUCK_FROM`), and a gentle duck keeps it from falling away under the voice (mix.md).
- **One scene, one camera** for a list of features, each thing marked where it is as it is named; the camera moves only
  for a reason the viewer saw or heard first (scenario.md).
- **The first frame is a full picture**, never black: the networks take it as the thumbnail [measured].
- **Every sound has a licence that allows it**, noted in the film's folder: where it came from, under what, and the
  credit when the licence asks for one. Sounds whose licence forbids handing them on are never committed to a public
  repository; the folder says where to download them.
- **One script makes the film.** `KEEP=1` reuses the segments, `SOUND=1` makes only the sound and the captions,
  `REMUX=old.mp4` lays new sound under a finished picture without encoding it again.
- **The agent measures, the maintainer listens.** An agent cannot hear: it reads loudness numbers, spectrum pictures and
  waveforms. The maintainer listens and says what is wrong; the agent turns the words into numbers.
- **Keep what went out.** The voice WAVs, the music, the effects and the text files of a published film are kept
  outside any scratch folder: a scratch folder was cleaned once and a film's parts had to be pieced together again
  [measured].
- Public text as everywhere in this collection: plain English, no emoji, no long dashes, no private values (no home,
  network names, keys, addresses or local paths), no "made in", thanks without names when people asked for that, and
  then just "thank you".

## The files

- `files/assemble.sh`: the film from its folder. The formats of the folder's files are at its top: `script.txt`,
  `subs.txt`, `beats.txt` (lead, tail, transition), `cues.txt` (effects), `places.txt` (a clip's room on its slide).
- `files/say/`: the voice program, C#, a line of text in and a WAV out (voice.md says how to build it).
- `files/voice.sh`: a WAV a line of `script.txt` with that program; `SLOW="01"`
  for a slower title, `ONLY="02 05"` for some lines, `PHONEMES=1` to see what the voice will make of every line.
- `files/measure.sh` and `files/peaks.awk`: the mix measured against itself: the voice over the music in speech, the
  music in the pauses, each effect's loudest moment.
- `files/srt.awk`: the captions.
- `files/example/`: a three-beat film's text files, to copy and change.
- `files/page-film/`: a live page filmed a picture at a time: `shoot.js` takes the pictures, `finish.sh` makes the film,
  `qr-read.js` reads a QR code off the finished file. `example/` in it is a small page and its film, to run first.

## The tools

- ffmpeg and ffprobe with libx264 and the filters xfade, perspective, overlay, tpad, adelay, apad, amix,
  sidechaincompress, alimiter, loudnorm, ebur128, signalstats (an ffmpeg 8.0 build here) [measured]. The scripts take
  `FFMPEG` and `FFPROBE` from the environment, or find them on the PATH.
- bash with awk (Git Bash on Windows here).
- The .NET 9 SDK and the NuGet package KokoroSharp.CPU for the voice (voice.md).
- For a live page: Node 22 or newer with nothing installed into it, and Edge or Chrome (live-page.md).
- For music and effects: a free synthesizer and a free music program, or downloads (music.md, effects.md).

Related: project-showcase (the release as a whole: slides, the board's screens drawn by its own code, the post),
esp32-ui-drawing's films-and-stills.md (a board's own tour film, the finger over the screen).
