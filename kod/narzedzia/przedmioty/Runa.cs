// Dopisuje do skryptow czesci 1 rune teleportacji na przelecz nad placem wymian. Czar zajmuje wolny numer 58 ("New5" w tabelach gry).
class Runa(Dat d) {
    const int Czar = 58; const string Punkt = "WP_INTRO03";
    readonly List<byte> kod = new(d.Kod);
    Sym Nowy(string n, Sym wzor) { var s = wzor.Kopia(); s.N = n; s.Nazwa = true; s.Idx = d.S.Count; d.S.Add(s); d.Nazwy[n.ToUpperInvariant()] = s; d.Sort.Add((uint)s.Idx); return s; }
    Sym Liczba(string n, int v, bool stala = true) => Nowy(n, new Sym { Prop = (uint)(1 | Dat.INT << 12 | (stala ? 1 : 0) << 16), Dane = BitConverter.GetBytes(v) });
    Sym Napis(string n, string v) => Nowy(n, new Sym { Prop = 1 | Dat.STR << 12 | 1 << 16, Dane = Przenos.Cp(v + "\n") });
    void Op(byte op, int? arg = null) { kod.Add(op); if (arg is int a) kod.AddRange(BitConverter.GetBytes(a)); }
    void Tabela(string n, string v) { var s = d.Nazwy[n]; var t = Dat.L1.GetString(s.Dane).Split('\n'); if (s.Ile <= Czar) { Console.WriteLine($"{n}: tylko {s.Ile} pozycji"); return; } t[Czar] = Dat.L1.GetString(Przenos.Cp(v)); s.Dane = Dat.L1.GetBytes(string.Join("\n", t)); }
    // kopia kodu z podmiana symboli; skoki wewnatrz przesuwane
    int Kopia(Sym wzor, Dictionary<int, int> zamien) {
        int p0 = wzor.Adres, k0 = d.Koniec(p0), baza = kod.Count; var c = d.Kod[p0..k0];
        foreach (var (p, op, arg, _) in d.Instr(p0, k0)) { int? n = op is 65 or 67 or 80 or 245 && zamien.TryGetValue(arg, out var z) ? z : op is 75 or 76 ? arg - p0 + baza : null; if (n is int v) BitConverter.GetBytes(v).CopyTo(c, p - p0 + 1); }
        kod.AddRange(c); return baza;
    }
    int Stala(Sym s, string pole) { var ins = d.Instr(s.Adres, d.Koniec(s.Adres)).ToList(); for (int i = 1; i < ins.Count; i++) if (ins[i].op == 65 && d.S[ins[i].arg].N.Equals("C_ITEM." + pole, StringComparison.OrdinalIgnoreCase)) return ins[i - 1].arg; throw new Exception("brak pola " + pole); }
    public void Zrob() {
        var spl = Liczba("SPL_SAGA_PASS", Czar); Tabela("SPELLFXINSTANCENAMES", "Teleport"); Tabela("SPELLFXANILETTERS", "HEA"); Tabela("TXT_SPELLS", "Teleportacja na przełęcz");
        // przedmiot
        var w = d.Nazwy["ITARRUNETELEPORT1"]; var opis = Napis("SAGA_PASS_OPIS", "Teleportacja na przełęcz"); int ad = Kopia(w, new() { [Stala(w, "SPELL")] = spl.Idx, [Stala(w, "DESCRIPTION")] = opis.Idx }); Nowy("ITARRUNETELEPORT_PASS", w).Adres = ad;
        // dzialanie czaru
        var l = d.Nazwy["SPELL_LOGIC_TELEPORT1"]; var par = d.S[l.Idx + 1]; var cel = Napis("SAGA_PASS_PUNKT", Punkt); var stary = d.Instr(l.Adres, d.Koniec(l.Adres)).First(i => i.op == 65 && Dat.L1.GetString(d.S[i.arg].Dane).StartsWith("OCC_CHAPEL_UPSTAIRS")).arg;
        var nl = Nowy("SPELL_LOGIC_SAGA_PASS", l); var np = Nowy("SPELL_LOGIC_SAGA_PASS.MANAINVESTED", par); nl.Adres = Kopia(l, new() { [par.Idx] = np.Idx, [stary] = cel.Idx });
        // rozdzielnia czarow: najpierw nasz numer, reszta idzie do oryginalu
        var pm = d.Nazwy["SPELL_PROCESSMANA"]; var mi = d.S[pm.Idx + 1]; int poczatek = pm.Adres, tu = kod.Count;
        Op(65, mi.Idx); Op(9); Op(65, spl.Idx); Op(67, d.Nazwy["SELF"].Idx); Op(62, d.Nazwy["NPC_GETACTIVESPELL"].Idx); Op(16); Op(76, tu + 38); Op(65, mi.Idx); Op(61, nl.Adres); Op(60); if (kod.Count != tu + 38) throw new Exception("zly skok"); Op(65, mi.Idx); Op(75, poczatek); pm.Adres = tu;
        Liczba("SAGA_PASS_DANA", 0, false); d.Kod = kod.ToArray();
    }
}
