#!/usr/bin/env bash
# matrix.sh -- the H89 programs' live tests, under CP/M and under HDOS:
# each scenario in its own rig, all of one system's at once, then the
# files they should have left are checked.
#
#   tools/h89/matrix.sh [cpm|hdos] [SCENARIO...]     (default: both, all)
#
# copy, swap (and the terminal), tnfs (against a tnfsd of the rig's own),
# tree (whole directories) and tour (every screen, for the contact sheet). Results and screenshots:
# build/rig-out/h89-<system>-<scenario>/. Needs the builds (`make
# h89-fnlib`, then `defoogi make h89-cpm h89-hdos`), cpmtools, and a built
# fujinet-go-h89-desktop. rig.sh's MEM and FNDISK work here too.
#
# Files there are whole records (CP/M, 128 bytes) or sectors (HDOS, 256):
# a file copied in is its bytes and then ^Z (CP/M) or NUL (HDOS) to the
# end of the last, and that is what is checked. The scripts are CP/M's;
# for HDOS b: becomes sy1: and a: becomes sy0:.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$HERE/build/rig-work-h89
OUT=$HERE/build/rig-out
SYSTEMS="cpm hdos"
case "${1:-}" in cpm|hdos) SYSTEMS=$1; shift ;; esac
ALL="copy swap tnfs tree tour"
RUN=${*:-$ALL}
S=$HERE/tools/h89/scripts

fill() { python3 -c "
import sys, random
random.seed(sys.argv[2])
open(sys.argv[1], 'wb').write(bytes(random.randrange(256) for _ in range(int(sys.argv[3]))))" "$1" "$(basename "$1")" "$2"; }

fresh() {   # the files a system's scenarios start from
    mkdir -p "$WORK"
    find "${WORK:?}" -mindepth 1 -delete
    mkdir -p "$WORK/disk" "$WORK/card/games" "$WORK/card/many" "$WORK/card/lots" "$WORK/card/tree/deep" "$WORK/card/zz" "$WORK/scripts"
    fill "$WORK/disk/big.bin" 3072;  fill "$WORK/disk/game.com" 2816
    fill "$WORK/disk/letter.txt" 768; fill "$WORK/disk/notes.txt" 1536
    fill "$WORK/disk/one.bin" 256;   fill "$WORK/disk/two.bin" 512
    fill "$WORK/card/readme.txt" 300
    fill "$WORK/card/games/jumpman.xex" 9000
    fill "$WORK/card/games/Alley Cat (1983)(Synapse).atr" 5000
    fill "$WORK/card/tree/top.dat" 2000
    fill "$WORK/card/tree/deep/one.bin" 1023
    for num in $(seq -w 1 800); do fill "$WORK/card/lots/Sample File $num (disk image).atr" $((10#$num * 3)); done
    mkdir -p "$WORK/tnfs" && cp -a "$WORK/card/games" "$WORK/card/tree" "$WORK/card/readme.txt" "$WORK/tnfs/"
}

bad=0
check() {   # check WHAT COMMAND...
    local what=$1; shift
    if "$@" >/dev/null 2>&1; then echo "  ok    $what"; else echo "  FAIL  $what"; bad=1; fi
}
padded() {  # padded FILE: FILE's bytes, filled out as the system fills a file out
    python3 -c "
import sys
data = open(sys.argv[1], 'rb').read()
unit, byte = (256, b'\0') if sys.argv[2] == 'hdos' else (128, b'\x1a')
sys.stdout.buffer.write(data + byte * (-len(data) % unit))" "$1" "$sys"
}
on_disk() {  # on_disk IMAGE NAME LOCAL: the disk's file is the local one, filled out
    if [ "$sys" = hdos ]; then
        python3 -I "$HERE/tools/h89/hdosfs.py" get "$1" "$(echo "$2" | tr a-z A-Z)" -o "$WORK/got.tmp" >/dev/null 2>&1
    else
        ( cd "$HERE/tools/h89" && cpmcp -f hz89 "$1" "0:$2" "$WORK/got.tmp" ) 2>/dev/null
    fi && padded "$3" | cmp -s - "$WORK/got.tmp"
}
gone() {    # gone IMAGE NAME: the disk has no such file
    if [ "$sys" = hdos ]; then
        ! python3 -I "$HERE/tools/h89/hdosfs.py" get "$1" "$(echo "$2" | tr a-z A-Z)" -o "$WORK/gone.tmp" >/dev/null 2>&1
    else
        ! ( cd "$HERE/tools/h89" && cpmls -f hz89 "$1" ) | grep -qix "$2"
    fi
}
ran() { grep -q "^DONE" "$1/run.log" && ! grep -q "STUCK\|step failed" "$1/run.log"; }

mkdir -p "$OUT"
for sys in $SYSTEMS; do
    fresh
    pids=
    for name in $RUN; do
        # (real time: run faster, the FujiNet's answers come too late for the H89)
        extra=
        case "$name" in
            copy|tree|tour) ;;
            swap)  extra="python3 $HERE/tools/atari/echo.py" ;;
            tnfs)  extra="/usr/local/sbin/tnfsd $WORK/tnfs" ;;
            *) echo "unknown scenario: $name" >&2; exit 1 ;;
        esac
        script=$S/$name.txt
        if [ "$sys" = hdos ]; then
            sed -e 's/^type b:$/type sy1:/' -e 's/^type a:$/type sy0:/' "$script" > "$WORK/scripts/$name.txt"
            script=$WORK/scripts/$name.txt
        fi
        ( OS=$sys FILES=$WORK/disk SD=$WORK/card EXTRA=$extra LIVE=1 \
          "$HERE/tools/h89/rig.sh" "$script" "$OUT/h89-$sys-$name" > "$OUT/h89-$sys-$name.log" 2>&1 ) &
        pids="$pids $!"
    done
    wait $pids

    for name in $RUN; do
        echo "$sys $name"
        o=$OUT/h89-$sys-$name
        d=$WORK/disk
        check "the script ran to its end" ran "$o"
        case "$name" in
        copy)
            for file in one.bin two.bin big.bin; do
                check "disk to card: $file" cmp -s "$d/$file" "$o/sd/$(echo $file | tr a-z A-Z)"
            done
            check "untagged file stayed home" test ! -e "$o/sd/GAME.COM"
            check "card to disk, long name to 8.3" on_disk "$o/b.h8d" alleycat.atr "$WORK/card/games/Alley Cat (1983)(Synapse).atr"
            check "card to card" cmp -s "$WORK/card/games/jumpman.xex" "$o/sd/tree/jumpman.xex"
            check "disk to disk" on_disk "$o/a.h8d" letter.txt "$d/letter.txt"
            check "move: arrived" cmp -s "$d/notes.txt" "$o/sd/games/NOTES.TXT"
            check "move: left the disk" gone "$o/b.h8d" notes.txt
            check "delete" gone "$o/b.h8d" two.bin
            check "rename" on_disk "$o/b.h8d" memo.txt "$d/letter.txt"
            ;;
        swap)
            check "800 entries listed (and ..)" grep -aq "PEEK sto_count .. .. 21 03" "$o/run.log"
            check "the swap file was made" test -s "$o/sd/FujiNet/ft/swap"
            check "the terminal shows the server's words" grep -q "You said: HELLO" "$o/term-3-echo.txt"
            check "back in the terminal, the line is still up" grep -q "You said: AGAIN" "$o/term-5-back.txt"
            check "hung up, the panes are back" grep -q "FujiNet File Transfer" "$o/term-6-hung-up.txt"
            ;;
        tnfs)
            g=$WORK/tnfs/games
            check "TNFS to disk" on_disk "$o/b.h8d" jumpman.xex "$WORK/card/games/jumpman.xex"
            check "disk to TNFS" cmp -s "$d/game.com" "$g/GAME.COM"
            check "rename on TNFS" cmp -s "$WORK/card/games/Alley Cat (1983)(Synapse).atr" "$g/cat.atr"
            check "rename took the old name away" test ! -e "$g/Alley Cat (1983)(Synapse).atr"
            check "delete on TNFS, by tag" test ! -e "$g/jumpman.xex"
            check "new directory on TNFS" test -d "$g/made here"
            ;;
        tree)
            check "a directory copied, and those in it" diff -r "$WORK/card/tree" "$o/sd/games/tree"
            check "a directory deleted" test ! -e "$o/sd/zz"
            ;;
        tour)
            python3 "$HERE/tools/h89/sheet.py" "$o/sheet.png" "$o"/[0-9]*.png
            ;;
        esac
    done
done
[ $bad = 0 ] && echo "all passed" || echo "FAILED"
exit $bad
