// Losy postaci: to, co w trakcie gry wydarzylo sie w ich sprawie. Kazda postac ma wlasny plik pamiec/<zapis>/<postac>.txt; karty w lore zostaja nietkniete.
using System.Text;
using System.Text.RegularExpressions;

class Los {
    public int Rozdz, Dzien = -1, Czesc; public string Zadanie = "", Tekst = ""; public bool Wie = true;
    const string NieWie = " (jeszcze o tym nie wie)";
    static string Miejsce(int c) => c == 1 ? "Kolonia, " : c == 2 ? "Khorinis, " : "";     // dni i rozdzialy licza sie w kazdej czesci osobno
    public string Kiedy => Dzien < 0 ? "wcześniej" : $"{Miejsce(Czesc)}rozdział {Rozdz}, dzień {Dzien}";
    public string Tresc => (Zadanie != "" ? $"„{Zadanie}”: " : "") + Tekst;
    public override string ToString() => $"- [{Kiedy}] {Tresc}{(Wie ? "" : NieWie)}";
    public static Los Z(string l) {
        l = l.Trim(); if (l == "" || l[0] == '#') return null; var x = new Los(); if (l.EndsWith(NieWie.Trim())) { x.Wie = false; l = l[..^NieWie.Trim().Length].TrimEnd(); }
        var m = Regex.Match(l, @"^- \[(?:wcześniej|(?:(?<c>Kolonia|Khorinis), )?rozdział (\d+), dzień (\d+))\] (?:„(.+?)”: )?(.*)$"); if (!m.Success) { x.Tekst = l.TrimStart('-', ' '); return x; }     // linia dopisana recznie
        if (m.Groups[1].Success) { x.Rozdz = int.Parse(m.Groups[1].Value); x.Dzien = int.Parse(m.Groups[2].Value); x.Czesc = m.Groups["c"].Value switch { "Kolonia" => 1, "Khorinis" => 2, _ => 0 }; } x.Zadanie = m.Groups[3].Value; x.Tekst = m.Groups[4].Value; return x;
    }
}

// Rozpoznaje, o kim mowi wpis w dzienniku. Imie musi byc z wielkiej litery, odmienione po polsku.
class KtoTo {
    readonly Dictionary<string, (string klucz, Regex rx)> kto = new();
    const string Ogolne = @"^(Strażnik|Kopacz|Cień|Szkodnik|Najemnik|Nowicjusz|Mag|Zbieracz|Kobieta|Niewolnic|Obywatel|Mieszczan|Chłop|Farmer|Żołnierz|Rycerz|Paladyn|Bandyta|Pirat|Łowca|Uchodźca|Duch|Ork|Szaman|Kucharz|Kupiec|Handlarz|Myśliwy|Robotnik|Marynarz|Żebrak|Skazaniec|Ochroniarz|Posłaniec|Wojownik|Świątynny|Ty$|Ja$)";
    public void Dodaj(string imie, string klucz) { imie = imie.Trim(); if (imie.Length < 3 || !char.IsUpper(imie[0]) || Regex.IsMatch(imie, Ogolne)) return; kto[imie] = (klucz, Wzor(imie)); }
    static Regex Wzor(string imie) => new(@"(?<!\p{L})" + string.Join(@"\s+", imie.Split(' ', StringSplitOptions.RemoveEmptyEntries).Select(Slowo)) + @"(?!\p{L})", RegexOptions.CultureInvariant);
    static string Slowo(string w) {
        const string Kon = "(?:a|ą|e|ę|i|ie|o|u|y|owi|em|iem|ego|emu|ym|im|go|mu|m)?"; string R(string x) => Regex.Escape(x).Replace("ó", "[óo]"); if (w == "Zły") return "Zł(?:y|ego|emu|ym)";
        if (w.Length < 3) return R(w); if (w.Length == 3 && "aeiouy".Contains(w[^1])) return R(w);
        if (w.EndsWith("ka")) return R(w[..^2]) + "(?:k" + Kon + "|ce)"; if ("aeioy".Contains(w[^1])) return R(w[..^1]) + "(?:" + w[^1] + "'?" + Kon + "|" + Kon + ")"; return R(w) + Kon;
    }
    public string Zaznacz(string t, string klucz) { foreach (var (k, rx) in kto.Values) if (k == klucz && rx.IsMatch(t)) return rx.Replace(t, "$0 [to ty]", 1); return t; }
    // dluzsze imiona najpierw: "Cor Kalom" nie liczy sie drugi raz jako ktos inny
    public List<string> W(string t) { var r = new List<string>(); foreach (var (_, (k, rx)) in kto.OrderByDescending(x => x.Key.Length)) if (rx.IsMatch(t)) { if (!r.Contains(k)) r.Add(k); t = rx.Replace(t, "#"); } return r; }
}

partial class Most {
    KtoTo kto = new(); readonly HashSet<string> zmienione = new();
    const int Najwiecej = 40;
    void NowiLudzie() { kto = new(); foreach (var k in lore.Karty) foreach (var i in lore.Imiona(k)) kto.Dodaj(i, k); }
    // PEOPLE <imie,INSTANCJA;...>: osoby jedyne o tym imieniu w obecnym swiecie
    void Ludzie(string[] f) { foreach (var x in f[1].Split(';', StringSplitOptions.RemoveEmptyEntries)) if (x.LastIndexOf(',') is var i and > 0) kto.Dodaj(x[..i], lore.Klucz(x[(i + 1)..])); }
    void Dopisz(string klucz, Los l) {
        mem.Z(klucz, n => { if (n.Losy.Any(x => x.Tekst == l.Tekst && x.Zadanie == l.Zadanie)) return 0; n.Losy.Add(l); if (n.Losy.Count > Najwiecej) n.Losy.RemoveAt(0); return 0; }); lock (zmienione) zmienione.Add(klucz);
    }
    // na biezaco do plikow; zapis gry kopiuje je do katalogu swojego slotu
    void Utrwal() { List<string> z; lock (zmienione) { z = zmienione.ToList(); zmienione.Clear(); } if (z.Count == 0 || gra == 0) return; mem.ZapiszLosy("biezaca" + gra, z); Prog.Log("losy: " + string.Join(", ", z)); }

    // STORY <WPIS|STAN> <zadanie> <stan> <tekst> <nr wpisu> <dzien> <rozdzial> <rozmowca>; STORYEND konczy paczke
    void Fabula(string[] f) {
        string zad = f[2].Replace('”', '"').Trim(), t = Regex.Replace(f[4], @"\s+", " ").Trim(), roz = f[8] == "" ? "" : lore.Klucz(f[8]); int stan = int.Parse(f[3]); bool wpis = f[1] == "WPIS", koniec = stan is 2 or 3;
        if (!wpis && !koniec || !Kron(k => k.Znane.Add(zad + (wpis ? "#" + f[5] : "!" + stan)))) return;
        Los L(string x, bool wie) => new() { Rozdz = int.Parse(f[7]), Dzien = int.Parse(f[6]), Czesc = lore.Druga ? 2 : 1, Zadanie = zad, Tekst = x, Wie = wie };
        if (wpis) {
            if (t == "") return; if (t.Length > 400) t = t[..400].TrimEnd() + "..."; if (roz != "") Dopisz(roz, L(t, true));
            // o kims mowa, ale go przy tym nie bylo: dowie sie, gdy sprawa sie skonczy
            foreach (var k in kto.W(zad + ". " + t).Where(k => k != roz)) Dopisz(k, L(t, koniec)); return;
        }
        var czyje = mem.Wszyscy().Where(k => mem.Z(k, n => { bool m = false; foreach (var x in n.Losy.Where(x => x.Zadanie == zad)) x.Wie = m = true; return m; })).ToHashSet(); if (roz != "") czyje.Add(roz); czyje.UnionWith(kto.W(zad));
        foreach (var k in czyje) Dopisz(k, L(stan == 2 ? "Bezimienny doprowadził tę sprawę do końca." : "Bezimienny zawalił tę sprawę.", true));
    }
    // czyny wobec konkretnej osoby: do jej pliku i do plikow tych, ktorzy maja z nia cos wspolnego
    void CzynWobec(string[] f) {
        if (f.Length < 10 || f[9] == "" || f[1] is not ("ZABIL" or "POBIL" or "LEZAL")) return; var k = lore.Klucz(f[9]); var karta = lore.KartaImienna(f[9]);
        var l = () => new Los { Dzien = int.Parse(f[3]), Czesc = lore.Druga ? 2 : 1, Rozdz = Math.Max(1, int.Parse(f[6])), Tekst = f[1] switch { "ZABIL" => $"Bezimienny zabił: {f[2]}.", "POBIL" => $"Bezimienny pobił do nieprzytomności: {f[2]}.", _ => $"{f[2]} powalił Bezimiennego." } };
        Dopisz(k, l()); if (karta != "" && f[1] != "LEZAL") foreach (var z in swiat.Zwiazani(karta).Where(z => z != k)) Dopisz(z, l()); Utrwal();
    }
    // do zapytania: sprawy tej postaci oraz to, co wiadomo o osobach, o ktore pyta gracz
    string OLosach(string kl, string imie, string pytanie, List<string> wazne) {
        // dziennik pisze Bezimienny; bez tego postac brala jego "ja" za siebie
        string Mnie(Los l) => l.Zadanie == "" || l.Tekst.StartsWith("Bezimienny ") ? (l.Zadanie != "" ? $"„{l.Zadanie}”: " : "") + l.Tekst.Replace($"pobił do nieprzytomności: {imie}.", "pobił cię do nieprzytomności.").Replace($"zabił: {imie}.", "zabił cię, a jednak stoisz tu żywy.").Replace($"{imie} powalił Bezimiennego.", "Ty powaliłeś Bezimiennego.") : $"Bezimienny zapisał w dzienniku: „{kto.Zaznacz(l.Tekst, kl)}”";
        var s = new StringBuilder(); var q = Lore.Rdzenie(pytanie).Except(Lore.Rdzenie("Bezimienny zadanie sprawa kiedy gdzie jestem jesteś może tylko mnie ciebie")).ToHashSet(); int Ile(Los l) => Lore.Rdzenie(l.Tresc).Count(q.Contains);
        var moje = mem.Z(kl, n => n.Losy.Where(l => l.Wie).ToList()); var traf = moje.Where(l => Ile(l) > 0).OrderByDescending(Ile).Take(2).ToList(); if (traf.Count > 0 && Ile(traf[0]) >= 2 && wazne.Count < 2) wazne.Add($"{Mnie(traf[0])} (W dzienniku „ja” to Bezimienny, a {imie} to ty. Opowiedz to ze swojej strony.)");
        else if (wazne.Count < 2 && Regex.IsMatch(pytanie, @"pamięta|poznaj|witaj|cześć|co u |zrobił|jak się|gniewasz|zły na", RegexOptions.IgnoreCase) && moje.LastOrDefault(l => l.Zadanie == "" && Mnie(l) != l.Tekst) is { } cz) wazne.Add($"{Mnie(cz)} Dobrze to pamiętasz i masz o tym swoje zdanie.");
        var w = moje.Where(l => traf.Contains(l) || moje.IndexOf(l) >= moje.Count - 4).ToList(); if (w.Count > 0) s.Append("\nCo wydarzyło się w sprawach, które cię dotyczą:\n" + string.Join("\n", w.Select(l => $"- [{l.Kiedy}] {Mnie(l)}")));
        foreach (var o in kto.W(pytanie).Where(o => o != kl).Take(2)) if (mem.Z(o, n => n.Losy.Where(l => l.Wie && !w.Any(x => x.Tekst == l.Tekst)).TakeLast(3).ToList()) is { Count: > 0 } ich) { if (wazne.Count < 2) wazne.Add($"{Mnie(ich[^1])} Słyszałeś o tym. Powiedz wprost, co się stało, i co o tym sądzisz."); s.Append("\nCo ludzie mówią o osobie, o którą pyta:\n" + string.Join("\n", ich.Select(l => $"- [{l.Kiedy}] {Mnie(l)}"))); }
        return s.ToString();
    }
}
