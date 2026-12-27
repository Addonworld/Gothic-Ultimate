// "Cos nie dziala?": logi i ustawienia w jednym ZIP w folderze gry, za kazdym razem ten sam plik. Bez hasla, adresow IP, klucza API i nazwy konta Windows. Nic nie jest wysylane
using System.Diagnostics; using System.IO.Compression; using System.Runtime.InteropServices; using System.Text; using System.Text.RegularExpressions;

static class Zgloszenie {
    static readonly string[] Pliki = ["log.txt", "crash.log", "ai/most.log", "ai/narzedzie.log", "ai/config.json", "Gothic.ini"]; const int Limit = 5 << 20;
    public static void Pokaz(Form f, string gra) {
        try {
            var zip = Zbierz(gra); Process.Start("explorer.exe", $"/select,\"{zip}\"");
            MessageBox.Show(f, $"W folderze gry jest plik {Path.GetFileName(zip)}. Wyślij go osobie, która pomaga Ci z grą, i opisz, co się stało.\n\nW środku są logi gry i AI oraz ustawienia. W logu AI mogą być Twoje rozmowy z postaciami. Hasła, adresy IP i klucz API są pominięte. Launcher sam nic nie wysyła.", f.Text);
        } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { MessageBox.Show(f, "Nie udało się zebrać logów: " + e.Message, f.Text); }
    }
    public static string Zbierz(string gra) {
        var haslo = new Ini(Path.Combine(gra, "Gothic.ini"))["MULTI", "haslo"]; var zip = Path.Combine(gra, "Gothic Ultimate logi.zip");
        using var plik = File.Create(zip); using var z = new ZipArchive(plik, ZipArchiveMode.Create); void Dodaj(string n, byte[] b) { using var s = z.CreateEntry(n, CompressionLevel.Optimal).Open(); s.Write(b); }
        var info = new StringBuilder($"Zebrano: {DateTime.Now:yyyy-MM-dd HH:mm}\r\nSystem: {RuntimeInformation.OSDescription}\r\nProcesor: {Environment.ProcessorCount} wątków\r\nPamięć: {GC.GetGCMemoryInfo().TotalAvailableMemoryBytes / 1073741824.0:0} GB\r\n\r\n");
        foreach (var n in new[] { "GothicSaga.exe", "GothicSagaMulti.exe", "Tempest.dll", "Gothic Ultimate Launcher.exe", "ai/SagaMost.dll" }.Concat(Pliki)) { var p = new FileInfo(Path.Combine(gra, n)); info.Append(p.Exists ? $"{n}: {p.Length} B, {p.LastWriteTime:yyyy-MM-dd HH:mm}\r\n" : $"{n}: brak\r\n"); }
        Dodaj("informacje.txt", Encoding.UTF8.GetBytes(info.ToString())); foreach (var n in Pliki) if (File.Exists(Path.Combine(gra, n))) Dodaj(n, Czytaj(Path.Combine(gra, n), haslo)); return zip;
    }
    // Latin1 zachowuje kazdy bajt, wiec polskie litery przechodza bez zmian. Gra moze miec log otwarty
    static byte[] Czytaj(string p, string haslo) {
        using var f = new FileStream(p, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete); if (f.Length > Limit) f.Seek(-Limit, SeekOrigin.End); using var m = new MemoryStream(); f.CopyTo(m); var t = Encoding.Latin1.GetString(m.ToArray());
        t = Regex.Replace(t, @"(?im)^(\s*(?:haslo|adres)\s*=)[^\r\n]*", "$1(pominiete)"); t = Regex.Replace(t, @"sk-ant-[\w-]+", "(klucz)"); t = Regex.Replace(t, @"\b(?!127\.0\.0\.1\b)\d{1,3}(\.\d{1,3}){3}\b", "(adres IP)"); if (haslo?.Length > 2) t = t.Replace(haslo, "(haslo)");
        var dom = Encoding.Latin1.GetString(Encoding.UTF8.GetBytes(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile))); foreach (var d in new[] { dom, dom.Replace(@"\", @"\\"), dom.Replace('\\', '/') }) t = t.Replace(d, "(konto)", StringComparison.OrdinalIgnoreCase); return Encoding.Latin1.GetBytes(t);
    }
}
