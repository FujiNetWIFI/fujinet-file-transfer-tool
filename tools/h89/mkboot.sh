#!/usr/bin/env bash
# mkboot.sh K OUT.h8d RIGDIR -- a Heath CP/M 2.2.04 boot disk for a system
# of K kilobytes, made on the emulated H89 from the 64K one the emulator
# comes with: MOVCPM17 K *, then SYSGEN onto it. After fujinet-h89's
# tests/make-62k-boot.sh.
set -euo pipefail
size=$1 out=$2 rig=$3
run=$rig/build/core/h89_session_run
[ -x "$run" ] || run=$rig/build-gnome/core/h89_session_run
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp "$rig/tools/disks/boot/cpm-2.2.04-64k.h8d" "$work/boot.h8d"
chmod u+w "$work/boot.h8d"
unshare -rn sh -c 'ip link set lo up; exec "$@"' sh \
    "$run" --roms "$rig/tools/roms" --home "$work/home" --warp --timeout 100 \
    --disk "h17:1=$work/boot.h8d" --until 'H:' --type 'B\r' --until 'A>' --wait 1000 \
    --prompt 'A>' --type "MOVCPM17 $size *\r" --wait 15000 \
    --prompt 'A>' --type 'SYSGEN\r' \
    --prompt 'SOURCE DRIVE NAME (OR RETURN TO SKIP):' --type '\r' \
    --prompt 'DESTINATION DRIVE NAME (OR RETURN TO REBOOT):' --type 'A' \
    --prompt 'DESTINATION ON A, THEN TYPE RETURN' --type '\r' \
    --until 'FUNCTION COMPLETE' > "$work/log" 2>&1 || { tail -20 "$work/log" >&2; exit 1; }
mkdir -p "$(dirname "$out")"
mv "$work/boot.h8d" "$out.$$" && mv "$out.$$" "$out"
