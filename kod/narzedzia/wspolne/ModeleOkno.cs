// Okno "Pobierz modele": gracz zaznacza modele AI, ktore maja przyjsc z internetu
static class ModeleOkno {
    // stan modelu: jest = nie trzeba pobierac, opis = skad jest. Zwraca zaznaczone, null = anulowane
    public static List<string> Wybierz(IWin32Window nad, string wybrany, HashSet<string> zaznaczone, Func<string, Task<(bool jest, string opis)>> stan, bool instalator, double dodatkowo) {
        using var f = Okno(wybrany, zaznaczone, stan, instalator, dodatkowo, out var wynik); return f.ShowDialog(nad) == DialogResult.OK ? wynik() : null;
    }
    static Form Okno(string wybrany, HashSet<string> zaznaczone, Func<string, Task<(bool jest, string opis)>> stan, bool instalator, double dodatkowo, out Func<List<string>> wynik) {
        var f = new Form { AutoScaleDimensions = new(96, 96), AutoScaleMode = AutoScaleMode.Dpi, Text = "Pobierz modele AI", Font = new("Segoe UI", 10), StartPosition = FormStartPosition.CenterParent, FormBorderStyle = FormBorderStyle.FixedDialog, MaximizeBox = false, MinimizeBox = false, ShowInTaskbar = false, AutoSize = true, AutoSizeMode = AutoSizeMode.GrowAndShrink, Padding = new(18) };
        static Label L(string t, int lewy = 3) => new() { Text = t, AutoSize = true, MaximumSize = new(480, 0), Margin = new(lewy, 0, 3, 10) };
        var p = Opcje.Pion(); p.Dock = DockStyle.Fill; p.Controls.Add(L("Zaznacz modele do pobrania z biblioteki ollama.com. Są darmowe. Do rozmów wystarczy jeden, drugi możesz dodać później."));
        var pola = new List<(CheckBox c, string id, double gb)>(); var razem = L(""); var ok = new Button { Text = instalator ? "Pobierz przy instalacji" : "Pobierz i zainstaluj", AutoSize = true, DialogResult = DialogResult.OK, Enabled = false, Padding = new(8, 2, 8, 2) }; var nie = new Button { Text = "Anuluj", AutoSize = true, DialogResult = DialogResult.Cancel, Padding = new(8, 2, 8, 2) };
        void Licz() { var w = pola.Where(x => x.c.Enabled && x.c.Checked).ToList(); double gb = w.Sum(x => x.gb); razem.Text = w.Count == 0 ? "Nic nie jest zaznaczone." : $"Do pobrania: {gb + dodatkowo:0.0} GB{(dodatkowo > 0 ? $", w tym program Ollama ({dodatkowo:0.0} GB)" : "")}."; ok.Enabled = w.Count > 0 || instalator && zaznaczone.Count > 0; }
        foreach (var (id, opis, gb) in Ollama.Modele) { var c = new CheckBox { Text = opis, AutoSize = true, Enabled = false, Margin = new(3, 4, 3, 0) }; var s = L("Sprawdzam...", 22); p.Controls.AddRange([c, s]); pola.Add((c, id, gb)); c.CheckedChanged += (_, _) => Licz(); f.Load += async (_, _) => { var (jest, t) = await stan(id); if (f.IsDisposed) return; s.Text = t; c.Enabled = !jest; c.Checked = !jest && (zaznaczone.Contains(id) || zaznaczone.Count == 0 && id == wybrany); Licz(); }; }
        p.Controls.AddRange([razem, Opcje.Rzad(ok, nie)]); f.Controls.Add(p); f.AcceptButton = ok; f.CancelButton = nie; Opcje.Ciemno(f); Licz(); wynik = () => pola.Where(x => x.c.Enabled && x.c.Checked).Select(x => x.id).ToList(); return f;
    }
}
