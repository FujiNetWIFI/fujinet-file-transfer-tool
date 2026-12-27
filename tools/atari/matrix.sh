#!/usr/bin/env bash
# matrix.sh -- the Atari build's live tests: each scenario in its own rig,
# all at once, then the files they should have left are checked. copy-xl
# is copy on an 800XL switched on with BASIC; tnfs works against a tnfsd of
# the rig's own; dli logs where the display list interrupts land and has
# FujiNet Golf's dlicheck.py judge them. keys types every sign the keyboard
# has into a field; it and copy and swap (the terminal) run on AltirraOS too
# (-alt: its XL ROM, BASIC on; -alt8: its 800 ROM), whose insides are laid
# out unlike Atari's: FT may lean on no ROM address. AltirraOS is taken from
# FujiNet Go Atari 800's sources (GOATARI), where it is the default.
#
#   tools/atari/matrix.sh [SCENARIO...]     (default: all)
#
# Results and screenshots: build/rig-out/<scenario>/. Needs the build
# (`defoogi make atari`), tools/atarisim/asim, and the rig's fujinet-pc.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
ATRTOOL=${ATRTOOL:-$HOME/Workspace/atari-tools/atr}
DLICHECK=${DLICHECK:-$HOME/Workspace/fujinet-golf/tools/atarisim/dlicheck.py}
WORK=$HERE/build/rig-work
OUT=$HERE/build/rig-out
ALL="copy copy-xl copy-alt mydos sparta swap swap-alt8 tnfs dli keys keys-alt keys-alt8"
RUN=${*:-$ALL}

# what the scenarios start from: files for the disk, a tree for the card
rm -rf "$WORK"; mkdir -p "$WORK/disk" "$WORK/card/games" "$WORK/card/many" "$WORK/card/tree/deep/deeper"
fill() { python3 -c "
import sys, random
random.seed(sys.argv[2])
open(sys.argv[1], 'wb').write(bytes(random.randrange(256) for _ in range(int(sys.argv[3]))))" "$1" "$1" "$2"; }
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
for num in $(seq -w 1 300); do fill "$WORK/card/many/Sample File $num (disk image).atr" $((10#$num * 3)); done
mkdir -p "$WORK/tnfs" && cp -a "$WORK/card/games" "$WORK/card/tree" "$WORK/card/readme.txt" "$WORK/tnfs/"

GOATARI=${GOATARI:-$HOME/Workspace/fujinet-go-atari800-desktop}
python3 - "$GOATARI/third_party/atari800/src/roms" "$HERE/_cache/roms" <<'PY'
import re, sys
for name, rom in (("altirraos_800.c", "alt800.rom"), ("altirraos_xl.c", "altxl.rom")):
    data = bytes(int(one, 16) for one in re.findall(r"0x([0-9a-fA-F]{2})\b", open(sys.argv[1] + "/" + name).read()))
    open(sys.argv[2] + "/" + rom, "wb").write(data)
PY

pids=
for name in $RUN; do
    xl=${XL:-}
    basic=
    script=${name%-alt*}
    os=
    case "$name" in
        copy)   dos=dos25; extra= ;;
        *-alt)  dos=dos25; extra= ; xl=1; basic=1; os=$HERE/_cache/roms/altxl.rom ;;
        swap-alt8) dos=dos25; extra="python3 $HERE/tools/atari/echo.py"; os=$HERE/_cache/roms/alt800.rom ;;
        keys-alt8) dos=dos25; extra= ; os=$HERE/_cache/roms/alt800.rom ;;
        keys)   dos=dos25; extra= ;;
        copy-xl) dos=dos25; extra= ; xl=1; basic=1; script=copy ;;
        dli)    dos=dos25; extra= ;;
        tnfs)   dos=dos25; extra="/usr/local/sbin/tnfsd $WORK/tnfs" ;;
        mydos)  dos=mydos; extra= ;;
        sparta) dos=sparta; extra= ; xl=1 ;;
        swap)   dos=dos25; extra="python3 $HERE/tools/atari/echo.py" ;;
        *) echo "unknown scenario: $name" >&2; exit 1 ;;
    esac
    ( FILES=$WORK/disk SD=$WORK/card RIG=$HERE/build/rig-atari-$name EXTRA=$extra \
      XL=$xl BASIC=$basic OS=$os "$HERE/tools/atari/rig.sh" "$dos" "$HERE/tools/atari/scripts/$script.txt" "$OUT/$name" \
      > "$OUT.$name.log" 2>&1 ) &
    pids="$pids $!"
done
mkdir -p "$OUT"
wait $pids

# SpartaDOS loads the program itself, at high speed, before any of our code
# runs; in this emulator that read now and then sticks on one sector (a
# sector of the same bytes one place along reads fine). When the DOS never
# got the program in, run that scenario again with the program one sector
# further along its disk, and say so.
for name in $RUN; do
    if [ "$name" = sparta ] && grep -q "CF: 32 52" "$OUT/sparta/fn.log" &&
       [ "$(grep "CF: 32 52" "$OUT/sparta/fn.log" | awk '{print $5 $6}' | uniq -c | awk '$1 > 20' | wc -l)" != 0 ]; then
        echo "sparta: the DOS's own load of the program stuck on a sector; again, one sector along"
        head -c 100 /dev/zero > "$WORK/first.dat"
        ( FIRST=$WORK/first.dat FILES=$WORK/disk SD=$WORK/card RIG=$HERE/build/rig-atari-sparta XL=1 \
          "$HERE/tools/atari/rig.sh" sparta "$HERE/tools/atari/scripts/sparta.txt" "$OUT/sparta" \
          > "$OUT.sparta.log" 2>&1 )
    fi
done

bad=0
check() {   # check WHAT COMMAND...
    local what=$1; shift
    if "$@" >/dev/null 2>&1; then echo "  ok    $what"; else echo "  FAIL  $what"; bad=1; fi
}
on_disk() {  # on_disk ATR NAME LOCAL: the disk's file is the local one
    "$ATRTOOL" "$1" get "$2" "$WORK/got.tmp" >/dev/null 2>&1 && cmp -s "$WORK/got.tmp" "$3"
}
no_stuck() { ! grep -q STUCK "$OUT/$1/asim.log"; }

for name in $RUN; do
    echo "$name"
    o=$OUT/$name
    check "the script ran to its end" no_stuck "$name"
    case "$name" in
    keys*)
        check "every sign typed is the sign meant" python3 - "$o/asim.log" <<'PY'
import re, sys
want = [b"abcdefghijklmnopqrstuvwxyz0123456789!\"#$%&'()", b"ABCDEFGHIJKLMNOPQRSTUVWXYZ@*+-=,./:;<>?[]\\^_|"]
got = [bytes(int(one, 16) for one in line.split()).split(b"\0")[0]
       for line in re.findall(r"^[0-9a-f]{4}: (.*)$", open(sys.argv[1]).read(), re.M)]
sys.exit(got[:2] != want)
PY
        ;;
    copy|copy-xl|copy-alt)
        for f in one.bin s125.bin s126.bin empty.dat; do
            check "disk to card: $f" cmp -s "$WORK/disk/$f" "$o/sd/$(echo $f | tr a-z A-Z)"
        done
        check "untagged file stayed home" test ! -e "$o/sd/GAME.COM"
        check "card to disk, long name to 8.3" on_disk "$o/d1.atr" alleycat.atr "$WORK/card/games/Alley Cat (1983)(Synapse).atr"
        check "card to card" cmp -s "$WORK/card/games/jumpman.xex" "$o/sd/tree/jumpman.xex"
        check "disk to disk" on_disk "$o/d2.atr" letter.txt "$WORK/disk/letter.txt"
        check "move: arrived" cmp -s "$WORK/disk/notes.txt" "$o/sd/games/NOTES.TXT"
        check "move: left the disk" bash -c "! '$ATRTOOL' '$o/d1.atr' ls -1 | grep -qi notes.txt"
        check "delete" bash -c "! '$ATRTOOL' '$o/d1.atr' ls -1 | grep -qi game.com"
        check "rename" on_disk "$o/d1.atr" memo.txt "$WORK/disk/letter.txt"
        ;;
    mydos)
        check "file out of a MyDOS directory, as a tree" cmp -s "$WORK/card/readme.txt" "$o/sd/many/GAMES/README.TXT"
        ;;
    sparta)
        check "file into and out of a Sparta directory" cmp -s "$WORK/card/readme.txt" "$o/sd/many/README.TXT"
        ;;
    swap*)
        check "the swap file was made" test -s "$o/sd/FujiNet/ft/swap"
        ;;
    tnfs)
        g=$WORK/tnfs/games
        check "TNFS to disk" on_disk "$o/d1.atr" jumpman.xex "$WORK/card/games/jumpman.xex"
        check "disk to TNFS" cmp -s "$WORK/disk/game.com" "$g/GAME.COM"
        check "rename on TNFS" cmp -s "$WORK/card/games/Alley Cat (1983)(Synapse).atr" "$g/cat.atr"
        check "rename took the old name away" test ! -e "$g/Alley Cat (1983)(Synapse).atr"
        check "delete on TNFS, by tag" test ! -e "$g/jumpman.xex"
        check "new directory on TNFS" test -d "$g/made here"
        ;;
    dli)
        # FujiNet Golf's checker: no interrupt's WSYNC store late, colors in by cycle 24
        check "display list interrupts land in time" bash -c "python3 '$DLICHECK' -log '$o/dli.log' > '$o/dlicheck.txt' 2>&1"
        ;;
    esac
done
[ $bad = 0 ] && echo "all passed" || echo "FAILED"
exit $bad
