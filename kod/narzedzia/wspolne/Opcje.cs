// Panel wszystkich opcji gry. Uzywa go launcher i instalator. Zapis: Gothic.ini, ai\config.json i fabula\wybor.txt w folderze gry
using System.Diagnostics; using System.Text; using System.Text.Encodings.Web; using System.Text.Json; using System.Text.Json.Nodes;

class Opcje : FlowLayoutPanel {
    static readonly (string id, string opis)[] Claude = [
        ("claude-opus-5-6", "Opus 5.6: najlepsze odpowiedzi, ok. 2-3 centy za odpowiedź"),
        ("claude-sonnet-5-6", "Sonnet 5.6: ok. 1 cent za odpowiedź"),
        ("claude-haiku-5-5", "Haiku 5.5: najtańszy, ok. 0,1 centa za odpowiedź")];
    // sekcja, klucz, nazwa, wartosci, a na koncu wartosci dla ustawien: niskie, srednie, wysokie, najwyzsze (-1: nie zalezy)
    record Gr(string Sek, string K, string Nazwa, (int v, string n)[] W, int[] P) { public ComboBox Pole; }
    static readonly (int, string)[] TakNie = [(0, "Wyłączone"), (1, "Włączone")];
    readonly Gr[] grafika = [
        new("INTERNAL", "vidResIndex", "Rozdzielczość obrazu", [(0, "Pełna"), (1, "75%"), (2, "50%")], [1, 0, 0, 0]),
        new("SAGA_GRAFIKA", "aa", "Wygładzanie krawędzi", [(0, "Wyłączone"), (1, "Średnie"), (2, "Najlepsze")], [0, 1, 2, 2]),
        new("SAGA_GRAFIKA", "rayTracing", "Śledzenie promieni", TakNie, [0, 0, 1, 1]),
        new("SAGA_GRAFIKA", "gi", "Światło odbite", [(0, "Wyłączone"), (1, "Sondy"), (2, "Surfele")], [0, 0, 1, 2]),
        new("SAGA_GRAFIKA", "cienie", "Cienie słońca", [(0, "Zwykłe + promienie"), (1, "Wirtualne mapy")], [0, 0, 0, 1]),
        new("ENGINE", "zCloudShadowScale", "Cienie w zakamarkach", TakNie, [0, 1, 1, 1]),
        new("RENDERER_D3D", "zFogRadial", "Smugi światła i mgła", [(0, "Proste"), (1, "Dokładne")], [0, 0, 1, 1]),
        new("ENGINE", "zEnvMappingEnabled", "Odbicia w wodzie", TakNie, [0, 1, 1, 1]),
        new("ENGINE", "zWindEnabled", "Wiatr w drzewach i trawie", TakNie, [0, 1, 1, 1]),
        new("SAGA_GRAFIKA", "vsync", "Synchronizacja pionowa", TakNie, null),
        new("ENGINE", "zMaxFps", "Limit klatek", [(0, "Bez limitu"), (30, "30"), (60, "60"), (90, "90"), (120, "120"), (144, "144")], null)];
    const string Auto = "Dobierz do karty";

    readonly bool instalator; string gra;
    readonly RadioButton pasty = R("Uniwersum past"), oryginalne = R("Oryginalne");
    readonly CheckBox alchemia = C("Nowa alchemia: przy stole mieszasz własne składniki, a ich działanie się sumuje", true);
    readonly RadioButton bez = R("Bez AI"), lokalna = R("Lokalna: za darmo, na tym komputerze"), chmura = R("Claude: płatny, przez internet, na własny klucz API");
    readonly ComboBox model = Lista(330), claudeModel = Lista(330), poziom = Lista(170);
    const string Pobieraj = "Pobierz modele z internetu...";
    readonly Label stanL = Opis(), stanC = Opis(); readonly Button pobierz = B(Pobieraj), pobierzNet = B("Zainstaluj brakujące"), zapisz = B("Zapisz i sprawdź"), usun = B("Usuń klucz"), szczegoly = B("Szczegóły"); readonly TextBox klucz = new() { UseSystemPasswordChar = true, Width = 330, PlaceholderText = "wklej klucz API (sk-ant-...)" };
    readonly LinkLabel pomoc = new() { Text = "Co zostanie zainstalowane?", AutoSize = true }, konto = new() { Text = "Załóż klucz na platform.claude.com", AutoSize = true };
    readonly CheckBox komentarze = C("Postacie same komentują i rozmawiają ze sobą", true), podpowiedzi = C("Pokazuj podpowiedzi klawiszy T i V", true), okno = C("Uruchom w oknie", false);
    readonly FlowLayoutPanel pL = Pion(), pC = Pion(), pAi = Pion(); readonly TableLayoutPanel tab = new() { ColumnCount = 2, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Visible = false, Margin = new(0) };
    // gra wieloosobowa
    const int Port = 47512;
    readonly RadioButton sam = R("Gram sam"), hostuj = R("Hostuję grę"), dolacz = R("Dołączam do gry");
    readonly TextBox nick = new() { Width = 190, MaxLength = 20 }, adres = new() { Width = 190, PlaceholderText = "np. 192.168.1.10:47512" }, haslo = new() { Width = 190, MaxLength = 40 };
    readonly NumericUpDown port = new() { Minimum = 1024, Maximum = 65535, Value = Port, Width = 90 }; readonly Label stanM = Opis(); readonly TableLayoutPanel adresy = new() { ColumnCount = 3, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Margin = new(22, 4, 0, 0), Visible = false }; readonly TableLayoutPanel siec = new() { ColumnCount = 2, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Margin = new(22, 0, 0, 0) };
    readonly Button radmin = B(""); readonly Label stanR = Opis(); CancellationTokenSource radminPob; string adresyByly; bool bladR;
    CancellationTokenSource pobieranie; bool ustawiam; JsonObject cfg;

    static RadioButton R(string t) => new() { Text = t, AutoSize = true, Margin = new(3, 1, 3, 1) };
    static CheckBox C(string t, bool v) => new() { Text = t, AutoSize = true, Checked = v, Margin = new(3, 1, 3, 1) };
    static Button B(string t) => new() { Text = t, AutoSize = true };
    static ComboBox Lista(int w) => new() { DropDownStyle = ComboBoxStyle.DropDownList, Width = w };
    // ciemny wyglad launchera: czytelne linki i cienkie ramki pol; w jasnym instalatorze nic nie zmienia
    public static void Ciemno(Control k) { if (!Application.IsDarkModeEnabled) return; if (k is LinkLabel l) { l.LinkColor = l.VisitedLinkColor = Color.FromArgb(125, 180, 240); l.ActiveLinkColor = Color.White; } if (k is TextBox { Multiline: false } t) t.BorderStyle = BorderStyle.FixedSingle; foreach (Control d in k.Controls) Ciemno(d); }
    static Label Opis() => new() { AutoSize = true, MaximumSize = new(400, 0), Margin = new(3, 4, 3, 4) };
    public static FlowLayoutPanel Pion() => new() { FlowDirection = FlowDirection.TopDown, WrapContents = false, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Margin = new(0) };
    public static FlowLayoutPanel Rzad(params Control[] k) { var p = new FlowLayoutPanel { AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, WrapContents = false, Margin = new(0) }; p.Controls.AddRange(k); return p; }
    static FlowLayoutPanel Grupa(string t, params Control[] k) { var p = Pion(); p.Margin = new(0, 0, 0, 14); p.Controls.Add(new Label { Text = t, AutoSize = true, Font = new("Segoe UI", 11, FontStyle.Bold), ForeColor = Application.IsDarkModeEnabled ? Color.FromArgb(214, 178, 106) : default, Margin = new(0, 0, 0, 4) }); p.Controls.AddRange(k); return p; }

    public Opcje(bool instalator) {
        this.instalator = instalator; AutoSize = true; AutoSizeMode = AutoSizeMode.GrowAndShrink; WrapContents = false; Margin = new(0);
        model.Items.AddRange(Ollama.Modele.Select(m => (object)m.opis).ToArray()); claudeModel.Items.AddRange(Claude.Select(m => (object)m.opis).ToArray()); poziom.Items.AddRange([Auto, "Niskie", "Średnie", "Wysokie", "Najwyższe", "Własne"]);
        pL.Margin = pC.Margin = new(22, 0, 0, 0); pL.Controls.AddRange([model, stanL, pobierz, pomoc]); pC.Controls.AddRange(instalator ? [claudeModel, stanC] : [claudeModel, klucz, Rzad(zapisz, usun), stanC, pobierzNet, konto]);
        pAi.Controls.AddRange([komentarze, podpowiedzi]); int w = 0;
        foreach (var g in grafika) { g.Pole = Lista(170); g.Pole.Items.Add(Auto); g.Pole.Items.AddRange(g.W.Select(x => (object)x.n).ToArray()); g.Pole.SelectedIndexChanged += (_, _) => { if (!ustawiam) PoznajPoziom(); }; tab.Controls.Add(new Label { Text = g.Nazwa, AutoSize = true, Anchor = AnchorStyles.Left }, 0, w); tab.Controls.Add(g.Pole, 1, w++); }
        // osobne pojemniki, zeby przyciski wyboru z roznych grup nie wykluczaly sie nawzajem
        var lewa = Pion(); lewa.Margin = new(0, 0, 28, 0); lewa.Controls.AddRange([Grupa("Dialogi", oryginalne, pasty), Grupa("Alchemia", alchemia), Grupa("Rozmowy z postaciami (klawisze T i V)", bez, lokalna, pL, chmura, pC, pAi)]);
        var prawa = Pion(); prawa.Controls.Add(Grupa("Grafika", Rzad(poziom, szczegoly), tab, okno)); if (!instalator) prawa.Controls.Add(GrupaSieci()); Controls.AddRange([lewa, prawa]);
        void Pokaz() { pL.Visible = lokalna.Checked; pC.Visible = chmura.Checked; pAi.Visible = !bez.Checked; if (lokalna.Checked) _ = SprawdzLokalna(); if (chmura.Checked) SprawdzNet(); }
        foreach (var r in new[] { bez, lokalna, chmura }) r.CheckedChanged += (_, _) => { if (r.Checked && !ustawiam) Pokaz(); }; model.SelectedIndexChanged += (_, _) => { if (!ustawiam) _ = SprawdzLokalna(); }; Wczytany += Pokaz;
        poziom.SelectedIndexChanged += (_, _) => { if (!ustawiam) DajPoziom(poziom.SelectedIndex); }; szczegoly.Click += (_, _) => { tab.Visible = !tab.Visible; szczegoly.Text = tab.Visible ? "Zwiń" : "Szczegóły"; };
        pomoc.LinkClicked += (_, _) => Pomoc.Pokaz(FindForm()); konto.LinkClicked += (_, _) => Otworz("https://platform.claude.com/"); pobierz.Click += async (_, _) => await KliknijPobierz(); pobierzNet.Click += async (_, _) => await PobierzNet(); zapisz.Click += async (_, _) => await ZapiszKlucz();
        usun.Click += (_, _) => { File.Delete(Klucz.Plik(Ai)); usun.Enabled = false; Stan(stanC, "Klucz usunięty z tego komputera. Na koncie API nadal działa, tam możesz go wyłączyć."); };
        if (instalator) Stan(stanC, "Klucz API wkleisz po instalacji, w launcherze.");
    }
    Control GrupaSieci() {
        int w = 0; Label adresL = Podpis("Adres IP hosta"); void Dodaj(Label l, Control k) { siec.Controls.Add(l, 0, w); siec.Controls.Add(k, 1, w++); }
        Dodaj(Podpis("Twoja nazwa"), nick); Dodaj(adresL, adres); Dodaj(Podpis("Port"), port); Dodaj(Podpis("Hasło (może być puste)"), haslo);
        void Pokaz() {
            siec.Visible = radmin.Visible = !sam.Checked; stanM.Visible = dolacz.Checked; adresy.Visible = hostuj.Checked; bladR = false; PokazRadmin(); if (hostuj.Checked) PokazAdresy(); adresL.Visible = adres.Visible = dolacz.Checked;
            Stan(stanM, "Obie osoby muszą mieć tę samą wersję gry. Fabuła, zadania i zapisy zostają u każdego osobno.");
        }
        foreach (var r in new[] { sam, hostuj, dolacz }) r.CheckedChanged += (_, _) => { if (r.Checked) Pokaz(); };
        port.ValueChanged += (_, _) => { if (hostuj.Checked) PokazAdresy(); };
        adres.TextChanged += (_, _) => { var a = adres.Text.Trim(); int d = a.LastIndexOf(':'); if (d > 0 && int.TryParse(a[(d + 1)..], out var p) && p >= port.Minimum && p <= port.Maximum) port.Value = p; }; // wklejony adres z portem
        radmin.Margin = new(25, 6, 3, 0); radmin.Click += async (_, _) => await KliknijRadmin(); stanR.Margin = new(22, 4, 3, 4); stanR.MaximumSize = new(360, 0);
        var zegar = new System.Windows.Forms.Timer { Interval = 2000 }; zegar.Tick += (_, _) => { if (hostuj.Checked && Visible) { PokazRadmin(); PokazAdresy(); } }; zegar.Start(); Disposed += (_, _) => zegar.Dispose(); // Radmin nadaje adres dopiero po chwili
        HandleCreated += (_, _) => { if (FindForm() is { } f) f.Activated += (_, _) => { PokazRadmin(); if (hostuj.Checked) PokazAdresy(); }; }; // po powrocie z Radmina moze byc nowy adres
        stanM.Margin = new(22, 4, 3, 4); stanM.MaximumSize = new(360, 0); return Grupa("Gra wieloosobowa", sam, hostuj, dolacz, siec, adresy, stanM, radmin, stanR);
    }
    static Label Podpis(string t) => new() { Text = t, AutoSize = true, Anchor = AnchorStyles.Left };
    void PokazRadmin() {
        if (radminPob != null || bladR) return; radmin.Text = Radmin.Jest ? "Otwórz Radmin VPN" : $"Zainstaluj Radmin VPN ({Radmin.SetupMB} MB)";
        stanR.Visible = dolacz.Checked; Stan(stanR, !Radmin.Jest ? "Darmowy program z radmin-vpn.com. Muszą go mieć obie osoby." : "Dołącz w nim do sieci hosta, a potem wklej wyżej adres, który od niego dostaniesz.");
    }
    async Task KliknijRadmin() {
        if (radminPob != null) { radminPob.Cancel(); return; }
        if (Radmin.Jest) { try { Radmin.Otworz(); } catch (System.ComponentModel.Win32Exception e) { stanR.Visible = bladR = true; Stan(stanR, "Nie udało się otworzyć: " + e.Message, true); } return; }
        bladR = false; using var c = radminPob = new(); radmin.Text = "Przerwij"; stanR.Visible = true; string blad = null; try { await Radmin.Zainstaluj(t => Stan(stanR, t), c.Token); } catch (OperationCanceledException) { } catch (Exception e) { blad = e.Message; }
        radminPob = null; PokazRadmin(); if (blad != null) { stanR.Visible = true; Stan(stanR, "Nie udało się: " + blad + ".", true); bladR = !Radmin.Jest; } if (hostuj.Checked) PokazAdresy();
    }
    // adres:port gotowy do wyslania, osobny wiersz dla kazdej sieci
    void PokazAdresy() {
        var lista = Adresy(); if (Radmin.Jest && !lista.Any(x => x.opis == "Twoje IP (Radmin):")) lista.Add(("Twoje IP (Radmin):", null)); var klucz = port.Value + string.Concat(lista); if (klucz == adresyByly) return; adresyByly = klucz; // bez przebudowy pod kursorem
        adresy.SuspendLayout(); foreach (var k in adresy.Controls.Cast<Control>().ToArray()) k.Dispose(); adresy.Controls.Clear(); int w = 0;
        foreach (var (opis, ip) in lista) {
            var pole = new TextBox { Text = ip == null ? "czekam na adres..." : $"{ip}:{port.Value}", ReadOnly = true, Width = 160 }; var b = B("Kopiuj"); b.Enabled = ip != null; b.AccessibleName = "Kopiuj adres: " + opis;
            b.Click += (_, _) => { try { Clipboard.SetText(pole.Text); b.Text = "Skopiowano"; } catch (System.Runtime.InteropServices.ExternalException) { pole.Focus(); pole.SelectAll(); stanM.Visible = true; Stan(stanM, "Schowek jest zajęty. Adres jest zaznaczony, naciśnij Ctrl+C.", true); } };
            adresy.Controls.Add(Podpis(opis), 0, w); adresy.Controls.Add(pole, 1, w); adresy.Controls.Add(b, 2, w++);
        }
        if (w == 0) adresy.Controls.Add(Podpis("Nie widzę połączenia z siecią."), 0, 0); Ciemno(adresy); adresy.ResumeLayout();
    }
    // karty z brama (bez adresow maszyn wirtualnych) i znane programy VPN; najpierw siec domowa
    static List<(string opis, string ip)> Adresy() {
        var ret = new List<(string opis, string ip)>();
        try {
            foreach (var n in System.Net.NetworkInformation.NetworkInterface.GetAllNetworkInterfaces()) {
                if (n.OperationalStatus != System.Net.NetworkInformation.OperationalStatus.Up) continue; var p = n.GetIPProperties();
                var vpn = new[] { "Radmin", "Hamachi", "ZeroTier", "Tailscale" }.FirstOrDefault(v => (n.Name + " " + n.Description).Contains(v, StringComparison.OrdinalIgnoreCase));
                if (vpn == null && !p.GatewayAddresses.Any(g => g.Address.AddressFamily == System.Net.Sockets.AddressFamily.InterNetwork && !g.Address.Equals(System.Net.IPAddress.Any))) continue;
                foreach (var u in p.UnicastAddresses) if (u.Address.AddressFamily == System.Net.Sockets.AddressFamily.InterNetwork) ret.Add((vpn != null ? $"Twoje IP ({vpn}):" : "Twoje IP:", u.Address.ToString()));
            }
        } catch (System.Net.NetworkInformation.NetworkInformationException) { }
        return ret.OrderBy(x => x.opis != "Twoje IP:").ToList();
    }
    // argumenty dla gry; null, gdy czegos brakuje
    public string[] Siec(out string blad) {
        blad = null; if (sam.Checked) return [];
        if (hostuj.Checked) return ["-host", port.Value.ToString()];
        var a = adres.Text.Trim(); int d = a.LastIndexOf(':'); if (d > 0 && ushort.TryParse(a[(d + 1)..], out var p) && p > 0) { port.Value = Math.Max(port.Minimum, p); a = a[..d]; adres.Text = a; }
        if (a == "" || !a.All(c => char.IsAsciiLetterOrDigit(c) || c is '.' or '-')) { blad = "Wpisz adres IP hosta, na przykład 192.168.1.10."; return null; }
        return ["-join", a + ":" + port.Value];
    }
    event Action Wczytany; string Ai => Path.Combine(gra, "ai"); string Wybor => Path.Combine(gra, "fabula", "wybor.txt");
    static void Otworz(string u) => Process.Start(new ProcessStartInfo(u) { UseShellExecute = true });
    static void Stan(Label l, string t, bool zle = false) { l.Text = t; l.ForeColor = zle ? Application.IsDarkModeEnabled ? Color.FromArgb(255, 128, 110) : Color.Firebrick : SystemColors.ControlText; }

    // grafika
    void DajPoziom(int p) { if (p == 5) { if (!tab.Visible) szczegoly.PerformClick(); return; } ustawiam = true; foreach (var g in grafika) if (g.P != null) g.Pole.SelectedIndex = p == 0 ? 0 : 1 + Array.FindIndex(g.W, x => x.v == g.P[p - 1]); ustawiam = false; }
    void PoznajPoziom() { bool u = ustawiam; ustawiam = true; var g = grafika.Where(x => x.P != null).ToArray(); poziom.SelectedIndex = g.All(x => x.Pole.SelectedIndex == 0) ? 0 : Enumerable.Range(1, 4).FirstOrDefault(p => g.All(x => x.Pole.SelectedIndex == 1 + Array.FindIndex(x.W, y => y.v == x.P[p - 1])), 5); ustawiam = u; }

    // null = brak folderu gry (instalator przed instalacja): wartosci domyslne
    public void Wczytaj(string folder) {
        gra = Ollama.Gra = folder; ustawiam = true; var ini = new Ini(folder == null ? "" : Path.Combine(folder, "Gothic.ini"));
        try { cfg = folder == null ? new() : JsonNode.Parse(File.ReadAllText(Path.Combine(Ai, "config.json"))).AsObject(); } catch (Exception e) when (e is IOException or UnauthorizedAccessException or JsonException or InvalidOperationException) { cfg = null; }
        bool czysta = folder != null && File.Exists(Wybor) && File.ReadAllText(Wybor).Trim() == "czysta"; oryginalne.Checked = czysta || ini.Tak("SAGA", "oryginalneTeksty"); pasty.Checked = !oryginalne.Checked;
        var tryb = ini["MULTI", "tryb"]; hostuj.Checked = tryb == "host"; dolacz.Checked = tryb == "gosc"; sam.Checked = !hostuj.Checked && !dolacz.Checked; nick.Text = ini["MULTI", "nick"] ?? "Bezimienny"; adres.Text = ini["MULTI", "adres"] ?? ""; haslo.Text = ini["MULTI", "haslo"] ?? ""; port.Value = int.TryParse(ini["MULTI", "port"], out var nr) && nr >= port.Minimum && nr <= port.Maximum ? nr : Port;
        alchemia.Checked = !ini.Tak("SAGA", "bezNowejAlchemii"); komentarze.Checked = !ini.Tak("SAGA", "wylaczKomentarze"); podpowiedzi.Checked = !ini.Tak("SAGA", "ukryjPodpowiedzi"); okno.Checked = (bool?)cfg?["oknoGry"] ?? false;
        bez.Checked = cfg == null || ini.Tak("SAGA", "wylaczAI"); chmura.Checked = !bez.Checked && (string)cfg["silnik"] == "claude"; lokalna.Checked = !bez.Checked && !chmura.Checked; if (cfg == null) { lokalna.Enabled = chmura.Enabled = false; }
        model.SelectedIndex = Math.Max(0, Array.FindIndex(Ollama.Modele, m => m.id == (string)cfg?["model"])); claudeModel.SelectedIndex = Math.Max(0, Array.FindIndex(Claude, m => m.id == (string)cfg?["claudeModel"]));
        foreach (var g in grafika) g.Pole.SelectedIndex = int.TryParse(ini[g.Sek, g.K], out var v) ? 1 + Array.FindIndex(g.W, x => x.v == v) : 0; PoznajPoziom(); ustawiam = false;
        if (!instalator && folder != null) { usun.Enabled = File.Exists(Klucz.Plik(Ai)); Stan(stanC, Klucz.Wczytaj(Ai) != null ? "Klucz jest zapisany." : "Wklej klucz API. Bez niego odpowie lokalna AI."); } Wczytany();
    }
    public void Zapisz(string folder) {
        gra = Ollama.Gra = folder; var ini = new Ini(Path.Combine(folder, "Gothic.ini")); void Fl(string k, bool v) => ini["SAGA", k] = v ? "1" : "0";
        Fl("oryginalneTeksty", oryginalne.Checked); Fl("bezHistorii", false); Fl("bezNowejAlchemii", !alchemia.Checked); Fl("wylaczAI", bez.Checked); Fl("wylaczKomentarze", !komentarze.Checked); Fl("ukryjPodpowiedzi", !podpowiedzi.Checked);
        if (!instalator) {
            static string Czysty(string t) => new string(t.Where(c => c is > ' ' and <= '~' and not (';' or '=' or '"')  || c == ' ').ToArray()).Trim(); // gra czyta te pola jako zwykle ASCII
            void Mu(string k, string v) => ini["MULTI", k] = string.IsNullOrEmpty(v) ? null : v;
            Mu("tryb", hostuj.Checked ? "host" : dolacz.Checked ? "gosc" : "sam"); Mu("nick", Czysty(BezOgonkow(nick.Text))); Mu("adres", Czysty(adres.Text)); Mu("port", port.Value.ToString()); Mu("haslo", Czysty(BezOgonkow(haslo.Text))); if (ini["MULTI", "odrodzenieGodziny"] == null) Mu("odrodzenieGodziny", "3");
        }
        foreach (var g in grafika) ini[g.Sek, g.K] = g.Pole.SelectedIndex > 0 ? g.W[g.Pole.SelectedIndex - 1].v.ToString() : null; ini.Zapisz();
        if (Directory.Exists(Path.GetDirectoryName(Wybor))) File.WriteAllText(Wybor, oryginalne.Checked ? "czysta" : "pasty");
        var p = Path.Combine(Ai, "config.json"); if (instalator) cfg = JsonNode.Parse(File.ReadAllText(p)).AsObject(); if (cfg == null) return;
        if (!bez.Checked) cfg["silnik"] = chmura.Checked ? "claude" : "lokalny"; cfg["model"] = Ollama.Modele[model.SelectedIndex].id; cfg["claudeModel"] = Claude[claudeModel.SelectedIndex].id; cfg["oknoGry"] = okno.Checked;
        File.WriteAllText(p + ".tmp", cfg.ToJsonString(new() { WriteIndented = true, Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping })); File.Move(p + ".tmp", p, true);
    }
    static string BezOgonkow(string t) { const string z = "ąćęłńóśźżĄĆĘŁŃÓŚŹŻ", na = "acelnoszzACELNOSZZ"; return string.Concat(t.Select(c => z.IndexOf(c) is >= 0 and var i ? na[i] : c)); }
    public bool WOknie => okno.Checked;

    // lokalna AI
    int nrSpr; bool brakProgramu; public Func<string, (bool jest, string opis)> WInstalatorze; // instalator: czy model juz jest (na komputerze albo w pliku obok) i co o nim napisac
    readonly List<string> doPobrania = []; // instalator: pobiera sie po skopiowaniu gry, bo dopiero wtedy jest silnik
    public string ModelLokalny => lokalna.Checked ? Ollama.Modele[model.SelectedIndex].id : "";
    async Task SprawdzLokalna() {
        if (pobieranie != null) return; int nr = ++nrSpr; if (WInstalatorze?.Invoke(Ollama.Modele[model.SelectedIndex].id) is { } zInst) { var kolejka = doPobrania.Count == 0 ? "" : " Przy instalacji pobiorę: " + string.Join(", ", doPobrania.Select(Nazwa)) + "."; Stan(stanL, zInst.jest || kolejka == "" ? zInst.opis + kolejka : kolejka.Trim()); return; } double gb = Ollama.Modele[model.SelectedIndex].gb; bool program = await Ollama.Jest(); if (nr != nrSpr) return; brakProgramu = !program; bool net = Net.Jest(gra); var bezNet = net ? "" : $"Brakuje .NET ({Net.SetupMB} MB), bez niego nie działa program AI. ";
        if (brakProgramu) { Stan(stanL, bezNet + $"Brakuje modelu językowego ({gb:0.0} GB) i programu Ollama ({Ollama.SetupGB:0.0} GB). Pobierzesz je przyciskiem poniżej.", true); return; }
        Stan(stanL, "Sprawdzam model..."); try { bool jest = await Ollama.MaModel(Ollama.Modele[model.SelectedIndex].id); if (nr != nrSpr) return; Stan(stanL, bezNet + (jest ? "Model jest gotowy." : $"Brakuje modelu językowego ({gb:0.0} GB). Pobierzesz go przyciskiem poniżej."), !jest || !net); } catch (Exception e) { if (nr == nrSpr) Stan(stanL, bezNet + "Ollama nie odpowiada: " + e.Message, true); }
    }
    static string Nazwa(string id) => Ollama.Modele.First(m => m.id == id).opis.Split(':')[0];
    async Task KliknijPobierz() {
        if (pobieranie != null) { pobieranie.Cancel(); return; } bool program = instalator || await Ollama.Jest();
        async Task<(bool, string)> StanM(string id) { double gb = Ollama.Modele.First(m => m.id == id).gb; if (WInstalatorze != null) { var (j, o) = WInstalatorze(id); return (j, j ? o : $"{gb:0.0} GB do pobrania."); } try { return await Ollama.MaModel(id) ? (true, "Zainstalowany.") : (false, $"{gb:0.0} GB do pobrania."); } catch (Exception e) { return (false, "Nie wiadomo, czy już jest: " + e.Message); } }
        var w = ModeleOkno.Wybierz(FindForm(), Ollama.Modele[model.SelectedIndex].id, [.. doPobrania], StanM, instalator, program ? 0 : Ollama.SetupGB); if (w == null) return;
        if (instalator) { doPobrania.Clear(); doPobrania.AddRange(w); await Dostepny(w); await SprawdzLokalna(); } else await Pobierz(w);
    }
    // gdy wybrany na liscie model nie jest dostepny, wybiera ten, ktory gracz wlasnie wzial
    async Task Dostepny(List<string> nowe) { var id = Ollama.Modele[model.SelectedIndex].id; if (nowe.Count == 0 || nowe.Contains(id) || (WInstalatorze != null ? WInstalatorze(id).jest : await Ollama.MaModel(id))) return; model.SelectedIndex = Array.FindIndex(Ollama.Modele, m => m.id == nowe[0]); }
    async Task Pobierz(List<string> modele) {
        using var c = pobieranie = new(); pobierz.Text = "Przerwij pobieranie"; model.Enabled = false; string blad = null;
        try { if (!Net.Jest(gra)) await Net.Zainstaluj(gra, t => Stan(stanL, t), c.Token); if (!await Ollama.Jest()) await Ollama.Zainstaluj(t => Stan(stanL, t), c.Token); foreach (var m in modele) { Stan(stanL, "Łączę się z ollama.com..."); await Ollama.Pobierz(m, t => Stan(stanL, t), c.Token); } await Dostepny(modele); } catch (OperationCanceledException) { } catch (Exception e) { blad = e.Message; }
        pobieranie = null; pobierz.Text = Pobieraj; model.Enabled = true; if (blad != null) Stan(stanL, "Nie udało się: " + blad, true); else await SprawdzLokalna();
    }
    // instalator, juz po skopiowaniu gry; zwraca uwage dla gracza albo ""
    public async Task<string> PobierzPoInstalacji(Action<string> stan, CancellationToken ct) {
        if (!lokalna.Checked) return ""; foreach (var m in doPobrania) try { stan("Łączę się z ollama.com..."); await Ollama.Pobierz(m, stan, ct); } catch (OperationCanceledException) { return "Pobieranie modelu AI przerwane, dokończysz je w launcherze."; } catch (Exception e) { return $"Nie udało się pobrać modelu AI ({e.Message}). Spróbuj ponownie w launcherze."; }
        return doPobrania.Count > 0 ? "Modele AI pobrane." : "";
    }
    // Claude potrzebuje tylko programu AI, wiec tu wystarczy .NET
    void SprawdzNet() { if (pobieranie != null) return; bool net = Net.Jest(gra); pobierzNet.Visible = !net; if (!net) Stan(stanC, $"Brakuje .NET ({Net.SetupMB} MB), bez niego nie działa program AI.", true); }
    async Task PobierzNet() {
        if (pobieranie != null) { pobieranie.Cancel(); return; } using var c = pobieranie = new(); pobierzNet.Text = "Przerwij"; zapisz.Enabled = false; string blad = null;
        try { await Net.Zainstaluj(gra, t => Stan(stanC, t), c.Token); } catch (OperationCanceledException) { } catch (Exception e) { blad = e.Message; }
        pobieranie = null; pobierzNet.Text = "Zainstaluj brakujące"; zapisz.Enabled = true; if (blad != null) Stan(stanC, "Nie udało się: " + blad, true); else if (Net.Jest(gra)) { pobierzNet.Visible = false; Stan(stanC, "Gotowe. " + (Klucz.Wczytaj(Ai) != null ? "Klucz jest zapisany." : "Wklej klucz API.")); } else SprawdzNet();
    }
    // na niskim ekranie okno dostaje przewijanie zamiast wystawac poza ekran
    public static void Zmiesc(Form f, Control tresc) { var e = Screen.FromControl(f).WorkingArea; if (f.Height <= e.Height) return; int w = f.Width + SystemInformation.VerticalScrollBarWidth; tresc.Dock = DockStyle.None; tresc.Location = new(f.Padding.Left, f.Padding.Top); f.AutoSize = false; f.AutoScroll = true; f.Size = new(w, e.Height); f.Location = new(f.Left, e.Top); }
    public bool Pobiera => pobieranie != null || radminPob != null;

    // nowy klucz zastepuje stary dopiero, gdy API go przyjmie; puste pole sprawdza klucz juz zapisany
    async Task ZapiszKlucz() {
        var f = Klucz.Plik(Ai); byte[] stary = File.Exists(f) ? File.ReadAllBytes(f) : null; var nowy = klucz.Text.Trim(); if (nowy == "" && stary == null) { Stan(stanC, "Najpierw wklej klucz.", true); return; }
        zapisz.Enabled = usun.Enabled = false; Stan(stanC, "Sprawdzam..."); string w; try { if (nowy != "") Klucz.Zapisz(Ai, nowy); w = await Sprawdz(Claude[claudeModel.SelectedIndex].id); } catch (Exception e) { w = e.Message; }
        bool odrzucony = w.StartsWith("brak klucza"); if (odrzucony && nowy != "") { if (stary != null) File.WriteAllBytes(f, stary); else File.Delete(f); }
        if (w == "OK") { klucz.Clear(); Stan(stanC, "Działa. Klucz jest zapisany i zaszyfrowany na tym koncie Windows."); } else Stan(stanC, odrzucony ? "Claude nie przyjął tego klucza. Skopiuj go jeszcze raz w całości." : "Nie udało się: " + w + ".", true);
        zapisz.Enabled = true; usun.Enabled = File.Exists(f);
    }
    async Task<string> Sprawdz(string m) {
        using var p = Process.Start(new ProcessStartInfo(Path.Combine(Ai, "SagaMost.exe"), ["--claude", m]) { WorkingDirectory = Ai, UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, StandardOutputEncoding = Encoding.UTF8 });
        var t = await p.StandardOutput.ReadToEndAsync(); await p.WaitForExitAsync(); return t.Trim() is { Length: > 0 } s ? s : "program AI nie odpowiedział, zobacz ai\\narzedzie.log";
    }
}
