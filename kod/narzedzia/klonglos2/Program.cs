// Nagrywa kwestie postaci glosem z ich oryginalnych nagran w grze (Chatterbox Multilingual, lokalnie, na procesorze).
// Tylko do prywatnej gry: to glosy prawdziwych aktorow, nagran nie nalezy publikowac.
//   KlonGlos <ai> <czesc> <katalog wyjsciowy> [--tylko regex] [--ile n na postac] [--watki n] [--kwestie katalog]
// Kazda kwestie odsluchuje Whisper; nieudana jest powtarzana do trzech razy. Przerwane nagrywanie rusza od miejsca, w ktorym stanelo.
// Plik <katalog wyjsciowy>/stop.txt konczy prace po biezacych kwestiach.
using System.Diagnostics; using System.Text; using System.Text.Json; using System.Text.RegularExpressions; using Whisper.net;
using Microsoft.ML.OnnxRuntime; using Microsoft.ML.OnnxRuntime.Tensors;

class Wpis { public string T { get; set; } public double Blad { get; set; } public int Prob { get; set; } public double Sek { get; set; } public string Npc { get; set; } }
class Profil { public double Glosnosc { get; set; } = 0.1; public string Efekt { get; set; } = ""; }

static class Prog {
    static string Arg(string[] a, string n, string d = null) { int i = Array.IndexOf(a, n); return i >= 0 && i + 1 < a.Length ? a[i + 1] : d; }
    static async Task<int> Main(string[] a) {
        Console.OutputEncoding = Encoding.UTF8; Encoding.RegisterProvider(CodePagesEncodingProvider.Instance); Process.GetCurrentProcess().PriorityClass = ProcessPriorityClass.BelowNormal;
        string ai = a[0], czesc = a[1], wyj = a[2]; Directory.CreateDirectory(wyj); var stop = Path.Combine(wyj, "stop.txt"); if (File.Exists(stop)) File.Delete(stop); var plikInd = Path.Combine(wyj, "klon.json"); var ind = File.Exists(plikInd) ? JsonSerializer.Deserialize<Dictionary<string, Wpis>>(File.ReadAllText(plikInd)) : new();
        void Log(string s) { s = $"{DateTime.Now:HH:mm:ss} {s}"; Console.WriteLine(s); lock (ind) File.AppendAllText(Path.Combine(wyj, "nagrywanie.log"), s + "\n"); }
        void Zapisz() { lock (ind) { File.WriteAllText(plikInd + ".tmp", JsonSerializer.Serialize(ind)); File.Move(plikInd + ".tmp", plikInd, true); } }
        var tylko = Arg(a, "--tylko") is { } r0 ? new Regex(r0, RegexOptions.IgnoreCase) : null; int ile = int.Parse(Arg(a, "--ile", "100000")), watki = int.Parse(Arg(a, "--watki", "4"));
        var wsz = Directory.GetFiles(Arg(a, "--kwestie", Path.Combine(czesc, "pasty", "kwestie")), "*.txt").SelectMany(f => File.ReadLines(f, Encoding.UTF8).Where(l => l.Contains('\t') && l[0] != '#').Select(l => (npc: Wzorce2.Klucz(Path.GetFileNameWithoutExtension(f), l.Split('\t')[0].Trim()), id: l.Split('\t')[0].Trim().ToUpperInvariant(), t: l.Split('\t')[1].Trim())).Take(ile)).DistinctBy(k => k.id).Where(k => tylko == null || tylko.IsMatch(k.npc)).ToList();
        var rob = wsz.Where(k => !(ind.TryGetValue(k.id, out var w) && w.T == k.t && File.Exists(Path.Combine(wyj, k.id + ".wav")))).OrderBy(k => a.Contains("--podob") ? 0 : k.npc.StartsWith("PC_") ? 0 : k.npc.StartsWith("GLOS_") ? 1 : 2).ToList();
        var prof = new Dictionary<string, Profil>(JsonSerializer.Deserialize<Dictionary<string, Profil>>(File.ReadAllText(Path.Combine(ai, "glosy.json"))), StringComparer.OrdinalIgnoreCase);
        var wz = Wzorce2.Zbuduj(czesc, wsz.Select(k => (k.npc, k.id)), Log); if (a.Contains("--wzory")) return 0; var cb = new Chatterbox(Path.Combine(ai, "modele", "chatterbox")); Log($"do nagrania {rob.Count} z {wsz.Count}, wzorce {wz.Count}");
        var wzory = new Dictionary<string, Lazy<Chatterbox.Wzor>>(StringComparer.OrdinalIgnoreCase); foreach (var n in rob.Select(k => k.npc).Distinct()) wzory[n] = new(() => wz.TryGetValue(n, out var l) ? cb.Glos(Dsp.Resample(Probka(l, 11), 24000.0 / 22050)) : null);
        float[] X(float[] x) => cb.Glos(Dsp.Resample(x, 24000.0 / 22050)).Xw.ToArray(); static double Cos(float[] p, float[] q) => p.Zip(q, (u, v) => (double)u * v).Sum() / Math.Sqrt(p.Sum(u => (double)u * u) * q.Sum(u => (double)u * u));
        // --podob: podobienstwo mowcy, nagranie wzgledem oryginalnych kwestii; obok to samo dla dotychczasowych nagran
        if (a.Contains("--podob")) { var st = Path.Combine(czesc, "pasty", "glosy"); var sr = new List<(double n, double s, double o)>(); Parallel.ForEach(wsz.GroupBy(k => k.npc).Where(g => wz.ContainsKey(g.Key)), new ParallelOptions { MaxDegreeOfParallelism = 4 }, g => { var or = wz[g.Key].TakeLast(3).Select(q => X(q.X)).ToArray(); var ids = g.Where(k => k.t.Length > 25 && File.Exists(Path.Combine(wyj, k.id + ".wav"))).OrderByDescending(k => k.t.Length).Take(2).Select(k => k.id + ".wav").ToArray(); if (ids.Length == 0 || or.Length < 2) return; double M(string d) => ids.Average(f => { var e = X(Wav.Read(File.ReadAllBytes(Path.Combine(d, f))).s); return or.Average(q => Cos(q, e)); }); double n = M(wyj), s = M(st), o = Cos(or[0], or[^1]); lock (sr) sr.Add((n, s, o)); Log($"podobienstwo {g.Key}: nowe {n:F2}, dotychczas {s:F2}, oryginal miedzy soba {o:F2}"); }); Log($"SREDNIO {sr.Count} postaci: nowe {sr.Average(q => q.n):F2}, dotychczas {sr.Average(q => q.s):F2}, oryginal {sr.Average(q => q.o):F2}"); return 0; }
        using var wf = WhisperFactory.FromPath(Path.Combine(ai, "modele", "whisper.bin")); var ucho = new SemaphoreSlim(1); int n1 = 0; var sw = Stopwatch.StartNew();
        async Task<double> Blad(float[] x, string t) { await ucho.WaitAsync(); try { await using var p = wf.CreateBuilder().WithLanguage("pl").Build(); var sb = new StringBuilder(); await foreach (var s in p.ProcessAsync(Dsp.Resample(x, 16000.0 / 22050))) sb.Append(s.Text); return Odl(Litery(t), Litery(sb.ToString())); } finally { ucho.Release(); } }
        await Parallel.ForEachAsync(rob, new ParallelOptions { MaxDegreeOfParallelism = watki }, async (k, _) => {
            if (File.Exists(stop)) return; var p = prof.GetValueOrDefault(k.npc.Split('|')[0]) ?? new Profil(); float[] naj = null; double bl = 9; int prob = 0; var m = Tokeny.DoMowy(k.t);
            if (!Regex.IsMatch(m, @"\p{L}")) { naj = new float[22050 * 5 / 2]; bl = 0; }
            else { var g = wzory[k.npc].Value; if (g == null) { Log($"BRAK WZORU {k.npc}"); return; }
                for (prob = 1; prob <= 3; prob++) { var (y, ucieta) = cb.Mow(m, g, prob); if (y.Length < 2400) continue; var x = Dsp.Trim(Dsp.Resample(y, 22050.0 / 24000)); double zn = m.Length / (x.Length / 22050.0); double e = await Blad(x, m) + (ucieta ? 0.5 : 0) + (zn > 32 || (zn < 5 && x.Length > 22050 * 2) ? 0.5 : 0); if (e < bl) { bl = e; naj = x; } if (bl <= 0.12) break; }
                prob = Math.Min(prob, 3); if (naj == null) { Log($"NIEUDANA {k.id}"); return; } naj = Wykoncz(naj, p); }
            var f = Path.Combine(wyj, k.id + ".wav"); File.WriteAllBytes(f + ".tmp", Wav.Adpcm(naj, 22050)); File.Move(f + ".tmp", f, true); lock (ind) ind[k.id] = new Wpis { T = k.t, Blad = Math.Round(bl, 3), Prob = prob, Sek = Math.Round(naj.Length / 22050.0, 2), Npc = k.npc };
            int i = Interlocked.Increment(ref n1); if (bl > 0.3) Log($"SLABA {k.npc} {k.id} blad {bl:F2}: {k.t}"); if (i % 25 == 0) { Zapisz(); Log($"{i}/{rob.Count}, {sw.Elapsed.TotalMinutes:F1} min, zostalo ok. {sw.Elapsed.TotalHours / i * (rob.Count - i):F1} h"); }
        });
        Zapisz(); var o = ind.Values.ToArray(); Log($"KONIEC nagrano {n1}, razem {o.Length} z {wsz.Count}; blad liter {o.Average(q => q.Blad):P1}; ponad 0,3: {o.Count(q => q.Blad > 0.3)}; powtarzane {o.Count(q => q.Prob > 1)}; {sw.Elapsed.TotalSeconds:F0} s");
        return 0;
    }
    static string Litery(string s) => string.Concat(s.ToLowerInvariant().Where(char.IsLetter));
    static double Odl(string a, string b) { if (a.Length == 0) return 0; var d = Enumerable.Range(0, b.Length + 1).ToArray(); for (int i = 1; i <= a.Length; i++) { int p = d[0]; d[0] = i; for (int j = 1; j <= b.Length; j++) { int q = d[j]; d[j] = Math.Min(Math.Min(d[j] + 1, d[j - 1] + 1), p + (a[i - 1] == b[j - 1] ? 0 : 1)); p = q; } } return d[b.Length] / (double)a.Length; }
    static float[] Wykoncz(float[] x, Profil p) { if (p.Efekt == "poglos") x = Dsp.Reverb(x, 0.45f, 0.72f); double g = p.Glosnosc / Math.Max(Dsp.Rms(x), 1e-5); return x.Select(z => { double v = z * g; return (float)(Math.Abs(v) < 0.6 ? v : Math.Sign(v) * (0.6 + 0.38 * Math.Tanh((Math.Abs(v) - 0.6) / 0.38))); }).ToArray(); }
    static float[] Probka(List<Kwestia> l, double sek) { var o = new List<float>(); foreach (var k in l) { if (o.Count / 22050.0 > sek - 2) break; double g = 0.1 / Dsp.Rms(k.X); o.AddRange(k.X.Select(z => (float)Math.Clamp(z * g, -0.98, 0.98))); o.AddRange(new float[22050 / 5]); } return o.Take((int)(sek * 22050)).ToArray(); }
    public static InferenceSession Sesja(string f, int watki, string zapisz = null) {
        var o = new SessionOptions { IntraOpNumThreads = watki, LogSeverityLevel = OrtLoggingLevel.ORT_LOGGING_LEVEL_ERROR }; if (zapisz != null) { o.OptimizedModelFilePath = zapisz + ".tmp"; o.AddSessionConfigEntry("session.save_model_format", "ORT"); o.GraphOptimizationLevel = GraphOptimizationLevel.ORT_ENABLE_EXTENDED; } if (f.EndsWith(".ort")) o.AddSessionConfigEntry("session.load_model_format", "ORT");
        var s = new InferenceSession(f, o); if (zapisz != null) File.Move(zapisz + ".tmp", zapisz, true); return s;
    }
}

class Tokeny {     // BPE z tokenizer.json; tekst malymi literami i rozlozony (NFKD), tak jak uczono model
    readonly Dictionary<string, int> v; readonly Dictionary<(string, string), int> m = new();
    public Tokeny(string f) { using var j = JsonDocument.Parse(File.ReadAllText(f)); var mo = j.RootElement.GetProperty("model"); v = mo.GetProperty("vocab").EnumerateObject().ToDictionary(p => p.Name, p => p.Value.GetInt32()); int i = 0; foreach (var x in mo.GetProperty("merges").EnumerateArray()) { var p = x.ValueKind == JsonValueKind.Array ? x.EnumerateArray().Select(q => q.GetString()).ToArray() : x.GetString().Split(' '); m[(p[0], p[1])] = i++; } }
    public static string DoMowy(string t) { t = Regex.Replace(t, @"\([^)]*\)", " "); foreach (var (c, s) in new[] { ("2 butel", "dwie butel"), ("2 kiś", "dwie kiś"), ("2 ", "dwa "), ("3 ", "trzy "), ("5 ", "pięć ") }) t = Regex.Replace(t, @"\b" + c, s); return Regex.Replace(t, @"\s+", " ").Trim(); }
    public long[] Koduj(string t, string jezyk) {
        t = Regex.Replace(t, @"\([^)]*\)|[„”""*_\[\]]", " "); t = t.Replace("…", "...").Replace('–', ',').Replace('—', ','); t = Regex.Replace(t, @"\s+", " ").Trim(); if (!".!?,-".Contains(t[^1])) t += "."; t = t.ToLowerInvariant().Normalize(NormalizationForm.FormKD);
        var o = new List<long> { 6563, 255, v[$"[{jezyk}]"] };
        foreach (Match w in Regex.Matches(t, @" |[\w\p{M}]+|[^\w\s\p{M}]+")) { if (w.Value == " ") { o.Add(2); continue; } var c = w.Value.Select(z => z.ToString()).ToList(); while (true) { int bi = -1, br = int.MaxValue; for (int i = 0; i + 1 < c.Count; i++) if (m.TryGetValue((c[i], c[i + 1]), out var r) && r < br) { br = r; bi = i; } if (bi < 0) break; c[bi] += c[bi + 1]; c.RemoveAt(bi + 1); } foreach (var x in c) o.Add(v.GetValueOrDefault(x, 1)); }
        o.AddRange([0, 6561, 6561]); return o.ToArray();
    }
}

class Chatterbox {
    readonly InferenceSession enc, emb, lm; readonly Task<InferenceSession> dec; readonly Tokeny tok; readonly string[] past;
    public record Wzor(DenseTensor<float> Cond, long[] Prompt, DenseTensor<float> Xw, DenseTensor<float> Feat);
    public Chatterbox(string d) { string P(string n) => Path.Combine(d, "onnx", n + ".onnx"); tok = new(Path.Combine(d, "tokenizer.json")); InferenceSession e = null, m = null, l = null; var szybki = P("conditional_decoder")[..^5] + ".ort"; dec = Task.Run(() => File.Exists(szybki) ? Prog.Sesja(szybki, 8) : Prog.Sesja(P("conditional_decoder"), 8, szybki)); Parallel.Invoke(() => e = Prog.Sesja(P("speech_encoder"), 8), () => m = Prog.Sesja(P("embed_tokens"), 1), () => l = Prog.Sesja(P("language_model_q4"), 4)); (enc, emb, lm) = (e, m, l); past = lm.InputMetadata.Keys.Where(k => k.StartsWith("past_key_values")).ToArray(); }
    static DenseTensor<T> K<T>(DisposableNamedOnnxValue v) { var t = v.AsTensor<T>(); return new DenseTensor<T>(t.ToArray(), t.Dimensions); }
    public Wzor Glos(float[] x24) { using var r = enc.Run([NamedOnnxValue.CreateFromTensor("audio_values", new DenseTensor<float>(x24, [1, x24.Length]))]); var l = r.ToList(); return new(K<float>(l[0]), K<long>(l[1]).ToArray(), K<float>(l[2]), K<float>(l[3])); }
    DenseTensor<float> Osadz(long[] id, long[] poz, float ek) { using var r = emb.Run([NamedOnnxValue.CreateFromTensor("input_ids", new DenseTensor<long>(id, [1, id.Length])), NamedOnnxValue.CreateFromTensor("position_ids", new DenseTensor<long>(poz, [1, poz.Length])), NamedOnnxValue.CreateFromTensor("exaggeration", new DenseTensor<float>(new[] { ek }, [1]))]); return K<float>(r[0]); }
    public (float[], bool ucieta) Mow(string t, Wzor g, int los, float ekspresja = 0.5f, double temp = 0.7, float kara = 1.3f) {
        var id = tok.Koduj(t, "pl"); var poz = id.Select((z, i) => z >= 6561 ? 0L : i - 1).ToArray(); var e = Osadz(id, poz, ekspresja); int c = g.Cond.Dimensions[1], h = e.Dimensions[2], dl = c + id.Length; var we = new DenseTensor<float>(g.Cond.ToArray().Concat(e.ToArray()).ToArray(), [1, dl, h]);
        var rnd = new Random(los); var wyj = new List<long> { 6561 }; IDisposableReadOnlyCollection<DisposableNamedOnnxValue> pop = null; int max = Math.Min(1000, 60 + t.Length * 4);
        for (int i = 0; i < max; i++) {
            var inp = new List<NamedOnnxValue> { NamedOnnxValue.CreateFromTensor("inputs_embeds", we), NamedOnnxValue.CreateFromTensor("attention_mask", new DenseTensor<long>(Enumerable.Repeat(1L, dl).ToArray(), [1, dl])) };
            if (pop == null) foreach (var p in past) inp.Add(NamedOnnxValue.CreateFromTensor(p, new DenseTensor<float>([1, 16, 0, 64]))); else foreach (var q in pop.Skip(1)) inp.Add(NamedOnnxValue.CreateFromTensor(q.Name.Replace("present", "past_key_values"), q.AsTensor<float>()));
            var r = lm.Run(inp); pop?.Dispose(); pop = r; var lt = r[0].AsTensor<float>(); int V = lt.Dimensions[2], os = lt.Dimensions[1] - 1; var l = new double[V]; for (int k = 0; k < V; k++) l[k] = lt[0, os, k]; foreach (var z in wyj.Distinct()) l[z] = l[z] < 0 ? l[z] * kara : l[z] / kara;
            double mx = l.Max(); var pr = l.Select(z => Math.Exp((z - mx) / temp)).ToArray(); for (int k = 0; k < V; k++) if (pr[k] < 0.05) pr[k] = 0; double u = rnd.NextDouble() * pr.Sum(); long n = 0; for (int k = 0; k < V; k++) if ((u -= pr[k]) <= 0 && pr[k] > 0) { n = k; break; }
            wyj.Add(n); if (n == 6562) break; we = Osadz([n], [i + 1], ekspresja); dl++;
        }
        pop?.Dispose(); var mowa = wyj.Skip(1).Where(z => z < 6561).ToArray(); var zn = g.Prompt.Concat(mowa).ToArray(); using var w = dec.Result.Run([NamedOnnxValue.CreateFromTensor("speech_tokens", new DenseTensor<long>(zn, [1, zn.Length])), NamedOnnxValue.CreateFromTensor("speaker_embeddings", g.Xw), NamedOnnxValue.CreateFromTensor("speaker_features", g.Feat)]); return (w[0].AsEnumerable<float>().ToArray(), wyj[^1] != 6562);
    }
}
