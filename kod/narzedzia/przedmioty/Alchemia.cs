// Alchemia wedlug Two Worlds: kompiluje alchemia.d (prosty Daedalus) i dopisuje do skryptow gry. Stary kod i numery symboli zostaja.
// W czesci 1 wszystkie nowe nazwy dostaja przedrostek G2_, jak reszta rzeczy z Khorinis, wiec silnik sam przenosi je z bohaterem (saga.cpp).
using System.Text; using System.Text.RegularExpressions;
class Alchemia {
    readonly Dat d; readonly string przed; readonly List<(char t, string v, int l)> T = new(); int k, napisow; Sym fn, kl; readonly List<byte> kod; readonly Dictionary<string, Sym> napisy = new(); readonly List<(int p, string n)> doPoprawy = new(); public int Nowe;
    static readonly Dictionary<string, byte> Dzial = new() { ["+"] = 0, ["-"] = 1, ["*"] = 2, ["/"] = 3, ["%"] = 4, ["<"] = 7, [">"] = 8, ["||"] = 11, ["&&"] = 12, ["<="] = 15, ["=="] = 16, ["!="] = 17, [">="] = 18 };
    static readonly string[][] Poziomy = [["||"], ["&&"], ["==", "!="], ["<", ">", "<=", ">="], ["+", "-"], ["*", "/", "%"]];
    static readonly Dictionary<int, byte> Przypisz = new() { [Dat.INT] = 9, [Dat.STR] = 70, [Dat.FUNC] = 72, [Dat.INST] = 74 };
    public Alchemia(Dat d, string zrodlo) {
        this.d = d; if (Jest("G2_PLAYER_MOBSI_PRODUCTION")) przed = "G2_"; else if (Jest("PLAYER_MOBSI_PRODUCTION")) przed = ""; else throw new Exception("w skryptach nie ma stolu alchemicznego"); if (d.Nazwy.TryGetValue(przed + "AL_TICK", out var s) && s.Typ == Dat.FUNC) throw new Exception("alchemia juz jest w tym pliku");
        kod = [.. d.Kod]; int l = 1; foreach (Match m in Regex.Matches(zrodlo, @"(?<w>\s+|//[^\n]*)|""(?<s>[^""\n]*)""|(?<n>\d+)|(?<i>[A-Za-z_]\w*)|(?<o><=|>=|==|!=|&&|\|\||[-+*/%<>=!(){}\[\];,.])|(?<z>.)")) { foreach (var g in "snio") if (m.Groups[g.ToString()].Success) T.Add((g, g == 'i' ? m.Value.ToUpperInvariant() : m.Groups[g.ToString()].Value, l)); if (m.Groups["z"].Success) throw new Exception("alchemia.d, linia " + l + ": znak " + m.Value); l += m.Value.Count(c => c == '\n'); }
        for (int i = 0, g = 0; i + 2 < T.Count; i++) { if (T[i].t == 'o') g += T[i].v == "{" ? 1 : T[i].v == "}" ? -1 : 0; if (g == 0 && T[i].t == 'i' && T[i].v is "VAR" or "CONST" or "FUNC" or "INSTANCE") { if (g == 0) czekaja.Add((przed + T[i].v switch { "INSTANCE" => T[i + 1].v, _ => T[i + 2].v }).ToUpperInvariant()); } }
        while (k < T.Count) switch (T[k].v) { case "VAR": case "CONST": Zmienne(); Chce(";"); break; case "FUNC": Funkcja(); break; case "INSTANCE": Instancja(); break; default: throw Blad("nieoczekiwane " + T[k].v); }
        foreach (var (p, n) in doPoprawy) Wpisz(p, d.Nazwy.TryGetValue(przed + n, out var c) ? c.Idx : throw new Exception("alchemia.d: brak " + n)); d.Kod = [.. kod];
    }
    bool Jest(string n) => d.Nazwy.ContainsKey(n); Exception Blad(string t) => new($"alchemia.d, linia {(k < T.Count ? T[k].l : 0)}: {t}");
    bool Znak(string v, int o = 0) => k + o < T.Count && T[k + o].t == 'o' && T[k + o].v == v; void Chce(string v) { if (!Znak(v)) throw Blad("mialo byc " + v); k++; } string Nazwa() => T[k].t == 'i' ? T[k++].v : throw Blad("miala byc nazwa");
    void Op(byte o) => kod.Add(o); void Op(byte o, int a) { kod.Add(o); kod.AddRange(BitConverter.GetBytes(a)); } void Wpisz(int p, int v) { var x = BitConverter.GetBytes(v); for (int i = 0; i < 4; i++) kod[p + i] = x[i]; }
    // miejsce o tej nazwie moze byc juz zajete z gory (stare1.txt, stare2.txt): wtedy symbol trafia wlasnie tam
    Sym Dodaj(string n, int typ, int ile, int flagi, Sym rodzic = null, byte[] dane = null, int adres = 0, int zwraca = 0) {
        var s = new Sym { N = n, Nazwa = true, Prop = (uint)(ile | typ << 12 | (flagi | 64) << 16), Rodzic = rodzic?.Idx ?? -1, Dane = dane ?? [], Adres = adres, Vary = zwraca }; Nowe++;
        if (d.Nazwy.TryGetValue(n.ToUpperInvariant(), out var m)) { if (!(m.Typ == Dat.INT && m.Const && m.Ile == 1 && !m.Dane.Any(x => x != 0))) throw Blad("powtorzona nazwa " + n); s.Idx = m.Idx; d.S[s.Idx] = s; } else { s.Idx = d.S.Count; d.S.Add(s); d.Sort.Add((uint)s.Idx); }
        czekaja.Remove(n.ToUpperInvariant()); return d.Nazwy[n.ToUpperInvariant()] = s;
    }
    // zajete z gory miejsce nie jest jeszcze symbolem: nazwa zadeklarowana dalej w alchemia.d zostaje "nieznana", az powstanie
    readonly HashSet<string> czekaja = new(); bool Mam(string n, out Sym s) => d.Nazwy.TryGetValue(n, out s) && !czekaja.Contains(n.ToUpperInvariant());
    Sym Szukaj(string x) {
        if (fn != null && Mam(fn.N + "." + x, out var s)) return s; if (kl != null && d.Nazwy.TryGetValue(kl.N.ToUpperInvariant() + "." + x, out s)) return s;
        foreach (var p in przed != "" ? new[] { przed, "" } : ["", "G1_"]) if (Mam(p + x, out s)) return s; return null;
    }
    Sym Znajdz(string x) => Szukaj(x) ?? throw Blad("nieznane: " + x);
    static int Typ(string t) => t switch { "INT" => Dat.INT, "STRING" => Dat.STR, "FUNC" => Dat.FUNC, "VOID" => 0, _ => Dat.INST };
    List<Sym> Zmienne(bool parametr = false) {
        bool stala = T[k++].v == "CONST"; var tn = Nazwa(); int t = Typ(tn); var rodzic = t == Dat.INST ? Znajdz(tn) : null; var w = new List<Sym>();
        do { var n = Nazwa(); int ile = 1; if (Znak("[")) { k++; ile = int.Parse(T[k++].v); Chce("]"); } string v = null; if (stala) { Chce("="); v = T[k++].v; }
            w.Add(Dodaj(fn != null ? fn.N + "." + n : przed + n, t, ile, stala ? 1 : 0, rodzic, t == Dat.INT ? Enumerable.Range(0, ile).SelectMany(_ => BitConverter.GetBytes(int.Parse(v ?? "0"))).ToArray() : t == Dat.STR ? Dat.L1.GetBytes(string.Concat(Enumerable.Repeat((v ?? "") + "\n", ile))) : [], t == Dat.INST ? 0 : -1)); } while (!parametr && Znak(",") && k++ >= 0); return w;
    }
    void Funkcja() {
        k++; var z = Typ(Nazwa()); fn = Dodaj(przed + Nazwa(), Dat.FUNC, 0, 1 | (z != 0 ? 2 : 0), null, null, kod.Count, z); Chce("("); var p = new List<Sym>(); while (!Znak(")")) { if (p.Count > 0) Chce(","); p.AddRange(Zmienne(true)); } k++; fn.Prop |= (uint)p.Count;
        for (int i = 0; i < p.Count; i++) if (p[i].Idx != fn.Idx + 1 + i) throw Blad("parametry nie leza za funkcja " + fn.N); foreach (var s in Enumerable.Reverse(p)) { Op((byte)(s.Typ == Dat.INST ? 67 : 65), s.Idx); Op(Przypisz[s.Typ]); } Blok(); Op(60); fn = null;
    }
    void Instancja() { k++; var n = Nazwa(); Chce("("); kl = Znajdz(Nazwa()); Chce(")"); fn = Dodaj(przed + n, Dat.INST, 0, 1, kl, null, kod.Count); Blok(); Op(60); fn = kl = null; }
    void Blok() { Chce("{"); while (!Znak("}")) Zdanie(); k++; if (Znak(";")) k++; }
    void Zdanie() {
        if (Znak(";")) { k++; return; }
        if (T[k].v == "IF") { var konce = new List<int>(); while (true) { k++; Wyrazenie(); Op(76, 0); int jz = kod.Count - 4; Blok(); bool inaczej = T[k] is { t: 'i', v: "ELSE" }; if (inaczej) { Op(75, 0); konce.Add(kod.Count - 4); } Wpisz(jz, kod.Count); if (!inaczej) break; k++; if (T[k].v == "IF") continue; Blok(); break; } foreach (var p in konce) Wpisz(p, kod.Count); return; }
        if (T[k].v == "RETURN") { k++; if (!Znak(";")) Wyrazenie(); Op(60); Chce(";"); return; } if (T[k].v == "VAR") { Zmienne(); Chce(";"); return; } if (Znak("(", 1)) { Wywolaj(); Chce(";"); return; }
        if (kl != null && Szukaj(T[k].v) == null && T[k].v is "EFFECT" or "WEAR") { while (!Znak(";")) k++; k++; return; }     // przedmioty czesci 1 nie maja tych pol
        var o = Odwolanie(); Chce("="); int t; if (o.s.Typ == Dat.INT && T[k].t == 'i' && Znak(";", 1) && Znajdz(T[k].v).Typ == Dat.INST) { Op(64, Znajdz(Nazwa()).Idx); t = Dat.INT; } else t = Wyrazenie(); Chce(";"); if (t != o.s.Typ) throw Blad($"typ {t} zamiast {o.s.Typ}"); Poloz(o); Op(Przypisz[t]);
    }
    (Sym s, int ix, Sym obiekt) Odwolanie() { var s = Znajdz(Nazwa()); Sym ob = null; if (Znak(".")) { k++; ob = s; var pole = Nazwa(); s = d.Nazwy.GetValueOrDefault((ob.Rodzic >= 0 && d.S[ob.Rodzic].Typ == Dat.CLASS ? d.S[ob.Rodzic].N.ToUpperInvariant() : "C_NPC") + "." + pole) ?? throw Blad("brak pola " + pole); } int ix = 0; if (Znak("[")) { k++; ix = int.Parse(T[k++].v); Chce("]"); } return (s, ix, ob); }
    void Poloz((Sym s, int ix, Sym obiekt) o) { if (o.obiekt != null) Op(80, o.obiekt.Idx); if (o.s.Typ == Dat.INST) Op(67, o.s.Idx); else if (o.ix > 0) { Op(245, o.s.Idx); Op((byte)o.ix); } else Op(65, o.s.Idx); }
    // prawa strona dzialania idzie na stos pierwsza. Kod wyrazenia nie zawiera skokow, wiec mozna go przestawic
    int Wyrazenie(int p = 0) {
        if (p == Poziomy.Length) return Prosty(); int a = kod.Count, t = Wyrazenie(p + 1);
        while (T[k].t == 'o' && Poziomy[p].Contains(T[k].v)) { var o = T[k++].v; int b = kod.Count; Wyrazenie(p + 1); var lewa = kod.GetRange(a, b - a); int r = kod.Count - b; for (int i = 0; i < doPoprawy.Count; i++) if (doPoprawy[i].p >= a) doPoprawy[i] = (doPoprawy[i].p >= b ? doPoprawy[i].p - lewa.Count : doPoprawy[i].p + r, doPoprawy[i].n); kod.RemoveRange(a, lewa.Count); kod.AddRange(lewa); Op(Dzial[o]); t = Dat.INT; } return t;
    }
    int Prosty() {
        if (Znak("-")) { k++; int t = Prosty(); Op(31); return t; } if (Znak("!")) { k++; Prosty(); Op(32); return Dat.INT; } if (Znak("(")) { k++; int t = Wyrazenie(); Chce(")"); return t; }
        if (T[k].t == 'n') { Op(64, int.Parse(T[k++].v)); return Dat.INT; } if (T[k].t == 's') { var v = T[k++].v; if (!napisy.TryGetValue(v, out var s)) napisy[v] = s = Dodaj("\xff" + przed + "AL_NAPIS" + napisow++, Dat.STR, 1, 1, null, Dat.L1.GetBytes(v + "\n")); Op(65, s.Idx); return Dat.STR; }
        if (Znak("(", 1)) return Wywolaj(); var o = Odwolanie(); if (o.s.Typ == Dat.FUNC && !o.s.Pole) { Op(64, o.s.Idx); return Dat.FUNC; } Poloz(o); return o.s.Typ;
    }
    int Wywolaj() {
        var f = Znajdz(Nazwa()); if (f.Typ != Dat.FUNC) throw Blad("to nie funkcja: " + f.N); Chce("(");
        for (int i = 1; i <= f.Ile; i++) {
            if (i > 1) Chce(","); int typ = d.S[f.Idx + i].Typ; bool sama = T[k].t == 'i' && (Znak(",", 1) || Znak(")", 1)); var s = sama ? Szukaj(T[k].v) : null;
            if (typ is Dat.INT or Dat.FUNC && sama && s == null) { Op(64, 0); doPoprawy.Add((kod.Count - 4, Nazwa())); } else if (typ == Dat.INT && s is { Typ: Dat.INST or Dat.FUNC }) { Op(64, s.Idx); k++; } else { int t = Wyrazenie(); if (t != typ && !(typ == Dat.FUNC && t == Dat.INT)) throw Blad($"zly typ argumentu {i} w {f.N}"); }
        }
        Chce(")"); if (f.Ext) Op(62, f.Idx); else Op(61, f.Adres); return (f.Flagi & 2) != 0 ? f.Vary : 0;
    }
}
