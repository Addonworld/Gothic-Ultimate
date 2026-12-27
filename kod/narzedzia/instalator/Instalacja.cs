// Sklada gre z cudzych kopii Gothic i Gothic II: Noc Kruka (tylko czytane) i z plikow tej paczki
using System.Diagnostics; using System.Security.Cryptography; using System.Text;
using Microsoft.Win32;

static class Instalacja {
    const string Skrypty = @"_work\Data\Scripts\_compiled\GOTHIC.DAT", Md1 = "1cf12b6278acf6ab9879e1efe02b205b", Md2 = "81aa52c0d2e22ca1140b0ac6ada6f48b"; public const string Znak = "gothic_ultimate.txt";

    // gracz moze wskazac folder gry albo ktorys z jej podfolderow
    public static string Korzen(string p) { try { for (var d = new DirectoryInfo(p.Trim().Trim('"')); d != null; d = d.Parent) if (File.Exists(Path.Combine(d.FullName, Skrypty))) return d.FullName; } catch (Exception e) when (e is ArgumentException or IOException or NotSupportedException) { } return null; }
    static bool Ma(string g, string p) => File.Exists(Path.Combine(g, p));
    // "" = w porzadku
    public static string Sprawdz(int cz, string p) {
        if (string.IsNullOrWhiteSpace(p)) return cz == 1 ? "Wskaż folder gry Gothic." : "Wskaż folder gry Gothic II: Noc Kruka."; var g = Korzen(p); if (g == null) return "W tym folderze nie ma plików gry Gothic."; bool dwa = Ma(g, @"Data\Worlds_Addon.vdf"), bezKruka = !dwa && Ma(g, @"Data\Speech1.vdf");
        if (cz == 1) return dwa || bezKruka ? "To jest Gothic II, a tu potrzebna jest część 1." : Ma(g, @"Data\worlds.vdf") ? "" : "Tej kopii brakuje pliku Data\\worlds.vdf."; return dwa ? "" : bezKruka ? "To Gothic II bez dodatku Noc Kruka. Dodatek jest potrzebny." : "To nie jest Gothic II: Noc Kruka.";
    }
    // inna wersja jezykowa lub zmodyfikowana gra: dziala, ale bez gwarancji
    public static bool Znana(int cz, string p) { using var s = File.OpenRead(Path.Combine(Korzen(p), Skrypty)); return Convert.ToHexString(MD5.HashData(s)).Equals(cz == 1 ? Md1 : Md2, StringComparison.OrdinalIgnoreCase); }

    // obok instalatora: dotychczasowa "Gra" albo nowy folder "Gothic Ultimate"
    public static string Domyslny() { var gra = Path.Combine(Paczka.Folder, "Gra"); if (Ma(gra, Znak)) return gra; for (int i = 1; ; i++) { var p = Path.Combine(Paczka.Folder, "Gothic Ultimate" + (i > 1 ? " " + i : "")); if (!Path.Exists(p) || Ma(p, Znak) || Directory.Exists(p) && !Directory.EnumerateFileSystemEntries(p).Any()) return p; } }
    public static string Znajdz(int cz) {
        var k = new List<string>(); void Dodaj(string baza) { if (baza != null) foreach (var n in cz == 1 ? new[] { "Gothic", "Gothic 1", "Gothic I" } : ["Gothic II", "Gothic II Gold", "Gothic 2 Gold", "Gothic 2"]) k.Add(Path.Combine(baza, n)); }
        for (var d = new DirectoryInfo(Paczka.Folder); d != null; d = d.Parent) Dodaj(d.FullName);
        try { var st = Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam", "InstallPath", null) as string; if (st != null) { Dodaj(Path.Combine(st, @"steamapps\common")); var v = Path.Combine(st, @"steamapps\libraryfolders.vdf"); if (File.Exists(v)) foreach (System.Text.RegularExpressions.Match m in System.Text.RegularExpressions.Regex.Matches(File.ReadAllText(v), "\"path\"\\s+\"([^\"]+)\"")) Dodaj(Path.Combine(m.Groups[1].Value.Replace(@"\\", @"\"), @"steamapps\common")); } } catch (Exception e) when (e is IOException or UnauthorizedAccessException or System.Security.SecurityException) { }
        foreach (var d in DriveInfo.GetDrives().Where(d => d.DriveType == DriveType.Fixed && d.IsReady)) { Dodaj(Path.Combine(d.Name, "GOG Games")); Dodaj(Path.Combine(d.Name, "Games")); Dodaj(Path.Combine(d.Name, "Gry")); }
        return k.FirstOrDefault(p => Directory.Exists(p) && Sprawdz(cz, p) == "") ?? "";
    }

    // z gry potrzebne sa dane i dwa pliki ustawien; programy, narzedzia i zapisy zostaja
    static IEnumerable<(Plik z, string d)> ZGry(string g, string cel) {
        foreach (var kat in new[] { "Data", "_work" }) foreach (var f in Directory.EnumerateFiles(Path.Combine(g, kat), "*", SearchOption.AllDirectories)) { var w = Path.GetRelativePath(g, f); if (!w.StartsWith(@"_work\tools\", StringComparison.OrdinalIgnoreCase)) yield return (Z(f), Path.Combine(cel, w)); }
        foreach (var n in new[] { "Gothic.ini", "SystemPack.ini" }) if (Ma(g, @"system\" + n)) yield return (Z(Path.Combine(g, "system", n)), Path.Combine(cel, "system", n));
    }
    static Plik Z(string f) { var i = new FileInfo(f); return new(f, i.Length, i.LastWriteTimeUtc, 0, 0, false, null, f); }
    static IEnumerable<(Plik z, string d)> ZPaczki(string cel) => Paczka.Spis().Select(p => (p, Path.Combine(cel, p.Nazwa)));
    // silnik i model AI. model: null = wszystko, co jest (instalacja bez okna), "" = gra bez lokalnej AI. Tego, co juz jest w Windows, nie dubluje
    const string Silnik = @"ai\ollama\"; static List<(string plik, List<Plik> spis)> dodatki; static List<(string plik, List<Plik> spis)> Dodatki => dodatki ??= Paczka.Dodatki();
    static List<Plik> Model(string id) => Dodatki.FirstOrDefault(x => x.spis != null && x.spis.Any(p => p.Nazwa.Equals(Path.Combine(Silnik, "modele", Ollama.Manifest(id)), StringComparison.OrdinalIgnoreCase))).spis;
    static IEnumerable<(Plik z, string d)> Ai(string cel, string model, List<string> uwagi) {
        if (model == "" || model != null && Ollama.NaKomputerze(model)) yield break; foreach (var x in Dodatki.Where(x => x.spis == null)) uwagi.Add($"Plik „{x.plik}” jest uszkodzony albo niepełny. Skopiuj go jeszcze raz.");
        var w = Paczka.Spis().Where(p => p.Nazwa.StartsWith(Silnik)); if (model == null) w = w.Concat(Dodatki.Where(x => x.spis != null).SelectMany(x => x.spis)); else if (Model(model) is { } m) w = w.Concat(m); else if (Ollama.Systemowa) yield break; foreach (var p in w.DistinctBy(p => p.Nazwa)) yield return (p, Path.Combine(cel, p.Nazwa));
    }
    public static (bool jest, string opis) StanModelu(string id) => Ollama.NaKomputerze(id) ? (true, "Model jest już na tym komputerze.") : Model(id) is { } m ? (true, $"Model leży obok instalatora ({m.Sum(p => p.Dlugosc) / 1e9:0.0} GB). Zainstaluje się razem z grą, bez internetu.") : (false, "Obok instalatora nie ma pliku z tym modelem. Pobierz go przyciskiem poniżej, teraz albo później w launcherze.");

    public static string SprawdzCel(string cel, params string[] gry) {
        if (!Paczka.Jest) return "Instalator nie ma w sobie plików gry. " + Paczka.Zly; if (string.IsNullOrWhiteSpace(cel) || !Path.IsPathFullyQualified(cel)) return "Wskaż folder, w którym ma powstać gra."; var c = Path.GetFullPath(cel).TrimEnd('\\') + "\\";
        foreach (var g in gry) { var k = Korzen(g).TrimEnd('\\') + "\\"; if (c.StartsWith(k, StringComparison.OrdinalIgnoreCase) || k.StartsWith(c, StringComparison.OrdinalIgnoreCase)) return "Wybierz inny folder niż oryginalna gra. Oryginały mają zostać nietknięte."; }
        if (File.Exists(cel)) return "To jest plik, a nie folder.";
        if (Directory.Exists(cel) && Directory.EnumerateFileSystemEntries(cel).Any() && !File.Exists(Path.Combine(cel, Znak))) return "Ten folder nie jest pusty. Wybierz pusty albo wcześniejszą instalację Gothic Ultimate."; return "";
    }

    public const string Launcher = "Gothic Ultimate Launcher.exe";
    // zwraca uwagi dla gracza; ponowna instalacja w tym samym miejscu odswieza pliki, a zapisy i ustawienia zostawia
    public static List<string> Zrob(string g1, string g2, string cel, string stara, string model, Action<int, string> postep, CancellationToken ct) {
        g1 = Korzen(g1); g2 = Korzen(g2); cel = Path.GetFullPath(cel); var uwagi = new List<string>(); Directory.CreateDirectory(cel); File.WriteAllText(Path.Combine(cel, Znak), "Folder gry Gothic Ultimate. Po tym pliku instalator poznaje wczesniejsza instalacje.\r\n");
        var dane = Path.Combine(cel, "dane"); var praca = ZGry(g1, Path.Combine(dane, "czesc1")).Concat(ZGry(g2, Path.Combine(dane, "czesc2"))).Concat(ZPaczki(cel).Where(x => !x.z.Nazwa.StartsWith(Silnik))).Concat(Ai(cel, model, uwagi)).ToList();
        long wszystko = praca.Sum(x => x.z.Dlugosc), zrobione = 0; var dysk = new DriveInfo(Path.GetPathRoot(cel)); long juz = praca.Sum(x => File.Exists(x.d) ? new FileInfo(x.d).Length : 0); if (dysk.AvailableFreeSpace < wszystko - juz + 300_000_000) throw new Exception($"za mało miejsca na dysku {dysk.Name} Potrzeba {(wszystko - juz) / 1e9:0.0} GB.");
        foreach (var (z, d) in praca) {
            ct.ThrowIfCancellationRequested(); var fd = new FileInfo(d); postep((int)(90 * zrobione / wszystko), Path.GetRelativePath(cel, d)); zrobione += z.Dlugosc;
            if (fd.Exists && (fd.Length == z.Dlugosc && fd.LastWriteTimeUtc == z.Czas || d.EndsWith(@"ai\config.json", StringComparison.OrdinalIgnoreCase))) continue;
            Directory.CreateDirectory(fd.DirectoryName); if (fd.Exists && fd.IsReadOnly) fd.IsReadOnly = false; Paczka.Wypakuj(z, d, ct); File.SetAttributes(d, FileAttributes.Normal); File.SetLastWriteTimeUtc(d, z.Czas);
        }
        foreach (var p in ZPaczki(cel).Where(x => Path.GetFileName(x.d) == "glosy.pak")) UsunSpakowane(p.d);
        // klawisze i ustawienia: z wczesniejszej wersji, a bez niej sterowanie z czesci 2 dla obu czesci
        var ini = Path.Combine(cel, "Gothic.ini"); if (!File.Exists(ini) && !string.IsNullOrWhiteSpace(stara) && Ma(stara, "Gothic.ini")) File.Copy(Path.Combine(stara, "Gothic.ini"), ini); if (!File.Exists(ini)) { var w = new List<string> { "[INTERNAL]", "soundProviderIndex=1", "" }; var z = Path.Combine(g2, @"system\Gothic.ini"); if (File.Exists(z)) { bool k = false; foreach (var l in File.ReadLines(z, Encoding.Latin1)) { if (l.StartsWith('[')) k = l.Trim().Equals("[KEYS]", StringComparison.OrdinalIgnoreCase); if (k) w.Add(l); } } File.WriteAllLines(ini, w, Encoding.Latin1); }

        // przedmioty jednej czesci w drugiej i runa na przelecz: powstaja z kopii gracza
        postep(92, "przedmioty z obu części i runa"); string d1 = Path.Combine(dane, "czesc1"), d2 = Path.Combine(dane, "czesc2"), w1 = Path.Combine(dane, @"czesc1_dodatki\_work"), w2 = Path.Combine(dane, @"czesc2_dodatki\_work"); Directory.CreateDirectory(w1); Directory.CreateDirectory(w2);
        string narz = Path.Combine(cel, @"narzedzia\przedmioty"), s1 = Path.Combine(w1, "SAGA1.DAT"), s2 = Path.Combine(w2, "SAGA2.DAT"), nowy = Path.Combine(w1, "SAGA1.nowy"); File.Delete(s1); File.Delete(s2); bool bylBlad = false;
        void Blad(string b, string uwaga) { if (bylBlad) File.AppendAllText(Path.Combine(cel, "instalacja_blad.txt"), "\r\n" + b); else File.WriteAllText(Path.Combine(cel, "instalacja_blad.txt"), b); bylBlad = true; uwagi.Add(uwaga); }
        string Narzedzie(string wynik, params string[] a) { var b = Uruchom(Path.Combine(narz, "przedmioty.exe"), a, ct); if (b != "") File.Delete(wynik); return b; }
        var blad = Narzedzie(s1, "-runa", Path.Combine(d1, Skrypty), s1); if (blad != "") Blad(blad, "Nie udało się dodać runy na przełęcz (inna wersja części 1?).");
        // rzeczy z Khorinis dochodza do skryptow z runa; gdy sie nie uda, zostaje wersja z sama runa
        else { postep(94, "przedmioty z Khorinis"); blad = Narzedzie(nowy, "-wstecz", Path.Combine(d2, Skrypty), s1, nowy, Path.Combine(narz, "lista2.txt"), d2, d1, Path.Combine(w1, "pliki")); if (blad == "") File.Move(nowy, s1, true); else Blad(blad, "Nie udało się przenieść przedmiotów z Khorinis do części 1 (inna wersja gry?)."); }
        postep(96, "przedmioty z Kolonii"); blad = Narzedzie(s2, Path.Combine(d1, Skrypty), Path.Combine(d2, Skrypty), s2, Path.Combine(narz, "lista.txt"), d1, d2, Path.Combine(w2, "pliki")); if (blad != "") Blad(blad, "Nie udało się przenieść przedmiotów z Kolonii do części 2 (inna wersja gry?).");
        // alchemia: na samym koncu, za przeniesionymi przedmiotami; gdy sie nie uda, zostaja skrypty bez niej
        postep(97, "alchemia"); foreach (var s in new[] { s1, s2 }) { if (!File.Exists(s)) continue; blad = Narzedzie(s + ".nowy", "-alchemia", s, s + ".nowy"); if (blad == "") File.Move(s + ".nowy", s, true); else { Blad(blad, "Nie udało się dodać nowej alchemii do części " + (s == s1 ? "1." : "2.")); } }
        if (!string.IsNullOrWhiteSpace(stara)) { postep(98, "zapisy"); int n = Zapisy(stara, cel); uwagi.Add(n > 0 ? $"Przeniesione zapisy gry: {n}." : "W folderze wcześniejszej wersji nie było nowych zapisów."); } try { File.Delete(Path.Combine(cel, "Gothic Ultimate.exe")); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { uwagi.Add("Stary plik „Gothic Ultimate.exe” jest w użyciu. Możesz go potem skasować."); } // launcher pod dawna nazwa
        postep(100, "gotowe"); return uwagi;
    }
    // starsza wersja miala kazde nagranie osobno; te same sa juz w paczce, zostaja tylko nagrane pozniej przez gracza (inny rozmiar)
    static void UsunSpakowane(string pak) {
        var k = Path.Combine(Path.GetDirectoryName(pak), "glosy"); if (!Directory.Exists(k)) return; using var r = new BinaryReader(File.OpenRead(pak)); if (Encoding.ASCII.GetString(r.ReadBytes(7)) != "GSPAK1\n") return; r.ReadByte(); uint n = r.ReadUInt32(); r.ReadUInt32(); var w = new Dictionary<string, uint>(StringComparer.OrdinalIgnoreCase);
        while (n-- > 0) { var x = Encoding.UTF8.GetString(r.ReadBytes(r.ReadByte())); r.ReadUInt32(); w[x] = r.ReadUInt32(); } foreach (var f in new DirectoryInfo(k).GetFiles("*.wav")) if (w.TryGetValue(Path.GetFileNameWithoutExtension(f.Name), out var s) && s == f.Length) f.Delete();
    }
    static string Uruchom(string exe, string[] a, CancellationToken ct) {
        try { using var p = Process.Start(new ProcessStartInfo(exe, a) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true }); var o = p.StandardOutput.ReadToEndAsync(ct); var e = p.StandardError.ReadToEndAsync(ct); p.WaitForExit(); return p.ExitCode == 0 ? "" : o.Result + e.Result + " kod " + p.ExitCode; } catch (Exception e) when (e is System.ComponentModel.Win32Exception or InvalidOperationException) { return e.Message; }
    }
    // zapisy z GothicSaga razem z pamiecia postaci; istniejacych nie nadpisuje
    static int Zapisy(string z, string cel) {
        int n = 0; foreach (var f in Directory.GetFiles(z, "save_slot_*.sav")) { var s = Path.GetFileNameWithoutExtension(f); if (File.Exists(Path.Combine(cel, s + ".sav"))) continue; n++; foreach (var p in new[] { s + ".sav", s + ".ai.txt", @"ai\pamiec\" + s + ".json" }) Jeden(p); var k = Path.Combine(z, @"ai\pamiec", s); if (Directory.Exists(k)) foreach (var x in Directory.GetFiles(k)) Jeden(Path.GetRelativePath(z, x)); } return n;
        void Jeden(string p) { var a = Path.Combine(z, p); if (!File.Exists(a)) return; var b = Path.Combine(cel, p); Directory.CreateDirectory(Path.GetDirectoryName(b)); File.Copy(a, b, true); }
    }
}
