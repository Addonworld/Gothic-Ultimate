# Instalacja

## Czego potrzeba

- własne kopie **Gothic** i **Gothic II: Noc Kruka** (sprawdzone z polskimi wersjami),
- Windows 10 lub 11 (64-bit) i karta graficzna z DirectX 12,
- około 6 GB miejsca na dysku, a z lokalną AI około 16 GB.

## Gotowy instalator

1. Pobierz `Instaluj Gothic Ultimate.exe` z [Dysku Google](https://drive.google.com/drive/folders/1TruVZfVJH606jIBh54BysOEixknAb2Rg).
2. Uruchom go i wskaż foldery obu gier oraz miejsce na nową grę.
3. Włącz `Gothic Ultimate Launcher.exe`.

Windows może ostrzec przed nieznanym wydawcą, bo program nie jest podpisany płatnym certyfikatem.

## Instalator z repozytorium

1. **Code → Download ZIP** albo `git clone https://github.com/Addonworld/Gothic-Ultimate.git`. Repozytorium używa formatu SHA-256, więc klonowanie wymaga Gita 2.29 lub nowszego.
2. Rozpakuj całość i uruchom `ZLOZ-INSTALATOR.cmd`. Potrzeba przy tym około 5 GB wolnego miejsca.
3. Instalator powstanie w folderze `wydanie`.

Duże pliki leżą w repozytorium w częściach (`.cz00`, `.cz01`...), bo GitHub przyjmuje pliki do 100 MB. Skrypt sam je łączy i sprawdza.

## Rozmowy z AI

Rozpoznawanie mowy i głosy są w paczce. Model, który układa odpowiedzi, pobierzesz przyciskiem w instalatorze albo launcherze
(ok. 4,5 lub 6,7 GB). Potem wszystko działa bez internetu. AI można też całkiem wyłączyć.

## Gdy coś nie działa

- **Instalator nie widzi gry:** wskaż jej główny folder, ten z podfolderami `Data` i `_work`.
- **„To inna wersja niż sprawdzona”:** możesz instalować dalej, ale część przedmiotów może się nie przenieść.
- **Gra się nie włącza:** zaktualizuj sterownik karty graficznej.
- **Inny problem:** w launcherze wybierz Pomoc, a tam „Coś nie działa?”. Powstanie plik ZIP z opisem problemu, bez haseł i kluczy. Dołącz go do zgłoszenia w **Issues**.
