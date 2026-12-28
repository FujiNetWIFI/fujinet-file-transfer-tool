#!/usr/bin/env bash
# rig.sh -- the H89 build live: fujinet-go-h89-desktop's headless H89 with
# its FujiNet in process, in a network namespace of its own.
#
#   tools/h89/rig.sh SCRIPT OUTDIR
#
# Boots Heath CP/M 2.2.04 from drive A: and runs FT from a disk made here
# for drive B: with the program and FILES, a directory's files. OS=hdos:
# HDOS 2.0 from SY0:, the program and the files on SY1:. SD: a
# directory copied to the FujiNet's SD card. EXTRA: a command run in the
# namespace first (a server for the tests). ASIS: an image to use as it is
# for the program's disk (a published one). For CP/M, MEM=56: a system of
# that many K, made with MOVCPM17 and SYSGEN the first time and kept in
# build/rig-boot/; FNDISK=1: fujinet-h89's FNDISK is loaded first (from
# H89_TOOLS, its build directory); OVL: another file for FT.OVL, or "none". LIVE=1: real time (the
# terminal). SCRIPT is tools/h89/h89sim.py's. After the run OUTDIR holds
# the shots, a.h8d and b.h8d (the disks as the run left them) and sd/.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
OS=${OS:-cpm}
RIGDIR=${H89SIM_RIG:-$HOME/Workspace/fujinet-go-h89-desktop-main}
if [ "$OS" = hdos ]; then
    PROG=${PROG:-$HERE/r2r/h89-hdos/ft.abs}
    MAP=${MAP:-$HERE/r2r/h89-hdos/ft.map}
else
    PROG=${PROG:-$HERE/r2r/h89-cpm/ft.com}
    MAP=${MAP:-$HERE/r2r/h89-cpm/ft.map}
fi
mkdir -p "$OUT/disk"
find "${OUT:?}" -maxdepth 1 \( -name '*.png' -o -name '*.txt' \) -delete
find "${OUT:?}/disk" -mindepth 1 -delete
[ -d "$OUT/sd" ] && find "${OUT:?}/sd" -delete

work=$OUT/disk
if [ "$OS" = hdos ]; then
    # HDOS: a boot disk of the emulator's, as an .h8d, and for SY1: a data
    # disk with the program and the test files (tools/h89/hdosfs.py)
    python3 -I "$HERE/tools/h89/hdosfs.py" convert "$RIGDIR/tools/disks/boot/hdos-2.0.h17disk" "$work/boot.h8d" >/dev/null
    for name in TEST17.ABS TEST47.ABS BASIC.ABS; do     # (it comes full: room for the tests)
        python3 -I "$HERE/tools/h89/hdosfs.py" rm "$work/boot.h8d" "$name" >/dev/null
    done
    ( cd "$HERE" && defoogi python3 tools/h89/hdosfs.py blank "${work#"$HERE"/}/b.h8d" --label "FT" )
    python3 -I "$HERE/tools/h89/hdosfs.py" put "$work/b.h8d" "$PROG" --name FT.ABS
    if [ -n "${FILES:-}" ]; then
        for file in "$FILES"/*; do
            python3 -I "$HERE/tools/h89/hdosfs.py" put "$work/b.h8d" "$file" --name "$(basename "$file" | tr a-z A-Z)"
        done
    fi
    export H89SIM_OS=hdos H89SIM_BOOT=$work/boot.h8d
else
    # CP/M: drive B:'s disk with the program and the test files (Heath's
    # hz89 format)
    cp "$PROG" "$work/FT.COM"
    adds=
    OVL=${OVL:-$HERE/r2r/h89-cpm/FT.OVL}
    if [ "$OVL" != none ]; then cp "$OVL" "$work/FT.OVL"; adds="$adds -a FT.OVL"; fi
    if [ -n "${FNDISK:-}" ]; then
        cp "${H89_TOOLS:-$HOME/Workspace/fujinet-h89/build}/FNDISK.COM" "$work/FNDISK.COM"
        adds="$adds -a FNDISK.COM"
    fi
    if [ "${MEM:-64}" != 64 ]; then
        export H89SIM_BOOT=$HERE/build/rig-boot/cpm-$MEM.h8d
        [ -f "$H89SIM_BOOT" ] || "$HERE/tools/h89/mkboot.sh" "$MEM" "$H89SIM_BOOT" "$RIGDIR"
    fi
    if [ -n "${FILES:-}" ]; then
        for file in "$FILES"/*; do
            name=$(basename "$file" | tr a-z A-Z)
            cp "$file" "$work/$name"
            adds="$adds -a $name"
        done
    fi
    ( cd "$HERE" && defoogi sh -c "cd '${work#"$HERE"/}' && z88dk-appmake +cpmdisk -f hz89 --container raw --no-com-file -b FT.COM $adds -o b.h8d" >/dev/null )
    python3 "$HERE/tools/h89/cpm-dir-fixup.py" "$work/b.h8d"
fi

[ -n "${ASIS:-}" ] && cp "$ASIS" "$work/b.h8d"
export HERE SCRIPT OUT MAP
export EXTRA=${EXTRA:-} H89SIM_SD=${SD:-} H89SIM_LIVE=${LIVE:-} H89SIM_FNDISK=${FNDISK:-}
unshare -rn bash -c '
    ip link set lo up
    extra=
    trap "kill \$extra 2>/dev/null; true" EXIT
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & extra=$!; sleep 1; fi
    python3 "$HERE/tools/h89/h89sim.py" "$OUT/disk/b.h8d" "$MAP" "$SCRIPT" "$OUT" > "$OUT/run.log" 2>&1 || true
    grep -v "^\[fujinet\]" "$OUT/run.log" | grep "STUCK\|DONE\|STACK\|failed\|Error\|Traceback" | tail -5
'
cp "$OUT/home/boot.h8d" "$OUT/a.h8d"
cp "$OUT/home/b.h8d" "$OUT/b.h8d"
cp -a "$OUT/home/data/fujinet/SD" "$OUT/sd"
exit 0
