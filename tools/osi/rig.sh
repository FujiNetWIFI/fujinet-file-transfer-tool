#!/usr/bin/env bash
# rig.sh -- the Challenger 1P build live: FujiNet Go OSI's emulated C1P, its
# card and its FujiNet in one process (tools/osi/rig/mkprobe.py), in a
# network namespace of its own, in real time.
#
#   tools/osi/rig.sh STEPS OUTDIR
#
# ASIS: a program disk to use as it is (a published one).
# LAYOUT: 24 (default) or 48. COLOR=1: with the 630's color. DISK2: an OS-65D
# disk for drive B. SD: a directory copied to the FujiNet's card. EXTRA: a
# command run in the namespace first (a server for the tests). In STEPS
# "@/" is OUTDIR/ and "@name@" a C symbol's address. After the run OUTDIR
# has the shots, run.log, and card/ (with both disks as they were left).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
STEPS=$(realpath "$1")
OUT=$(realpath -m "$2")
OSI=${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}
LAYOUT=${LAYOUT:-24}
PROBE=$HERE/build/osirig/osiprobe
if [ ! -x "$PROBE" ] || [ "$HERE/tools/osi/rig/mkprobe.py" -nt "$PROBE" ]; then
    mkdir -p "$(dirname "$PROBE")"
    python3 -I "$HERE/tools/osi/rig/mkprobe.py" "$OSI" "$PROBE"
fi
[ "$LAYOUT" = 48 ] && disk=$HERE/r2r/osic1p/ft-48.65d || disk=$HERE/r2r/osic1p/ft.65d
disk=${ASIS:-$disk}
mkdir -p "$OUT"
find "${OUT:?}" -mindepth 1 -delete
card=$OUT/data/fujinet/SD
mkdir -p "$card/FujiNet" "$OUT/config"
ln -s data/fujinet/SD "$OUT/card"
[ -n "${SD:-}" ] && cp -a "$SD/." "$card/"
cp "$disk" "$card/ft.65d"
mounts="[Mount1]\r\nhostslot=1\r\npath=/ft.65d\r\nmode=r\r\n"
if [ -n "${DISK2:-}" ]; then
    cp "$DISK2" "$card/data.65d"
    mounts="$mounts\r\n[Mount2]\r\nhostslot=1\r\npath=/data.65d\r\nmode=w\r\n"
fi
printf "[General]\r\ndevicename=FujiNet\r\nconfigenabled=0\r\nboot_mode=0\r\n\r\n[WiFi]\r\nenabled=1\r\nSSID=Dummy Cafe\r\n\r\n[Host1]\r\ntype=SD\r\nname=SD\r\n\r\n[BOIP]\r\nenabled=1\r\nhost=127.0.0.1\r\nport=11528\r\n\r\n$mounts" > "$OUT/data/fujinet/fnconfig.ini"
python3 -I - "$HERE/build/osic1p/ft-$LAYOUT/ft.lbl" "$STEPS" "$OUT" <<'PY'
import re, sys
syms = dict((name, addr) for addr, name in re.findall(r"^al\s+([0-9A-F]+)\s+\._(\S+)", open(sys.argv[1]).read(), re.M))
text = """; CONFIG first: its ESC mounts both drives and boots A
wait "D/C/W/M" 20
sleep 1
type D
wait "HOST SLOTS" 40
sleep 1
key ESC 0.3
wait "LOADING" 30
sleep 1
program %s %s
settle
; (small letters)
key "SHIFT LOCK"
""" % (syms["kbd_idle"], syms["kbd_taken"]) + open(sys.argv[2]).read()
text = text.replace("@/", sys.argv[3] + "/")
open(sys.argv[3] + "/steps", "w").write(re.sub(r"@(\w+)@", lambda found: syms[found.group(1)], text))
PY
PREFS=$(( (LAYOUT == 48 ? 1 : 0) + (${COLOR:-0} ? 2 : 0) ))
export OUT PROBE PREFS EXTRA=${EXTRA:-} LIB=$OSI/tools/fujinet/work/out/libfujinet.so
unshare -rn bash -c '
    ip link set lo up
    extra=
    trap "kill \$extra 2>/dev/null; true" EXIT
    if [ -n "$EXTRA" ]; then bash -c "exec $EXTRA" > "$OUT/extra.log" 2>&1 & extra=$!; sleep 1; fi
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy timeout -s KILL 900 "$PROBE" --config "$OUT/config" \
        --data "$OUT/data" --fujinet-lib "$LIB" --set card_prefs="$PREFS" --set enable_gamepad=0 \
        --set enable_audio=0 --steps "$OUT/steps" > "$OUT/run.log" 2> "$OUT/err.log" || true
'
grep -a "^PASS\|^FAIL" "$OUT/run.log" | tail -2
for name in "$OUT"/*.ppm; do
    [ -e "$name" ] || continue
    magick "$name" -filter point -resize 768x576! "${name%.ppm}.png" && rm "$name"
done
exit 0
