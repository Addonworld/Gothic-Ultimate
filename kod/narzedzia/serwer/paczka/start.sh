#!/bin/sh
# Serwer Gothic Ultimate. Wymaga srodowiska .NET 10 (dotnet-runtime-10.0)
cd "$(dirname "$0")" || exit 1
command -v dotnet >/dev/null 2>&1 || { echo "Brakuje .NET 10. Ubuntu/Debian: apt install dotnet-runtime-10.0"; exit 1; }
exec dotnet GothicSerwer.dll "$@"
