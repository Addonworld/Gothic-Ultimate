// przedmioty <czesc1 GOTHIC.DAT> <czesc2 GOTHIC.DAT> <wynik.dat> <lista.txt>
if (args[0] == "-d") { Dat.Pokaz(args[1], args[2..]); return; }     // -d <plik> <nazwy...>: podglad kodu
if (args[0] == "-numery") { var x = new Dat(args[1]); var y = new Dat(args[2]); Console.WriteLine($"symboli {x.S.Count} i {y.S.Count}, inne numery: {x.S.Count(s => s.Idx >= y.S.Count || y.S[s.Idx].N != s.N)}"); return; }     // -numery <stary.dat> <nowy.dat>: czy stare zapisy sie wczytaja
if (args[0] == "-runa") { var g = new Dat(args[1]); new Runa(g).Zrob(); g.Zapisz(args[2]); new Dat(args[2]); Console.WriteLine("zapisane, symboli " + g.S.Count); return; }     // -runa <czesc1 GOTHIC.DAT> <wynik.dat>
if (args[0] == "-alchemia") { var g = new Dat(args[1]); int n = g.S.Count; var al = new Alchemia(g, Dat.L1.GetString(new BinaryReader(typeof(Dat).Assembly.GetManifestResourceStream("alchemia.d")).ReadBytes(1 << 24))); g.Zapisz(args[2]); new Dat(args[2]); Console.WriteLine($"zapisane, nowych {al.Nowe}, symboli {n} -> {g.S.Count}"); return; }     // -alchemia <SAGA1.DAT albo SAGA2.DAT> <wynik.dat>
// -wstecz <czesc2 GOTHIC.DAT> <czesc1 SAGA1.DAT> <wynik.dat> <lista.txt> <gra2> <gra1> <folder>: rzeczy z czesci 2 do czesci 1
bool wstecz = args[0] == "-wstecz"; if (wstecz) args = args[1..]; char znak = wstecz ? '2' : '1';
var a = new Dat(args[0]); var b = new Dat(args[1]); int n0 = b.S.Count, k0 = b.Kod.Length; var stary = b.Kod.ToArray();
var p = new Przenos(a, b, wstecz); var l = p.Zrob(); b.Zapisz(args[2]); File.WriteAllLines(args[3], l.Select(x => $"{x.n}\t{x.wyglad}\t{x.zbroja}\t{x.opis}"), Dat.L1);
Console.WriteLine($"przedmiotow {l.Count}, symboli {n0} -> {b.S.Count}, kod {k0} -> {b.Kod.Length}, stary kod bez zmian: {b.Kod.AsSpan(0, k0).SequenceEqual(stary)}"); var c = new Dat(args[2]); Console.WriteLine("ponowny odczyt: " + c.S.Count);
foreach (var u in p.Uwagi) Console.WriteLine($"{u.Key}  [{u.Value.Count}: {string.Join(" ", u.Value.Take(4))}]"); Console.WriteLine("funkcje silnika: " + string.Join(" ", p.Uzyte.Select(x => x.Key + ":" + x.Value)));
Console.WriteLine("do czarow: " + string.Join(" ", p.DoCzarow)); Console.WriteLine("skopiowane funkcje: " + string.Join(" ", b.S.Skip(n0).Where(s => s.Typ == 5).Select(s => s.N)).Length + " znakow, ile " + b.S.Skip(n0).Count(s => s.Typ == 5) + "; zmienne: " + string.Join(" ", b.S.Skip(n0).Where(s => s.Typ == 2 && !s.Const).Select(s => s.N).Take(40)));
if (args.Length > 6) {     // <gra1> <gra2> <folder na brakujace pliki>
    var g1 = new Pliki(args[4]); var g2 = new Pliki(args[5]); var cel = args[6]; var brak = new SortedSet<string>(); var nigdzie = new SortedSet<string>(); var zmienione = new SortedSet<string>(); Console.WriteLine($"pliki: {g1.P.Count} i {g2.P.Count}");
    var dane = new Dictionary<string, byte[]>(); bool Jest(string n) => g1.P.ContainsKey(n); bool Rozne(string n) => g2.P.ContainsKey(n) && !g1.Czytaj(n).AsSpan().SequenceEqual(g2.Czytaj(n));
    bool Wez(string n) {
        if (g2.P.ContainsKey(n)) return true; if (!Jest(n)) return false; if (!brak.Add(n)) return true; var d = g1.Czytaj(n);
        foreach (System.Text.RegularExpressions.Match m in System.Text.RegularExpressions.Regex.Matches(Dat.L1.GetString(d).ToUpperInvariant(), @"[A-Z0-9_\-]+\.TGA")) { int o = Enumerable.Range(0, 4).FirstOrDefault(k => m.Length > k + 5 && Jest(m.Value[k..^4] + "-C.TEX"), -1); if (o < 0) { nigdzie.Add(m.Value + " w " + n); continue; } if (Tekstura(m.Value[o..])) d[m.Index + o] = (byte)znak; }
        dane[n] = d; return true;
    }
    // zwraca true, gdy w czesci 2 jest inna tekstura o tej nazwie: wtedy wersja z czesci 1 dostaje nazwe z '1' na poczatku
    bool Tekstura(string t) {
        var w = System.Text.RegularExpressions.Regex.Match(t, @"^(.*_V)\d+((?:_C\d+)?)\.TGA$"); var li = new List<string> { t[..^4] + "-C.TEX" }; if (w.Success) for (int k = 0; k < 12; k++) li.Add(w.Groups[1].Value + k + w.Groups[2].Value + "-C.TEX"); li = li.Where(Jest).Distinct().ToList();
        bool inne = li.Any(Rozne); foreach (var x in li) if (inne || !g2.P.ContainsKey(x)) { var n = inne ? znak + x[1..] : x; if (brak.Add(n)) dane[n] = g1.Czytaj(x); } if (inne) zmienione.Add(t); return inne;
    }
    foreach (var (n, wyg, zbr, _) in l) foreach (var v in new[] { wyg, zbr }) { if (string.IsNullOrEmpty(v)) continue; var baza = Path.GetFileNameWithoutExtension(v); if (new[] { ".MRM", ".MDM", ".MDL", ".MDH", ".MMB", ".MSH" }.Select(e => baza + e).Where(Jest).Count(Wez) == 0) nigdzie.Add($"{v} ({n})"); }
    // efekty czarow i umiejetnosci: definicje drugiej czesci pod inna nazwa, do tego tekstury, modele i dzwieki, ktorych tu brakuje
    foreach (var d in new[] { "VISUALFX", "PARTICLEFX", "SFX" }) {
        var plik = Path.Combine(args[4], @"_work\Data\Scripts\_compiled", d + ".DAT"); if (!File.Exists(plik)) { nigdzie.Add(plik); continue; } brak.Add("SAGA_" + d + ".DAT"); dane["SAGA_" + d + ".DAT"] = File.ReadAllBytes(plik); var fx = new Dat(plik);
        foreach (var t in fx.S.Where(s => s.Typ == Dat.STR).SelectMany(s => Dat.L1.GetString(s.Dane).Split('\n')).Select(x => x.Trim().ToUpperInvariant()).Distinct()) {
            if (t.EndsWith(".TGA")) { if (d != "SFX") { var w = System.Text.RegularExpressions.Regex.Match(t, @"^(.*_A)\d+\.TGA$"); foreach (var x in w.Success ? Enumerable.Range(0, 64).Select(k => w.Groups[1].Value + k + "-C.TEX").Where(Jest) : [t[..^4] + "-C.TEX"]) Wez(x); } }
            else if (t.EndsWith(".WAV")) Wez(t); else if (System.Text.RegularExpressions.Regex.IsMatch(t, @"\.(3DS|ASC|MDS|MMS)$")) foreach (var e in new[] { ".MRM", ".MDM", ".MDL", ".MDH", ".MMB", ".MSH", ".MSB" }) Wez(t[..^4] + e); }
    }
    foreach (var t in p.Wyglady) if (t.EndsWith(".MDS")) { foreach (var x in g1.P.Keys.Where(k => k == t[..^4] + ".MSB" || k == t[..^4] + ".MDH" || k == t[..^4] + ".MDS" || k.StartsWith(t[..^4] + "-") && k.EndsWith(".MAN")).ToList()) Wez(x); } else foreach (var e in new[] { ".MDM", ".MDL", ".MRM" }) Wez(t + e);
    // kreator postaci i chod: w czesci 1 glowy, ciala i twarze czesci 2 maja nazwy z '2' na poczatku, zeby bohater wygladal tak samo po obu stronach
    if (wstecz) {
        foreach (var m in new[] { "PONY", "THIEF", "FIGHTER", "PSIONIC", "BALD", "FATBALD", "BABE", "BABE1", "BABE2", "BABE3", "BABE4", "BABE5", "BABE6", "BABE7", "BABE8" }.Select(x => $"HUM_HEAD_{x}.MMB").Append("HUM_BODY_NAKED0.MDM")) {
            if (!Jest(m)) { nigdzie.Add(m); continue; } var d = g1.Czytaj(m); var t = Dat.L1.GetString(d).ToUpperInvariant();
            foreach (System.Text.RegularExpressions.Match x in System.Text.RegularExpressions.Regex.Matches(t, @"HUM_(HEAD|BODY_NAKED)_V0_C0\.TGA")) d[x.Index] = (byte)znak;
            brak.Add(znak + m[1..]); dane[znak + m[1..]] = d;
        }
        foreach (var x in g1.P.Keys.Where(k => System.Text.RegularExpressions.Regex.IsMatch(k, @"^HUM_(HEAD|BODY_NAKED)_V\d+_C0-C\.TEX$", System.Text.RegularExpressions.RegexOptions.IgnoreCase)).ToList()) { var nn = znak + x.ToUpperInvariant()[1..]; brak.Add(nn); dane[nn] = g1.Czytaj(x); }
    }
    var chod = wstecz ? "HUMANS_BABE" : "HUMANS_DRUNKEN"; foreach (var x in g1.P.Keys.Where(k => k.StartsWith(chod + ".", StringComparison.OrdinalIgnoreCase) || k.StartsWith(chod + "-", StringComparison.OrdinalIgnoreCase)).ToList()) Wez(x);
    Directory.CreateDirectory(cel); long suma = 0; foreach (var n in brak) { var d = dane[n]; suma += d.Length; File.WriteAllBytes(Path.Combine(cel, n.ToUpperInvariant()), d); } Console.WriteLine($"skopiowane: {brak.Count} plikow, {suma / 1048576.0:0.0} MB: " + string.Join(" ", brak.GroupBy(x => Path.GetExtension(x)).Select(g => g.Key + " " + g.Count()))); Console.WriteLine("tekstury w dwoch wersjach: " + string.Join(" ", zmienione)); Console.WriteLine("nigdzie: " + string.Join(", ", nigdzie));
}
