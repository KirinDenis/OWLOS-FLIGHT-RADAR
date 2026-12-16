# The music

A film with a voice wants a quiet bed of music under it, and a louder moment where the picture is big. There are two
ways to get it: take a track whose licence allows it, or make one in a synthesizer. Either way the file goes to
`audio/music.wav`, at least as long as the film, and `assemble.sh` cuts it to length, fades its end, sets its level and
ducks it under the voice (mix.md).

## Where to download music

Check the licence of every track, keep a note of where it came from in the film's folder, and credit it in the
film's description when the licence asks for it. What the licences said when they were read [docs, 2026-12-14]:

- **Free Music Archive** (freemusicarchive.org): each track carries the Creative Commons licence its artist chose. Take
  CC0 or CC BY (credit the artist) or CC BY-SA; not NC (non-commercial) for a film that promotes anything, not ND (no
  derivatives: the track is cut, faded and laid under a picture), and not the old FMA-Limited, which forbids video.
- **Incompetech** (Kevin MacLeod): free under Creative Commons with a credit, or a paid Standard License with no credit.
- **Pixabay** music: the Pixabay Content License, free, no credit needed, changes allowed; it may not be sold or handed
  on as it is, without work of your own on it.
- **YouTube Audio Library** (in YouTube Studio): its help page calls the tracks copyright-safe and asks a credit in the
  description for its Creative Commons tracks, but does not say that they may be used outside YouTube. Read the
  licence shown with the download before a film goes anywhere else.
- **Kenney Music Jingles**: 85 short jingles, CC0. Too short for a bed, good for a title or the end card.

A downloaded track was not written to the film: its changes will not land on the film's sections. Pick one whose
mood fits, cut it so a change in the track falls near the first section, and let the ducking do the rest.

## Which synthesizer to choose

A track of your own fits the picture to the frame, has no licence question, and is heard nowhere else. These are free:

- **Surge XT**: an open source synthesizer, free, Windows, macOS and Linux, as a plugin (VST3, CLAP, LV2, AU) or on its
  own [docs]. Pads, strings, bells, plucks and noise sweeps, all a film bed needs. The first choice.
- **LMMS**: a free, open source music program for Linux, Windows and macOS [docs]: a piano roll, a song editor, its own
  instruments, and it hosts plugins such as Surge XT. Enough to write and export a whole bed without buying anything.
- **Vital**: a wavetable synthesizer with tiers (Basic, Plus, Pro) under its own licence [docs]; check the tiers' price
  and terms before relying on it.
- **Code**: a program can write the WAV sample by sample. The 0.17 and 0.18 radar films did that, with a synthesizer of
  their own in C#: detuned saws through a low-pass for strings, a plucked string by Karplus and Strong, bells from a
  few inharmonic partials, a choir from saws through three band-passes at the vowel's formants (620, 1050, 2500 Hz), a
  drum from a falling sine, Freeverb for the hall. Worth it only when the music must be made again with every change
  of the film; otherwise a synthesizer and a music program are faster.

Export a WAV, 48 kHz, 16 or 24-bit, stereo, peaking near -6 dBFS: the assembly brings it to its level itself.

## Writing it to the picture

`assemble.sh` prints the film's length and where the music should change: `sections start at 5.017 s`, the middle of
the crossfade into each beat whose transition is not a plain fade (picture-and-assembly.md). Run it with `SOUND=1`
once the voice is read, before the music is made. In the music program, set the tempo so bars fall near
them, or put markers there, and change the music there: a new instrument, a brighter chord, a soft drum stroke. Then
export exactly the film's length, or longer.

What worked in the radar films:

- **The mood in the maintainer's words** decides the choices. "Mysterious and solemn, in the background" (0.18): D minor,
  slow chords with no beat (3.2 s each), a choir, bells, brass and great drums on the reveal. "Our own background music"
  (0.17): a calm 98 bpm bed, Am9, Fmaj9, Cadd9, Gadd9, two bars a chord, a soft pad, a plucked arpeggio, a sub bass, a
  kick and a quiet tick in some sections. The maintainer: "the music in the background is very nice" [his word,
  2026-12-07].
- **Sound from the first frame**: a drone or a pad already there at 0 s, so the film does not open on silence.
- **A colour a section**: the bed changes where the film's sections start, a soft stroke and a bell on the change.
- **The stop before the reveal**: all music silent for about 160 ms, then the big chord on the word ("Ships!"). The
  silence makes the hit. It worked as one stroke at the end of a short release opening (the 0.18 film); a tape slowing
  to a stop under a freezing, greying picture did not (the map film, below).
- **Loud where the picture is big, quiet under the voice**: the opening was the loud part; the bed under the voice was a
  third of its level before the mix even touched it.
- **The end on a major chord that rings out** with the film's last frame.
- **The turn, "before, then now"** (the map film, scenario.md). The first cut: the old picture under a polite bed in C
  (C, Am, F, G, a mallet in eighths, a quiet tick); where the voice was cut off, the tape slowed to a stop (the dull
  part read back at a rate falling from 1 to 0 over 0.35 s), 0.18 s of nothing, a drum hit on "But now", then a driven
  list in D (a kick a beat, a bass in eighths, plucks in sixteenths, a stroke on every cut). The maintainer rejected it
  [his word, 2026-12-16]: the first bed too loud and lying on the voice (its mallets sat in the voice's range), the
  stop and the hit sickening, the list's drums on top of everything, and under the duck the list's music kept falling
  away. The second cut, which he called brilliant [his word on the opening check, 2026-12-16]:
  - the old page: the same chords on low strings and a soft pad, a tick a chord, nothing in the voice's range, half as
    loud (about 25 dB under the voice) and not ducked;
  - "And now": the chords lift (A with its fourth, then A) and a soft rise draws the air in, no stop and no silence;
  - the circle opening: D blooms, strings, a choir and a harp running up, two quiet bells as it is fully open; the
    loudest part of the opening, and no voice over it;
  - the list: one chord every few items (D, Bm, G, Em, D, A), a pad and a slow high harp in quarters, a bell on each
    thing the voice names, no drums, written quiet (about 22 dB under the voice) and not ducked (mix.md, DUCK_FROM);
  - "Now, slowly": D held at the bed's level, the harp coming down; the bed after it under a gentle duck.
- **The levels inside the score**, the second cut, before the mix touches it [measured, the map film, the score
  normalised to a peak of 0.82]: the old page -23.8 LUFS, the lift -21.0, the circle -13.9, the list -20.4, the landing
  -16.1, the bed -17.4. With the music's one gain (`MUSIC_LUFS=-35.5`) that puts the old page at -42, the list at -38.7,
  the circle at -32 and the bed at -35.7 against the voice at -16.
- **The end card's chime**: two bells a fourth apart as the card comes up, over the last chord still ringing [built].

## Hearing without ears

An agent cannot hear the music, so it looks at it before the maintainer listens:

```bash
ffmpeg -i music.wav -lavfi "showspectrumpic=s=1600x500:legend=0:scale=log:fscale=log:drange=90" spectrum.png
ffmpeg -i music.wav -filter_complex "showwavespic=s=1600x300:colors=white" wave.png
```

- In the spectrum a thin bright line that runs on is a whistle or a ringing note.
- In the waveform the loud parts must be where the picture is big, the quiet ones under the voice.
- A short check (20 s of music with a section change in it and the effects dropped in) goes to the maintainer first,
  then the film. The maintainer's words come back as numbers in the mix.
