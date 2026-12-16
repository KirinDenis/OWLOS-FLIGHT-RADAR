# The mix

Three stems, made by `assemble.sh` in `mix/`: `voice.wav` (every line at its time), `music.wav` (the music cut to the
film), `sfx.wav` (every effect at its time). They become one sound in two steps.

## The chain

```text
voice  -> gain to -16 LUFS -> split: one to the mix, one as the key of the duck
music  -> gain to -30 LUFS -> ducked by the voice
sfx    -> as placed
mix (normalize=0) -> 192 kHz -> limiter (limit 0.56, no makeup gain) -> 48 kHz -> premix, 24-bit
premix -> loudnorm, measured first, then applied as ONE gain (linear) to -14 LUFS, true peak -1.5 -> final.wav
```

In ffmpeg:

```bash
[0:a]volume=${GV}dB,asplit=2[vo][sc];
[1:a]volume=${GM}dB[mu];
[mu][sc]sidechaincompress=threshold=0.035:ratio=4:attack=20:release=800[duck];
[vo][duck][2:a]amix=inputs=3:normalize=0:duration=first,aresample=192000,
  alimiter=limit=$LIMIT:attack=3:release=60:level=disabled,aresample=48000[a]
```

The levels are variables of the script: `VOICE_LUFS` (-16), `MUSIC_LUFS` (-30), `FINAL_LUFS` (-14), `LIMIT` (0.56).

- **The gains are measured, not guessed.** `GV` is -16 minus the voice stem's integrated loudness, `GM` -30 minus the
  music's.
- **A louder opening.** When the film opens on music with little voice (the radar's 0.18 film), measure the music's
  loudness over the part under the voice only (`-ss` and `-t` on the measurement), and lift the opening with a volume
  expression on time: `volume='pow(10,(GM+OG*(1-clip((t-25)/3,0,1)))/20)':eval=frame` holds it OG dB (3 there) over
  the bed and glides to the bed's level between 25 and 28 s. Not more: its big chords stand over the film, not over
  the ears.
- **The duck.** The voice is the key: while it speaks the music goes down 4:1. Threshold 0.035 (about -29 dBFS, so every
  word triggers it), attack 20 ms, release 800 ms, so the music comes back slowly between sentences and does not pump
  in every comma's gap. All four are settings of `assemble.sh` (`DUCK_THR`, `DUCK_RATIO`, `DUCK_ATTACK`,
  `DUCK_RELEASE`), these are their defaults.
- **No duck under a run of short words.** A list said word by word ("Planes. Helicopters. Ships.") pulls a ducked
  music down on every word and lets it up in every gap. The maintainer heard it as the music falling away whenever the
  voice spoke, and loud all the same [his word, 2026-12-16, the map film's first cut]. So write that part of the score
  quiet (the map film's list sits about 22 dB under the voice) and start the duck after it: `DUCK_FROM=28.2` silences
  the duck's key before 28.2 s (`volume=0:enable='lt(t,28.2)'` on the key). Put the time in a gap of the voice, or the
  duck grabs the music in the middle of a word.
- **A gentle duck.** After a held chord the 4:1 duck with a 20 ms attack dropped the music 15 dB within 0.3 s on the
  first word [measured, the map film]. Ratio 2, attack 250 ms, release 1500 ms, with the music 2 dB lower than before:
  the music under the voice -42.5 LUFS momentary and -38.4 in the pauses (a swing of 4.1 dB), against -44.3 and -36.2
  (8.1 dB) for 4:1; the dip after the held chord 7 dB over half a second [measured, the map film's second cut; the
  maintainer heard it in the opening check and called it brilliant, 2026-12-16]. The music leans back under the voice
  instead of falling.
- **The limiter before loudness.** See below. 192 kHz around it so it also catches the peaks between samples [reasoned].
- **loudnorm in two passes.** The first prints the premix's loudness, peak, range and threshold as JSON; the second
  applies them with `linear=true`. The script reads "Normalization Type" from the second pass and stops if it is not
  `Linear`.

## Why each number

- **The music at -30, not -27.** The 0.17 film had the bed at -27 LUFS. The maintainer: "the music in the background is
  very nice, but it must be quieter, it is almost at the speaker's level, I have to strain to hear him" [his word,
  2026-12-07]. Part of it was the bed's level, most of it the next point.
- **Linear, or the music climbs in every pause.** loudnorm can only apply one plain gain if the target's true peak
  allows it. The voice peaked near 0 dBFS, so it fell back to **Dynamic** mode, which works like an automatic gain:
  in every pause of the voice it turned the whole sound up, music and all [measured, 0.17 film]. A limiter first takes
  the few high peaks off, and then one gain fits. 0.6 was enough for the 0.17 film; the 0.18 film needed 0.56
  [measured]. If loudnorm says Dynamic, lower the limit a little and run again.
- **-14 LUFS integrated, true peak -1.5 dB.** About the level the big video sites play at, so the film is not turned
  down or sounds weak beside others [docs]. The room under 0 dB is for the AAC encoder, which adds peaks: the 0.18
  film's WAV measured -1.7 dBTP and its AAC -1.3 [measured].
- **LRA 20**: a range wide enough that loudnorm keeps the film's own dynamics and does not refuse the linear mode for
  range [reasoned].
- **The effects stay where they are placed**: they go into the mix after the duck, not through it.

## Measuring a mix

`files/measure.sh MUSIC_LUFS THRESHOLD RATIO` (run in the film's folder after `assemble.sh` made `mix/`) makes the voice
and the ducked music as they sit in the mix, then compares their momentary loudness every 100 ms: frames where the voice
speaks (over -30 LUFS momentary) give the voice over the music; frames where it does not (under -45) give the bed's
level in the pauses. It also writes the effects' meter for `awk -f peaks.awk mix/st/sfx.m`. It takes the duck's
`DUCK_FROM`, `DUCK_ATTACK` and `DUCK_RELEASE` as `assemble.sh` does, and `FROM=s TO=s` measure one stretch of the film:
the opening, the list, the calm part, each by itself.

What came out [measured]:

- The 0.17 film after the fix (bed -30, release 800 ms, limiter, Linear): the voice 24.9 dB over the music while it
  speaks, the music at -34.5 LUFS momentary in the pauses. The maintainer was content.
- The 0.18 film: the voice 29.8 dB over the music while it speaks (the worst tenth 19.8), the music -37.3 in the pauses.
- The map film's second cut, part by part (the voice at -16): the old page 25.0 dB over the music, no duck; "And now"
  24.4; the list 21.5, the music -38.0 under the words and -40.0 between them, so nothing pumps; the calm part with the
  gentle duck 26.5, the music -38.4 in the pauses.

measure.sh brings the whole music file to the given loudness, its opening included; for a score with a loud opening
read its numbers as a comparison between mixes, not as the film's own gains.

## Changing only the sound

- `SOUND=1 assemble.sh .` makes the voice, the music, the effects, the mix and the captions, and no picture: 35 s for
  a 139 s film [measured].
- `REMUX=old.mp4 assemble.sh .` then lays `final.wav` under the old film's picture with `-c:v copy`: the picture is not
  encoded again, so a mix fix costs seconds.
