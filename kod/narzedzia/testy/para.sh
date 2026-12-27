# para.sh <przedrostek> <sekundy> "<argumenty>": host i gosc na tym komputerze; zwiady w <przedrostek>h i <przedrostek>g
cd "$(dirname "$0")"; W=$(cygpath -w "$PWD"); export SAGA_UKRYTY=1 MULTI_ODRODZENIE_SEK=${ODR:-20}
g(){ SAGA_ZWIAD="$W\\$1\\zwiad.txt" powershell -NoProfile -ExecutionPolicy Bypass -File cichy.ps1 -exe "$W\\GothicSaga.exe" -kat "$W\\$1" -arg "-window -sagatest $2" -sek $3; }
g $1h "-host 47599 -nick Host $3" $2 & g $1g "-join 127.0.0.1:47599 -nick Gosc $3" $2 & wait
for i in $1h $1g; do echo "== $i"; grep -a "\[multi\]\|\[test\]\|\[fabula\]\|FAIL\|rror" $i/log.txt | grep -v "zenkit\|line DIA" | cut -c1-420; ls $i; head -30 $i/crash.log 2>/dev/null; done
