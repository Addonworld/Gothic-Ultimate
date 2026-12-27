// Skompilowane skrypty Daedalus (GOTHIC.DAT): odczyt, dopisywanie, zapis.
using System.Text;
class Sym {
    public string N = ""; public bool Nazwa; public int Vary; public uint Prop; public int[] Zrodlo = new int[5]; public byte[] Dane = []; public int Adres, Rodzic = -1, Idx;
    public int Ile => (int)(Prop & 0xFFF); public int Typ => (int)(Prop >> 12 & 0xF); public int Flagi => (int)(Prop >> 16 & 0x3F);
    public bool Const => (Flagi & 1) != 0; public bool Pole => (Flagi & 4) != 0; public bool Ext => (Flagi & 8) != 0;
    public Sym Kopia() => new() { N = N, Nazwa = Nazwa, Vary = Vary, Prop = Prop, Zrodlo = Zrodlo, Dane = Dane, Adres = Adres, Rodzic = Rodzic };
}
class Dat {
    public static readonly Encoding L1 = Encoding.Latin1; public byte Wersja; public List<uint> Sort = new(); public List<Sym> S = new(); public byte[] Kod; public Dictionary<string, Sym> Nazwy = new(); public SortedDictionary<int, Sym> Adresy = new(); int[] adr;
    public const int FLOAT = 1, INT = 2, STR = 3, CLASS = 4, FUNC = 5, PROTO = 6, INST = 7;
    public Dat(string f) {
        using var r = new BinaryReader(File.OpenRead(f)); Wersja = r.ReadByte(); int n = r.ReadInt32(); for (int i = 0; i < n; i++) Sort.Add(r.ReadUInt32());
        byte[] Linia() { var o = new List<byte>(); byte b; while ((b = r.ReadByte()) != 10) o.Add(b); return o.ToArray(); }
        for (int i = 0; i < n; i++) {
            var s = new Sym { Idx = i, Nazwa = r.ReadUInt32() != 0 }; if (s.Nazwa) s.N = L1.GetString(Linia()); s.Vary = r.ReadInt32(); s.Prop = r.ReadUInt32(); for (int j = 0; j < 5; j++) s.Zrodlo[j] = r.ReadInt32();
            if (!s.Pole) switch (s.Typ) { case FLOAT: case INT: s.Dane = r.ReadBytes(4 * s.Ile); break; case STR: { var m = new List<byte>(); for (int j = 0; j < s.Ile; j++) { m.AddRange(Linia()); m.Add(10); } s.Dane = m.ToArray(); break; } case CLASS: case FUNC: case PROTO: case INST: s.Adres = r.ReadInt32(); break; }
            s.Rodzic = r.ReadInt32(); S.Add(s); if (s.Nazwa) Nazwy.TryAdd(s.N.ToUpperInvariant(), s); if (Kodowy(s)) Adresy.TryAdd(s.Adres, s);
        }
        Kod = r.ReadBytes(r.ReadInt32()); if (r.BaseStream.Position != r.BaseStream.Length) throw new Exception("nadmiar danych w " + f); adr = Adresy.Keys.ToArray();
    }
    public static bool Kodowy(Sym s) => !s.Pole && !s.Ext && s.Adres >= 0 && (s.Typ == PROTO || (s.Typ is INST or FUNC && s.Const));
    public int Koniec(int a) { int i = Array.BinarySearch(adr, a + 1); if (i < 0) i = ~i; return i < adr.Length ? adr[i] : Kod.Length; }
    public Sym Korzen(Sym s) { while (s.Rodzic >= 0) s = S[s.Rodzic]; return s; }
    public IEnumerable<(int p, byte op, int arg, byte ix)> Instr(int a, int k) { while (a < k) { int p = a; byte op = Kod[a++], ix = 0; int arg = 0; if (op is 61 or 62 or 64 or 65 or 67 or 75 or 76 or 80 or 245) { arg = BitConverter.ToInt32(Kod, a); a += 4; } if (op == 245) ix = Kod[a++]; yield return (p, op, arg, ix); } }
    public static void Pokaz(string f, string[] co) {
        var d = new Dat(f); foreach (var c in co) foreach (var s in d.S.Where(x => x.N.Equals(c, StringComparison.OrdinalIgnoreCase))) {
            Console.WriteLine($"== {s.Idx} {s.N} typ {s.Typ} ile {s.Ile} rodzic {(s.Rodzic >= 0 ? d.S[s.Rodzic].N : "-")}"); if (s.Typ == INT) { Console.WriteLine(string.Join(",", Enumerable.Range(0, s.Dane.Length / 4).Select(i => BitConverter.ToInt32(s.Dane, i * 4)))); continue; } if (s.Typ == STR) { Console.WriteLine(L1.GetString(s.Dane).Replace("\n", "|")); continue; } if (!Kodowy(s)) continue;
            foreach (var (p, op, arg, ix) in d.Instr(s.Adres, d.Koniec(s.Adres))) Console.WriteLine($"  {p} {op} {(op is 61 ? d.Adresy.GetValueOrDefault(arg)?.N : op is 62 or 65 or 67 or 80 or 245 ? d.S[arg].N + (d.S[arg].Const && d.S[arg].Typ is INT or STR && d.S[arg].Ile == 1 && !d.S[arg].Pole ? " = " + (d.S[arg].Typ == INT ? BitConverter.ToInt32(d.S[arg].Dane) : L1.GetString(d.S[arg].Dane).Trim()) : "") : op == 64 && arg > 5000 && arg < d.S.Count && d.S[arg].Typ == INST ? arg + " " + d.S[arg].N : op is 64 or 75 or 76 ? arg : "")} {(op == 245 ? ix : "")}");
            }
    }
    public void Zapisz(string f) {
        using var w = new BinaryWriter(File.Create(f)); w.Write(Wersja); w.Write(S.Count); foreach (var x in Sort) w.Write(x);
        foreach (var s in S) { w.Write(s.Nazwa ? 1 : 0); if (s.Nazwa) { w.Write(L1.GetBytes(s.N)); w.Write((byte)10); } w.Write(s.Vary); w.Write(s.Prop); foreach (var z in s.Zrodlo) w.Write(z); if (!s.Pole) { if (s.Typ is FLOAT or INT or STR) w.Write(s.Dane); else if (s.Typ is CLASS or FUNC or PROTO or INST) w.Write(s.Adres); } w.Write(s.Rodzic); }
        w.Write(Kod.Length); w.Write(Kod);
    }
}
