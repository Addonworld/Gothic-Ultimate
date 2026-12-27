// Obrobka dzwieku: WAV/ADPCM, wysokosc glosu, widmo, modulator (PSOLA + korektor + poglos).
using System.Numerics; using System.Text;

static class Wav {
    static readonly int[] Step = BuildSteps(); static readonly int[] Idx = { -1, -1, -1, -1, 2, 4, 6, 8 };
    static int[] BuildSteps() => new[] { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };

    static int Nibble(int nib, ref int pred, ref int ix) {
        int s = Step[ix], d = s >> 3; if ((nib & 1) != 0) d += s >> 2; if ((nib & 2) != 0) d += s >> 1; if ((nib & 4) != 0) d += s;
        pred = Math.Clamp((nib & 8) != 0 ? pred - d : pred + d, -32768, 32767); ix = Math.Clamp(ix + Idx[nib & 7], 0, 88); return pred;
    }
    public static (float[] s, int rate) Read(byte[] b) {
        int fmt = 0, ch = 1, rate = 0, align = 0, bits = 0;
        for (int p = 12; p + 8 <= b.Length;) {
            var id = Encoding.ASCII.GetString(b, p, 4); int n = (int)Math.Min(BitConverter.ToUInt32(b, p + 4), (uint)(b.Length - p - 8)); p += 8;
            if (id == "fmt ") { fmt = BitConverter.ToUInt16(b, p); ch = BitConverter.ToUInt16(b, p + 2); rate = BitConverter.ToInt32(b, p + 4); align = BitConverter.ToUInt16(b, p + 12); bits = BitConverter.ToUInt16(b, p + 14); }
            if (id == "data") {
                if (fmt == 1 && bits == 16) { var o = new float[n / 2 / ch]; for (int i = 0; i < o.Length; i++) o[i] = BitConverter.ToInt16(b, p + i * 2 * ch) / 32768f; return (o, rate); }
                if (fmt == 0x11 && ch == 1) {
                    var o = new List<float>(n * 2);
                    for (int q = p; q + 4 < p + n; q += align) {
                        int pred = BitConverter.ToInt16(b, q), ix = Math.Clamp((int)b[q + 2], 0, 88); o.Add(pred / 32768f);
                        for (int i = q + 4; i < Math.Min(q + align, p + n); i++) { o.Add(Nibble(b[i] & 15, ref pred, ref ix) / 32768f); o.Add(Nibble(b[i] >> 4, ref pred, ref ix) / 32768f); }
                    }
                    return (o.ToArray(), rate);
                }
                break;
            }
            p += n + (n & 1);
        }
        return (Array.Empty<float>(), 0);
    }
    static byte[] Riff(int fmt, int rate, int align, int bits, int bps, byte[] data, int samples) {
        var m = new MemoryStream(); var w = new BinaryWriter(m); bool ad = fmt != 1; int extra = ad ? 4 + 12 : 0;
        w.Write("RIFF"u8); w.Write(36 + extra + data.Length); w.Write("WAVEfmt "u8); w.Write(ad ? 20 : 16); w.Write((short)fmt); w.Write((short)1); w.Write(rate); w.Write(bps); w.Write((short)align); w.Write((short)bits);
        if (ad) { w.Write((short)2); w.Write((short)((align - 4) * 2 + 1)); w.Write("fact"u8); w.Write(4); w.Write(samples); }
        w.Write("data"u8); w.Write(data.Length); w.Write(data); return m.ToArray();
    }
    public static byte[] Pcm(float[] s, int rate) { var d = new byte[s.Length * 2]; for (int i = 0; i < s.Length; i++) BitConverter.TryWriteBytes(d.AsSpan(i * 2), (short)(Math.Clamp(s[i], -1f, 1f) * 32767)); return Riff(1, rate, 2, 16, rate * 2, d, s.Length); }
    // ten sam format co nagrania w grze: IMA ADPCM, 4 bity
    public static byte[] Adpcm(float[] s, int rate) {
        const int align = 1024; int per = (align - 4) * 2 + 1, blocks = (s.Length + per - 1) / per, ix = 0; var o = new byte[blocks * align]; int S(int i) => i < s.Length ? (int)(Math.Clamp(s[i], -1f, 1f) * 32767) : 0;
        for (int b = 0, i = 0; b < blocks; b++) {
            int q = b * align, pred = S(i++); BitConverter.TryWriteBytes(o.AsSpan(q), (short)pred); o[q + 2] = (byte)ix;
            for (int k = 0; k < (align - 4) * 2; k++) {
                int d = S(i++) - pred, nib = d < 0 ? 8 : 0, st = Step[ix]; d = Math.Abs(d); if (d >= st) { nib |= 4; d -= st; } if (d >= st >> 1) { nib |= 2; d -= st >> 1; } if (d >= st >> 2) nib |= 1;
                Nibble(nib, ref pred, ref ix); o[q + 4 + k / 2] |= (byte)(k % 2 == 0 ? nib : nib << 4);
            }
        }
        return Riff(0x11, rate, align, 4, rate * align / per, o, s.Length);
    }
}

// Archiwum VDF z oryginalnymi nagraniami, tylko do odczytu.
class Vdf {
    readonly string path; public readonly Dictionary<string, (uint off, int len)> Files = new(StringComparer.OrdinalIgnoreCase);
    public Vdf(string p) {
        path = p; using var r = new BinaryReader(File.OpenRead(p)); r.BaseStream.Position = 272; int n = r.ReadInt32(); r.ReadInt32(); r.ReadInt32(); r.ReadInt32(); int root = r.ReadInt32();
        r.BaseStream.Position = root; for (int i = 0; i < n; i++) { var nm = Encoding.ASCII.GetString(r.ReadBytes(64)).TrimEnd(' ', '\0'); uint o = r.ReadUInt32(); int s = r.ReadInt32(); uint t = r.ReadUInt32(); r.ReadUInt32(); if ((t & 0x80000000) == 0) Files[nm] = (o, s); }
    }
    public byte[] Read(string n) { if (!Files.TryGetValue(n, out var e)) return null; using var f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read); f.Position = e.off; var b = new byte[e.len]; f.ReadExactly(b); return b; }
}

static class Dsp {
    public const int R = 22050; public const int Hop = 220, N = 1024;
    public static float[] Resample(float[] x, double ratio) {     // ratio = nowa dlugosc / stara; okno sinc z filtrem przy zmniejszaniu
        int n = (int)(x.Length * ratio); var o = new float[n]; double fc = Math.Min(1, ratio) * 0.95; int w = (int)Math.Ceiling(12 / fc);
        for (int i = 0; i < n; i++) { double c = i / ratio; int a = Math.Max(0, (int)c - w + 1), b = Math.Min(x.Length - 1, (int)c + w); double s = 0, g = 0; for (int j = a; j <= b; j++) { double t = j - c, u = Math.PI * t * fc, k = (Math.Abs(u) < 1e-9 ? 1 : Math.Sin(u) / u) * (0.5 + 0.5 * Math.Cos(Math.PI * t / (w + 1))); s += x[j] * k; g += k; } o[i] = (float)(s / g); }
        return o;
    }
    public static void Fft(Complex[] a, bool inv = false) {
        int n = a.Length; for (int i = 1, j = 0; i < n; i++) { int bit = n >> 1; for (; (j & bit) != 0; bit >>= 1) j ^= bit; j ^= bit; if (i < j) (a[i], a[j]) = (a[j], a[i]); }
        for (int len = 2; len <= n; len <<= 1) { var wl = Complex.FromPolarCoordinates(1, (inv ? 2 : -2) * Math.PI / len); for (int i = 0; i < n; i += len) { var w = Complex.One; for (int k = 0; k < len / 2; k++) { var u = a[i + k]; var v = a[i + k + len / 2] * w; a[i + k] = u + v; a[i + k + len / 2] = u - v; w *= wl; } } }
        if (inv) for (int i = 0; i < n; i++) a[i] /= n;
    }
    static readonly double[] Hann = Enumerable.Range(0, N).Select(i => 0.5 - 0.5 * Math.Cos(2 * Math.PI * i / N)).ToArray();

    // f0 co 10 ms (0 = bezdzwieczne) z autokorelacji liczonej przez FFT, wygladzone mediana
    public static float[] F0(float[] x) {
        int fr = Math.Max(0, (x.Length - N) / Hop + 1); var f = new float[fr]; double peak = Rms(x); int lo = R / 330, hi = R / 62;
        for (int i = 0; i < fr; i++) {
            var a = new Complex[2 * N]; double e = 0; for (int k = 0; k < N; k++) { double v = x[i * Hop + k]; e += v * v; a[k] = v * Hann[k]; }
            if (Math.Sqrt(e / N) < peak * 0.25) continue; Fft(a); for (int k = 0; k < a.Length; k++) { double fz = Math.Min(k, 2 * N - k) * (double)R / (2 * N); a[k] = fz < 900 ? a[k].Magnitude * a[k].Magnitude : 0; } Fft(a, true);
            double r0 = a[0].Real, best = 0; int bl = 0; for (int l = lo; l <= hi; l++) { double c = a[l].Real / r0 / WinCor(l); if (a[l].Real > a[l - 1].Real && a[l].Real >= a[l + 1].Real && c > best * (l > bl * 1.7 ? 1.08 : 1)) { best = c; bl = l; } }
            if (best > 0.5) f[i] = R / (float)bl;
        }
        var m = new float[fr]; for (int i = 0; i < fr; i++) { var v = Enumerable.Range(Math.Max(0, i - 2), Math.Min(fr, i + 3) - Math.Max(0, i - 2)).Select(k => f[k]).Where(z => z > 0).OrderBy(z => z).ToArray(); m[i] = v.Length >= 3 ? v[v.Length / 2] : 0; }
        return m;
    }
    static double[] winCor; static double WinCor(int l) { if (winCor == null) { var w = new double[N]; double z = Hann.Sum(h => h * h); for (int k = 0; k < N; k++) for (int j = 0; j + k < N; j++) w[k] += Hann[j] * Hann[j + k] / z; winCor = w; } return Math.Max(winCor[l], 0.1); }
    public static double Rms(float[] x) { if (x.Length == 0) return 0; var fr = new List<double>(); for (int i = 0; i + 441 <= x.Length; i += 441) { double e = 0; for (int k = 0; k < 441; k++) e += x[i + k] * (double)x[i + k]; fr.Add(e / 441); } if (fr.Count == 0) return 0; fr.Sort(); return Math.Sqrt(fr.Skip(fr.Count / 2).Average()); }

    public const int Bands = 40; public static double BandHz(double b) => 90 * Math.Pow(10000.0 / 90, b / (Bands - 1)); public static double HzBand(double f) => (Bands - 1) * Math.Log(Math.Max(f, 1) / 90) / Math.Log(10000.0 / 90);
    // srednie widmo mowy w pasmach logarytmicznych, dB
    public static double[] Ltas(IEnumerable<float[]> xs) {
        var p = new double[N / 2]; foreach (var x in xs) { double g = Rms(x); if (g == 0) continue; for (int i = 0; i + N <= x.Length; i += N / 2) { var a = new Complex[N]; double e = 0; for (int k = 0; k < N; k++) { e += x[i + k] * (double)x[i + k]; a[k] = x[i + k] * Hann[k]; } if (Math.Sqrt(e / N) < g * 0.3) continue; Fft(a); for (int k = 0; k < N / 2; k++) p[k] += (a[k] / g).Magnitude * (a[k] / g).Magnitude; } }
        var o = new double[Bands]; for (int b = 0; b < Bands; b++) { double f1 = BandHz(b - 1), f2 = BandHz(b + 1), s = 0, w = 0; for (int k = 1; k < N / 2; k++) { double f = k * (double)R / N; double u = 1 - Math.Abs(HzBand(f) - b); if (u > 0) { s += p[k] * u; w += u; } } if (w == 0) { double k = BandHz(b) * N / R; int q = Math.Clamp((int)k, 1, N / 2 - 2); s = p[q] + (p[q + 1] - p[q]) * (k - q); w = 1; } o[b] = 10 * Math.Log10(s / w + 1e-12); }
        return o;
    }
    public static double At(double[] l, double b) { b = Math.Clamp(b, 0, Bands - 1); int i = Math.Min((int)b, Bands - 2); return l[i] + (l[i + 1] - l[i]) * (b - i); }

    // zmiana wysokosci bez zmiany barwy; ratio liczone osobno dla kazdej ramki
    public static float[] Psola(float[] x, Func<float, float> target) {
        var f = F0(x); if (f.Length == 0) return x; float F(int t) => f[Math.Clamp((t - N / 2) / Hop, 0, f.Length - 1)];
        var marks = new List<(int t, int p, bool v)>(); int t = 0;
        while (t < x.Length) {
            float z = F(t); int p = z > 0 ? (int)(R / z) : R / 110; bool v = z > 0;
            if (v) { int a = Math.Max(marks.Count > 0 ? marks[^1].t + p * 3 / 4 : 0, t - p / 4), b = Math.Min(x.Length - 1, t + p / 4); float mx = float.MinValue; int at = t; for (int i = a; i <= b; i++) if (x[i] > mx) { mx = x[i]; at = i; } t = Math.Max(at, marks.Count > 0 ? marks[^1].t + 1 : 0); }
            marks.Add((t, p, v)); t += p;
        }
        var o = new float[x.Length + R / 50]; var w = new float[o.Length]; double ts = marks[0].t; int m = 0;
        while (ts < x.Length) {
            while (m + 1 < marks.Count && Math.Abs(marks[m + 1].t - ts) <= Math.Abs(marks[m].t - ts)) m++;
            var (mt, p, v) = marks[m]; int c = (int)Math.Round(ts); for (int k = -p; k <= p; k++) { int i = mt + k, j = c + k; if (i < 0 || j < 0 || i >= x.Length || j >= o.Length) continue; float h = 0.5f + 0.5f * MathF.Cos(MathF.PI * k / p); o[j] += x[i] * h; w[j] += h; }
            float z = v ? F(mt) : 0; ts += z > 0 ? Math.Max(20, R / target(z)) : p;
        }
        for (int i = 0; i < o.Length; i++) o[i] /= Math.Max(w[i], 0.6f); return o;
    }
    // korektor o charakterystyce zadanej w pasmach (dB), filtr FIR o fazie liniowej
    public static float[] Eq(float[] x, double[] db) {
        const int L = 512; var a = new Complex[L]; for (int k = 0; k < L; k++) { double fz = Math.Min(k, L - k) * (double)R / L; a[k] = Math.Pow(10, At(db, HzBand(fz)) / 20) * (fz < 60 ? 0.3 : 1); } Fft(a, true);
        var h = new float[L]; for (int i = 0; i < L; i++) h[i] = (float)(a[(i + L / 2) % L].Real * (0.5 - 0.5 * Math.Cos(2 * Math.PI * i / L)));
        var o = new float[x.Length]; Array.Reverse(h); for (int i = 0; i < o.Length; i++) { int s = i - L / 2 + 1; if (s >= 0 && s + L <= x.Length) { o[i] = VDot(x.AsSpan(s, L), h); } else { float v = 0; for (int k = 0; k < L; k++) if (s + k >= 0 && s + k < x.Length) v += x[s + k] * h[k]; o[i] = v; } } return o;
    }
    static float VDot(ReadOnlySpan<float> a, ReadOnlySpan<float> b) { var s = Vector<float>.Zero; int n = Vector<float>.Count, i = 0; for (; i + n <= a.Length; i += n) s += new Vector<float>(a[i..]) * new Vector<float>(b[i..]); float r = Vector.Sum(s); for (; i < a.Length; i++) r += a[i] * b[i]; return r; }
    public static float[] Reverb(float[] x, float mix, float fb) {
        var o = new float[x.Length + R]; Array.Copy(x, o, x.Length); var wet = new float[o.Length]; foreach (var d in new[] { 1116, 1277, 1422, 1617 }) { var y = new float[o.Length]; for (int i = 0; i < o.Length; i++) { y[i] = (i < x.Length ? x[i] : 0) + (i >= d ? y[i - d] * fb : 0); wet[i] += y[i] / 4; } }
        for (int i = 0; i < o.Length; i++) o[i] = o[i] * (1 - mix / 2) + wet[i] * mix; return o;
    }
    public static float[] Trim(float[] x) { double g = Rms(x) * 0.06; int a = 0, b = x.Length - 1; while (a < b && Math.Abs(x[a]) < g) a++; while (b > a && Math.Abs(x[b]) < g) b--; a = Math.Max(0, a - R / 25); b = Math.Min(x.Length, b + R / 8); return x[a..b]; }
}
