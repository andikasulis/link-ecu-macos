#!/bin/zsh
# CI smoke test after install.sh: start PCLink through the real launcher (no ECU
# attached, so cp210x-bridge just waits), check it stays up, COM9 is visible to
# PCLink, and take a screenshot. Exits non-zero on failure.
emulate -R zsh
setopt pipe_fail no_unset
variant=${1:-g4plus}
repo=${0:A:h:h}
export WINEPREFIX=$HOME/.wine-pclink
wine_bin="$HOME/Applications/Wine PCLink.app/Contents/Resources/wine/bin"
out=${SMOKE_OUT:-$repo/smoke-out}
mkdir -p "$out"

case $variant in
    g4plus) exe_pat='PCLink G4\+\\PCLink.exe' ;;
    g4)     exe_pat='PCLink G4\\PCLink.exe' ;;
    *) print -u2 "usage: ci-smoke.sh g4plus|g4"; exit 2 ;;
esac

BRIDGE_LOG=$out/bridge-$variant.log "$repo/scripts/pclink-g4" "$variant" >"$out/launcher-$variant.log" 2>&1 &
launcher=$!

fail=0
for i in {1..90}; do
    pgrep -f "$exe_pat" >/dev/null && break
    /bin/sleep 1
done
pgrep -f "$exe_pat" >/dev/null || { print "FAIL: PCLink ($variant) never started"; fail=1; }

# Give it time to hit the code paths that crashed under unpatched Rosetta.
/bin/sleep 45
if (( ! fail )); then
    if pgrep -f "$exe_pat" >/dev/null; then
        print "OK: PCLink ($variant) still running after 45 s"
    else
        print "FAIL: PCLink ($variant) exited"; fail=1
    fi
fi

serialcomm=$(WINEDEBUG=-all "$wine_bin/wine" reg query 'HKLM\HARDWARE\DEVICEMAP\SERIALCOMM' 2>/dev/null)
print -r -- "$serialcomm"
[[ $serialcomm == *Silabser0*COM9* ]] && print "OK: COM9 listed as Silabser0" || { print "FAIL: COM9 not in SERIALCOMM"; fail=1; }

screencapture -x "$out/screen-$variant.png" 2>/dev/null && print "screenshot: $out/screen-$variant.png"
grep -h -iE 'Exception frame|err:seh|unhandled exception' "$out"/launcher-$variant.log && { print "FAIL: crash in log"; fail=1; }

"$wine_bin/wineserver" -k 2>/dev/null
pkill -x cp210x-bridge 2>/dev/null
wait $launcher 2>/dev/null
exit $fail
