# Sklada instalator: kopiuje "mod", laczy pliki podzielone na czesci (GitHub przyjmuje do 100 MB) i pakuje calosc w jeden program
$ErrorActionPreference = 'Stop'; $r = Split-Path $PSScriptRoot; $s = Join-Path $r '_sklad'; $w = Join-Path $r 'wydanie'
try {
  if (Test-Path -LiteralPath $s) { Remove-Item -LiteralPath $s -Recurse -Force }
  New-Item -ItemType Directory -Force $w | Out-Null
  Write-Host 'Kopiuje pliki...'; robocopy (Join-Path $r 'mod') $s /E /NFL /NDL /NJH /NJS /NP /XF *.cz?? | Out-Null; if ($LASTEXITCODE -ge 8) { throw 'nie udalo sie skopiowac folderu mod' }
  $suma = @{}; Get-Content (Join-Path $PSScriptRoot 'sumy.txt') | ForEach-Object { $a = $_ -split '  ', 2; $suma[$a[1]] = $a[0] }
  foreach ($p in $suma.Keys) {
    Write-Host "Lacze $p"; $cel = Join-Path $s $p; $o = [IO.File]::Create($cel)
    try { $cz = @(Get-ChildItem -Path ((Join-Path $r "mod\$p") + '.cz??') | Sort-Object Name); if (!$cz) { throw "brak czesci pliku $p" }; foreach ($c in $cz) { $i = [IO.File]::OpenRead($c.FullName); try { $i.CopyTo($o) } finally { $i.Dispose() } } } finally { $o.Dispose() }
    if ((Get-FileHash -LiteralPath $cel -Algorithm SHA256).Hash -ne $suma[$p]) { throw "plik $p jest uszkodzony, pobierz repozytorium jeszcze raz" }
    (Get-Item -LiteralPath $cel).LastWriteTimeUtc = [datetime]'2026-12-27'
  }
  Write-Host 'Pakuje instalator (minuta albo dwie)...'; $e = Join-Path $w 'Instaluj Gothic Ultimate.exe'
  $x = Start-Process (Join-Path $PSScriptRoot 'Instalator.exe') -ArgumentList '--spakuj', "`"$s`"", "`"$e`"" -Wait -PassThru; $l = "$e.log"
  if (Test-Path -LiteralPath $l) { Get-Content -LiteralPath $l; Remove-Item -LiteralPath $l }; if ($x.ExitCode) { throw 'pakowanie nie powiodlo sie' }
  Write-Host "Gotowe: $e"
} catch { Write-Host "BLAD: $_"; exit 1 } finally { if (Test-Path -LiteralPath $s) { Remove-Item -LiteralPath $s -Recurse -Force } }
