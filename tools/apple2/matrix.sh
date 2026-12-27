#!/usr/bin/env bash
# matrix.sh -- FT.SYSTEM's live tests: each scenario in its own rig, all at
# once, then the files they should have left are checked.
#
#   tools/apple2/matrix.sh [SCENARIO...]     (default: all)
#
# copy, dirs, swap (and the terminal), tnfs (against a tnfsd of the rig's
# own), iiplus (a II+: 40 columns, capitals), iie (a //e without
# MouseText) and tour (every screen, for the contact sheet). Results and
# screenshots: build/rig-out/a2-<scenario>/. Needs the build (`defoogi make
# apple2`), AppleCommander (ac, acx) and a built fujinet-go-apple2-desktop.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$HERE/build/rig-work-a2
OUT=$HERE/build/rig-out
ALL="copy dirs swap tnfs iiplus iie tour"
RUN=${*:-$ALL}
S=$HERE/tools/apple2/scripts

rm -rf "$WORK"; mkdir -p "$WORK/disk" "$WORK/card/games" "$WORK/card/many" "$WORK/card/lots" "$WORK/card/tree/deep/deeper"
fill() { python3 -c "
import sys, random
random.seed(sys.argv[2])
open(sys.argv[1], 'wb').write(bytes(random.randrange(256) for _ in range(int(sys.argv[3]))))" "$1" "$(basename "$1" | cut -d'#' -f1)" "$2"; }
fill "$WORK/disk/game.bin#062000" 3000; fill "$WORK/disk/hello#fc0801" 200
fill "$WORK/disk/letter.txt#040000" 700; fill "$WORK/disk/notes.txt#040000" 1500
fill "$WORK/disk/one.bin" 1;     fill "$WORK/disk/s125.bin" 125
fill "$WORK/disk/s126.bin" 126
fill "$WORK/card/readme.txt" 300
fill "$WORK/card/PROG#FF2000" 2222
fill "$WORK/card/games/jumpman.xex" 9000
fill "$WORK/card/games/Alley Cat (1983)(Synapse).atr" 5000
fill "$WORK/card/tree/top.dat" 2000
fill "$WORK/card/tree/deep/one.bin" 1023
fill "$WORK/card/tree/deep/deeper/two.bin" 4000
for num in $(seq -w 1 800); do fill "$WORK/card/lots/Sample File $num (disk image).atr" $((10#$num * 3)); done
mkdir -p "$WORK/tnfs" && cp -a "$WORK/card/games" "$WORK/card/tree" "$WORK/card/readme.txt" "$WORK/tnfs/"
cat "$S/old-boot.txt" "$S/plain.txt" > "$WORK/plain.txt"

mkdir -p "$OUT"
pids=
for name in $RUN; do
    extra=; machine="Enhanced Apple //e"; fast=1; script=$S/$name.txt
    case "$name" in
        copy|dirs|tour) ;;
        swap)   extra="python3 $HERE/tools/atari/echo.py"; fast= ;;
        tnfs)   extra="/usr/local/sbin/tnfsd $WORK/tnfs" ;;
        iiplus) machine="Apple ][+"; script=$WORK/plain.txt ;;
        iie)    machine="Apple //e"; script=$WORK/plain.txt ;;
        *) echo "unknown scenario: $name" >&2; exit 1 ;;
    esac
    ( FILES=$WORK/disk SD=$WORK/card RIG=$HERE/build/rig-apple2-$name EXTRA=$extra FAST=$fast \
      A2MACHINE=$machine "$HERE/tools/apple2/rig.sh" "$script" "$OUT/a2-$name" \
      > "$OUT/a2-$name.log" 2>&1 ) &
    pids="$pids $!"
done
wait $pids

bad=0
check() {   # check WHAT COMMAND...
    local what=$1; shift
    if "$@" >/dev/null 2>&1; then echo "  ok    $what"; else echo "  FAIL  $what"; bad=1; fi
}
on_disk() {  # on_disk IMAGE NAME LOCAL: the disk's file is the local one
    rm -f "$WORK/got.tmp"
    ac -g "$1" "$2" > "$WORK/got.tmp" 2>/dev/null && cmp -s "$WORK/got.tmp" "$3"
}
kind() {    # kind IMAGE NAME TYPE AUX: the file's ProDOS type and auxiliary type
    ac -ll "$1" | grep -q "^[* ] $2 .* $3 .*\$$4 "
}
gone() { ! ac -ll "$1" | grep -q "^[* ] $2 "; }
ran() { grep -q "^done" "$OUT/a2-$1/a2rig.out" && ! grep -q "STUCK\|TIMEOUT" "$OUT/a2-$1/a2rig.out"; }

for name in $RUN; do
    echo "$name"
    o=$OUT/a2-$name
    d=$WORK/disk
    check "the script ran to its end" ran "$name"
    case "$name" in
    copy)
        check "disk to card: ONE.BIN" cmp -s "$d/one.bin" "$o/sd/ONE.BIN"
        check "disk to card: S125.BIN" cmp -s "$d/s125.bin" "$o/sd/S125.BIN"
        check "disk to card: S126.BIN" cmp -s "$d/s126.bin" "$o/sd/S126.BIN"
        check "disk to card: a BIN with an address takes it along" cmp -s "$d/game.bin#062000" "$o/sd/GAME.BIN#062000"
        check "disk to card: a text file needs nothing added" test ! -e "$o/sd/games/NOTES.TXT#040000"
        check "disk to card: a BASIC program takes its type along" cmp -s "$d/hello#fc0801" "$o/sd/HELLO#FC0801"
        check "untagged file stayed home" test ! -e "$o/sd/NOTES.TXT"
        check "card to disk, long name to ProDOS's" on_disk "$o/ft.po" ALLEY.CAT.1.ATR "$WORK/card/games/Alley Cat (1983)(Synapse).atr"
        check "card to card" cmp -s "$WORK/card/games/jumpman.xex" "$o/sd/tree/jumpman.xex"
        check "card to disk: a typed name's bytes" on_disk "$o/ft.po" PROG "$WORK/card/PROG#FF2000"
        check "card to disk: a typed name's type" kind "$o/ft.po" PROG SYS 2000
        check "disk to disk" on_disk "$o/work.po" LETTER.TXT "$d/letter.txt#040000"
        check "disk to disk keeps the type" kind "$o/work.po" LETTER.TXT TXT 0000
        check "move: arrived" cmp -s "$d/notes.txt#040000" "$o/sd/games/NOTES.TXT"
        check "move: left the disk" gone "$o/ft.po" NOTES.TXT
        check "delete" gone "$o/ft.po" S126.BIN
        check "rename" on_disk "$o/ft.po" MEMO.TXT "$d/letter.txt#040000"
        ;;
    dirs)
        check "file out of a directory, as a tree" cmp -s "$WORK/card/readme.txt" "$o/sd/many/STUFF/README.TXT"
        check "tree in: top" on_disk "$o/ft.po" TREE/TOP.DAT "$WORK/card/tree/top.dat"
        check "tree in: second level" on_disk "$o/ft.po" TREE/DEEP/ONE.BIN "$WORK/card/tree/deep/one.bin"
        check "tree in: third level" on_disk "$o/ft.po" TREE/DEEP/DEEPER/TWO.BIN "$WORK/card/tree/deep/deeper/two.bin"
        check "directory and its file deleted" gone "$o/ft.po" STUFF
        ;;
    swap)
        check "800 entries listed" grep -q " 80[01] " "$o/swap-1-lots.txt"
        check "tagged by wildcard" grep -q "\*23[0-9]" "$o/swap-2-tagged.txt"
        check "the swap file was made" test -s "$o/sd/FujiNet/ft/swap"
        check "the terminal shows the server's words" grep -q "You said: HELLO" "$o/term-3-echo.txt"
        check "back in the terminal, the line is still up" grep -q "You said: AGAIN" "$o/term-5-back.txt"
        ;;
    tnfs)
        g=$WORK/tnfs/games
        check "TNFS to disk" on_disk "$o/ft.po" JUMPMAN.XEX "$WORK/card/games/jumpman.xex"
        check "disk to TNFS" cmp -s "$d/game.bin#062000" "$g/GAME.BIN#062000"
        check "rename on TNFS" cmp -s "$WORK/card/games/Alley Cat (1983)(Synapse).atr" "$g/cat.atr"
        check "rename took the old name away" test ! -e "$g/Alley Cat (1983)(Synapse).atr"
        check "delete on TNFS, by tag" test ! -e "$g/jumpman.xex"
        check "new directory on TNFS" test -d "$g/made here"
        ;;
    iiplus)
        check "40 columns, capitals only" bash -c "! grep -q '[a-z]' '$o/plain-1-start.txt' && [ \$(head -1 '$o/plain-1-start.txt' | wc -c) -le 42 ]"
        ;;
    iie)
        check "80 columns" bash -c "[ \$(head -1 '$o/plain-1-start.txt' | wc -c) -ge 80 ]"
        ;;
    tour)
        python3 "$HERE/tools/apple2/sheet.py" "$o/sheet.png" "$o"/[0-9]*.png
        ;;
    esac
done
[ $bad = 0 ] && echo "all passed" || echo "FAILED"
exit $bad
