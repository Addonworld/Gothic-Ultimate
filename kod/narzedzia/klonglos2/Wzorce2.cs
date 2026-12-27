// Wzorce glosow dla czesci 2: kazda osoba dostaje probki ze SWOICH oryginalnych kwestii (Garond glosem Garonda, nie ogolnym glosem 10).
using System.Text; using System.Text.RegularExpressions;
static class Wzorce2 {
    public static string Nr(string id) => Regex.Match(id, @"_(\d\d)_\d+(?:#\d+)?$") is { Success: true } m ? m.Groups[1].Value : "";
    // DIA_FABULA_GAROND_PROG1_10_01 -> GAROND
    static string Osoba(string id) => Regex.Match(id, @"^(?:DIA|INFO)_(?:ADDON_|FABULA_|WATEK_|LORD_)*([A-Z]{3,})", RegexOptions.IgnoreCase) is { Success: true } m ? m.Groups[1].Value.ToUpperInvariant() : "";
    public static string Klucz(string npc, string id) => npc.StartsWith("GLOS_") ? Nr(id) == "15" ? "GLOS_15" : $"GLOS_{Nr(id)}|{Osoba(id)}" : npc;
    public static Dictionary<string, List<Kwestia>> Zbuduj(string czesc, IEnumerable<(string npc, string id)> wsz, Action<string> log) {
        var v = Directory.GetFiles(Path.Combine(czesc, "Data"), "Speech*.vdf").Select(f => new Vdf(f)).ToArray(); var gdzie = new Dictionary<string, Vdf>(StringComparer.OrdinalIgnoreCase); foreach (var x in v) foreach (var n in x.Files.Keys) if (n.EndsWith(".WAV", StringComparison.OrdinalIgnoreCase)) gdzie[n[..^4]] = x;
        var wg = gdzie.Keys.Select(id => (id, nr: Nr(id), os: Osoba(id))).Where(q => q.nr != "").ToLookup(q => q.nr); var o = new Dictionary<string, List<Kwestia>>(StringComparer.OrdinalIgnoreCase); var zam = new object();
        List<Kwestia> Mierz(IEnumerable<string> ids, string npc) => Czyste(ids.OrderBy(i => i, StringComparer.Ordinal).Take(90).Select(id => { var (s, r) = Wav.Read(gdzie[id].Read(id + ".WAV") ?? gdzie[id].Read(id.ToUpperInvariant() + ".WAV")); var k = Zmierz(r == 22050 ? s : Dsp.Resample(s, 22050.0 / r)); if (k != null) { k.Npc = npc; k.Id = id; } return k; }).Where(k => k != null));
        Parallel.ForEach(wsz.GroupBy(q => q.npc, StringComparer.OrdinalIgnoreCase), new ParallelOptions { MaxDegreeOfParallelism = 8 }, g => {
            var nr = g.Select(q => Nr(q.id)).Where(x => x != "").GroupBy(x => x).OrderByDescending(x => x.Count()).FirstOrDefault()?.Key ?? ""; var bezi = g.Key == "GLOS_15"; var osoby = g.Select(q => Osoba(q.id)).Where(x => x != "").ToHashSet();
            var l = Mierz(wg[nr].Where(q => bezi || q.os != "" && osoby.Any(p => q.os.StartsWith(p))).Select(q => q.id), g.Key); double wlasne = l.Sum(k => k.Sek);
            if (wlasne < 8) { double f = l.Count > 0 ? l[l.Count / 2].F0 : 0; l.AddRange(Mierz(wg[nr].Where(q => !osoby.Any(p => q.os.StartsWith(p))).Select(q => q.id), "obcy").OrderBy(k => f > 0 ? Math.Abs(Math.Log(k.F0 / f)) : 0).Take(8)); }
            lock (zam) { if (l.Count > 0) o[g.Key] = l; log($"wzor {g.Key}: {wlasne:F0} s wlasnych{(l.Count == 0 ? ", BRAK" : wlasne < 8 ? ", dobrany najblizszy" : "")}"); }
        });
        return o;
    }
    static Kwestia Zmierz(float[] s) {
        var x = Dsp.Trim(s); if (x.Length < 22050 * 1.3 || x.Length > 22050 * 11) return null; var f = Dsp.F0(x).Where(z => z > 0).Order().ToArray(); if (f.Length < 25) return null;
        var e = Enumerable.Range(0, x.Length / 441).Select(i => { double q = 0; for (int k = 0; k < 441; k++) q += x[i * 441 + k] * (double)x[i * 441 + k]; return Math.Sqrt(q / 441); }).Order().ToArray(); return new Kwestia { X = x, F0 = f[f.Length / 2], Szum = e[e.Length / 20] / Math.Max(1e-6, e[e.Length * 8 / 10]) };
    }
    static List<Kwestia> Czyste(IEnumerable<Kwestia> k) { var l = k.OrderBy(q => q.F0).ToList(); if (l.Count == 0) return l; double med = l[l.Count / 2].F0; return l.Where(q => Math.Abs(Math.Log(q.F0 / med)) < 0.18).OrderBy(q => q.Sek < 2.5 ? 1 : 0).ThenBy(q => q.Szum).ThenBy(q => q.Id, StringComparer.Ordinal).Take(40).ToList(); }
}
