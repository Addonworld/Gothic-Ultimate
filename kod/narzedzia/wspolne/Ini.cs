// Gothic.ini: zmienia tylko wskazane wpisy, reszta pliku zostaje bez zmian
using System.Text;

class Ini(string plik) {
    readonly List<string> l = File.Exists(plik) ? File.ReadAllLines(plik, Encoding.Latin1).ToList() : [];
    static bool Sekcja(string s) => s.TrimStart().StartsWith('[');
    // linia naglowka i linia wpisu albo -1
    (int s, int w) Szukaj(string sek, string k) {
        int s = l.FindIndex(x => x.Trim().Equals("[" + sek + "]", StringComparison.OrdinalIgnoreCase)); if (s < 0) return (-1, -1);
        for (int i = s + 1; i < l.Count && !Sekcja(l[i]); i++) { int r = l[i].IndexOf('='); if (r > 0 && l[i][..r].Trim().Equals(k, StringComparison.OrdinalIgnoreCase)) return (s, i); }
        return (s, -1);
    }
    public string this[string sek, string k] {
        get { var (_, w) = Szukaj(sek, k); return w < 0 ? null : l[w][(l[w].IndexOf('=') + 1)..].Trim(); }
        set {
            var (s, w) = Szukaj(sek, k); if (value == null) { if (w >= 0) l.RemoveAt(w); return; }
            if (w >= 0) l[w] = k + "=" + value; else { if (s < 0) { if (l.Count > 0 && l[^1] != "") l.Add(""); l.Add("[" + sek + "]"); s = l.Count - 1; } l.Insert(s + 1, k + "=" + value); }
        }
    }
    public bool Tak(string sek, string k) => int.TryParse(this[sek, k], out var v) && v != 0;
    public void Zapisz() { File.WriteAllLines(plik + ".tmp", l, Encoding.Latin1); File.Move(plik + ".tmp", plik, true); }
}
