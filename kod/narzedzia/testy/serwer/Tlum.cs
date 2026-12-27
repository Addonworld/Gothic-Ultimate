// Tlum wokol prawdziwej gry:  Proba --tlum <port> <haslo> <klucz swiata, 2. kolumna multi_swiat.txt> <ilu> <sekundy> <x> <y> <z>
static class Tlum {
    public static void Graj(string[] a) {
        int port = int.Parse(a[1]), ilu = int.Parse(a[4]), sek = int.Parse(a[5]); ulong swiat = ulong.Parse(a[3], System.Globalization.NumberStyles.HexNumber); float x = float.Parse(a[6]), y = float.Parse(a[7]), z = float.Parse(a[8]);
        var b = Enumerable.Range(0, ilu).Select(i => new Bot(port, "Skazaniec" + i, a[2])).ToArray(); foreach (var g in b) g.Wyslij(new Pisz(M.EnterWorld).U64(swiat)); var t = System.Diagnostics.Stopwatch.StartNew();
        for (int k = 0; t.ElapsedMilliseconds < sek * 1000; k++) { for (int i = 0; i < ilu; i++) { double k2 = i * 6.28 / ilu + k * .01; float r = 250 + i % 4 * 120; var w = new Pisz(M.Me).F32(x + r * (float)Math.Cos(k2)).F32(y).F32(z + r * (float)Math.Sin(k2)).F32((float)(-k2 * 57.3)).I32(100).I32(100).U8(0).U16(0).U8(1).Str("S_RUNL").U32((uint)(k * 50 % 800)).I32(0).U8(0); w.U8(0).I32(1).Str("STT_ARMOR_M").Str("ITMW_1H_SWORD_01").Str("ITRW_BOW_SMALL_01").Str("").U64(5000 + (ulong)i).I32(50).I32(50); for (int j = 0; j < 8; j++) w.I32(20); foreach (var v in new[] { 1, 1, 0, 1, 18 + i % 5, 0, 1, 2, 2, 0 }) w.U8(v); w.Str("").Str("").Str("").Str("").U8(0); b[i].Wyslij(w); } int c = k * 50 + 50 - (int)t.ElapsedMilliseconds; if (c > 0) Thread.Sleep(c); }
        Console.WriteLine($"rozlaczonych: {b.Count(g => g.Zamkniety)} z {ilu}");
    }
}
