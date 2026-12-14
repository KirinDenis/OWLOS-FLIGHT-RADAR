// KokoroSay: one line of text in, one WAV out.
//
//     echo Hello | KokoroSay --voice am_michael --speed 1.20 -o out.wav
//     KokoroSay --list                      the voices there are
//     KokoroSay --phonemes "the AND gate"   what the g2p decided, no weights needed
//
// Kokoro is a small text-to-speech model that runs on the CPU. KokoroSharp (MIT) runs it from C# and carries
// MisakiSharp, a C# port of misaki, the dictionary g2p (graphemes to phonemes) Kokoro was trained with. The stress of
// a word is decided there, not in the model: a port that phonemises with espeak-ng keeps espeak's wrong stresses.
//
// The weights (kokoro.onnx, about 311 MB) are looked for in the CURRENT folder and fetched there when missing: run
// from another folder and a second copy lands there. So this program moves to its own folder first, and the weights
// live next to the exe. Deleting bin\ or `dotnet clean` throws them away and the next run fetches them again.
//
// Exit code 0 and a WAV on disk (24000 Hz, mono, 16-bit), or a non-zero code and the reason on stderr.
using System;
using System.Globalization;
using System.IO;
using KokoroSharp;
using KokoroSharp.Core;
using KokoroSharp.Processing;

namespace KokoroSay
{
    internal static class Program
    {
        private static int Main(string[] args)
        {
            string outPath = null;
            string voice = "am_michael";
            string modelName = "float32";
            float speed = 1.0f;
            bool list = false;
            string phonemeText = null;

            for (int i = 0; i < args.Length; i++)
            {
                string a = args[i];
                string next = i + 1 < args.Length ? args[i + 1] : null;
                if (a == "-o" || a == "--output")
                {
                    outPath = next;
                    i++;
                }
                else if (a == "--voice")
                {
                    voice = next;
                    i++;
                }
                else if (a == "--model")
                {
                    modelName = next;
                    i++;
                }
                else if (a == "--speed")
                {
                    // InvariantCulture: a machine that writes decimals with a comma reads "1.20" as 120 otherwise
                    speed = float.Parse(next, CultureInfo.InvariantCulture);
                    i++;
                }
                else if (a == "--list")
                {
                    list = true;
                }
                else if (a == "--phonemes")
                {
                    phonemeText = next ?? "";
                    i++;
                }
                else
                {
                    Console.Error.WriteLine("unknown argument: " + a);
                    return 2;
                }
            }

            if (outPath != null)
            {
                outPath = Path.GetFullPath(outPath);   // before the move below, so a relative path means the caller's folder
            }
            Directory.SetCurrentDirectory(AppContext.BaseDirectory);
            KModel model = modelName == "float16" ? KModel.float16 : KModel.float32;
            try
            {
                if (phonemeText != null)
                {
                    Console.OutputEncoding = System.Text.Encoding.UTF8;   // the IPA, not question marks
                    Console.WriteLine(Tokenizer.Phonemize(phonemeText, "en-us", true));
                    return 0;
                }
                if (!KokoroWavSynthesizer.IsDownloaded(model))
                {
                    Console.Error.WriteLine("KokoroSay: fetching the " + model + " weights once, a few hundred megabytes, first run only.");
                }
                KokoroWavSynthesizer synth = KokoroWavSynthesizer.LoadModel(model, null);
                if (list)
                {
                    KokoroVoiceManager.LoadVoicesFromPath(Path.Combine(AppContext.BaseDirectory, "voices"));
                    foreach (KokoroVoice v in KokoroVoiceManager.Voices)
                    {
                        Console.WriteLine(v.Name);
                    }
                    return 0;
                }
                if (outPath == null)
                {
                    Console.Error.WriteLine("KokoroSay: -o <file.wav> is required");
                    return 2;
                }
                string text = Console.In.ReadToEnd();
                if (string.IsNullOrWhiteSpace(text))
                {
                    Console.Error.WriteLine("KokoroSay: nothing on stdin to say");
                    return 2;
                }
                KokoroVoice chosen = KokoroVoiceManager.GetVoice(voice);
                if (chosen == null)
                {
                    Console.Error.WriteLine("KokoroSay: no voice called '" + voice + "'. --list shows them.");
                    return 2;
                }
                KokoroTTSPipelineConfig cfg = new KokoroTTSPipelineConfig();
                cfg.Speed = speed;
                // short pauses after a sentence: the film's assembly leaves its own room between beats
                cfg.SecondsOfPauseBetweenProperSegments = new PauseAfterSegmentStrategy(0.10f, 0.16f, 0.16f, 0.16f, 0.16f, 0.10f);
                byte[] wav = synth.Synthesize(text.Trim(), chosen, cfg);
                KokoroWavSynthesizer.SaveAudioToFile(wav, outPath);
                if (!File.Exists(outPath) || new FileInfo(outPath).Length < 64)
                {
                    Console.Error.WriteLine("KokoroSay: wrote no audio to " + outPath);
                    return 1;
                }
                return 0;
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine("KokoroSay: " + ex.GetType().Name + ": " + ex.Message);
                return 1;
            }
        }
    }
}
