# sklada folder z serwerem: bash zbuduj.sh [cel].  Najpierw pilnuje, czy protokol zgadza sie z gra
cd "$(dirname "$0")" || exit 1; C="${1:-../../../serwer}"; G=../../zrodla/common/game
gra=$(perl -0ne '/static constexpr uint32_t Protocol\s*=\s*(\d+)/ and print $1' $G/multi.h); my=$(perl -ne '/uint Protokol = (\d+)/ and print $1' Swiat.cs)
lista() { perl -0ne 's{//[^\n]*}{}g; /enum (?:class MultiMsg : uint8_t|M : byte) \{(.*?)\}/s and do { my $x=$1; $x=~s/\s+//g; $x=~s/,$//; print $x }' "$1"; }
[ "$gra" = "$my" ] && [ "$(lista $G/multiserver.h)" = "$(lista Protokol.cs)" ] || { echo "PROTOKOL INNY NIZ W GRZE (gra $gra, serwer $my): popraw Protokol.cs i Swiat.cs wedlug multiserver.cpp"; exit 1; }
mkdir -p "$C/Windows" "$C/Linux" "$C/Docker" || exit 1; W=$(cygpath -m "$C"); T=$(mktemp -d); TW=$(cygpath -m "$T")
dotnet publish Serwer.csproj -c Release -r win-x64 --self-contained -p:PublishSingleFile=true -p:EnableCompressionInSingleFile=true -o "$TW/w" -v q || exit 1
dotnet publish Serwer.csproj -c Release -p:UseAppHost=false -o "$TW/l" -v q || exit 1
cp "$T/w/GothicSerwer.exe" "$C/Windows/" && cp "$T/l/GothicSerwer.dll" "$T/l/GothicSerwer.runtimeconfig.json" "$T/l/GothicSerwer.deps.json" "$C/Linux/" && cp "$T/l"/GothicSerwer.{dll,runtimeconfig.json,deps.json} "$C/Docker/" && cp paczka/start.sh "$C/Linux/" && cp paczka/Dockerfile paczka/docker-compose.yml "$C/Docker/" && perl -pe 's/\r?\n/\r\n/' paczka/CZYTAJ.txt > "$C/CZYTAJ.txt" || exit 1
for i in Windows Linux; do [ -f "$C/$i/serwer.txt" ] || cp paczka/serwer.txt "$C/$i/"; done; rm -r "$T"; echo "gotowe: $C"
