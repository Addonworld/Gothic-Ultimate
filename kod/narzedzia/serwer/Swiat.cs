// Wspolny stan stworow i graczy: odpowiednik MultiServer z gry (multiserver.cpp), ale na wiecej osob.
// Roznica: pozycje bliskich ida czesto, a dalekich rzadko. Zdarzenia (smierc, ciosy, wlasciciel stwora) ida od razu do wszystkich
using System.Globalization;

class Gracz(Polaczenie p) {
    public readonly Polaczenie P = p; public uint Id => P.Id; public bool W; public string Nick = ""; public ulong Swiat, Bohater; public float X, Y, Z; public bool MaPoz; public byte[] Chowance;
    public readonly Dictionary<uint, long> Wyslany = [], WyslaneChow = []; public readonly HashSet<uint> CzekaChow = []; public readonly Dictionary<ulong, long> WyslanyStwor = []; public readonly HashSet<ulong> CzekaStwor = []; public readonly Dictionary<uint, int> Co = [];
    public bool Zapchany => P.Zaleglosc > 256 << 10; // wolne lacze: pozycje poczekaja, zdarzenia nie
}
class Stwor { public ulong Swiat; public long Martwy; public uint Wlasciciel; public byte[] Stan = []; public float X, Y, Z; }

class Swiat {
    public const uint Protokol = 4; const int NajwStworow = 100000; const float Blisko = 5000, Dalej = 12000;
    readonly string haslo, plik; readonly int najw; readonly long odrodzenie; readonly Lupy lupy;
    public readonly Dictionary<uint, Gracz> Gracze = []; readonly Dictionary<ulong, Stwor> stwory = []; bool zmiany; long zapisane, sprawdzone, kolejnosc, zalegle; readonly Dictionary<System.Net.IPAddress, (int ile, long do_)> zleHasla = [];
    public int Obecni => Gracze.Values.Count(g => g.W); public int Stworow => stwory.Count; public int Martwych => stwory.Values.Count(s => s.Martwy != 0);
    static long Unix => DateTimeOffset.UtcNow.ToUnixTimeSeconds(); static long Ms => Environment.TickCount64;

    public Swiat(string haslo, int najw, long odrodzenieSek, string folder) {
        this.haslo = haslo; this.najw = najw; odrodzenie = odrodzenieSek; plik = Path.Combine(folder, "multi_swiat.txt"); lupy = new(Path.Combine(folder, "multi_lupy.txt")); if (!File.Exists(plik)) return;
        foreach (var l in File.ReadLines(plik)) { var p = l.Split(' '); if (p.Length == 3 && ulong.TryParse(p[0], NumberStyles.HexNumber, null, out var k) && ulong.TryParse(p[1], NumberStyles.HexNumber, null, out var s) && long.TryParse(p[2], out var m) && stwory.Count < NajwStworow) stwory[k] = new() { Swiat = s, Martwy = m }; }
    }
    public void Zapisz() {
        if (!zmiany) return; zapisane = Unix;
        try { using (var w = new StreamWriter(plik + ".tmp") { NewLine = "\n" }) foreach (var (k, s) in stwory) w.WriteLine($"{k:x} {s.Swiat:x} {s.Martwy}"); File.Move(plik + ".tmp", plik, true); zmiany = false; } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { Dziennik.Pisz("nie moge zapisac " + plik + ": " + e.Message); }
    }

    IEnumerable<Gracz> Tu(ulong swiat, uint bez = 0) { foreach (var g in Gracze.Values) if (g.W && g.Swiat == swiat && g.Id != bez) yield return g; }
    static void Do(Gracz g, Pisz w) => g.P.Dodaj(w.Dane);
    void DoSwiata(ulong swiat, uint bez, Pisz w) { if (swiat != 0) foreach (var g in Tu(swiat, bez)) Do(g, w); }
    static Pisz Wlasnosc(ulong k, Stwor s) => new Pisz(M.Owner).U64(k).U32(s.Wlasciciel).Blob(s.Stan);
    void OglosWlasciciela(ulong k, Stwor s) { var w = Wlasnosc(k, s); foreach (var g in Tu(s.Swiat)) { Do(g, w); g.CzekaStwor.Remove(k); } }
    void Zwolnij(ulong k, Stwor s) { if (s.Wlasciciel == 0) return; s.Wlasciciel = 0; OglosWlasciciela(k, s); }
    void Opusc(Gracz g) { foreach (var (k, s) in stwory) if (s.Wlasciciel == g.Id) Zwolnij(k, s); g.Swiat = 0; g.MaPoz = false; g.Chowance = null; g.WyslanyStwor.Clear(); g.CzekaStwor.Clear(); g.Wyslany.Clear(); g.WyslaneChow.Clear(); g.CzekaChow.Clear(); g.Co.Clear(); foreach (var o in Gracze.Values) { o.Wyslany.Remove(g.Id); o.WyslaneChow.Remove(g.Id); o.CzekaChow.Remove(g.Id); o.Co.Remove(g.Id); } }

    public void Nowy(Polaczenie p) => Gracze[p.Id] = new(p);
    public void Koniec(Polaczenie p) { if (!Gracze.Remove(p.Id, out var g)) return; Opusc(g); if (!g.W) return; g.W = false; var w = new Pisz(M.Left).U32(g.Id); foreach (var o in Gracze.Values) if (o.W) Do(o, w); Dziennik.Pisz($"wychodzi {g.Nick} (nr {g.Id}, {p.Powod}), graczy: {Obecni}"); }

    static string Nick(string s) { s = string.Concat(s.Where(c => c is >= ' ' and <= '~').Take(20)).TrimEnd(); return s == "" ? "Gracz" : s; }
    void Wejscie(Gracz g, byte[] d) {
        var r = new Czytaj(d.AsSpan(1)); uint pr = r.U32(); string nick = r.Str(), h = r.Str(); string blad = null; var ip = g.P.Ip; zleHasla.TryGetValue(ip, out var zle); if (zle.do_ < Ms) zle = default;
        if ((M)d[0] != M.Hello || !r.Ok || pr != Protokol) blad = "Serwer ma inną wersję gry"; else if (zle.ile >= 10) blad = "Za dużo prób, spróbuj za minutę"; else if (!System.Security.Cryptography.CryptographicOperations.FixedTimeEquals(System.Text.Encoding.Latin1.GetBytes(h), System.Text.Encoding.Latin1.GetBytes(haslo))) { blad = "Złe hasło"; zleHasla[ip] = (zle.ile + 1, Ms + 60000); } else if (Obecni >= najw) blad = "Brak wolnych miejsc";
        if (blad != null) { Do(g, new Pisz(M.Refuse).Utf8(blad)); g.P.Wyrzuc("odmowa: " + blad); Dziennik.Pisz($"odmowa dla {Nick(nick)}: {blad}"); return; }
        g.Nick = Nick(nick); g.W = true; g.P.Zaufany = true; Do(g, new Pisz(M.Welcome).U32(g.Id).I32((int)odrodzenie));
        var j = new Pisz(M.Joined).U32(g.Id).Str(g.Nick); foreach (var o in Gracze.Values) if (o.W && o != g) { Do(o, j); Do(g, new Pisz(M.Joined).U32(o.Id).Str(o.Nick)); } Dziennik.Pisz($"wchodzi {g.Nick} (nr {g.Id}), graczy: {Obecni} z {najw}");
    }

    // spis stworow gracza: nowe dopisuje, a przy znanych poprawia, kto zyje
    void Spis(Gracz g, ref Czytaj r) {
        if (g.Swiat == 0) return; var martwe = new Pisz(M.MonsterDead).U8(1); var zywe = new Pisz(M.MonsterAlive);
        while (!r.Koniec) {
            ulong k = r.U64(); bool m = r.U8() != 0; if (!r.Ok) break;
            if (!stwory.TryGetValue(k, out var s)) { if (stwory.Count >= NajwStworow) break; stwory[k] = new() { Swiat = g.Swiat, Martwy = m ? Unix : 0 }; zmiany = true; continue; }
            if (s.Swiat != g.Swiat) continue; if (s.Martwy != 0 && !m) martwe.U64(k); if (s.Martwy == 0 && m) zywe.U64(k); if (s.Martwy == 0 && s.Wlasciciel != 0) Do(g, Wlasnosc(k, s));
        }
        if (martwe.N > 2) Do(g, martwe); if (zywe.N > 1) Do(g, zywe);
    }

    static float Odl(Gracz a, float x, float y, float z) { float dx = a.X - x, dy = a.Y - y, dz = a.Z - z; return MathF.Sqrt(dx * dx + dy * dy + dz * dz); }
    static int CoIle(float o) => o < Blisko ? 80 : o < Dalej ? 250 : 1000;
    // co ile ms gracz dostaje kazdego innego: osmiu najblizszych na biezaco, reszta zaleznie od odleglosci
    void Kolejnosc() {
        foreach (var grupa in Gracze.Values.Where(g => g.W && g.MaPoz).GroupBy(g => g.Swiat)) {
            var l = grupa.ToArray(); foreach (var g in l) { int i = 0; foreach (var (o, id) in l.Where(o => o != g).Select(o => (Odl(g, o.X, o.Y, o.Z), o.Id)).OrderBy(x => x.Item1)) g.Co[id] = o < Blisko && i++ < 8 ? 0 : CoIle(o); }
        }
    }

    public void Wiadomosc(Polaczenie p, byte[] d) {
        if (!Gracze.TryGetValue(p.Id, out var g) || d.Length == 0) return; if (!g.W) { Wejscie(g, d); return; }
        var r = new Czytaj(d.AsSpan(1));
        switch ((M)d[0]) {
            case M.EnterWorld: { Opusc(g); var s = r.U64(); g.Swiat = r.Ok ? s : 0; var w = new Pisz(M.Player).U32(g.Id).U64(g.Swiat).Blob(default); foreach (var o in Gracze.Values) if (o.W && o != g) Do(o, w); Spis(g, ref r); break; }
            case M.Census: Spis(g, ref r); break;
            case M.Me: {
                if (g.Swiat == 0 || d.Length > 2048) break; float x = r.F32(), y = r.F32(), z = r.F32(); if (!r.Ok) break; if (!g.MaPoz) kolejnosc = 0; (g.X, g.Y, g.Z, g.MaPoz) = (x, y, z, true);
                Pisz w = null; long t = Ms; foreach (var o in Tu(g.Swiat, g.Id)) { if (o.Zapchany || t - o.Wyslany.GetValueOrDefault(g.Id, -100000) < o.Co.GetValueOrDefault(g.Id)) continue; o.Wyslany[g.Id] = t; Do(o, w ??= new Pisz(M.Player).U32(g.Id).U64(g.Swiat).Blob(d.AsSpan(1))); } break;
            }
            case M.Monsters: {
                var nowe = new List<ulong>(); while (!r.Koniec) { var k = r.U64(); var b = r.Blob(); if (!r.Ok || b.Length > 1024) break; if (!stwory.TryGetValue(k, out var s) || s.Wlasciciel != g.Id || s.Martwy != 0) continue; s.Stan = b.ToArray(); var c = new Czytaj(b); (s.X, s.Y, s.Z) = (c.F32(), c.F32(), c.F32()); nowe.Add(k); }
                if (g.Swiat != 0 && nowe.Count > 0) foreach (var o in Tu(g.Swiat, g.Id)) foreach (var k in nowe) o.CzekaStwor.Add(k); break;
            }
            case M.Claim: while (!r.Koniec) { var k = r.U64(); if (!r.Ok || g.Swiat == 0 || !stwory.TryGetValue(k, out var s) || s.Swiat != g.Swiat || s.Martwy != 0) continue; if (s.Wlasciciel == 0) { s.Wlasciciel = g.Id; OglosWlasciciela(k, s); } else Do(g, Wlasnosc(k, s)); } break;
            case M.Release: while (!r.Koniec) { var k = r.U64(); if (r.Ok && stwory.TryGetValue(k, out var s) && s.Wlasciciel == g.Id) Zwolnij(k, s); } break;
            case M.Dead: { var k = r.U64(); if (!r.Ok || g.Swiat == 0 || !stwory.TryGetValue(k, out var s) || s.Swiat != g.Swiat || s.Martwy != 0 || s.Wlasciciel != 0 && s.Wlasciciel != g.Id) break; s.Wlasciciel = 0; s.Martwy = Unix; s.Stan = []; zmiany = true; foreach (var o in Gracze.Values) o.CzekaStwor.Remove(k); DoSwiata(g.Swiat, g.Id, new Pisz(M.MonsterDead).U8(0).U64(k)); break; }
            case M.Hurt: { var k = r.U64(); int v = r.I32(); if (!r.Ok || v <= 0 || !stwory.TryGetValue(k, out var s) || s.Swiat != g.Swiat || s.Wlasciciel == 0 || s.Martwy != 0) break; if (Gracze.TryGetValue(s.Wlasciciel, out var o)) Do(o, new Pisz(M.MonsterHurt).U32(g.Id).U64(k).I32(Math.Min(v, 100000))); break; }
            case M.HurtPlayer: { var kto = r.U32(); var k = r.U64(); bool moj = k == 0 ? kto != g.Id && g.Swiat != 0 : stwory.TryGetValue(k, out var s) && s.Wlasciciel == g.Id; if (!r.Ok || !moj || !Gracze.TryGetValue(kto, out var o) || !o.W || o.Swiat != g.Swiat) break; Do(o, new Pisz(M.YouHurt).U32(g.Id).U64(k)); break; }
            case M.Shot: { if (g.Swiat == 0 || d.Length > 1024) break; var k = r.U64(); if (k != 0 && !(stwory.TryGetValue(k, out var s) && s.Wlasciciel == g.Id)) break; var cel = r.U32(); var w = new Pisz(M.ShotBy).U32(g.Id).Bajty(d.AsSpan(1)); foreach (var o in Tu(g.Swiat, g.Id)) if (o.Id == cel || !o.MaPoz || !g.MaPoz || Odl(o, g.X, g.Y, g.Z) < Dalej) Do(o, w); break; }
            case M.Pets: { if (g.Swiat == 0 || d.Length > 8192) break; g.Chowance = d; foreach (var o in Tu(g.Swiat, g.Id)) { o.CzekaChow.Add(g.Id); WyslijChowance(o, g.Id); } break; }
            case M.ToPlayer: { var kto = r.U32(); if (!r.Ok || d.Length > 8192 || kto == g.Id || !Gracze.TryGetValue(kto, out var o) || !o.W) break; Do(o, new Pisz(M.FromPlayer).U32(g.Id).Bajty(d.AsSpan(5))); break; }
            case M.Hero: { var b = r.U64(); g.Bohater = r.Ok ? b : 0; if (g.Bohater != 0) foreach (var l in lupy.Lista) if (l.Ofiara == g.Bohater || l.Zbojca == g.Bohater) Do(g, l.Zapisz(new Pisz(M.LootNews).U8(0))); break; }
            case M.Loot: { var l = Lup.Czytaj(ref r); if (l == null || g.Bohater == 0 || l.Ofiara != g.Bohater && l.Zbojca != g.Bohater) break; var w = l.Zapisz(new Pisz(M.LootNews).U8(lupy.Dodaj(l) ? 1 : 0)); foreach (var o in Gracze.Values) if (o.W && o != g && (o.Bohater == l.Ofiara || o.Bohater == l.Zbojca)) Do(o, w); break; }
        }
    }

    // stany stworow czekaja w CzekaStwor, wiec ostatni ruch zawsze dotrze. Na raz idzie najwyzej 8: najpierw bliskie i dlugo czekajace (320 na sekunde dla gracza)
    void WyslijStwory(Gracz o) {
        if (o.Zapchany) return; long t = Ms; List<(float pilne, ulong k)> l = [];
        foreach (var k in o.CzekaStwor) {
            if (!stwory.TryGetValue(k, out var s) || s.Martwy != 0 || s.Swiat != o.Swiat) { l.Add((float.MaxValue, k)); continue; }
            float q = o.MaPoz ? Odl(o, s.X, s.Y, s.Z) : Blisko, co = q < 1500 ? 70 : q < Blisko ? 90 : CoIle(q), p = (t - o.WyslanyStwor.GetValueOrDefault(k, t - 5000)) / co; if (p >= 1) l.Add((p, k));
        }
        l.Sort((a, b) => b.pilne.CompareTo(a.pilne)); Pisz w = null; int ile = 0;
        foreach (var (p, k) in l) { if (p == float.MaxValue) { o.CzekaStwor.Remove(k); continue; } if (ile++ == 8) break; o.WyslanyStwor[k] = t; o.CzekaStwor.Remove(k); (w ??= new Pisz(M.MonsterState)).U64(k).Blob(stwory[k].Stan); }
        if (w != null) Do(o, w);
    }
    void WyslijChowance(Gracz o, uint id) { if (!Gracze.TryGetValue(id, out var g) || g.Chowance == null) { o.CzekaChow.Remove(id); return; } long t = Ms; if (o.Zapchany || t - o.WyslaneChow.GetValueOrDefault(id, -100000) < Math.Max(o.Co.GetValueOrDefault(id), 80)) return; o.WyslaneChow[id] = t; o.CzekaChow.Remove(id); Do(o, new Pisz(M.PetsBy).U32(id).Bajty(g.Chowance.AsSpan(1))); }

    public void Takt() {
        long t = Ms; if (t - kolejnosc > 250) { kolejnosc = t; Kolejnosc(); }
        if (t - zalegle >= 25) { zalegle = t; foreach (var g in Gracze.Values) { if (g.CzekaStwor.Count > 0) WyslijStwory(g); if (g.CzekaChow.Count > 0) foreach (var id in g.CzekaChow.ToArray()) WyslijChowance(g, id); } }
        foreach (var g in Gracze.Values) { var p = g.P; if (t - p.OstatniZapis > 2000 && p.Zaleglosc == 0) p.Dodaj(default); if (t - p.OstatniOdczyt > 20000 || !g.W && t - p.Od > 8000) p.Zamknij("brak odpowiedzi"); else if (p.Zaleglosc > Siec.NajwZaleglosc) p.Zamknij("za wolne lacze"); p.Wyslij(); }
        long u = Unix; if (u == sprawdzone) return; sprawdzone = u; Dictionary<ulong, Pisz> wraca = null; int ile = 0;
        foreach (var (k, s) in stwory) if (s.Martwy != 0 && (u - s.Martwy >= odrodzenie || s.Martwy > u + 60)) { s.Martwy = 0; s.Stan = []; zmiany = true; ile++; if (!(wraca ??= []).TryGetValue(s.Swiat, out var w)) wraca[s.Swiat] = w = new Pisz(M.MonsterAlive); w.U64(k); }
        if (wraca != null) { foreach (var (sw, w) in wraca) DoSwiata(sw, 0, w); Dziennik.Pisz($"odrodzone stwory: {ile}"); } if (u - zapisane >= 10) Zapisz();
    }
}
