// Lokalna AI: silnik i model z folderu gry (ai\ollama, z instalatora) albo z komputera, a gdy ich brak, pobranie na zyczenie
using System.Diagnostics; using System.Net.Http.Json; using System.Text.Json.Nodes;

static class Ollama {
    const string Adres = "http://127.0.0.1:11434";
    // folder gry; null w instalatorze przed instalacja. Wybor silnika musi byc taki sam jak InitModel w sagamost/Most.cs
    public static string Gra; static string Wlasna => Gra == null ? null : Path.Combine(Gra, @"ai\ollama\ollama.exe"); static string WlasneModele => Path.Combine(Gra, @"ai\ollama\modele"); const string WlasnyAdres = "127.0.0.1:11439";
    public static string Manifest(string id) => Path.Combine("manifests", "registry.ollama.ai", id.Replace('/', '\\').Replace(':', '\\'));
    static bool WGrze(string id) => File.Exists(Wlasna) && File.Exists(Path.Combine(WlasneModele, Manifest(id)));
    static string Systemowe => Environment.GetEnvironmentVariable("OLLAMA_MODELS") is { Length: > 0 } m ? m : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".ollama", "models");
    public static bool Systemowa => File.Exists(Exe);
    public static bool NaKomputerze(string id) => File.Exists(Exe) && File.Exists(Path.Combine(Systemowe, Manifest(id)));
    public static readonly (string id, string opis, double gb)[] Modele = [
        ("SpeakLeash/bielik-11b-v3.0-instruct:Q4_K_M", "Bielik 11B: najlepszy, ok. 9 GB pamięci karty", 6.7),
        ("SpeakLeash/bielik-minitron-7B-v3.0-instruct:Q4_K_M", "Bielik Minitron 7B: lżejszy, ok. 6 GB pamięci karty", 4.5)];
    static readonly HttpClient http = new() { Timeout = Timeout.InfiniteTimeSpan };
    static readonly bool Bez = Environment.GetEnvironmentVariable("SAGA_BEZ_OLLAMY") == "1"; // proba: udaje komputer bez programu Ollama
    static string Exe => Bez ? null : Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Programs\Ollama\ollama.exe");
    public static async Task<bool> Jest() => File.Exists(Wlasna) || File.Exists(Exe) || await Dziala();
    public const double SetupGB = 2.1; const string Setup = "https://ollama.com/download/OllamaSetup.exe";
    static async Task<bool> Dziala() { if (Bez) return false; try { using var c = new CancellationTokenSource(1500); return (await http.GetAsync(Adres + "/api/version", c.Token)).IsSuccessStatusCode; } catch (Exception e) when (e is HttpRequestException or OperationCanceledException) { return false; } }
    static async Task Uruchom() {
        if (await Dziala()) return; if (!File.Exists(Exe)) throw new Exception("brak programu Ollama");
        Process.Start(new ProcessStartInfo(Exe, "serve") { CreateNoWindow = true, UseShellExecute = false }); for (int i = 0; i < 40; i++) { if (await Dziala()) return; await Task.Delay(500); } throw new Exception("Ollama nie wstała");
    }
    public static async Task<bool> MaModel(string id) { if (WGrze(id)) return true; if (!File.Exists(Exe) && !await Dziala()) return false; await Uruchom(); var m = JsonNode.Parse(await http.GetStringAsync(Adres + "/api/tags"))["models"]?.AsArray(); return m != null && m.Any(x => string.Equals((string)x["name"], id, StringComparison.OrdinalIgnoreCase)); }
    // instaluje sie na koncie uzytkownika
    public static Task Zainstaluj(Action<string> stan, CancellationToken ct) => Pobieranie.Zainstaluj(Setup, "program Ollama", "CN=Ollama Inc.", "/SILENT /SUPPRESSMSGBOXES /NORESTART", false, "Instaluję program Ollama. To potrwa chwilę...", kod => kod == 0 && File.Exists(Exe), stan, ct);
    public static async Task Pobierz(string id, Action<string> stan, CancellationToken ct) {
        // bez programu Ollama w Windows model pobiera silnik z gry, do jej folderu
        Process moja = null; var gdzie = Adres; if (File.Exists(Wlasna) && !File.Exists(Exe) && !await Dziala()) { var s = new ProcessStartInfo(Wlasna, "serve") { CreateNoWindow = true, UseShellExecute = false }; s.Environment["OLLAMA_HOST"] = WlasnyAdres; s.Environment["OLLAMA_MODELS"] = WlasneModele; moja = Process.Start(s); gdzie = "http://" + WlasnyAdres; } else await Uruchom();
        try {
        for (int i = 0; ; i++) { try { using var w = await http.GetAsync(gdzie + "/api/version", ct); break; } catch (HttpRequestException) when (i < 40) { await Task.Delay(500, ct); } }
        var kat = moja != null ? WlasneModele : Systemowe; var dysk = new DriveInfo(Path.GetPathRoot(Path.GetFullPath(kat))); double gb = Modele.First(m => m.id == id).gb; var blobs = Path.Combine(kat, "blobs"); // zaczete pobieranie ma juz swoje miejsce
        if (dysk.AvailableFreeSpace < gb * 1e9 + 3e8 && !(Directory.Exists(blobs) && Directory.EnumerateFiles(blobs, "*-partial*").Any())) throw new Exception($"za mało miejsca na dysku {dysk.Name} Potrzeba {gb:0.0} GB");
        using var z = new HttpRequestMessage(HttpMethod.Post, gdzie + "/api/pull") { Content = JsonContent.Create(new { model = id, stream = true }) };
        using var o = await http.SendAsync(z, HttpCompletionOption.ResponseHeadersRead, ct); o.EnsureSuccessStatusCode(); using var r = new StreamReader(await o.Content.ReadAsStreamAsync(ct));
        while (await r.ReadLineAsync(ct) is { } l) { if (l == "") continue; var j = JsonNode.Parse(l); if (j["error"] != null) throw new Exception((string)j["error"]); if ((long?)j["total"] is long t and > 0) { long g = (long?)j["completed"] ?? 0; stan($"Pobieram {Modele.First(m => m.id == id).opis.Split(':')[0]}: {100 * g / t}% ({g / 1e9:0.0} z {t / 1e9:0.0} GB)"); } }
        } finally { if (moja is { HasExited: false }) moja.Kill(true); }
    }
}
