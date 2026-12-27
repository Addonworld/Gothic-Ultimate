// Radmin VPN: darmowa wspolna siec do gry przez internet bez ustawiania routera. Pobierany z radmin-vpn.com dopiero po kliknieciu
using System.Diagnostics; using System.Text.RegularExpressions;

static class Radmin {
    const string Strona = "https://www.radmin-vpn.com/", Zapas = "https://download.radmin-vpn.com/download/files/Radmin_VPN_2.1.4952.2.exe"; public const int SetupMB = 55;
    static string Exe => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), "Radmin VPN", "RvRvpnGui.exe");
    public static bool Jest => File.Exists(Exe);
    public static void Otworz() => Process.Start(new ProcessStartInfo(Exe) { UseShellExecute = true });
    // adres pliku zmienia sie z wersja, wiec najpierw pytamy strone; przyjmujemy tylko serwer producenta
    static async Task<string> Adres(CancellationToken ct) {
        try { using var h = new HttpClient { Timeout = TimeSpan.FromSeconds(15) }; var m = Regex.Match(await h.GetStringAsync(Strona, ct), @"https://download\.radmin-vpn\.com/download/files/Radmin_VPN_[0-9.]+\.exe"); return m.Success ? m.Value : Zapas; }
        catch (Exception e) when (e is HttpRequestException or TaskCanceledException && !ct.IsCancellationRequested) { return Zapas; }
    }
    // instalator otwiera sie w swoim oknie: licencje akceptuje gracz
    public static async Task Zainstaluj(Action<string> stan, CancellationToken ct) { stan("Szukam najnowszej wersji..."); await Pobieranie.Zainstaluj(await Adres(ct), "Radmin VPN", "CN=Famatech Corp.", "", false, "Dokończ instalację w oknie Radmin VPN.", _ => Jest, stan, ct); }
}
