// Okno "Pomoc": co jest w instalatorze, a co pobiera przycisk "Pobierz modele z internetu"
using System.Diagnostics;

static class Pomoc {
    const string Tekst = """
        CO JEST W INSTALATORZE
        Nic z tej listy nie trzeba pobierać:
        •  silnik gry i biblioteki Microsoft C++
        •  .NET, na którym działa program AI (folder dotnet w grze)
        •  głosy postaci i rozpoznawanie mowy z mikrofonu
        •  nowe teksty
        •  silnik AI (Ollama), działa z folderu gry, niczego nie dodaje do Windows

        Obok instalatora leżą pliki „Gothic Ultimate - model AI ....pak” z modelami językowymi. Windows nie uruchamia
        programów większych niż 4 GB, dlatego są osobno. Trzymaj je w tym samym folderze co instalator.
        Wystarczy jeden, ten wybrany na liście. Bez nich gra działa, a model można pobrać w launcherze.

        Potrzebne są też Twoje kopie gier Gothic i Gothic II: Noc Kruka. Instalator ich nie zawiera i nie pobiera.

        CO MOŻE POBRAĆ PRZYCISK „POBIERZ MODELE Z INTERNETU”
        Same darmowe rzeczy i tylko te, których brakuje. Po pełnej instalacji zwykle niczego nie trzeba pobierać. To rzeczy do rozmów z AI:

        1.  Ollama: program, który uruchamia AI na tym komputerze. Potrzebna tylko wtedy, gdy nie ma silnika AI w folderze gry.
             Skąd: ollama.com (plik leży na GitHubie). Do pobrania ok. 2,1 GB, po instalacji 3–4 GB.
             Launcher sprawdza podpis firmy Ollama Inc., zanim uruchomi instalator.
             Ollama uruchamia się potem razem z Windows. Usuniesz ją w Ustawieniach, w „Zainstalowane aplikacje”.

        2.  Bielik: polski model językowy, który wymyśla odpowiedzi postaci.
             Skąd: biblioteka modeli ollama.com, autor SpeakLeash. Zaznaczasz, które chcesz. Instalator pobiera je po skopiowaniu gry:
             •  Bielik 11B: 6,7 GB, najlepsze odpowiedzi, ok. 9 GB pamięci karty graficznej
             •  Bielik Minitron 7B: 4,5 GB, lżejszy, ok. 6 GB pamięci karty graficznej

        3.  .NET 10: środowisko Microsoftu, na którym działa program AI, także przy Claude.
             Zwykle jest już w grze. Przycisk pobiera go tylko wtedy, gdy folder dotnet zniknął albo się uszkodził.
             Skąd: serwery Microsoftu (aka.ms/dotnet), ok. 30 MB, po instalacji ok. 80 MB.
             Launcher sprawdza podpis Microsoftu, a Windows prosi o zgodę na instalację.

        GRA PRZEZ INTERNET
        Radmin VPN: darmowy program firmy Famatech, który łączy komputery z różnych domów we wspólną sieć.
             Pobiera go osobny przycisk w części „Gra wieloosobowa”. Skąd: radmin-vpn.com, ok. 55 MB.
             Launcher sprawdza podpis Famatech Corp. i otwiera zwykły instalator, w którym sam/a akceptujesz licencję.
             W sieci domowej nie jest potrzebny.

        Nic nie pobiera się samo, tylko po kliknięciu. Pobieranie można przerwać, następnym razem ruszy od tego miejsca.

        NIE CHCESZ NIC INSTALOWAĆ?
        Wybierz „Bez AI”. Cała gra działa, tylko bez swobodnych rozmów pod klawiszami T i V.
        Claude nie wymaga pobierania, ale potrzebuje internetu i własnego, płatnego klucza API.
        """;
    public static void Pokaz(IWin32Window nad) { using var f = Okno(); f.ShowDialog(nad); }
    public static Form Okno() {
        var f = new Form { AutoScaleDimensions = new(96, 96), AutoScaleMode = AutoScaleMode.Dpi, Text = "Pomoc: co jest instalowane", Font = new("Segoe UI", 10), StartPosition = FormStartPosition.CenterParent, ClientSize = new(780, 600), MinimizeBox = false, ShowInTaskbar = false, Padding = new(14) };
        var t = new TextBox { Multiline = true, ReadOnly = true, ScrollBars = ScrollBars.Vertical, Dock = DockStyle.Fill, BorderStyle = BorderStyle.None, BackColor = SystemColors.Window, TabStop = false, Text = Tekst.ReplaceLineEndings("\r\n") };
        var ok = new Button { Text = "Zamknij", AutoSize = true, DialogResult = DialogResult.OK }; var link = new LinkLabel { Text = "Strona programu Ollama", AutoSize = true, Margin = new(3, 9, 20, 3) }; link.LinkClicked += (_, _) => Process.Start(new ProcessStartInfo("https://ollama.com/") { UseShellExecute = true });
        var dol = new FlowLayoutPanel { Dock = DockStyle.Bottom, AutoSize = true, FlowDirection = FlowDirection.RightToLeft, Padding = new(0, 8, 0, 0) }; dol.Controls.AddRange([ok, link]); f.Controls.AddRange([t, dol]); f.AcceptButton = f.CancelButton = ok; Opcje.Ciemno(f); return f;
    }
}
