cd "$(dirname "$0")"; W=$(cygpath -w "$PWD"); export SAGA_UKRYTY=1
SAGA_ZWIAD="$W\\$1\\zwiad.txt" powershell -NoProfile -ExecutionPolicy Bypass -File cichy.ps1 -exe "$W\\GothicSaga.exe" -kat "$W\\$1" -arg "-window -sagatest $3" -sek $2
grep -a "\[test\]\|\[saga\]\|barrier\|stands\|still in\|rror\|FAIL" $1/log.txt | grep -v "zenkit\|item:" | cut -c1-1100; ls $1
