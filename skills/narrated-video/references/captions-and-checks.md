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

**A beat made of lines laid in one by one** (an opening of one take, picture-and-assembly.md) breaks the share by
letters: its pauses are long and uneven, and in the map film "But now" came up 1.2 s after it was said. Time those
cues from the speech itself (`silencedetect=n=-40dB:d=0.15` on the beat's voice gives where each line starts and
ends), and hold a word alone at least 0.9 s, up to the next cue [measured].

**Words drawn into the picture stay out of the `.srt`.** A player that finds `NAME.srt` beside `NAME.mp4` shows it
by itself, unasked, and YouTube shows an uploaded `.srt` to anyone with captions on. The map film's first take drew
its three lines into the frames and the `.srt` had them too: the maintainer's player showed two captions on top of
each other [seen, 2026-12-16]. Draw none, or leave those cues out of the `.srt`; a title card ("Now, slowly") beside
its spoken caption is fine.

## The checks

Before the film is given to the maintainer:

- **Frame 0 is a picture.** `assemble.sh` writes `first-frame.png` and prints its average brightness (`signalstats`
  YAVG): about 44 for a full frame in these films, black is about 16 [measured]; a dark web page reads about 29, and
  is a full picture all the same. In a full range film black is 0 and YAVG reads lower (see the colours below). Look
  at the PNG too.
- **A cover** when frame 0 is "before" on purpose (scenario.md): the old picture would be the post's preview, so a
  cover goes beside the film, the old and the new side by side, to upload as the preview [built].
- **A contact sheet** of the whole film, one frame every few seconds, to look at in one picture: a wrong version on a
  label, a dated toast, a private name on a map, a clip in the wrong room all show there.

  ```bash
  ffmpeg -i film.mp4 -vf "fps=1/5,scale=384:-1,tile=6x5" -frames:v 1 sheet.png
  ```

- **A sheet of the beats** after beats were moved or a take re-recorded: one frame from the middle of each beat's
  voice (`at + voice x 0.6` from `timeline.json`), its id, time and caption written over it (drawtext with
  `textfile=`, so quotes in captions need no escaping), tiled 4 x 7. Every picture must show what its words say; a
  beat that slid onto its neighbour's frames shows at once [built, the map film, 2026-12-16].
- **The colours.** `ffprobe -show_entries stream=pix_fmt,color_range,color_space,color_primaries,color_transfer`
  should say `yuv420p, tv, bt709, bt709, bt709`. Frames recorded as JPGs are full range BT.601, and the encoder kept
  that: the map film first came out `yuvj420p, pc, bt470bg` [measured]. Right in a player that reads the flags, but
  the earlier films were tv range and not every player or upload service reads them; `assemble.sh` now converts and
  tags in its last step. Then compare the average colour of one film frame with its source frame, both decoded to
  rgb24 and scaled to one pixel (`scale=1:1:flags=area`, rawvideo, `od -An -tu1`): within a level. A plain
  `scale=out_range=tv:out_color_matrix=bt709` came out 2 levels darker; with
  `flags=bicubic+accurate_rnd+full_chroma_int+full_chroma_inp` it matched [measured, ffmpeg 8.0.1]. The `colorspace`
  filter matched too, but it also converts the primaries, which a web page's sRGB pixels do not need [reasoned].
  `-color_primaries` and `-color_trc` on the command line did not reach the file; `setparams` in the graph does.
- **The loudness of the file that goes out**: about -14 LUFS integrated, true peak under -1 dB, and the assembly's
  loudnorm said Linear.
- **The length** is what the voice needs, and the last frame holds long enough to read and scan.
- **The captions** open in a player beside the film and fall on their words. A player that shows no captions proves
  nothing: the film sent through the Claude desktop app played there without its `.srt`, so the doubled captions
  above were not seen there [seen, 2026-12-16]. Burn the `.srt` over a few frames to see what a viewer's player
  shows (seek after `-i`, so the captions keep the film's times) [measured]:

  ```bash
  ffmpeg -i film.mp4 -ss 10.5 -frames:v 1 -vf "subtitles=film.srt" at-10.5.png
  ```

- **The parts are kept.** The film, its `.srt`, its description, the voice WAVs, the music, the effects and the text
  files go outside any scratch folder before the work is called done.

Then the maintainer watches and listens. Their words about the film become numbers in the scripts (mix.md and
effects.md keep the ones that came before), and the film is made again by the same command. Give one path, the newest
film; remove older copies so nobody posts the wrong one.

## Checks a machine can do that ears did [measured, 2026-12-26]

- **Hear every line back.** Run a speech recognizer over each finished WAV (the one built into Windows is enough) and
  compare its words with the script. It found a name said wrong and a word swallowed at a join. It mishears made-up
  names: read its misses, do not count them.
- **Count the frames of every rendered piece** before joining: `ffprobe -count_frames`. A renderer that stopped at frame
  611 of 720 leaves a film that looks right and drifts from its voice.
- **Read the QR code off a finished frame**, after the encoder, not off its source.
- **Speech at one level across lines**: take each line's 90th percentile of 100 ms steps, not its mean (pauses fool the
  mean). -13.5 dB for all lines, the music at -37 in the speech.
- **NaN is silence.** One negative number under `Math.Pow` in a made-up instrument gave NaN, and the reverb after it
  kept it: everything from that moment on was silent, with no error. Check every buffer for NaN, and that its last
  second is not empty.
