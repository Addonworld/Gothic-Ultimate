// Polaczenia TCP: cale wiadomosci (dlugosc u32 + tresc, pusta = podtrzymanie). Tresci nie zna
using System.Buffers.Binary; using System.Net; using System.Net.Sockets; using System.Threading.Channels;

class Polaczenie(Socket s, uint id) {
    public readonly uint Id = id; public readonly IPAddress Ip = (s.RemoteEndPoint as IPEndPoint)?.Address; public readonly Socket S = s;
    public volatile bool Zaufany, Koniec; public long OstatniOdczyt = Environment.TickCount64, OstatniZapis = Environment.TickCount64; public readonly long Od = Environment.TickCount64;
    readonly Lock blokada = new(); byte[] a = new byte[4096], w = new byte[4096]; int n; readonly SemaphoreSlim jest = new(0, 1); bool wyrzuc; public string Powod;
    public int Zaleglosc { get { lock (blokada) return n; } }
    public void Dodaj(ReadOnlySpan<byte> d) { lock (blokada) { if (wyrzuc || Koniec) return; if (n + d.Length + 4 > a.Length) Array.Resize(ref a, Math.Max(a.Length * 2, n + d.Length + 4)); BinaryPrimitives.WriteInt32LittleEndian(a.AsSpan(n), d.Length); d.CopyTo(a.AsSpan(n + 4)); n += d.Length + 4; } }
    // raz na obieg petli, wiec male wiadomosci ida razem jednym pakietem
    public void Wyslij() { lock (blokada) if (n == 0 && !wyrzuc) return; try { jest.Release(); } catch (SemaphoreFullException) { } }
    public void Wyrzuc(string powod) { lock (blokada) { wyrzuc = true; Powod ??= powod; } Wyslij(); }
    public void Zamknij(string powod) { Powod ??= powod; Koniec = true; try { S.Shutdown(SocketShutdown.Both); } catch (Exception e) when (e is SocketException or ObjectDisposedException) { } S.Dispose(); try { jest.Release(); } catch (SemaphoreFullException) { } }
    public async Task Pisanie() {
        try {
            while (!Koniec) {
                await jest.WaitAsync(); int ile; bool stop; lock (blokada) { (a, w) = (w, a); ile = n; n = 0; stop = wyrzuc; if (a.Length > 1 << 20) a = new byte[4096]; }
                for (int i = 0; i < ile; ) { int k = await S.SendAsync(w.AsMemory(i, ile - i)); if (k <= 0) throw new SocketException(); i += k; Interlocked.Add(ref Siec.Wyslane, k); OstatniZapis = Environment.TickCount64; }
                if (stop) { await Task.Delay(300); Zamknij("wyrzucony"); }
            }
        } catch (Exception e) when (e is SocketException or ObjectDisposedException) { Zamknij("zerwane"); }
    }
}

class Siec(int port, int limit) {
    public const int NajwNowy = 1024, Najw = 1 << 20, NajwZaleglosc = 8 << 20, NajwNaSek = 2 << 20; public static long Wyslane, Odebrane;
    public readonly Channel<(Polaczenie p, byte[] d)> Zdarzenia = Channel.CreateBounded<(Polaczenie, byte[])>(new BoundedChannelOptions(20000) { SingleReader = true }); // d: null = nowe, pusta = koniec
    readonly Socket sluch = new(AddressFamily.InterNetwork, SocketType.Stream, ProtocolType.Tcp); int otwarte; uint nast;
    public Func<IPAddress, bool> Wolno = _ => true;
    public void Start() { if (OperatingSystem.IsWindows()) sluch.ExclusiveAddressUse = true; sluch.Bind(new IPEndPoint(IPAddress.Any, port)); sluch.Listen(64); _ = Task.Run(Przyjmuj); }
    public void Stop() => sluch.Dispose();
    async Task Przyjmuj() {
        while (true) {
            Socket s; try { s = await sluch.AcceptAsync(); } catch (ObjectDisposedException) { return; } catch (SocketException) { await Task.Delay(50); continue; }
            Polaczenie p; try { s.NoDelay = true; p = new Polaczenie(s, ++nast); } catch (Exception e) when (e is SocketException or ObjectDisposedException) { s.Dispose(); continue; }
            if (p.Ip == null || !Wolno(p.Ip) || Volatile.Read(ref otwarte) >= limit) { s.Dispose(); continue; }
            Interlocked.Increment(ref otwarte); _ = Obsluz(p);
        }
    }
    async Task Obsluz(Polaczenie p) {
        await Zdarzenia.Writer.WriteAsync((p, null)); var pisanie = p.Pisanie();
        try {
            var b = new byte[16384]; int n = 0; long okno = Environment.TickCount64, bajty = 0;
            while (!p.Koniec) {
                if (n == b.Length) Array.Resize(ref b, b.Length * 2);
                int k = await p.S.ReceiveAsync(b.AsMemory(n)); if (k == 0) { p.Powod ??= "wyszedl"; break; }
                n += k; Interlocked.Add(ref Odebrane, k); long t = p.OstatniOdczyt = Environment.TickCount64; if (t - okno > 1000) { okno = t; bajty = 0; } if ((bajty += k) > NajwNaSek) { p.Powod ??= "za duzo danych"; break; }
                int od = 0; bool zle = false;
                while (n - od >= 4) {
                    uint l = BinaryPrimitives.ReadUInt32LittleEndian(b.AsSpan(od)); if (l > (p.Zaufany ? Najw : NajwNowy)) { zle = true; break; } if (n - od - 4 < l) break;
                    if (l > 0) await Zdarzenia.Writer.WriteAsync((p, b.AsSpan(od + 4, (int)l).ToArray())); od += 4 + (int)l;
                }
                if (zle) { p.Powod ??= "zle dane"; break; } if (od > 0) { b.AsSpan(od, n - od).CopyTo(b); n -= od; }
            }
        } catch (Exception e) when (e is SocketException or ObjectDisposedException) { p.Powod ??= "zerwane"; }
        p.Zamknij("koniec"); await pisanie; Interlocked.Decrement(ref otwarte); await Zdarzenia.Writer.WriteAsync((p, []));
    }
}
