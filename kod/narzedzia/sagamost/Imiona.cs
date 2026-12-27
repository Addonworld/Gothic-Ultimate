// Poprawia zle uslyszane imiona i miejsca ("baalkangana" -> "Baal Kagana"). Zwykle slowa z tekstow gry sa chronione przed zamiana.
using System.Text; using System.Text.RegularExpressions;
class Imiona(IEnumerable<string> nazwy, HashSet<string> zwykle) {
    static readonly string[] Konc = ["", "owi", "iem", "em", "ie", "a", "u", "y", "i", "ą", "ę", "o"];
    static readonly Regex Ogolne = new(@"^(Najemni|Strażni|Szkodni|Bli[zź]n|Szantaż|Bandzior|Siekacz|Skorpion|Bractw|Ochroniarz|Weteran|Nowicjusz|Kopacz|Ork-|Szakal|Krzykacz)", RegexOptions.IgnoreCase);
    readonly (string n, string k, int slow)[] lista = nazwy.Select(n => n.Trim()).Where(n => n.Length > 3).Distinct(StringComparer.OrdinalIgnoreCase).Where(n => !Slowa(n).All(zwykle.Contains) && !Ogolne.IsMatch(n)).Select(n => (n, Klucz(n), Slowa(n).Length)).Where(x => x.Item2.Length >= 4).ToArray();

    static string[] Slowa(string s) => Regex.Matches(s.ToLowerInvariant(), @"\p{L}+").Select(m => m.Value).ToArray();
    // slowa pisane w tekstach mala litera
    public static HashSet<string> Zwykle(IEnumerable<string> teksty) => teksty.SelectMany(t => Regex.Matches(t, @"(?<!\p{L})\p{Ll}\p{L}*").Select(m => m.Value)).ToHashSet();
    // zapis "ze sluchu": tak samo wyglada to, co tak samo brzmi
    static string Klucz(string s) {
        s = s.ToLowerInvariant(); foreach (var (a, b) in new[] { ("cz", "ć"), ("sz", "ś"), ("sh", "ś"), ("rz", "ż"), ("ch", "h"), ("ck", "k"), ("ph", "f"), ("th", "t"), ("x", "ks"), ("qu", "kw"), ("v", "w"), ("c", "k"), ("q", "k"), ("y", "i"), ("j", "i"), ("ó", "u"), ("ł", "l"), ("ą", "o"), ("ę", "e"), ("ń", "n") }) s = s.Replace(a, b);
        var o = new StringBuilder(); foreach (var c in s) if (char.IsLetter(c) && (o.Length == 0 || o[^1] != c)) o.Append(c); return o.ToString();
    }
    static int Odl(string a, string b) { var d = Enumerable.Range(0, b.Length + 1).ToArray(); for (int i = 1; i <= a.Length; i++) { int p = d[0]; d[0] = i; for (int j = 1; j <= b.Length; j++) { int q = d[j]; d[j] = Math.Min(Math.Min(d[j] + 1, d[j - 1] + 1), p + (a[i - 1] == b[j - 1] ? 0 : 1)); p = q; } } return d[b.Length]; }
    static int Luz(int n) => n < 5 ? 0 : n < 8 ? 1 : n < 11 ? 2 : 3;

    public string Popraw(string t) {
        var m = Regex.Matches(t, @"\p{L}+(?:['’-]\p{L}+)*"); var o = new StringBuilder(); int poz = 0;
        for (int i = 0; i < m.Count;) {
            (double w, string s, int ile) naj = (9, null, 0);
            for (int ile = 1; ile <= 4 && i + ile <= m.Count; ile++) {
                if (ile > 1 && Regex.IsMatch(t[(m[i + ile - 2].Index + m[i + ile - 2].Length)..m[i + ile - 1].Index], @"[^\s-]")) break;
                var kaw = t[m[i].Index..(m[i + ile - 1].Index + m[i + ile - 1].Length)]; var sl = Slowa(kaw); bool znane = sl.All(zwykle.Contains);
                foreach (var (n, k, slow) in lista) {
                    if (ile > slow + 1) continue; var ns = Slowa(n);
                    if (ile > 1 && (sl[0].Length == 1 && zwykle.Contains(sl[0]) || zwykle.Contains(sl[0]) && Klucz(sl[0]) != Klucz(ns[0]) || zwykle.Contains(sl[^1]) && Klucz(sl[^1]) != Klucz(ns[^1]))) continue;     // "o", "do" obok imienia
                    if (ile == 1 && slow == 1 && n.Length > 4 && "aeiouyąęó".Contains(n[^1]) && kaw.StartsWith(n[..^1], StringComparison.OrdinalIgnoreCase)) continue;     // juz dobrze, tylko odmienione
                    foreach (var e in Konc) {
                        if (e != "" && (!kaw.EndsWith(e, StringComparison.OrdinalIgnoreCase) || "aeiouyąęó".Contains(char.ToLowerInvariant(n[^1])))) continue;
                        var kk = Klucz(kaw[..^e.Length].TrimEnd('\'', '’')); if (Math.Abs(kk.Length - k.Length) > 3) continue; int d = Odl(kk, k); if (d > Luz(k.Length) || (d > 0 && kk.Length > 0 && kk[0] != k[0] && (d > 1 || k.Length < 6))) continue;
                        if (znane && (d > 0 || ile == 1 || k.Length < 7)) continue;
                        double w = d / (double)k.Length + (e == "" ? 0 : 0.01) + (slow == ile ? 0 : 0.005); if (w < naj.w) naj = (w, n + e, ile);
                    }
                }
            }
            if (naj.s == null) { i++; continue; }
            o.Append(t, poz, m[i].Index - poz).Append(naj.s); i += naj.ile; poz = m[i - 1].Index + m[i - 1].Length;
        }
        return o.Append(t, poz, t.Length - poz).ToString();
    }
}
