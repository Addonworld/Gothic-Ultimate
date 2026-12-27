// Samodzielny serwer gry wieloosobowej Gothic Ultimate. Nie potrzebuje plikow Gothica. Ustawienia: serwer.txt, potem zmienne srodowiska, potem argumenty (--port 47512)
using System.Globalization; using System.Net; using System.Net.Sockets; using System.Runtime.InteropServices; using System.Text;

static class Dziennik { public static void Pisz(string t) => Console.WriteLine($"{DateTime.Now:yyyy-MM-dd HH:mm:ss} {t}"); }

static class Program {
    const string Wzor = """
        # Ustawienia serwera Gothic Ultimate. Po zmianie uruchom serwer ponownie.
        # Port TCP. Hosting zwykle sam go przydziela (zmienna SERVER_PORT) i wtedy ten wpis nie ma znaczenia.
        port=47512
        # Haslo do gry. Puste = kazdy, kto zna adres, moze wejsc.
        haslo=
        # Ile osob moze grac naraz (1-64).
        gracze=30
        # Po ilu godzinach prawdziwego czasu wracaja zabite stwory. Mozna ulamek, np. 0.5
        odrodzenieGodziny=3
        """;
    static int Main(string[] a) {
        Console.OutputEncoding = new UTF8Encoding(false); var folder = Environment.GetEnvironmentVariable("SERWER_DANE") is { Length: > 0 } f ? f : AppContext.BaseDirectory; Directory.CreateDirectory(folder); var cfg = Path.Combine(folder, "serwer.txt"); if (!File.Exists(cfg)) File.WriteAllText(cfg, Wzor.ReplaceLineEndings(Environment.NewLine) + Environment.NewLine);
        var u = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); foreach (var l in File.ReadLines(cfg)) if (!l.TrimStart().StartsWith('#') && l.IndexOf('=') is > 0 and var i) u[l[..i].Trim()] = l[(i + 1)..].Trim();
        foreach (var (e, k) in new[] { ("SERVER_PORT", "port"), ("SERWER_PORT", "port"), ("SERWER_HASLO", "haslo"), ("SERWER_GRACZE", "gracze"), ("SERWER_ODRODZENIE", "odrodzenieGodziny") }) if (Environment.GetEnvironmentVariable(e) is { Length: > 0 } v) u[k] = v;
        for (int i = 0; i + 1 < a.Length; i += 2) u[a[i].TrimStart('-')] = a[i + 1];
        string W(string k, string d) => u.TryGetValue(k, out var v) && v != "" ? v : d;
        if (!int.TryParse(W("port", "47512"), out int port) || port is < 1 or > 65535 || !int.TryParse(W("gracze", "30"), out int najw) || najw is < 1 or > 64 || !double.TryParse(W("odrodzenieGodziny", "3").Replace(',', '.'), NumberStyles.Float, CultureInfo.InvariantCulture, out double godz) || !(godz > 0 && godz < 10000)) { Dziennik.Pisz("Zle ustawienia w " + cfg + ": sprawdz port (1-65535), gracze (1-64) i odrodzenieGodziny"); return 2; }
        // gra zostawia w hasle tylko zwykle znaki, bez ogonkow
        var haslo = W("haslo", ""); if (haslo.Any(c => c is < ' ' or > '~' or ';' or '=' or '"')) { Dziennik.Pisz("Haslo moze miec tylko litery bez ogonkow, cyfry i zwykle znaki, bez ; = i cudzyslowu"); return 2; }

        var bany = Path.Combine(folder, "bany.txt"); var zablokowane = new HashSet<string>(File.Exists(bany) ? File.ReadAllLines(bany).Select(x => x.Trim()) : []);
        var swiat = new Swiat(haslo, najw, Math.Max(1, (long)(godz * 3600)), folder); var siec = new Siec(port, najw + 32) { Wolno = ip => { lock (zablokowane) return !zablokowane.Contains(ip.ToString()); } };
        try { siec.Start(); } catch (SocketException e) { Dziennik.Pisz($"Nie moge otworzyc portu {port}: {e.Message}"); return 1; }
        Dziennik.Pisz($"Serwer gotowy: port TCP {port}, miejsc {najw}, haslo {(haslo == "" ? "BRAK" : "ustawione")}, stwory wracaja po {godz.ToString(CultureInfo.InvariantCulture)} h, zapamietane stwory {swiat.Stworow}, martwe {swiat.Martwych}. Komendy: pomoc");
        using var stop = new CancellationTokenSource(); var komendy = new System.Collections.Concurrent.ConcurrentQueue<string>();
        using var s1 = PosixSignalRegistration.Create(PosixSignal.SIGTERM, c => { c.Cancel = true; stop.Cancel(); }); using var s2 = PosixSignalRegistration.Create(PosixSignal.SIGINT, c => { c.Cancel = true; stop.Cancel(); });
        new Thread(() => { try { while (Console.ReadLine() is { } l) komendy.Enqueue(l.Trim()); } catch (Exception e) when (e is IOException or InvalidOperationException) { } }) { IsBackground = true }.Start();
        long raport = Environment.TickCount64, wys = 0, odb = 0;
        while (!stop.IsCancellationRequested) {
            // zdarzenia zbierane do 10 ms, zeby male wiadomosci szly razem
            Thread.Sleep(5); int ile = 0;
            while (ile++ < 5000 && siec.Zdarzenia.Reader.TryRead(out var z)) try { if (z.d == null) swiat.Nowy(z.p); else if (z.d.Length == 0) swiat.Koniec(z.p); else swiat.Wiadomosc(z.p, z.d); } catch (Exception e) { Dziennik.Pisz($"blad przy graczu nr {z.p.Id}: {e}"); z.p.Zamknij("blad"); }
            swiat.Takt(); while (komendy.TryDequeue(out var k)) Komenda(k);
            if (Environment.TickCount64 - raport > 600000) { double s = (Environment.TickCount64 - raport) / 1000.0; if (swiat.Obecni > 0) Dziennik.Pisz($"graczy {swiat.Obecni}, wysylanie {(Siec.Wyslane - wys) * 8 / s / 1e6:0.00} Mbit/s, odbior {(Siec.Odebrane - odb) * 8 / s / 1e6:0.00} Mbit/s"); raport = Environment.TickCount64; wys = Siec.Wyslane; odb = Siec.Odebrane; }
        }
        siec.Stop(); swiat.Zapisz(); foreach (var g in swiat.Gracze.Values) g.P.Zamknij("koniec serwera"); Dziennik.Pisz("Serwer zatrzymany, stan zapisany"); return 0;

        void Komenda(string t) {
            var p = t.Split(' ', 2, StringSplitOptions.TrimEntries); Gracz Kto() => p.Length > 1 && uint.TryParse(p[1], out var id) && swiat.Gracze.TryGetValue(id, out var g) && g.W ? g : null;
            switch (p[0].ToLowerInvariant()) {
                case "": break;
                case "stop": case "koniec": stop.Cancel(); break;
                case "gracze": Dziennik.Pisz($"graczy: {swiat.Obecni} z {najw}, stworow: {swiat.Stworow}, martwych: {swiat.Martwych}"); foreach (var g in swiat.Gracze.Values.Where(g => g.W)) Console.WriteLine($"  nr {g.Id}  {g.Nick}"); break;
                case "wyrzuc": if (Kto() is { } w) { w.P.Zamknij("wyrzucony"); } else Dziennik.Pisz("nie ma takiego numeru, zobacz: gracze"); break;
                case "ban": if (Kto() is { } b) { lock (zablokowane) zablokowane.Add(b.P.Ip.ToString()); File.AppendAllText(bany, b.P.Ip + Environment.NewLine); b.P.Zamknij("ban"); } else Dziennik.Pisz("nie ma takiego numeru, zobacz: gracze"); break;
                default: Console.WriteLine("  gracze        lista graczy z numerami\n  wyrzuc NR     rozlacza gracza (moze wrocic)\n  ban NR        blokuje jego adres IP (plik bany.txt)\n  stop          zapisuje i zamyka serwer"); break;
            }
        }
    }
}
