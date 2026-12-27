// Zapis wiadomosci taki sam jak w grze: zrodla/common/game/multiserver.h (kolejnosc i numery sprawdza zbuduj.sh)
using System.Buffers.Binary; using System.Text;

enum M : byte {
    Hello = 1, EnterWorld, Census, Me, Monsters, Claim, Release, Dead, Hurt, HurtPlayer, Shot, Hero, Loot, Pets, ToPlayer,
    Welcome = 64, Refuse, Joined, Left, Player, Owner, MonsterState, MonsterDead, MonsterAlive, MonsterHurt, YouHurt, ShotBy, LootNews, PetsBy, FromPlayer,
}

class Pisz {
    byte[] b = new byte[64]; public int N { get; private set; }
    public Pisz(M m) => U8((byte)m);
    Span<byte> Dalej(int n) { if (N + n > b.Length) Array.Resize(ref b, Math.Max(b.Length * 2, N + n)); var s = b.AsSpan(N, n); N += n; return s; }
    public Pisz U8(int v) { Dalej(1)[0] = (byte)v; return this; }
    public Pisz U16(int v) { BinaryPrimitives.WriteUInt16LittleEndian(Dalej(2), (ushort)v); return this; }
    public Pisz U32(uint v) { BinaryPrimitives.WriteUInt32LittleEndian(Dalej(4), v); return this; }
    public Pisz I32(int v) => U32((uint)v);
    public Pisz U64(ulong v) { BinaryPrimitives.WriteUInt64LittleEndian(Dalej(8), v); return this; }
    public Pisz F32(float v) { BinaryPrimitives.WriteSingleLittleEndian(Dalej(4), v); return this; }
    public Pisz Bajty(ReadOnlySpan<byte> d) { d.CopyTo(Dalej(d.Length)); return this; }
    public Pisz Blob(ReadOnlySpan<byte> d) { U16(d.Length); return Bajty(d); }
    // Latin1: nazwy z gry przechodza bajt w bajt
    public Pisz Str(string s) => Tekst(Encoding.Latin1.GetBytes(s));
    public Pisz Utf8(string s) => Tekst(Encoding.UTF8.GetBytes(s));
    Pisz Tekst(byte[] t) { int n = Math.Min(t.Length, 120); U8(n); return Bajty(t.AsSpan(0, n)); }
    public ReadOnlySpan<byte> Dane => b.AsSpan(0, N);
}

// nie czyta poza wiadomoscia; po zlym odczycie zwraca zera i Ok == false
ref struct Czytaj(ReadOnlySpan<byte> d) {
    ReadOnlySpan<byte> r = d; public bool Ok = true;
    ReadOnlySpan<byte> Wez(int n) { if (!Ok || r.Length < n) { Ok = false; return new byte[n]; } var s = r[..n]; r = r[n..]; return s; }
    public byte U8() => Wez(1)[0];
    public ushort U16() => BinaryPrimitives.ReadUInt16LittleEndian(Wez(2));
    public uint U32() => BinaryPrimitives.ReadUInt32LittleEndian(Wez(4));
    public int I32() => (int)U32();
    public ulong U64() => BinaryPrimitives.ReadUInt64LittleEndian(Wez(8));
    public float F32() { var v = BinaryPrimitives.ReadSingleLittleEndian(Wez(4)); if (v > -1e7f && v < 1e7f) return v; Ok = false; return 0; }
    public string Str() { int n = U8(); if (!Ok || r.Length < n) { Ok = false; return ""; } return Encoding.Latin1.GetString(Wez(n)); }
    public ReadOnlySpan<byte> Blob() { int n = U16(); if (!Ok || r.Length < n) { Ok = false; return default; } return Wez(n); }
    public readonly bool Koniec => !Ok || r.Length == 0;
}
