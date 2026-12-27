#!/bin/sh
# fnlib_h89.sh REPO TAG OUT -- fujinet-lib for the Heathkit H89, built with
# zsdcc (this program's compiler there) from a clean export of TAG of REPO,
# a fujinet-lib checkout: OUT/fujinet-h89-cpm-VERSION.lib and
# OUT/fujinet-h89-hdos-VERSION.lib (they differ in where the system keeps
# its 2 ms tick counter), and the headers in OUT and OUT/include. The
# released H89 libraries are built with sccz80, whose calls a zsdcc program
# cannot make.
#
# As FujiNet Golf and FujiBarrage build it (their tools/z80), with their
# fixes to the copies:
#   - fujiversal.h has a static copy of a table the headers declare extern
#     (sccz80 lets that pass, zsdcc does not): it goes;
#   - a URL or path is sent with its NUL (strlen + 1): the card takes the
#     string without a length, and a short one after a long one ran on into
#     what was left of the long one;
# and one of this program's: the card's port (portio.c, port_slip.c) and
# the packet checksum are h89_port.asm, which says why.
# -SO2, not -SO3: z88dk's -SO3 peephole rules miscompile.
# OUT must be inside this repository: the compiler runs in the defoogi
# container, which sees nothing else.
set -e
repo=$1
tag=$2
out=$3
[ -n "$out" ] || { echo "usage: fnlib_h89.sh REPO TAG OUT" >&2; exit 1; }
version=${tag#v}
rm -rf "$out"
mkdir -p "$out/export" "$out/src" "$out/obj-cpm" "$out/obj-hdos"
git -C "$repo" archive "$tag" | tar -x -C "$out/export"
cp "$out"/export/common/*.c "$out"/export/bus/h89/* "$out"/export/bus/fujiversal/* "$out/src/"
cp -r "$out/export/include" "$out/include"
rm -rf "$out/include/cc65" "$out/export"
rm "$out/src/portio.c" "$out/src/port_slip.c"
cp "$(dirname "$0")/h89_port.asm" "$out/src/"
sed -i '/^static const uint8_t fuji_field_numbytes_table\[\]/d' "$out/src/fujiversal.h"
sed -i 's/^#define NETWORK_OPEN_LEN strlen(devicespec)$/#define NETWORK_OPEN_LEN (strlen(devicespec) + 1)/' \
    "$out/include/fujinet-network.h"
sed -i 's/^#define NETWORK_FS_LEN(devicespec) strlen(devicespec)$/#define NETWORK_FS_LEN(devicespec) (strlen(devicespec) + 1)/' \
    "$out/include/fujinet-network.h"
grep -q 'strlen(devicespec) + 1' "$out/include/fujinet-network.h" || {
    echo "fnlib_h89.sh: NETWORK_OPEN_LEN not patched" >&2; exit 1; }
# the checksum: the C one out, the assembly one's declaration in
sed -i -e '/^static uint16_t fuji_calc_checksum/,/^}/d' \
    -e 's/^static bool port_did_init = false;$/&\nextern uint16_t fuji_calc_checksum(const void *ptr, uint16_t len, uint16_t seed);/' \
    "$out/src/fuji_bus_call_portio.c"
grep -q '^extern uint16_t fuji_calc_checksum' "$out/src/fuji_bus_call_portio.c" &&
    ! grep -q '^static uint16_t fuji_calc_checksum' "$out/src/fuji_bus_call_portio.c" || {
    echo "fnlib_h89.sh: checksum not patched" >&2; exit 1; }
sed -i -e '/#include <stdio.h>/d' "$out"/src/*.c
cmds=
for sys in cpm hdos; do
    objs=
    asm=
    [ $sys = hdos ] && asm=-Ca-DHDOS
    for file in "$out"/src/*.c "$out"/src/*.asm; do
        obj="$out/obj-$sys/$(basename "$file").o"
        objs="$objs $obj"
        cmds="$cmds zcc +$sys -compiler=sdcc -SO2 -DBUILD_H89 -D__H89__ $asm -I$out/include -I$out/src -c -o $obj $file || exit 1;"
    done
    cmds="$cmds z80asm -x$out/fujinet-h89-$sys-$version.lib $objs || exit 1;"
done
defoogi sh -c "$cmds"
cp "$out"/include/*.h "$out"/          # MekkoGX looks for the headers beside the library
echo "$tag" > "$out/VERSION"
ls -l "$out"/*.lib
