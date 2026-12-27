// Klucz API Claude: zaszyfrowany przez Windows (DPAPI), czytelny tylko dla tego konta Windows na tym komputerze. Wspolny plik mostu i launchera.
using System.ComponentModel; using System.Runtime.InteropServices; using System.Text;

static class Klucz {
    [StructLayout(LayoutKind.Sequential)] struct Blob { public int n; public IntPtr p; }
    [DllImport("crypt32.dll", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool CryptProtectData(ref Blob i, string opis, IntPtr e, IntPtr r, IntPtr s, int f, out Blob o);
    [DllImport("crypt32.dll", SetLastError = true, CharSet = CharSet.Unicode)] static extern bool CryptUnprotectData(ref Blob i, IntPtr opis, IntPtr e, IntPtr r, IntPtr s, int f, out Blob o);
    [DllImport("kernel32.dll")] static extern IntPtr LocalFree(IntPtr p);
    const int BezOkien = 1;

    static byte[] Zmien(byte[] b, bool szyfruj) {
        var h = GCHandle.Alloc(b, GCHandleType.Pinned);
        try {
            var i = new Blob { n = b.Length, p = h.AddrOfPinnedObject() }; Blob o;
            if (!(szyfruj ? CryptProtectData(ref i, "GothicSaga", 0, 0, 0, BezOkien, out o) : CryptUnprotectData(ref i, 0, 0, 0, 0, BezOkien, out o))) throw new Win32Exception(Marshal.GetLastWin32Error());
            var w = new byte[o.n]; Marshal.Copy(o.p, w, 0, o.n); LocalFree(o.p); return w;
        } finally { h.Free(); }
    }
    public static string Plik(string ai) => Path.Combine(ai, "claude.klucz");
    public static void Zapisz(string ai, string k) => File.WriteAllBytes(Plik(ai), Zmien(Encoding.UTF8.GetBytes(k.Trim()), true));
    // null = nie ma klucza albo zapisano go na innym koncie
    public static string Wczytaj(string ai) { try { return File.Exists(Plik(ai)) ? Encoding.UTF8.GetString(Zmien(File.ReadAllBytes(Plik(ai)), false)) : null; } catch (Win32Exception) { return null; } }
}
