#!/usr/bin/env bash
# matrix.sh -- the Adam programs' live tests, under EOS and under CP/M:
# each scenario in its own rig, all at once, then the files they should
# have left are checked.
#
#   tools/adam/matrix.sh [eos|cpm] [SCENARIO...]     (default: both, all)
#
# copy, swap, term (the terminal, and the channel it shares), tnfs, tour
# (every screen, for the contact sheet) and quit (back to CP/M's prompt;
# EOS starts again). Results and screenshots:
# build/rig-out/adam-<system>-<scenario>/. Needs the builds (`make
# adam-fnlib`, then `defoogi make adam adam_cpm`), adamcore, and the rig's
# fujinet-pc (FNPC).
#
# The scripts are the H89's (tools/h89/scripts) with the Adam's keys and
# drives put in, and for EOS its file names: ONE.BIN is ONE.H there and
# LETTER.TXT LETTER.A. EOS keeps a file's length; CP/M fills out its last
# 128 bytes with ^Z.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$HERE/build/rig-work-adam
OUT=$HERE/build/rig-out
SYSTEMS="eos cpm"
case "${1:-}" in eos|cpm) SYSTEMS=$1; shift ;; esac
RUN=${*:-copy swap term tnfs tour quit}
MKEOS="python3 -I $HERE/tools/adam/mkeos.py"

fill() { python3 -c "
import sys, random
random.seed(sys.argv[2])
open(sys.argv[1], 'wb').write(bytes(random.randrange(256) for _ in range(int(sys.argv[3]))))" "$1" "$(basename "$1")" "$2"; }

make -s -C "$HERE/tools/adam" adamrig || exit 1
mkdir -p "$WORK"
find "${WORK:?}" -mindepth 1 -delete
mkdir -p "$WORK/disk" "$WORK/card/games" "$WORK/card/many" "$WORK/card/lots" "$WORK/card/tree/deep" "$WORK/scripts" "$OUT"
fill "$WORK/disk/big.bin" 3072;   fill "$WORK/disk/game.com" 2816
fill "$WORK/disk/letter.txt" 768; fill "$WORK/disk/notes.txt" 1536
fill "$WORK/disk/one.bin" 256;    fill "$WORK/disk/two.bin" 512
fill "$WORK/card/readme.txt" 300
fill "$WORK/card/games/jumpman.xex" 9000
fill "$WORK/card/games/Alley Cat (1983)(Synapse).atr" 5000
fill "$WORK/card/tree/top.dat" 2000
fill "$WORK/card/tree/deep/one.bin" 1023
python3 -c "
import random, sys
for num in range(1, 801):
    open('%s/Sample File %03d (disk image).atr' % (sys.argv[1], num), 'wb').write(random.Random(num).randbytes(num * 3))" "$WORK/card/lots"
for sys in $SYSTEMS; do mkdir -p "$WORK/tnfs-$sys"; cp -a "$WORK/card/games" "$WORK/card/tree" "$WORK/card/readme.txt" "$WORK/tnfs-$sys/"; done

# the media: what boots, and the second drive's
$MKEOS make "$WORK/eos-a.ddp" --boot "$HERE/r2r/adam/ft.ddp"
$MKEOS make "$WORK/eos-b.dsk" "$WORK/disk/big.bin=BIG.H" "$WORK/disk/game.com=GAME.G" "$WORK/disk/letter.txt=LETTER.A" \
    "$WORK/disk/notes.txt=NOTES.A" "$WORK/disk/one.bin=ONE.H" "$WORK/disk/two.bin=TWO.H"
if [[ $SYSTEMS == *cpm* ]]; then
    cp "$HERE/r2r/adam_cpm/ft.dsk" "$WORK/cpm-a.dsk"
    ( cd "$HERE" && defoogi sh -c "cd build/rig-work-adam && head -c 163840 /dev/zero | tr '\\0' '\\345' > cpm-b.dsk && cpmcp -f coleco-adam cpm-b.dsk disk/* 0:" )
fi

keys() {    # an H89 script in the Adam's words
    sed -E -e 's/\bF5\b/F2x/; s/\bF1\b/F6/; s/\bF2\b/F4x/; s/\bF4\b/F1/; s/F2x/F2/; s/F4x/F4/' \
        -e 's/\bERASE\b/CLEAR/; s/\bRED\b/DELETE/; s/\bBLUE\b/F5/; s/^(press|hit) GRAY$/\1 QUIT/' \
        -e 's/^send /raw /' "$1" | python3 -c "
import re, sys
raw = False
for line in sys.stdin:
    line = re.sub(r'^wait (\d+)', lambda num: 'wait %d' % (int(num.group(1)) // 16), line)
    line = re.sub(r'^hit QUIT', 'hit F1', line)
    line = re.sub(r'^press QUIT', 'type q', line)
    sys.stdout.write(line)"
}
bad=0
check() {   # check WHAT COMMAND...
    local what=$1; shift
    if "$@" >/dev/null 2>&1; then echo "  ok    $what"; else echo "  FAIL  $what"; bad=1; fi
}
on_disk() {  # on_disk IMAGE NAME LOCAL: the disk's file is the local one
    if [ "$sys" = eos ]; then
        $MKEOS get "$1" "$2" "$WORK/got.tmp" && cmp -s "$3" "$WORK/got.tmp"
    else
        python3 -c "
import sys
data = open(sys.argv[1], 'rb').read()
sys.exit(data + b'\x1a' * (-len(data) % 128) != open(sys.argv[2], 'rb').read())" "$3" "$o/files-${1##*/}/$2"
    fi
}
gone() {
    if [ "$sys" = eos ]; then ! $MKEOS get "$1" "$2" "$WORK/gone.tmp"; else test ! -e "$o/files-${1##*/}/$2"; fi
}
sound() { $MKEOS ls "$1"; }
ran() { grep -q "^DONE" "$1/run.log" && ! grep -q "STUCK" "$1/run.log"; }

pids=
for sys in $SYSTEMS; do for name in $RUN; do
    extra=
    case "$name" in
        copy|tour|quit) ;;
        swap|term) extra="python3 $HERE/tools/atari/echo.py" ;;
        tnfs)      extra="/usr/local/sbin/tnfsd $WORK/tnfs-$sys" ;;
        *) echo "unknown scenario: $name" >&2; exit 1 ;;
    esac
    script=$WORK/scripts/$sys-$name.txt
    from=$HERE/tools/h89/scripts/$name.txt
    [ -f "$HERE/tools/adam/scripts/$name.txt" ] && from=$HERE/tools/adam/scripts/$name.txt
    if [ "$sys" = eos ]; then
        { echo "until kbd_idle 1 1800"
          echo guard
          keys "$from" | sed -E -e 's/^type [bB]:$/type d2:/; s/^type a:$/type d1:/' \
              -e '/^type/s/\.BIN$/.H/; /^type/s/\.TXT$/.A/; /^type/s/GAME\.COM$/GAME.G/; s/^type memo\.txt$/type MEMO.A/'
        } > "$script"
        boot=$WORK/eos-a.ddp disk=$WORK/eos-b.dsk map=$HERE/r2r/adam/ft.map
    else
        { printf 'wait 800\nraw ft\\r\nuntil kbd_idle 1 1500\n'; keys "$from"; } > "$script"
        boot=$WORK/cpm-a.dsk disk=$WORK/cpm-b.dsk map=$HERE/r2r/adam_cpm/ft.map
    fi
    if [ "$name" = swap ]; then sed -i '/^shot swap-2-tagged/q' "$script"; fi
    BOOT=$boot DISK2=$disk MAP=$map SD=$WORK/card EXTRA=$extra \
        "$HERE/tools/adam/rig.sh" "$script" "$OUT/adam-$sys-$name" > "$OUT/adam-$sys-$name.log" 2>&1 &
    pids="$pids $!"
done; done
wait $pids

for sys in $SYSTEMS; do for name in $RUN; do
    echo "$sys $name"
    o=$OUT/adam-$sys-$name
    c=$o/card
    d=$WORK/disk
    if [ "$sys" = eos ]; then
        a=$c/boot.ddp; b=$c/disk2.dsk; bin=H; txt=A; com=G; bins="ONE.H TWO.H BIG.H"
        down=ALLEYCAT.H jump=JUMPMAN.H memo=MEMO.A letter=LETTER.A notes=NOTES.A two=TWO.H
    else
        a=$c/boot.dsk; b=$c/disk2.dsk; bin=BIN; txt=TXT; com=COM; bins="ONE.BIN TWO.BIN BIG.BIN"
        down=alleycat.atr jump=jumpman.xex memo=memo.txt letter=letter.txt notes=notes.txt two=two.bin
        if [[ $name == copy || $name == tnfs ]]; then
            ( cd "$HERE" && defoogi sh -c "for one in boot disk2; do mkdir -p '${o#"$HERE"/}'/files-\$one.dsk; cpmcp -f coleco-adam '${o#"$HERE"/}'/fn/SD/\$one.dsk '0:*.*' '${o#"$HERE"/}'/files-\$one.dsk/; done" )
        fi
    fi
    check "the script ran to its end" ran "$o"
    # (after quit under EOS it is another program's writes that are counted)
    [ "$sys$name" = eosquit ] || check "no write came too soon for the VDP" grep -q "^GUARD 0 " "$o/run.log"
    case "$name" in
    copy)
        for file in one two big; do
            up=$(echo $file | tr a-z A-Z).$bin
            check "disk to card: $up" cmp -s "$d/$file.bin" "$c/$up"
        done
        check "untagged file stayed home" test ! -e "$c/GAME.$com"
        check "card to disk, long name cut to fit" on_disk "$b" $down "$WORK/card/games/Alley Cat (1983)(Synapse).atr"
        check "card to card" cmp -s "$WORK/card/games/jumpman.xex" "$c/tree/jumpman.xex"
        check "disk to disk" on_disk "$a" $letter "$d/letter.txt"
        check "move: arrived" cmp -s "$d/notes.txt" "$c/games/NOTES.$txt"
        check "move: left the disk" gone "$b" $notes
        check "delete" gone "$b" $two
        check "rename" on_disk "$b" $memo "$d/letter.txt"
        [ "$sys" = eos ] && check "both directories are sound" eval 'sound "$a" && sound "$b"'
        ;;
    swap)
        check "800 entries listed (and ..)" grep -aq "PEEK sto_count .. .. 21 03" "$o/run.log"
        check "the swap file was made" test -s "$c/FujiNet/ft/swap"
        ;;
    term)
        check "the terminal shows the server's words" grep -q "You said: HELLO" "$o/term-3-echo.txt"
        check "the panes again" grep -q "SD:///" "$o/term-4-panes.txt"
        check "back in the terminal, the line is still up" grep -q "You said: AGAIN" "$o/term-5-back.txt"
        check "card to card with the line up" cmp -s "$WORK/card/games/jumpman.xex" "$c/tree/jumpman.xex"
        check "that hung the line up" grep -q "Host or URL" "$o/term-7-hung-up.txt"
        ;;
    tnfs)
        g=$WORK/tnfs-$sys/games
        check "TNFS to disk" on_disk "$b" $jump "$WORK/card/games/jumpman.xex"
        check "disk to TNFS" cmp -s "$d/game.com" "$g/GAME.$com"
        check "rename on TNFS" cmp -s "$WORK/card/games/Alley Cat (1983)(Synapse).atr" "$g/cat.atr"
        check "rename took the old name away" test ! -e "$g/Alley Cat (1983)(Synapse).atr"
        check "delete on TNFS, by tag" test ! -e "$g/jumpman.xex"
        check "new directory on TNFS" test -d "$g/made here"
        ;;
    tour)
        python3 "$HERE/tools/h89/sheet.py" "$o/sheet.png" "$o"/[0-9]*.png
        ;;
    esac
done; done
[ $bad = 0 ] && echo "all passed" || echo "FAILED"
exit $bad
