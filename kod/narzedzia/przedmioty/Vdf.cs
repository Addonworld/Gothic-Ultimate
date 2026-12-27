// Spis i odczyt plikow gry z archiwow VDF oraz z folderu _work
class Pliki {
    public readonly Dictionary<string, (string vdf, uint gdzie, uint ile, uint czas)> P = new(StringComparer.OrdinalIgnoreCase);
    public Pliki(string gra) {
        foreach (var f in Directory.GetFiles(Path.Combine(gra, "Data"), "*.vdf")) {
            using var r = new BinaryReader(File.OpenRead(f)); r.BaseStream.Seek(272, SeekOrigin.Begin); uint n = r.ReadUInt32(); r.ReadUInt32(); uint czas = r.ReadUInt32(); r.ReadUInt32(); uint kat = r.ReadUInt32(); r.BaseStream.Seek(kat, SeekOrigin.Begin);
            for (uint i = 0; i < n; i++) { var nazwa = Dat.L1.GetString(r.ReadBytes(64)).Trim(); uint g = r.ReadUInt32(), d = r.ReadUInt32(), typ = r.ReadUInt32(); r.ReadUInt32(); if ((typ & 0x80000000) == 0 && (!P.TryGetValue(nazwa, out var s) || s.czas < czas)) P[nazwa] = (f, g, d, czas); }
        }
        foreach (var f in Directory.GetFiles(Path.Combine(gra, "_work"), "*", SearchOption.AllDirectories)) P[Path.GetFileName(f)] = (f, 0, (uint)new FileInfo(f).Length, uint.MaxValue);
    }
    public byte[] Czytaj(string n) { var (f, g, d, _) = P[n]; using var s = File.OpenRead(f); s.Seek(g, SeekOrigin.Begin); var b = new byte[d]; s.ReadExactly(b); return b; }
}
