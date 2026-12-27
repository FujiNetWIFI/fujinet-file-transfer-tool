#!/usr/bin/env bash
# matrix.sh -- the Challenger 1P build's live tests: each scenario in its own
# rig, all at once, then the files they should have left are checked.
#
#   tools/osi/matrix.sh [SCENARIO...]     (default: all)
#
# copy, swap, term, tnfs and tour on the 24 x 24 screen; copy48 and tour48 on
# the 48 x 12, in color. Results: build/rig-out/osi-<scenario>/. Needs the
# build (`make osic1p`) and a built fujinet-go-osi-desktop (build-gnome).
#
# The scripts are the H89's (tools/h89/scripts) with this machine's keys and
# names put in. Files on an OS-65D disk are whole pages, 0s to the end.
set -uo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
WORK=$HERE/build/rig-work-osi
OUT=$HERE/build/rig-out
RUN=${*:-copy swap term tnfs tour copy48 tour48}
MKD="python3 -I $HERE/tools/osi/mkos65d.py"

fill() { python3 -c "
import sys, random
random.seed(sys.argv[2])
open(sys.argv[1], 'wb').write(bytes(random.randrange(256) for _ in range(int(sys.argv[3]))))" "$1" "$(basename "$1")" "$2"; }

mkdir -p "$WORK"
find "${WORK:?}" -mindepth 1 -delete
mkdir -p "$WORK/disk" "$WORK/card/games" "$WORK/card/many" "$WORK/card/lots" "$WORK/card/tree/deep" "$WORK/steps" "$OUT"
fill "$WORK/disk/big.bin" 3072;   fill "$WORK/disk/game.com" 2816
fill "$WORK/disk/letter.txt" 768; fill "$WORK/disk/notes.txt" 1536
fill "$WORK/disk/one.bin" 256;    fill "$WORK/disk/two.bin" 512
fill "$WORK/card/readme.txt" 300
fill "$WORK/card/games/jumpman.xex" 9000
fill "$WORK/card/games/Alley Cat (1983)(Synapse).atr" 5000
fill "$WORK/card/tree/top.dat" 2000
python3 -c "
import random, sys
for num in range(1, 801):
    open('%s/Sample File %03d (disk image).atr' % (sys.argv[1], num), 'wb').write(random.Random(num).randbytes(num * 3))" "$WORK/card/lots"
mkdir -p "$WORK/tnfs" && cp -a "$WORK/card/games" "$WORK/card/readme.txt" "$WORK/tnfs/"
$MKD make "$WORK/b.65d" "$WORK/disk/big.bin=BIGBIN" "$WORK/disk/game.com=GAME" "$WORK/disk/letter.txt=LETTER" \
    "$WORK/disk/notes.txt=NOTES" "$WORK/disk/one.bin=ONEBIN" "$WORK/disk/two.bin=TWOBIN"
[ -x "$HERE/build/osirig/osiprobe" ] && [ "$HERE/build/osirig/osiprobe" -nt "$HERE/tools/osi/rig/mkprobe.py" ] ||
    { mkdir -p "$HERE/build/osirig"
      python3 -I "$HERE/tools/osi/rig/mkprobe.py" "${OSI:-$HOME/Workspace/fujinet-go-osi-desktop}" "$HERE/build/osirig/osiprobe"; }

steps() {   # an H89 script in this machine's words
    python3 - "$1" <<'PY'
import re, sys
KEYS = {"F1": "press ^W", "F2": "tap b", "F3": "tap g", "F4": "tap c", "F5": "tap m", "ERASE": "press ^U",
        "TAB": "press LINE FEED", "DOWN": "press ^X", "UP": "press ^E", "RED": "tap d", "GRAY": "tap q",
        "BLUE": "tap t", "SPACE": "press SPACE", "RETURN": "press RETURN", "ESC": "press ESC"}
AT_ONCE = {"BLUE": "ctrl B", "GRAY": "ctrl Q", "RETURN": "key RETURN"}
FILES = [(r"^\*\.BIN$", "*BIN"), (r"\.BIN$", "BIN"), (r"\.TXT$", ""), (r"^GAME\.COM$", "GAME"), (r"^memo\.txt$", "MEMO"),
         (r"^[bB]:$", "B:")]
skip = False
for line in open(sys.argv[1]):
    line = line.rstrip("\n")
    if line.startswith("# disk to disk"):       # (FT's own disk stays in A:)
        skip = True
        print("press LINE FEED\nsettle")
    elif line.startswith("# move NOTES"):
        skip = False
    if skip or not line or line[0] == "#":
        continue
    word, _, rest = line.partition(" ")
    if word == "type":
        for find, put in FILES:
            rest = re.sub(find, put, rest)
        print("tap " + rest)
    elif word == "press":
        for name in rest.split():
            print(KEYS[name])
    elif word == "hit":
        print(AT_ONCE[rest])
    elif word == "send":
        print("type " + rest)
    elif word == "wait":
        print("sleep %.1f" % (int(rest) / 1000))
    elif word == "shot":
        print("peek 0000 1 SHOT:%s\ndump\nshot @/%s.ppm" % (rest, rest))
    elif word == "peek":
        name, count = rest.split()
        print("peek @%s@ %s %s" % (name, count, name))
    else:
        print(line)
PY
}
bad=0
check() {   # check WHAT COMMAND...
    local what=$1; shift
    if "$@" >/dev/null 2>&1; then echo "  ok    $what"; else echo "  FAIL  $what"; bad=1; fi
}
on_disk() { # on_disk NAME LOCAL: the file on drive B: is the local one and 0s
    $MKD get "$o/card/data.65d" "$1" "$WORK/got.tmp" && python3 -c "
import sys
data = open(sys.argv[1], 'rb').read()
sys.exit(data + bytes(-len(data) % 256) != open(sys.argv[2], 'rb').read())" "$2" "$WORK/got.tmp"
}
gone() { ! $MKD get "$o/card/data.65d" "$1" "$WORK/gone.tmp"; }
says() {    # says SHOT TEXT: the screen of that shot has it
    awk -v shot="PEEK SHOT:$1 " 'index($0, "PEEK SHOT:") { on = index($0, shot) } on' "$o/run.log" | grep -aq "$2"
}

pids=
for name in $RUN; do
    extra=
    case "$name" in
        copy*|tour*) ;;
        swap|term) extra="python3 $HERE/tools/atari/echo.py" ;;
        tnfs) extra="/usr/local/sbin/tnfsd $WORK/tnfs" ;;
        *) echo "unknown scenario: $name" >&2; exit 1 ;;
    esac
    layout=24 color=0
    [[ $name == *48 ]] && layout=48 color=1
    from=${name%48}
    if [ -f "$HERE/tools/adam/scripts/$from.txt" ]; then from=$HERE/tools/adam/scripts/$from.txt
    else from=$HERE/tools/h89/scripts/$from.txt; fi
    steps "$from" > "$WORK/steps/$name"
    [ "$name" = swap ] && sed -i '/SHOT:swap-2/,$d' "$WORK/steps/$name"
    # (it has N: units enough: the terminal stays up through a copy)
    [ "$name" = term ] && sed -i '/SHOT:term-7/,$d' "$WORK/steps/$name" && sed -i '$d' "$WORK/steps/$name" && sed -i '$d' "$WORK/steps/$name"
    LAYOUT=$layout COLOR=$color DISK2=$WORK/b.65d SD=$WORK/card EXTRA=$extra \
        "$HERE/tools/osi/rig.sh" "$WORK/steps/$name" "$OUT/osi-$name" > "$OUT/osi-$name.log" 2>&1 &
    pids="$pids $!"
done
wait $pids

for name in $RUN; do
    echo "osi $name"
    o=$OUT/osi-$name
    c=$o/card
    d=$WORK/disk
    check "the script ran to its end" grep -aq "^PASS" "$o/run.log"
    case "$name" in
    copy*)
        for file in one two big; do
            up=$(echo $file | tr a-z A-Z)BIN
            check "disk to card: $up" cmp -s "$d/$file.bin" "$c/$up"
        done
        check "untagged file stayed home" test ! -e "$c/GAME"
        check "card to disk, long name cut to six" on_disk ALLEYC "$WORK/card/games/Alley Cat (1983)(Synapse).atr"
        check "card to card" cmp -s "$WORK/card/games/jumpman.xex" "$c/tree/jumpman.xex"
        check "move: arrived" cmp -s "$d/notes.txt" "$c/games/NOTES"
        check "move: left the disk" gone NOTES
        check "delete" gone TWOBIN
        check "rename" on_disk MEMO "$d/letter.txt"
        check "the directory is sound" $MKD ls "$c/data.65d"
        ;;
    swap)
        # (this machine's store holds about 570 such names)
        check "800 long names: over 500 listed, and it says it stopped" says swap-1-lots "List cut short"
        check "the count shows there are more" says swap-1-lots "lots/ .* 5[0-9][0-9]+"
        check "the swap file was made" test -s "$c/FujiNet/ft/swap"
        ;;
    term)
        check "the terminal shows the server's words" says term-3-echo "You said: HELLO"
        check "the panes again" says term-4-panes "SD:///"
        check "back in the terminal, the line is still up" says term-5-back "You said: AGAIN"
        check "the copy's panes" says term-6-copied "SD:///games/"
        check "card to card with the line up" cmp -s "$WORK/card/games/jumpman.xex" "$c/tree/jumpman.xex"
        ;;
    tnfs)
        g=$WORK/tnfs/games
        check "TNFS to disk" on_disk JUMPMA "$WORK/card/games/jumpman.xex"
        check "disk to TNFS" cmp -s "$d/game.com" "$g/GAME"
        check "rename on TNFS" cmp -s "$WORK/card/games/Alley Cat (1983)(Synapse).atr" "$g/cat.atr"
        check "rename took the old name away" test ! -e "$g/Alley Cat (1983)(Synapse).atr"
        check "delete on TNFS, by tag" test ! -e "$g/jumpman.xex"
        check "new directory on TNFS" test -d "$g/made here"
        ;;
    tour*)
        python3 "$HERE/tools/h89/sheet.py" "$o/sheet.png" "$o"/[0-9]*.png
        ;;
    esac
done
[ $bad = 0 ] && echo "all passed" || echo "FAILED"
exit $bad
