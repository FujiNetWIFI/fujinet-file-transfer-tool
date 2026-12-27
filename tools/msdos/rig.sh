#!/usr/bin/env bash
# rig.sh -- FT.EXE live: MAME's IBM PC booting DOS 2.1 with FUJINET.SYS on
# COM1, its null modem a socket to a copy of fujinet-pc (the RS232 build),
# in a network namespace of their own.
#
#   tools/msdos/rig.sh SCRIPT OUTDIR
#
# SCRIPT is tools/msdos/dossim.py's. FILES: a directory whose files go on
# the boot disk, A:. B: is an empty 360K disk. SD: a directory copied to
# the FujiNet's SD card. EXTRA: a command run in the namespace first (a
# server for the tests). MAMEX: more MAME arguments, DIPS: switch
# settings (MAMEX="-isa1 mda" DIPS=":mb:DSW0,48,32,48": a monochrome
# screen). NOFN=1: boot without FUJINET.SYS. FNSYS: the FUJINET.SYS put
# on the boot disk (the boot image's own asks the FujiNet to send again in
# a way current firmware does not answer). After the run
# OUTDIR holds the shots (.png and .txt), a.img and b.img as the run left
# them, and sd/, the card.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-msdos}")
FNPC=${FNPC:-$HERE/_cache/fnpc-src/build-rs232/dist}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
FNSYS=${FNSYS:-$HOME/Workspace/fujinet-go-msdos-desktop/tools/disks/fujinet-msdos/FUJINET.SYS}
BOIP=${BOIP:-1989}
BAUD=${BAUD:-115200}
EXE=${EXE:-$HERE/r2r/msdos/ft.exe}
MAP=${MAP:-$HERE/build/ft-msdos.map}
mkdir -p "$RIG" "$OUT"
rm -rf "$OUT/sd" "$OUT"/*.png "$OUT"/*.txt

rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp "$FNPC/fujinet" "$RIG/fn/"
cp -a "$FNPC/data" "$RIG/fn/"
[ -n "${SD:-}" ] && cp -a "$SD"/. "$RIG/fn/SD/"
python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" "$BAUD" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive", "BOIP", "Serial") or sec.startswith("Mount"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    out.append(line)
out += ["", "[BOIP]", "enabled=1", "host=127.0.0.1", "port=" + sys.argv[3],
        "", "[Serial]", "port=", "baud=" + sys.argv[4]]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY

# the boot disk's CONFIG.SYS, and an empty disk for B:
cp "$BOOT" "$RIG/boot.img"; chmod u+w "$RIG/boot.img"
if [ -n "${NOFN:-}" ]; then
    mdel -i "$RIG/boot.img" ::CONFIG.SYS 2>/dev/null || true
else
    printf 'DEVICE=FUJINET.SYS FUJI_PORT=1 FUJI_BPS=%s\r\n' "$BAUD" > "$RIG/config.sys"
    mcopy -o -i "$RIG/boot.img" "$RIG/config.sys" ::CONFIG.SYS
    [ -f "$FNSYS" ] && mcopy -o -i "$RIG/boot.img" "$FNSYS" ::FUJINET.SYS
fi
rm -f "$RIG/b.img"
dd if=/dev/zero of="$RIG/b.img" bs=1024 count=360 2>/dev/null
mformat -i "$RIG/b.img" -f 360
files=
if [ -n "${FILES:-}" ]; then
    for f in "$FILES"/*; do files="$files:$f"; done
fi

export RIG OUT HERE SCRIPT EXE MAP BOIP BAUD files
export EXTRA=${EXTRA:-} MAMEX=${MAMEX:-} NOFN=${NOFN:-} MAXSECS=${MAXSECS:-600}
export DOSSIM_DIPS=${DIPS:-}
unshare -rn bash -c '
    ip link set lo up
    extra=
    fn=
    if [ -z "$NOFN" ]; then
        ( cd "$RIG/fn" && exec ./fujinet -c fnconfig.ini -s SD > "$OUT/fujinet.log" 2>&1 ) &
        fn=$!
    fi
    trap "kill $fn \$extra 2>/dev/null; true" EXIT
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & extra=$!; fi
    if [ -z "$NOFN" ]; then
        for i in $(seq 40); do ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
        export DOSSIM_FUJINET=127.0.0.1:$BOIP
    fi
    DOSSIM_BOOT="$RIG/boot.img" DOSSIM_BAUD=$BAUD DOSSIM_FILES="$files" DOSSIM_FLOP2="$RIG/b.img" \
    DOSSIM_MAMEARGS="$MAMEX" DOSSIM_SECONDS=$MAXSECS \
        python3 "$HERE/tools/msdos/dossim.py" "$EXE" "$MAP" "$SCRIPT" "$OUT"
'
cp "$RIG/b.img" "$OUT/b.img"
[ -d "$RIG/fn/SD" ] && cp -a "$RIG/fn/SD" "$OUT/sd"
exit 0
