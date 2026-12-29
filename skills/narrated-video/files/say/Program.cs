// Say: a line of text in, a WAV out, with the Kokoro voice on this PC. no microphone, no cloud, no key
//   echo Hello there. | Say --voice am_michael --speed 1.15 -o hello.wav
//   Say --list                       the voices there are
//   Say --phonemes "the AND gate"    what will be spoken, sound by sound, a stress mark before its syllable: when a
//                                    word comes out wrong, look here first, no voice or speed changes it
// the exit code is 0 when the WAV is there, and the reason goes to stderr when it is not
using System;
using System.Globalization;
using System.IO;
using System.Text;
using KokoroSharp;
using KokoroSharp.Core;
using KokoroSharp.Processing;

namespace Say
{
    static class Program
    {
        static int Main(string[] args)
        {
            string output = null;
            string voice = "am_michael";
            string phonemes = null;
            float speed = 1.0f;
            bool list = false;

            for (int i = 0; i < args.Length; i++)
            {
                string value = i + 1 < args.Length ? args[i + 1] : null;
                if (args[i] == "--list")
                {
                    list = true;
                    continue;
                }
                if (value == null)
                {
                    return Fail("what is " + args[i] + "? it needs a value after it");
                }
                i++;
                switch (args[i - 1])
                {
                    case "-o":
                        output = Path.GetFullPath(value);      // before the current folder changes below
                        break;
                    case "--voice":
                        voice = value;
                        break;
                    case "--phonemes":
                        phonemes = value;
                        break;
                    case "--speed":
                        // with a point on every PC: one that writes decimals with a comma would read 1.20 as 120
                        if (!float.TryParse(value, NumberStyles.Float, CultureInfo.InvariantCulture, out speed) || speed <= 0)
                        {
                            return Fail("--speed wants a number like 1.15, not " + value);
                        }
                        break;
                    default:
                        return Fail("unknown: " + args[i - 1]);
                }
            }

            try
            {
                Console.OutputEncoding = Encoding.UTF8;        // or the phonemes come out as question marks
                if (phonemes != null)
                {
                    Console.WriteLine(Tokenizer.Phonemize(phonemes, "en-us", true));
                    return 0;
                }

                // the weights are looked for, and fetched to, the current folder: here, beside the program
                Directory.SetCurrentDirectory(AppContext.BaseDirectory);
                KokoroVoiceManager.LoadVoicesFromPath(Path.Combine(AppContext.BaseDirectory, "voices"));
                if (list)
                {
                    foreach (KokoroVoice one in KokoroVoiceManager.Voices)
                    {
                        Console.WriteLine(one.Name);
                    }
                    return 0;
                }

                if (output == null)
                {
                    return Fail("where to? -o file.wav");
                }
                string text = Console.In.ReadToEnd().Trim();
                if (text.Length == 0)
                {
                    return Fail("nothing to say: the text comes on stdin");
                }

                KokoroVoice chosen = null;
                foreach (KokoroVoice one in KokoroVoiceManager.Voices)
                {
                    if (one.Name == voice)
                    {
                        chosen = one;
                    }
                }
                if (chosen == null)
                {
                    return Fail("no voice " + voice + ", --list shows them");
                }

                if (!KokoroWavSynthesizer.IsDownloaded(KModel.float32))
                {
                    Console.Error.WriteLine("Say: fetching the voice model once, about 310 MB. this takes a while");
                }
                KokoroWavSynthesizer synthesizer = KokoroWavSynthesizer.LoadModel(KModel.float32, null);

                KokoroTTSPipelineConfig config = new KokoroTTSPipelineConfig();
                config.Speed = speed;
                // short pauses after a sentence: the film leaves its own room between the lines
                config.SecondsOfPauseBetweenProperSegments = new PauseAfterSegmentStrategy(0.10f, 0.16f, 0.16f, 0.16f, 0.16f, 0.10f);

                byte[] wav = synthesizer.Synthesize(text, chosen, config);
                KokoroWavSynthesizer.SaveAudioToFile(wav, output);
                if (!File.Exists(output) || new FileInfo(output).Length < 64)
                {
                    return Fail("no sound came out into " + output);
                }
                return 0;
            }
            catch (Exception e)
            {
                return Fail(e.GetType().Name + ": " + e.Message);
            }
        }

        static int Fail(string why)
        {
            Console.Error.WriteLine("Say: " + why);
            return 1;
        }
    }
}
