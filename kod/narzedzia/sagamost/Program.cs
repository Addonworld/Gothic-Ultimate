using System.Text; using System.Text.RegularExpressions; using Whisper.net;
static partial class Prog {
    public static readonly string Dir = Environment.GetEnvironmentVariable("SAGA_AI_DIR") ?? AppContext.BaseDirectory; static readonly object LogLock = new(); public static string LogFile = "most.log";
    // wersja opowiesci wybrana w launcherze: "czysta" albo "pasty" (domyslnie). Ten sam plik czyta gra.
    public static readonly bool Czysta = Wersja() == "czysta"; public static readonly string Fabula = Najnowsza(); public static readonly string Lore = Path.Combine(Fabula, Czysta ? "lore_czysta" : "lore");
    // tak samo jak w grze: folder fabula\v<numer>, najwyzszy albo podany w fabula\numer.txt
    static string Najnowsza() { var b = Path.Combine(Dir, "..", "fabula"); var n = Path.Combine(b, "numer.txt"); int nr = File.Exists(n) && int.TryParse(File.ReadAllText(n).Trim(), out var x) ? x : 0; if (nr <= 0) nr = Directory.GetDirectories(b, "v*").Select(p => int.TryParse(Path.GetFileName(p)[1..], out var y) ? y : 0).Max(); return Path.Combine(b, "v" + nr); }
    static string Wersja() { var e = Environment.GetEnvironmentVariable("SAGA_OPOWIESC"); if (e != null) return e; var p = Path.Combine(Dir, "..", "fabula", "wybor.txt"); return File.Exists(p) ? File.ReadAllText(p).Trim() : "pasty"; }
    public static void Log(string s) { lock (LogLock) File.AppendAllText(Path.Combine(Dir, LogFile), $"{DateTime.Now:HH:mm:ss.fff} {s}\n"); }
    static string Arg(string[] a, string n, string d = null) { int i = Array.IndexOf(a, n); return i >= 0 && i + 1 < a.Length ? a[i + 1] : d; }
    static async Task<int> Main(string[] a) {
        Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
        if (a.Length > 0 && a[0].StartsWith("--")) LogFile = "narzedzie.log"; File.WriteAllText(Path.Combine(Dir, LogFile), "");
        try {
            if (a.Length > 0 && a[0] == "--rozmowa") return await Most.Proba(a);
            if (a.Length > 0 && a[0] == "--claude") { var w = await new ClaudeChat(a.Length > 1 ? a[1] : ClaudeChat.Domyslny).Sprawdz(); using var so = new StreamWriter(Console.OpenStandardOutput(), new UTF8Encoding(false)); so.Write(w == "" ? "OK" : w); return w == "" ? 0 : 2; }     // dla launchera
            if (a.Length > 2 && a[0] == "--imiona") { var sl = new Lore(1, a[1]).Sluch([]); foreach (var l in File.ReadLines(a[2])) { var p = sl.Popraw(l); if (p != l || a.Length > 3) Log(l + " => " + p); } return 0; }     // proba: pokazuje linie, ktore by zmienil
            if (a.Length > 1 && a[0] == "--barwy") return Barwy(a);
            if (a.Length > 2 && a[0] == "--zywo") return Zywo(a);
            if (a.Length > 2 && a[0] is "--probka" or "--ocen") return await Probka(a);
            if (a.Length > 1 && a[0] is "--profile" or "--glosy" or "--sprawdz") return await Glosownia(a);
            return await Most.Uruchom(a);
        } catch (Exception e) { Log("BLAD " + e); return 1; }
    }
    // --zywo <czesc> <kat> [--tylko regex]: dwie najdluzsze kwestie postaci glosem z rozmow na zywo, do pomiaru
    static int Zywo(string[] a) {
        var gl = new Glosy(Path.Combine(Dir, "modele", "glos"), 2, 4); gl.Wczytaj(Path.Combine(Dir, "glosy.json")); gl.WczytajBarwy(Path.Combine(Dir, "barwy.json"), Path.Combine(Dir, "modele", "openvoice")); var re = new Regex(Arg(a, "--tylko", "."), RegexOptions.IgnoreCase); Directory.CreateDirectory(a[2]);
        foreach (var g in Glosy.Kwestie(Path.Combine(a[1], "pasty", "kwestie")).Where(k => re.IsMatch(k.npc)).GroupBy(k => k.npc)) foreach (var k in g.OrderByDescending(q => q.t.Length).Take(2)) { var sw = System.Diagnostics.Stopwatch.StartNew(); var x = gl.Mow(k.t, k.npc); File.WriteAllBytes(Path.Combine(a[2], k.id.ToUpperInvariant() + ".wav"), Wav.Pcm(x, Dsp.R)); Log($"{k.npc} {sw.ElapsedMilliseconds} ms na {x.Length / (double)Dsp.R:F1} s"); }
        return 0;
    }
    // --barwy <czesc>: barwa kazdej postaci z jej oryginalnych nagran i barwa lektora o tej samej wysokosci
    static int Barwy(string[] a) {
        var gl = new Glosy(Path.Combine(Dir, "modele", "glos"), 6, 2); gl.Wczytaj(Path.Combine(Dir, "glosy.json")); var ov = new OpenVoice(Path.Combine(Dir, "modele", "openvoice"), 4); var wz = Wzorce.Zbuduj(a[1]); Log($"wzorce: {wz.Count}"); var o = new Dictionary<string, float[][]>();
        string[] zd = ["Dobra, idę z tobą do lasu, tylko nie właź mi pod nogi.", "Pięć minut za Barierą i już ci się nie podoba? Ludzie czekają tu latami.", "Gomez ma zamek, strażników i wiecznie za mało rudy."];
        Parallel.ForEach(gl.P.Where(p => p.Key != "BAZA" && wz.ContainsKey(p.Key)), new ParallelOptions { MaxDegreeOfParallelism = 6 }, p => { var b = new[] { ov.Srednia(zd.Select(z => gl.Zrodlo(z, p.Value))), ov.Srednia(wz[p.Key].Select(k => k.X)) }; lock (o) o[p.Key] = b.Select(z => z.Select(q => MathF.Round(q, 5)).ToArray()).ToArray(); });
        File.WriteAllText(Path.Combine(Dir, "barwy.json"), System.Text.Json.JsonSerializer.Serialize(o)); Log($"barwy: {o.Count} z {gl.P.Count - 1}; bez barwy: {string.Join(" ", gl.P.Keys.Where(k => k != "BAZA" && !o.ContainsKey(k)))}"); foreach (var (k, l) in wz.OrderBy(q => q.Value.Sum(z => z.Sek)).Take(12)) Log($"malo materialu: {k} {l.Sum(z => z.Sek):F0} s, w tym wlasne {l.Where(z => z.Npc == k).Sum(z => z.Sek):F0} s"); return 0;
    }
    // --probka <postac> <kat>: obecny glos i sam lektor o wysokosci postaci;  --ocen - <kat>: Whisper sprawdza pliki *_N*.wav wzgledem teksty.txt
    static async Task<int> Probka(string[] a) {
        var t = File.ReadAllLines(Path.Combine(a[2], "teksty.txt")).Where(l => l != "").ToArray();
        if (a[0] == "--probka") { var g = new Glosy(Path.Combine(Dir, "modele", "glos"), 4, 2); g.Wczytaj(Path.Combine(Dir, "glosy.json")); var p = g.P[a[1]]; for (int i = 0; i < t.Length; i++) File.WriteAllBytes(Path.Combine(a[2], $"obecny_{i + 1}.wav"), Wav.Pcm(g.Mow(t[i], a[1]), Dsp.R)); p.Barwa = null; p.Rozmiar = 1; for (int i = 0; i < t.Length; i++) File.WriteAllBytes(Path.Combine(a[2], $"zrodlo_{i + 1}.wav"), Wav.Pcm(g.Mow(t[i], a[1]), Dsp.R)); return 0; }
        using var wf = WhisperFactory.FromPath(Path.Combine(Dir, "modele", "whisper.bin")); static string[] W(string s) => Regex.Matches(s.ToLowerInvariant(), @"\p{L}+").Select(m => m.Value).ToArray();
        foreach (var gr in Directory.GetFiles(a[2], "*_*.wav").Where(f => !Path.GetFileName(f).StartsWith("oryginal")).Order().GroupBy(f => Path.GetFileName(f).Split('_')[0])) { var su = new List<double>(); foreach (var f in gr) { int i = int.Parse(Path.GetFileNameWithoutExtension(f).Split('_')[1]) - 1; var (x, r) = Wav.Read(File.ReadAllBytes(f)); await using var p = wf.CreateBuilder().WithLanguage("pl").Build(); var sb = new StringBuilder(); await foreach (var s in p.ProcessAsync(Dsp.Resample(x, 16000.0 / r))) sb.Append(s.Text); double e = Odl(W(t[i]), W(sb.ToString())) / (double)W(t[i]).Length; su.Add(e); Log($"{Path.GetFileName(f)} bledy {e:P0} {x.Length / (double)r:F1} s |{sb}"); } Log($"SREDNIO {gr.Key}: {su.Average():P1}"); }
        return 0;
    }
    static async Task<int> Glosownia(string[] a) {
        var gj = Path.Combine(Dir, "glosy.json"); var tylko = Arg(a, "--tylko") is { } t ? new Regex(t, RegexOptions.IgnoreCase) : null;
        if (a[0] == "--sprawdz") {      // Whisper przepisuje nagrane pliki; porownanie z tekstem mowi, czy glos jest zrozumialy
            using var wf = WhisperFactory.FromPath(Path.Combine(Dir, "modele", "whisper.bin")); int co = int.Parse(Arg(a, "--co", "1")); var suma = new List<double>();
            foreach (var g in Glosy.Kwestie(Path.Combine(a[1], "pasty", "kwestie")).Where(k => (tylko == null || tylko.IsMatch(k.npc)) && k.t.Length > 25).GroupBy(k => k.npc)) foreach (var k in g.Take(int.Parse(Arg(a, "--ile", "1")))) {
                if (Math.Abs(k.npc.GetHashStable()[7]) % co != 0) continue; var f = Path.Combine(a[1], "pasty", "glosy", k.id.ToUpperInvariant() + ".wav"); if (!File.Exists(f)) { Log("BRAK " + k.id); continue; } var (x, r) = Wav.Read(File.ReadAllBytes(f));
                await using var p = wf.CreateBuilder().WithLanguage("pl").Build(); var sb = new StringBuilder(); await foreach (var s in p.ProcessAsync(Dsp.Resample(x, 16000.0 / r))) sb.Append(s.Text);
                static string[] W(string s) => Regex.Matches(s.ToLowerInvariant(), @"\p{L}+").Select(m => m.Value).ToArray(); double e = Odl(W(k.t), W(sb.ToString())) / (double)Math.Max(1, W(k.t).Length); suma.Add(e); var fz = Dsp.F0(x).Where(z => z > 0).OrderBy(z => z).ToArray(); Log($"{k.npc} bledy {e:P0} f0 {(fz.Length > 0 ? fz[fz.Length / 2] : 0):F0} | {k.t} | {sb}");
            }
            Log($"SREDNIO bledow slow: {suma.Average():P1}, probek {suma.Count}"); return 0;
        }
        var gl = new Glosy(Path.Combine(Dir, "modele", "glos"), int.Parse(Arg(a, "--watki", "12")), 2); gl.Wczytaj(gj);
        if (a[0] == "--profile") {
            var dl = new Dictionary<string, int>(); foreach (var l in File.ReadLines(a[2], Encoding.UTF8)) { var f = l.Split('\t'); if (f.Length > 1) dl[f[0].ToUpperInvariant()] = f[1].Length; }
            gl.Profiluj(a[1], dl, Log); gl.Zapisz(gj);
        } else { gl.WczytajBarwy(Path.Combine(Dir, "barwy.json"), Path.Combine(Dir, "modele", "openvoice")); gl.Nagraj(a[1], tylko, Log); }
        return 0;
    }
    static int Odl(string[] a, string[] b) { var d = Enumerable.Range(0, b.Length + 1).ToArray(); for (int i = 1; i <= a.Length; i++) { int p = d[0]; d[0] = i; for (int j = 1; j <= b.Length; j++) { int q = d[j]; d[j] = Math.Min(Math.Min(d[j] + 1, d[j - 1] + 1), p + (a[i - 1] == b[j - 1] ? 0 : 1)); p = q; } } return d[b.Length]; }
}
