// .NET dla programu AI i narzedzi. Gra ma wlasny w folderze dotnet; gdy zniknie albo sie uszkodzi, a w Windows go nie ma, pobiera go przycisk "Zainstaluj brakujace"

static class Net {
    const string Setup = "https://aka.ms/dotnet/10.0/dotnet-runtime-win-x64.exe", Wersja = "10."; public const int SetupMB = 30;
    static bool Dobry(string d) => Ma(d, @"host\fxr", "hostfxr.dll") && Ma(d, @"shared\Microsoft.NETCore.App", "System.Private.CoreLib.dll");
    static bool Ma(string d, string pod, string plik) { var k = Path.Combine(d, pod); return Directory.Exists(k) && Directory.GetDirectories(k, Wersja + "*").Any(w => File.Exists(Path.Combine(w, plik))); }
    static string Systemowy => Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), "dotnet");
    // programy gry szukaja najpierw w jej folderze i gdy cos tam jest, innego juz nie sprawdzaja; null = gra jeszcze nie zainstalowana
    static bool Zajety(string gra) => Directory.Exists(Path.Combine(gra, @"dotnet\host\fxr"));
    public static bool Jest(string gra) => gra == null || (Zajety(gra) ? Dobry(Path.Combine(gra, "dotnet")) : Dobry(Systemowy));
    public static async Task Zainstaluj(string gra, Action<string> stan, CancellationToken ct) {
        if (!Dobry(Systemowy)) await Pobieranie.Zainstaluj(Setup, ".NET", "O=Microsoft Corporation", "/install /quiet /norestart", true, "Instaluję .NET. Windows zapyta o zgodę...", _ => Dobry(Systemowy), stan, ct);
        if (Zajety(gra) && !Dobry(Path.Combine(gra, "dotnet"))) { var u = Path.Combine(gra, "dotnet_uszkodzony"); for (int i = 2; Directory.Exists(u); i++) u = Path.Combine(gra, "dotnet_uszkodzony" + i); Directory.Move(Path.Combine(gra, "dotnet"), u); }
    }
}
