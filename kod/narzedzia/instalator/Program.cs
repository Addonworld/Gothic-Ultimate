// Instalator Gothic Ultimate. Bez okna: Instaluj.exe --cicho <gothic1> <gothic2> <cel> [wczesniejsza wersja]. Zlozenie jednego pliku: --spakuj <pliki> <wynik.exe>
using System.Diagnostics; using System.Runtime.InteropServices;

static class Start {
    [STAThread] static int Main(string[] a) {
        if (a.Length >= 4 && a[0] == "--cicho") {
            var log = Path.Combine(Path.GetTempPath(), "gothic_ultimate_instalacja.log"); try { foreach (var (cz, p) in new[] { (1, a[1]), (2, a[2]) }) if (Instalacja.Sprawdz(cz, p) is { Length: > 0 } b) throw new Exception(b); if (Instalacja.SprawdzCel(a[3], a[1], a[2]) is { Length: > 0 } bc) throw new Exception(bc); var u = Instalacja.Zrob(a[1], a[2], a[3], a.Length > 4 ? a[4] : "", null, (_, _) => { }, default); File.WriteAllText(log, "OK\n" + string.Join("\n", u)); return 0; } catch (Exception e) { File.WriteAllText(log, "BLAD " + e); return 1; }
        }
        if (a.Length == 3 && a[0] == "--spakuj") { var log = a[2] + ".log"; try { File.WriteAllText(log, "OK " + Paczka.Spakuj(a[1], a[2])); return 0; } catch (Exception e) { File.WriteAllText(log, "BLAD " + e); return 1; } }
        ApplicationConfiguration.Initialize(); try { Paczka.Spis(); } catch (Exception e) when (e is IOException or InvalidDataException) { MessageBox.Show(e is InvalidDataException ? e.Message : Paczka.Zly, "Instalacja Gothic Ultimate"); return 1; }
        Application.Run(new Okno()); return 0;
    }
}

class Okno : Form {
    readonly TextBox g1 = P(), g2 = P(), cel = P(); readonly Label s1 = L(), s2 = L(), s3 = L(), stan = L(); readonly Opcje opcje = new(true); readonly CheckBox skrot = new() { Text = "Skrót na pulpicie", AutoSize = true, Checked = true, Margin = new(16, 14, 3, 3) };
    readonly Button dalej = new() { Text = "Zainstaluj", AutoSize = true, Padding = new(28, 6, 28, 6), Font = new("Segoe UI", 12, FontStyle.Bold) }, pomoc = new() { Text = "Pomoc", AutoSize = true, Padding = new(16, 6, 16, 6), Margin = new(12, 3, 3, 3), Font = new("Segoe UI", 12) }; readonly ProgressBar pasek = new() { Width = 640, Visible = false }; readonly FlowLayoutPanel gora = Opcje.Pion(); CancellationTokenSource praca; bool gotowe;
    static TextBox P() => new() { Width = 520 }; static Label L() => new() { AutoSize = true, MaximumSize = new(700, 0), Margin = new(3, 0, 3, 8) };
    void Pole(string t, TextBox p, Label s) { var b = new Button { Text = "Wybierz...", AutoSize = true, Margin = new(3, 0, 3, 0) }; b.Click += (_, _) => { using var d = new FolderBrowserDialog { SelectedPath = Directory.Exists(p.Text) ? p.Text : "" }; if (d.ShowDialog(this) == DialogResult.OK) p.Text = d.SelectedPath; }; var n = new Label { Text = t, AutoSize = true, Margin = new(3, 0, 3, 0) }; var w = Opcje.Rzad(p, b); w.Margin = new(0, 0, 0, 8); if (s != null) s.Margin = new(6, 0, 3, 0); gora.Controls.AddRange([s != null ? Opcje.Rzad(n, s) : n, w]); }
    static void Stan(Label l, string t, bool zle) { l.Text = t; l.ForeColor = zle ? Color.Firebrick : Color.SeaGreen; }

    public Okno() {
        SuspendLayout(); AutoScaleDimensions = new(96, 96); AutoScaleMode = AutoScaleMode.Dpi; Text = "Instalacja Gothic Ultimate"; Font = new("Segoe UI", 10); Icon = Icon.ExtractAssociatedIcon(Environment.ProcessPath); FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen; AutoSize = true; AutoSizeMode = AutoSizeMode.GrowAndShrink; Padding = new(18);
        Pole("Gothic (część 1)", g1, s1); Pole("Gothic II: Noc Kruka", g2, s2); Pole("Gdzie zainstalować (ok. 6 GB, z AI ok. 16 GB)", cel, s3); gora.Controls.Add(new Label { AutoSize = true, Margin = new(3, 4, 3, 12), ForeColor = SystemColors.GrayText, Text = "Obie gry są tylko czytane i zostają bez zmian. Wybór poniżej zmienisz później w launcherze." });
        var p = Opcje.Pion(); p.Dock = DockStyle.Fill; p.Controls.AddRange([gora, opcje, Opcje.Rzad(dalej, pomoc, skrot), pasek, stan]); Controls.Add(p); ResumeLayout(true);
        g1.TextChanged += (_, _) => Gry(); g2.TextChanged += (_, _) => Gry(); cel.TextChanged += (_, _) => { Wybor(); Gry(); }; pomoc.Click += (_, _) => Pomoc.Pokaz(this); dalej.Click += async (_, _) => await Dalej(); FormClosing += (_, e) => { if (praca == null) { if (opcje.Pobiera && MessageBox.Show(this, "Pobieranie jeszcze trwa. Przerwać i zamknąć? Następnym razem ruszy od tego miejsca.", Text, MessageBoxButtons.YesNo) != DialogResult.Yes) e.Cancel = true; return; } if (MessageBox.Show(this, "Przerwać instalację?", Text, MessageBoxButtons.YesNo) == DialogResult.Yes) praca?.Cancel(); e.Cancel = true; };
        opcje.WInstalatorze = Instalacja.StanModelu; Load += (_, _) => { opcje.Wczytaj(null); cel.Text = Instalacja.Domyslny(); g1.Text = Instalacja.Znajdz(1); g2.Text = Instalacja.Znajdz(2); Gry(); }; Shown += (_, _) => Opcje.Zmiesc(this, p);
    }
    // przy ponownej instalacji panel pokazuje dotychczasowy wybor
    string skad; void Wybor() { var p = cel.Text; var z = p != "" && File.Exists(Path.Combine(p, "Gothic.ini")) && File.Exists(Path.Combine(p, "GothicSaga.exe")) ? p : null; if (z == skad) return; skad = z; opcje.Wczytaj(z); }
    bool Gry() {
        bool ok = true; foreach (var (cz, p, s) in new[] { (1, g1, s1), (2, g2, s2) }) { var b = Instalacja.Sprawdz(cz, p.Text); if (b != "") ok = false; if (b != "") Stan(s, b, true); else if (Instalacja.Znana(cz, p.Text)) Stan(s, "Znaleziona, wersja sprawdzona.", false); else { Stan(s, "Znaleziona, ale to inna wersja niż sprawdzona polska. Może działać z błędami.", false); s.ForeColor = Color.DarkOrange; } }
        if (ok) { var b = Instalacja.SprawdzCel(cel.Text, g1.Text, g2.Text); Stan(s3, b, true); ok = b == ""; } else s3.Text = ""; dalej.Enabled = ok; return ok;
    }
    async Task Dalej() {
        if (gotowe) { Process.Start(new ProcessStartInfo(Path.Combine(cel.Text, Instalacja.Launcher)) { WorkingDirectory = cel.Text, UseShellExecute = false }); Close(); return; } if (!Gry()) return; if (new[] { "GothicSaga", "GothicSagaMulti" }.Any(n => Process.GetProcessesByName(n).Length > 0)) { MessageBox.Show(this, "Gra jest uruchomiona. Zamknij ją przed instalacją.", Text); return; }
        gora.Enabled = opcje.Enabled = skrot.Enabled = dalej.Enabled = false; pasek.Visible = true; var c = praca = new(); var post = new Progress<(int p, string t)>(x => { if (praca == null) return; pasek.Value = x.p; stan.ForeColor = SystemColors.ControlText; stan.Text = $"{x.p}%  {x.t}"; }); string a = g1.Text, b = g2.Text, d = cel.Text, m = opcje.ModelLokalny;
        try { var u = await Task.Run(() => Instalacja.Zrob(a, b, d, "", m, (p, t) => ((IProgress<(int, string)>)post).Report((p, t)), c.Token)); opcje.Zapisz(d); pasek.Style = ProgressBarStyle.Marquee; if (await opcje.PobierzPoInstalacji(t => stan.Text = t, c.Token) is { Length: > 0 } um) u.Add(um); pasek.Style = ProgressBarStyle.Blocks; if (skrot.Checked) try { Skrot(d); } catch (Exception e) when (e is COMException or IOException or UnauthorizedAccessException) { u.Add("Nie udało się zrobić skrótu na pulpicie."); } praca = null; gotowe = true; pasek.Value = 100; Stan(stan, "Gotowe. " + string.Join(" ", u), false); dalej.Text = "Uruchom launcher"; dalej.Enabled = true; return; }
        catch (OperationCanceledException) { Stan(stan, "Przerwane. Możesz zacząć ponownie, skopiowane pliki zostaną wykorzystane.", true); } catch (Exception e) { Stan(stan, "Nie udało się: " + e.Message, true); } praca = null; pasek.Visible = false; gora.Enabled = opcje.Enabled = skrot.Enabled = dalej.Enabled = true;
    }
    static void Skrot(string folder) { dynamic sh = Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell")); dynamic s = sh.CreateShortcut(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Gothic Ultimate Launcher.lnk")); s.TargetPath = Path.Combine(folder, Instalacja.Launcher); s.WorkingDirectory = folder; s.Save();
        // skrot do launchera pod dawna nazwa, tylko gdy prowadzil do tego folderu
        var dawny = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "Gothic Ultimate.lnk"); if (File.Exists(dawny) && string.Equals((string)sh.CreateShortcut(dawny).TargetPath, Path.Combine(folder, "Gothic Ultimate.exe"), StringComparison.OrdinalIgnoreCase)) File.Delete(dawny); }
}
