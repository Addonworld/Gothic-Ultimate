// Wspolne dla Ollamy, .NET i Radmin VPN: pobranie instalatora producenta, sprawdzenie podpisu i uruchomienie
using System.Diagnostics; using System.Net; using System.Net.Http.Headers; using System.Runtime.InteropServices; using System.Security.Cryptography.X509Certificates;

static class Pobieranie {
    static readonly HttpClient http = new() { Timeout = Timeout.InfiniteTimeSpan };

    // podpis: "CN=..." albo "O=..." z certyfikatu; gotowe(kod) mowi, czy instalacja sie udala; przerwane pobieranie rusza od tego samego miejsca
    public static async Task Zainstaluj(string adres, string nazwa, string podpis, string argumenty, bool administrator, string wTrakcie, Func<int, bool> gotowe, Action<string> stan, CancellationToken ct) {
        var p = Path.Combine(Path.GetTempPath(), "GothicUltimate", Path.GetFileName(new Uri(adres).LocalPath)); Directory.CreateDirectory(Path.GetDirectoryName(p)); await Plik(adres, p, nazwa, stan, ct);
        stan("Sprawdzam podpis..."); if (!await Task.Run(() => Podpisany(p, podpis))) { File.Delete(p); throw new Exception($"pobrany plik nie ma prawidłowego podpisu {podpis[(podpis.IndexOf('=') + 1)..].TrimEnd('.')}, więc został usunięty. Spróbuj jeszcze raz"); }
        ct.ThrowIfCancellationRequested(); stan(wTrakcie); int kod;
        try { using var s = Process.Start(new ProcessStartInfo(p, argumenty) { UseShellExecute = true, Verb = administrator ? "runas" : "" }); await s.WaitForExitAsync(CancellationToken.None); kod = s.ExitCode; } catch (System.ComponentModel.Win32Exception e) when (e.NativeErrorCode == 1223) { throw new Exception("instalacja wymaga zgody Windows"); }
        if (!gotowe(kod)) throw new Exception($"instalacja nie została dokończona (kod {kod})"); try { File.Delete(p); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
    }
    static async Task Plik(string adres, string p, string co, Action<string> stan, CancellationToken ct) {
        long od = File.Exists(p) ? new FileInfo(p).Length : 0; using var z = new HttpRequestMessage(HttpMethod.Get, adres); if (od > 0) z.Headers.Range = new RangeHeaderValue(od, null);
        using var o = await http.SendAsync(z, HttpCompletionOption.ResponseHeadersRead, ct); if (o.StatusCode == HttpStatusCode.RequestedRangeNotSatisfiable) return; o.EnsureSuccessStatusCode(); if (o.StatusCode != HttpStatusCode.PartialContent) od = 0;
        long t = od + (o.Content.Headers.ContentLength ?? 0), g = od, pokaz = 0; await using var we = await o.Content.ReadAsStreamAsync(ct); await using var wy = new FileStream(p, od > 0 ? FileMode.Append : FileMode.Create); var b = new byte[1 << 17];
        for (int n; (n = await we.ReadAsync(b, ct)) > 0; ) { await wy.WriteAsync(b.AsMemory(0, n), ct); g += n; if (Environment.TickCount64 - pokaz > 300) { pokaz = Environment.TickCount64; string R(long x) => x < 1e9 ? $"{x / 1e6:0} MB" : $"{x / 1e9:0.0} GB"; stan(t > 0 ? $"Pobieram {co}: {100 * g / t}% ({R(g)} z {R(t)})" : $"Pobieram {co}: {R(g)}"); } }
    }
    [StructLayout(LayoutKind.Sequential)] struct WPlik { public int cb; public IntPtr sciezka, uchwyt, temat; }
    [StructLayout(LayoutKind.Sequential)] struct WDane { public int cb; public IntPtr polityka, sip; public int okna, uniewaznienia, rodzaj; public IntPtr plik; public int stan; public IntPtr dane, url; public int flagi, kontekst; public IntPtr ustawienia; }
    [DllImport("wintrust.dll")] static extern int WinVerifyTrust(IntPtr okno, ref Guid akcja, ref WDane d);
    public static bool Podpisany(string p, string kto) {
        var s = Marshal.StringToCoTaskMemUni(p); var w = Marshal.AllocCoTaskMem(Marshal.SizeOf<WPlik>());
        try {
            Marshal.StructureToPtr(new WPlik { cb = Marshal.SizeOf<WPlik>(), sciezka = s }, w, false); var a = new Guid("00AAC56B-CD44-11d0-8CC2-00C04FC295EE"); var d = new WDane { cb = Marshal.SizeOf<WDane>(), okna = 2, rodzaj = 1, plik = w, stan = 1 };
            int k = WinVerifyTrust(new IntPtr(-1), ref a, ref d); d.stan = 2; WinVerifyTrust(new IntPtr(-1), ref a, ref d); if (k != 0) return false;
#pragma warning disable SYSLIB0057
            using var c = new X509Certificate2(X509Certificate.CreateFromSignedFile(p)); return c.SubjectName.EnumerateRelativeDistinguishedNames().Any(x => x.HasMultipleElements ? false : (x.GetSingleElementType().Value == "2.5.4.3" ? "CN=" : x.GetSingleElementType().Value == "2.5.4.10" ? "O=" : "?") + x.GetSingleElementValue() == kto);
#pragma warning restore SYSLIB0057
        } finally { Marshal.FreeCoTaskMem(s); Marshal.FreeCoTaskMem(w); }
    }
}
