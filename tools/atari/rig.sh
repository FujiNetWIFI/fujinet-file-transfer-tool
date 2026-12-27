#!/usr/bin/env bash
# rig.sh -- the Atari build live: asim (a scripted, cycle-exact Atari) and a
# copy of fujinet-pc over NetSIO, in a network namespace of their own.
#
#   tools/atari/rig.sh DOS SCRIPT OUTDIR
#
# DOS picks the disk in D1: (from DOSDIR, $HOME/Workspace/DOS):
#   dos25 dos20 mydos   the DOS's own disk, emptied of all but the DOS, with
#                       the program on it as AUTORUN.SYS (FT.AR0 for MyDOS,
#                       which runs *.AR0 at boot) and FT.OVL beside it
#   sparta bwdos        the DOS's disk as it is; the program is on D2:, a
#                       DOS 2.5 disk, and the script types its name
# D2: is otherwise an empty DOS 2.5 disk. FILES: a directory whose files go
# on D1: (D2: for sparta and bwdos). SD: a directory copied to the
# FujiNet's SD card (the remote side of the tests). Both disks are in the
# FujiNet's slots 1 and 2, from its SD, read and write.
#
# ASIS: an image to use as it is for the program's disk (a published one).
#
# SCRIPT is asim's language (tools/atarisim/asim.c) and two more commands:
#   type TEXT          the characters of TEXT, one key each
#   press KEY...       RETURN ESC TAB BKSP HELP CLEAR CAPS UP DOWN LEFT RIGHT
#                      SPACE START SELECT OPTION
#   settle             wait until the program is waiting for a key
#   send TEXT, hit KEY...   type and press without that wait (the terminal)
# type and press wait for that too before each key, so a script need not
# guess how long a disk takes.
# @symbol[+n] stands for that address in build/ft-atari.map, in hex. It
# should start with
# "wait 120" and "coldstart": the FujiNet is there by then. XL=1: an 800XL
# (default: a 48K 800); PAL=1; BASIC=1: the XL's BASIC left on, as when
# it is switched on with no key held; OS=file: another OS ROM than
# _cache/roms'.
# EXTRA: a command run in the namespace, in the background, before the
# Atari starts (a server for the terminal to call).
# MAXSECS (900) ends a run that never finishes. After the run OUTDIR holds asim's files, d1.atr and d2.atr as the run
# left them, and sd/, the card. Kills what it started.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
DOS=$1
SCRIPT=$(realpath "$2")
OUT=$(realpath -m "$3")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-atari}")
FNPC_DIST=${FNPC_DIST:-$HERE/_cache/fnpc-src/build-atari/dist}
DOSDIR=${DOSDIR:-$HOME/Workspace/DOS}
ATRTOOL=${ATRTOOL:-$HOME/Workspace/atari-tools/atr}
ASIM=$HERE/tools/atarisim/asim
MAP=${MAP:-$HERE/build/ft-atari.map}
PROG=${PROG:-$HERE/r2r/atari}
mkdir -p "$RIG" "$OUT"
rm -rf "$OUT/sd" "$OUT"/*.scr "$OUT"/*.png

case "$DOS" in
    dos25)  IMAGE="Atari DOS 2.5.atr" ;;
    dos20)  IMAGE="Atari DOS 2.0S.atr" ;;
    mydos)  IMAGE="MyDOS 4.53.atr" ;;
    sparta) IMAGE="SpartaDOS3.2d.atr" ;;
    bwdos)  IMAGE="BW-DOS 1.5.atr" ;;
    *) echo "unknown DOS: $DOS" >&2; exit 1 ;;
esac

# a DOS 2 disk with everything but the DOS itself taken off
strip() {
    local name
    "$ATRTOOL" "$1" ls -a1 | while read -r name; do
        case "$name" in
            dos.sys|dup.sys|"") ;;
            *) "$ATRTOOL" "$1" rm "$name" >/dev/null ;;
        esac
    done
}

rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/run-fujinet" "$FNPC_DIST/data" "$RIG/fn/"
D1=$RIG/fn/SD/d1.atr
D2=$RIG/fn/SD/d2.atr
cp "$DOSDIR/Atari DOS 2.5.atr" "$D2"; chmod u+w "$D2"; strip "$D2"
"$ATRTOOL" "$D2" rm dos.sys >/dev/null 2>&1 || true
"$ATRTOOL" "$D2" rm dup.sys >/dev/null 2>&1 || true
cp "$DOSDIR/$IMAGE" "$D1"; chmod u+w "$D1"
# FIRST: a file put on the program's disk before the program (to move the
# program's sectors along, when a run is being picked apart)
[ -n "${FIRST:-}" ] && case "$DOS" in sparta|bwdos) "$ATRTOOL" "$D2" put "$FIRST" first.dat >/dev/null ;; esac
case "$DOS" in
    sparta|bwdos) HOME_DISK=$D2 ; "$ATRTOOL" "$D2" put "$PROG/ft.com" ft.com >/dev/null ;;
    mydos) HOME_DISK=$D1 ; strip "$D1"; "$ATRTOOL" "$D1" put "$PROG/ft.com" ft.ar0 >/dev/null ;;
    *) HOME_DISK=$D1 ; strip "$D1"; "$ATRTOOL" "$D1" put "$PROG/ft.com" autorun.sys >/dev/null ;;
esac
"$ATRTOOL" "$HOME_DISK" put "$PROG/FT.OVL" ft.ovl >/dev/null
[ -n "${ASIS:-}" ] && cp "$ASIS" "$HOME_DISK" && chmod u+w "$HOME_DISK"
if [ -n "${FILES:-}" ]; then
    for f in "$FILES"/*; do "$ATRTOOL" "$HOME_DISK" put "$f" "$(basename "$f")" >/dev/null; done
fi
[ -n "${SD:-}" ] && cp -a "$SD"/. "$RIG/fn/SD/"

python3 - "$FNPC_DIST/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive", "BOIP") or sec.startswith("Mount"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    out.append(line)
out += ["", "[Mount1]", "hostslot=1", "path=/d1.atr", "mode=w",
        "", "[Mount2]", "hostslot=1", "path=/d2.atr", "mode=w",
        "", "[BOIP]", "enabled=1", "host=localhost", "port="]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY

# the script: symbols resolved, and "type" and "press" spelled out as keys
python3 - "$MAP" "$SCRIPT" "$OUT/script.txt" <<'PY'
import re, sys
t = open(sys.argv[1]).read().split("Exports list by name:")[1].split("Exports list by value:")[0]
s = {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", t)}
def addr(m):
    n = m.group(1)
    return "%x" % ((s["_" + n] if "_" + n in s else s[n]) + int(m.group(2) or "0", 0))
CODES = {"RETURN": 12, "ESC": 28, "TAB": 44, "BKSP": 52, "HELP": 17, "CLEAR": 118,
         "CAPS": 60, "UP": 142, "DOWN": 143, "LEFT": 134, "RIGHT": 135}
out = []
count = 0
def idle():
    # wait for the program to want a key; a program that never does ends the run
    return ["until %x 1 7200" % s["_kbd_idle"], "need %x 1 step%d" % (s["_kbd_idle"], count)]
def tap(line):
    out.extend(idle() + [line, "wait 5", "nokey", "wait 7"])
def raw(line):
    out.extend([line, "wait 5", "nokey", "wait 7"])
for line in open(sys.argv[2]):
    count += 1
    line = line.rstrip("\n")
    word = line.split(" ", 1)
    if word[0] in ("send", "hit") and len(word) > 1:
        # the same keys with no waiting: the terminal never idles
        for item in (word[1] if word[0] == "send" else word[1].split()):
            if word[0] == "send":
                raw("key space" if item == " " else "key " + item)
            else:
                raw("keycode %d" % CODES[item])
        continue
    if word[0] == "type" and len(word) > 1:
        for ch in word[1]:
            tap("key space" if ch == " " else "key " + ch)
    elif word[0] == "press" and len(word) > 1:
        for name in word[1].split():
            if name in ("START", "SELECT", "OPTION"):
                out.extend(idle() + [name.lower() + " 1", "wait 5", name.lower() + " 0", "wait 7"])
            elif name == "SPACE":
                tap("key space")
            elif name in CODES:
                tap("keycode %d" % CODES[name])
            else:
                sys.exit("press: unknown key " + name)
    elif word[0] == "settle":
        out.extend(["wait 10"] + idle() + ["wait 4"])
    else:
        out.append(re.sub(r"@(\w+)(?:\+(\w+))?", lambda m: addr(m), line))
open(sys.argv[3], "w").write("\n".join(out) + "\n")
PY

if [ -z "${OS:-}" ]; then
    OS=$HERE/_cache/roms/osb.rom
    [ -n "${XL:-}" ] && OS=$HERE/_cache/roms/xl.rom
    [ -f "$OS" ] || OS=
fi
export RIG OUT ASIM XL PAL OS MAXSECS EXTRA BASIC
unshare -rn bash -c '
    ip link set lo up
    ( cd "$RIG/fn" && exec setsid ./run-fujinet -u http://127.0.0.1:8013 -c fnconfig.ini -s SD ) \
        > "$RIG/fn.log" 2>&1 &
    fn=$!
    extra=
    trap "kill -- -$fn \$extra 2>/dev/null; true" EXIT
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$RIG/extra.log" 2>&1 & extra=$!; fi
    sleep 1
    timeout "${MAXSECS:-900}" "$ASIM" ${XL:+-xl} ${PAL:+-pal} ${BASIC:+-basic} ${OS:+-os "$OS"} -netsio 9997 - "$OUT/script.txt" "$OUT" \
        > "$OUT/asim.log" 2>&1 || true
    grep -v "^$" "$OUT/asim.log" | tail -40
'
cp "$D1" "$OUT/d1.atr"; cp "$D2" "$OUT/d2.atr"
cp -a "$RIG/fn/SD" "$OUT/sd"
cp "$RIG/fn.log" "$OUT/fn.log"
shots=$(ls "$OUT"/*.scr 2>/dev/null || true)
[ -n "$shots" ] && python3 "$HERE/tools/atarisim/topng.py" $shots
exit 0
