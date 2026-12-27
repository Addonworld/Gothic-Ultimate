// Barwa glosu z oryginalnych nagran gry: dobor czystych probek i OpenVoice V2. Tylko do prywatnej gry: to glosy prawdziwych aktorow.
using System.Numerics; using System.Text; using System.Text.RegularExpressions; using Microsoft.ML.OnnxRuntime; using Microsoft.ML.OnnxRuntime.Tensors;

class Kwestia { public string Npc, Id; public float[] X; public double F0, Szum; public double Sek => X.Length / 22050.0; }

static class Wzorce {
    static string Nr(string id) => Regex.Match(id, @"_(\d\d)_\d+$") is { Success: true } m ? m.Groups[1].Value : "";
    // postac -> kwestie od najczystszej; gdy postac ma malo materialu, dochodza najblizsze wysokoscia postacie tego samego aktora
    public static Dictionary<string, List<Kwestia>> Zbuduj(string czesc) {
        var v = new Vdf(Path.Combine(czesc, "Data", "Speech.vdf")); var wsz = Directory.GetFiles(Path.Combine(czesc, "pasty", "kwestie"), "*.txt").SelectMany(f => File.ReadLines(f, Encoding.UTF8).Where(l => l.Contains('\t') && l[0] != '#').Select(l => (npc: Path.GetFileNameWithoutExtension(f), id: l.Split('\t')[0].Trim()))).Distinct().ToArray();
        var kw = new List<Kwestia>(); Parallel.ForEach(wsz, new ParallelOptions { MaxDegreeOfParallelism = 24 }, q => { byte[] w; lock (v) w = v.Read(q.id + ".WAV"); if (w == null) return; var (s, r) = Wav.Read(w); var k = Zmierz(r == 22050 ? s : Dsp.Resample(s, 22050.0 / r)); if (k == null) return; k.Npc = q.npc; k.Id = q.id; lock (kw) kw.Add(k); });
        var o = new Dictionary<string, List<Kwestia>>(StringComparer.OrdinalIgnoreCase); foreach (var g in kw.GroupBy(k => Nr(k.Id)).Where(g => g.Key != "")) o["GLOS_" + g.Key] = Czyste(g);
        foreach (var g in wsz.Where(q => !q.npc.StartsWith("GLOS_")).GroupBy(q => q.npc)) {
            var nr = g.GroupBy(q => Nr(q.id)).Where(q => q.Key != "").OrderByDescending(q => q.Count()).FirstOrDefault()?.Key ?? ""; var l = Czyste(kw.Where(k => k.Npc == g.Key && Nr(k.Id) == nr)); double sek = l.Sum(k => k.Sek);
            if (sek < 12) { double f = l.Count > 0 ? l[l.Count / 2].F0 : 0; foreach (var i in kw.Where(k => k.Npc != g.Key && Nr(k.Id) == nr).GroupBy(k => k.Npc).Select(k => Czyste(k)).Where(k => k.Count > 0 && k.Sum(z => z.Sek) > 6).OrderBy(k => f > 0 ? Math.Abs(Math.Log(k[k.Count / 2].F0 / f)) : -k.Sum(z => z.Sek)).ThenBy(k => k[0].Npc, StringComparer.Ordinal)) { l.AddRange(i.Take(8)); if ((sek = l.Sum(k => k.Sek)) > 14) break; } }
            if (l.Count > 0) o[g.Key] = l;
        }
        return o;
    }
    static Kwestia Zmierz(float[] s) {
        var x = Dsp.Trim(s); if (x.Length < 22050 * 1.3 || x.Length > 22050 * 11) return null; var f = Dsp.F0(x).Where(z => z > 0).Order().ToArray(); if (f.Length < 25) return null;
        var e = Enumerable.Range(0, x.Length / 441).Select(i => { double q = 0; for (int k = 0; k < 441; k++) q += x[i * 441 + k] * (double)x[i * 441 + k]; return Math.Sqrt(q / 441); }).Order().ToArray(); return new Kwestia { X = x, F0 = f[f.Length / 2], Szum = e[e.Length / 20] / Math.Max(1e-6, e[e.Length * 8 / 10]) };
    }
    static List<Kwestia> Czyste(IEnumerable<Kwestia> k) { var l = k.OrderBy(q => q.F0).ToList(); if (l.Count == 0) return l; double med = l[l.Count / 2].F0; return l.Where(q => Math.Abs(Math.Log(q.F0 / med)) < 0.18).OrderBy(q => q.Sek < 2.5 ? 1 : 0).ThenBy(q => q.Szum).ThenBy(q => q.Id, StringComparer.Ordinal).Take(40).ToList(); }
}

class OpenVoice {
    readonly InferenceSession enc, conv; const int N = 1024, H = 256; static readonly float[] Win = Enumerable.Range(0, N).Select(i => (float)(0.5 - 0.5 * Math.Cos(2 * Math.PI * i / N))).ToArray();
    static InferenceSession Sesja(string f, int watki) => new(f, new SessionOptions { IntraOpNumThreads = watki, LogSeverityLevel = OrtLoggingLevel.ORT_LOGGING_LEVEL_ERROR });
    public OpenVoice(string d, int watki) { enc = Sesja(Path.Combine(d, "ref_encoder.onnx"), 4); conv = Sesja(Path.Combine(d, "converter.onnx"), watki); }
    static float[,] Widmo(float[] w) {
        int p = (N - H) / 2; var x = new float[w.Length + 2 * p]; Array.Copy(w, 0, x, p, w.Length); for (int i = 0; i < p; i++) { x[p - 1 - i] = w[i + 1]; x[p + w.Length + i] = w[w.Length - 2 - i]; }
        int n = 1 + (x.Length - N) / H; var s = new float[513, n]; Parallel.For(0, n, t => { var c = new Complex[N]; for (int i = 0; i < N; i++) c[i] = x[t * H + i] * Win[i]; Dsp.Fft(c); for (int k = 0; k < 513; k++) s[k, t] = (float)Math.Sqrt(c[k].Real * c[k].Real + c[k].Imaginary * c[k].Imaginary + 1e-6); }); return s;
    }
    static DenseTensor<float> T(float[] d, params int[] w) => new(d, w);
    float[] Osadz(float[] w) { var s = Widmo(w); int n = s.GetLength(1); var t = new float[n * 513]; for (int i = 0; i < n; i++) for (int k = 0; k < 513; k++) t[i * 513 + k] = s[k, i]; using var r = enc.Run([NamedOnnxValue.CreateFromTensor("spec", T(t, 1, n, 513))]); return r[0].AsEnumerable<float>().ToArray(); }
    public float[] Srednia(IEnumerable<float[]> xs) { var l = xs.Select(Osadz).ToList(); return Enumerable.Range(0, 256).Select(i => l.Average(e => e[i])).ToArray(); }
    public float[] Zamien(float[] w, float[] zr, float[] cel) {
        int dl = w.Length; if (dl < 11025) Array.Resize(ref w, 11025); var s = Widmo(w); int n = s.GetLength(1); var t = new float[513 * n]; Buffer.BlockCopy(s, 0, t, 0, t.Length * 4); var rnd = new Random(1); var sz = new float[192 * n]; for (int i = 0; i < sz.Length; i++) sz[i] = (float)(Math.Sqrt(-2 * Math.Log(1 - rnd.NextDouble())) * Math.Cos(2 * Math.PI * rnd.NextDouble()));
        using var r = conv.Run([NamedOnnxValue.CreateFromTensor("spec", T(t, 1, 513, n)), NamedOnnxValue.CreateFromTensor("noise", T(sz, 1, 192, n)), NamedOnnxValue.CreateFromTensor("src_se", T(zr, 1, 256, 1)), NamedOnnxValue.CreateFromTensor("tgt_se", T(cel, 1, 256, 1))]); var y = r[0].AsEnumerable<float>().ToArray(); return y.Length > dl ? y[..dl] : y;
    }
}
