@echo off
rem Sklada instalator gry z folderu "mod". Wynik: wydanie\Instaluj Gothic Ultimate.exe
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0instalator\zloz.ps1"
if errorlevel 1 (echo. & echo Nie udalo sie. Szczegoly sa powyzej.)
if not defined BEZ_PAUZY pause
