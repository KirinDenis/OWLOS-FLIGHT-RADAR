# The effects

Small sounds that tie the picture to the ear: a finger touches the glass and it taps, a section slides in and air moves.
Each effect is a WAV in `audio/sfx/<name>.wav`; `assemble.sh` places it at its time with its level.

## Where to download them

What the licences said when they were read [docs, 2026-12-14]:

- **Kenney** (kenney.nl): its packs are CC0, public domain, no credit needed, commercial use allowed. Interface Sounds
  (100 clicks and button sounds) and Impact Sounds (the glass tap tried for the 0.17 film) are the first place to look.
  No whoosh pack was found there: take a whoosh from Freesound's CC0 sounds or make it (below).
- **Freesound** (freesound.org): each sound carries its own licence: Creative Commons 0, Attribution (credit the author)
  or Attribution Noncommercial (not for anything commercial). Filter the search by CC0, or credit every CC BY sound in
  the film's description.
- **Sonniss GDC Game Audio Bundle**: a large free bundle every year under Sonniss' own licence: no credit needed, games
  and films allowed, but the sounds may not be handed on as sounds (raw, changed, or in a pack), and not used to train
  AI. So never commit them to a public repository: the film's folder notes where to download them.
- **Pixabay** sound effects: the Pixabay Content License, free, no credit needed; not to be handed on as they are.

Keep a note in the film's folder of each file's source and licence. A sound whose licence cannot be found is not used.

## Which generator to choose

- **jsfxr** (sfxr.me): a sound effect generator in the browser, under the Unlicense: free, no credit. Ticks, blips,
  taps, pickups, short and clean, made in a minute and exported as WAV.
- **A synthesizer** (Surge XT, music.md) for the soft ones: a whoosh is pink noise through a band-pass whose frequency
  sweeps up and back over half a second, panned from left to right; a rise is filtered noise swelling for two seconds;
  a chime is two FM bells a fourth apart. The radar films made all of these in code (music.md, Code).

Bring every effect to 48 kHz stereo, a peak of -6 dBFS and short fades at both ends (half a millisecond in, a few
milliseconds out), so the assembly sets its level with one number:

```bash
fx() {   # fx IN OUT
  local max
  max=$(ffmpeg -hide_banner -i "$1" -af volumedetect -f null - 2>&1 | awk '/max_volume/{print $5}')
  ffmpeg -hide_banner -loglevel error -y -i "$1" -af "aresample=48000,aformat=channel_layouts=stereo,volume=$(awk "BEGIN{print -6-($max)}")dB,afade=t=in:d=0.0005,areverse,afade=t=in:d=0.008,areverse" "$2"
}
fx downloads/click_003.ogg audio/sfx/tap.wav
```

## The set the radar films used

- **whoosh** (0.65 s): where a new section slides in.
- **tick** (0.04 s): a word or a row appearing on screen.
- **tap** (0.09 s): a finger on glass, lower and rounder than the tick, with a little thump under it.
- **chime** (1.6 s): a title, the end card.
- **rise** (2.0 s): a swell into a title.
- **horn** (6 s): a ship's horn, two low notes a fifth apart, answered from the far shore.
- **water**: slow washes of soft noise under a harbour.

Fewer is better: an effect for every move turns the film into a game.

## Placing them

In `cues.txt`, one line a sound: the beat, the seconds after that beat's picture starts, the sound's name in
`audio/sfx/`, its gain in dB. The script turns them into film times, so a longer voice before them moves them along.

```text
02|0.00|whoosh|-15        a new section slides in (its crossfade starts at the beat's start)
02|1.20|tap|-13           the finger touches the glass in the clip, 1.2 s into the beat
03|0.90|tick|-15          a row appears
03|1.23|tick|-15          the next row, a third of a second later
```

- A tap must fall on the frame where the finger touches in the clip. Read the touch times from whatever drew the clip
  (a script of touches, the recording's own times) plus the clip's start in its beat. A tap a few frames off reads as
  a mistake.
- The levels that worked in the 0.18 film: whoosh -15 dB, tap -13, tick -15, horn -7, water -19 and -21 [measured by
  the maintainer's ear and the meter]. In the 0.17 film the whoosh at -9 dB was "cool but very loud" [his word]; -15
  fixed it.
- In the meter (`peaks.awk` over `measure.sh`'s output) the taps sit near -37 LUFS momentary and the horn near -24,
  while the voice speaks at about -15 [measured, 0.18 mix]: an effect is heard, never louder than the voice.
- **A page recorded by a script gives its own times.** When a script drives the page a frame at a time, its list of
  cues already says when every press, key and Enter happens: read the times from it and write `cues.txt` from them,
  each under the beat whose picture starts last before it [built, the map film].
- **A moving part sounds where it lands.** A part on a spring starts at the switch and reaches its stop a few frames
  later: a flag with a natural frequency of 18 rad/s and damping 0.45 of critical gets there in 0.13 s, then
  overshoots. Put frames around it side by side and place the clack on the landing frame [measured].
- **Typing**: three key sounds a little apart in pitch, taken in turn, so a word does not sound like one key struck
  again; keys at -19 dB, Enter at -15 [built].
- In the map film a tap at -13 dB sat at -37.5 LUFS momentary, as in the 0.18 film, but a flag's clack at -11 only at
  -36.3: a sound the film names (the flags drop) went to -9 [measured].

## The ffmpeg trap

Each effect is its own input: resampled to 48 kHz stereo, given its level, delayed to its time with `adelay`, and
**padded to the whole film with `apad=whole_dur=TOTAL` before `amix`**. Padding after the mix
(`amix ...,apad,atrim`) hung for ever with short inputs [measured, 0.17 film]. `amix` takes `normalize=0`, or it divides
every input by the number of inputs and forty taps come out forty times too quiet [docs].
