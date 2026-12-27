// Przedmioty z zadan: postac ich pilnuje i na sama prosbe nie odda, ale dobry podstep dziala. Model ocenia probe, o wyniku decyduje kod, dopiero potem postac mowi.
using System.Net.Http.Json;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;

class Proba1 { public string Co { get; set; } = ""; public string Rodzaj { get; set; } = ""; public string Slowa { get; set; } = ""; public int Dzien { get; set; } public bool Udana { get; set; } public bool Wykryta { get; set; } }
class Wyrok { public string Co = "", Polecenie = ""; public bool Oddaje; }

partial class Most {
    static readonly string[] Oceny = ["nie chce go dostać", "sama prośba", "słaby podstęp", "wiarygodny podstęp"], Rodzaje = ["brak", "przełożony", "zamiana", "powód", "pochlebstwo", "groźba"];
    static readonly object SchematOceny = new { type = "object", properties = new Dictionary<string, object> { ["rodzaj"] = new { type = "string", @enum = Rodzaje }, ["proba"] = new { type = "string", @enum = Oceny } }, required = new[] { "rodzaj", "proba" }, additionalProperties = false };
    static readonly Dictionary<string, JsonElement> SchematOcenyClaude = JsonSerializer.Deserialize<Dictionary<string, JsonElement>>(JsonSerializer.Serialize(SchematOceny));

    // na co ta postac jest podatna, zawsze to samo
    string Slabosc(string npc, string kl) => swiat.Grupa(npc) switch { "KOPACZ" or "STRAZNIK" or "SWIATYNNY" or "STRAZ" or "PALADYN" => "przełożony", "SZKODNIK" or "BANDYTA" or "PIRAT" or "NAJEMNIK" => "zamiana", "MAGOGNIA" or "MAGWODY" => "powód", _ => new[] { "zamiana", "pochlebstwo", "powód" }[kl.Aggregate(7, (a, c) => (a * 31 + c) & 0xffff) % 3] };
    static string Wskazowka(string s) => s switch { "przełożony" => "liczy się dla ciebie tylko słowo tych, którzy stoją nad tobą", "zamiana" => "za darmo nic nie ma, każda rzecz ma swoją cenę", "pochlebstwo" => "nikt tu nie docenia, jaki jesteś ważny", _ => "musiałby mieć naprawdę dobry, konkretny powód" };

    // o ktory pilnowany przedmiot chodzi teraz albo w poprzedniej kwestii gracza
    static string Chodzi(string tekst, List<Tura> tury, List<string> pilne, IEnumerable<string> inne) => pilne.Count == 0 ? "" : Nazwany(tekst, pilne) ?? (Nazwany(tekst, inne) != null ? "" : null) ?? (tury.LastOrDefault(t => t.Kto == "on") is { } o ? Nazwany(o.Tekst, pilne) : null) ?? "";
    // gracz mowi "list", a nie "List do Magow Ognia": wystarczy jedno slowo nazwy, wygrywa najwiecej trafien
    static string Nazwany(string t, IEnumerable<string> pilne) { var s = Regex.Matches(Plaski(t), @"\p{L}{3,}").Select(m => m.Value).ToList(); return pilne.Select(p => (p, n: Regex.Matches(Plaski(p), @"\p{L}{3,}").Select(m => m.Value).Count(x => { var r = x.Length <= 4 && "aeiouy".Contains(x[^1]) ? x[..^1] : Rdzen(x); return s.Any(q => q.StartsWith(r) && q.Length <= x.Length + 3); }))).Where(x => x.n > 0).OrderByDescending(x => x.n).Select(x => x.p).FirstOrDefault(); }
    static HashSet<string> Tresciwe(string t, string co) => Lore.Rdzenie(t).Except(Lore.Rdzenie(co + " daj oddaj dawaj potrzebuję proszę mnie tobie ciebie teraz może tego twój masz żebyś przecież bardzo naprawdę błagam natychmiast szybko wreszcie chcę chciałbym muszę dostać przekaż poproszę weźmie wezmę zabiorę tylko jeszcze cześć witaj słuchaj dobrze sobie koniecznie pożycz")).ToHashSet();
    static bool TenSam(Proba1 p, string rodzaj, HashSet<string> s) { var d = p.Slowa.Split(' ', StringSplitOptions.RemoveEmptyEntries).ToHashSet(); int m = Math.Min(d.Count, s.Count); if (m == 0) return p.Rodzaj == rodzaj; double w = (double)d.Count(s.Contains) / m; return w >= 0.6 || p.Rodzaj == rodzaj && w >= 0.3; }

    async Task<(string rodzaj, string proba)> Ocen(string co, string tekst, string sys, List<Tura> tury, List<object> msgs, CancellationToken ct) {
        var q = $"[To nie rozmowa, tylko ocena. Pilnujesz przedmiotu: {co}. Bezimienny mówi teraz: \"{tekst}\"\nCzym próbuje cię skłonić, żebyś mu go oddał?\nrodzaj: przełożony = powołuje się na rozkaz lub prośbę kogoś ważnego; zamiana = proponuje coś w zamian; powód = tłumaczy, po co mu to; pochlebstwo = chwali cię; groźba = straszy; brak = nic z tego.\nproba:\n- nie chce go dostać: tylko o nim wspomina albo pyta\n- sama prośba: prosi, żąda albo nalega i nie podaje żadnego powodu\n- słaby podstęp: powód jest mglisty, śmieszny albo sam sobie przeczy\n- wiarygodny podstęp: konkretny i spójny powód, który pasuje do ciebie i do tego świata, choćby był zmyślony]";
        try {
            string t = null; if (claude != null) try { var sb = new StringBuilder(); await foreach (var x in claude.Mow(sys, tury.TakeLast(14).Select(t => (t.Kto == "ja", t.Kto == "ja" ? t.Json ?? t.Tekst : t.Tekst)).SkipWhile(t => t.Item1).Append((false, q)).ToList(), SchematOcenyClaude, ct)) sb.Append(x); t = sb.ToString(); } catch (Exception e) when (!ct.IsCancellationRequested) { Prog.Log("ocena, claude: " + e.Message.Split('\n')[0]); await Lokalny(); }
            // ten sam poczatek co w wlasciwym zapytaniu, wiec serwer nie liczy go dwa razy
            if (t == null) { using var c = JsonContent.Create(new { model = (string)cfg["model"], stream = false, keep_alive = "2h", format = SchematOceny, messages = msgs.Append(new { role = "user", content = q }), options = new { temperature = 0, num_ctx = Ctx, num_predict = 60 } }, options: Luz); using var r = await http.PostAsync((string)cfg["ollama"] + "/api/chat", c, ct); r.EnsureSuccessStatusCode(); t = (string)JsonNode.Parse(await r.Content.ReadAsStringAsync(ct))["message"]["content"]; }
            var o = JsonNode.Parse(t); return ((string)o["rodzaj"], (string)o["proba"]);
        } catch (Exception e) when (!ct.IsCancellationRequested) { Prog.Log("ocena podstepu nieudana: " + e.Message); return ("brak", "sama prośba"); }
    }

    async Task<Wyrok> Rozstrzygnij(string npc, string kl, string co, string tekst, int zauf, int day, string sys, List<Tura> tury, List<object> msgs, int epoka, CancellationToken ct) {
        // samo pytanie o rzecz to jeszcze nie proba wyludzenia
        if (tekst.TrimEnd().EndsWith('?') && !Ma(tekst, @"\b(?:da[jcms]|dał|odda|przeka|odeb|odbi|zabr|zabi[eo]r|wez|weź|wzi|pożycz|potrzeb|przyn|zani|dosta|zamia|zamie|wymi|sprzeda|kup|nale[żz]|chc|kaza|każ|prosz|pros[ii]|oszcz)")) { Prog.Log($"pilnuje {co}: tylko pytanie"); return null; }
        // model potrafi uznac za podstep nawet gole "daj mi to", wiec bez powodu ani zaplaty nie ma czego oceniac
        bool gola = Tresciwe(tekst, co).Count < 3 && !Ma(tekst, @"\bdam\b|zamian|wymie|zapłac|płacę|kupi|bryłek|złot|srebr");
        var (rodzaj, proba) = gola ? ("brak", Oceny[1]) : await Ocen(co, tekst, sys, tury, msgs, ct); if (proba == Oceny[0]) { Prog.Log($"pilnuje {co}: tylko rozmowa"); return null; }
        var slab = Slabosc(npc, kl); var s = Tresciwe(tekst, co); bool podstep = proba.EndsWith("podstęp") && rodzaj is not ("brak" or "groźba");
        bool znany = podstep && mem.Z(kl, n => n.Podstepy.Any(p => TenSam(p, rodzaj, s)));
        int pkt = !podstep ? 0 : (proba == Oceny[3] ? 70 : 35) + (rodzaj == slab ? 20 : -10) + Math.Clamp(zauf, -30, 40) / 2, prog = zauf >= Lore.ProgSekretu ? 45 : 60; bool tak = podstep && !znany && pkt >= prog, klamstwo = podstep && !tak && (znany || rodzaj is "przełożony" or "powód");
        Prog.Log($"pilnuje {co}: {proba}, {rodzaj}, slabosc {slab}, zaufanie {zauf}, {pkt}/{prog}{(znany ? ", juz to slyszal" : "")} -> {(tak ? "oddaje" : "odmawia")}");
        if (podstep && epoka == mem.Epoka) mem.Z(kl, n => {
            if (!znany) { n.Podstepy.Add(new() { Co = co, Rodzaj = rodzaj, Slowa = string.Join(" ", s), Dzien = day, Udana = tak }); if (n.Podstepy.Count > 20) n.Podstepy.RemoveAt(0); }
            if (klamstwo) { n.Zaufanie = Math.Clamp(n.Zaufanie - 6, -60, 100); n.Zdarzenia.Add($"Bezimienny próbował wyłudzić od ciebie: {co}. Nie dałeś się nabrać."); if (n.Zdarzenia.Count > 20) n.Zdarzenia.RemoveAt(0); } return 0; });
        return new() { Co = co, Oddaje = tak, Polecenie = tak
            ? $"To już postanowione: przekonał cię i właśnie teraz wręczasz mu: {co}. Powiedz wprost, że mu to dajesz, i dlaczego dałeś się przekonać. Niczego nie odmawiaj."
            : $"To już postanowione: nie oddajesz mu tego: {co}. Odmów wprost, po swojemu. {(znany ? "Tę samą sztuczkę już u ciebie próbował, wypomnij mu to." : klamstwo ? "Widzisz, że kręci, i mówisz mu to." : "Sama prośba to za mało, bo to ważna rzecz.")} Daj przy okazji do zrozumienia, że {Wskazowka(slab)}." };
    }
    // nastepnego dnia oszukany sie orientuje; zwraca, co ma wypomniec
    string Orientuje(string kl, int day) => mem.Z(kl, n => {
        var p = n.Podstepy.FirstOrDefault(p => p.Udana && !p.Wykryta && p.Dzien < day); if (p == null) return ""; p.Wykryta = true; n.Zaufanie = Math.Clamp(n.Zaufanie - 15, -60, 100);
        if (p.Co.StartsWith("kłamstwo o: ")) { Zdarz(n, $"Bezimienny napuścił cię kłamstwem na: {p.Co[12..]}. Wyszło to na jaw następnego dnia."); return $"Dowiedziałeś się, że Bezimienny nakłamał ci, żebyś kogoś pobił: {p.Co[12..]}. Wypomnij mu to."; }
        n.Zdarzenia.Add($"Bezimienny wyłudził od ciebie podstępem: {p.Co}. Zorientowałeś się dopiero następnego dnia."); if (n.Zdarzenia.Count > 20) n.Zdarzenia.RemoveAt(0); return $"Zorientowałeś się, że Bezimienny cię oszukał i wyłudził: {p.Co}. Wypomnij mu to."; });
    // zdanie sprzeczne z tym, co juz postanowione
    static bool Przeczy(string z, Wyrok w) => w.Oddaje ? Ma(z, @"\bnie (?:dam|oddam|daję|oddaję|dostaniesz|mogę ci (?:tego |go |jej )?(?:dać|oddać))") : Ma(z, @"^\W*(?:no |dobra,? |to |więc |proszę,? )*(?:masz\b(?! rację| jak| co| do | tup| czel| pecha| szcz)|trzymaj\b(?! się)|bierz\b|weź (?:to|go|ją)|łap\b|oto )|\b(?:daję ci|oddaję ci|oddam ci (?:to|go|ją)|dam ci (?:to|go|ją))\b") && !Ma(z, @"\bnie (?:oddam|dam|daję|oddaję)");
}
