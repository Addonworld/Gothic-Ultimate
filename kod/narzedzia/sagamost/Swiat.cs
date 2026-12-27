// Nowe teksty z lore/nowe (pasty zostaja nietkniete): relacje, plotki, komentarze i wymiany zdan, oraz kronika czynow gracza.
using System.Text.RegularExpressions;

class Czyn { public string Co { get; set; } = ""; public string Tekst { get; set; } = ""; public int Dzien { get; set; } public int Czesc { get; set; } public string Kiedy { get; set; } = ""; public List<string> Swiadkowie { get; set; } = new(); }
class Kronika { public List<Czyn> Czyny { get; set; } = new(); public Dictionary<string, int> Licznik { get; set; } = new(); public Dictionary<string, int> Uzyte { get; set; } = new(); public int Nr { get; set; } public HashSet<string> Znane { get; set; } = new(); }

record Uwaga(string Kto, string Kiedy, string Rozdz, string Tekst); record Relacja(string Kto, string Kogo, string Rozdz, string Tekst); record Wymiana(string A, string B, string Rozdz, string[] Tekst);

class Swiat {
    readonly int czesc; readonly Lore lore; readonly List<Uwaga> kom = new(); readonly List<Relacja> rel = new(); readonly List<Wymiana> roz = new(); readonly List<Relacja> plotki = new(); readonly List<Wydarzenie> wyd = new(); readonly string[] katy;
    public Swiat(int cz, Lore l) {
        czesc = cz; lore = l; var z = lore.ZKolonii(); foreach (var f in Pola("komentarze.txt", 4)) kom.Add(new(f[0], f[1], PoUpadku(f[2], f[0] + f[3], f[1].StartsWith("P_")), f[3])); foreach (var f in Pola("relacje.txt", 4)) rel.Add(new(f[0], f[1], PoUpadku(f[2], f[3], z.Contains(f[0]) || z.Contains(f[1])), f[3]));
        foreach (var f in Pola("rozmowy.txt", 5)) roz.Add(new(f[0], f[1], PoUpadku(f[2], string.Join(' ', f[3..]), z.Contains(f[0]) || z.Contains(f[1])), f[3..])); foreach (var f in Pola("plotki.txt", 3)) plotki.Add(new(f[0], "", PoUpadku(f[1], f[2], false), f[2])); foreach (var f in Pola("wydarzenia.txt", 5)) wyd.Add(new(f[0].Split(','), PoUpadku(f[1], f[3], true), f[2], f[2].Split(';').Select(x => x.Split('+')).ToArray(), f[3], f[4])); katy = Pola("katy.txt", 1).Select(f => f[0]).ToArray();
    }
    public static IEnumerable<string[]> Pola(string plik, int min) { var p = Path.Combine(Prog.Lore, "nowe", plik); return File.Exists(p) ? File.ReadLines(p).Where(l => l != "" && l[0] != '#').Select(l => l.Split('|')).Where(f => f.Length >= min).ToArray() : []; }
    // puste = czesc 1, "*" = obie czesci, "II" = czesc 2, "2-3" / "4-" = rozdzialy czesci 1
    // rozdzial 0 w czesci 2 = Bariera jeszcze stoi. "B" = tylko wtedy, "+" na koncu = dopiero po jej upadku
    static readonly Regex Pozniej = new(@"Dolin|Koloni|koloni|Barier|[Ss]mok|Śniąc|Garond|\b[Rr]ud[aąęyz]\b|[Kk]opal|Kruk|\b[Oo]rk|[Łł]owc|[Ss]kaza[nń]|Xardas|Dieg|Gorn|Milten|Lester|\bLee\b|Lares|Cavalorn|Saturas|Irdorath|Jarkendar");
    // "II3-4" = rozdzialy czesci 2, "II&KRUK_PADL" / "II&!KRUK_PADL" = po wydarzeniu albo przed nim; nazwy to bloki [S_...] w opowiesci\watki.txt
    static string PoUpadku(string r, string tekst, bool wiem) { var p = r.Split('&', 2); if (p[0].StartsWith("II") || p[0] == "*" && (wiem || Pozniej.IsMatch(tekst))) p[0] += "+"; return string.Join('&', p); }
    bool Pora(string r, int ch) { if (r.IndexOf('&') is var i and >= 0) { if (!lore.Stoi(r[(i + 1)..])) return false; r = r[..i]; } if (r.Length > 2 && r.StartsWith("II") && char.IsDigit(r[2])) { var z = r[2..].TrimEnd('+').Split('-'); return czesc == 2 && ch >= int.Parse(z[0]) && (z.Length < 2 ? ch == int.Parse(z[0]) : z[1] == "" || ch <= int.Parse(z[1])); } if (r == "B") return czesc == 2 && ch == 0; if (r.EndsWith('+')) { if (czesc == 2 && ch == 0) return false; r = r[..^1]; } if (r == "*") return true; if (r == "II") return czesc == 2; if (czesc != 1) return false; if (r == "") return true; var m = Regex.Match(r, @"^(\d)-(\d?)$"); return m.Success && ch >= int.Parse(m.Groups[1].Value) && (m.Groups[2].Value == "" || ch <= int.Parse(m.Groups[2].Value)); }
    public IEnumerable<string> Zwiazani(string karta) => rel.Where(r => r.Kogo == karta && r.Kto != karta).Select(r => r.Kto).Distinct();
    public string Grupa(string inst) { var p = inst.Split('_')[0].ToUpperInvariant(); return czesc == 1
        ? p switch { "VLK" => "KOPACZ", "GRD" => "STRAZNIK", "STT" => "CIEN", "ORG" => "SZKODNIK", "SLD" => "NAJEMNIK", "BAU" => "ZBIERACZ", "NOV" => "NOWICJUSZ", "TPL" => "SWIATYNNY", "KDF" => "MAGOGNIA", "KDW" => "MAGWODY", "GUR" => "GURU", _ => "" }
        : p switch { "VLK" => "MIESZCZANIN", "MIL" => "STRAZ", "PAL" => "PALADYN", "BAU" => "CHLOP", "NOV" => "NOWICJUSZ", "KDF" => "MAGOGNIA", "KDW" => "MAGWODY", "SLD" => "NAJEMNIK", "PIR" => "PIRAT", "BDT" => "BANDYTA", "DJG" => "LOWCA", _ => "" }; }
    // karta tylko dla postaci z imieniem; kopacze z przydzielona osobowoscia mowia jako grupa
    bool To(string kto, string inst, bool grupa) => kto == lore.KartaImienna(inst) || grupa && lore.KartaImienna(inst) == "" && kto == Grupa(inst);

    // z pasujacych losuje sposrod najdawniej uzytych, wiec nic nie wraca, dopoki sa inne
    static T Wybierz<T>(Kronika k, IEnumerable<T> z, Func<T, string> klucz) where T : class {
        var l = z.OrderBy(x => k.Uzyte.GetValueOrDefault(klucz(x), 0)).ToList(); if (l.Count == 0) return null; int nowe = l.Count(x => !k.Uzyte.ContainsKey(klucz(x))); var w = l[Random.Shared.Next(nowe > 0 ? nowe : Math.Max(1, l.Count / 3))]; k.Uzyte[klucz(w)] = ++k.Nr; return w;
    }

    static readonly Dictionary<string, string> Opis = new() { ["ZABIL"] = "zabił: {0}", ["POBIL"] = "pobił do nieprzytomności: {0}", ["ZWIERZ"] = "ubił: {0}", ["SKRZYNIA"] = "grzebał w cudzej skrzyni", ["LOZKO"] = "położył się w cudzym łóżku", ["SMAZY"] = "smażył mięso", ["KUJE"] = "kuł na cudzym kowadle",
        ["WLAZL"] = "wszedł bez pytania do cudzego domu", ["PODNOSI"] = "zabrał coś, co leżało", ["ZBROJA"] = "założył nową zbroję: {0}", ["AWANS"] = "dostał nową przynależność: {0}", ["POZIOM"] = "poczuł się silniejszy (poziom {0})", ["RANNY"] = "był ciężko ranny", ["LEZAL"] = "został pobity i leżał nieprzytomny{0}", ["SKACZE"] = "skakał w kółko bez powodu", ["BRON"] = "wyciągnął broń bez powodu" };
    static readonly HashSet<string> Glosne = ["ZABIL", "POBIL", "AWANS", "ZBROJA", "LEZAL"];
    public void Zapisz(Kronika k, string co, string kogo, int dzien, string kiedy, List<string> swiadkowie) {
        if (!Opis.TryGetValue(co, out var o)) return; k.Licznik[co] = k.Licznik.GetValueOrDefault(co) + 1; if (co == "ZWIERZ") k.Licznik["Z:" + kogo] = k.Licznik.GetValueOrDefault("Z:" + kogo) + 1;
        if (!Glosne.Contains(co) && swiadkowie.Count == 0) return; if (co == "LEZAL") kogo = kogo == "" ? "" : ", a powalił go: " + kogo; var t = string.Format(o, kogo); var ost = k.Czyny.LastOrDefault();
        if (ost != null && ost.Tekst == t && ost.Dzien == dzien && ost.Czesc == czesc) { ost.Swiadkowie = ost.Swiadkowie.Union(swiadkowie).ToList(); ost.Kiedy = kiedy; return; }
        k.Czyny.Add(new() { Co = co, Tekst = t, Dzien = dzien, Czesc = czesc, Kiedy = kiedy, Swiadkowie = swiadkowie }); if (k.Czyny.Count > 60) k.Czyny.RemoveAt(k.Czyny.FindIndex(x => !Glosne.Contains(x.Co)) is var i and >= 0 ? i : 0);
    }

    // co mowia ludzie obok; pusta lista = nikt nie ma nic do powiedzenia
    public List<(string inst, string t)> Komentarz(Kronika k, string co, int ch, List<(string inst, int m)> obok) {
        if (obok.Count == 0) return [];
        if (co == "MIJA" && obok.Count > 1 && Random.Shared.Next(100) < 55) {
            var pary = (from r in roz where Pora(r.Rozdz, ch) from a in obok where To(r.A, a.inst, true) from b in obok where b.inst != a.inst && Math.Abs(a.m - b.m) <= 6 && To(r.B, b.inst, true) select (r, a.inst, b: b.inst)).GroupBy(x => x.r).ToList();
            // pary postaci z imieniem maja pierwszenstwo przed grupami
            var im = pary.Where(g => g.Key.A.ToLowerInvariant() == g.Key.A || g.Key.B.ToLowerInvariant() == g.Key.B).ToList(); if (im.Count > 0 && im.Any(g => !k.Uzyte.ContainsKey(g.Key.Tekst[0]))) pary = im;
            if (Wybierz(k, pary, g => g.Key.Tekst[0]) is { } w) { var (r, a, b) = w.ElementAt(Random.Shared.Next(w.Count())); return r.Tekst.Select((t, i) => (i % 2 == 0 ? a : b, t)).ToList(); }
        }
        foreach (int prog in new[] { 9, 20 }) {
            var blisko = obok.Where(o => o.m <= prog).ToList(); var moze = kom.Where(x => x.Kiedy == co && Pora(x.Rozdz, ch)).Select(x => (x, kto: blisko.Where(o => To(x.Kto, o.inst, true)).ToList())).Where(x => x.kto.Count > 0).Select(x => new Tuple<Uwaga, List<(string inst, int m)>>(x.x, x.kto)).ToList();
            if (moze.All(x => k.Uzyte.ContainsKey(x.Item1.Tekst))) moze.AddRange(kom.Where(x => x.Kto == "KAZDY" && x.Kiedy == co && Pora(x.Rozdz, ch) && blisko.Count > 0).Select(x => new Tuple<Uwaga, List<(string, int)>>(x, blisko.Where(o => !o.inst.StartsWith("ORC") && !o.inst.StartsWith("FREEMINEORC")).ToList())).Where(x => x.Item2.Count > 0));
            if (Wybierz(k, moze, x => x.Item1.Tekst) is { } w) return [(w.Item2[Random.Shared.Next(w.Item2.Count)].inst, w.Item1.Tekst)];
        }
        return [];
    }

    static string Miejsce(string wp, int cz) { wp = wp.ToUpperInvariant(); if (cz == 1) return wp.StartsWith("OCC") ? "zamek w Starym Obozie" : wp.StartsWith("OCR") ? "Stary Obóz, podgrodzie" : wp.StartsWith("NC") ? "Nowy Obóz" : wp.StartsWith("PSI") ? "obóz Bractwa na bagnie" : wp.StartsWith("OM") ? "Stara Kopalnia" : wp.StartsWith("FM") ? "Wolna Kopalnia" : wp.StartsWith("DT") ? "okolice wieży Xardasa" : wp.StartsWith("OW") ? "dolina poza obozami" : "";
        return wp.StartsWith("NW_CITY") ? "miasto Khorinis" : wp.StartsWith("NW_MONASTERY") ? "klasztor magów ognia" : wp.StartsWith("NW_BIGFARM") ? "farma Onara" : wp.StartsWith("NW_XARDAS") ? "okolice wieży Xardasa" : wp.StartsWith("NW_FARM") ? "gospodarstwo pod miastem" : wp.StartsWith("NW") ? "okolice Khorinis" : wp.StartsWith("OC") || wp.StartsWith("OW") ? "Górnicza Dolina" : wp.StartsWith("BL") ? "obóz bandytów w Jarkendarze" : wp.StartsWith("ADW_PIRATE") ? "obóz piratów w Jarkendarze" : wp.StartsWith("ADW") || wp.StartsWith("ADANOS") ? "Jarkendar" : wp.StartsWith("DI") || wp.StartsWith("SHIP") ? "statek i wyspa Irdorath" : ""; }
    static string Zajecie(string s) { s = s.ToUpperInvariant(); return s.StartsWith("BENCH") || s.StartsWith("CHAIR") || s.StartsWith("THRONE") ? "siedzi" : s.StartsWith("CAULDRON") ? "miesza w kotle" : s.StartsWith("STOVE") || s.StartsWith("PAN") ? "smaży mięso" : s.StartsWith("BS") ? "pracuje w kuźni" : s.StartsWith("BED") ? "leży w łóżku" : s.StartsWith("CHEST") ? "grzebie w skrzyni" : s.StartsWith("LAB") ? "warzy miksturę" : s.StartsWith("ORE") ? "kopie rudę" : s.StartsWith("SMOKE") || s.StartsWith("HERB") ? "zajmuje się zielem" : s.StartsWith("BARBQ") ? "piecze mięso" : ""; }

    // to, co postac wie o swiecie i o graczu w tej chwili; kazde zapytanie dostaje inny zestaw
    // wspolna wiedza obozu o wydarzeniach z past: swiadkowie znaja przebieg, reszta najwyzej plotke. Ta sama osoba opowiada zawsze z tej samej strony
    static readonly string[] Strony = ["Byłeś przy tym i masz na to własny szczegół, którego inni nie pamiętają.", "Opowiadasz to z dumą, jak o wielkim zwycięstwie.", "Twierdzisz, że akurat ciebie to nie dotyczyło. Nikt ci nie wierzy.", "Winisz za to konkretną osobę, która stoi najdalej.", "Wstydzisz się i mówisz o tym dopiero po chwili wykręcania.", "Trochę przesadzasz z rozmiarami i liczbami.", "Najlepiej pamiętasz następny ranek.", "Uważasz, że od tamtej pory wszystko idzie gorzej."];
    bool Swiadek(Wydarzenie w, string karta, string npc) => karta != "" && w.Kto.Contains(karta) || czesc == 1 && (w.Kto.Contains("KAZDY") || Grupa(npc) is { Length: > 0 } g && w.Kto.Contains(g));
    void Wydarzenia(Kronika k, string npc, string karta, int ch, string pytanie, List<string> wazne, System.Text.StringBuilder s) {
        if (wyd.Count == 0 || czesc == 2 && karta == "") return; var sl = Regex.Matches(pytanie.ToLowerInvariant(), @"[\p{L}']+").Select(m => m.Value).ToList(); var teraz = wyd.Where(w => Pora(w.Rozdz, ch)).ToList(); var strona = Strony[(int)(npc.Aggregate(11u, (a, c) => a * 31 + c) % (uint)Strony.Length)];
        // wiersz z karta postaci zastepuje wiersz jej grupy
        var moje = teraz.Where(w => Swiadek(w, karta, npc)).GroupBy(w => w.Klucz).Select(g => g.OrderByDescending(w => karta != "" && w.Kto.Contains(karta)).First()).ToList(); bool O(Wydarzenie w) => w.Kiedy.Any(z => z.All(x => sl.Any(q => q.StartsWith(x)))); string Tekst(Wydarzenie w) => w.Wie + (w.Kto.Contains(karta) && w.Kto.Length == 1 ? "" : " " + strona);
        var pyt = moje.FirstOrDefault(O); if (pyt == null && Regex.IsMatch(pytanie, @"opowiedz (?:mi )?(?:coś|jak|o ob|histor)|jakąś histori|pamiętasz coś|co się tu (?:dzia|sta|wydarz)|ciekawego", RegexOptions.IgnoreCase)) pyt = Wybierz(k, moje, w => "W" + w.Klucz);
        if (pyt != null) { wazne.Insert(0, Tekst(pyt) + (karta == "yberion" ? "" : " Opowiedz mu wprost, własnymi słowami i krótko, co się wtedy stało, z tymi szczegółami. Nie zastępuj tego legendą ani inną wersją.")); if (wazne.Count > 2) wazne.RemoveRange(2, wazne.Count - 2); return; }
        if (teraz.FirstOrDefault(w => w.Plotka != "" && O(w)) is { } p) { wazne.Insert(0, "Nie było cię przy tym, znasz tylko plotkę. Powtórz mu ją własnymi słowami: " + p.Plotka); return; }
        if (wazne.Count == 0 && Random.Shared.Next(100) < 20 && Wybierz(k, moje, w => "W" + w.Klucz) is { } los) s.Append("\nPamiętasz też (wspomnij, tylko jeśli samo się nasuwa): " + los.Wie);
    }
    public string Tlo(Kronika k, string npc, int ch, int dzien, string pytanie, Func<string, string> c, Func<string, IEnumerable<string>, List<string>> wspomniane, List<string> wazne) {
        var s = new System.Text.StringBuilder(); var karta = lore.KartaImienna(npc); string[] L(string x) => c(x).Split(';', StringSplitOptions.RemoveEmptyEntries);
        var m = Miejsce(c("wp"), czesc); if (m != "") s.Append(" Miejsce: " + m + "."); if (Zajecie(c("zajecie")) is { Length: > 0 } z) s.Append($" Ty właśnie: {z}."); if (Zajecie(c("hero_zajecie")) is { Length: > 0 } hz) s.Append($" Bezimienny właśnie: {hz}."); if (c("hero_bron") != "") s.Append(" W ręku ma: " + c("hero_bron") + "."); if (L("zwierzeta") is { Length: > 0 } zw) s.Append(" W pobliżu widać: " + string.Join(", ", zw) + ".");
        var widzial = k.Czyny.Where(x => x.Swiadkowie.Contains(npc)).TakeLast(4).ToList(); var slyszal = k.Czyny.Where(x => Glosne.Contains(x.Co) && !x.Swiadkowie.Contains(npc)).TakeLast(4).ToList();
        string Kiedy(Czyn x) => x.Czesc != 0 && x.Czesc != czesc ? (x.Czesc == 1 ? "jeszcze w Kolonii" : "w Khorinis") : x.Dzien > dzien ? "jakiś czas temu" : x.Dzien == dzien ? "dziś, " + x.Kiedy : x.Dzien == dzien - 1 ? "wczoraj" : $"{dzien - x.Dzien} dni temu";
        if (widzial.Count > 0) s.Append("\nWidziałeś na własne oczy, że Bezimienny: " + string.Join("; ", widzial.Select(x => $"{x.Tekst} ({Kiedy(x)})")) + "."); if (slyszal.Count > 0) s.Append("\nLudzie mówią, że Bezimienny: " + string.Join("; ", slyszal.Select(x => $"{x.Tekst} ({Kiedy(x)})")) + ".");
        int N(string x) => k.Licznik.GetValueOrDefault(x); var n = new List<string>(); if (N("ZWIERZ") >= 3) n.Add($"ubił już {N("ZWIERZ")} zwierząt i potworów, najwięcej: {string.Join(", ", k.Licznik.Where(x => x.Key.StartsWith("Z:")).OrderByDescending(x => x.Value).Take(2).Select(x => $"{x.Key[2..]} ({x.Value})"))}");
        if (N("SKRZYNIA") >= 2) n.Add($"otwierał cudze skrzynie {N("SKRZYNIA")} razy"); if (N("LOZKO") >= 2) n.Add($"spał w cudzych łóżkach {N("LOZKO")} razy"); if (N("WLAZL") >= 3) n.Add($"wchodził do cudzych domów {N("WLAZL")} razy"); if (N("LEZAL") >= 2) n.Add($"dał się pobić {N("LEZAL")} razy"); if (N("SMAZY") >= 2) n.Add("ciągle smaży mięso"); if (N("SKACZE") >= 2) n.Add("skacze zamiast chodzić");
        if (n.Count > 0) s.Append("\nZ czego jest znany: " + string.Join("; ", n.OrderBy(_ => Random.Shared.Next()).Take(3)) + ".");
        if (Regex.IsMatch(pytanie, @"widzia|zrobił|słysza|co u |co nowego|słychać|co myślisz o mnie|wiesz o mnie|zabił|pobił|kim jestem", RegexOptions.IgnoreCase)) wazne.AddRange(widzial.TakeLast(1).Select(x => $"Widziałeś, że Bezimienny {x.Tekst} ({Kiedy(x)}). Masz o tym swoje zdanie.").Concat(widzial.Count > 0 ? [] : slyszal.TakeLast(1).Select(x => $"Słyszałeś, że Bezimienny {x.Tekst} ({Kiedy(x)}). Masz o tym swoje zdanie.")));
        // relacje: najpierw osoby z pytania, potem stojace obok, na koniec jedna losowa
        if (karta != "") {
            var moje = rel.Where(r => r.Kto == karta && Pora(r.Rozdz, ch)).ToList(); var imiona = moje.Select(r => r.Kogo).Distinct().ToDictionary(x => x, lore.Imiona); var wsp = moje.Where(r => imiona[r.Kogo].Any(i => wspomniane(pytanie, [i]).Count > 0)).ToList(); var bl = L("obok"); var ob = moje.Except(wsp).Where(r => imiona[r.Kogo].Any(i => bl.Contains(i, StringComparer.OrdinalIgnoreCase))).ToList();
            var w = wsp.Take(3).Concat(ob.Take(2)).ToList(); foreach (var r in w) k.Uzyte["R" + r.Tekst] = ++k.Nr; wazne.AddRange(wsp.Take(2).Select(r => r.Tekst)); w.RemoveAll(r => wazne.Contains(r.Tekst)); if (w.Count < 1 && wazne.Count == 0 && Wybierz(k, moje.Except(w), r => "R" + r.Tekst) is { } los) w.Add(los);
            if (w.Count > 0) s.Append("\nTwoje zdanie o innych (wtrąć, gdy pasuje):\n- " + string.Join("\n- ", w.Select(r => r.Tekst)));
        }
        Wydarzenia(k, npc, karta, ch, pytanie, wazne, s);
        if (Wybierz(k, plotki.Where(p => Pora(p.Rozdz, ch) && (p.Kto == "KAZDY" || p.Kto == karta || p.Kto == Grupa(npc))), p => "P" + p.Tekst) is { } pl) { if (Regex.IsMatch(pytanie, @"słychać|co nowego|co u |nowin|plotk|dzieje się|ciekaw", RegexOptions.IgnoreCase) && wazne.Count < 2) wazne.Add("Najświeższa wieść: " + pl.Tekst); else s.Append("\nŚwieża plotka, możesz ją wtrącić, jeśli pasuje: " + pl.Tekst); }
        return s.ToString();
    }
    // nowe kwestie tej postaci jako wzor tonu
    public List<string> Styl(string inst, int ch, int n, int los) { var k = lore.KartaImienna(inst); return k == "" ? [] : kom.Where(x => x.Kto == k && Pora(x.Rozdz, ch)).Select(x => x.Tekst).OrderBy(t => (uint)HashCode.Combine(t, los)).Take(n).ToList(); }
    public string Kat(Kronika k) => Wybierz(k, katy, x => "K" + x) ?? "";
}
record Wydarzenie(string[] Kto, string Rozdz, string Klucz, string[][] Kiedy, string Wie, string Plotka);
