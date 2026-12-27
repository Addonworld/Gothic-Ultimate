# Gra wieloosobowa

Wspólne są potwory. Fabułę, zadania i zapisy każdy ma u siebie. Wszyscy muszą mieć tę samą wersję moda.

## Bez serwera, do 8 osób

Jedna osoba wybiera w launcherze hostowanie, reszta „Dołączam do gry” i wpisuje jej adres.

## Osobny serwer, 30 osób

Pliki są w folderze [`serwer`](../serwer). Nie wymagają Gothica ani karty graficznej.

| Folder | Uruchomienie |
|---|---|
| `Windows` | `GothicSerwer.exe` |
| `Linux` | zainstaluj .NET 10, potem `sh start.sh` |
| `Docker` | `docker compose up -d --build` |

1. Ustaw hasło w `serwer.txt`, a w Dockerze w `docker-compose.yml`. Domyślnie jest puste i wejdzie każdy, kto zna adres.
2. Otwórz port TCP 47512.
3. Gracze wpisują w launcherze adres z portem, np. `203.0.113.5:47512`, i hasło.

Pełna instrukcja, hosting z panelem i polecenia: [serwer/CZYTAJ.txt](../serwer/CZYTAJ.txt).

Serwer ufa grom graczy i nie chroni przed oszustami, a połączenie nie jest szyfrowane. Graj ze znajomymi i nie używaj hasła z innych miejsc.
Wersji na Linuksa i Dockera nie sprawdzono jeszcze na prawdziwym hostingu.
