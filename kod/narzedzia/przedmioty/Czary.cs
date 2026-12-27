// Czary, umiejetnosci i stwory drugiej czesci. Czar o numerze N dostaje w drugiej grze numer N + (ile czarow ma ona sama);
// silnik po tym poznaje obcy czar i wola funkcje z przedrostkiem (GameScript::foreignSpell).
partial class Przenos {
    readonly Dictionary<string, int> miejsca = new(); readonly HashSet<string> czary = new(); int przesuniecie;
    static readonly HashSet<string> Fabula = ["WLD_INSERTNPC", "WLD_INSERTITEM", "WLD_REMOVEITEM", "NPC_EXCHANGEROUTINE"];
    static readonly HashSet<string> ZNumerem = ["CREATEINVITEM", "CREATEINVITEMS", "NPC_HASITEMS", "NPC_REMOVEINVITEM", "NPC_REMOVEINVITEMS", "NPC_GIVEITEM", "EQUIPITEM", "AI_USEITEM", "AI_USEITEMTOSTATE", "WLD_SPAWNNPCRANGE", "WLD_INSERTITEM", "WLD_INSERTNPC", "HLP_GETNPC", "HLP_ISITEM", "NPC_SETTOFIGHTMODE", "NPC_SETACTIVESPELLINFO", "NPC_OWNEDBYNPC", "NPC_KNOWSINFO", "NPC_GETINVITEM", "HLP_ISVALIDNPC", "NPC_CREATESPELL"];

    // stwor z czesci 2 -> (zwykly stwor z czesci 1, funkcja wygladu z czesci 2, nazwa); przywolane dostaja zachowanie przywolancow z czesci 1
    static readonly Dictionary<string, (string wzor, string wyglad, bool sluga)> Stwory = new() {
        ["SUMMONED_WOLF"] = ("WOLF", "", true), ["SUMMONED_GOBBO_SKELETON"] = ("BLACKGOBBO", "B_SETVISUALS_GOBBO_SKELETON", true), ["SUMMONED_GUARDIAN"] = ("GOLEM", "B_SETVISUALS_STONEGUARDIAN", true), ["SUMMONED_MUD"] = ("MOLERAT", "B_SETVISUALS_MUD", true), ["SUMMONED_ZOMBIE"] = ("ZOMBIE", "", true),
        ["SHEEP"] = ("MOLERAT", "B_SETVISUALS_SHEEP", false), ["GIANT_RAT"] = ("MOLERAT", "B_SETVISUALS_GIANT_RAT", false), ["GIANT_BUG"] = ("MOLERAT", "B_SETVISUALS_GIANT_BUG", false), ["WARG"] = ("ORCDOG", "B_SETVISUALS_WARG", false), ["DRAGONSNAPPER"] = ("SNAPPER", "B_SETVISUALS_DRAGONSNAPPER", false) };
    static readonly Dictionary<string, string> Te1 = new() { ["SUMMONED_SKELETON"] = "SUMMONEDBYPC_SKELETON", ["SUMMONED_GOLEM"] = "SUMMONEDBYPC_STONEGOLEM", ["SUMMONED_DEMON"] = "SUMMONEDBYPC_DEMON", ["GOBBO_SKELETON"] = "SKELETON", ["STONEGUARDIAN"] = "STONEGOLEM", ["UNDEAD_MUD"] = "ZOMBIE", ["ZOMBIE01"] = "ZOMBIE", ["B_GIVEPLAYERXP"] = "B_GIVEXP", ["B_ASSESSDAMAGE"] = "ZS_REACTTODAMAGE", ["ZS_GUARD_PASSAGE"] = "ZS_GUARDPASSAGE" };
    static readonly Dictionary<string, string> Te2 = new() { ["SUMMONEDBYPC_SKELETON"] = "SUMMONED_SKELETON", ["SUMMONEDBYPC_SKELETONWARRIOR"] = "SUMMONED_SKELETON", ["SUMMONEDBYPC_DEMON"] = "SUMMONED_DEMON", ["SUMMONEDBYPC_STONEGOLEM"] = "SUMMONED_GOLEM", ["SUMMONEDBYNPC_SKELETON"] = "SKELETON", ["SUMMONEDBYNPC_SKELETONWARRIOR"] = "SKELETON", ["SUMMONEDBYNPC_DEMON"] = "DEMON", ["SUMMONEDBYNPC_STONEGOLEM"] = "STONEGOLEM", ["BLOODHOUND"] = "WARG", ["ORCDOG"] = "WARG", ["B_GIVEXP"] = "B_GIVEPLAYERXP", ["ZS_REACTTODAMAGE"] = "B_ASSESSDAMAGE", ["ZS_ASSESSENEMY"] = "ZS_ATTACK" };
    static readonly HashSet<string> Puste = ["B_DELETEPETZCRIME", "B_PRINTTELEPORTTOOFARAWAY"];     // kartoteka przestepstw Khorinis: w Kolonii jej nie ma; o zbyt dalekim skoku mowi silnik
    public readonly List<string> DoCzarow = new(); public readonly HashSet<string> Wyglady = new();     // mds i ciala stworow: pliki do skopiowania

    bool Ma(string n) => a.Nazwy.ContainsKey(n);
    Sym Korzen(Sym s) => a.Korzen(s); bool Klasy(Sym s, string k) => s.Typ == Dat.INST && s.Const && Korzen(s).N.Equals(k, StringComparison.OrdinalIgnoreCase);
    void Zacznij() {
        // numery symboli z wydanej juz wersji: zapisy gry trzymaja numery, wiec te miejsca sa zajete z gory
        using (var z = typeof(Przenos).Assembly.GetManifestResourceStream(wstecz ? "stare1.txt" : "stare2.txt")) if (z != null) foreach (var n in new StreamReader(z).ReadToEnd().Split('\n', StringSplitOptions.RemoveEmptyEntries)) {
            if (b.Nazwy.ContainsKey(n.ToUpperInvariant())) continue; miejsca[n.ToUpperInvariant()] = b.S.Count; var p = new Sym { N = n, Nazwa = true, Idx = b.S.Count, Prop = (uint)(1 | Dat.INT << 12 | 1 << 16), Dane = new byte[4] }; b.S.Add(p); b.Sort.Add((uint)p.Idx); }
        Dodaj(new Sym { Prop = (uint)(1 | Dat.INT << 12), Dane = new byte[4] }, "SAGA_ZGODNE");     // 1 = zmienne z obu czesci sa juz uzgodnione (saga.cpp)
        przesuniecie = B("SPELLFXINSTANCENAMES").Ile;
        foreach (var f in new[] { "SPELL_PROCESSMANA", "SPELL_PROCESSMANA_RELEASE", "SPELL_CAST_TELEPORT", "SPELL_CAST_HEAL", "SPELL_CAST_PALHEAL", "B_ASSESSMAGIC", "C_CANNPCCOLLIDEWITHSPELL" }.Where(Ma)) foreach (var i in a.Instr(a.Nazwy[f].Adres, a.Koniec(a.Nazwy[f].Adres))) if (i.op == 65 && a.S[i.arg] is { Typ: Dat.INT, Const: true } s && s.N.StartsWith("SPL_", StringComparison.OrdinalIgnoreCase) && !System.Text.RegularExpressions.Regex.IsMatch(s.N, "^SPL_(SEND|DONT|RECEIVE|NEXTLEVEL|STATUS|COST|DAMAGE|FORCE)", System.Text.RegularExpressions.RegexOptions.IgnoreCase)) czary.Add(s.N.ToUpperInvariant());
        foreach (var s in Przedmioty(a)) { var ins = a.Instr(s.Adres, a.Koniec(s.Adres)).ToList(); for (int j = 1; j < ins.Count; j++) if (ins[j].op == 65 && ins[j - 1].op == 65 && a.S[ins[j].arg].N.Equals("C_ITEM.SPELL", StringComparison.OrdinalIgnoreCase)) czary.Add(a.S[ins[j - 1].arg].N.ToUpperInvariant()); }
        var pam = B("C_NPC.AIVAR"); if (pam.Ile < 100) pam.Prop = pam.Prop & ~0xFFFu | 100;
        if (B("C_NPC.HITCHANCE") == null) b.S[Dodaj(a.Nazwy["C_NPC.HITCHANCE"], "C_NPC.HITCHANCE")].Rodzic = B("C_NPC").Idx;
    }
    // tablice czarow drugiej gry dostaja na koncu czary tej; do tego funkcje, ktore wola sam silnik
    void Korzenie() {
        teraz = "czary"; foreach (var n in new[] { "SPELLFXINSTANCENAMES", "SPELLFXANILETTERS" }) { var s = a.Nazwy[n]; var t = B(n); t.Prop = t.Prop & ~0xFFFu | (uint)(t.Ile + s.Ile); t.Dane = [.. t.Dane, .. s.Dane]; }
        foreach (var s in a.S.ToList()) if (Klasy(s, "C_SPELL") || s.Typ == Dat.FUNC && s.Const && !s.Ext && s.N.StartsWith("SPELL_CAST_", StringComparison.OrdinalIgnoreCase) && !s.N.Contains('.')) Kodowy(s);
        foreach (var n in new[] { "SPELL_PROCESSMANA", "SPELL_PROCESSMANA_RELEASE", "B_ASSESSMAGIC", "C_CANNPCCOLLIDEWITHSPELL" }.Where(Ma)) Kodowy(a.Nazwy[n]);
        if (!wstecz) return; teraz = "umiejetnosci"; foreach (var n in new[] { "SMITHWEAPON_S1", "POTIONALCHEMY_S1", "MAKERUNE_S1" }) Kodowy(a.Nazwy[n]);
        foreach (var s in a.S.ToList()) if (Klasy(s, "C_INFO") && s.N.StartsWith("PC_", StringComparison.OrdinalIgnoreCase) && !System.Text.RegularExpressions.Regex.IsMatch(s.N, "^PC_(PRAY|GOLDHACKEN|SLEEP|NOSLEEP)", System.Text.RegularExpressions.RegexOptions.IgnoreCase)) {
            var f = new[] { s.N + "_CONDITION", s.N + "_INFO" }.Select(x => a.Nazwy.GetValueOrDefault(x.ToUpperInvariant())).Where(x => x != null).ToList(); if (f.Count < 2 || !Produkcja(f[0])) continue; if (f.Any(x => Rusza(x.Idx))) { Uwaga("bez rozmowy: " + s.N + ": " + Powod(f.First(x => Rusza(x.Idx)).Idx)); continue; } Kodowy(s); }
    }
    bool Produkcja(Sym f) => a.Instr(f.Adres, a.Koniec(f.Adres)).Any(i => i.op == 65 && a.S[i.arg].N.ToUpperInvariant() is "MOBSI_SMITHWEAPON" or "MOBSI_POTIONALCHEMY" or "MOBSI_MAKERUNE");

    // to, co w drugiej grze jest czym innym, choc nazywa sie podobnie; null = zwykle zasady
    int? Szczegolny(Sym s, Sym t) {
        var n = s.N.ToUpperInvariant();
        if (s.Typ == Dat.INT && s.Const && !s.Pole && s.Ile == 1) {
            if (czary.Contains(n)) return Liczba(s, BitConverter.ToInt32(s.Dane) + przesuniecie);
            if (n.StartsWith("GIL_") && t == null) return Liczba(s, 9999);     // gildia, ktorej tam nie ma
        }
        var inne = wstecz ? Te1 : Te2; if (inne.TryGetValue(n, out var tn)) return B(tn).Idx;
        if (Klasy(s, "C_NPC")) { if (t != null) return t.Idx; if (wstecz && Stwory.TryGetValue(n, out var st)) return Stwor(s, st.wzor, st.wyglad, st.sluga); Uwaga("brak postaci: " + s.N); return -1; }
        if (s.Typ == Dat.INST && !s.Const && t == null && !s.Pole && !s.N.StartsWith("$")) return Dodaj(s, Nowa(s.N));
        // pytania o postac i jej zwykle stany: wersja tej gry, bo zna swoje gildie i pamiec postaci
        if (s.Typ == Dat.FUNC && s.Const && !s.Ext && t is { Typ: Dat.FUNC, Ext: false } && t.Ile == s.Ile && (n.StartsWith("C_") || n.StartsWith("ZS_") || teraz is "czary" or "umiejetnosci" && n.StartsWith("B_") && n != "B_ASSESSMAGIC" || n.StartsWith("PRINTDEBUG")) && s.Adres >= 0) return t.Idx;
        return null;
    }
    int Liczba(Sym s, int v) { int i = Dodaj(s, Nowa(s.N)); b.S[i].Dane = BitConverter.GetBytes(v); return i; }

    // komorki pamieci postaci (aivar) zajete w drugiej grze przez co innego
    readonly Dictionary<byte, byte> pamiec = new(); byte wolna = 99;
    byte Pamiec(byte i) { if (wstecz && i == 4) return 33; if (wstecz && i >= 50 || i == 88) return i; if (!pamiec.TryGetValue(i, out var n)) { if (wolna < 89) { Uwaga("BRAK MIEJSCA aivar " + i + " " + wolaly); return 98; } pamiec[i] = n = wolna--; Uwaga($"aivar {i} -> {n} " + wolaly); } return n; }
    string wolaly = ""; readonly Dictionary<int, string> skad = new(); string Skad(int f) { var l = new List<string>(); while (f >= 0 && l.Count < 9) { l.Add(a.S[f].N); f = skad.TryGetValue(f, out var o) && o != a.S[f].N ? a.Nazwy.GetValueOrDefault(o.ToUpperInvariant())?.Idx ?? -1 : -1; } return string.Join("<", l); }

    int Stwor(Sym s, string wzor, string wyglad, bool sluga) {
        int n = mapa[s.Idx] = Dodaj(s, Nowa(s.N)); int fw = wyglad == "" ? B($"SET_{wzor}_VISUALS").Idx : Kodowy(a.Nazwy[wyglad]); string nazwa = Tekst(a, s, "NAME", "C_NPC."); stwory.Add((n, wzor, fw, nazwa, sluga)); b.S[n].Rodzic = B("MST_DEFAULT_" + wzor).Idx;
        if (wyglad != "") foreach (var i in a.Instr(a.Nazwy[wyglad].Adres, a.Koniec(a.Nazwy[wyglad].Adres))) if (i.op == 65 && a.S[i.arg].Typ == Dat.STR) Wyglady.Add(Dat.L1.GetString(a.S[i.arg].Dane).Trim().ToUpperInvariant());
        return n;
    }
    readonly List<(int n, string wzor, int wyglad, string nazwa, bool sluga)> stwory = new();
    void ZrobStwory() {
        foreach (var (n, wzor, wyglad, nazwa, sluga) in stwory) {
            b.S[n].Adres = kod.Count; void I(byte op, int x) { kod.Add(op); kod.AddRange(BitConverter.GetBytes(x)); }
            void Wolaj(int f) { kod.Add(61); skoki.Add((kod.Count, f)); kod.AddRange(new byte[4]); }
            Wolaj(B("MST_DEFAULT_" + wzor).Idx); if (nazwa != null) { I(65, Dodaj(new Sym { Prop = (uint)(1 | Dat.STR << 12 | 1 << 16), Dane = Dat.L1.GetBytes(nazwa + "\n") }, "\xFF" + b.S[n].N + "_NAZWA")); I(65, B("C_NPC.NAME").Idx); kod.Add(70); }
            Wolaj(wyglad); I(67, n); I(62, B("NPC_SETTOFISTMODE").Idx);
            if (sluga) { var z = B("SUMMONEDBYPC_STONEGOLEM"); var ins = b.Instr(z.Adres, b.Koniec(z.Adres)).ToList(); int od = ins.FindIndex(i => i.op == 65 && b.S[i.arg].N.Equals("SENSE_SEE", StringComparison.OrdinalIgnoreCase)); kod.AddRange(b.Kod[ins[od].p..b.Koniec(z.Adres)]); } else kod.Add(60);
        }
    }

    // liczby w kodzie, ktore sa numerami symboli (funkcja, przedmiot, postac): nr instrukcji -> symbol
    readonly Dictionary<int, Dictionary<int, int>> litery = new();
    Dictionary<int, int> Litery(Sym f) {
        if (litery.TryGetValue(f.Idx, out var o)) return o; litery[f.Idx] = o = new(); var ins = a.Instr(f.Adres, a.Koniec(f.Adres)).ToList(); var st = new List<int>();     // -1 = wynik obliczen, -2 = numer postaci
        int Zdejmij() { if (st.Count == 0) return -1; int x = st[^1]; st.RemoveAt(st.Count - 1); return x; }
        bool Rzecz(int v) => v > 1000 && v < a.S.Count && (Klasy(a.S[v], "C_ITEM") || Klasy(a.S[v], "C_NPC")); void Znak(int j, bool ok) { if (j >= 0 && ok && ins[j].op == 64) o[j] = ins[j].arg; }
        for (int j = 0; j < ins.Count; j++) {
            var (_, op, arg, _) = ins[j];
            if (op == 64) st.Add(j); else if (op is 65 or 67 or 245) st.Add(-1); else if (op is 80 or 75 or 45) { }
            else if (op is <= 8 or (>= 11 and <= 18)) { int x = Zdejmij(), y = Zdejmij(); if (op is 16 or 17) { if (x == -2 && y >= 0) Znak(y, Rzecz(ins[y].arg)); if (y == -2 && x >= 0) Znak(x, Rzecz(ins[x].arg)); } st.Add(-1); }
            else if (op is >= 30 and <= 33) { Zdejmij(); st.Add(-1); } else if (op == 76) Zdejmij(); else if (op == 60) st.Clear();
            else if (op is 9 or (>= 19 and <= 22) or (>= 70 and <= 74)) { Zdejmij(); int w = Zdejmij(); var cel = a.S[ins[j - 1].arg]; if (w < 0) continue; int v = ins[w].arg; if (op == 72) Znak(w, v > 0 && v < a.S.Count && a.S[v].Typ == Dat.FUNC); else if (op == 9 && (cel.N.Equals("C_INFO.NPC", StringComparison.OrdinalIgnoreCase) || !cel.Pole)) Znak(w, Rzecz(v) && (cel.Pole || Klasy(a.S[v], "C_ITEM"))); }
            else if (op is 61 or 62) {
                var c = op == 61 ? a.Adresy[arg] : a.S[arg]; int n = c.Ile; for (int k = n; k > 0; k--) { int w = Zdejmij(); if (w < 0) continue; var par = a.S[c.Idx + k]; int v = ins[w].arg; if (v <= 0 || v >= a.S.Count) continue; var cn = c.N.ToUpperInvariant();
                    if (par.Typ == Dat.FUNC) Znak(w, a.S[v].Typ == Dat.FUNC); else if (op == 62) Znak(w, ZNumerem.Contains(cn) && Rzecz(v) && !(cn is "CREATEINVITEMS" or "NPC_REMOVEINVITEMS" or "WLD_SPAWNNPCRANGE" && k > 2)); else Znak(w, Klasy(a.S[v], "C_ITEM")); }
                if ((c.Flagi & 2) != 0) st.Add(c.N.Equals("HLP_GETINSTANCEID", StringComparison.OrdinalIgnoreCase) ? -2 : -1);
            }
        }
        return o;
    }
    // funkcja rusza fabule swojej czesci: zmienia dzien postaci, wstawia kogos do swiata albo pyta o postac, ktorej druga czesc nie zna
    string Powod(int f, HashSet<int> byly = null) {
        var s = a.S[f]; byly ??= new(); if (s.Adres < 0 || s.Ext || !byly.Add(f)) return null; if (Szczegolny2(s)) return null; var lit = Litery(s); int j = -1;
        foreach (var i in a.Instr(s.Adres, a.Koniec(s.Adres))) { j++;
            if (i.op == 62 && Fabula.Contains(a.S[i.arg].N.ToUpperInvariant())) return a.S[i.arg].N; if (i.op == 61 && Powod(a.Adresy[i.arg].Idx, byly) is string p) return p;
            int v = i.op is 65 or 67 or 80 ? i.arg : lit.GetValueOrDefault(j, -1); if (v >= 0 && Klasy(a.S[v], "C_NPC") && B(a.S[v].N) == null && !(wstecz ? Te1 : Te2).ContainsKey(a.S[v].N.ToUpperInvariant()) && !(wstecz && Stwory.ContainsKey(a.S[v].N.ToUpperInvariant()))) return a.S[v].N; }
        return null;
    }
    bool Szczegolny2(Sym s) => (wstecz ? Te1 : Te2).ContainsKey(s.N.ToUpperInvariant());
    bool Rusza(int f) => Powod(f) != null;
}
