#!/usr/bin/env bash
# mkdisks.sh -- bootable Atari disks with the program on them, from DOS
# disks you have (the DOSes are not this project's to give away).
#
#   tools/atari/mkdisks.sh [OUTDIR]         (default r2r/atari)
#
# DOSDIR ($HOME/Workspace/DOS) holds "Atari DOS 2.5.atr" and "MyDOS
# 4.53.atr". Each is copied, emptied of all but the DOS itself, and given
# the program and FT.OVL:
#   ft-dos25.atr   boots DOS 2.5 and runs the program (as AUTORUN.SYS)
#   ft-mydos.atr   boots MyDOS and runs the program (as FT.AR0)
# Under SpartaDOS copy FT.COM and FT.OVL to a disk and type FT.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-$HERE/r2r/atari}
DOSDIR=${DOSDIR:-$HOME/Workspace/DOS}
ATRTOOL=${ATRTOOL:-$HOME/Workspace/atari-tools/atr}
PROG=$HERE/r2r/atari

make_disk() {   # make_disk IMAGE OUT.atr NAME-ON-DISK
    local name
    cp "$DOSDIR/$1" "$2"
    chmod u+w "$2"
    "$ATRTOOL" "$2" ls -a1 | while read -r name; do
        case "$name" in
            dos.sys|dup.sys|"") ;;
            *) "$ATRTOOL" "$2" rm "$name" >/dev/null ;;
        esac
    done
    # what the deleted files held goes too: zeros over all the free sectors
    head -c $(( $("$ATRTOOL" "$2" free | grep -o '[0-9]*' | head -1) * 125 )) /dev/zero > "$2.zero"
    "$ATRTOOL" "$2" put "$2.zero" zero.tmp >/dev/null
    "$ATRTOOL" "$2" rm zero.tmp >/dev/null
    rm "$2.zero"
    "$ATRTOOL" "$2" put "$PROG/ft.com" "$3" >/dev/null
    "$ATRTOOL" "$2" put "$PROG/FT.OVL" ft.ovl >/dev/null
    python3 - "$2" <<'PY'
import sys
# and their names: the directory's entries after the last one in use
disk = bytearray(open(sys.argv[1], "rb").read())
first, last = 16 + 360 * 128, 0
for num in range(64):
    if disk[first + 16 * num] & 0x7F:
        last = num + 1
disk[first + 16 * last:first + 1024] = bytes(1024 - 16 * last)
open(sys.argv[1], "wb").write(disk)
PY
    echo "$2"
}

mkdir -p "$OUT"
make_disk "Atari DOS 2.5.atr" "$OUT/ft-dos25.atr" autorun.sys
make_disk "MyDOS 4.53.atr" "$OUT/ft-mydos.atr" ft.ar0
