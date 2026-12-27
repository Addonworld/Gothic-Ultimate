// Glosy postaci: profil z oryginalnych nagran (wysokosc, melodia, barwa, tempo) nakladany na lokalny syntezator Piper.
using System.Diagnostics; using System.Text; using System.Text.Json; using System.Text.RegularExpressions; using SherpaOnnx;

class Profil {
    public double F0 { get; set; } public double Rozpietosc { get; set; } public double Rozmiar { get; set; } = 1; public double Tempo { get; set; } = 1; public double Glosnosc { get; set; } = 0.1;
    public double[] Barwa { get; set; } public string Efekt { get; set; } = "";
}
class Pomiar { public double F0, Std, Cps, Rms; public double[] L; public double Sek; }

class Glosy {
    public Dictionary<string, Profil> P = new(StringComparer.OrdinalIgnoreCase); public double BazaF0 = 110;
    readonly OfflineTts[] tts; int next; readonly object[] lk;
    static readonly JsonSerializerOptions O = new() { WriteIndented = true };
    public Glosy(string modele, int ile, int watki) {
        var c = new OfflineTtsConfig(); c.Model.Vits.Model = Directory.GetFiles(modele, "*.onnx").First(); c.Model.Vits.Tokens = Path.Combine(modele, "tokens.txt"); c.Model.Vits.DataDir = Path.Combine(modele, "espeak-ng-data");
        c.Model.Vits.NoiseScale = 0.75f; c.Model.Vits.NoiseScaleW = 0.85f; c.Model.NumThreads = watki; c.Model.Provider = "cpu";
        tts = new OfflineTts[ile]; lk = new object[ile]; Parallel.For(0, ile, i => { tts[i] = new OfflineTts(c); lk[i] = new object(); });
    }
    public void Wczytaj(string f) { if (!File.Exists(f)) return; P = new(JsonSerializer.Deserialize<Dictionary<string, Profil>>(File.ReadAllText(f)), StringComparer.OrdinalIgnoreCase); if (P.TryGetValue("BAZA", out var b)) BazaF0 = b.F0; }
    public void Zapisz(string f) => File.WriteAllText(f, JsonSerializer.Serialize(P, O));

    // wielkie litery syntezator literuje, wiec czyta male
    public static string DoMowy(string t) { t = Regex.Replace(t, @"\([^)]*\)", " ").Trim(); t = Regex.Replace(t, @"\p{Lu}{2,}", m => m.Value.ToLowerInvariant()); t = Regex.Replace(t, @"[„”""*_\[\]]", ""); return t.Replace("...", "…").Replace('–', ',').Replace('—', ','); }
    public float[] Surowa(string t, double tempo) { int i = (int)((uint)Interlocked.Increment(ref next) % tts.Length); lock (lk[i]) { var a = tts[i].Generate(DoMowy(t), (float)tempo, 0); var s = a.Samples; return a.SampleRate == Dsp.R ? s : Dsp.Resample(s, Dsp.R / (double)a.SampleRate); } }

    public OpenVoice Ov; public Dictionary<string, float[][]> Barwy = new(StringComparer.OrdinalIgnoreCase);     // postac -> [barwa lektora, barwa oryginalu]
    public void WczytajBarwy(string f, string model) { if (!File.Exists(f) || !Directory.Exists(model)) return; Barwy = new(JsonSerializer.Deserialize<Dictionary<string, float[][]>>(File.ReadAllText(f)), StringComparer.OrdinalIgnoreCase); Ov = new OpenVoice(model, 12); }
    public float[] Zrodlo(string t, Profil p) => Dsp.Psola(Dsp.Trim(Surowa(t, p.Tempo)), z => (float)Math.Clamp(p.F0 * Math.Pow(z / BazaF0, p.Rozpietosc), 55, 340));
    public static float[] Wykoncz(float[] x, Profil p) { if (p.Efekt == "poglos") x = Dsp.Reverb(x, 0.45f, 0.72f); double g = p.Glosnosc / Math.Max(Dsp.Rms(x), 1e-5); for (int i = 0; i < x.Length; i++) { double v = x[i] * g; x[i] = (float)(Math.Abs(v) < 0.6 ? v : Math.Sign(v) * (0.6 + 0.38 * Math.Tanh((Math.Abs(v) - 0.6) / 0.38))); } return x; }
    public float[] Mow(string t, string npc) {
        var p = P.GetValueOrDefault(npc); if (p == null) return Surowa(t, 1);
        if (Ov != null && Barwy.TryGetValue(npc, out var b)) return Wykoncz(Ov.Zamien(Zrodlo(t, p), b[0], b[1]), p);
        var x = Dsp.Trim(Surowa(t, p.Tempo / p.Rozmiar)); if (Math.Abs(p.Rozmiar - 1) > 0.005) x = Dsp.Resample(x, 1 / p.Rozmiar);
        double baza = BazaF0 * p.Rozmiar; x = Dsp.Psola(x, z => (float)Math.Clamp(p.F0 * Math.Pow(z / baza, p.Rozpietosc), 55, 340));
        if (p.Barwa != null) x = Dsp.Eq(x, p.Barwa); return Wykoncz(x, p);
    }

    static Pomiar Zmierz(List<(float[] x, int znaki)> xs) {
        var f = xs.SelectMany(a => Dsp.F0(a.x).Where(z => z > 0)).OrderBy(z => z).ToArray(); if (f.Length < 50) return null; double med = f[f.Length / 2];
        var lg = f.Where(z => z > med * 0.55 && z < med * 1.8).Select(z => Math.Log(z / med)).ToArray(); double sr = lg.Average(); double sek = xs.Sum(a => Mowa(a.x));
        return new Pomiar { F0 = med, Std = Math.Sqrt(lg.Average(z => (z - sr) * (z - sr))), Cps = xs.Sum(a => a.znaki) / Math.Max(sek, 0.1), Rms = Math.Sqrt(xs.Average(a => Math.Pow(Dsp.Rms(a.x), 2))), L = Dsp.Ltas(xs.Select(a => a.x)), Sek = sek };
    }
    static double Mowa(float[] x) { double g = Dsp.Rms(x) * 0.12; int n = 0; for (int i = 0; i + 441 <= x.Length; i += 441) { double e = 0; for (int k = 0; k < 441; k++) e += x[i + k] * (double)x[i + k]; if (Math.Sqrt(e / 441) > g) n++; } return n * 0.02; }

    static Profil Dopasuj(Pomiar o, Pomiar b) {
        double best = 1e9, war = 1; for (double w = 0.86; w <= 1.161; w += 0.01) {
            var d = new List<(double x, double y)>(); for (double hz = 250; hz < 4200; hz *= 1.06) { double k = Dsp.HzBand(hz); d.Add((k, Dsp.At(o.L, k) - Dsp.At(b.L, Dsp.HzBand(hz / w)))); }
            double mx = d.Average(q => q.x), my = d.Average(q => q.y), sl = d.Sum(q => (q.x - mx) * (q.y - my)) / d.Sum(q => (q.x - mx) * (q.x - mx)); double e = d.Average(q => Math.Pow(q.y - my - sl * (q.x - mx), 2)) + 25 * Math.Pow(Math.Log(w) - 0.25 * Math.Log(o.F0 / b.F0), 2) * 4; if (e < best) { best = e; war = w; }
        }
        var eq = new double[Dsp.Bands]; for (int i = 0; i < eq.Length; i++) eq[i] = Dsp.At(o.L, i) - Dsp.At(b.L, Dsp.HzBand(Dsp.BandHz(i) / war)); var sm = eq.Select((_, i) => Enumerable.Range(i - 2, 5).Where(k => k >= 0 && k < eq.Length).Average(k => eq[k])).ToArray();
        double sr = sm.Skip(6).Take(26).Average(); return new Profil { F0 = Math.Round(o.F0, 1), Rozpietosc = Math.Round(Math.Clamp(o.Std / b.Std, 0.8, 1.6), 2), Rozmiar = Math.Round(war, 2), Tempo = Math.Round(Math.Clamp(o.Cps / b.Cps, 0.85, 1.2), 2), Glosnosc = Math.Round(Math.Clamp(o.Rms, 0.05, 0.22), 3), Barwa = sm.Select(z => Math.Round(Math.Clamp(z - sr, -12, 9), 1)).ToArray() };
    }

    // czesc gry ma teksty w pasty\kwestie, a opowiesc wprost w kwestie
    static string Kat(string czesc, string co) => Path.Combine(Directory.Exists(Path.Combine(czesc, "pasty")) || !Directory.Exists(Path.Combine(czesc, "kwestie")) ? Path.Combine(czesc, "pasty") : czesc, co);
    public static List<(string npc, string id, string t)> Kwestie(string dir) => Directory.GetFiles(dir, "*.txt").SelectMany(f => File.ReadLines(f, Encoding.UTF8).Where(l => l.Length > 0 && l[0] != '#' && l.Contains('\t')).Select(l => (Path.GetFileNameWithoutExtension(f), l.Split('\t')[0].Trim(), l.Split('\t')[1].Trim()))).ToList();
    static string Glos(string id) => Regex.Match(id, @"_(\d\d)_\d+$") is { Success: true } m ? "GLOS_" + m.Groups[1].Value : "GLOS_00";

    // --profile <czesc>: mierzy oryginalne nagrania i zapisuje glosy.json
    public void Profiluj(string czesc, Dictionary<string, int> dlugosci, Action<string> log) {
        var v = new Vdf(Directory.GetFiles(Path.Combine(czesc, "Data"), "Speech.vdf").First()); var kw = Kwestie(Path.Combine(czesc, "pasty", "kwestie"));
        var baza = new List<(float[], int)>(); var pr = kw.Where((_, i) => i % (kw.Count / 48) == 0).ToList(); Parallel.ForEach(pr, new ParallelOptions { MaxDegreeOfParallelism = tts.Length }, k => { var x = Dsp.Trim(Surowa(k.t, 1)); lock (baza) baza.Add((x, k.t.Length)); });
        var b = Zmierz(baza); BazaF0 = b.F0; log($"syntezator: f0 {b.F0:F0} Hz, melodia {b.Std:F3}, {b.Cps:F1} zn/s"); P = new(StringComparer.OrdinalIgnoreCase) { ["BAZA"] = new Profil { F0 = b.F0 } };
        (float[], int) Orig(string id) { var w = v.Read(id + ".WAV"); if (w == null) return (null, 0); var (s, r) = Wav.Read(w); return s.Length < r / 2 ? (null, 0) : (Dsp.Trim(r == Dsp.R ? s : Dsp.Resample(s, Dsp.R / (double)r)), dlugosci.GetValueOrDefault(id.ToUpperInvariant(), 0)); }
        Pomiar Grupa(IEnumerable<string> ids, int max) { var l = ids.OrderByDescending(i => dlugosci.GetValueOrDefault(i.ToUpperInvariant())).Take(max).Select(Orig).Where(a => a.Item1 != null && a.Item2 > 0).ToList(); return l.Count == 0 ? null : Zmierz(l); }
        var par = new ParallelOptions { MaxDegreeOfParallelism = 24 };
        var gl = new Dictionary<string, Pomiar>(); Parallel.ForEach(v.Files.Keys.Select(k => k[..^4]).GroupBy(Glos), par, g => { var m = Grupa(g, 40); if (m != null) lock (gl) gl[g.Key] = m; });
        foreach (var (k, m) in gl.OrderBy(q => q.Key)) { P[k] = Dopasuj(m, b); log($"{k}: {m.F0:F0} Hz, melodia {m.Std:F3}, {m.Cps:F1} zn/s, rozmiar {P[k].Rozmiar}"); }
        Parallel.ForEach(kw.GroupBy(k => k.npc), par, g => {
            var m = Grupa(g.Select(k => k.id), 30); var gk = Glos(g.First().id); Profil p; if (m != null && m.Sek > 20) p = Dopasuj(m, b); else if (gl.TryGetValue(gk, out var q)) p = Dopasuj(q, b); else return;
            if (gl.TryGetValue(gk, out var gm)) p.F0 = Math.Min(Math.Clamp(p.F0, gm.F0 * 0.78, gm.F0 * 1.25), 170); var h = (uint)g.Key.Aggregate(17, (a, c) => a * 31 + c); p.F0 = Math.Round(p.F0 * (1 + (h % 7 - 3.0) / 100), 1); if (g.Key.StartsWith("ORC_PRIEST")) p.Efekt = "poglos"; lock (P) P[g.Key] = p; });
        log($"profili postaci: {P.Keys.Count(k => k != "BAZA" && !k.StartsWith("GLOS_"))}");
    }
    // nazwy nagran z paczki (pakuj_glosy.pl); osobny plik ma w grze pierwszenstwo przed paczka
    static HashSet<string> Paczka(string f) { var w = new HashSet<string>(); if (!File.Exists(f)) return w; using var r = new BinaryReader(File.OpenRead(f)); if (Encoding.ASCII.GetString(r.ReadBytes(7)) != "GSPAK1\n") return w; r.ReadByte(); uint n = r.ReadUInt32(); r.ReadUInt32(); while (n-- > 0) { w.Add(Encoding.UTF8.GetString(r.ReadBytes(r.ReadByte()))); r.ReadUInt64(); } return w; }
    // --glosy: nagrywa brakujace pliki; istniejace zostaja, chyba ze tekst sie zmienil
    public void Nagraj(string czesc, Regex tylko, Action<string> log) {
        var dir = Kat(czesc, "glosy"); Directory.CreateDirectory(dir); var ind = Path.Combine(dir, "teksty.json"); var byly = File.Exists(ind) ? JsonSerializer.Deserialize<Dictionary<string, string>>(File.ReadAllText(ind)) : new();
        var kw = Kwestie(Kat(czesc, "kwestie")).Where(k => tylko == null || tylko.IsMatch(k.npc)).ToList(); string Klucz((string npc, string id, string t) k) => k.t + "|" + JsonSerializer.Serialize(P.GetValueOrDefault(k.npc)).GetHashStable();
        var pak = Paczka(Kat(czesc, "glosy.pak")); var rob = kw.Where(k => !File.Exists(Path.Combine(dir, k.id.ToUpperInvariant() + ".wav")) && !pak.Contains(k.id.ToUpperInvariant()) || byly.GetValueOrDefault(k.id.ToUpperInvariant()) != Klucz(k)).ToList(); int n = 0; var sw = Stopwatch.StartNew(); long sek = 0;
        Parallel.ForEach(rob, new ParallelOptions { MaxDegreeOfParallelism = tts.Length }, k => { var id = k.id.ToUpperInvariant(); var x = Regex.IsMatch(DoMowy(k.t), @"\p{L}") ? Mow(k.t, k.npc) : new float[Dsp.R * 5 / 2]; File.WriteAllBytes(Path.Combine(dir, id + ".wav"), Wav.Adpcm(x, Dsp.R)); Interlocked.Add(ref sek, x.Length); lock (byly) byly[id] = Klucz(k); if (Interlocked.Increment(ref n) % 500 == 0) log($"{n}/{rob.Count}, {sw.Elapsed.TotalSeconds:F0} s"); });
        File.WriteAllText(ind, JsonSerializer.Serialize(byly)); log($"nagrano {n} z {kw.Count}, {sek / Dsp.R / 60} min mowy, {sw.Elapsed.TotalSeconds:F0} s");
    }
}
static class Skrot { public static string GetHashStable(this string s) { uint h = 2166136261; foreach (var c in s) h = (h ^ c) * 16777619; return h.ToString("x8"); } }
