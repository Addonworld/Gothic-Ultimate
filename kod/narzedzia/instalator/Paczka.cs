// Pliki gry dolozone na koncu samego instalatora, zeby wystarczyl jeden plik.
// uklad: program, pliki, spis, stopka (poczatek plikow, miejsce i dlugosc spisu, skrot spisu, znak)
using System.IO.Compression; using System.Security.Cryptography; using System.Text;

record Plik(string Nazwa, long Dlugosc, DateTime Czas, long Miejsce, long Spakowany, bool Skompresowany, byte[] Skrot, string Zrodlo);

static class Paczka {
    static readonly byte[] Znak = Encoding.ASCII.GetBytes("GUPACZKA"); const int Stopka = 8 + 8 + 4 + 32 + 8; static List<Plik> spis;
    public static readonly string Folder = AppContext.BaseDirectory;
    static string Ja => Environment.ProcessPath;
    public static bool Jest => Spis().Count > 0;

    public static List<Plik> Spis() => spis ??= Czytaj(Ja) ?? [];
    // modele AI nie mieszcza sie w programie (Windows uruchamia do 4 GB), leza obok niego jako osobne paczki; spis null = uszkodzona
    public static List<(string plik, List<Plik> spis)> Dodatki() { var w = new List<(string, List<Plik>)>(); foreach (var f in Directory.GetFiles(Folder, "Gothic Ultimate - *.pak")) { List<Plik> s; try { s = Czytaj(f); } catch (Exception e) when (e is InvalidDataException or IOException or UnauthorizedAccessException) { s = null; } w.Add((Path.GetFileName(f), s?.Select(p => p with { Zrodlo = f }).ToList())); } return w; }
    static List<Plik> Z(string kat) => new DirectoryInfo(kat).EnumerateFiles("*", SearchOption.AllDirectories).OrderBy(f => f.FullName, StringComparer.OrdinalIgnoreCase).Select(f => new Plik(Path.GetRelativePath(kat, f.FullName), f.Length, f.LastWriteTimeUtc, 0, 0, false, null, f.FullName)).ToList();
    static (long poczatek, long spis, int ile, byte[] skrot)? Koniec(FileStream f) {
        if (f.Length < Stopka) return null; f.Position = f.Length - Stopka; using var r = new BinaryReader(f, Encoding.UTF8, true); var w = (r.ReadInt64(), r.ReadInt64(), r.ReadInt32(), r.ReadBytes(32)); return r.ReadBytes(8).AsSpan().SequenceEqual(Znak) ? w : null;
    }
    static List<Plik> Czytaj(string exe) {
        using var f = File.OpenRead(exe); if (Koniec(f) is not { } k) return null; if (k.spis + k.ile + Stopka != f.Length) throw new InvalidDataException(Zly); f.Position = k.spis; var b = new byte[k.ile]; f.ReadExactly(b); if (!SHA256.HashData(b).AsSpan().SequenceEqual(k.skrot)) throw new InvalidDataException(Zly);
        using var r = new BinaryReader(new MemoryStream(b)); var w = new List<Plik>(); for (int n = r.ReadInt32(); n > 0; n--) w.Add(new(r.ReadString(), r.ReadInt64(), new DateTime(r.ReadInt64(), DateTimeKind.Utc), r.ReadInt64(), r.ReadInt64(), r.ReadBoolean(), r.ReadBytes(32), null)); return w;
    }
    public const string Zly = "Plik instalatora jest uszkodzony albo niepełny. Skopiuj lub pobierz go jeszcze raz.";

    public static void Wypakuj(Plik p, string cel, CancellationToken ct) {
        using var z = File.OpenRead(p.Zrodlo ?? Ja); z.Position = p.Miejsce; using Stream s = p.Skompresowany ? new DeflateStream(z, CompressionMode.Decompress) : z; using var h = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        using (var c = File.Create(cel)) { var b = new byte[1 << 20]; long reszta = p.Dlugosc; while (reszta > 0) { ct.ThrowIfCancellationRequested(); int n; try { n = s.Read(b, 0, (int)Math.Min(b.Length, reszta)); } catch (InvalidDataException) { n = 0; } if (n == 0) throw new InvalidDataException(Zly); c.Write(b, 0, n); h.AppendData(b, 0, n); reszta -= n; } }
        if (p.Skrot != null && !h.GetHashAndReset().AsSpan().SequenceEqual(p.Skrot)) { File.Delete(cel); throw new InvalidDataException(Zly); }
    }

    // --spakuj <folder pliki> <wynik.exe>: ten sam program z dolozonymi plikami
    public static string Spakuj(string kat, string wynik) {
        var pliki = Z(kat); if (pliki.Count == 0) throw new Exception("pusty folder " + kat); var nowy = wynik + ".nowy"; var gotowe = new List<Plik>(); long razem;
        bool program = !wynik.EndsWith(".pak", StringComparison.OrdinalIgnoreCase); using (var c = File.Create(nowy)) {
            if (program) using (var f = File.OpenRead(Ja)) { long dl = Koniec(f) is { } k ? k.poczatek : f.Length; f.Position = 0; var b = new byte[1 << 20]; while (dl > 0) { int n = f.Read(b, 0, (int)Math.Min(b.Length, dl)); if (n == 0) throw new EndOfStreamException(); c.Write(b, 0, n); dl -= n; } }
            long poczatek = c.Position; foreach (var (p, d, komp, sk) in pliki.AsParallel().AsOrdered().WithDegreeOfParallelism(6).WithMergeOptions(ParallelMergeOptions.NotBuffered).Select(Zgniec)) { gotowe.Add(p with { Dlugosc = sk.dl, Miejsce = c.Position, Spakowany = sk.h == null ? sk.dl : d.Length, Skompresowany = komp, Skrot = sk.h ?? Przepisz(p.Zrodlo, c) }); c.Write(d.Span); }
            var m = new MemoryStream(); var w = new BinaryWriter(m); w.Write(gotowe.Count); foreach (var p in gotowe) { w.Write(p.Nazwa); w.Write(p.Dlugosc); w.Write(p.Czas.Ticks); w.Write(p.Miejsce); w.Write(p.Spakowany); w.Write(p.Skompresowany); w.Write(p.Skrot); } var s = m.ToArray();
            long spisOd = c.Position; c.Write(s); var e = new BinaryWriter(c); e.Write(poczatek); e.Write(spisOd); e.Write(s.Length); e.Write(SHA256.HashData(s)); e.Write(Znak); e.Flush(); razem = c.Length;
        }
        if (program && razem >= 4L << 30) { File.Delete(nowy); throw new Exception($"wynik ma {razem / 1e9:0.0} GB, a Windows uruchamia programy do 4 GB"); } File.Move(nowy, wynik, true); return $"{gotowe.Count} plikow, {gotowe.Sum(p => p.Dlugosc) / 1048576} MB -> {razem / 1048576} MB: {wynik}";
    }
    // bardzo duzy plik idzie kawalkami, bez zgniatania
    static byte[] Przepisz(string z, Stream c) { using var f = File.OpenRead(z); using var h = IncrementalHash.CreateHash(HashAlgorithmName.SHA256); var b = new byte[1 << 20]; for (int n; (n = f.Read(b, 0, b.Length)) > 0; ) { c.Write(b, 0, n); h.AppendData(b, 0, n); } return h.GetHashAndReset(); }
    static (Plik p, ReadOnlyMemory<byte> d, bool komp, (long dl, byte[] h)) Zgniec(Plik p) {
        if (p.Dlugosc > 1L << 30) return (p, default, false, (p.Dlugosc, null)); var a = File.ReadAllBytes(p.Zrodlo); var sk = ((long)a.Length, SHA256.HashData(a)); ReadOnlyMemory<byte> K(int od, int ile) { var m = new MemoryStream(); using (var z = new DeflateStream(m, CompressionLevel.Optimal, true)) z.Write(a, od, ile); return m.GetBuffer().AsMemory(0, (int)m.Length); }
        if (a.Length > 16 << 20 && K(a.Length / 2, 4 << 20).Length > (4 << 20) * 0.97) return (p, a, false, sk); var g = K(0, a.Length); return g.Length < a.Length * 0.97 ? (p, g, true, sk) : (p, a, false, sk);
    }
}
