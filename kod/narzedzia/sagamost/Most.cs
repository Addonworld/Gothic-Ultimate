// Rozmowa z postaciami: gra <-> Whisper (mowa->tekst), Ollama albo Claude (odpowiedz i decyzja), Piper z modulatorem (tekst->mowa). Do internetu idzie tylko tekst i tylko przy silniku "claude".
using System.Diagnostics; using System.Net; using System.Net.Http.Json; using System.Net.Sockets; using System.Text; using System.Text.Json; using System.Text.Json.Nodes; using System.Text.RegularExpressions;
using NAudio.CoreAudioApi; using NAudio.Wave; using NAudio.Wave.SampleProviders; using Whisper.net;

record Tura(string Kto, string Tekst, string Kiedy, string Json = null);
class Pamiec1 { public string Skrot { get; set; } = ""; public List<Tura> Tury { get; set; } = new(); public int DzienPrezentu { get; set; } = -1; public int Zaufanie { get; set; } public List<string> Zdarzenia { get; set; } = new(); public List<Proba1> Podstepy { get; set; } = new(); public Kronika Kronika { get; set; } [System.Text.Json.Serialization.JsonIgnore] public List<Los> Losy = new(); }

// Pamiec biezacej gry jest w RAM; zapis i odczyt gry kopiuje ja do / z pliku tego samego slotu.
class Pamiec {
    readonly object L = new(); Dictionary<string, Pamiec1> m = new(); public int Epoka; static readonly JsonSerializerOptions O = new() { WriteIndented = true, Encoder = System.Text.Encodings.Web.JavaScriptEncoder.UnsafeRelaxedJsonEscaping };
    static string Plik(string slot) => Path.Combine(Prog.Dir, "pamiec", Regex.Replace(slot, @"[^\w\-]", "") + ".json");
    public void Nowa() { lock (L) { m = new(); Epoka++; } }
    public void Zapisz(string slot) { lock (L) { var f = Plik(slot); Directory.CreateDirectory(Path.GetDirectoryName(f)); File.WriteAllText(f + ".tmp", JsonSerializer.Serialize(m, O)); File.Move(f + ".tmp", f, true); UsunLosy(slot); ZapiszLosy(slot, Wszyscy()); } }
    // losy postaci leza obok, po jednym pliku na postac: pamiec/<zapis>/<postac>.txt
    static string Katalog(string slot) => Plik(slot)[..^5]; static string Nazwa(string npc) => Regex.Replace(npc, @"[^\w\-]", "");
    public List<string> Wszyscy() { lock (L) return m.Keys.Where(k => k[0] != '#').ToList(); }
    public void ZapiszLosy(string slot, IEnumerable<string> kto) { lock (L) foreach (var k in kto) if (m.TryGetValue(k, out var n) && n.Losy.Count > 0) { Directory.CreateDirectory(Katalog(slot)); File.WriteAllText(Path.Combine(Katalog(slot), Nazwa(k) + ".txt"), $"# {k}: co wydarzyło się w tej grze. Gra dopisuje linie sama, możesz też dodać własne.\n" + string.Join("\n", n.Losy) + "\n"); } }
    public static void UsunLosy(string slot) { var d = Katalog(slot); if (!Directory.Exists(d)) return; foreach (var f in Directory.GetFiles(d, "*.txt")) File.Delete(f); if (!Directory.EnumerateFileSystemEntries(d).Any()) Directory.Delete(d); }
    void CzytajLosy(string slot) { if (Directory.Exists(Katalog(slot))) foreach (var f in Directory.GetFiles(Katalog(slot), "*.txt")) { var k = Path.GetFileNameWithoutExtension(f); if (!m.TryGetValue(k, out var n)) m[k] = n = new(); n.Losy = File.ReadLines(f).Select(Los.Z).Where(l => l != null).ToList(); } }
    public void Wczytaj(string slot) { lock (L) { Epoka++; m = new(); var f = Plik(slot); if (File.Exists(f)) try { m = JsonSerializer.Deserialize<Dictionary<string, Pamiec1>>(File.ReadAllText(f)) ?? new(); } catch (JsonException e) { Prog.Log("uszkodzona pamiec " + f + ": " + e.Message); File.Copy(f, f + ".uszkodzona", true); } CzytajLosy(slot); } }
    public T Z<T>(string npc, Func<Pamiec1, T> f) { lock (L) { if (!m.TryGetValue(npc, out var n)) m[npc] = n = new(); return f(n); } }
    public static void Usun(string slot) { var f = Plik(slot); if (File.Exists(f)) File.Delete(f); UsunLosy(slot); }
}

// Karty postaci wedlug lore/CZYTAJ: swiat + karta, "[n+]" od rozdzialu n, "Sekret" dopiero przy zaufaniu.
class Lore {
    readonly string dir = Prog.Lore; readonly Dictionary<string, (string karta, string dop)> mapa = new(StringComparer.OrdinalIgnoreCase); readonly string[] kopacze; readonly Dictionary<string, List<string>> kwestie = new(StringComparer.OrdinalIgnoreCase); readonly Dictionary<string, string> teraz = new(StringComparer.OrdinalIgnoreCase); readonly List<(string inst, string stan, string t)> terazPo = new(); HashSet<string> stan = new(); public readonly List<(string n, string wp)> Miejsca = new(); readonly int czesc; readonly List<string> naglowki = new();
    public const int ProgSekretu = 30; public bool Druga => czesc == 2;
    // co juz zaszlo w swiecie; gra przysyla to z kazda rozmowa i kazdym czynem
    public string Stan { set => stan = value.Split(',', StringSplitOptions.RemoveEmptyEntries).ToHashSet(); }
    public bool Stoi(string war) => war.Split('&', StringSplitOptions.RemoveEmptyEntries).All(w => w[0] == '!' ? !stan.Contains(w[1..]) : stan.Contains(w));
    // {&NAZWA} na koncu wiersza: wiersz tylko po tym wydarzeniu, {&!NAZWA}: tylko przed nim
    string PoStanie(string t) => string.Join("\n", t.Replace("\r", "").Split('\n').Select(l => Regex.Match(l, @"^(.*?)\s*\{&([^}]+)\}$") is { Success: true } m ? (Stoi(m.Groups[2].Value) ? m.Groups[1].Value : null) : l).Where(l => l != null));
    string Teraz(string inst) { var w = terazPo.LastOrDefault(x => x.inst.Equals(inst, StringComparison.OrdinalIgnoreCase) && Stoi(x.stan)); return w.t ?? teraz.GetValueOrDefault(inst); }
    public Lore(int cz, string gra) {
        czesc = cz; foreach (var l in Linie("postacie.txt")) { var f = l.Split('\t'); if (f.Length > 1) mapa[f[0]] = (f[1], f.Length > 2 ? f[2] : ""); }
        if (cz == 2) foreach (var f in global::Swiat.Pola("postacie2.txt", 3)) { if (f.Length > 3 && f[3] != "") { terazPo.Add((f[0], f[3].TrimStart('&'), f[2])); continue; } mapa[f[0]] = (f[1], ""); teraz[f[0]] = f[2]; } foreach (var l in Linie($"miejsca{cz}.txt")) { var f = l.Split('\t'); if (f.Length > 1) Miejsca.Add((f[0], f[1])); }
        var nie = new[] { "nowicjusz_ciesla", "nowicjusze_od_medrkowania", "szkodnik_szczur", "straznik_poludniowej_bramy", "od_przejscia", "weteran" }; var k = Path.Combine(dir, "kopacze"); kopacze = Directory.Exists(k) ? Directory.GetFiles(k, "*.txt").Select(Path.GetFileNameWithoutExtension).Except(nie).Order(StringComparer.Ordinal).ToArray() : [];
        var kd = Path.Combine(gra, "pasty", "kwestie"); if (Prog.Czysta) kd = "-"; if (Directory.Exists(kd)) { foreach (var p in Directory.GetFiles(kd, "*.txt")) if (Regex.Match(File.ReadLines(p).FirstOrDefault() ?? "", @"^\uFEFF?# (.+?) \(") is { Success: true } m) naglowki.Add(m.Groups[1].Value); } if (Directory.Exists(kd)) foreach (var x in Glosy.Kwestie(kd)) { if (!kwestie.TryGetValue(x.npc, out var li)) kwestie[x.npc] = li = new(); li.Add(x.t); }
    }
    IEnumerable<string> Linie(string f) { var p = Path.Combine(dir, f); return File.Exists(p) ? File.ReadAllLines(p).Where(l => l != "" && l[0] != '#') : []; }
    string Czytaj(string f) { var p = Path.Combine(dir, f); return File.Exists(p) ? File.ReadAllText(p) : ""; }
    // jedna osobowosc na jednego czlowieka, zawsze ta sama
    public (string karta, string dop) Karta(string inst) {
        if (mapa.TryGetValue(inst, out var m)) return m; if (czesc != 1) return ("", "");
        var h = (uint)inst.ToUpperInvariant().Aggregate(7, (a, c) => a * 31 + c); if (kwestie.TryGetValue(inst, out var kw) && kw.Count > 3) return ("", "");
        if (inst.StartsWith("VLK_", StringComparison.OrdinalIgnoreCase) && kopacze.Length > 0) return (kopacze[h % kopacze.Length], "Jesteś kopaczem w Starym Obozie."); if (inst.StartsWith("SFB_", StringComparison.OrdinalIgnoreCase) && kopacze.Length > 0) return (kopacze[h % kopacze.Length], "Kopiesz w Wolnej Kopalni dla Nowego Obozu.");
        if (inst.StartsWith("NOV_", StringComparison.OrdinalIgnoreCase)) return (h % 2 == 0 ? "nowicjusz_ciesla" : "nowicjusze_od_medrkowania", "Jesteś nowicjuszem w Bractwie."); if (inst.StartsWith("ORG_", StringComparison.OrdinalIgnoreCase) && h % 3 == 0) return ("szkodnik_szczur", ""); return ("", "");
    }
    HashSet<string> zwykle; IEnumerable<string> znani;
    // wszystkie znane imiona i miejsca oraz to, co gra wlasnie widzi w swiecie
    public Imiona Sluch(IEnumerable<string> teraz) {
        zwykle ??= global::Imiona.Zwykle(kwestie.Values.SelectMany(x => x).Concat(new[] { "karty", "kopacze" }.Select(d => Path.Combine(dir, d)).Where(Directory.Exists).SelectMany(d => Directory.GetFiles(d, "*.txt")).Select(File.ReadAllText))); znani ??= mapa.Values.Select(m => m.karta).Distinct().Where(k => k != "").SelectMany(Imiona).Concat(Miejsca.Select(m => m.n)).Concat(naglowki).Concat(["Xardas", "Khorinis", "Śniący", "Jarkendar", "Baal Kagan", "Cor Kalom", "Cor Angar", "Y'Berion"]).Where(n => !n.Contains('_')).ToList();
        return new(znani.Concat(teraz), zwykle);
    }
    public string KartaImienna(string inst) => mapa.TryGetValue(inst, out var m) ? m.karta : "";
    // imiona do rozpoznania osoby w pytaniu; karty wspolne maja ich kilka
    static readonly Dictionary<string, string[]> Inaczej = new() { ["raczka"] = ["Rączka"], ["zly"] = ["Zły"], ["wrzod"] = ["Wrzód"], ["yberion"] = ["Y'Berion"], ["cor_kalom"] = ["Kalom"], ["cor_angar"] = ["Angar"], ["gor_na_drak"] = ["Gor Na Drak"], ["baal_netbek"] = ["Netbek"], ["baal_namib_i_parvez"] = ["Namib", "Parvez"], ["huno_i_stone"] = ["Huno", "Stone"], ["ryzowy_ksiaze_i_lewus"] = ["Ryżowy Książę", "Lewus"], ["wilk_i_gestath"] = ["Wilk", "Gestath"], ["ur_shak_i_orkowie"] = ["Ur-Shak"], ["jeremiasz"] = ["Jeremiasz"] };
    public string[] Imiona(string karta) => Inaczej.TryGetValue(karta, out var i) ? i : [char.ToUpperInvariant(karta[0]) + karta[1..]];
    // glos z czesci 1 dla tej samej osoby w czesci 2
    public string GlosOsoby(string inst, Func<string, bool> jest) { var k = KartaImienna(inst); if (k == "") return inst; var w = mapa.Where(m => m.Value.karta == k && jest(m.Key)).Select(m => m.Key).ToList(); return w.FirstOrDefault(x => teraz.GetValueOrDefault(inst, "").Contains(x.Split('_')[^1], StringComparison.OrdinalIgnoreCase)) ?? w.FirstOrDefault() ?? inst; }
    public string Klucz(string inst) => mapa.TryGetValue(inst, out var m) && m.dop == "" ? m.karta : inst.ToUpperInvariant();
    static string Filtr(string t, int ch, bool sekrety) => string.Join("\n", t.Replace("\r", "").Split('\n').Select(x => x.TrimEnd()).Where(x => x != "" && !Regex.IsMatch(x, @"^- \((Karta|Strażnik bez|Bractwo, bez|Nowy Obóz)")).Select(x => Regex.Match(x, @"^\[(\d)\+\]\s*(.*)") is { Success: true } m ? (ch >= int.Parse(m.Groups[1].Value) ? "- " + m.Groups[2].Value : "") : x).Where(x => x != "" && !x.StartsWith("Odzywki") && (sekrety || !Regex.IsMatch(x, @"^- Sekret"))));
    // [K] wie tylko ten, kto byl w Kolonii, [P] paladyni i ci z Gorniczej Doliny
    public string Swiat(int ch) => czesc == 1 ? Filtr(Czytaj("swiat1.txt"), ch, true) : ch == 0 ? Filtr(Czytaj("nowe/swiat2b.txt"), 0, true) : Filtr(Regex.Replace(PoStanie(Czytaj("nowe/swiat2.txt")), @"^\[[KP]\].*$", "", RegexOptions.Multiline), ch, true);
    public string Osobne(int ch, string inst) => czesc == 1 || ch == 0 ? "" : Filtr(string.Join("\n", Regex.Replace(PoStanie(Czytaj("nowe/swiat2.txt")), @"^\[([KP])\] (.*)$", m => m.Groups[1].Value == "K" && BylWKolonii(inst) || m.Groups[1].Value == "P" && Regex.IsMatch(inst, "^(PAL_|VLK_41|PC_|DJG_)", RegexOptions.IgnoreCase) ? "- " + m.Groups[2].Value : "", RegexOptions.Multiline).Split('\n').Zip(PoStanie(Czytaj("nowe/swiat2.txt")).Split('\n')).Where(x => x.Second.StartsWith("[K]") || x.Second.StartsWith("[P]")).Select(x => x.First.TrimEnd('\r')).Where(x => x != "")), ch, true);
    bool KartaZKolonii(string k) => k != "" && !Czytaj("karty/" + k + ".txt").TrimStart('\uFEFF').StartsWith("# czesc 2");
    bool BylWKolonii(string inst) => KartaZKolonii(KartaImienna(inst)) || Regex.IsMatch(inst, "^(SLD_|BDT_)", RegexOptions.IgnoreCase);
    // rola.txt: kim jest postac bez wlasnej karty. W czesci 2 zwykly "Straznik" to straz miejska albo bandyta
    public string Rola(string inst, string imie) { if (role == null) { role = new(); var p = Path.Combine(Prog.Fabula, "role.txt"); if (File.Exists(p)) foreach (var f in File.ReadLines(p).Where(l => l != "" && l[0] != '#').Select(l => l.Split('\t')).Where(f => f.Length > 1)) role[f[0]] = f[1]; } var kto = Druga && imie is "Strażnik" or "Kopacz" ? inst.ToUpperInvariant() switch { var i when i.StartsWith("MIL_") => "Strażnik miejski", var i when i.StartsWith("BDT_") => "Bandyta", _ => Druga && imie == "Strażnik" ? "" : imie } : imie; return role.TryGetValue(kto, out var r) ? r : ""; }
    Dictionary<string, string> role;
    public HashSet<string> ZKolonii() => mapa.Values.Select(m => m.karta).Distinct().Where(KartaZKolonii).ToHashSet();
    public string Postac(string inst, int ch, int zaufanie) { var (k, d) = Karta(inst); if (k == "") return ""; var t = PoStanie(Czytaj("karty/" + k + ".txt")); if (t == "") t = Czytaj("kopacze/" + k + ".txt"); bool cz2 = t.TrimStart('\uFEFF').StartsWith("# czesc 2"); if (cz2) t = t[(t.IndexOf('\n') + 1)..]; return (d != "" ? "- " + d + " Karta może wspominać też innych, ty jesteś tylko tą osobą.\n" : "") + (Teraz(inst) is { } te ? "- Teraz: " + te + (cz2 ? "\n" : "\n- Poniżej twoje życie w kolonii, sprzed upadku Bariery. To już przeszłość.\n") : "") + Filtr(t, czesc == 1 || cz2 ? ch : 9, zaufanie >= ProgSekretu); }
    public IEnumerable<string> Karty => mapa.Values.Select(m => m.karta).Distinct().Where(k => k != "" && !kopacze.Contains(k));
    public static IEnumerable<string> Rdzenie(string s) => Regex.Matches(s.ToLowerInvariant(), @"\p{L}{4,}").Select(x => x.Value.Length > 5 ? x.Value[..5] : x.Value).Distinct();
    // w czesci 2 ta sama osoba nazywa sie inaczej (PC_THIEF_NW), a jej kwestie leza pod nazwa z czesci 1
    List<string> KwestieOsoby(string inst) => kwestie.TryGetValue(inst, out var l) || czesc == 2 && kwestie.TryGetValue(GlosOsoby(inst, kwestie.ContainsKey), out l) ? l : null;
    public List<string> Pasujace(string inst, string q, int n) { if (KwestieOsoby(inst) is not { } l) return []; var k = Rdzenie(q).ToHashSet(); return l.Select(t => (t, s: Rdzenie(t).Count(k.Contains))).Where(x => x.s > 0).OrderByDescending(x => x.s).ThenByDescending(x => x.t.Length).Take(n).Select(x => x.t).ToList(); }
    // wzory zmieniaja sie co kilka wymian; stale te same dawaly w kolko te same zarty
    public List<string> Probki(string inst, int n, int los) => KwestieOsoby(inst) is { } l ? l.Where(t => t.Length > 35).Distinct().OrderBy(t => (uint)HashCode.Combine(t, los)).Take(n).ToList() : [];
}

class PustaOdpowiedz() : Exception("pusta odpowiedź serwera");
partial class Most : IDisposable {
    readonly JsonNode cfg = JsonNode.Parse(File.ReadAllText(Path.Combine(Prog.Dir, "config.json"))); readonly HttpClient http = new() { Timeout = TimeSpan.FromMinutes(3) };
    readonly Pamiec mem = new(); Lore lore; Swiat swiat; bool glosGotowy; int komWToku; Glosy glosy; WhisperFactory wf; Process ollama; StreamWriter net; readonly object netL = new(), cancL = new(); CancellationTokenSource cts = new(); Task last = Task.CompletedTask; Task ready, lokalny; int nrWav; bool proba; ClaudeChat claude; string wiesc;
    IWaveIn mic; MemoryStream micBuf; WaveFormat micFmt; static readonly JsonSerializerOptions Luz = new() { Encoder = System.Text.Encodings.Web.JavaScriptEncoder.UnsafeRelaxedJsonEscaping };
    static int Port = 47392; const int Ctx = 8192;

    static readonly Dictionary<string, string> Miny = new() { ["neutralny"] = "S_NEUTRAL", ["przyjazny"] = "S_FRIENDLY", ["zły"] = "S_ANGRY", ["wrogi"] = "S_HOSTILE", ["przestraszony"] = "S_FRIGHTENED", ["zaskoczony"] = "S_SURPRISE" };
    static readonly Dictionary<string, string> Gesty = new() { ["zwykły"] = "", ["potakuje"] = "T_YES", ["zaprzecza"] = "T_NO", ["nie wie"] = "T_DONTKNOW", ["lekceważy"] = "T_FORGETIT", ["odgania"] = "T_GETLOST", ["przywołuje"] = "T_COMEOVERHERE", ["wita"] = "T_GREETCOOL", ["rozgląda się"] = "T_SEARCH" };
    static readonly Dictionary<string, string> Akcje = new() { ["nic"] = "", ["idę za nim"] = "FOLLOW", ["prowadzę go"] = "LEAD", ["pomagam mu w walce"] = "HELP", ["atakuję go"] = "ATTACK", ["przestaję"] = "STOP" };

    static bool Zyje(string p) { try { using var x = Process.GetProcessById(int.Parse(p)); return x.ProcessName.StartsWith("GothicSaga"); } catch (Exception e) when (e is ArgumentException or FormatException) { return false; } }
    static int gra; void Kopia() { if (gra != 0) mem.Zapisz("biezaca" + gra); }
    public static async Task<int> Uruchom(string[] a) {
        using var b = new Most(); if (a.Length > 0 && int.TryParse(a[0], out var pid)) { gra = pid; if (a.Length > 1) Port = int.Parse(a[1]); var pd = Path.Combine(Prog.Dir, "pamiec"); if (Directory.Exists(pd)) foreach (var f in Directory.GetFiles(pd, "biezaca*.json")) if (Path.GetFileNameWithoutExtension(f) == "biezaca" + pid) b.mem.Wczytaj("biezaca" + pid); else if (!Zyje(Path.GetFileNameWithoutExtension(f)[7..])) Pamiec.Usun(Path.GetFileNameWithoutExtension(f)); }
        if (gra != 0) try { var g = Process.GetProcessById(gra); g.EnableRaisingEvents = true; g.Exited += (_, _) => { b.Dispose(); Environment.Exit(0); }; } catch (ArgumentException) { return 0; }
        await b.Sluchaj(); return 0;
    }
    void Start(int cz, string gra) { lore = new Lore(cz, gra); swiat = new Swiat(cz, lore); NowiLudzie(); ready ??= Task.WhenAll(Task.Run(InitGlos), Task.Run(InitSluch), Task.Run(InitSilnik)); }
    Task Lokalny() { lock (cancL) return lokalny is null or { IsFaulted: true } ? lokalny = Task.Run(InitModel) : lokalny; }
    async Task InitSilnik() {
        if ((string)cfg["silnik"] != "claude") { await Lokalny(); return; }
        var model = (string)cfg["claudeModel"] ?? ClaudeChat.Domyslny; var c = new ClaudeChat(model); var zle = await c.Sprawdz(); if (zle == "") { claude = c; Prog.Log("claude gotowy: " + model); return; }
        wiesc = "Claude nie działa: " + zle + ". Odpowiada lokalna AI."; await Lokalny();
    }
    void InitGlos() { glosy = new Glosy(Path.Combine(Prog.Dir, "modele", "glos"), 2, 4); glosy.Wczytaj(Path.Combine(Prog.Dir, "glosy.json")); try { glosy.WczytajBarwy(Path.Combine(Prog.Dir, "barwy.json"), Path.Combine(Prog.Dir, "modele", "openvoice")); } catch (Exception e) { glosy.Ov = null; Prog.Log("OpenVoice niedostepny, zostaje modulator: " + e.Message); } var t = Path.Combine(Prog.Dir, "tmp"); Directory.CreateDirectory(t); foreach (var f in Directory.GetFiles(t, "mowa*.wav")) if (!Zyje(Regex.Match(f, @"mowa(\d+)_").Groups[1].Value)) File.Delete(f); glosy.Mow("Próba głosu.", "PC_THIEF"); glosGotowy = true; Prog.Log("glos gotowy"); }
    void InitSluch() { wf = WhisperFactory.FromPath(Path.Combine(Prog.Dir, "modele", "whisper.bin")); Przepisz(new float[16000], default).GetAwaiter().GetResult(); Prog.Log("whisper gotowy"); }
    // drugi model na karcie spycha model gry do zwyklej pamieci i odpowiedzi trwaja kilka razy dluzej. Zwalniamy tylko modele tej gry
    static readonly string[] NaszeModele = ["SpeakLeash/bielik-minitron-7B-v3.0-instruct:Q4_K_M", "SpeakLeash/bielik-11b-v3.0-instruct:Q4_K_M"];
    async Task ZwolnijKarte(string u) { try { var ps = JsonNode.Parse(await http.GetStringAsync(u + "/api/ps"))["models"]?.AsArray(); if (ps == null) return; foreach (var m in ps.Select(x => (string)x["name"]).Where(x => x != (string)cfg["model"] && NaszeModele.Contains(x))) { using var r = await http.PostAsJsonAsync(u + "/api/generate", new { model = m, keep_alive = 0 }); Prog.Log("zwolniony z karty: " + m); } } catch (Exception e) when (e is HttpRequestException or JsonException or TaskCanceledException) { Prog.Log("zwalnianie karty: " + e.Message); } }
    async Task InitModel() {
        // silnik i model z folderu gry (z instalatora) maja pierwszenstwo; wlasny adres, zeby nie zderzyc sie z programem Ollama w Windows. Tak samo: wspolne/Ollama.cs
        const string WlasnyAdres = "127.0.0.1:11439"; var wlasna = Path.Combine(Prog.Dir, "ollama", "ollama.exe"); var wlasneModele = Path.Combine(Prog.Dir, "ollama", "modele"); bool swoja = (string)cfg["ollama"] == "http://127.0.0.1:11434" && File.Exists(wlasna) && File.Exists(Path.Combine(wlasneModele, "manifests", "registry.ollama.ai", ((string)cfg["model"]).Replace('/', '\\').Replace(':', '\\')));
        if (swoja) { cfg["ollama"] = "http://" + WlasnyAdres; Prog.Log("silnik AI z folderu gry"); }
        var u = (string)cfg["ollama"]; async Task<bool> Up() { try { using var c = new CancellationTokenSource(2000); return (await http.GetAsync(u + "/api/version", c.Token)).IsSuccessStatusCode; } catch (Exception e) when (e is HttpRequestException or OperationCanceledException) { return false; } }
        if (!await Up()) { var exe = swoja ? wlasna : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Programs\Ollama\ollama.exe"); if (!File.Exists(exe)) throw new Exception("brak programu Ollama"); var si = new ProcessStartInfo(exe, "serve") { CreateNoWindow = true, UseShellExecute = false }; if (swoja) { si.Environment["OLLAMA_HOST"] = WlasnyAdres; si.Environment["OLLAMA_MODELS"] = wlasneModele; } ollama = Process.Start(si); for (int i = 0; i < 60 && !await Up(); i++) await Task.Delay(500); }
        if (gra != 0) await ZwolnijKarte(u);
        using var r = await http.PostAsJsonAsync(u + "/api/chat", new { model = (string)cfg["model"], messages = Array.Empty<object>(), keep_alive = "2h", options = new { num_ctx = Ctx } }); Prog.Log("model jezykowy: " + r.StatusCode); r.EnsureSuccessStatusCode();
    }
    void Send(params string[] f) { if (proba) return; lock (netL) try { net?.Write(string.Join('\t', f.Select(x => (x ?? "").Replace('\t', ' ').Replace('\n', ' ').Replace('\r', ' '))) + "\n"); } catch (Exception e) when (e is IOException or ObjectDisposedException) { } }

    async Task Sluchaj() {
        var l = new TcpListener(IPAddress.Loopback, Port); l.Start();
        while (true) {
            using var c = await l.AcceptTcpClientAsync(); c.NoDelay = true; using var s = c.GetStream(); lock (netL) net = new StreamWriter(s, new UTF8Encoding(false)) { AutoFlush = true }; using var r = new StreamReader(s, Encoding.UTF8);
            try { while (await r.ReadLineAsync() is { } line) Obsluz(line.Split('\t')); } catch (IOException) { }
            Przerwij(); StopMic(); lock (netL) net = null;
        }
    }
    void Obsluz(string[] f) {
        if (!f[0].StartsWith("STORY")) Prog.Log("<- " + f[0] + (f[0] is "SAVE" or "LOAD" or "HELLO" ? " " + f[1] : ""));
        try { switch (f[0]) {
            case "HELLO": Start(int.Parse(f[1]), f[2]); _ = ready.ContinueWith(t => { if (t.IsFaulted) { Prog.Log("start: " + t.Exception); Send("STATE", "error", "AI nie uruchomiła się. Szczegóły w ai\\most.log"); } else { Send("READY"); if (Interlocked.Exchange(ref wiesc, null) is { } w) Send("STATE", "error", w); } }); break;
            case "NEW": Przerwij(); lore.Stan = ""; mem.Nowa(); Kopia(); break;
            case "LOAD": Przerwij(); lore.Stan = ""; mem.Wczytaj(f[1]); Kopia(); break;
            case "SAVE": mem.Zapisz(f[1]); break;
            case "CANCEL": Przerwij(); StopMic(); break;
            case "GAVE": mem.Z(lore.Klucz(f[1]), n => { n.Zdarzenia.Add($"Dałeś mu: {f[2]} x{f[3]}."); if (n.Zdarzenia.Count > 20) n.Zdarzenia.RemoveAt(0); return 0; }); break;
            case "NOTE": mem.Z(lore.Klucz(f[1]), n => { n.Zdarzenia.Add(f[2]); if (n.Zdarzenia.Count > 20) n.Zdarzenia.RemoveAt(0); return 0; }); break;
            case "DEED": Czyn(f); CzynWobec(f); break;
            case "ZAL": Zal(f); break;
            case "KRZYK": Krzyknij(f); break;
            case "PEOPLE": Ludzie(f); break;
            case "STORY": Fabula(f); break;
            case "STORYEND": Utrwal(); break;
            case "ASK": Zrob(f[1], ct => Odpowiedz(f[1], f[2], f[3], f[4], false, ct)); break;
            case "EVENT": Zrob(f[1], ct => Odpowiedz(f[1], f[2], f[3], f[4], true, ct)); break;
            case "WARM": Grzej(f[1], f[2], f[3]); break;
            case "MIC": Przerwij(); StartMic(); break;
            case "MICEND": Zrob(f[1], ct => ZMikrofonu(f[1], f[2], f[3], ct)); break;
        } } catch (Exception e) { Prog.Log("BLAD " + e); }
    }
    T Kron<T>(Func<Kronika, T> f) => mem.Z("#swiat", n => f(n.Kronika ??= new()));
    // DEED <co> <kogo> <dzien> <godz> <min> <rozdzial> <obok: INST,metry;...> <1 = ktos moze to skomentowac>
    void Czyn(string[] f) {
        if (f.Length > 10) lore.Stan = f[10];
        var obok = f[7].Split(';', StringSplitOptions.RemoveEmptyEntries).Select(x => x.Split(',')).Select(x => (inst: x[0], m: int.Parse(x[1]))).ToList(); int ch = Math.Max(lore.Druga ? 0 : 1, int.Parse(f[6])); int epoka = mem.Epoka;
        var w = Kron(k => { swiat.Zapisz(k, f[1], f[2], int.Parse(f[3]), $"{f[4]}:{int.Parse(f[5]):00}", obok.Select(o => o.inst).ToList()); return f[8] == "1" && glosGotowy && komWToku == 0 ? swiat.Komentarz(k, f[1], ch, obok) : []; });
        if (w.Count == 0) return; Interlocked.Increment(ref komWToku);
        _ = Task.Run(() => { try { foreach (var (inst, t) in w) { var p = Nagraj(t, inst); if (epoka != mem.Epoka) break; Send("BARK", inst, t, p); } Prog.Log($"komentarz {f[1]}: {string.Join(" / ", w.Select(x => x.inst + ": " + x.t))}"); } catch (Exception e) { Prog.Log("BLAD komentarza " + e.Message); } finally { Interlocked.Decrement(ref komWToku); } });
    }
    void Przerwij() { lock (cancL) { cts.Cancel(); cts = new(); } }
    void Zrob(string npc, Func<CancellationToken, Task> f) {
        Przerwij(); CancellationToken ct; lock (cancL) ct = cts.Token; var prev = last;
        last = Task.Run(async () => {
            try { await prev; } catch { } if (ct.IsCancellationRequested) return;
            try { if (!ready.IsCompleted) Send("STATE", "busy", "AI się uruchamia..."); await ready; await f(ct); }
            catch (OperationCanceledException) { } catch (Exception e) { Prog.Log("BLAD " + e); if (!ct.IsCancellationRequested) { Send("STATE", "error", "Błąd AI: " + e.Message); Send("END", npc); } }
        });
    }

    // ---- mikrofon
    void StartMic() {
        StopMic();
        try {
            using var en = new MMDeviceEnumerator(); var want = (string)cfg["mikrofon"] ?? ""; var devs = en.EnumerateAudioEndPoints(DataFlow.Capture, DeviceState.Active).ToList();
            if (devs.Count == 0) { Send("STATE", "error", "Nie widzę mikrofonu. Podłącz go i spróbuj ponownie."); return; }
            var dev = devs.FirstOrDefault(d => want != "" && d.FriendlyName.Contains(want, StringComparison.OrdinalIgnoreCase)) ?? en.GetDefaultAudioEndpoint(DataFlow.Capture, Role.Communications);
            var c = new WasapiCapture(dev); var buf = new MemoryStream(); micFmt = c.WaveFormat; micBuf = buf; c.DataAvailable += (_, e) => { lock (buf) if (buf.Length < 60_000_000) buf.Write(e.Buffer, 0, e.BytesRecorded); }; mic = c; c.StartRecording();
        } catch (Exception e) { Prog.Log("mikrofon: " + e); mic = null; Send("STATE", "error", "Mikrofon nie działa: " + e.Message); }
    }
    void StopMic() { var m = mic; mic = null; if (m != null) { try { m.StopRecording(); } catch { } m.Dispose(); } }
    static float[] Do16k(WaveStream w) { ISampleProvider s = w.ToSampleProvider(); if (s.WaveFormat.Channels > 1) s = new MonoN(s, s.WaveFormat.Channels); s = new WdlResamplingSampleProvider(s, 16000); var o = new List<float>(); var b = new float[16000]; int n; while ((n = s.Read(b.AsSpan())) > 0) o.AddRange(b.AsSpan(0, n)); return o.ToArray(); }
    async Task ZMikrofonu(string npc, string imie, string ctx, CancellationToken ct) {
        if (mic == null) return; await Task.Delay(300, ct); StopMic(); byte[] raw; lock (micBuf) raw = micBuf.ToArray(); var pcm = Do16k(new RawSourceWaveStream(new MemoryStream(raw), micFmt)); float peak = pcm.Length == 0 ? 0 : pcm.Max(Math.Abs);
        Prog.Log(string.Create(System.Globalization.CultureInfo.InvariantCulture, $"nagranie: {pcm.Length / 16000.0:0.0} s, glosnosc {peak:0.0000}"));
        if (pcm.Length < 6400) { Send("STATE", "error", "Za krótko. Przytrzymaj V, kiedy mówisz."); return; }
        if (peak < 0.002f) { Send("STATE", "error", "Mikrofon nic nie słyszy. Sprawdź, czy nie jest wyciszony."); return; }
        if (peak < 0.5f) { float w = 0.5f / peak; for (int i = 0; i < pcm.Length; i++) pcm[i] *= w; }     // cicha mowa
        Send("STATE", "busy", "..."); var cx = ctx.Split('|').Select(x => x.Split('=', 2)).Where(x => x.Length == 2).ToLookup(x => x[0], x => x[1].Split(';', StringSplitOptions.RemoveEmptyEntries)); var bl = cx["obok"].SelectMany(x => x).Append(imie).Distinct().ToList();
        var t = await Przepisz(pcm, ct, string.Join(", ", bl)); if (t != "") { var p = lore.Sluch(bl.Concat(cx["osoby"].SelectMany(x => x)).Concat(cx["martwi"].SelectMany(x => x))).Popraw(t); if (p != t) Prog.Log($"poprawione imiona: {t} => {p}"); t = p; } if (t == "") { Prog.Log("nic nie rozpoznano"); Send("STATE", "error", "Nie zrozumiałem. Powiedz jeszcze raz."); return; } Send("HEARD", t); await Odpowiedz(npc, imie, ctx, t, false, ct);
    }
    async Task<string> Przepisz(float[] pcm, CancellationToken ct, string obok = "") {
        await using var p = wf.CreateBuilder().WithLanguage("pl").WithPrompt("Baal Kagan, Baal Namib, Baal Lukor, Gor Na Toth, Cor Angar, Milten, Lester, Gorn, Wrzód, Fisk, Snaf, Cavalorn, Corristo, Diego, Gomez, Thorus, Bullit, Xardas, Saturas, Lee, Lares, Y'Berion, Cor Kalom, Stary Obóz, Nowy Obóz, Bractwo, ruda, Bariera, Śniący, kopacz, chodź za mną, zaprowadź mnie" + (obok == "" ? "." : ", " + obok + ".")).Build();
        var sb = new StringBuilder(); await foreach (var s in p.ProcessAsync(pcm, ct)) sb.Append(s.Text); return Regex.Replace(sb.ToString(), @"\[[^\]]*\]|\([^)]*\)|\*[^*]*\*", "").Trim();
    }

    // ---- rozmowa
    static string Rdzen(string w) { w = w.ToLowerInvariant(); return w.Length <= 4 ? w : w[..Math.Max(4, w.Length - 2)]; }
    // nazwa z listy, o ktorej mowa w tekscie; odmiana ("do Gomeza", "w Starym Obozie") lapana po rdzeniach
    static string Plaski(string s) => s.ToLowerInvariant().Replace('ó', 'o');
    static List<string> Wspomniane(string t, IEnumerable<string> nazwy) { var s = Regex.Matches(Plaski(t), @"[\p{L}'-]{3,}").Select(m => m.Value).ToArray(); return nazwy.Where(n => { var c = Regex.Matches(Plaski(n), @"[\p{L}'-]{3,}").Select(m => m.Value).ToArray(); return c.Length > 0 && c.All(x => { var r = Rdzen(x); return s.Any(q => q.StartsWith(r) || (x.Length <= 4 && q.StartsWith(x.ToLowerInvariant()[..Math.Min(3, x.Length)]) && q.Length <= x.Length + 3)); }); }).Distinct().ToList(); }
    const string Obelgi = @"\b(?:zabij|zabić|biję|bić|bijemy|bij się|walcz|w mordę|w łeb|zajeb|spier|kurw|debil|idiot|frajer|śmiec|głup|tchórz|gnid|szmat|dupk|cham|pal się|wal się|ciot|pizd|chuj|palant|kretyn|matk|solo|wyzywam|obij)";
    static bool Ma(string t, string rx) => Regex.IsMatch(t, rx, RegexOptions.IgnoreCase);

    // opis swiata jest wspolny i stoi na poczatku, wiec model pamieta go miedzy rozmowami. Zasady musza byc za karta postaci: dane na poczatek psuly odpowiedzi
    StringBuilder Wspolne(int ch) {
        var sys = new StringBuilder((Prog.Czysta ? "Grasz postać w świecie gry Gothic. To surowy, ponury świat, ludzie są w nim twardzi, nieufni i oszczędni w słowach. " : "Grasz postać w świecie parodii Gothica. Świat jest absurdalny, ale wszyscy traktują go śmiertelnie poważnie. ") + "Mówisz po polsku, własnym stylem swojej postaci. Żyjesz tym światem: " + (lore.Druga ? "znasz okolicę" : "znasz obozy") + ", plotki, kto z kim trzyma, i masz zdanie o tym, co wyprawia Bezimienny.");
        sys.Append("\n\nO świecie:\n" + lore.Swiat(ch) + (lore.Druga && ch == 0 ? "\n\nBariera nad Górniczą Doliną wciąż stoi. O tym, co jest pod nią, wiesz tylko to, co napisano wyżej. Nie znasz jej mieszkańców ani zdarzeń. Gdy Bezimienny o nich mówi, nie potwierdzaj, tylko dziw się, powątpiewaj albo pytaj. Żyjesz sprawami Khorinis." : "")); return sys;
    }
    (StringBuilder sys, List<string> pr) Wstep(string npc, string imie, string gildia, int ch, int zauf, List<Tura> tury) {
        var sys = Wspolne(ch); var osobne = lore.Osobne(ch, npc); if (osobne != "") sys.Append("\n" + osobne);
        sys.Append($"\n\nJesteś {imie}{(gildia != "" ? $" ({gildia})" : "")}. Fakty o tobie (gdy się kłócą, prawdziwy jest późniejszy):\n"); var karta = lore.Postac(npc, ch, zauf); var rola = karta == "" ? lore.Rola(npc, imie) : ""; if (rola != "") sys.Append("- To ty: " + rola + (Prog.Czysta ? "" : " Masz jedno dziwactwo, którego bronisz jak zasady.") + "\n"); if (karta != "") sys.Append(karta + "\n");
        var pr = lore.Probki(npc, karta == "" ? 14 : 5, tury.Count / 6); pr.AddRange(swiat.Styl(npc, ch, 3, tury.Count / 6)); if (pr.Count > 0) sys.Append("Tak mówisz (wzór tonu i źródło faktów o tobie, nie powtarzaj dosłownie):\n- " + string.Join("\n- ", pr) + "\n"); if (karta == "" && rola == "" && pr.Count == 0) sys.Append(Prog.Czysta ? (lore.Druga ? "- Zwykły mieszkaniec wyspy Khorinis. Masz swoje troski i pilnujesz swoich spraw.\n" : "- Zwykły mieszkaniec kolonii karnej. Chcesz przeżyć i nie szukasz kłopotów.\n") : lore.Druga ? "- Zwykły mieszkaniec wyspy Khorinis. Masz jedno dziwactwo, którego bronisz jak zasady.\n" : "- Zwykły mieszkaniec kolonii. Masz jedno dziwactwo, którego bronisz jak zasady.\n");
        sys.Append("\nZasady: " + (Prog.Czysta ? "1-3 krótkie zdania, rzeczowo i naturalnie, w stylu dialogów z gry Gothic. Odpowiedz na to, co usłyszałeś. Bez żartów i parodii, najwyżej sucha, gorzka uwaga. Mów konkretnie: o osobie, miejscu albo zdarzeniu z tego świata." : "1-3 krótkie zdania, żywo i zabawnie, w stylu swojej postaci. Najpierw odpowiedz na to, co usłyszałeś, dopiero potem żartuj. Żart bierz z konkretu: z osoby, miejsca, rzeczy albo wyczynu z tego świata, nigdy z ogólników.") + " Gdy w sytuacji jest coś, co Bezimienny właśnie zrobił, albo ktoś, kogo znasz, chętnie to skomentuj, ale tylko jedną rzecz naraz. Nie dopisuj mu czynów, których tam nie ma. Nie zaczynaj kolejnych odpowiedzi tak samo. To świat mieczy, rudy i magii: nie wspominaj o rzeczach, których w nim nie ma (telefony, długopisy, prysznice, promocje). Odzywek i wzorów nie powtarzaj słowo w słowo. Czego nie wiesz, tego nie zmyślaj, przyznaj się po swojemu. Nie wychodź z roli, nie wspominaj o AI ani grze. Nie obiecuj zadań ani nagród. mowa to wyłącznie słowa, które wypowiadasz na głos w pierwszej osobie: żadnej narracji, żadnego opisu ruchów, żadnego własnego imienia na początku.\n");
        sys.Append("Odpowiadasz w JSON. akcja = co TERAZ robisz, zgodnie z tym, co mówisz:\n- nic: zwykła rozmowa, także odmowa i samo gadanie o drodze lub walce\n- idę za nim: prosi, żebyś z nim poszedł, a ty się zgadzasz\n- prowadzę go: prosi, żebyś go gdzieś zaprowadził, a ty się zgadzasz; cel = dokąd\n- pomagam mu w walce: prosi o pomoc z przeciwnikiem, a ty się zgadzasz\n- atakuję go: tylko gdy ciężko cię obraził lub groził ci i masz dość\n- przestaję: prosi, żebyś przestał iść, prowadzić lub walczyć, został albo wrócił do siebie\nZgadzaj się lub odmawiaj zgodnie z charakterem i zaufaniem. Zwykłej prośbie zwykle ulegasz, choćby z narzekaniem.\nmimika = mina. gest: potakuje przy zgodzie, zaprzecza przy odmowie, nie wie gdy nie znasz odpowiedzi, lekceważy gdy coś zbywasz, odgania gdy masz dość, wita przy powitaniu, inaczej zwykły. daje = przedmiot, który TERAZ wręczasz, albo puste; rzadko, gdy prosi i masz powód. ile = sztuk. zaufanie = zwykle bez zmian; rośnie, gdy rozmówca jest miły, pomaga lub trafia w twój gust; spada, gdy obraża albo grozi. mimika zwykle neutralny lub przyjazny.");
        return (sys, pr);
    }
    static List<object> Historia(StringBuilder sys, List<Tura> tury) { var msgs = new List<object> { new { role = "system", content = sys.ToString() } }; foreach (var t in tury.Skip(Math.Max(0, (tury.Count - 12) / 6 * 6))) msgs.Add(t.Kto == "ja" ? new { role = "assistant", content = t.Json ?? t.Tekst } : (object)new { role = "user", content = t.Tekst }); return msgs; }

    // gracz dopiero mowi albo pisze: model juz czyta karte tej postaci i wczesniejsza rozmowe
    CancellationTokenSource grzeje = new(); string grzany = "";
    void Grzej(string npc, string imie, string ctx) {
        if (claude != null || ready is not { IsCompletedSuccessfully: true }) return; var c = ctx.Split('|').Select(x => x.Split('=', 2)).Where(x => x.Length == 2).GroupBy(x => x[0]).ToDictionary(x => x.Key, x => x.Last()[1]);
        grzeje.Cancel(); var g = grzeje = new(); grzany = npc; _ = Task.Run(async () => { try {
            var (tury, zauf) = mem.Z(lore.Klucz(npc), n => (n.Tury.ToList(), n.Zaufanie)); if (c.GetValueOrDefault("friend") == "1") zauf += 15; lore.Stan = c.GetValueOrDefault("stan", ""); int ch = Math.Max(lore.Druga ? 0 : 1, int.TryParse(c.GetValueOrDefault("chapter"), out var v) ? v : 1);
            await Przeczytaj(Historia(Wstep(npc, imie, c.GetValueOrDefault("guild", ""), ch, zauf, tury).sys, tury), g.Token);
        } catch (OperationCanceledException) { } catch (Exception e) { Prog.Log("czytanie z wyprzedzeniem: " + e.Message); } });
    }
    async Task Przeczytaj(List<object> msgs, CancellationToken ct) { var sw = Stopwatch.StartNew(); msgs.Add(new { role = "user", content = "[" }); using var r = await http.PostAsJsonAsync((string)cfg["ollama"] + "/api/chat", new { model = (string)cfg["model"], stream = false, keep_alive = "2h", messages = msgs, options = new { temperature = 0, num_ctx = Ctx, num_predict = 1 } }, Luz, ct); r.EnsureSuccessStatusCode(); await r.Content.ReadAsStringAsync(ct); Prog.Log($"przeczytane z wyprzedzeniem: {sw.ElapsedMilliseconds} ms"); }

    async Task Odpowiedz(string npc, string imie, string ctx, string tekst, bool zdarzenie, CancellationToken ct) {
        var sw = Stopwatch.StartNew(); Send("STATE", "busy", imie + " myśli..."); bool slowo = false; _ = Task.Delay(15000, ct).ContinueWith(t => { if (!t.IsCanceled && !Volatile.Read(ref slowo) && !ct.IsCancellationRequested) Send("STATE", "busy", imie + (claude != null ? " myśli... (Claude odpowiada wolniej niż zwykle)" : " myśli... (karta graficzna jest zajęta, to potrwa)")); }, TaskScheduler.Default); int epoka = mem.Epoka; var kl = lore.Klucz(npc);
        var c = ctx.Split('|').Select(x => x.Split('=', 2)).Where(x => x.Length == 2).GroupBy(x => x[0]).ToDictionary(g => g.Key, g => g.Last()[1]); string C(string k, string d = "") => c.GetValueOrDefault(k, d); int I(string k, int d = 0) => int.TryParse(C(k), out var v) ? v : d;
        lore.Stan = C("stan");
        int day = I("day"), ch = Math.Max(lore.Druga ? 0 : 1, I("chapter", 1)); var kiedy = $"dzień {day}, {I("hour")}:{I("min"):00}"; string[] Lista(string k) => C(k).Split(';', StringSplitOptions.RemoveEmptyEntries);
        var rzeczy = Lista("inv").Select(x => x.Split('*')).Where(x => x.Length is 2 or 3).ToList(); var inv = rzeczy.GroupBy(x => x[0]).ToDictionary(g => g.Key, g => g.Sum(x => int.Parse(x[1]))); var pilne = rzeczy.Where(x => x.Length == 3).Select(x => x[0]).Distinct().ToList();
        var wypomni = zdarzenie ? "" : Orientuje(kl, day);
        var (skrot, tury, zdarz, dal, zauf) = mem.Z(kl, n => (n.Skrot, n.Tury.ToList(), n.Zdarzenia.ToList(), n.DzienPrezentu == day, n.Zaufanie)); if (C("friend") == "1") zauf += 15; var tryb = C("tryb");

        var (sys, pr) = Wstep(npc, imie, C("guild"), ch, zauf, tury);

        var naz = lore.Miejsca.Select(m => m.n).Concat(Lista("osoby")).Where(n => n != imie).ToList(); var cele = Wspomniane(tekst, naz); if (cele.Count == 0 && tury.Count > 0) cele = Wspomniane(string.Join(" ", tury.TakeLast(2).Select(t => t.Tekst)), naz); cele = cele.Take(6).ToList();
        bool groz = Ma(tekst, Obelgi); var ak = new List<string> { "nic" }; if (!zdarzenie) {
            bool prow = Ma(tekst, @"prowad|pokaż.{0,12}(drog|gdzie|jak)|doprowadz|odprowadz|wskaż");
            if (Ma(tekst, @"chodź|choć|pójdź|pójdzie|idź|idziesz|idziemy|za mną|ze mną|towarzysz|razem|dołącz|przyłącz|ruszaj|tak|dobra|no to|dawaj|proszę|zapłac") && tryb != "FOLLOW") ak.Add("idę za nim"); if (cele.Count > 0 && (prow || Ma(tekst, @"idziemy|chodź|zabierz|tak|dawaj|dobra|ruszaj"))) ak.Add("prowadzę go");
            if (Ma(tekst, @"walcz|pomóż|pomoż|pomoc|zaatak|atak|zabij|bij|broń|osłaniaj|dawaj|na nich|na niego|rozwal|ubij")) ak.Add("pomagam mu w walce"); if (groz && C("spokojny") != "1") ak.Add("atakuję go"); if (tryb != "" || C("walczy") == "1") ak.Add("przestaję");
        }
        var now = new StringBuilder($"Teraz: {kiedy}, rozdział {ch}. Rozmówca to Bezimienny: {(C("hero_guild") is { Length: > 0 } hg ? hg : "nie należy do żadnego obozu")}, poziom {I("hero_level")}, zdrowie {I("hero_hp")}/{I("hero_hpmax")}{(C("armor") != "" ? ", ma na sobie " + C("armor") : "")}{(C("bron") == "1" ? ", trzyma wyciągniętą broń" : "")}.");
        now.Append($" Zaufanie do niego: {(zauf < -15 ? "żadne, masz go dość" : zauf < 10 ? "małe, dopiero go poznajesz" : zauf < Lore.ProgSekretu ? "spore" : "pełne, to przyjaciel")}."); now.Append(tryb switch { "FOLLOW" => " Idziesz teraz za nim.", "LEAD" => $" Prowadzisz go teraz: {C("cel")}.", "WAIT" => " Czekasz tu na niego, tak jak prosił.", "BEAT" => $" Idziesz właśnie pobić: {C("cel")}.", "GO" => $" Idziesz tam, gdzie cię wysłał: {C("cel")}.", "CARRY" => " Niesiesz od niego wiadomość.", "FETCH" => $" Idziesz dla niego po: {C("cel")}.", "DISTRACT" => $" Zagadujesz dla niego: {C("cel")}.", _ => "" });
        if (C("wlasne") is { Length: > 0 } wl) now.Append(" O sobie wiesz też: " + wl);
        now.Append(" Masz przy sobie: " + (inv.Count == 0 ? "nic" : string.Join(", ", inv.Take(25).Select(x => $"{x.Key} ({x.Value})"))) + "."); if (pilne.Count > 0) now.Append(" Tego pilnujesz, bo to ważne, i na samą prośbę nie oddajesz: " + string.Join(", ", pilne.Take(10)) + "."); if (dal) now.Append(" Dziś już mu coś dałeś, więcej nie dajesz."); if (Lista("martwi") is { Length: > 0 } dead) now.Append(" Nie żyją: " + string.Join(", ", dead) + "."); if (Lista("obok") is { Length: > 0 } ob) now.Append(" Obok stoją: " + string.Join(", ", ob) + ".");
        var wazne = new List<string>(); if (wypomni != "") wazne.Add(wypomni); now.Append(Kron(k => swiat.Tlo(k, npc, ch, day, tekst, x => C(x), Wspomniane, wazne))); now.Append(OLosach(kl, imie, tekst, wazne));
        if (lore.Druga && ch == 0) foreach (var n in new[] { "Dieg", "Gorn", "Milten", "Lester", "Xardas", "Lares", "Cavalorn", "Saturas", "Thorus", "Kruk", "Torlof", "Cord", "Wrz[oó]d", "Bloodwyn" }) if (Regex.IsMatch(tekst, @"\b" + n + @"(?!i?cz)\w{0,4}\b", RegexOptions.IgnoreCase)) { now.Append("- Pyta o kogoś, kogo nie znasz i o kim nigdy nie słyszałeś. Powiedz to i niczego o tej osobie nie zmyślaj.\n"); break; }
        if (skrot != "") now.Append("\nPamiętasz z wcześniejszych rozmów: " + skrot); if (zdarz.Count > 0) now.Append("\nCo zaszło: " + string.Join(" ", zdarz.TakeLast(6))); var cn = lore.Pasujace(npc, tekst, 3); if (cn.Count > 0) now.Append("\nNa podobny temat mówiłeś (użyj faktów, nie słów):\n- " + string.Join("\n- ", cn));
        var msgs = Historia(sys, tury); if (grzany != npc) grzeje.Cancel();
        var co = zdarzenie || dal ? "" : Chodzi(tekst, tury, pilne, inv.Keys.Except(pilne)); var wyrok = co == "" ? null : await Rozstrzygnij(npc, kl, co, tekst, zauf, day, sys.ToString(), tury, msgs, epoka, ct);
        var um = zdarzenie || wyrok != null ? null : await Uloz(npc, imie, kl, tekst, c, zauf, day, tury, sys.ToString(), msgs, epoka, ct); if (um != null) { wyrok = um; ak = [um.Nazwa]; cele = []; }
        if (um == null && Ma(tekst, @"prowad") && cele.Count == 0) now.Append("\nNie wiesz, dokąd chce iść. Zapytaj."); if (um == null && ak.Contains("idę za nim") && Ma(tekst, @"chodź|choć |pójdź|za mną|ze mną|towarzysz|dołącz|przyłącz")) now.Append("\nTo prośba, żebyś z nim poszedł. Gdy się godzisz, akcja to \"idę za nim\"; gdy nie, odmów wprost.");
        if (ak.Contains("prowadzę go") && Ma(tekst, @"prowad|wskaż|pokaż")) now.Append("\nTo prośba, żebyś go zaprowadził. Gdy się godzisz, akcja to \"prowadzę go\"; gdy nie, odmów wprost.");
        if (ak.Contains("pomagam mu w walce")) now.Append("\nGdy godzisz się walczyć po jego stronie, akcja to \"pomagam mu w walce\".");
        if (ak.Contains("przestaję") && Ma(tekst, @"wracaj|zostań|przestań|stój|zostaw|wystarczy|idź do siebie|dalej sam|poczekaj|nie idź")) now.Append("\nTo prośba, żebyś przestał. Zwykle akcja to \"przestaję\".");
        now.Append("\nMożliwe akcje: " + string.Join(", ", ak) + "."); if (claude != null) now.Append(" Możliwe cele: " + (cele.Count == 0 ? "brak" : string.Join(", ", cele)) + ".");

        var kat = zdarzenie || wazne.Count > 1 ? "" : Kron(swiat.Kat); var pocz = tury.Where(t => t.Kto == "ja").TakeLast(3).Select(t => string.Join(" ", t.Tekst.Split(' ').Take(3))).Distinct().ToList(); var poczatki = pocz.Count > 0 ? " Nie zaczynaj od: \"" + string.Join("\", \"", pocz) + "\"." : "";
        if (wyrok != null) { wazne.Clear(); kat = ""; }
        msgs.Add(new { role = "user", content = $"[{now}]\n\n" + (zdarzenie ? $"[Zdarzenie: {tekst} Powiedz jedno krótkie zdanie.]" : "Bezimienny mówi: " + tekst + (wazne.Count > 0 ? "\n\nTo o tym wiesz i to mu teraz powiedz, po swojemu, w pierwszej osobie: " + string.Join(" ", wazne) : "") + "\n\n(Odpowiedz najwyżej trzema krótkimi zdaniami. Powiedz coś nowego, nie powtarzaj swoich wcześniejszych odpowiedzi." + poczatki + (kat != "" ? " Pomysł na tę odpowiedź, użyj, jeśli pasuje: " + kat : "") + (wyrok != null ? " " + wyrok.Polecenie : wazne.Any(x => x.Contains("Opowiedz mu wprost, własnymi") || x.Contains("znasz tylko plotkę")) ? " Pyta o to wprost: już w pierwszym zdaniu powiedz, co się wtedy stało. Nie zmieniaj tematu i nie wykręcaj się." : "") + ")") });
        object E(IEnumerable<string> x) => new { type = "string", @enum = x }; var schema = new { type = "object", properties = new Dictionary<string, object> { ["akcja"] = E(ak), ["cel"] = E(cele.Prepend("")), ["mowa"] = new { type = "string", minLength = 40 }, ["mimika"] = E(Miny.Keys), ["gest"] = E(Gesty.Keys), ["daje"] = E(dal || zdarzenie ? [""] : wyrok is { Oddaje: true } ? [wyrok.Co] : wyrok != null ? [""] : inv.Keys.Except(pilne).Prepend("")), ["ile"] = new { type = "integer" }, ["zaufanie"] = E(["spada", "bez zmian", "rośnie"]) }, required = new[] { "akcja", "cel", "mowa", "mimika", "gest", "daje", "ile", "zaufanie" } };

        var acc = new StringBuilder(); int pow = 0; Task talk = Task.CompletedTask; bool any = false; long pierwszy = 0;
        var dawne = tury.Where(t => t.Kto == "ja").SelectMany(t => Zdania(t.Tekst)).Concat(pr.Concat(cn).SelectMany(Zdania)).Select(Slowa).Where(w => w.Count >= 4).ToList(); var mowione = new List<string>(); var pomin = new List<string>();
        void Mow(string s) { s = Regex.Replace(s, @"\([^)]*\)|\*[^*]*\*", "").Trim(); s = Regex.Replace(s, "^" + Regex.Escape(imie) + @"\s*[:.–-]\s*", ""); if (!Regex.IsMatch(s, @"\p{L}")) return; if (Powtorka(s, dawne) || (um != null ? PrzeczyUmowie(s, um) : wyrok != null && Przeczy(s, wyrok))) { pomin.Add(s); return; } mowione.Add(s); any = true; var pr0 = talk; var syn = Task.Run(() => Nagraj(s, npc), ct); talk = Task.Run(async () => { await pr0; var w = await syn; ct.ThrowIfCancellationRequested(); if (pierwszy == 0) pierwszy = sw.ElapsedMilliseconds; Send("SAY", npc, s, w); }, ct); }
        void Karm(string x) { acc.Append(x); var say = Czesc(acc.ToString()); int cut; while ((cut = KoniecZdania(say, pow)) > 0) { Mow(say[pow..cut]); pow = cut; } if (pow < say.Length && Regex.IsMatch(acc.ToString(), "\"mowa\"\\s*:\\s*\"(?:[^\"\\\\]|\\\\.)*\"")) { Mow(say[pow..]); pow = say.Length; } }
        var body = new { model = (string)cfg["model"], stream = true, keep_alive = "2h", format = schema, messages = msgs, options = new { temperature = 0.75, repeat_penalty = 1.06, repeat_last_n = 320, num_ctx = Ctx, num_predict = 260 } };
        async Task Generuj() {
        bool gotowe = false;
        if (claude != null) {
            var tk = tury.TakeLast(14).Select(t => (t.Kto == "ja", t.Kto == "ja" ? t.Json ?? t.Tekst : t.Tekst)).SkipWhile(t => t.Item1).Append((false, (string)((dynamic)msgs[^1]).content)).ToList();
            try { await foreach (var x in claude.Mow(sys.ToString(), tk, SchematClaude, ct)) { Karm(x); if (any) Volatile.Write(ref slowo, true); } gotowe = true; }
            catch (Exception e) when (!ct.IsCancellationRequested) { Prog.Log("claude: " + e.GetType().Name + ": " + e.Message.Split('\n')[0]); if (any) gotowe = true; else { acc.Clear(); pow = 0; Send("STATE", "busy", $"{imie} myśli... (Claude: {ClaudeChat.Powod(e)}; odpowiada lokalna AI)"); await Lokalny(); } }
        }
        for (int proba1 = 0; !gotowe; proba1++) try {
        using (var rq = new HttpRequestMessage(HttpMethod.Post, (string)cfg["ollama"] + "/api/chat") { Content = JsonContent.Create(body, options: Luz) }) using (var rs = await http.SendAsync(rq, HttpCompletionOption.ResponseHeadersRead, ct)) {
            rs.EnsureSuccessStatusCode(); using var rd = new StreamReader(await rs.Content.ReadAsStreamAsync(ct)); while (await rd.ReadLineAsync(ct) is { } line) { if (line == "") continue; var j = JsonNode.Parse(line); if (j["error"] != null) throw new Exception((string)j["error"]); Karm((string)j["message"]?["content"]); if ((bool?)j["done"] == true) Prog.Log($"tokeny: pytanie {j["prompt_eval_count"]}, odpowiedz {j["eval_count"]}"); if (any) Volatile.Write(ref slowo, true); }
        } if (acc.Length == 0) throw new PustaOdpowiedz(); break; }
        catch (PustaOdpowiedz) when (proba1 < 2) { Prog.Log("pusta odpowiedz serwera, ponawiam"); msgs[0] = new { role = "system", content = $"[{proba1 + 1}] " + sys }; }     // inny poczatek omija popsuta pamiec podreczna serwera
        catch (Exception e) when (proba1 == 0 && !any && e is not OperationCanceledException and not PustaOdpowiedz) { Prog.Log("ponawiam: " + e.Message); acc.Clear(); pow = 0; await InitModel(); }
        var cala = Czesc(acc.ToString()); if (pow < cala.Length) Mow(cala[pow..]);
        }
        await Generuj();
        if (!any && pomin.Count > 0) {
            Prog.Log("powtorka, od nowa: " + string.Join(" ", pomin)); var ost = (string)((dynamic)msgs[^1]).content; msgs[^1] = new { role = "user", content = ost + "\n\n(To już mówiłeś, więc tego nie mów: \"" + string.Join(" ", pomin) + "\" Odpowiedz zupełnie inaczej" + (Prog.Czysta ? "" : ", z innym żartem") + ".)" }; var zapas = pomin.ToList(); pomin.Clear(); acc.Clear(); pow = 0; await Generuj();
            if (!any) { dawne.Clear(); foreach (var z in pomin.Count > 0 ? pomin.ToList() : zapas) Mow(z); pomin.Clear(); }
        }
        if (any && um is { Kwota: > 0 } && !mowione.Any(z => Kwota(z, um.Kwota))) { dawne.Clear(); pomin.Add(""); Mow("Konkretnie: " + Ile(um.Kwota, C("waluta")) + "."); }
        bool zastepcza = !any && wyrok != null; if (zastepcza) { dawne.Clear(); Mow(um != null ? um.Zapas : wyrok.Oddaje ? "No dobra, przekonałeś mnie. Weź to sobie." : "Tego ci nie oddam, to ważna rzecz."); }
        var full = pomin.Count > 0 || zastepcza ? string.Join(" ", mowione) : Regex.Replace(Czesc(acc.ToString()).Trim(), "^" + Regex.Escape(imie) + @"\s*[:.–-]\s*", ""); if (pomin.Count > 0) Prog.Log("pominiete powtorki: " + string.Join(" ", pomin)); if (!any) throw new Exception("pusta odpowiedź modelu");
        string mina = "neutralny", gest = "zwykły", item = "", akcja = "nic", cel = "", zm = "bez zmian"; int ile = 1;
        try { var o = JsonNode.Parse(acc.ToString()); akcja = (string)o["akcja"]; cel = (string)o["cel"] ?? ""; mina = (string)o["mimika"]; gest = (string)o["gest"]; item = (string)o["daje"] ?? ""; ile = Math.Clamp((int)o["ile"], 1, 10); zm = (string)o["zaufanie"]; } catch (Exception e) when (e is JsonException or InvalidOperationException or FormatException) { Prog.Log("niepelny JSON, sam tekst"); }
        if (um != null) { akcja = um.Nazwa; zm = "bez zmian"; } if (!ak.Contains(akcja)) akcja = "nic"; if (cel != "" && !cele.Contains(cel)) cel = ""; if (zm == "spada" && !groz) zm = "bez zmian"; if (gest == "potakuje" && akcja == "nic" && !Ma(full, @"^\W*(tak|no|dobra|jasne|pewnie|zgoda|owszem|oczywi|racja|dokładnie)")) gest = "zwykły"; ct.ThrowIfCancellationRequested(); if (wyrok is { Oddaje: true }) { item = wyrok.Co; ile = Math.Min(10, inv[item]); } else if (dal || wyrok != null || !inv.ContainsKey(item) || pilne.Contains(item)) item = ""; if (akcja == "prowadzę go" && cel == "") cel = cele.FirstOrDefault() ?? ""; if (akcja == "prowadzę go" && cel == "") akcja = "nic";
        var zapis = JsonSerializer.Serialize(new { akcja, cel = akcja == "prowadzę go" ? cel : "", mowa = full, mimika = mina, gest, daje = item, ile = item == "" ? 0 : ile, zaufanie = zm }, Luz);
        // zapis w pamieci przed akcja, zeby zapis gry w trakcie mowienia obejmowal te wymiane
        if (epoka == mem.Epoka) mem.Z(kl, n => { n.Tury.Add(new("on", zdarzenie ? $"[Zdarzenie: {tekst}]" : tekst, kiedy)); n.Tury.Add(new("ja", full, kiedy, zapis)); if (item != "") n.DzienPrezentu = day; n.Zaufanie = Math.Clamp(n.Zaufanie + (zm == "rośnie" ? 4 : zm == "spada" ? -6 : 0), -60, 100); return 0; });
        Kopia(); var miejsce = lore.Miejsca.FirstOrDefault(m => m.n == cel).wp; await talk; if (um is { Tak: true, Placi: > 0 }) Send("ACT", npc, "", "", "", "0", "PAY", um.Placi.ToString(), ""); Send("ACT", npc, Miny.GetValueOrDefault(mina, ""), Gesty.GetValueOrDefault(gest, ""), item, ile.ToString(), um != null ? um.Komenda : Akcje.GetValueOrDefault(akcja, ""), um != null ? um.Cel : miejsce != null ? "WP:" + miejsce : cel, um != null ? um.Etykieta : cel); Send("END", npc);
        Prog.Log($"{npc}: {sw.ElapsedMilliseconds} ms, pierwszy dzwiek {pierwszy} ms, {akcja}/{cel}/{gest}/{zm}/{(item == "" ? "-" : "przedmiot")}"); Ostatnia = $"{full} [{akcja}{(akcja == "prowadzę go" ? ": " + cel : "")}, {mina}, {gest}, {zm}{(item == "" ? "" : ", daje " + item + " x" + ile)}{(um is { Tak: true } ? $", {um.Komenda} <{um.Cel}> <{um.Etykieta}> placi {um.Placi}" : um != null ? um.Warunek ? ", stawia warunek" : ", odmawia" : "")}]";
        if (await Skroc(kl, imie, epoka, ct) && claude == null) Grzej(npc, imie, ctx);
    }
    // staly schemat (listy z biezacej sytuacji sa w tresci zapytania): inny przy kazdym pytaniu bylby za kazdym razem kompilowany od nowa
    static readonly Dictionary<string, JsonElement> SchematClaude = JsonSerializer.Deserialize<Dictionary<string, JsonElement>>(JsonSerializer.Serialize(new { type = "object", properties = new Dictionary<string, object> {
        ["akcja"] = new { type = "string", @enum = Akcje.Keys.ToArray() }, ["cel"] = new { type = "string", description = "miejsce albo osoba z listy możliwych celów, inaczej pusty tekst" }, ["mowa"] = new { type = "string" }, ["mimika"] = new { type = "string", @enum = Miny.Keys.ToArray() }, ["gest"] = new { type = "string", @enum = Gesty.Keys.ToArray() },
        ["daje"] = new { type = "string", description = "dokładna nazwa przedmiotu, który masz przy sobie i teraz wręczasz, inaczej pusty tekst; nigdy rzecz, której pilnujesz, chyba że napisano, że już postanowione" }, ["ile"] = new { type = "integer" }, ["zaufanie"] = new { type = "string", @enum = new[] { "spada", "bez zmian", "rośnie" } } },
        required = new[] { "akcja", "cel", "mowa", "mimika", "gest", "daje", "ile", "zaufanie" }, additionalProperties = false }));
    public string Ostatnia;
    string Nagraj(string s, string npc) { if (!glosy.P.ContainsKey(npc)) npc = lore.GlosOsoby(npc, glosy.P.ContainsKey); if (!glosy.P.ContainsKey(npc)) npc = "GLOS_" + (1 + npc.Aggregate(3, (a, x) => (a * 31 + x) & 0xffff) % 13).ToString("00"); var x = glosy.Mow(s, npc); var f = Path.Combine(Prog.Dir, "tmp", $"mowa{gra}_{Interlocked.Increment(ref nrWav) % 64}.wav"); File.WriteAllBytes(f, Wav.Pcm(x, Dsp.R)); return f; }
    static string Czesc(string s) {     // odczytuje pole "mowa" z jeszcze niedokonczonego JSON
        var m = Regex.Match(s, "\"mowa\"\\s*:\\s*\""); if (!m.Success) return ""; var o = new StringBuilder();
        for (int i = m.Index + m.Length; i < s.Length; i++) { if (s[i] == '"') break; if (s[i] != '\\') { o.Append(s[i]); continue; } if (++i >= s.Length) break; if (s[i] == 'u') { if (i + 4 >= s.Length) break; o.Append((char)Convert.ToInt32(s.Substring(i + 1, 4), 16)); i += 4; } else o.Append(s[i] is 'n' or 't' or 'r' ? ' ' : s[i]); }
        return Regex.Replace(o.ToString(), @"^\s*(?:neutralny|przyjazny|wrogi|przestraszony|zaskoczony|zwykły|potakuje|zaprzecza)[\s:,.–-]+(?=\p{Lu})", "");     // model czasem wpisuje tu tez mine
    }
    static IEnumerable<string> Zdania(string s) => Regex.Split(s ?? "", @"(?<=[.!?…])\s+").Where(z => z != "");
    static HashSet<string> Slowa(string s) => Regex.Matches(Plaski(s), @"\p{L}{2,}").Select(m => Rdzen(m.Value)).ToHashSet();
    static bool Powtorka(string s, List<HashSet<string>> dawne) { var w = Slowa(s); return w.Count >= 4 && dawne.Any(d => d.Count(w.Contains) >= 0.7 * Math.Max(w.Count, d.Count)); }
    static int KoniecZdania(string s, int od) { for (int i = od; i < s.Length - 1; i++) if (s[i] is '.' or '!' or '?' or '…' && s[i + 1] == ' ' && i - od > 8) return i + 1; return -1; }

    async Task<bool> Skroc(string kl, string imie, int epoka, CancellationToken ct) {
        var (old, sum) = mem.Z(kl, n => (n.Tury.Count >= 24 ? n.Tury.Take(12).ToList() : null, n.Skrot)); if (old == null) return false;
        var q = $"Dotychczasowa pamięć: {(sum == "" ? "brak" : sum)}\n\nNowa rozmowa (ja = {imie}, on = Bezimienny):\n" + string.Join("\n", old.Select(t => $"{t.Kto} ({t.Kiedy}): {t.Tekst}")) + $"\n\nNapisz zaktualizowaną pamięć postaci {imie} w maks. 8 krótkich zdaniach po polsku: fakty o rozmówcy, obietnice, ustalenia, stosunek do niego. Bez wstępu.";
        string t; if (claude != null) { var sb = new StringBuilder(); await foreach (var x in claude.Mow("Prowadzisz notatki pamięci postaci z gry.", [(false, q)], null, ct)) sb.Append(x); t = sb.ToString().Trim(); }
        else { using var r = await http.PostAsJsonAsync((string)cfg["ollama"] + "/api/chat", new { model = (string)cfg["model"], stream = false, keep_alive = "2h", messages = new[] { new { role = "user", content = q } }, options = new { temperature = 0.2, num_ctx = Ctx, num_predict = 400 } }, ct); r.EnsureSuccessStatusCode(); t = ((string)JsonNode.Parse(await r.Content.ReadAsStringAsync(ct))["message"]["content"]).Trim(); }
        if (t != "" && epoka == mem.Epoka) mem.Z(kl, n => { n.Skrot = t; n.Tury.RemoveRange(0, 12); return 0; }); Prog.Log("pamiec skrocona"); return true;
    }

    // --rozmowa <czesc> <plik>: proba bez gry; linie "POSTAC|Imie|gildia|dodatki ctx|pytanie"
    public static async Task<int> Proba(string[] a) {
        using var b = new Most { proba = true }; if (a.Length > 3) b.cfg["silnik"] = a[3]; b.Start(a[1].TrimEnd((char)47, (char)92).EndsWith("2") ? 2 : 1, a[1]); var sw = Stopwatch.StartNew(); await b.ready; Prog.Log($"start {sw.ElapsedMilliseconds} ms");
        foreach (var l in File.ReadLines(a[2]).Where(l => l != "" && l[0] != '#')) try { var f = l.Split('|'); if (f[0] is "STORY" or "PEOPLE") { b.Obsluz(f); continue; } if (f[0] == "DEED") { b.Czyn(f); b.CzynWobec(f); while (b.komWToku > 0) await Task.Delay(50); continue; } var ctx = $"day=2|hour=11|min=5|guild={f[2]}|hero_guild=|hero_level=3|hero_hp=60|hero_hpmax=80|inv=Bryłka rudy*15;Piwo*2;Miecz*1|obok=Kopacz" + (f[3].Contains("osoby=") ? "" : a[1].TrimEnd((char)47, (char)92).EndsWith("2") ? "|osoby=" : "|osoby=Gomez;Diego;Thorus;Wrzód;Lee;Lares;Saturas;Cor Kalom;Baal Parvez;Snaf;Huno") + (f[3].Contains("chapter=") ? "" : "|chapter=1") + (f[3] == "" ? "" : "|" + f[3].Replace(',', '|')); if (Environment.GetEnvironmentVariable("SAGA_GRZEJ") is { } gr) { b.Grzej(f[0], f[1], ctx); await Task.Delay(int.Parse(gr)); } await b.Odpowiedz(f[0], f[1], ctx, f[4], false, default); Prog.Log($"    {f[1]} <- {f[4]}\n        -> {b.Ostatnia}"); } catch (Exception e) { Prog.Log("BLAD " + e.Message); }
        b.mem.Zapisz("proba"); int p = b.mem.Z("diego", n => n.Tury.Count); b.mem.Nowa(); int z = b.mem.Z("diego", n => n.Tury.Count); b.mem.Wczytaj("proba"); Prog.Log($"pamiec Diego: przed {p}, nowa gra {z}, po wczytaniu {b.mem.Z("diego", n => n.Tury.Count)}"); Pamiec.Usun("proba"); return 0;
    }
    public void Dispose() { Przerwij(); StopMic(); try { if (ollama is { HasExited: false }) ollama.Kill(true); } catch { } }
}
class MonoN(ISampleProvider s, int ch) : ISampleProvider {
    float[] b = []; public WaveFormat WaveFormat { get; } = WaveFormat.CreateIeeeFloatWaveFormat(s.WaveFormat.SampleRate, 1);
    public int Read(Span<float> o) { int n = o.Length; if (b.Length < n * ch) b = new float[n * ch]; int r = s.Read(b.AsSpan(0, n * ch)) / ch; for (int i = 0; i < r; i++) { float v = 0; for (int c = 0; c < ch; c++) v += b[i * ch + c]; o[i] = v / ch; } return r; }
}
