# The voice

A local text-to-speech model reads each line into a WAV. No microphone, no cloud service, no key, and the same line
read again comes out the same length, so a film can be rebuilt around its voice.

## Which voice synthesizer to choose

- **Kokoro**: an 82 million parameter model under Apache 2.0 [docs], on the CPU, offline, about 310 MB of weights. Its
  g2p is misaki, a dictionary, so stresses are right. It reads a line again to the same length. **The choice** for every
  radar film since 0.12 [measured].
- **Piper**: small and fast, but it phonemises with espeak-ng (rules), and natives heard wrong stresses; its voice turns
  to mush on long sentences while keeping the right length; and the same line read twice comes out a different length,
  so a published film's voice can never be made again [measured on the course lectures]. Its first repository is
  archived (MIT); it goes on as piper1-gpl under GPL-3.0, and each voice has its own licence [docs].
- **A cloud voice** (a paid text-to-speech service): good voices, but every line leaves the machine, it needs a key
  and an account, and it costs per character. Not used here: the films are made again many times.

## Kokoro from C#: the package KokoroSharp.CPU

KokoroSharp (MIT, on NuGet as **KokoroSharp.CPU**) runs Kokoro from C# on the CPU and carries MisakiSharp, a port of
misaki, the dictionary g2p (graphemes to phonemes) Kokoro was trained with [docs]. The g2p decides where the stress of
a word falls, not the model: an engine that phonemises with espeak-ng keeps espeak's wrong stresses whatever its voice
sounds like [measured: natives heard wrong stresses from Piper with espeak-ng; misaki fixed them]. Version 0.8.4 with
.NET 9 made the radar films [measured].

The program is `files/say/`: a line of text in, a WAV out. Build it into a folder of its own, not in the collection
(the weights come to lie beside it) [measured, .NET SDK 9.0.309, Windows]:

```bash
cp -r files/say ~/say && cd ~/say
dotnet build -c Release -o exe
echo "Hello, this is a lamp." | ./exe/Say --speed 1.15 -o hello.wav     # the first run fetches about 310 MB
./exe/Say --phonemes "the AND gate"                                     # what will be spoken; no weights needed
./exe/Say --list                                                        # the voices there are
```

What it calls, in this order, with the usings `KokoroSharp`, `KokoroSharp.Core` and `KokoroSharp.Processing`
[built, KokoroSharp 0.8.4]:

1. `Directory.SetCurrentDirectory(AppContext.BaseDirectory)`, after making the output path absolute with
   `Path.GetFullPath` (the first trap below says why).
2. `KokoroWavSynthesizer.LoadModel(KModel.float32, null)`: loads the weights, and fetches them the first time.
   `KokoroWavSynthesizer.IsDownloaded(KModel.float32)` says whether that is about to happen.
3. `KokoroVoiceManager.LoadVoicesFromPath(...)`, then the one named "am_michael" out of `KokoroVoiceManager.Voices`.
   `GetVoice` with a name that is not there throws "Sequence contains no matching element" [measured].
4. A `KokoroTTSPipelineConfig`: `Speed` (1.15 here), and `SecondsOfPauseBetweenProperSegments = new
   PauseAfterSegmentStrategy(0.10f, 0.16f, 0.16f, 0.16f, 0.16f, 0.10f)`, shorter pauses after a sentence, as the
   assembly leaves its own room between beats.
5. `synth.Synthesize(text, voice, config)` gives the WAV's bytes, `KokoroWavSynthesizer.SaveAudioToFile(bytes, path)`
   writes them.
6. To see what the g2p will make of a line without reading it: `Tokenizer.Phonemize(text, "en-us", true)`, printed
   with `Console.OutputEncoding = Encoding.UTF8`, or the IPA comes out as question marks.

`files/voice.sh` calls it for every line of a film: `KS=~/say/exe/Say`. Another voice program works there too, when it
takes the text on stdin and `--voice`, `--speed`, `-o file.wav` and `--phonemes "text"`.

The traps [measured]:

- The first run fetches `kokoro.onnx`, about 310 MB (325 million bytes). KokoroSharp looks for it in the **current
  folder** and fetches it there when it is missing: run from another folder, and a second 310 MB copy lands there
  (2026-12-14). Hence step 1: the weights stay beside the exe, and a relative `-o` still means the caller's folder.
- `dotnet clean`, or deleting `bin/`, throws the weights away with the build; the next run fetches them again.
- A program that cleans a temp folder by the files' dates can delete the package's libraries from a build there:
  their dates are the authors' (2021 to 2025), not the day they were copied (a build in a temp folder lost
  KokoroSharp.dll, the voices folder and twenty more files mid-session). Build somewhere that is not cleaned.
- Output: 24000 Hz, mono, 16-bit. The assembly resamples to 48000 stereo when it lays the voice out.
- Parse the speed with `CultureInfo.InvariantCulture`: a machine that writes decimals with a comma reads "1.20" as
  120 otherwise, and the line comes out an hour of whisper (on the lecture rig).
- Check the WAV is there and longer than its header before going on: write the reason to stderr and exit non-zero
  otherwise, so `voice.sh` stops at the line that failed.

## The voice and the speed

- `am_michael`, an American male voice, in every radar film [measured].
- Speed 1.20 for the 0.16 and 0.17 films; **1.15** for the 0.18 film's beats, **0.95** for its opening's title, slower
  and more solemn [measured: lines read again with these speeds give the published files' lengths to the sample].
- Speed 1.00 is about a fifth longer than 1.20: a line of 5.67 s at 1.20 is 6.71 s at 1.00 [measured].
- The same text, voice and speed give the same length to the sample; the samples themselves differ a little between
  runs [measured: the same lines four days apart]. So keep the WAVs of a film that went out, and if a line is read
  again, everything after it may move by a few milliseconds, which the assembly absorbs.

`files/voice.sh`, run in the film's folder, reads every line of `script.txt` into `voice/<id>.wav` at `SPEED` (1.15),
the lines named in `SLOW` at `SLOW_SPEED` (0.95), prints each file's length, and warns about a sentence over 150
characters. `ONLY="02 05"` reads only those lines, so a changed line does not touch the others. `PHONEMES=1` prints what the g2p made of every line and reads nothing.

## Spelled for the ear

Check every line with a name, a number or a letter in it with `--phonemes` before it is read [measured, all below]:

- **Numbers in words.** "0.18" is read "zero point one eight"; write "zero point eighteen". Write "five hundred and
  twenty five", "two point eight inch", "thirty seconds".
- **Names in capitals are spelled out.** "OWLOS" is read letter by letter, "O double-u L O S"; "Owlos" is read as one
  word. Capitals stay in `subs.txt` for the captions.
- **Letters that must be letters**: "A.I.S." is read as three stressed letters; "AIS" runs them together.
- **A lone capital A is the article.** "the A is" is read "the uh is"; write 'A' in single quotes ("the 'A' is"), and
  never end a sentence on a quoted 'A'. Hex and spelled words go with hyphens: "F-A-6-E".
- **Product words**: "WiFi" and "ESP32" read well as they are ("E S P thirty two"); "F-A-6-E" is read letter by
  letter.
- A stress in the wrong place is a g2p matter: it shows in `--phonemes` as the mark before the wrong syllable, and no
  speed or voice changes it. Rewrite the word, or use another word.

## Listening

The agent cannot hear the voice. What it can check: every file exists and has a sane length (about 16
characters a second at speed 1.15, 14.5 to 17.6 [measured on the 0.18 film's 17 beats]), no sentence is too long, the phonemes are right.
Then the maintainer hears the film. A long sentence in a local voice keeps its right length while its sounds turn to
mush [measured with Piper], so the length alone never proves a line is good.

## Pauses inside a line, and one at a time

- Kokoro hardly pauses at a comma or a dash. Where the picture needs a breath ("and then... the map"), say the pieces as
  lines of their own and lay them with the gap you want [measured].
- One synthesizer process at a time: two at once took more memory than the PC had and both came out slower [measured].
