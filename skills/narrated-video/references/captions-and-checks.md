# The captions, and the checks before anyone sees the film

## The captions

Many people watch a post with the sound off, and some never hear it. The film goes out with an `.srt` beside it.

`assemble.sh` writes `mix/captions.txt`, one line a beat: `start|length|written words`, the start and length from the
voice, the words from `subs.txt` (the written form: "0.18", "OWLOS", "AIS"), or the spoken words when there is none.
`files/srt.awk` turns it into the `.srt`:

- one cue a sentence;
- a sentence over 84 letters is split at the comma or colon nearest its middle;
- a cue over 42 letters goes on two lines, split at the space nearest its middle;
- each cue's time is its share of the line's voice, by its letters.

```bash
awk -f srt.awk mix/captions.txt > film.srt
```

The radar's 0.17 and 0.18 films went out with captions made this way [measured].

## The checks

Before the film is given to the maintainer:

- **Frame 0 is a picture.** `assemble.sh` writes `first-frame.png` and prints its average brightness (`signalstats`
  YAVG): about 44 for a full frame in these films, black is about 16 [measured]. Look at the PNG too.
- **A contact sheet** of the whole film, one frame every few seconds, to look at in one picture: a wrong version on a
  label, a dated toast, a private name on a map, a clip in the wrong room all show there.

  ```bash
  ffmpeg -i film.mp4 -vf "fps=1/5,scale=384:-1,tile=6x5" -frames:v 1 sheet.png
  ```

- **The loudness of the file that goes out**: about -14 LUFS integrated, true peak under -1 dB, and the assembly's
  loudnorm said Linear.
- **The length** is what the voice needs, and the last frame holds long enough to read and scan.
- **The captions** open in a player beside the film and fall on their words.
- **The parts are kept.** The film, its `.srt`, its description, the voice WAVs, the music, the effects and the text
  files go outside any scratch folder before the work is called done.

Then the maintainer watches and listens. Their words about the film become numbers in the scripts (mix.md and
effects.md keep the ones that came before), and the film is made again by the same command. Give one path, the newest
film; remove older copies so nobody posts the wrong one.
