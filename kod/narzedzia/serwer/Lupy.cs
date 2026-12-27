// Lista przejetych i wymienionych rzeczy, ten sam plik co u gracza-hosta (multi_lupy.txt). Nic z niej nie znika
using System.Globalization; using System.Text;

record Lup(ulong Id, long Czas, int Czesc, ulong Ofiara, ulong Zbojca, string OfiaraNick, string ZbojcaNick, List<(string n, uint ile)> Rzeczy) {
    public static Lup Czytaj(ref Czytaj r) {
        var id = r.U64(); var t = (long)r.U64(); int cz = r.I32(); ulong o = r.U64(), z = r.U64(); string on = r.Str(), zn = r.Str(); int ile = r.U16(); var l = new List<(string, uint)>(); for (int i = 0; i < ile && r.Ok; i++) { var n = r.Str(); l.Add((n, r.U32())); }
        return !r.Ok || id == 0 || o == 0 || z == 0 || o == z ? null : new(id, t, cz, o, z, on, zn, l);
    }
    public Pisz Zapisz(Pisz w) { w.U64(Id).U64((ulong)Czas).I32(Czesc).U64(Ofiara).U64(Zbojca).Str(OfiaraNick).Str(ZbojcaNick).U16(Rzeczy.Count); foreach (var (n, i) in Rzeczy) w.Str(n).U32(i); return w; }
}

class Lupy {
    readonly string plik; public readonly List<Lup> Lista = []; readonly HashSet<ulong> id = [];
    public Lupy(string plik) {
        this.plik = plik; if (!File.Exists(plik)) return;
        foreach (var l in File.ReadLines(plik, Encoding.Latin1)) {
            var p = l.Split(' ', StringSplitOptions.RemoveEmptyEntries); if (p.Length == 0) continue;
            try { var h = NumberStyles.HexNumber; int ile = int.Parse(p[7]); var r = new List<(string, uint)>(); for (int i = 0; i < ile; i++) r.Add((p[8 + 2 * i], uint.Parse(p[9 + 2 * i]))); var x = new Lup(ulong.Parse(p[0], h), long.Parse(p[3]), int.Parse(p[4]), ulong.Parse(p[1], h), ulong.Parse(p[2], h), p[5], p[6], r); if (x.Id != 0 && id.Add(x.Id)) Lista.Add(x); }
            catch (Exception e) when (e is FormatException or OverflowException or IndexOutOfRangeException) { Dziennik.Pisz("uszkodzona linia w " + plik); }
        }
    }
    static string Slowo(string s) { s = string.Concat(s.Select(c => c <= ' ' ? '_' : c)); return s == "" ? "_" : s; }
    public bool Dodaj(Lup r) {
        if (!id.Add(r.Id)) return false; Lista.Add(r); var s = new StringBuilder($"{r.Id:x} {r.Ofiara:x} {r.Zbojca:x} {r.Czas} {r.Czesc} {Slowo(r.OfiaraNick)} {Slowo(r.ZbojcaNick)} {r.Rzeczy.Count}"); foreach (var (n, i) in r.Rzeczy) s.Append($" {Slowo(n)} {i}");
        try { File.AppendAllText(plik, s.Append('\n').ToString(), Encoding.Latin1); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { Dziennik.Pisz("nie moge zapisac " + plik + ": " + e.Message); } return true;
    }
}
