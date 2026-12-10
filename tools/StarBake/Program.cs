// StarBake - the stars of the desk's SKY (core/ui_dome.c): where the bright ones stand, how bright and what colour
// they are, the constellations' figures and names
//   StarBake <hyg_v44.csv> <core folder>
//   StarBake <hyg_v44.csv> check                  (the sums against a worked example, nothing written)
// hyg_v44.csv is the HYG database 4.4 by David Nash, unpacked from data/hyg/CURRENT/hyg_v44.csv.gz of
// https://codeberg.org/astronexus/hyg, under the Creative Commons Attribution-ShareAlike 4.0 licence. taken from it:
// the place, the own motion, the magnitude, the B-V colour, the letter and the constellation of each star as bright as
// FAINTEST, and of the fainter ones the figures below go through. the tables are made from it, so they are under that
// licence too, and their headers say so. the figures are this project's own, strung from the stars' letters
// writes stars.h and stars.c. the places are the mean equator and equinox of EPOCH: the sky's axis turns a degree
// in 72 years, so for a dozen years either way they are right to a sixth of a degree, a third of a pixel there
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;

static class Program
{
    const double EPOCH = 2030.0;
    const double FAINTEST = 4.0;
    const double ONE_DOT = 4.0 / 60.0;                 // degrees: nearer than this two stars are one dot, their light together

    static readonly string[] GREEK = {
        "Alp", "Bet", "Gam", "Del", "Eps", "Zet", "Eta", "The", "Iot", "Kap", "Lam", "Mu", "Nu", "Xi", "Omi", "Pi",
        "Rho", "Sig", "Tau", "Ups", "Phi", "Chi", "Psi", "Ome",
    };
    static readonly string[] GREEK_NAME = {
        "ALPHA", "BETA", "GAMMA", "DELTA", "EPSILON", "ZETA", "ETA", "THETA", "IOTA", "KAPPA", "LAMBDA", "MU", "NU", "XI",
        "OMICRON", "PI", "RHO", "SIGMA", "TAU", "UPSILON", "PHI", "CHI", "PSI", "OMEGA",
    };

    /* the constellations: the catalogue's three letters, the name, how soon its name is written on the dome (1 the
     * ones most people know, 2, 3 the rest, 0 never: too small or too faint a figure), and its figure. a figure is
     * lines through stars named by their letter there (the brightest of it where a letter has several: Pi3 is that
     * one) or their Flamsteed number; "Bet:Tau" is a star of a neighbour */
    sealed record Con(string Id, string Name, int Rank, string Figure);
    static readonly Con[] CONS = {
        new Con("And", "ANDROMEDA", 2, "Alp Del Bet Gam, Bet Mu Nu"),
        new Con("Ant", "ANTLIA", 0, ""),
        new Con("Aps", "APUS", 0, ""),
        new Con("Aqr", "AQUARIUS", 2, "Eps Mu Bet Alp Gam Zet Eta, Alp The Lam Tau2 Del, Lam Phi Psi1 98"),
        new Con("Aql", "AQUILA", 1, "Gam Alp Bet, Alp Del Lam, Zet Del Eta The"),
        new Con("Ara", "ARA", 3, "The Alp Bet Gam Del Eta Zet Eps Alp"),
        new Con("Ari", "ARIES", 2, "Gam Bet Alp 41"),
        new Con("Aur", "AURIGA", 1, "Alp Bet The Bet:Tau Iot Eta Eps Alp"),
        new Con("Boo", "BOOTES", 1, "Alp Eps Del Bet Gam Rho Alp, Alp Eta, Alp Zet"),
        new Con("Cae", "CAELUM", 0, ""),
        new Con("Cam", "CAMELOPARDALIS", 0, ""),
        new Con("Cnc", "CANCER", 3, "Alp Del Gam Iot, Del Bet"),
        new Con("CVn", "CANES VENATICI", 0, "Alp Bet"),
        new Con("CMa", "CANIS MAJOR", 1, "Bet Alp Omi2 Del Eta, Del Eps, Alp Iot Gam Alp"),
        new Con("CMi", "CANIS MINOR", 3, "Alp Bet"),
        new Con("Cap", "CAPRICORNUS", 2, "Alp Bet Psi Ome Zet Eps Del Gam Iot The Alp"),
        new Con("Car", "CARINA", 2, "Alp Bet Ome The Ups Iot Eps Chi"),
        new Con("Cas", "CASSIOPEIA", 1, "Eps Del Gam Alp Bet"),
        new Con("Cen", "CENTAURUS", 1, "Alp Bet Eps Gam Del Pi, Eps Zet Nu The, Zet Eta Kap"),
        new Con("Cep", "CEPHEUS", 2, "Alp Bet Gam Iot Zet Alp, Bet Iot"),
        new Con("Cet", "CETUS", 2, "Alp Gam Del Omi Zet The Eta Bet Tau Zet, Gam Xi2 Mu Lam Alp"),
        new Con("Cha", "CHAMAELEON", 0, ""),
        new Con("Cir", "CIRCINUS", 0, "Bet Alp Gam"),
        new Con("Col", "COLUMBA", 3, "Eps Alp Bet Eta, Bet Gam Del"),
        new Con("Com", "COMA BERENICES", 0, "Alp Bet Gam"),
        new Con("CrA", "CORONA AUSTRALIS", 0, "Gam Alp Bet Del"),
        new Con("CrB", "CORONA BOREALIS", 3, "The Bet Alp Gam Del Eps Iot"),
        new Con("Crv", "CORVUS", 3, "Alp Eps Gam Del Bet Eps"),
        new Con("Crt", "CRATER", 0, "Alp Bet Gam Del Alp"),
        new Con("Cru", "CRUX", 1, "Alp Gam, Bet Del"),
        new Con("Cyg", "CYGNUS", 1, "Alp Gam Eta Bet, Eps Gam Del Iot Kap, Eps Zet"),
        new Con("Del", "DELPHINUS", 3, "Eps Bet Alp Gam Del Bet"),
        new Con("Dor", "DORADO", 0, "Gam Alp Bet Del"),
        new Con("Dra", "DRACO", 2, "Lam Kap Alp Iot The Eta Zet Chi Eps Del Xi Nu Bet Gam Xi"),
        new Con("Equ", "EQUULEUS", 0, ""),
        new Con("Eri", "ERIDANUS", 2, "Bet Ome Mu Nu Omi1 Gam Pi Del Eps Eta Tau1 Tau3 Tau4 Tau5 Tau6 Tau8 Tau9 Ups1 Ups2 43 Ups4 The Iot Kap Phi Chi Alp"),
        new Con("For", "FORNAX", 0, "Alp Bet"),
        new Con("Gem", "GEMINI", 1, "Alp Tau Eps Mu Eta, Eps Nu, Bet Ups Del Zet Gam, Del Lam Xi, Tau Ups"),
        new Con("Gru", "GRUS", 2, "Gam Del Bet Eps Zet, Del Alp"),
        new Con("Her", "HERCULES", 2, "Pi Eta Zet Eps Pi, Zet Bet Gam, Eps Del Alp, Pi The Iot, Eta Sig Tau Phi"),
        new Con("Hor", "HOROLOGIUM", 0, ""),
        new Con("Hya", "HYDRA", 2, "Zet Eps Del Sig Eta Zet The Iot Alp Ups1 Lam Mu Nu Xi Bet Gam Pi"),
        new Con("Hyi", "HYDRUS", 3, "Alp Bet Gam Alp"),
        new Con("Ind", "INDUS", 0, ""),
        new Con("Lac", "LACERTA", 0, "Bet Alp 4 5 6 1"),
        new Con("Leo", "LEO", 1, "Alp Eta Gam Zet Mu Eps, Gam Del Bet The Alp, Del The"),
        new Con("LMi", "LEO MINOR", 0, ""),
        new Con("Lep", "LEPUS", 3, "Alp Bet Eps Mu Alp, Alp Zet Eta, Bet Gam Del"),
        new Con("Lib", "LIBRA", 2, "Sig Alp Bet Gam"),
        new Con("Lup", "LUPUS", 3, "Zet Alp Bet Del Gam Eta"),
        new Con("Lyn", "LYNX", 0, "Alp 38 31 21 15 2"),
        new Con("Lyr", "LYRA", 1, "Alp Zet Bet Gam Del Zet"),
        new Con("Men", "MENSA", 0, ""),
        new Con("Mic", "MICROSCOPIUM", 0, ""),
        new Con("Mon", "MONOCEROS", 0, "Gam Bet Del Zet"),
        new Con("Mus", "MUSCA", 3, "Alp Bet Del Gam Alp, Alp Eps Lam"),
        new Con("Nor", "NORMA", 0, ""),
        new Con("Oct", "OCTANS", 0, "Nu Bet Del Nu"),
        new Con("Oph", "OPHIUCHUS", 2, "Alp Kap Del Eps Zet Eta Bet Alp, Eta The"),
        new Con("Ori", "ORION", 1, "Alp Zet Kap Bet Del Gam Alp, Zet Eps Del, Alp Lam Gam, Gam Pi3, Pi1 Pi2 Pi3 Pi4 Pi5 Pi6, Alp Mu Xi Nu"),
        new Con("Pav", "PAVO", 2, "Alp Bet Eps Zet Eta Pi Xi Lam Del Bet"),
        new Con("Peg", "PEGASUS", 1, "Alp:And Bet Alp Gam Alp:And, Alp Zet The Eps, Bet Eta Pi2, Bet Mu Lam Iot Kap"),
        new Con("Per", "PERSEUS", 1, "Eta Gam Alp Del Eps Xi Zet Omi, Alp Kap Bet Rho"),
        new Con("Phe", "PHOENIX", 2, "Eps Alp Bet Eps, Bet Gam Del Zet Bet"),
        new Con("Pic", "PICTOR", 0, "Alp Gam Bet"),
        new Con("Psc", "PISCES", 2, "Gam Kap Lam Iot The Gam, Iot Ome Del Eps Mu Nu Alp Omi Eta Phi Ups Tau Phi"),
        new Con("PsA", "PISCIS AUSTRINUS", 0, "Alp Eps Mu Iot Bet Gam Del Alp"),
        new Con("Pup", "PUPPIS", 2, "Rho Xi Pi Nu Tau Sig Zet Rho"),
        new Con("Pyx", "PYXIS", 0, "Bet Alp Gam"),
        new Con("Ret", "RETICULUM", 0, "Alp Bet Del Eps Alp"),
        new Con("Sge", "SAGITTA", 0, "Gam Del Alp, Del Bet"),
        new Con("Sgr", "SAGITTARIUS", 1, "Eps Gam Del Eps Zet Tau Sig Phi Zet, Del Lam Phi Del, Lam Mu"),
        new Con("Sco", "SCORPIUS", 1, "Bet Del Pi Rho, Del Sig Alp Tau Eps Mu Zet Eta The Iot Kap Lam Ups"),
        new Con("Scl", "SCULPTOR", 0, "Alp Del Gam Bet"),
        new Con("Sct", "SCUTUM", 0, "Bet Alp Gam"),
        new Con("Ser", "SERPENS", 3, "Iot Kap Gam Bet Iot, Bet Del Alp Eps Mu, Xi Eta The"),
        new Con("Sex", "SEXTANS", 0, ""),
        new Con("Tau", "TAURUS", 1, "Zet Alp The Gam Del Eps Bet, Gam Lam Xi Omi"),
        new Con("Tel", "TELESCOPIUM", 0, "Eps Alp Zet"),
        new Con("Tri", "TRIANGULUM", 3, "Alp Bet Gam Alp"),
        new Con("TrA", "TRIANGULUM AUSTRALE", 0, "Alp Bet Gam Alp"),
        new Con("Tuc", "TUCANA", 3, "Alp Gam Bet Zet"),
        new Con("UMa", "URSA MAJOR", 1, "Eta Zet Eps Del Gam Bet Alp Del, Gam Chi Psi Mu Lam, Chi Nu Xi, Bet Ups The Iot, The Kap, Alp 23 Omi Ups"),
        new Con("UMi", "URSA MINOR", 1, "Alp Del Eps Zet Bet Gam Eta Zet"),
        new Con("Vel", "VELA", 2, "Gam Del Kap Phi Mu Psi Lam Gam"),
        new Con("Vir", "VIRGO", 1, "Nu Bet Eta Gam The Alp, Gam Del Eps, Del Zet Alp, Zet Tau 109, Alp Iot Mu"),
        new Con("Vol", "VOLANS", 0, "Alp Bet Eps Alp, Eps Del Gam Zet Eps"),
        new Con("Vul", "VULPECULA", 0, ""),
    };

    /* the stars' own names, as the International Astronomical Union keeps them */
    static readonly string[] NAMES = {
        "Alp And ALPHERATZ", "Bet And MIRACH", "Gam And ALMACH", "Alp Aql ALTAIR", "Gam Aql TARAZED", "Bet Aqr SADALSUUD",
        "Alp Aqr SADALMELIK", "Alp Ari HAMAL", "Bet Ari SHERATAN", "Alp Aur CAPELLA", "Bet Aur MENKALINAN",
        "Alp Boo ARCTURUS", "Eps Boo IZAR", "Eta Boo MUPHRID", "Alp CMa SIRIUS", "Bet CMa MIRZAM", "Eps CMa ADHARA",
        "Del CMa WEZEN", "Eta CMa ALUDRA", "Alp CMi PROCYON", "Bet CMi GOMEISA", "Alp CVn COR CAROLI",
        "Del Cap DENEB ALGEDI", "Alp Cap ALGEDI", "Bet Cap DABIH", "Alp Car CANOPUS", "Bet Car MIAPLACIDUS",
        "Eps Car AVIOR", "Iot Car ASPIDISKE", "Alp Cas SCHEDAR", "Bet Cas CAPH", "Del Cas RUCHBAH", "Eps Cas SEGIN",
        "Alp Cen RIGIL KENTAURUS", "Bet Cen HADAR", "The Cen MENKENT", "Alp Cep ALDERAMIN", "Gam Cep ERRAI",
        "Bet Cep ALFIRK", "Alp Cet MENKAR", "Bet Cet DIPHDA", "Omi Cet MIRA", "Alp Col PHACT", "Bet Col WAZN",
        "Alp CrB ALPHECCA", "Gam Crv GIENAH", "Del Crv ALGORAB", "Bet Crv KRAZ", "Alp Crv ALCHIBA", "Alp Cru ACRUX",
        "Bet Cru MIMOSA", "Gam Cru GACRUX", "Del Cru IMAI", "Alp Cyg DENEB", "Bet Cyg ALBIREO", "Gam Cyg SADR",
        "Eps Cyg ALJANAH", "Del Cyg FAWARIS", "Alp Del SUALOCIN", "Bet Del ROTANEV", "Alp Dra THUBAN", "Gam Dra ELTANIN",
        "Bet Dra RASTABAN", "Eta Dra ATHEBYNE", "Iot Dra EDASICH", "Del Dra ALTAIS", "Alp Eri ACHERNAR",
        "Bet Eri CURSA", "Gam Eri ZAURAK", "The Eri ACAMAR", "Eps Eri RAN", "Alp Gem CASTOR", "Bet Gem POLLUX",
        "Gam Gem ALHENA", "Eps Gem MEBSUTA", "Mu Gem TEJAT", "Eta Gem PROPUS", "Del Gem WASAT", "Zet Gem MEKBUDA",
        "Alp Gru ALNAIR", "Bet Gru TIAKI", "Gam Gru ALDHANAB", "Alp Her RASALGETHI", "Bet Her KORNEPHOROS",
        "Del Her SARIN", "Alp Hya ALPHARD", "Alp Leo REGULUS", "Bet Leo DENEBOLA", "Gam Leo ALGIEBA", "Del Leo ZOSMA",
        "The Leo CHERTAN", "Zet Leo ADHAFERA", "Eps Leo ALGENUBI", "Mu Leo RASALAS", "Alp Lep ARNEB", "Bet Lep NIHAL",
        "Alp Lib ZUBENELGENUBI", "Bet Lib ZUBENESCHAMALI", "Sig Lib BRACHIUM", "Alp Lyr VEGA", "Bet Lyr SHELIAK",
        "Gam Lyr SULAFAT", "Alp Oph RASALHAGUE", "Bet Oph CEBALRAI", "Eta Oph SABIK", "Del Oph YED PRIOR",
        "Eps Oph YED POSTERIOR", "Alp Ori BETELGEUSE", "Bet Ori RIGEL", "Gam Ori BELLATRIX", "Del Ori MINTAKA",
        "Eps Ori ALNILAM", "Zet Ori ALNITAK", "Kap Ori SAIPH", "Lam Ori MEISSA", "Iot Ori HATYSA", "Alp Pav PEACOCK",
        "Alp Peg MARKAB", "Bet Peg SCHEAT", "Gam Peg ALGENIB", "Eps Peg ENIF", "Zet Peg HOMAM", "Eta Peg MATAR",
        "Alp Per MIRFAK", "Bet Per ALGOL", "Alp Phe ANKAA", "Alp PsA FOMALHAUT", "Eta Psc ALPHERG", "Alp Psc ALRESCHA",
        "Zet Pup NAOS", "Pi Pup AHADI", "Rho Pup TUREIS", "Eps Sgr KAUS AUSTRALIS", "Del Sgr KAUS MEDIA",
        "Lam Sgr KAUS BOREALIS", "Sig Sgr NUNKI", "Zet Sgr ASCELLA", "Gam Sgr ALNASL", "Pi Sgr ALBALDAH",
        "Alp Sco ANTARES", "Bet Sco ACRAB", "Del Sco DSCHUBBA", "Lam Sco SHAULA", "Ups Sco LESATH", "The Sco SARGAS",
        "Eps Sco LARAWAG", "Sig Sco ALNIYAT", "Tau Sco PAIKAUHALE", "Pi Sco FANG", "Alp Ser UNUKALHAI",
        "Alp Tau ALDEBARAN", "Bet Tau ELNATH", "Eta Tau ALCYONE", "Eps Tau AIN", "Zet Tau TIANGUAN",
        "Gam Tau PRIMA HYADUM", "Alp TrA ATRIA", "Alp Tri MOTHALLAH", "Alp UMa DUBHE", "Bet UMa MERAK", "Gam UMa PHECDA",
        "Del UMa MEGREZ", "Eps UMa ALIOTH", "Zet UMa MIZAR", "Eta UMa ALKAID", "Iot UMa TALITHA",
        "Lam UMa TANIA BOREALIS", "Mu UMa TANIA AUSTRALIS", "Nu UMa ALULA BOREALIS", "Alp UMi POLARIS", "Bet UMi KOCHAB",
        "Gam UMi PHERKAD", "Lam Vel SUHAIL", "Kap Vel MARKEB", "Del Vel ALSEPHINA", "Alp Vir SPICA", "Gam Vir PORRIMA",
        "Bet Vir ZAVIJAVA", "Eps Vir VINDEMIATRIX", "Zet Vir HEZE", "Eta Vir ZANIAH", "Del Vir MINELAUVA",
    };

    const double MAG_MAX = 6.3;                        // what mag20 holds: such a star is a figure's corner, never a dot (Mira, most months)

    /* a name written where the middle of its figure is not: Serpens is two pieces, Ophiuchus between them */
    static readonly Dictionary<string, string> LABEL_AT = new Dictionary<string, string> { { "Ser", "Alp" } };

    sealed class Star
    {
        public int Id;                                 // its number in the catalogue
        public bool Hip;                               // measured by Hipparcos
        public double Swing;                           // a variable's faintest, 0: none said
        public string Con = "";
        public int Greek = -1;                         // into GREEK, -1 none
        public int Sup;                                // the letter's number, 0 none
        public int Flam;                               // Flamsteed's, 0 none
        public double Mag;
        public double Bv;
        public double[] V = new double[3];             // its way from the earth at EPOCH, a unit vector
        public bool InFigure;
        public int Index = -1;
        public string Name = "";
    }

    static int Main(string[] args)
    {
        if (args.Length < 2) {
            Console.WriteLine("StarBake <hyg_v44.csv> <core folder | check>");
            return 1;
        }
        if (args[1] == "check") {
            return Check(args[0]);
        }
        List<Star> all = Read(args[0], EPOCH);
        List<Star> sky = OneDots(all);
        int bad = 0;
        List<List<(Star A, Star B)>> lines = new List<List<(Star A, Star B)>>();
        foreach (Con c in CONS) {
            List<(Star A, Star B)> own = new List<(Star A, Star B)>();
            foreach (string run in c.Figure.Split(',', StringSplitOptions.RemoveEmptyEntries)) {
                Star? was = null;
                foreach (string word in run.Split(' ', StringSplitOptions.RemoveEmptyEntries)) {
                    Star? s = Find(sky, word, c.Id);
                    if (s == null) {
                        Console.WriteLine($"no star {word} in {c.Id}");
                        bad++;
                        continue;
                    }
                    s.InFigure = true;
                    if (was != null) {
                        double far = Apart(was.V, s.V);
                        if (far > 30.0) {
                            Console.WriteLine($"{c.Id}: {word} is {far:F0} degrees from the star before it");
                            bad++;
                        }
                        own.Add((was, s));
                    }
                    was = s;
                }
            }
            lines.Add(own);
        }
        foreach (string n in NAMES) {
            string[] w = n.Split(' ', 3);
            Star? s = Find(sky, w[0], w[1]);
            if (s == null) {
                Console.WriteLine($"no star for the name {n}");
                bad++;
                continue;
            }
            s.Name = w[2];
        }
        if (bad > 0) {
            return 1;
        }
        List<Star> kept = sky.Where(s => s.InFigure || s.Mag <= FAINTEST + 1e-9).OrderBy(s => s.Mag).ThenBy(s => s.Id).ToList();
        for (int i = 0; i < kept.Count; i++) {
            kept[i].Index = i;
            kept[i].Mag = Math.Min(kept[i].Mag, MAG_MAX);
            if (kept[i].Mag <= FAINTEST && kept[i].Swing > 6.0) {
                Console.WriteLine($"star {kept[i].Id}, magnitude {kept[i].Mag:F2}: no eye sees it at its faintest, {kept[i].Swing:F1}");
                bad++;
            }
            if (!CONS.Any(c => c.Id == kept[i].Con)) {
                Console.WriteLine($"star {kept[i].Id}, magnitude {kept[i].Mag:F2}: no constellation");
                bad++;
            }
        }
        if (bad > 0) {
            return 1;
        }
        Write(args[1], kept, lines);
        return 0;
    }

    /* --- the catalogue --- */

    static List<string> Fields(string line)            // a line of comma separated values, some in quotes
    {
        List<string> f = new List<string>();
        StringBuilder one = new StringBuilder();
        bool quoted = false;
        foreach (char ch in line) {
            if (ch == '"') {
                quoted = !quoted;
            } else if (ch == ',' && !quoted) {
                f.Add(one.ToString());
                one.Clear();
            } else {
                one.Append(ch);
            }
        }
        f.Add(one.ToString());
        return f;
    }

    static double Num(string s)
    {
        return s == "" ? 0.0 : double.Parse(s, NumberStyles.Float, CultureInfo.InvariantCulture);
    }

    static List<Star> Read(string path, double year)
    {
        List<Star> all = new List<Star>();
        Dictionary<string, int> col = new Dictionary<string, int>();
        foreach (string line in File.ReadLines(path, Encoding.UTF8)) {
            List<string> f = Fields(line);
            if (col.Count == 0) {
                for (int i = 0; i < f.Count; i++) {
                    col[f[i]] = i;
                }
                continue;
            }
            double mag = Num(f[col["mag"]]);
            if (f[col["id"]] == "0" || mag > 7.0 && f[col["bayer"]] == "") {
                continue;                              // the sun; the hundred thousand no eye sees
            }
            Star s = new Star();
            s.Id = int.Parse(f[col["id"]], CultureInfo.InvariantCulture);
            s.Hip = f[col["hip"]] != "";
            s.Flam = (int)Num(f[col["flam"]]);
            string[] letter = f[col["bayer"]].Split('-');   // Alp, Pi-3
            s.Greek = Array.IndexOf(GREEK, letter[0]);
            s.Sup = letter.Length > 1 ? (int)Num(letter[1]) : 0;
            s.Con = f[col["con"]];
            s.Mag = mag;
            s.Bv = Num(f[col["ci"]]);
            s.Swing = Num(f[col["var_min"]]);
            s.V = Place(15.0 * Num(f[col["ra"]]), Num(f[col["dec"]]), Num(f[col["pmra"]]) / 1000.0, Num(f[col["pmdec"]]) / 1000.0, year);
            all.Add(s);
        }
        return all;
    }

    /* --- where a star stands at the mean equator and equinox of a year: its own motion, then the axis's turn since
     * 2000 (IAU 1976: Meeus, Astronomical Algorithms, chapter 21). degrees, the motions seconds of arc a year, the
     * first along the sky, not in right ascension --- */

    static double[] Place(double ra, double dec, double pmRa, double pmDec, double year)
    {
        const double D2R = Math.PI / 180.0;
        double n = year - 2000.0;
        double a = (ra + pmRa * n / 3600.0 / Math.Cos(dec * D2R)) * D2R;
        double d = (dec + pmDec * n / 3600.0) * D2R;
        double t = n / 100.0;
        double zeta = (2306.2181 * t + 0.30188 * t * t + 0.017998 * t * t * t) / 3600.0 * D2R;
        double z = (2306.2181 * t + 1.09468 * t * t + 0.018203 * t * t * t) / 3600.0 * D2R;
        double th = (2004.3109 * t - 0.42665 * t * t - 0.041833 * t * t * t) / 3600.0 * D2R;
        double A = Math.Cos(d) * Math.Sin(a + zeta);
        double B = Math.Cos(th) * Math.Cos(d) * Math.Cos(a + zeta) - Math.Sin(th) * Math.Sin(d);
        double C = Math.Sin(th) * Math.Cos(d) * Math.Cos(a + zeta) + Math.Cos(th) * Math.Sin(d);
        double a1 = Math.Atan2(A, B) + z;
        double r = Math.Sqrt(A * A + B * B);
        return new double[] { r * Math.Cos(a1), r * Math.Sin(a1), C };
    }

    static double Apart(double[] a, double[] b)
    {
        double dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        return Math.Acos(Math.Clamp(dot, -1.0, 1.0)) * 180.0 / Math.PI;
    }

    /* a star and those beside it that are one dot with it there: the brightest, with the light of them all. a star
     * Hipparcos measured has the light of a companion it did not measure by itself in it already */
    static List<Star> OneDots(List<Star> all)
    {
        List<Star> outp = new List<Star>();
        HashSet<Star> gone = new HashSet<Star>();
        List<Star> order = all.OrderBy(s => s.Mag).ThenBy(s => s.Id).ToList();
        for (int i = 0; i < order.Count; i++) {
            Star s = order[i];
            if (gone.Contains(s)) {
                continue;
            }
            double light = Math.Pow(10.0, -0.4 * s.Mag);
            for (int j = i + 1; j < order.Count; j++) {
                Star o = order[j];
                if (!gone.Contains(o) && Math.Abs(o.V[2] - s.V[2]) < 0.002 && Apart(s.V, o.V) < ONE_DOT) {
                    light += o.Hip || !s.Hip ? Math.Pow(10.0, -0.4 * o.Mag) : 0.0;
                    gone.Add(o);
                }
            }
            s.Mag = -2.5 * Math.Log10(light);
            outp.Add(s);
        }
        return outp;
    }

    /* "Alp", "Pi3", "41", "Bet:Tau" in a constellation: the brightest where several are called so */
    static Star? Find(List<Star> sky, string word, string con)
    {
        string[] w = word.Split(':');
        string at = w.Length > 1 ? w[1] : con, id = w[0];
        if (char.IsDigit(id[0])) {
            int flam = int.Parse(id, CultureInfo.InvariantCulture);
            return sky.Where(s => s.Con == at && s.Flam == flam).OrderBy(s => s.Mag).FirstOrDefault();
        }
        int sup = char.IsDigit(id[id.Length - 1]) ? id[id.Length - 1] - '0' : 0;
        int greek = Array.IndexOf(GREEK, sup > 0 ? id.Substring(0, id.Length - 1) : id);
        return sky.Where(s => s.Con == at && s.Greek == greek && greek >= 0 && (sup == 0 || s.Sup == sup)).OrderBy(s => s.Mag).FirstOrDefault();
    }

    /* the colour an eye sees, from B-V: 0 blue white, 1 white, 2 yellow, 3 orange, 4 red */
    static int Hue(double bv)
    {
        return bv < -0.02 ? 0 : bv < 0.40 ? 1 : bv < 0.90 ? 2 : bv < 1.45 ? 3 : 4;
    }

    /* --- what it writes --- */

    static void Write(string dir, List<Star> kept, List<List<(Star A, Star B)>> lines)
    {
        int nl = lines.Sum(l => l.Count);
        List<Star> named = kept.Where(s => s.Name != "").ToList();
        StringBuilder h = new StringBuilder();
        h.Append("/* the bright stars, the constellations' figures and their names, for the desk's SKY (ui_dome.c).\n");
        h.Append(" * made from the HYG database 4.4 by David Nash (https://codeberg.org/astronexus/hyg), under the Creative Commons\n");
        h.Append(" * Attribution-ShareAlike 4.0 licence (https://creativecommons.org/licenses/by-sa/4.0/), and so under it too. changed:\n");
        h.Append(" * the bright ones only, their places turned to the year below. the constellations' figures are this project's own.\n");
        h.Append(" * written by tools/StarBake, don't edit: StarBake hyg_v44.csv core */\n");
        h.Append("#pragma once\n#include <stdint.h>\n\n");
        h.Append($"#define STARS      {kept.Count}\n#define STAR_LINES {nl}\n#define STAR_NAMES {named.Count}\n#define CONS       {CONS.Length}\n\n");
        h.Append("typedef struct {\n");
        h.Append("    int16_t x, y, z;      /* which way it stands, 32767 long: x to the equinox, z to the north pole, of " + EPOCH.ToString("F0", CultureInfo.InvariantCulture) + " */\n");
        h.Append("    int8_t  mag20;        /* its magnitude, in twentieths: the smaller the brighter */\n");
        h.Append("    uint8_t hue;          /* 0 blue white, 1 white, 2 yellow, 3 orange, 4 red */\n");
        h.Append("    uint8_t con;          /* into CON */\n");
        h.Append("    uint8_t greek, flam;  /* its letter there, 1 + into STAR_GREEK; its Flamsteed number. 0: none */\n");
        h.Append("} star_t;\n\n");
        h.Append("typedef struct {\n");
        h.Append("    const char *name;\n");
        h.Append("    uint16_t    line0, lines;   /* its figure, in STAR_LINE */\n");
        h.Append("    int16_t     x, y, z;        /* the middle of it, where its name goes */\n");
        h.Append("    uint8_t     rank;           /* how soon its name is written: 1 first, 0 never */\n");
        h.Append("} con_t;\n\n");
        h.Append("typedef struct { uint16_t star; const char *name; } star_name_t;\n\n");
        h.Append("extern const star_t      STAR[STARS];              /* the brightest first */\n");
        h.Append("extern const uint16_t    STAR_LINE[STAR_LINES][2]; /* from star to star */\n");
        h.Append("extern const star_name_t STAR_NAME[STAR_NAMES];    /* those with a name of their own, the brightest first */\n");
        h.Append("extern const con_t       CON[CONS];\n");
        h.Append($"extern const char *const STAR_GREEK[{GREEK.Length}];\n");

        StringBuilder c = new StringBuilder();
        c.Append("/* the bright stars, see stars.h. made from the HYG database 4.4 by David Nash (https://codeberg.org/astronexus/hyg),\n * CC BY-SA 4.0 (https://creativecommons.org/licenses/by-sa/4.0/), and so under it too.\n * written by tools/StarBake, don't edit: StarBake hyg_v44.csv core */\n#include \"stars.h\"\n\n");
        c.Append("const star_t STAR[STARS] = {\n");
        for (int i = 0; i < kept.Count; i++) {
            Star s = kept[i];
            int con = Array.FindIndex(CONS, k => k.Id == s.Con);
            c.Append(i % 4 == 0 ? "    " : " ");
            c.Append($"{{{Q(s.V[0])},{Q(s.V[1])},{Q(s.V[2])},{(int)Math.Round(s.Mag * 20.0)},{Hue(s.Bv)},{con},{s.Greek + 1},{s.Flam}}},");
            c.Append(i % 4 == 3 || i == kept.Count - 1 ? "\n" : "");
        }
        c.Append("};\n\nconst uint16_t STAR_LINE[STAR_LINES][2] = {\n");
        for (int k = 0; k < CONS.Length; k++) {
            if (lines[k].Count > 0) {
                c.Append("    " + string.Join(" ", lines[k].Select(l => $"{{{l.A.Index},{l.B.Index}}},")) + $"   /* {CONS[k].Name} */\n");
            }
        }
        c.Append("};\n\nconst star_name_t STAR_NAME[STAR_NAMES] = {\n");
        foreach (Star s in named) {
            c.Append($"    {{ {s.Index}, \"{s.Name}\" }},\n");
        }
        c.Append("};\n\nconst con_t CON[CONS] = {\n");
        int at = 0;
        for (int k = 0; k < CONS.Length; k++) {
            double[] m = new double[3];
            List<Star> own = LABEL_AT.TryGetValue(CONS[k].Id, out string? one)
                ? kept.Where(s => s.Con == CONS[k].Id && s.Greek == Array.IndexOf(GREEK, one)).ToList()
                : lines[k].SelectMany(l => new Star[] { l.A, l.B }).Distinct().ToList();
            foreach (Star s in own) {
                for (int q = 0; q < 3; q++) {
                    m[q] += s.V[q];
                }
            }
            double len = Math.Sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]);
            for (int q = 0; q < 3 && len > 0; q++) {
                m[q] /= len;
            }
            c.Append($"    {{ \"{CONS[k].Name}\", {at}, {lines[k].Count}, {Q(m[0])}, {Q(m[1])}, {Q(m[2])}, {CONS[k].Rank} }},\n");
            at += lines[k].Count;
        }
        c.Append("};\n\n" + $"const char *const STAR_GREEK[{GREEK.Length}] = {{\n    " + string.Join(", ", GREEK_NAME.Select(g => $"\"{g}\"")) + "\n};\n");
        File.WriteAllText(Path.Combine(dir, "stars.h"), h.ToString(), new ASCIIEncoding());
        File.WriteAllText(Path.Combine(dir, "stars.c"), c.ToString(), new ASCIIEncoding());
        int figures = kept.Count(s => s.Mag > FAINTEST + 1e-9);
        Console.WriteLine($"{kept.Count} stars ({kept.Count - figures} to magnitude {FAINTEST:F1}, {figures} fainter in the figures, the faintest {kept[kept.Count - 1].Mag:F2}), "
                          + $"{nl} lines in {lines.Count(l => l.Count > 0)} figures, {named.Count} names, about {kept.Count * 11 + nl * 4 + named.Count * 20 + CONS.Length * 30} bytes");
    }

    static int Q(double v)
    {
        return (int)Math.Round(v * 32767.0);
    }

    /* --- the sums against Meeus's example 21.b: theta Persei on 2028 November 13.19 TD, 41.547214 and +49.348483
     * degrees from his places for 2000; and the same star read from the catalogue, whose motions are a little other --- */

    static int Check(string path)
    {
        double year = 2000.0 + 0.288670500 * 100.0;
        double[] v = Place(41.049942, 49.228467, 0.03425 * 15.0 * Math.Cos(49.228467 * Math.PI / 180.0), -0.0895, year);
        Say("Meeus 21.b, theta Persei, by his places", v, 41.547214, 49.348483);
        Star? s = Find(Read(path, year), "The", "Per");
        if (s == null) {
            Console.WriteLine("no theta Persei in the catalogue");
            return 1;
        }
        Say("the same from the catalogue", s.V, 41.547214, 49.348483);
        return 0;
    }

    static void Say(string what, double[] v, double ra, double dec)
    {
        double a = (Math.Atan2(v[1], v[0]) * 180.0 / Math.PI + 360.0) % 360.0, d = Math.Asin(v[2]) * 180.0 / Math.PI;
        Console.WriteLine($"{what}: {a:F6} {d:F6}, off by {(a - ra) * 3600.0 * Math.Cos(dec * Math.PI / 180.0):F2} and {(d - dec) * 3600.0:F2} seconds of arc");
    }
}
