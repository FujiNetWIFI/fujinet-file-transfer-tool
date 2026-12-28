#!/bin/sh
# fnlib_nio.sh REPO OUT -- fujinet-nio-lib for FT.EXE: builds REPO's (a
# fujinet-nio-lib checkout's) msdos-f5 library, the one that goes through
# FUJINET.SYS, and copies it and the headers to OUT, where the defoogi
# container can see them. Needs Open Watcom.
set -e
repo=$1
out=$2
[ -n "$out" ] || { echo "usage: fnlib_nio.sh REPO OUT" >&2; exit 1; }
grep -q fn_file_rename "$repo/include/fujinet-nio.h" || {
    echo "fnlib_nio.sh: $repo has no fn_file_rename: a newer fujinet-nio-lib is needed" >&2; exit 1; }
make -C "$repo" msdos-f5
rm -rf "$out"
mkdir -p "$out/include"
cp "$repo"/include/*.h "$out/include/"
cp "$repo/build/fujinet-nio-msdos-f5.lib" "$out/"
