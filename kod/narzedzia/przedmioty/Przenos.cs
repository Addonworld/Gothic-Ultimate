// Kopiuje przedmioty czesci 1 do skryptow czesci 2 jako G1_<nazwa>, razem z funkcjami, ktorych uzywaja. Niczego istniejacego nie zmienia.
// Wstecz: przedmioty czesci 2 do skryptow czesci 1 jako G2_<nazwa>.
partial class Przenos(Dat a, Dat b, bool wstecz = false) {
    readonly HashSet<string> wspolne = Wspolne.Z1.Select(x => wstecz ? x.Value : x.Key).ToHashSet();
    static readonly string[] Silnik = ["ITEM_", "DAM_", "ATR_", "MAT_", "PROT_", "GIL_", "ITM_TEXT", "TRUE", "FALSE", "INV_"];
    readonly Dictionary<int, int> mapa = new(), adresy = new(); readonly List<byte> kod = new(b.Kod); readonly Queue<(int stary, int nowy)> doKodu = new(); public readonly Dictionary<string, HashSet<string>> Uwagi = new(); public readonly SortedDictionary<string, int> Uzyte = new(); string teraz = "";
    void Uwaga(string t) { if (!Uwagi.TryGetValue(t, out var h)) Uwagi[t] = h = new(); h.Add(teraz); }
    Sym B(string n) => b.Nazwy.GetValueOrDefault(n.ToUpperInvariant());
    static readonly System.Text.Encoding C1250 = System.Text.CodePagesEncodingProvider.Instance.GetEncoding(1250); public static byte[] Cp(string s) => C1250.GetBytes(s);
    string Przed => wstecz ? "G2_" : "G1_"; string Nowa(string n) => n[0] == '\xFF' ? "\xFF" + Przed + n[1..] : Przed + n;
    int Dodaj(Sym s, string n) { var k = s.Kopia(); k.N = n; k.Nazwa = true; if (miejsca.Remove(n.ToUpperInvariant(), out var mi)) { k.Idx = mi; b.S[mi] = k; b.Nazwy[n.ToUpperInvariant()] = k; return mi; } k.Idx = b.S.Count; b.S.Add(k); b.Nazwy[n.ToUpperInvariant()] = k; b.Sort.Add((uint)k.Idx); return k.Idx; }
    static bool Rowne(Sym x, Sym y) => x.Typ == y.Typ && x.Ile == y.Ile && x.Dane.AsSpan().SequenceEqual(y.Dane);

    int Sy(int i) {
        if (i < 0) return i; if (mapa.TryGetValue(i, out var m)) return m; var s = a.S[i]; var t = B(s.N); if (Szczegolny(s, t) is int w) return mapa[i] = w;
        if (s.Pole || s.Typ == Dat.CLASS || s.Ext || (s.Typ == Dat.INST && !s.Const) || s.N.StartsWith("$")) { if (t == null && s.Ext && !s.Pole) { Uwaga("dopisana funkcja silnika: " + s.N); int e = mapa[i] = Dodaj(s, s.N); for (int j = i + 1; j < a.S.Count && a.S[j].N.StartsWith(s.N + ".", StringComparison.OrdinalIgnoreCase); j++) mapa[j] = Dodaj(a.S[j], a.S[j].N); return e; }
            if (t == null) { Uwaga("brak w drugiej czesci: " + s.N); return mapa[i] = -1; } return mapa[i] = t.Idx; }
        if (s.Typ is Dat.INT or Dat.FLOAT or Dat.STR) {
            if (t != null && s.Const && s.N[0] != '\xFF' && (Rowne(s, t) || Silnik.Any(p => s.N.StartsWith(p, StringComparison.OrdinalIgnoreCase)))) { if (!Rowne(s, t)) Uwaga("inna wartosc, biore z czesci 2: " + s.N); return mapa[i] = t.Idx; }
            return mapa[i] = Dodaj(s, Nowa(s.N));
        }
        return Kodowy(s);
    }
    Dictionary<string, string> Zamiast => wstecz ? Wstecz : Naprzod; static readonly Dictionary<string, string> Wstecz = Wspolne.Z1.GroupBy(x => x.Value).ToDictionary(g => g.Key, g => g.First().Key);
    static readonly Dictionary<string, string> Naprzod = new() { ["ITMINUGGET"] = "ITMI_NUGGET", ["ITAMARROW"] = "ITRW_ARROW", ["ITAMBOLT"] = "ITRW_BOLT", ["ITKELOCKPICK"] = "ITKE_LOCKPICK" };
    int Kodowy(Sym s) {
        if (mapa.TryGetValue(s.Idx, out var m)) return m; if (Zamiast.TryGetValue(s.N.ToUpperInvariant(), out var za)) return mapa[s.Idx] = B(za).Idx; if (Szczegolny(s, B(s.N)) is int w) return mapa[s.Idx] = w; if (s.Adres < 0) { Uwaga("bez kodu: " + s.N); return mapa[s.Idx] = -1; }
        if (s.Rodzic >= 0 && a.S[s.Rodzic].Typ == Dat.PROTO) Sy(s.Rodzic);     // wzorzec przed instancja, tak szuka ich silnik
        int n = mapa[s.Idx] = Dodaj(s, Nowa(s.N)); for (int j = s.Idx + 1; j < a.S.Count && a.S[j].N.StartsWith(s.N + ".", StringComparison.OrdinalIgnoreCase); j++) mapa[j] = Dodaj(a.S[j], Nowa(a.S[j].N));     // parametry musza lezec tuz za funkcja
        if (s.Typ == Dat.FUNC && teraz is "czary" or "umiejetnosci") DoCzarow.Add(s.N + "<" + kopiowana); doKodu.Enqueue((s.Idx, n)); skad[s.Idx] = kopiowana; return n;
    }
    void Kopiuj(int stary, int nowy) {
        var s = a.S[stary]; kopiowana = s.N; wolaly = Skad(stary); b.S[nowy].Rodzic = s.Rodzic < 0 ? -1 : Sy(s.Rodzic); int p0 = s.Adres, k0 = a.Koniec(p0), baza = kod.Count; var ins = a.Instr(p0, k0).ToList(); b.S[nowy].Adres = baza; adresy[p0] = baza; kod.AddRange(a.Kod[p0..k0]);
        void Pisz(int p, int v) { var q = BitConverter.GetBytes(v); for (int j = 0; j < 4; j++) kod[baza + p - p0 + 1 + j] = q[j]; }
        if (Puste.Contains(s.N.ToUpperInvariant())) { for (int j = 0; j < 2 * s.Ile; j++) if (ins[j].op == 67) Pisz(ins[j].p, Sy(ins[j].arg)); kod.RemoveRange(baza + ins[2 * s.Ile].p - p0, kod.Count - (baza + ins[2 * s.Ile].p - p0)); kod.Add(60); return; }
        var puste = new HashSet<int>(); var lit = Litery(s); bool bezUzycia = Enumerable.Range(1, Math.Max(0, ins.Count - 1)).Any(j => ins[j].op == 65 && a.S[ins[j].arg].N.Equals("C_ITEM.ON_STATE", StringComparison.OrdinalIgnoreCase) && ins[j - 1].op == 64 && Rusza(ins[j - 1].arg));     // nic by nie dalo, wiec nie da sie zuzyc na darmo
        if (s.N.ToUpperInvariant() is "B_ADDFIGHTSKILL" or "B_RAISEFIGHTTALENT") for (int j = 3; j < ins.Count; j++) if (ins[j].op == 62 && a.S[ins[j].arg].N.ToUpperInvariant() == "NPC_SETTALENTSKILL") for (int q = j - 3; q <= j; q++) { puste.Add(q); for (int z = ins[q].p; z < ins[j].p + 5; z++) kod[baza + z - p0] = 45; }     // stopien wyszkolenia zostaje taki, jaki ma bohater
        if (s.Typ is Dat.INST or Dat.PROTO) for (int j = 0, od = 0; j < ins.Count; j++) {
            if (ins[j].op is 61 or 62 or 60 or 75 or 76) { od = j + 1; continue; } if (ins[j].op is not (9 or (>= 19 and <= 22) or (>= 70 and <= 74))) continue; var pole = a.S[ins[j - 1].arg]; var nz = pole.N.ToUpperInvariant();
            void Wstaw(byte co, int ile) { if (j - od != 2) throw new Exception("zlozona wartosc: " + s.N + " " + nz); puste.Add(od); kod[baza + ins[od].p - p0] = co; Pisz(ins[od].p, ile); }
            if (pole.Pole && B(pole.N) == null || nz == "C_ITEM.SCEMENAME" && bezUzycia) for (int q = od; q <= j; q++) { puste.Add(q); int kq = q + 1 < ins.Count ? ins[q + 1].p : k0; for (int z = ins[q].p; z < kq; z++) kod[baza + z - p0] = 45; }
            else if (wstecz && nz == "C_ITEM.VALUE" && s.N.Equals("ITMI_GOLD", StringComparison.OrdinalIgnoreCase)) Wstaw(64, 0);     // zloto nie jest waluta w Kolonii
            od = j + 1;
        }
        for (int j = 0; j < ins.Count; j++) {
            if (puste.Contains(j)) continue; var (p, op, arg, ix) = ins[j]; var dalej = j + 1 < ins.Count && ins[j + 1].op is 65 or 245 ? a.S[ins[Math.Min(j + 1, ins.Count - 1)].arg].N : "";
            switch (op) {
                case 245 when a.S[arg].N.Equals("C_NPC.AIVAR", StringComparison.OrdinalIgnoreCase): Pisz(p, Sy(arg)); kod[baza + p - p0 + 5] = Pamiec(ix); break;
                case 65 when a.S[arg].N.Equals("C_NPC.AIVAR", StringComparison.OrdinalIgnoreCase): Uwaga("aivar 0 bez zmian w " + s.N); Pisz(p, Sy(arg)); break;
                case 65 or 67 or 80 or 245: Pisz(p, Sy(arg)); break;
                case 62: Uzyte[a.S[arg].N] = Uzyte.GetValueOrDefault(a.S[arg].N) + 1; Pisz(p, Sy(arg)); break;
                case 75 or 76: Pisz(p, arg - p0 + baza); break;
                case 61: { var f = a.Adresy[arg]; int nf = Kodowy(f); skoki.Add((baza + p - p0 + 1, nf)); break; }
                case 64 when dalej is ("C_ITEM.ON_STATE" or "C_ITEM.ON_EQUIP" or "C_ITEM.ON_UNEQUIP") && Rusza(arg): Uwaga("bez funkcji, bo rusza fabule: " + a.S[arg].N + " (" + Powod(arg) + ")"); for (int q = p; q <= ins[j + 2].p; q++) kod[baza + q - p0] = 45; j += 2; break;
                case 64 when dalej == "C_ITEM.OWNER": Pisz(p, -1); break;
                case 64 when lit.TryGetValue(j, out var ls): Pisz(p, Sy(ls)); break;
                case 64 when dalej is "C_ITEM.ON_STATE" or "C_ITEM.ON_EQUIP" or "C_ITEM.ON_UNEQUIP" or "C_ITEM.MAGIC": Pisz(p, Sy(arg)); break;
                case 64 when dalej == "C_ITEM.MUNITION": { if (wstecz) { Pisz(p, Sy(arg)); break; } var n = a.S[arg].N.ToUpperInvariant() == "ITAMBOLT" ? "ITRW_BOLT" : "ITRW_ARROW"; Pisz(p, B(n).Idx); break; }
            }
        }
    }
    readonly List<(int gdzie, int sym)> skoki = new(); string kopiowana = "";
    // tekst, ktory instancja wpisuje do pola (ostatnie przypisanie, z prototypem)
    string Tekst(Dat d, Sym s, string pole, string kl = "C_ITEM.") {
        string w = s.Rodzic >= 0 && d.S[s.Rodzic].Typ == Dat.PROTO ? Tekst(d, d.S[s.Rodzic], pole, kl) : null; var ins = d.Instr(s.Adres, d.Koniec(s.Adres)).ToList();
        for (int j = 0; j + 2 < ins.Count; j++) if (ins[j].op == 65 && ins[j + 1].op == 65 && ins[j + 2].op == 70 && d.S[ins[j + 1].arg].N.Equals(kl + pole, StringComparison.OrdinalIgnoreCase)) { var z = d.S[ins[j].arg]; w = z.Pole ? (z.N.ToUpperInvariant() == "C_ITEM.NAME" ? Tekst(d, s, "NAME") : null) : Dat.L1.GetString(z.Dane).Split('\n')[0]; }
        return w;
    }
    IEnumerable<Sym> Przedmioty(Dat d) => d.S.Where(s => s.Typ == Dat.INST && s.Const && Dat.Kodowy(s) && d.Korzen(s).N.Equals("C_ITEM", StringComparison.OrdinalIgnoreCase));
    public List<(string n, string wyglad, string zbroja, string opis)> Zrob() {
        var opisy2 = Przedmioty(b).Select(s => Tekst(b, s, "DESCRIPTION") ?? Tekst(b, s, "NAME")).Where(x => !string.IsNullOrEmpty(x)).ToHashSet(StringComparer.OrdinalIgnoreCase); var o = new List<(string, string, string, string)>();
        var li = Przedmioty(a).ToList(); Zacznij();
        foreach (var s in li) {
            var nz = s.N.ToUpperInvariant(); if (wspolne.Contains(nz)) continue;
            teraz = s.N; int n = Kodowy(s); while (doKodu.TryDequeue(out var q)) Kopiuj(q.stary, q.nowy);
            var opis = Tekst(a, s, "DESCRIPTION") ?? Tekst(a, s, "NAME") ?? ""; bool ta = opis != "" && opisy2.Contains(opis);
            if (ta) {     // ta sama nazwa w obu czesciach: dopisek, zeby dalo sie je odroznic
                opis += wstecz ? " (Khorinis)" : " (Kolonia)";
                var w = new Sym { Prop = (uint)(1 | Dat.STR << 12 | 1 << 16), Dane = Dat.L1.GetBytes(opis + "\n") }; int t = Dodaj(w, "\xFF" + Przed + "OPIS_" + s.N); int kon = kod.Count; if (b.S[n].Adres + a.Koniec(s.Adres) - s.Adres != kon) ogon.Add((n, t)); else Ogon(t);
            }
            o.Add((Przed + nz, Tekst(a, s, "VISUAL"), Tekst(a, s, "VISUAL_CHANGE"), opis));
        }
        Korzenie(); while (doKodu.TryDequeue(out var q)) Kopiuj(q.stary, q.nowy); ZrobStwory();
        foreach (var (n, t) in ogon) { var s = b.S[n]; var st = a.Nazwy[s.N[3..].ToUpperInvariant()]; int dl = a.Koniec(st.Adres) - st.Adres; var c = kod.GetRange(s.Adres, dl); if (a.Instr(st.Adres, a.Koniec(st.Adres)).Any(i => i.op is 61 or 75 or 76)) { Uwaga("dopisek pominiety: " + s.N); continue; } s.Adres = kod.Count; kod.AddRange(c); Ogon(t); }
        foreach (var (g, s) in skoki) { var q = BitConverter.GetBytes(b.S[s].Adres); for (int j = 0; j < 4; j++) kod[g + j] = q[j]; }
        b.Kod = kod.ToArray(); return o;
    }
    readonly List<(int, int)> ogon = new();
    void Ogon(int t) { if (kod[^1] != 60) throw new Exception("brak RET"); kod.RemoveAt(kod.Count - 1); kod.Add(65); kod.AddRange(BitConverter.GetBytes(t)); kod.Add(65); kod.AddRange(BitConverter.GetBytes(B("C_ITEM.DESCRIPTION").Idx)); kod.Add(70); kod.Add(60); }
}
