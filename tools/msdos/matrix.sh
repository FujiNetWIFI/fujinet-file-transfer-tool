#!/usr/bin/env bash
# matrix.sh -- FT.EXE's live tests: each scenario in its own rig, all at
# once, then the files they should have left are checked.
#
#   tools/msdos/matrix.sh [SCENARIO...]     (default: all)
#
# copy, dirs, swap (and the terminal), tnfs (against a tnfsd of the rig's
# own), mono (a monochrome adapter), nofn (no FUJINET.SYS) and tour (every
# screen, for the contact sheet). Results and screenshots:
# build/rig-out/pc-<scenario>/. Needs the build (`defoogi make msdos`),
# MAME with the IBM PC's ROMs, and the rig's fujinet-pc.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$HERE/build/rig-work-pc
OUT=$HERE/build/rig-out
ALL="copy dirs swap tnfs mono nofn tour"
RUN=${*:-$ALL}

rm -rf "$WORK"; mkdir -p "$WORK/disk" "$WORK/card/games" "$WORK/card/many" "$WORK/card/lots" "$WORK/card/tree/deep/deeper"
fill() { python3 -c "
import sys, random
random.seed(sys.argv[2])
open(sys.argv[1], 'wb').write(bytes(random.randrange(256) for _ in range(int(sys.argv[3]))))" "$1" "$(basename "$1")" "$2"; }
fill "$WORK/disk/empty.dat" 0;   fill "$WORK/disk/game.com" 3000
fill "$WORK/disk/letter.txt" 700; fill "$WORK/disk/notes.txt" 1500
fill "$WORK/disk/one.bin" 1;     fill "$WORK/disk/s125.bin" 125
fill "$WORK/disk/s126.bin" 126
fill "$WORK/card/readme.txt" 300
fill "$WORK/card/games/jumpman.xex" 9000
fill "$WORK/card/games/Alley Cat (1983)(Synapse).atr" 5000
fill "$WORK/card/tree/top.dat" 2000
fill "$WORK/card/tree/deep/one.bin" 1023
fill "$WORK/card/tree/deep/deeper/two.bin" 4000
for num in $(seq -w 1 800); do fill "$WORK/card/lots/Sample File $num (disk image).atr" $((10#$num * 3)); done
mkdir -p "$WORK/tnfs" && cp -a "$WORK/card/games" "$WORK/card/tree" "$WORK/card/readme.txt" "$WORK/tnfs/"

mkdir -p "$OUT"
pids=
for name in $RUN; do
    extra=; mamex=; nofn=; dips=; script=$name
    case "$name" in
        copy|dirs|tour) ;;
        swap)  extra="python3 $HERE/tools/atari/echo.py" ;;
        tnfs)  extra="/usr/local/sbin/tnfsd $WORK/tnfs" ;;
        mono)  mamex="-isa1 mda"; dips=":mb:DSW0,48,32,48"; script=plain ;;
        nofn)  nofn=1; script=plain ;;
        *) echo "unknown scenario: $name" >&2; exit 1 ;;
    esac
    ( FILES=$WORK/disk SD=$WORK/card RIG=$HERE/build/rig-msdos-$name EXTRA=$extra MAMEX=$mamex DIPS=$dips \
      NOFN=$nofn "$HERE/tools/msdos/rig.sh" "$HERE/tools/msdos/scripts/$script.txt" "$OUT/pc-$name" \
      > "$OUT/pc-$name.log" 2>&1 ) &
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
    mcopy -n -i "$1" "::$2" "$WORK/got.tmp" >/dev/null 2>&1 && cmp -s "$WORK/got.tmp" "$3"
}
gone() { ! mdir -i "$1" "::$2" >/dev/null 2>&1; }
ran() { grep -q DGROUP "$OUT/pc-$1.log" && ! grep -q "STUCK\|TIMEOUT\|NOKEY" "$OUT/pc-$1.log"; }

for name in $RUN; do
    echo "$name"
    o=$OUT/pc-$name
    check "the script ran to its end" ran "$name"
    case "$name" in
    copy)
        for f in one.bin s125.bin s126.bin empty.dat; do
            check "disk to card: $f" cmp -s "$WORK/disk/$f" "$o/sd/$(echo $f | tr a-z A-Z)"
        done
        check "untagged file stayed home" test ! -e "$o/sd/GAME.COM"
        check "card to disk, long name to 8.3" on_disk "$o/a.img" ALLEYCAT.ATR "$WORK/card/games/Alley Cat (1983)(Synapse).atr"
        check "card to card" cmp -s "$WORK/card/games/jumpman.xex" "$o/sd/tree/jumpman.xex"
        check "disk to disk" on_disk "$o/b.img" LETTER.TXT "$WORK/disk/letter.txt"
        check "move: arrived" cmp -s "$WORK/disk/notes.txt" "$o/sd/games/NOTES.TXT"
        check "move: left the disk" gone "$o/a.img" NOTES.TXT
        check "delete" gone "$o/a.img" GAME.COM
        check "rename" on_disk "$o/a.img" MEMO.TXT "$WORK/disk/letter.txt"
        ;;
    dirs)
        check "file out of a directory, as a tree" cmp -s "$WORK/card/readme.txt" "$o/sd/many/STUFF/README.TXT"
        check "tree in: top" on_disk "$o/a.img" TREE/TOP.DAT "$WORK/card/tree/top.dat"
        check "tree in: second level" on_disk "$o/a.img" TREE/DEEP/ONE.BIN "$WORK/card/tree/deep/one.bin"
        check "tree in: third level" on_disk "$o/a.img" TREE/DEEP/DEEPER/TWO.BIN "$WORK/card/tree/deep/deeper/two.bin"
        check "directory and its file deleted" gone "$o/a.img" STUFF
        ;;
    swap)
        check "800 entries listed" grep -q " 800 " "$o/swap-1-lots.txt"
        check "the last entry comes back" grep -q "Sample File 800" "$o/swap-2-end.txt"
        check "the swap file was made" test -s "$o/sd/FujiNet/ft/swap"
        check "the terminal shows the server's words" grep -q "You said: HELLO" "$o/term-3-echo.txt"
        ;;
    tnfs)
        g=$WORK/tnfs/games
        check "TNFS to disk" on_disk "$o/a.img" JUMPMAN.XEX "$WORK/card/games/jumpman.xex"
        check "disk to TNFS" cmp -s "$WORK/disk/game.com" "$g/GAME.COM"
        check "rename on TNFS" cmp -s "$WORK/card/games/Alley Cat (1983)(Synapse).atr" "$g/cat.atr"
        check "rename took the old name away" test ! -e "$g/Alley Cat (1983)(Synapse).atr"
        check "delete on TNFS, by tag" test ! -e "$g/jumpman.xex"
        check "new directory on TNFS" test -d "$g/made here"
        ;;
    nofn)
        check "both panes are local" bash -c "[ \$(grep -o 'A:' '$o/plain-1-start.txt' | wc -l) -ge 2 ]"
        ;;
    tour)
        python3 "$HERE/tools/msdos/sheet.py" "$o/sheet.png" "$o"/[0-9]*.png
        ;;
    esac
done
[ $bad = 0 ] && echo "all passed" || echo "FAILED"
exit $bad
