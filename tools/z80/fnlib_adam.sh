#!/bin/sh
# fnlib_adam.sh REPO TAG OUT -- fujinet-lib for the Coleco Adam, built with
# zsdcc from a clean export of TAG of REPO (a fujinet-lib checkout), as
# fnlib_h89.sh does for the H89: the released library is sccz80's, whose
# calls a zsdcc program cannot make. The bus is AdamNet's control blocks,
# the same under EOS and CP/M, so one library serves both:
# OUT/fujinet-adam-VERSION.lib and OUT/fujinet-adam_cpm-VERSION.lib.
# Changed: a command's failure. The library looks at bit 5 of the device's
# status, which a real Adam passes on; FujiNet Go Adam's core gives the low
# half of that byte twice over instead, so "connected" looks like "failed"
# and a failure like nothing at all. A byte with both halves the same is
# taken as saying nothing, and the network device is asked for its error
# code (adam_failed.c).
# Left out: wait.c, which halts until the VDP's interrupt (this program has
# it off). -SO2, not -SO3: z88dk's -SO3 peephole rules miscompile.
# OUT must be inside this repository: the compiler runs in the defoogi
# container, which sees nothing else.
set -e
repo=$1
tag=$2
out=$3
[ -n "$out" ] || { echo "usage: fnlib_adam.sh REPO TAG OUT" >&2; exit 1; }
version=${tag#v}
mkdir -p "$out"
find "${out:?}" -mindepth 1 -delete
mkdir -p "$out/export" "$out/src" "$out/obj"
git -C "$repo" archive "$tag" | tar -x -C "$out/export"
cp "$out"/export/common/*.c "$out"/export/bus/adam/* "$out/src/"
cp -r "$out/export/include" "$out/include"
cp "$out/export/bus/adam/fujinet-bus-adam.h" "$out/include/"
find "${out:?}/export" "${out:?}/include/cc65" -delete 2>/dev/null || true
find "${out:?}/src" -name wait.c -delete
cp "$(dirname "$0")/adam_failed.c" "$out/src/"
sed -i -e 's/|| dcb->dev_status & ADAM_STATUS_CMD_FAILED)/|| adam_failed(dcb, device, fuji_cmd))/' \
    -e 's/^static uint8_t fb_packet\[.*$/&\nbool adam_failed(DCB *dcb, uint8_t device, uint8_t cmd);/' "$out/src/fujinet-bus-adam.c"
[ "$(grep -c adam_failed "$out/src/fujinet-bus-adam.c")" = 2 ] || {
    echo "fnlib_adam.sh: the failure check not patched" >&2; exit 1; }
cmds=
objs=
for file in "$out"/src/*.c; do
    obj="$out/obj/$(basename "$file").o"
    objs="$objs $obj"
    cmds="$cmds zcc +coleco -subtype=adam -compiler=sdcc -SO2 -D__ADAM__ -I$out/include -I$out/src -c -o $obj $file || exit 1;"
done
defoogi sh -c "$cmds z80asm -x$out/fujinet-adam-$version.lib $objs"
cp "$out/fujinet-adam-$version.lib" "$out/fujinet-adam_cpm-$version.lib"
cp "$out"/include/*.h "$out"/          # MekkoGX looks for the headers beside the library
echo "$tag" > "$out/VERSION"
ls -l "$out"/*.lib
