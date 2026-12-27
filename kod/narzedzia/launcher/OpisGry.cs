// Opis gry w lewej kolumnie launchera
static class OpisGry {
    static readonly (string tytul, string tresc)[] Tekst = [
        (null, "Gothic 1 i Gothic II: Noc Kruka jako jedna gra na wspólnym silniku. Zaczynasz w Kolonii, a po pokonaniu Śniącego grasz dalej w Khorinis tym samym bohaterem, z jego ekwipunkiem, złotem i rudą."),
        ("Jeden świat", "Między Kolonią a Khorinis można przechodzić, a gra pamięta rozdziały i wydarzenia z obu części."),
        ("Wspólne mechaniki", "Przedmioty, runy, czary, alchemia i kowalstwo działają po obu stronach."),
        ("Dialogi do wyboru", "Oryginalne albo w wersji z past."),
        ("Rozmowy z AI", "Z postaciami można pisać lub mówić przez mikrofon. Pamiętają Twoje czyny, komentują je, handlują i dają się namówić na różne rzeczy. Domyślnie AI działa za darmo na Twoim komputerze, a Claude jest opcją płatną."),
        ("Dodatki", "Uzupełniona historia, ustawienia grafiki pod F1 i szybki zapis pod F5.")];
    public static Control Kolumna() {
        var p = Opcje.Pion(); p.Margin = new(0, 0, 28, 0);
        Label L(string t, Font f, Padding m, Color c = default) => new() { ForeColor = c, Text = t, Font = f, AutoSize = true, MaximumSize = new(300, 0), Margin = m, UseMnemonic = false };
        foreach (var (tytul, tresc) in Tekst) { if (tytul != null) p.Controls.Add(L(tytul, new("Segoe UI", 10, FontStyle.Bold), new(0, 0, 0, 1), Baner.Zloto)); p.Controls.Add(L(tresc, new("Segoe UI", 10), new(0, 0, 0, 10))); }
        return p;
    }
}
