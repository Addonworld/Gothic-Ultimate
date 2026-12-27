# pvp.sh <przedrostek>: host i gosc z GothicSagaMulti.exe, zwiady w <przedrostek>h i <przedrostek>g
cd "$(dirname "$0")"; W=$(cygpath -w "$PWD"); export SAGA_UKRYTY=1 MULTI_ODRODZENIE_SEK=20
g(){ [ -f $1/Gothic.ini ] || cp k/Gothic.ini $1/; SAGA_ZWIAD="$W\\$1\\zwiad.txt" powershell -NoProfile -ExecutionPolicy Bypass -File cichy.ps1 -exe "$W\\GothicSagaMulti.exe" -kat "$W\\$1" -arg "-window -sagatest $2" -sek ${SEK:-105} >/dev/null; }
g $1h "-host 47599 -nick Host $A" & g $1g "-join 127.0.0.1:47599 -nick Gosc $A" & wait
for i in $1h $1g; do echo "== $i"; grep -a "\[multi\]\|test\] state\|test\] eq\|test\] multi\|FAIL\|OK  \|in focus\|save \|load \|key F" $i/log.txt | grep -v "shot \|story:\|line DIA" | cut -c1-330; ls $i; cat $i/multi_lupy.txt; head -20 $i/crash.log 2>/dev/null; done
