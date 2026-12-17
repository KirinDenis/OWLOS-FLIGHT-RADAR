// AirlineBake - the airline a plane flies for, by the first three letters of its callsign (issue #14), for the
// panel of the picked plane
//   AirlineBake <airlines.dat> <core folder>
//   AirlineBake --json <core folder> <site/map/airlines.json>
// the second the same table for the site's plane card, made from the airlines.c the first wrote: run it after
// airlines.dat is OpenFlights' airline database: https://github.com/jpatokal/openflights, data/airlines.dat,
// under the Open Database License 1.0. writes airlines.h and airlines.c: the ICAO designators of the airlines it
// marks as flying, sorted for a binary search, and their names in capitals and English letters. none Russian. the table
// is a database made from that one, so it is under the ODbL too, and its header says so. run again on a newer
// airlines.dat; the board needs nothing else, no server is asked
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

static class Program
{
    /* where OpenFlights is out of date for a code in common use: one it marks as not flying (the big cargo
     * airlines), or gives to an airline that is gone or renamed. by hand, 2026-12-02, each the airline that
     * flies under that code now. a code not here is as OpenFlights has it */
    static readonly (string Code, string Name)[] FIXES = {
        ("FDX", "FedEx"),
        ("UPS", "UPS Airlines"),
        ("DHK", "DHL Air"),
        ("BCS", "European Air Transport"),             // DHL's, Leipzig
        ("CLX", "Cargolux"),
        ("BOX", "AeroLogic"),
        ("BEL", "Brussels Airlines"),
        ("TUI", "TUIfly"),                             // OpenFlights: Tuninter
        ("TOM", "TUI Airways"),                        // OpenFlights: Thomsonfly
        ("TVS", "Smartwings"),                         // OpenFlights: Travel Service
        ("RUK", "Ryanair UK"),
        ("TGW", "Scoot"),                              // OpenFlights: Tiger Airways
        ("LAN", "LATAM Chile"),                        // OpenFlights: LAN Airlines
        ("TAM", "LATAM Brasil"),                       // OpenFlights: TAM Brazilian Airlines
    };

    /* nothing Russian in this project: the lines whose country is Russia are left out, and these codes too, the
     * Russian airlines' own, whatever country a line of the file gives them (a second guard for a newer file) */
    static readonly HashSet<string> NOT_TAKEN = new HashSet<string>(StringComparer.Ordinal) {
        "AFL", "SBI", "SDM", "PBD", "UTA", "SVR", "NWS", "KAR", "LLM", "RWZ", "SHU", "TYA", "RLU", "SYL", "ABW", "VDA",
    };

    const int NAME_MAX = 32;                           // bytes: longer names end at a word before it
    const int ROW = 8;                                 // codes and offsets a line of airlines.c

    static int Main(string[] args)
    {
        if (args.Length == 3 && args[0] == "--json") {
            return Json(args[1], args[2]);
        }
        if (args.Length < 2) {
            Console.WriteLine("AirlineBake <airlines.dat> <core folder>");
            return 1;
        }
        string dat = args[0], dir = args[1];
        // a code given twice is taken from its first line: here the airline that kept it (Swiss, not Swissair)
        SortedDictionary<string, string> table = new SortedDictionary<string, string>(StringComparer.Ordinal);
        int rows = 0, flying = 0, russian = 0, script = 0;
        foreach (string line in File.ReadLines(dat, Encoding.UTF8)) {
            List<string?> f = Fields(line);
            if (f.Count < 8) {
                continue;
            }
            rows++;
            string? name = f[1], icao = f[4], country = f[6], active = f[7];
            if (active != "Y" || icao == null || icao.Length != 3 || !icao.All(c => c >= 'A' && c <= 'Z') || string.IsNullOrWhiteSpace(name)) {
                continue;
            }
            flying++;
            if ((country != null && country.StartsWith("Russia", StringComparison.Ordinal)) || NOT_TAKEN.Contains(icao)) {
                russian++;
                continue;
            }
            string? shown = Shown(name);
            if (shown == null) {                       // not in English letters, even with the accents off
                script++;
                continue;
            }
            if (!table.ContainsKey(icao)) {
                table[icao] = shown;
            }
        }
        foreach ((string code, string name) in FIXES) {
            table[code] = Shown(name) ?? throw new InvalidOperationException(name);
        }
        foreach (string code in NOT_TAKEN) {
            if (table.ContainsKey(code)) {
                throw new InvalidOperationException($"{code} is not to be in the table");
            }
        }
        Console.WriteLine($"{rows} airlines, {flying} flying with an ICAO code, {russian} Russian left out, {script} not in English " +
                          $"letters left out, {FIXES.Length} set by hand: {table.Count} in the table");

        string made = "written by tools/AirlineBake, don't edit: AirlineBake airlines.dat core";
        string licence = " * made from OpenFlights' airline database (https://openflights.org/data.php), under the Open Database\r\n" +
                         " * License 1.0 (https://opendatacommons.org/licenses/odbl/1-0/), and so under it too";
        StringBuilder h = new StringBuilder();
        h.Append("/* the airline a plane flies for, by the first three letters of its callsign: ICAO's designator, DLH for\r\n");
        h.Append(" * LUFTHANSA. the names in capitals and English letters, as the screen writes them. ui.c airline_name looks\r\n");
        h.Append(" * one up. no Russian airline is in it.\r\n");
        h.Append($"{licence}.\r\n * {made} */\r\n");
        h.Append("#pragma once\r\n#include <stdint.h>\r\n\r\n");
        h.Append($"#define AIRLINES {table.Count}\r\n");
        h.Append("extern const char     AIRLINE_CODE[AIRLINES][3];   /* sorted, for a binary search; no 0 after each */\r\n");
        h.Append("extern const uint16_t AIRLINE_AT[AIRLINES];        /* where its name starts in AIRLINE_NAMES */\r\n");
        h.Append("extern const char     AIRLINE_NAMES[];             /* each name ended by a 0 */\r\n");

        StringBuilder codes = new StringBuilder(), at = new StringBuilder(), names = new StringBuilder();
        int off = 0, k = 0;
        foreach ((string code, string name) in table) {
            codes.Append(k % ROW == 0 ? "    " : " ").Append($"{{'{code[0]}','{code[1]}','{code[2]}'}},");
            at.Append(k % ROW == 0 ? "    " : " ").Append(off).Append(',');
            if (k % ROW == ROW - 1) {
                codes.Append("\r\n");
                at.Append("\r\n");
            }
            names.Append($"    \"{Escape(name)}\\0\"   /* {code} */\r\n");
            off += Encoding.UTF8.GetByteCount(name) + 1;
            if (off > ushort.MaxValue) {
                throw new InvalidOperationException("the names no longer fit 16-bit offsets");
            }
            k++;
        }
        if (k % ROW != 0) {
            codes.Append("\r\n");
            at.Append("\r\n");
        }
        StringBuilder c = new StringBuilder();
        c.Append($"/* the airlines by ICAO's designators, see airlines.h.\r\n{licence}.\r\n * {made} */\r\n");
        c.Append("#include \"airlines.h\"\r\n\r\n");
        c.Append("const char AIRLINE_CODE[AIRLINES][3] = {\r\n").Append(codes).Append("};\r\n\r\n");
        c.Append("const uint16_t AIRLINE_AT[AIRLINES] = {\r\n").Append(at).Append("};\r\n\r\n");
        c.Append("const char AIRLINE_NAMES[] =\r\n").Append(names).Append("    ;\r\n");

        File.WriteAllText(Path.Combine(dir, "airlines.h"), h.ToString(), new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(dir, "airlines.c"), c.ToString(), new UTF8Encoding(false));
        Console.WriteLine($"wrote airlines.h and airlines.c, {off} bytes of names");
        return 0;
    }

    // a line of airlines.dat: fields by commas, a quoted one may hold commas and \" or "", \N is none
    static List<string?> Fields(string line)
    {
        List<string?> f = new List<string?>();
        int i = 0;
        while (i <= line.Length) {
            if (i < line.Length && line[i] == '"') {
                StringBuilder s = new StringBuilder();
                i++;
                while (i < line.Length) {
                    if (line[i] == '\\' && i + 1 < line.Length && line[i + 1] == '"') {
                        s.Append('"');
                        i += 2;
                    } else if (line[i] == '"' && i + 1 < line.Length && line[i + 1] == '"') {
                        s.Append('"');
                        i += 2;
                    } else if (line[i] == '"') {
                        i++;
                        break;
                    } else {
                        s.Append(line[i++]);
                    }
                }
                f.Add(s.ToString());
                while (i < line.Length && line[i] != ',') {
                    i++;
                }
            } else {
                int e = line.IndexOf(',', i);
                if (e < 0) {
                    e = line.Length;
                }
                string v = line.Substring(i, e - i);
                f.Add(v == "\\N" ? null : v);
                i = e;
            }
            i++;                                       // past the comma
        }
        return f;
    }

    // the name as the panel writes it: capitals, one space between words, English letters only (the owner's word,
    // 2026-12-02): accents taken off and the other letters written out, AEROMEXICO, WIDEROE. a name with anything
    // else in it is left out. at most NAME_MAX bytes, ended at a word. null: not one to show
    static string? Shown(string name)
    {
        string s = English(string.Join(' ', name.Split(' ', StringSplitOptions.RemoveEmptyEntries)).ToUpperInvariant());
        if (s.Length == 0 || s.Any(ch => ch < ' ' || ch > '~' || ch == '"' || ch == '\\')) {
            return null;
        }
        while (Encoding.UTF8.GetByteCount(s) > NAME_MAX) {
            int sp = s.LastIndexOf(' ');
            if (sp <= 0) {
                return null;
            }
            s = s.Substring(0, sp).TrimEnd(' ', '-', ',', '/', '(');
        }
        return s;
    }

    // capitals in English letters: an accent or a stroke comes off its letter (an E with an acute is E, an O with a
    // stroke is O: WIDEROE, as that airline writes itself), and the joined letters are written out (AE, OE, SS). this
    // file stays in English letters too: those are written by their code points
    static string English(string s)
    {
        StringBuilder b = new StringBuilder();
        foreach (char ch in s.Normalize(NormalizationForm.FormD)) {
            if (CharUnicodeInfo.GetUnicodeCategory(ch) == UnicodeCategory.NonSpacingMark) {
                continue;
            }
            switch (ch) {
            case '\u00C6': b.Append("AE"); break;     // AE as one letter
            case '\u00D8': b.Append('O'); break;      // O with a stroke
            case '\u0152': b.Append("OE"); break;     // OE as one letter
            case '\u00DF': b.Append("SS"); break;     // sharp s
            case '\u00DE': b.Append("TH"); break;     // thorn
            case '\u00D0': b.Append('D'); break;      // eth
            case '\u0110': b.Append('D'); break;      // D with a stroke
            case '\u0141': b.Append('L'); break;      // L with a stroke
            case '\u0126': b.Append('H'); break;      // H with a stroke
            case '\u0166': b.Append('T'); break;      // T with a stroke
            case '\u0131': b.Append('I'); break;      // dotless i
            default: b.Append(ch); break;
            }
        }
        return b.ToString();
    }

    // a C string's inside: ASCII as it is, any other byte in octal, so the source stays ASCII
    /* the site's copy of the table: airlines.c read back, each name with its code (the comment after it), the
     * escapes Escape wrote undone. the licence goes with it, as a field: JSON has no comments */
    static int Json(string dir, string output)
    {
        Regex line = new Regex(@"^\s*""(.*)\\0""\s*/\* ([A-Z0-9]{3}) \*/\s*$");
        SortedDictionary<string, string> table = new SortedDictionary<string, string>(StringComparer.Ordinal);
        foreach (string text in File.ReadLines(Path.Combine(dir, "airlines.c"), Encoding.UTF8)) {
            Match m = line.Match(text);
            if (m.Success) {
                table[m.Groups[2].Value] = Unescape(m.Groups[1].Value);
            }
        }
        if (table.Count == 0) {
            Console.WriteLine("no airlines in airlines.c");
            return 1;
        }
        Dictionary<string, object> json = new Dictionary<string, object> {
            ["licence"] = "Made from OpenFlights' airline database (https://openflights.org/data.php) under the Open Database License 1.0 " +
                "(https://opendatacommons.org/licenses/odbl/1-0/), and so under it too. Written by tools/AirlineBake --json from core/airlines.c.",
            ["airlines"] = table,
        };
        File.WriteAllText(output, JsonSerializer.Serialize(json) + "\n", new UTF8Encoding(false));
        Console.WriteLine($"wrote {output}, {table.Count} airlines");
        return 0;
    }

    // a C string as Escape wrote it: \ooo is a byte in octal, all else as it stands
    static string Unescape(string s)
    {
        List<byte> bytes = new List<byte>();
        for (int i = 0; i < s.Length; i++) {
            if (s[i] == '\\' && i + 3 < s.Length) {
                bytes.Add(Convert.ToByte(s.Substring(i + 1, 3), 8));
                i += 3;
            } else {
                bytes.Add((byte)s[i]);
            }
        }
        return Encoding.UTF8.GetString(bytes.ToArray());
    }

    static string Escape(string s)
    {
        StringBuilder b = new StringBuilder();
        foreach (byte x in Encoding.UTF8.GetBytes(s)) {
            if (x >= 0x20 && x < 0x7F && x != '"' && x != '\\' && x != '?') {
                b.Append((char)x);
            } else {
                b.Append('\\').Append(Convert.ToString(x, 8).PadLeft(3, '0'));
            }
        }
        return b.ToString();
    }
}
