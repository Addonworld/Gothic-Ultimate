// Sztuczni gracze dla serwera:  Proba <GothicSerwer.dll> <pusty folder>
using System.Buffers.Binary; using System.Diagnostics; using System.Net.Sockets;

class Bot {
    public TcpClient C = new(); NetworkStream s; public uint Id; public string Odmowa; public volatile bool Zamkniety; public long Bajty; public float X, Z; readonly Lock l = new();
    public Dictionary<uint, (int ile, float x)> Inni = []; public Dictionary<ulong, uint> Wl = []; public Dictionary<ulong, float> Poz = []; public HashSet<ulong> Martwe = []; public int Zywych, Chow, Strzaly, Rany, Od, Lup; public List<string> Nicki = []; public HashSet<uint> Wyszli = []; public Exception Blad;
    public Bot(int port, string nick, string haslo, uint proto = 4) { C.NoDelay = true; C.Connect("127.0.0.1", port); s = C.GetStream(); Wyslij(new Pisz(M.Hello).U32(proto).Str(nick).Str(haslo)); new Thread(Czyt) { IsBackground = true }.Start(); }
    public void Wyslij(Pisz w) { try { var b = new byte[w.N + 4]; BinaryPrimitives.WriteInt32LittleEndian(b, w.N); w.Dane.CopyTo(b.AsSpan(4)); lock (l) s.Write(b); } catch (Exception e) when (e is IOException or ObjectDisposedException) { Zamkniety = true; } }
    public void Surowe(byte[] b) { try { s.Write(b); } catch (IOException) { Zamkniety = true; } }
    public static Pisz Cialo(Pisz w, float x, float y, float z) { w.F32(x).F32(y).F32(z).F32(10).I32(100).I32(100).U8(0).U16(0).U8(2); foreach (var n in new[] { "S_RUNL", "T_RUNR_2_RUNL" }) w.Str(n).U32(123).I32(5).U8(0); return w; }
    public void Ja() { var w = Cialo(new Pisz(M.Me), X, 0, Z); w.U8(0).I32(1).Str("STT_ARMOR_M").Str("ITMW_1H_SWORD_01").Str("ITRW_BOW_SMALL_01").Str("").U64(1000 + Id).I32(50).I32(50); for (int i = 0; i < 8; i++) w.I32(20); for (int i = 0; i < 10; i++) w.U8(1); w.Str("").Str("").Str("").Str("").U8(0); Wyslij(w); }
    void Czyt() {
        try {
            var g = new byte[4];
            while (true) {
                s.ReadExactly(g); int n = BinaryPrimitives.ReadInt32LittleEndian(g); var d = new byte[n]; s.ReadExactly(d); Interlocked.Add(ref Bajty, n + 4); if (n == 0) { Wyslij0(); continue; }
                var r = new Czytaj(d.AsSpan(1));
                lock (this) switch ((M)d[0]) {
                    case M.Welcome: Id = r.U32(); break;
                    case M.Refuse: { int k = r.U8(); Odmowa = System.Text.Encoding.UTF8.GetString(d, 2, k); break; }
                    case M.Joined: r.U32(); Nicki.Add(r.Str()); break;
                    case M.Left: Wyszli.Add(r.U32()); break;
                    case M.Player: { var id = r.U32(); r.U64(); var b = r.Blob(); if (b.Length == 0) break; var c = new Czytaj(b); Inni.TryGetValue(id, out var v); Inni[id] = (v.ile + 1, c.F32()); break; }
                    case M.Owner: { var k = r.U64(); Wl[k] = r.U32(); break; }
                    case M.MonsterState: while (!r.Koniec) { var k = r.U64(); var c = new Czytaj(r.Blob()); if (r.Ok) Poz[k] = c.F32(); } break;
                    case M.MonsterDead: r.U8(); while (!r.Koniec) Martwe.Add(r.U64()); break;
                    case M.MonsterAlive: while (!r.Koniec) if (Martwe.Remove(r.U64())) Zywych++; break;
                    case M.MonsterHurt: Rany++; break; case M.ShotBy: Strzaly++; break; case M.PetsBy: Chow = d.Length; break; case M.FromPlayer: Od++; break; case M.LootNews: Lup++; break;
                }
            }
        } catch (Exception e) { Zamkniety = true; if (e is not (IOException or ObjectDisposedException)) Blad = e; }
    }
    void Wyslij0() { }
}

static class Proba {
    static int zle; static void Spr(string t, bool ok) { Console.WriteLine((ok ? "  ok    " : "  ZLE   ") + t); if (!ok) zle++; }
    static bool Czekaj(Func<bool> f, int ms = 4000) { var t = Stopwatch.StartNew(); while (t.ElapsedMilliseconds < ms) { if (f()) return true; Thread.Sleep(20); } return f(); }
    static int Main(string[] a) {
        if (a[0] == "--tlum") { Tlum.Graj(a); return 0; }
        const int P = 47599; Process serw = null; var log = new List<string>();
        void Start() { var i = new ProcessStartInfo("dotnet", [a[0], "--port", P.ToString(), "--haslo", "tajne", "--gracze", "30", "--odrodzenieGodziny", "0.0025"]) { RedirectStandardOutput = true, RedirectStandardInput = true, RedirectStandardError = true }; i.Environment["SERWER_DANE"] = a[1]; serw = Process.Start(i); serw.OutputDataReceived += (_, e) => { if (e.Data != null) lock (log) log.Add(e.Data); }; serw.ErrorDataReceived += (_, e) => { if (!string.IsNullOrEmpty(e.Data)) lock (log) log.Add("ERR " + e.Data); }; serw.BeginOutputReadLine(); serw.BeginErrorReadLine(); Czekaj(() => { lock (log) return log.Any(x => x.Contains("Serwer gotowy")); }, 10000); }
        void Stop() { serw.StandardInput.WriteLine("stop"); if (!serw.WaitForExit(5000)) { serw.Kill(); Spr("serwer sam sie zamyka", false); } }
        try {
            Start(); const ulong Swiat = 77; ulong[] stw = Enumerable.Range(1, 630).Select(i => (ulong)i * 1000003).ToArray();
            var zlyH = new Bot(P, "zly", "inne"); Spr("zle haslo: " + (Czekaj(() => zlyH.Odmowa != null) ? zlyH.Odmowa : "?"), zlyH.Odmowa == "Złe hasło"); Spr("po odmowie rozlacza", Czekaj(() => zlyH.Zamkniety));
            var zlaW = new Bot(P, "stary", "tajne", 3); Spr("inna wersja gry odrzucona", Czekaj(() => zlaW.Odmowa != null) && zlaW.Odmowa.Contains("wersj"));
            var b = Enumerable.Range(0, 30).Select(i => new Bot(P, "Gracz" + i, "tajne") { X = i * 2000, Z = 0 }).ToArray(); Spr("weszlo 30 osob", Czekaj(() => b.All(x => x.Id != 0))); Spr("kazdy zna 29 innych", Czekaj(() => b.All(x => x.Nicki.Count == 29)));
            var nad = new Bot(P, "nadmiar", "tajne"); Spr("31. osoba: " + (Czekaj(() => nad.Odmowa != null) ? nad.Odmowa : "?"), nad.Odmowa == "Brak wolnych miejsc");
            foreach (var x in b) { x.Wyslij(new Pisz(M.EnterWorld).U64(Swiat)); var w = new Pisz(M.Census); foreach (var k in stw) w.U64(k).U8(0); x.Wyslij(w); x.Ja(); }
            // stwory: wszyscy chca te same
            Thread.Sleep(300); foreach (var x in b) { var w = new Pisz(M.Claim); foreach (var k in stw.Take(300)) w.U64(k); x.Wyslij(w); }
            Spr("300 stworow ma jednego, tego samego wlasciciela u wszystkich", Czekaj(() => b.All(x => { lock (x) return x.Wl.Count == 300; })) && stw.Take(300).All(k => b.Select(x => { lock (x) return x.Wl[k]; }).Distinct().Count() == 1));
            foreach (var x in b) { var w = new Pisz(M.Release); foreach (var k in stw.Take(300)) w.U64(k); x.Wyslij(w); } Spr("zwolnione", Czekaj(() => b.All(x => { lock (x) return x.Wl.Values.All(v => v == 0); })));
            // kazdy ma 10 swoich; ruch jak w grze: gracz 20 razy, stwory 10 razy na sekunde
            for (int i = 0; i < 30; i++) { var w = new Pisz(M.Claim); foreach (var k in stw.Skip(i * 10).Take(10)) w.U64(k); b[i].Wyslij(w); } Czekaj(() => b.All(x => { lock (x) return x.Wl.Values.Count(v => v != 0) == 300; }));
            double Ruch(string opis, Func<int, float> gdzie, int sek) {
                foreach (var x in b) { x.Bajty = 0; lock (x) x.Inni.Clear(); } var cpu = serw.TotalProcessorTime; var t = Stopwatch.StartNew(); int krok = 0;
                while (t.ElapsedMilliseconds < sek * 1000) { for (int i = 0; i < 30; i++) { b[i].X = gdzie(i) + krok % 100; b[i].Ja(); if (krok % 2 == 0) { var w = new Pisz(M.Monsters); foreach (var k in stw.Skip(i * 10).Take(10)) { var c = Bot.Cialo(new Pisz(M.Me), b[i].X, 0, krok); w.U64(k).Blob(c.Dane[1..]); } b[i].Wyslij(w); } } krok++; int cz = krok * 50 - (int)t.ElapsedMilliseconds; if (cz > 0) Thread.Sleep(cz); }
                double mb = b.Sum(x => x.Bajty) * 8 / t.Elapsed.TotalSeconds / 1e6; serw.Refresh(); Console.WriteLine($"  {opis}: serwer wysyla {mb:0.0} Mbit/s (na osobe {mb / 30:0.00}), procesor {(serw.TotalProcessorTime - cpu).TotalSeconds / t.Elapsed.TotalSeconds * 100:0}% jednego rdzenia, pamiec {serw.WorkingSet64 >> 20} MB"); return mb;
            }
            double daleko = Ruch("30 osob rozrzuconych po Kolonii", i => i * 2500, 8); Czekaj(() => false, 1200);
            Spr("bliski gracz widziany czesto, daleki rzadko, ale zawsze", b[0].Inni.Count == 29 && b[0].Inni[b[1].Id].ile > 120 && b[0].Inni[b[29].Id].ile is >= 6 and <= 20);
            float ost = b[29].X - 1; Spr("ostatnia pozycja dalekiego stwora dociera do wszystkich", Czekaj(() => b.Take(29).All(x => { lock (x) return x.Poz.TryGetValue(stw[290], out var q) && q == ost; }), 3000));
            double tlum = Ruch("30 osob w jednym miejscu", i => i * 20, 8); Spr("tlum miesci sie w 30 Mbit/s", tlum < 30); Spr("w tlumie kazdy widzi kazdego co najmniej 5 razy na sekunde", b.All(x => { lock (x) return x.Inni.Count == 29 && x.Inni.Values.Min(v => v.ile) >= 40; }));
            // zdarzenia
            b[1].Wyslij(new Pisz(M.Hurt).U64(stw[0]).I32(5)); Spr("cios trafia do wlasciciela stwora", Czekaj(() => b[0].Rany == 1)); b[2].Wyslij(new Pisz(M.Shot).U64(0).U32(b[3].Id).U64(0).U8(0).U8(1).Str("ITRW_ARROW")); Spr("strzal widza wszyscy w poblizu", Czekaj(() => b.Count(x => x.Strzaly == 1) == 29));
            b[4].Wyslij(new Pisz(M.ToPlayer).U32(b[5].Id).U8(1)); Spr("wiadomosc gracz-gracz", Czekaj(() => b[5].Od == 1)); b[6].Wyslij(new Pisz(M.Pets).U32(1).Str("WOLF").Blob(Bot.Cialo(new Pisz(M.Me), 0, 0, 0).Dane[1..])); Czekaj(() => b[7].Chow > 5); b[6].Wyslij(new Pisz(M.Pets)); Spr("chowaniec znika u wszystkich", Czekaj(() => b.Where((x, i) => i != 6).All(x => x.Chow == 5), 3000));
            foreach (var i in new[] { 8, 9 }) b[i].Wyslij(new Pisz(M.Hero).U64((ulong)(500 + i))); Thread.Sleep(100); b[8].Wyslij(new Pisz(M.Loot).U64(4242).U64(1).I32(1).U64(509).U64(508).Str("A").Str("B").U16(1).Str("ITMINUGGET").U32(30)); Spr("lup trafia do drugiej strony", Czekaj(() => b[9].Lup == 1));
            b[1].Wyslij(new Pisz(M.Dead).U64(stw[0])); Thread.Sleep(300); Spr("cudzego stwora nie mozna usmiercic", b.All(x => !x.Martwe.Contains(stw[0]))); for (int i = 0; i < 5; i++) b[0].Wyslij(new Pisz(M.Dead).U64(stw[i])); Spr("smierc 5 stworow u wszystkich", Czekaj(() => b.Skip(1).All(x => { lock (x) return x.Martwe.Count == 5; })));
            Spr("odrodzenie po ustawionym czasie (9 s)", Czekaj(() => b.Skip(1).All(x => x.Zywych == 5), 13000)); b[0].Wyslij(new Pisz(M.Claim).U64(stw[0])); Thread.Sleep(200); b[0].Wyslij(new Pisz(M.Dead).U64(stw[0]));
            // wyjscie gracza i zle dane
            uint id10 = b[10].Id; b[10].C.Close(); Spr("po wyjsciu gracza jego stwory sa wolne", Czekaj(() => b[11].Wyszli.Contains(id10) && stw.Skip(100).Take(10).All(k => { lock (b[11]) return b[11].Wl[k] == 0; })));
            var los = new Random(1); for (int i = 0; i < 40; i++) { try { using var c = new TcpClient("127.0.0.1", P); var smiec = new byte[los.Next(1, 3000)]; los.NextBytes(smiec); c.GetStream().Write(smiec); } catch (IOException) { } }
            for (int i = 0; i < 3000; i++) { var smiec = new byte[los.Next(0, 200)]; los.NextBytes(smiec); b[12].Wyslij(new Pisz((M)los.Next(1, 16)).Bajty(smiec)); } Thread.Sleep(500); Spr("smieci nie psuja serwera", !serw.HasExited && b[13].Zamkniety == false); var nowy = new Bot(P, "Nowy", "tajne"); Spr("nadal wpuszcza graczy", Czekaj(() => nowy.Id != 0));
            Stop(); Spr("zamyka sie czysto", serw.ExitCode == 0); Spr("gracze dostaja koniec polaczenia", Czekaj(() => b.All(x => x.Zamkniety))); lock (log) { Spr("bez bledow w dzienniku", !log.Any(x => x.Contains("blad przy") || x.StartsWith("ERR"))); foreach (var x in log.Where(x => x.Contains("blad przy") || x.StartsWith("ERR")).Take(3)) Console.WriteLine(x); log.Clear(); }
            Start(); lock (log) Spr("po restarcie pamieta martwego: " + log.First(x => x.Contains("gotowy"))[20..], log.Any(x => x.Contains("martwe ") && !x.Contains("martwe 0"))); var p2 = new Bot(P, "Powrot", "tajne"); Czekaj(() => p2.Id != 0); p2.Wyslij(new Pisz(M.EnterWorld).U64(Swiat).U64(stw[0]).U8(0)); Spr("i mowi o nim graczowi", Czekaj(() => p2.Martwe.Contains(stw[0]))); p2.Wyslij(new Pisz(M.Hero).U64(509)); Spr("i pamieta lup", Czekaj(() => p2.Lup == 1)); Stop();
            Spr("sztuczni gracze bez bledow", b.All(x => x.Blad == null));
        } finally { if (serw is { HasExited: false }) serw.Kill(); }
        Console.WriteLine(zle == 0 ? "WSZYSTKO OK" : $"BLEDOW: {zle}"); return zle;
    }
}
