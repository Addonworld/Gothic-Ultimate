# Budowanie z kodu

Żeby zagrać, nie trzeba niczego budować. Gotowe programy są w folderze `mod`.

## Silnik

Potrzebne: Visual Studio 2022 Build Tools (C++), CMake, Ninja i `glslangValidator` w `PATH` (jest w Vulkan SDK).

```bat
kod\buduj.bat
```

Przy pierwszym budowaniu CMake pobiera DirectXShaderCompiler. Wynik (`Gothic2Notr.exe` i `Tempest.dll`) powstaje w `kod\zrodla\build\opengothic`.
W modzie ten sam program leży jako `GothicSaga.exe` i `GothicSagaMulti.exe`. Tryb gry rozpoznaje po nazwie pliku.

## Programy C#

Potrzebny .NET 10 SDK.

```bat
dotnet publish kod\narzedzia\launcher -c Release
dotnet publish kod\narzedzia\instalator -c Release
dotnet publish kod\narzedzia\sagamost -c Release
dotnet publish kod\narzedzia\przedmioty -c Release
```

Serwer: `bash kod/narzedzia/serwer/zbuduj.sh`. Skrypt sprawdza, czy protokół zgadza się z grą.
Test serwera z 30 sztucznymi graczami jest w `kod/narzedzia/testy/serwer`.

## Gdzie szukać

| Miejsce | Co robi |
|---|---|
| `kod/zrodla/common/game/saga.cpp` | łączy obie części gry |
| `kod/zrodla/common/game/multi*.cpp` | gra wieloosobowa |
| `kod/zrodla/common/game/aitalk.cpp`, `kod/narzedzia/sagamost` | rozmowy z AI |
| `kod/narzedzia/przedmioty` | przedmioty i czary jednej części w drugiej |
| `kod/pasty0`, `kod/pasty2`, `kod/pasty_m` | źródła kwestii w wersji z past |

`kod/narzedzia/klonglos2` to narzędzie do nagrywania głosów. Zależy od plików spoza repozytorium i nie zbuduje się samo.
