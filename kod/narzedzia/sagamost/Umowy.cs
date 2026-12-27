// Umowy z postacia: handel, wymiana, pobicie kogos, podburzanie, poslaniec, czekanie... Kod rozpoznaje prosbe i liczy, czy sie to oplaca; przy podburzaniu model ocenia slowa.
// Wynik zapada, zanim postac sie odezwie. Gra sprawdza jeszcze, czy da sie to wykonac (AiTalk::execute).
using System.Net.Http.Json;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;

class Umowa : Wyrok { public bool Tak; public string Nazwa = "nic", Komenda = "", Cel = "", Etykieta = "", Zapas = ""; public int Placi, Kwota; public bool Warunek; }
class Towar { public string N = ""; public int Ile, Cena; }
// propozycja postaci, ktora gracz moze przyjac jednym slowem
class Oferta { public Umowa U; public int Epoka, Tury; public string Dodatek = ""; }

partial class Most {
    readonly Dictionary<string, Oferta> oferty = new();
    const string Zgoda = @"^\W*(?:no\s+|to\s+|więc\s+)*(?:zgoda|zgadzam|dobra|dobrze|niech|ok\b|okej|stoi|umowa|bierz|pasuje|tak\b|jasne|przybij|trzymaj|proszę|płacę|masz\b|w porządku)";
    static readonly object SchematPlotki = new { type = "object", properties = new Dictionary<string, object> { ["wiarygodnosc"] = new { type = "string", @enum = new[] { "bzdura", "możliwe", "prawdopodobne" } }, ["waga"] = new { type = "string", @enum = new[] { "żadna", "drobiazg", "zniewaga", "poważna krzywda" } }, ["stosunek"] = new { type = "string", @enum = new[] { "lubi go", "obojętny", "nie znosi go" } } }, required = new[] { "wiarygodnosc", "waga", "stosunek" }, additionalProperties = false };
    static readonly Dictionary<string, JsonElement> SchematPlotkiClaude = JsonSerializer.Deserialize<Dictionary<string, JsonElement>>(JsonSerializer.Serialize(SchematPlotki));

    const string Bicie = @"\b(?:zaatakuj|atakuj|pobij|pobijesz|pobił|pobić|zbij|obij|obijesz|obić|stłucz|sklep\b|sklepiesz|spierz|przyłóż|przywal|załatw|rozwal|zabij|zabić|ubij|zlej|nakop|dokop|dołóż|walcz z|walczyć z|bij się|bić się|daj .{0,15}w (?:mordę|łeb|pysk|zęby)|spuść .{0,20}(?:łomot|manto|lanie)|naucz .{0,25}(?:rozumu|szacunku)|rzuć się na|rozpraw się)";
    const string Donos = @"(?:mówi|gada|powiedzia|nazwa|nazyw|śmie(?:je|ją)|śmiał|obraz|obraż|obgad|ukrad|kradn|okrad|podpieprz|zwin[ąę]|zabra|oszuk|donos|donió|doniós|kablu|naplu|plu(?:je|ł)|planuj|zdradz|twierdzi|rozpowiada|plotk|wyśmiewa|\bkpi|drwi|szydz|chce|chciał|zamierza|podrywa|zniszczy|zepsu|zjadł|wypi[łj]|grozi)";
    const string OTobie = @"\b(?:cię|ciebie|ci|tobie|tobą|twoj\w*|twój|twoi\w*|twą|was|wam|wasz\w*)\b";

    static readonly Dictionary<string, int> Liczby = new() { ["jeden"] = 1, ["jedną"] = 1, ["jedno"] = 1, ["dwa"] = 2, ["dwie"] = 2, ["trzy"] = 3, ["kilka"] = 3, ["parę"] = 3, ["cztery"] = 4, ["pięć"] = 5, ["sześć"] = 6, ["siedem"] = 7, ["osiem"] = 8, ["dziewięć"] = 9, ["dziesięć"] = 10, ["piętnaście"] = 15, ["dwadzieścia"] = 20, ["trzydzieści"] = 30, ["czterdzieści"] = 40, ["pięćdziesiąt"] = 50, ["sześćdziesiąt"] = 60, ["siedemdziesiąt"] = 70, ["osiemdziesiąt"] = 80, ["dziewięćdziesiąt"] = 90, ["sto"] = 100, ["dwieście"] = 200, ["trzysta"] = 300, ["czterysta"] = 400, ["pięćset"] = 500, ["tysiąc"] = 1000 };
    static int Liczba(string t) { var m = Regex.Match(t, @"\b\d{1,6}\b"); if (m.Success) return int.Parse(m.Value); int s = 0; foreach (Match x in Regex.Matches(t.ToLowerInvariant(), @"\p{L}+")) { var w = x.Value; if (Liczby.TryGetValue(w, out var v) || Odmiana.TryGetValue(w, out v)) s += v; } return s; }
    static readonly Dictionary<string, int> Odmiana = new() { ["dwóch"] = 2, ["dwoma"] = 2, ["trzech"] = 3, ["czterech"] = 4, ["pięciu"] = 5, ["sześciu"] = 6, ["siedmiu"] = 7, ["ośmiu"] = 8, ["dziewięciu"] = 9, ["dziesięciu"] = 10, ["piętnastu"] = 15, ["dwudziestu"] = 20, ["trzydziestu"] = 30, ["czterdziestu"] = 40, ["pięćdziesięciu"] = 50, ["sześćdziesięciu"] = 60, ["siedemdziesięciu"] = 70, ["osiemdziesięciu"] = 80, ["dziewięćdziesięciu"] = 90, ["stu"] = 100, ["setkę"] = 100, ["dwustu"] = 200, ["trzystu"] = 300 };
    // kwota tak, jak sie ja mowi; model potrafi ja pomylic, wiec zdanie z inna liczba odpada
    static string Ile(int n, string wal) { bool m = n % 10 is >= 2 and <= 4 && n % 100 is < 12 or > 14; return Ma(wal, "brył") ? $"{n} {(n == 1 ? "bryłkę" : m ? "bryłki" : "bryłek")} rudy" : $"{n} {(n == 1 ? "sztukę" : m ? "sztuki" : "sztuk")} złota"; }
    static bool Kwota(string t, int n) => Regex.Matches(t, @"\d+").Any(m => m.Value == n.ToString()) || !Regex.IsMatch(t, @"\d") && Liczba(t) == n;
    const string Pieniadz = @"\bbrył(?:k|ek)|\brud[yaęąz]\b|\bzłot(?:o|a|em|ych|e)\b|\bmonet";

    // "dwa piwa i 20 bryłek" -> towary z podanej listy; miecz dwureczny wygrywa z mieczem, gdy gracz tak powiedzial
    static List<Towar> Znajdz(string t, List<Towar> lista, string waluta) {
        var o = new List<Towar>(); foreach (var cz in Regex.Split(t, @"\s+(?:i|oraz|plus|a także)\s+|,")) {
            Towar w = null; int n = Liczba(cz);
            if (Ma(cz, Pieniadz)) { if (n > 0) w = new() { N = waluta, Ile = n, Cena = 1 }; }
            else {
                var s = Regex.Matches(Plaski(cz), @"\p{L}{3,}").Select(m => m.Value).ToList(); if (s.Count == 0) continue;
                var tr = lista.Where(x => x.N != waluta).Select(x => { var c = Regex.Matches(Plaski(x.N), @"\p{L}{3,}").Select(m => m.Value).ToList(); return (x, traf: c.Count(q => { var r = q.Length <= 5 && "aeiouyąę".Contains(q[^1]) ? q[..^1] : Rdzen(q); return s.Any(z => z.StartsWith(r) && z.Length <= q.Length + 3); }), c.Count); }).Where(x => x.traf > 0).OrderByDescending(x => x.traf).ThenBy(x => x.Count - x.traf).ThenBy(x => x.x.Cena).FirstOrDefault();
                if (tr.x != null) w = new() { N = tr.x.N, Ile = Math.Max(1, n), Cena = tr.x.Cena };
            }
            if (w != null && o.All(x => x.N != w.N)) o.Add(w);
        }
        return o;
    }
    static string Spis(IEnumerable<Towar> l) => string.Join(", ", l.Select(x => x.Ile == 1 ? x.N : $"{x.N} ({x.Ile})"));
    static string Pola(IEnumerable<Towar> l) => string.Join(";", l.Select(x => x.N + "*" + x.Ile));
    static List<Towar> Rzeczy(string s) => s.Split(';', StringSplitOptions.RemoveEmptyEntries).Select(x => x.Split('*')).Where(x => x.Length >= 3).GroupBy(x => x[0]).Select(g => new Towar { N = g.Key, Ile = g.Sum(x => int.Parse(x[1])), Cena = int.Parse(g.First()[2]) }).ToList();

    // null = zwykla rozmowa
    async Task<Umowa> Uloz(string npc, string imie, string kl, string tekst, Dictionary<string, string> c, int zauf, int day, List<Tura> tury, string sys, List<object> msgs, int epoka, CancellationToken ct) {
        string C(string k) => c.GetValueOrDefault(k, ""); string[] Lista(string k) => C(k).Split(';', StringSplitOptions.RemoveEmptyEntries); if (C("waluta") == "") return null;      // starsza gra
        var wal = C("waluta"); var moje = Rzeczy(C("hero_inv")); int kasa = moje.Where(x => x.N == wal).Sum(x => x.Ile); var gr = swiat.Grupa(npc); bool tchorz = gr is "KOPACZ" or "NOWICJUSZ" or "CHLOP" or "ZBIERACZ" or "MIESZCZANIN", spokojny = C("spokojny") == "1", obrazony = zauf < -15; var tryb = C("tryb");
        Umowa U(string nazwa, string kom, string cel, string et, string pol, string zapas, int placi = 0) => new() { Tak = true, Nazwa = nazwa, Komenda = kom, Cel = cel, Etykieta = et, Placi = placi, Zapas = zapas, Polecenie = "To już postanowione: zgadzasz się. " + pol + " Powiedz to po swojemu i niczego nie odmawiaj." };
        Umowa Nie(string pol, string zapas) => new() { Zapas = zapas, Polecenie = "To już postanowione: odmawiasz. " + pol + " Powiedz to wprost, po swojemu, i niczego nie obiecuj." };
        Umowa Cena(Umowa u, int ile, string za) { if (ile > 10) ile = (ile + 4) / 5 * 5; u.Placi = ile; lock (oferty) oferty[kl] = new() { U = u, Epoka = epoka, Tury = tury.Count }; Prog.Log($"umowa: cena {ile}, {u.Komenda} {u.Cel}"); return new() { Warunek = true, Kwota = ile, Zapas = $"{Ile(ile, wal)}. Płacisz albo nie ma rozmowy.", Polecenie = $"To już postanowione: {za} zrobisz to dopiero za {Ile(ile, wal)}. Podaj dokładnie tę liczbę, powiedz, dlaczego akurat tyle, i poczekaj, aż się zgodzi. Jeszcze niczego nie robisz." }; }
        Oferta of; lock (oferty) { oferty.Remove(kl, out of); }

        // przyjecie warunkow z poprzedniej odpowiedzi
        if (of != null && of.Epoka == epoka && of.Tury + 2 == tury.Count && Ma(tekst, Zgoda) && !Ma(tekst, @"\bnie\b|za drogo|za dużo")) {
            if (of.U.Placi > kasa) return Nie($"Umawialiście się na {of.U.Placi} ({wal}), a on tyle nie ma. Zauważ to.", "Najpierw pokaż, że masz czym płacić.");
            Prog.Log($"umowa przyjeta: {of.U.Komenda} {of.U.Cel} za {of.U.Placi}"); return of.U;
        }
        bool pytanie = tekst.TrimEnd().EndsWith('?'); int daje = Ma(tekst, @"\bdam\b|dorzuc|płac|zapłac|\bza\b|masz\b|oferuj") && Ma(tekst, Pieniadz) ? Liczba(tekst) : 0; daje = Math.Min(daje, kasa);
        var ludzie = Lista("osoby").Concat(Lista("obok")).Where(n => n != imie).Distinct().ToList(); var kto = Wspomniane(tekst, ludzie).FirstOrDefault() ?? "";
        if (kto == "" && Ma(tekst, @"\b(?:go|jego|jemu|mu|nim|on|tego typa|tamtego)\b") && tury.LastOrDefault(t => t.Kto == "on") is { } po) kto = Wspomniane(po.Tekst, ludzie).FirstOrDefault() ?? "";
        bool chron = Lista("chronieni").Contains(kto), silny = Lista("silniejsi").Contains(kto), donos = kto != "" && Ma(tekst, Donos) && Ma(tekst, OTobie), bij = Ma(tekst, Bicie) && !Ma(tekst, @"\bnie (?:bij|atakuj|zabijaj|walcz)");

        // ---- pobicie wskazanej osoby: rozkaz, zlecenie albo podburzanie
        if (kto != "" && (bij || donos && !(pytanie && !Ma(tekst, @"wiesz|słyszał|wiedział")))) {
            if (tryb == "BEAT") return null;
            if (spokojny) return Nie($"Nie jesteś od bicia innych i nie pójdziesz na: {kto}.", "Ja się do cudzych bójek nie mieszam.");
            if (chron) return Nie($"Z tą osobą nie zadzierasz, choćby nie wiem co: {kto}.", "Z nim nie zadzieram. Życie mi miłe.");
            var (wiar, waga, stos) = await Zwaz(kto, tekst, sys, tury, msgs, ct); var slowa = Tresciwe(tekst, kto); string co = "kłamstwo o: " + kto;
            bool powod = donos || waga is not "żadna" && Ma(tekst, @"\bbo\b|ponieważ|przecież|" + Donos), znane = powod && mem.Z(kl, n => n.Podstepy.Any(p => p.Co == co && TenSam(p, "plotka", slowa))), slyszy = Lista("obok").Contains(kto);
            int pkt = (powod && !znane ? wiar switch { "prawdopodobne" => 48, "możliwe" => 32, _ => 0 } + waga switch { "poważna krzywda" => 30, "zniewaga" => 25, "drobiazg" => 8, _ => 0 } : 0) + stos switch { "nie znosi go" => 18, "lubi go" => -25, _ => 0 } + Math.Clamp(zauf, -30, 40) / 2 - (silny ? 20 : 0) - (tchorz ? 5 : 0) - (powod && slyszy ? 15 : 0), prog = zauf >= Lore.ProgSekretu ? 40 : 52;
            int cena = Math.Max(20, (stos switch { "nie znosi go" => 30, "lubi go" => 150, _ => 60 }) + (silny ? 60 : 0) + (tchorz ? 20 : 0) - Math.Clamp(zauf, 0, 40) / 2); // plotka to ryzyko: punkty daja szanse, a o reszcie decyduje los. Sama prosba bez powodu zalezy tylko od punktow
            int szansa = !powod ? (pkt >= prog ? 100 : 0) : znane ? 0 : Math.Clamp(60 + 2 * (pkt - prog), 3, 92), los = Random.Shared.Next(100); bool idzie = los < szansa, wzial = !idzie && !obrazony && daje >= cena;
            Prog.Log($"podburzanie: {kto}, {wiar}, {waga}, {stos}, zaufanie {zauf}, {pkt}/{prog}, szansa {szansa}%, los {los}, cena {cena}, daje {daje}{(znane ? ", juz to slyszal" : "")} -> {(idzie ? "idzie" : wzial ? "idzie za zaplate" : "nie idzie")}");
            if (powod && epoka == mem.Epoka) mem.Z(kl, n => { if (!znane) { n.Podstepy.Add(new() { Co = co, Rodzaj = "plotka", Slowa = string.Join(" ", slowa), Dzien = day, Udana = idzie }); if (n.Podstepy.Count > 20) n.Podstepy.RemoveAt(0); } if (!idzie && (znane || wiar == "bzdura")) { n.Zaufanie = Math.Clamp(n.Zaufanie - 5, -60, 100); Zdarz(n, $"Bezimienny próbował cię napuścić na: {kto}. Nie uwierzyłeś."); } return 0; });
            if (idzie) return U("idę go pobić", "BEAT", kto, powod ? "PLOTKA" : "ZLECENIE", powod ? $"Uwierzyłeś w to, co usłyszałeś o: {kto}. Jesteś wściekły i idziesz mu wlać." : $"Idziesz pobić: {kto}. Z przyjemnością albo z przyjaźni, sam wiesz.", $"{kto}, powiadasz? No to zaraz sobie z nim porozmawiam. Ręcznie.");
            if (wzial) return U("idę go pobić", "BEAT", kto, "ZLECENIE", $"Bierzesz zapłatę i idziesz pobić: {kto}.", "Umowa to umowa. Idę.", daje);
            if (obrazony) return Nie("Bezimienny już cię dość zdenerwował i nic dla niego nie zrobisz.", "Dla ciebie nawet palcem nie kiwnę.");
            if (donos && !bij) return Nie(znane ? "Tę samą historię już ci wciskał. Wypomnij mu to." : slyszy ? $"Ten, o kim mówi, stoi obok i wszystko słyszy: {kto}. Nie dajesz się napuścić, kpisz z tego." : wiar == "bzdura" ? "To zwykłe brednie i widzisz, że chce cię na kogoś napuścić. Powiedz mu to." : $"Może to i prawda, ale za mało, żeby iść się bić. Skomentuj, co usłyszałeś o: {kto}.", znane ? "Już mi to opowiadałeś. Wymyśl coś nowego." : "Ładna bajka. Ale ja się tak łatwo nie dam napuścić.");
            return Cena(U("idę go pobić", "BEAT", kto, "ZLECENIE", $"Bierzesz zapłatę i idziesz pobić: {kto}.", "Umowa stoi. Idę."), cena, $"pójdziesz pobić: {kto}, ale");
        }
        // ---- wskazane zwierze
        var bestie = Lista("zwierzeta").Where(x => !x.EndsWith("(martwe)")).Distinct().ToList();
        if (bij && Wspomniane(tekst, bestie).FirstOrDefault() is { } bes) {
            if (spokojny && gr is "MAGOGNIA" or "MAGWODY" && zauf < 10 || obrazony) return Nie($"Nie będziesz się dla niego bić. Chodzi o: {bes}.", "Sam sobie z tym powalcz.");
            var u = U("atakuję zwierzę", "HUNT", bes, bes, $"Ruszasz teraz na: {bes}.", "Dobra, biorę go na siebie!"); if (!tchorz || zauf >= 10) return u; if (daje >= 15) { u.Placi = daje; return u; } return Cena(u, 15, $"boisz się ({bes}), więc");
        }

        // ---- wiadomosc, sprowadzenie, odciagniecie kogos
        if (kto != "" && Ma(tekst, @"\b(?:powiedz|przekaż|przekażesz|powtórz|zanieś|donieś|poinformuj|zawiadom)\b(?! mi\b| nam\b)") && Regex.Match(tekst, @"(?:,|\b)\s*(?:że|żeby|by|aby|iż)\b\s*(.+)$", RegexOptions.IgnoreCase | RegexOptions.Singleline) is { Success: true } wm) {
            if (obrazony) return Nie("Nie będziesz mu za gońca.", "Nie jestem twoim gońcem."); var tresc = wm.Groups[1].Value.Trim().TrimEnd('.', '?', '!').Replace('|', ' ').Replace('\t', ' '); if (tresc.Length > 160) tresc = tresc[..160];
            var u = U("niosę wiadomość", "CARRY", kto, tresc, $"Idziesz do: {kto}, i powtórzysz mu: \"{tresc}\". Możesz skomentować samą wiadomość.", "Przekażę. Słowo w słowo, prawie."); return zauf >= 0 ? u : daje >= 10 ? Oplac(u, daje) : Cena(u, 10, "wiadomość zaniesiesz, ale");
        }
        if (kto != "" && Ma(tekst, @"\b(?:przyprowadź|sprowadź|zawołaj|przywołaj|ściągnij|przyprowadzisz|zawołasz)\b")) {
            if (obrazony) return Nie("Nie będziesz mu nikogo przyprowadzać.", "Sam sobie po niego idź."); if (chron) return Nie($"Tej osoby nie da się tak po prostu zawołać: {kto}. Bezimienny musi iść sam.", "On do nikogo nie przychodzi. Do niego się chodzi.");
            var u = U("idę po niego", "FETCH", kto, kto, $"Idziesz po: {kto}, i przyprowadzisz go tutaj.", "Dobra, zaraz go tu przyprowadzę."); return zauf >= 0 ? u : daje >= 10 ? Oplac(u, daje) : Cena(u, 10, "pójdziesz po niego, ale");
        }
        if (kto != "" && Ma(tekst, @"\b(?:odciągnij|odwróć|odwrócisz|zagadaj|zagadasz|zagaduj|zajmij)\b") && !Ma(tekst, @"zajmij się")) {
            if (obrazony || spokojny) return Nie("Nie będziesz brać udziału w takich sztuczkach.", "Nie wciągaj mnie w swoje kombinacje."); var u = U("odwracam uwagę", "DISTRACT", kto, kto, $"Idziesz zagadać: {kto}, żeby patrzył na ciebie, a nie na Bezimiennego.", "Zagadam go. Ale nie na długo."); return zauf >= 10 ? u : daje >= 20 ? Oplac(u, daje) : Cena(u, 20, "odwrócisz jego uwagę, ale");
        }

        // ---- zgoda po klotni
        if ((C("walczy") == "1" || zauf < 0) && Ma(tekst, @"przepraszam|przeprosz|wybacz|pogódź|pogodz|przebacz|pokój między|nie gniewaj|zakop\w+ top|mój błąd|zawarli pokój|rozejm")) {
            bool juz = mem.Z(kl, n => n.Podstepy.Any(p => p.Co == "przeprosiny" && p.Dzien == day)); if (juz && daje < 10) return Nie("Dziś już cię przepraszał i to nic nie zmieniło. Same słowa nie wystarczą.", "Przeprosiny już słyszałem. Coś jeszcze?");
            var u = U("godzę się z nim", "PEACE", "", "", "Przyjmujesz przeprosiny i odkładasz broń, ale będziesz mieć go na oku.", "Niech będzie. Ale mam cię na oku.", daje); if (zauf < -30 && daje < 20) return Cena(u, 20, "same przeprosiny to za mało, więc");
            if (epoka == mem.Epoka) mem.Z(kl, n => { n.Podstepy.Add(new() { Co = "przeprosiny", Rodzaj = "przeprosiny", Dzien = day, Udana = true, Wykryta = true }); n.Zaufanie = Math.Max(n.Zaufanie, Math.Min(0, n.Zaufanie + 12)); return 0; }); return u;
        }
        // ---- leczenie: tylko magowie i znachorzy
        if (Ma(tekst, @"\b(?:ulecz|wylecz|uzdrów|opatrz|połataj|uleczysz|wyleczysz|opatrzysz)") && (gr is "MAGOGNIA" or "MAGWODY" || Ma(npc, "VATRAS|SAGITTA|DAMIAN|RIORDIAN|KDF_|KDW_"))) {
            int hp = int.TryParse(C("hero_hp"), out var a) ? a : 1, mx = int.TryParse(C("hero_hpmax"), out var b) ? b : 1; if (hp >= mx) return Nie("Nic mu nie jest, jest cały i zdrowy. Zauważ to.", "Przecież nic ci nie jest."); if (obrazony) return Nie("Nie będziesz go leczyć.", "Poproś kogoś, kto cię lubi.");
            var u = U("leczę go", "HEAL", "", "", "Właśnie go leczysz.", "Stój spokojnie. Zaraz przestanie boleć."); return zauf >= 10 || hp * 10 < mx * 3 ? u : daje >= 20 ? Oplac(u, daje) : Cena(u, 20, "leczenie kosztuje, więc");
        }

        // ---- wymiana, prezent, okno handlu
        var jego = Rzeczy(C("ceny")); var pilne = Lista("inv").Select(x => x.Split('*')).Where(x => x.Length == 3).Select(x => x[0]).ToHashSet(); jego.RemoveAll(x => pilne.Contains(x.N) && x.N != wal);
        if (Ma(tekst, @"\bdam\b|\bdaję|wymie[nń]|zamie[nń]|zamian|w zamian|kupi|kupu|sprzeda|oddam|odkup|oferuj|proponuj|\bmasz\b|\bweź\b|\btrzymaj\b|podaruj|prezent|poczęstuj") && !Ma(tekst, @"w mordę|w łeb|w pysk")) {
            var cz = Regex.Split(tekst, @"\s+(?:za|na|w zamian za|w zamian|to dostaniesz|a ty|a ja)\s+", RegexOptions.IgnoreCase); List<Towar> da = null, chce = null;
            if (cz.Length >= 2) {
                string L = cz[0], P = string.Join(" , ", cz[1..]); var lm = Znajdz(L, moje, wal); var pj = Znajdz(P, jego, wal); var lj = Znajdz(L, jego, wal); var pm = Znajdz(P, moje, wal); bool wprost = lm.Count > 0 && pj.Count > 0, odwrot = lj.Count > 0 && pm.Count > 0;
                if (wprost && odwrot) { bool jaDaje = Ma(L, @"\b(?:ja|mój|moj\w+|dam|daję|oddam|wymienię|zamienię|sprzedam|oferuję|proponuję|masz|weź)\b"); wprost = jaDaje; odwrot = !jaDaje; }
                if (wprost) (da, chce) = (lm, pj); else if (odwrot) (da, chce) = (pm, lj);
            }
            if (da != null && Pola(da) != Pola(chce)) return Wymien(da, chce);
            // sam prezent
            if (!pytanie && cz.Length == 1 && Ma(tekst, @"^\W*(?:no |to |hej |proszę )*(?:masz|weź|trzymaj|proszę|daję|dam|częstuj|to dla ciebie|podaruję|prezent)|dla ciebie|w prezencie|poczęstuj się") && !Ma(tekst, @"\b(?:daj|dasz)\b|jeśli|jak ") && Znajdz(tekst, moje, wal) is { Count: > 0 } pre) {
                foreach (var x in pre) x.Ile = Math.Min(x.Ile, moje.Where(q => q.N == x.N).Sum(q => q.Ile)); pre.RemoveAll(x => x.Ile <= 0); if (pre.Count > 0) {
                    if (obrazony) return Nie($"Nie chcesz od niego prezentów, nawet: {Spis(pre)}.", "Zabierz to. Nie jestem na sprzedaż."); int w = pre.Sum(x => x.Ile * x.Cena); bool dzis = mem.Z(kl, n => n.Podstepy.Any(p => p.Co == "prezent" && p.Dzien == day));
                    if (!dzis && epoka == mem.Epoka) mem.Z(kl, n => { n.Podstepy.Add(new() { Co = "prezent", Rodzaj = "prezent", Dzien = day, Udana = true, Wykryta = true }); n.Zaufanie = Math.Min(100, n.Zaufanie + Math.Clamp(1 + w / 10, 1, 8)); return 0; });
                    return U("biorę prezent", "SWAP", "", Pola(pre), $"Właśnie dostajesz od niego za darmo: {Spis(pre)}. {(w < 5 ? "To drobiazg, ale miły." : "To hojny prezent.")} Podziękuj albo skomentuj, co dostałeś.", "O, dla mnie? No to dzięki.");
                }
            }
        }
        if (Ma(tekst, @"handl|targuj|pokaż.{0,20}(?:towar|co masz)|co masz (?:na sprzedaż|do sprzedania|na wymianę|na handel)|masz coś (?:na sprzedaż|do sprzedania|na wymianę)|(?:chcę|chciał\w*|mogę|możemy|może|da się).{0,25}(?:kupić|sprzedać|wymienić)|kupisz (?:coś|ode)|sprzedasz mi|wymieni(?:my|sz) się|zrób\w* interes|ubij\w* interes|przejrzyj\w* towar") && !Ma(tekst, @"nie (?:chcę|będę) handl")) {
            if (C("walczy") == "1") return null; if (obrazony) return Nie("Nie handlujesz z nim, bo masz go dość.", "Z tobą nie handluję."); bool pusto = jego.All(x => x.N == wal);
            return U("handluję", "TRADE", "", "", $"Zastanów się chwilę na głos, czy ci się to opłaca, i pokaż mu, co masz. {(pusto ? "Prawie nic nie masz, ale obejrzysz, co on ma." : "Masz między innymi: " + string.Join(", ", jego.Where(x => x.N != wal).Take(4).Select(x => x.N)) + ".")}{(zauf < 10 ? " Nie ufasz mu jeszcze, więc patrzysz mu na ręce." : "")}", "No dobra, pokaż, co masz. Tylko bez macania.");
        }

        // ---- idz tam, poczekaj, platna eskorta
        var miejsca = lore.Miejsca.Select(m => m.n).ToList();
        if (Ma(tekst, @"\b(?:zaczekaj|poczekaj|czekaj|zostań|nie ruszaj się)\b") && !Ma(tekst, @"^\W*(?:poczekaj|czekaj|zaczekaj)\W*(?:chwil\w+|moment)?\W*$|idź do siebie|wracaj") && (tryb != "" || Ma(tekst, @"\b(?:tu|tutaj|na mnie|aż|dopóki)\b")))
            return obrazony ? Nie("Nie będziesz na niego czekać.", "Nie mam zamiaru tu sterczeć.") : U("czekam tutaj", "WAIT", "", "", "Zostajesz w tym miejscu i czekasz na niego, aż wróci.", "Dobra, czekam. Tylko nie do zimy.");
        if (Ma(tekst, @"\b(?:idź|pójdź|leć|biegnij|przejdź|pójdziesz)\b") && !Ma(tekst, @"ze mną|za mną|z nami|do siebie|do diabła|do beliara|precz|sobie|spać") && (Wspomniane(tekst, miejsca).FirstOrDefault() ?? (kto != "" ? kto : null)) is { } dok) {
            if (obrazony) return Nie("Nie będzie ci rozkazywał, gdzie masz iść.", "Sam idź."); var wp = lore.Miejsca.FirstOrDefault(m => m.n == dok).wp; var u = U("idę tam", "GO", wp != null ? "WP:" + wp : dok, dok, $"Idziesz teraz w to miejsce i tam na niego poczekasz: {dok}.", "Dobra, spotkamy się na miejscu."); return zauf >= 0 && !spokojny ? u : daje >= 15 ? Oplac(u, daje) : Cena(u, 15, "pójdziesz tam, ale");
        }
        if (daje > 0 && tryb != "FOLLOW" && Ma(tekst, @"chodź|pójdź|za mną|ze mną|ochroniarz|ochrania|osłania|wynaj|najm|towarzysz|pomóż|pomoż") && !Ma(tekst, "prowad")) {
            int cena = Math.Max(15, (tchorz ? 50 : 35) - Math.Clamp(zauf, -10, 40) / 2); if (obrazony) cena += 40; var u = U("idę za nim", "FOLLOW", "", "", $"Bierzesz zapłatę i idziesz z nim jako ochrona.", "Płacisz, więc idę. Prowadź."); return daje >= cena ? Oplac(u, daje) : Cena(u, cena, $"{daje} to za mało, więc");
        }
        return null;

        Umowa Oplac(Umowa u, int ile) { u.Placi = ile; return u; }
        Umowa Wymien(List<Towar> da, List<Towar> chce) {
            if (obrazony) return Nie("Nie robisz z nim interesów, bo masz go dość.", "Z tobą nie robię interesów.");
            if (da.FirstOrDefault(x => moje.Where(q => q.N == x.N).Sum(q => q.Ile) < x.Ile) is { } brak) return Nie($"On wcale nie ma tego, co obiecuje: {brak.N}, sztuk {brak.Ile}. Przyłap go na tym.", "A pokaż no, bo chyba tyle nie masz.");
            if (chce.FirstOrDefault(x => jego.Where(q => q.N == x.N).Sum(q => q.Ile) < x.Ile) is { } mam) return Nie($"Nie masz tylu sztuk: {mam.N}. Masz {jego.Where(q => q.N == mam.N).Sum(q => q.Ile)}.", "Tyle to ja nie mam.");
            // pieniadz i to, co sie zje albo wypije, liczy w calosci; reszte musi dopiero sprzedac
            double Wart(Towar x) => x.Ile * Math.Max(1, x.Cena) * (x.N == wal || Ma(x.N, @"piw|win[oa]|gorzał|ryżów|ziel|mięs|szynk|chleb|ser\b|mikstur|eliksir") ? 1 : 0.6); double ofer = da.Sum(Wart), cena = chce.Sum(x => (double)x.Ile * Math.Max(1, x.Cena)), prog = zauf >= Lore.ProgSekretu ? 0.7 : zauf >= 10 ? 0.85 : 1, r = ofer / cena;
            Prog.Log($"wymiana: {Spis(da)} za {Spis(chce)}, {ofer:0}/{cena:0} = {r:0.00}, prog {prog:0.00}"); Umowa Tak(List<Towar> d) => U("wymieniam się", "SWAP", Pola(chce), Pola(d), $"Policzyłeś i ci się to {(r >= prog * 1.5 ? "bardzo opłaca, wręcz trafiłeś na jelenia, ale nie mów mu tego wprost" : "opłaca")}. Dajesz mu: {Spis(chce)}. Bierzesz: {Spis(d)}.", "Stoi. Dawaj swoje, masz moje.");
            if (r >= prog) return Tak(da); int dopl = (int)Math.Ceiling(cena * prog - ofer); if (dopl > 10) dopl = (dopl + 4) / 5 * 5; if (r < 0.25 * prog && dopl > kasa) return Nie($"To się zupełnie nie opłaca: chce od ciebie {Spis(chce)}, a daje {Spis(da)}. Wyśmiej tę ofertę.", "Za to? Chyba cię słońce przygrzało.");
            var nowe = da.Select(x => new Towar { N = x.N, Ile = x.Ile, Cena = x.Cena }).ToList(); if (nowe.FirstOrDefault(x => x.N == wal) is { } g) g.Ile += dopl; else nowe.Add(new() { N = wal, Ile = dopl, Cena = 1 });
            int razem = nowe.First(x => x.N == wal).Ile; bool stac = razem <= kasa; if (stac) lock (oferty) oferty[kl] = new() { U = Tak(nowe), Epoka = epoka, Tury = tury.Count }; Prog.Log($"wymiana: chce dodatkowo {dopl}");
            return new() { Warunek = true, Kwota = dopl, Zapas = $"Za mało. Dorzuć {Ile(dopl, wal)} i jest twoje.", Polecenie = $"To już postanowione: na razie się nie zgadzasz, bo za {Spis(chce)} daje tylko {Spis(da)} i to się nie opłaca. Policz na głos i zażądaj, żeby dorzucił jeszcze {Ile(dopl, wal)}. Podaj dokładnie tę liczbę.{(stac ? "" : " Widzisz, że tyle przy sobie nie ma.")}" };
        }
    }
    static void Zdarz(Pamiec1 n, string t) { n.Zdarzenia.Add(t); if (n.Zdarzenia.Count > 20) n.Zdarzenia.RemoveAt(0); }

    async Task<(string wiar, string waga, string stos)> Zwaz(string kto, string tekst, string sys, List<Tura> tury, List<object> msgs, CancellationToken ct) {
        var q = $"[To nie rozmowa, tylko ocena. Bezimienny mówi teraz: \"{tekst}\"\nChodzi o osobę: {kto}. Oceń oczami swojej postaci.\nwiarygodnosc = czy {kto} naprawdę mógł to zrobić lub powiedzieć: bzdura = śmieszne, niemożliwe albo sprzeczne; możliwe = mogło tak być; prawdopodobne = konkretne i pasuje do niego.\nwaga = jak bardzo to uderza w ciebie: żadna = nie dotyczy ciebie albo nie podano powodu; drobiazg; zniewaga = obraża cię lub ośmiesza; poważna krzywda = kradzież, zdrada, groźba.\nstosunek = co czujesz do tej osoby według faktów o tobie; gdy jej nie znasz, to obojętny.]";
        try {
            string t = null; if (claude != null) try { var sb = new StringBuilder(); await foreach (var x in claude.Mow(sys, tury.TakeLast(14).Select(t => (t.Kto == "ja", t.Kto == "ja" ? t.Json ?? t.Tekst : t.Tekst)).SkipWhile(t => t.Item1).Append((false, q)).ToList(), SchematPlotkiClaude, ct)) sb.Append(x); t = sb.ToString(); } catch (Exception e) when (!ct.IsCancellationRequested) { Prog.Log("ocena, claude: " + e.Message.Split('\n')[0]); await Lokalny(); }
            if (t == null) { using var c = JsonContent.Create(new { model = (string)cfg["model"], stream = false, keep_alive = "2h", format = SchematPlotki, messages = msgs.Append(new { role = "user", content = q }), options = new { temperature = 0, num_ctx = Ctx, num_predict = 60 } }, options: Luz); using var r = await http.PostAsync((string)cfg["ollama"] + "/api/chat", c, ct); r.EnsureSuccessStatusCode(); t = (string)JsonNode.Parse(await r.Content.ReadAsStringAsync(ct))["message"]["content"]; }
            var o = JsonNode.Parse(t); return ((string)o["wiarygodnosc"], (string)o["waga"], (string)o["stosunek"]);
        } catch (Exception e) when (!ct.IsCancellationRequested) { Prog.Log("ocena plotki nieudana: " + e.Message); return ("możliwe", "drobiazg", "obojętny"); }
    }
    static bool PrzeczyUmowie(string z, Umowa u) => u.Tak ? Ma(z, @"\bnie (?:zrobię|pójdę|dam ci|będę (?:tego|cię|dla)|ma mowy|zgadzam|interesuje mnie)|\bodmawiam\b|zapomnij o tym") : u.Kwota > 0 && Ma(z, Pieniadz + "|dorzuć|dopłać|płac") && Liczba(z) > 0 && !Kwota(z, u.Kwota) || !u.Warunek && Ma(z, @"^\W*(?:zgoda|umowa stoi|stoi|niech będzie|dobra, (?:idę|robię|biorę))\b");

    // wynik pobicia: ZAL <pobity> <kto bil> <PLOTKA|ZLECENIE>. Pobity dowiaduje sie, kto za tym stal
    void Zal(string[] f) => mem.Z(lore.Klucz(f[1]), n => { n.Zaufanie = Math.Clamp(n.Zaufanie - 12, -60, 100); Zdarz(n, f[3] == "PLOTKA" ? $"Pobił cię {f[2]}, bo Bezimienny coś mu o tobie nagadał." : $"Pobił cię {f[2]}. Nasłał go na ciebie Bezimienny."); return 0; });

    // KRZYK <postac> <rodzaj> <kogo>: krotkie zdanie w chwili, gdy cos zaczyna robic
    static readonly Dictionary<string, string[]> Krzyki = new() {
        ["PLOTKA"] = ["{0}! Podobno masz mi coś do powiedzenia? To mów, póki masz zęby!", "Wszystko wiem, {0}! Miły człowiek mi opowiedział!", "{0}, słyszałem, co wygadujesz. Teraz ja mam krótką odpowiedź.", "Chodź no tu, {0}. Wyjaśnimy to sobie bez świadków. Ci, co patrzą, niech się odwrócą.", "To ty, {0}? Świetnie. Szkoda byłoby pobić nie tego."],
        ["ZLECENIE"] = ["Nic osobistego, {0}. Płacą mi.", "{0}, masz pozdrowienia. Dostarczam je pięścią.", "Stój spokojnie, {0}, to pójdzie szybciej.", "{0}! Mam do ciebie sprawę. Sprawa boli.", "Wybacz, {0}. Dzień jak dzień, robota jak robota."],
        ["WIADOMOSC"] = ["Hej, {0}! Mam dla ciebie wiadomość. Nie pytaj, czemu ja.", "{0}, kazali powtórzyć, więc powtarzam.", "Słuchaj, {0}, bo drugi raz nie powiem."],
        ["ZAWOLANIE"] = ["{0}, rusz się, ktoś na ciebie czeka.", "Chodź, {0}. Powiem ci po drodze. Albo nie powiem.", "{0}, wołają cię. Zabierz ze sobą cierpliwość."],
        ["ZAGADUJE"] = ["{0}, spójrz na mnie. Nie, nie tam. Na mnie.", "Powiedz, {0}, ta chmura też ci przypomina ścierwojada?", "{0}, mam pytanie. Długie. Usiądź.", "Nie odwracaj się, {0}, bo mi się wątek urwie."],
    }, KrzykiCzyste = new() {
        ["PLOTKA"] = ["{0}! Wiem, co o mnie mówisz!", "Teraz mi za to odpowiesz, {0}.", "Myślałeś, że się nie dowiem, {0}?"], ["ZLECENIE"] = ["Nic osobistego, {0}.", "Ktoś ma do ciebie żal, {0}.", "Broń się, {0}."],
        ["WIADOMOSC"] = ["{0}, mam dla ciebie wiadomość.", "Posłuchaj, {0}. Kazano mi coś przekazać."], ["ZAWOLANIE"] = ["{0}, chodź ze mną.", "Ktoś chce z tobą mówić, {0}."], ["ZAGADUJE"] = ["{0}, masz chwilę?", "Muszę cię o coś zapytać, {0}."],
    };
    int krzyk = Random.Shared.Next(100);
    void Krzyknij(string[] f) { if (!glosGotowy || !(Prog.Czysta ? KrzykiCzyste : Krzyki).TryGetValue(f[2], out var l)) return; var t = string.Format(l[Interlocked.Increment(ref krzyk) % l.Length], f[3]); int ep = mem.Epoka; _ = Task.Run(() => { try { var p = Nagraj(t, f[1]); if (ep == mem.Epoka) Send("BARK", f[1], t, p); } catch (Exception e) { Prog.Log("BLAD okrzyku " + e.Message); } }); }
}
