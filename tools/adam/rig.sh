#!/usr/bin/env bash
# rig.sh -- the Adam builds live: adamcore (adamrig) and FujiNet-PC, in a
# network namespace of their own.
#
#   tools/adam/rig.sh SCRIPT OUTDIR
#
# BOOT: the medium in the FujiNet's first drive, which EOS boots; DISK2: one
# for its second. SD: a directory copied to the FujiNet's SD card. MAP: the
# program's (z88dk's). EXTRA: a command run in the namespace first (a server
# for the tests). SCRIPT is adamrig's. After the run OUTDIR has the shots,
# run.log, and card/ (the card, with both media as the run left them).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
FNPC=${FNPC:-$HERE/_cache/fnpc-src/build-adam/dist}
MAP=${MAP:-/dev/null}
make -s -C "$HERE/tools/adam" adamrig
mkdir -p "$OUT"
find "${OUT:?}" -mindepth 1 -delete
mkdir -p "$OUT/fn/SD/FujiNet"
cp -a "$FNPC/fujinet" "$FNPC/data" "$OUT/fn/"
ln -s fn/SD "$OUT/card"
[ -n "${SD:-}" ] && cp -a "$SD/." "$OUT/fn/SD/"
ext=${BOOT##*.}
cp "$BOOT" "$OUT/fn/SD/boot.$ext"
mounts="[Mount1]\r\nhostslot=1\r\npath=/boot.$ext\r\nmode=w\r\n"
if [ -n "${DISK2:-}" ]; then
    ext=${DISK2##*.}
    cp "$DISK2" "$OUT/fn/SD/disk2.$ext"
    mounts="$mounts\r\n[Mount2]\r\nhostslot=1\r\npath=/disk2.$ext\r\nmode=w\r\n"
fi
printf "[General]\r\ndevicename=FujiNet\r\nconfigenabled=0\r\nboot_mode=0\r\nprinter_enabled=1\r\n\r\n[WiFi]\r\nenabled=1\r\nSSID=Dummy Cafe\r\n\r\n[Host1]\r\ntype=SD\r\nname=SD\r\n\r\n$mounts\r\n[BOIP]\r\nenabled=1\r\nhost=127.0.0.1\r\nport=9990\r\n" > "$OUT/fn/fnconfig.ini"

export HERE SCRIPT OUT MAP EXTRA=${EXTRA:-}
unshare -rn bash -c '
    ip link set lo up
    pids=
    trap "kill \$pids 2>/dev/null; true" EXIT
    if [ -n "$EXTRA" ]; then bash -c "exec $EXTRA" > "$OUT/extra.log" 2>&1 & pids=$!; sleep 1; fi
    "$HERE/tools/adam/adamrig" "$MAP" "$SCRIPT" "$OUT" > "$OUT/run.log" 2>&1 &
    emu=$!
    for try in $(seq 40); do ss -ltn | grep -q ":9990 " && break; sleep 0.1; done
    ( cd "$OUT/fn" && exec ./fujinet -c fnconfig.ini -s SD -u http://127.0.0.1:8031 ) > "$OUT/fn.log" 2>&1 &
    pids="$pids $!"
    wait $emu || true
    sleep 0.5
'
grep "STUCK\|DONE\|GUARD\|adamrig:" "$OUT/run.log" | tail -5
python3 - "$OUT" <<'EOP'
import glob, os, sys
from PIL import Image
for name in glob.glob(os.path.join(sys.argv[1], "*.ppm")):
    pic = Image.open(name)
    pic.resize((pic.size[0] * 2, pic.size[1] * 2), Image.NEAREST).save(name[:-4] + ".png")
    os.remove(name)
EOP
exit 0
