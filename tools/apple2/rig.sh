#!/usr/bin/env bash
# rig.sh -- the Apple II build live: a2rig (AppleWin's core with an
# in-process FujiNet on SmartPort) in a network namespace of its own.
#
#   tools/apple2/rig.sh SCRIPT OUTDIR
#
# The Apple boots r2r/apple2/ft.po, which starts FT.SYSTEM, from the
# FujiNet's first disk slot; its second holds an empty ProDOS volume,
# /WORK. FILES: a directory whose files go on the boot disk (a name's
# #TTAAAA gives the ProDOS type, else it is BIN). SD: a directory copied
# to the FujiNet's SD card. EXTRA: a command run in the namespace first (a
# server for the tests). A2MACHINE="Apple ][+": a II+ (40 columns,
# capitals) instead of the enhanced //e; "Apple //e": one without
# MouseText. Those two start at BASIC, and the script has to type PR#7
# (scripts/old-boot.txt). FAST=1: frames flat out (not for the terminal,
# which waits on the network by the clock).
#
# SCRIPT is a2rig's language (tools/apple2/a2rig.c) and these:
#   type TEXT          the characters of TEXT, one key each
#   press KEY...       RETURN ESC TAB LEFT RIGHT UP DOWN SPACE CLEAR HELP
#                      PGUP PGDN BACK QUIT
#   settle             wait until the program is waiting for a key
#   send TEXT, hit KEY...   type and press without that wait (the terminal)
#   shot NAME          the screen as NAME.png and NAME.txt
# type and press wait for the program to want a key before each one.
# @symbol[+n] stands for that address in build/ft-apple2.lbl.
# After the run OUTDIR holds the shots, ft.po and work.po as the run left
# them, and sd/, the card. Kills what it started.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-apple2}")
A2D=${A2D:-$HOME/Workspace/fujinet-go-apple2-desktop}
FNOUT=$A2D/tools/fujinet/work/out
A2RIG=$HERE/tools/apple2/a2rig
LBL=${LBL:-$HERE/build/ft-apple2.lbl}
DISK=${DISK:-$HERE/r2r/apple2/ft.po}
mkdir -p "$RIG" "$OUT"
rm -rf "$OUT/sd" "$OUT"/*.png "$OUT"/*.txt
make -s -C "$HERE/tools/apple2" a2rig

rm -rf "${RIG:?}/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNOUT/data" "$RIG/fn/"
[ -n "${SD:-}" ] && cp -a "$SD"/. "$RIG/fn/SD/"
cp "$DISK" "$RIG/fn/SD/ft.po"
if [ -n "${FILES:-}" ]; then
    for f in "$FILES"/*; do
        name=$(basename "$f"); kind=BIN; aux=0x0000
        case "$name" in
            *\#??????) tail=${name##*#}; name=${name%#*}
                       kind=0x${tail:0:2}; aux=0x${tail:2:4} ;;
        esac
        case "$kind" in 0x04) kind=TXT ;; 0x06) kind=BIN ;; 0x[fF][cC]) kind=BAS ;; 0x[fF][fF]) kind=SYS ;; esac
        ac -p "$RIG/fn/SD/ft.po" "$(echo "$name" | tr a-z A-Z)" "$kind" "$aux" < "$f"
    done
fi
acx create -d "$RIG/fn/SD/work.po" --format "$DISK" --prodos --size=140kb --name=WORK >/dev/null
for name in PRODOS FT.SYSTEM BASIC.SYSTEM; do ac -d "$RIG/fn/SD/work.po" $name 2>/dev/null || true; done

python3 - "$FNOUT/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or sec.startswith("Mount"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=1985"
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/ft.po", "mode=w",
        "", "[Mount2]", "hostslot=1", "path=/work.po", "mode=w"]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY

# the script: symbols resolved, and "type" and "press" spelled out as keys
python3 - "$LBL" "$SCRIPT" "$OUT/script.txt" <<'PY'
import re, sys
s = {}
for line in open(sys.argv[1]):
    word = line.split()
    if len(word) == 3 and word[0] == "al":
        s[word[2].lstrip(".")] = int(word[1], 16)
def addr(m):
    n = m.group(1)
    return "0x%x" % ((s["_" + n] if "_" + n in s else s[n]) + int(m.group(2) or "0", 0))
CODES = {"RETURN": 13, "ESC": 27, "TAB": 9, "LEFT": 8, "RIGHT": 21, "UP": 11, "DOWN": 10,
         "SPACE": 32, "CLEAR": 24, "HELP": 23, "PGUP": 16, "PGDN": 14, "BACK": 29, "QUIT": 30}
idle_at = s["_kbd_idle"]
out = []
count = 0
def idle():
    # wait for the program to want a key; a program that never does ends the run
    return ["until 0x%x 1 7200" % idle_at, "need 0x%x 1 step%d" % (idle_at, count)]
def tap(code, wait=True):
    out.extend((idle() if wait else []) + ["key %d" % code, "wait 3"])
for line in open(sys.argv[2]):
    count += 1
    line = line.rstrip()
    if line.lstrip().startswith("#"):
        continue
    word = line.split(" ", 1)
    if word[0] in ("type", "send") and len(word) > 1:
        for ch in word[1]:
            tap(ord(ch), word[0] == "type")
    elif word[0] in ("press", "hit") and len(word) > 1:
        for name in word[1].split():
            tap(CODES[name], word[0] == "press")
    elif word[0] == "settle":
        out.extend(["wait 3"] + idle() + ["wait 2"])
    elif word[0] == "shot":
        out.extend(["snap " + word[1], "text " + word[1]])
    elif line.strip():
        out.append(re.sub(r"@(\w+)(?:\+(\w+))?", addr, line))
open(sys.argv[3], "w").write("\n".join(out) + "\n")
PY

export RIG OUT A2RIG FNOUT
export EXTRA=${EXTRA:-} FAST=${FAST:-} A2MACHINE=${A2MACHINE:-"Enhanced Apple //e"}
export NOMOCK=1
# only the enhanced //e starts a SmartPort card by itself: the others get
# no Disk II, so they stop at BASIC, and the script types PR#7
[ "$A2MACHINE" != "Enhanced Apple //e" ] && export NODISK2=1
unshare -rn bash -c '
    ip link set lo up
    extra=
    trap "kill \$extra 2>/dev/null; true" EXIT
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & extra=$!; sleep 1; fi
    "$A2RIG" ${FAST:+-fast} -fn "$FNOUT/libfujinet.so" "$RIG/fn" "$OUT/script.txt" "$OUT" \
        > "$OUT/a2rig.log" 2>&1 || true
    grep -v "^$" "$OUT/a2rig.out" | grep "STUCK\|TIMEOUT\|done" | tail -5
'
cp "$RIG/fn/SD/ft.po" "$OUT/ft.po"
cp "$RIG/fn/SD/work.po" "$OUT/work.po"
cp -a "$RIG/fn/SD" "$OUT/sd"
rm -f "$OUT/sd/ft.po" "$OUT/sd/work.po"
exit 0
