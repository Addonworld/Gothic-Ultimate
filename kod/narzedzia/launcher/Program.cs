// Launcher Gothic Ultimate: wszystkie opcje przed startem i uruchomienie gry. Sam wybor opcji jest w wspolne\Opcje.cs
using System.Diagnostics;

static class Start { [STAThread] static void Main() { ApplicationConfiguration.Initialize(); Application.SetColorMode(SystemColorMode.Dark); Application.Run(new Okno()); } }

class Okno : Form {
    static readonly string Gra = AppContext.BaseDirectory; readonly Opcje opcje = new(false); readonly Button graj = new() { Text = "Graj", AutoSize = true, Padding = new(40, 6, 40, 6), Font = new("Segoe UI", 12, FontStyle.Bold) }, pomoc = new() { Text = "Pomoc", AutoSize = true, Padding = new(16, 6, 16, 6), Margin = new(12, 3, 3, 3), Font = new("Segoe UI", 12) }, zle = new() { Text = "Coś nie działa?", AutoSize = true, Padding = new(16, 6, 16, 6), Margin = new(12, 3, 3, 3), Font = new("Segoe UI", 12) };
    public Okno() {
        SuspendLayout(); AutoScaleDimensions = new(96, 96); AutoScaleMode = AutoScaleMode.Dpi; Text = "Gothic Ultimate Launcher"; Font = new("Segoe UI", 10); Icon = Icon.ExtractAssociatedIcon(Environment.ProcessPath); FormBorderStyle = FormBorderStyle.FixedSingle; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen; AutoSize = true; AutoSizeMode = AutoSizeMode.GrowAndShrink; BackColor = Baner.Tlo; AcceptButton = graj;
        graj.FlatStyle = FlatStyle.Flat; graj.BackColor = Color.FromArgb(122, 30, 24); graj.ForeColor = Color.FromArgb(250, 232, 196); graj.FlatAppearance.BorderColor = Baner.Zloto; graj.FlatAppearance.MouseOverBackColor = Color.FromArgb(154, 42, 32);
        var p = Opcje.Pion(); p.Dock = DockStyle.Fill; p.Padding = new(18); var baner = new Baner(); var opis = OpisGry.Kolumna(); p.Controls.AddRange([Opcje.Rzad(opis, opcje), Opcje.Rzad(graj, pomoc, zle)]); Controls.Add(p); Controls.Add(baner); Opcje.Ciemno(this); ResumeLayout(true); graj.Click += (_, _) => Graj(); pomoc.Click += (_, _) => Pomoc.Pokaz(this); zle.Click += (_, _) => Zgloszenie.Pokaz(this, Gra); SizeChanged += (_, _) => { if (IsHandleCreated && Height > Screen.FromControl(this).WorkingArea.Height) baner.Visible = false; }; Load += (_, _) => opcje.Wczytaj(Gra); Shown += (_, _) => { if (Width > Screen.FromControl(this).WorkingArea.Width) { opis.Visible = false; CenterToScreen(); } Opcje.Zmiesc(this, p); }; // na waskim ekranie opcje sa wazniejsze niz opis
        FormClosing += (_, e) => { if (opcje.Pobiera && MessageBox.Show(this, "Pobieranie jeszcze trwa. Przerwać i zamknąć? Następnym razem pobieranie ruszy od tego miejsca.", Text, MessageBoxButtons.YesNo) != DialogResult.Yes) e.Cancel = true; };
    }
    void Graj() {
        try {
            if (new[] { "GothicSaga", "GothicSagaMulti" }.Any(n => Process.GetProcessesByName(n).Length > 0)) { MessageBox.Show(this, "Gra już działa. Zamknij ją, żeby zmienić ustawienia.", Text); return; }
            var siec = opcje.Siec(out var blad); if (siec == null) { MessageBox.Show(this, blad, Text); return; }
            opcje.Zapisz(Gra); var s = new ProcessStartInfo(Path.Combine(Gra, siec.Length > 0 ? "GothicSagaMulti.exe" : "GothicSaga.exe")) { WorkingDirectory = Gra, UseShellExecute = false }; if (opcje.WOknie) s.ArgumentList.Add("-window"); foreach (var a in siec) s.ArgumentList.Add(a); Process.Start(s); Close();
        } catch (Exception e) { MessageBox.Show(this, "Nie mogę uruchomić gry: " + e.Message, Text); }
    }
}
