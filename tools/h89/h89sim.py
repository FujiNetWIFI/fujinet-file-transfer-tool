#!/usr/bin/env python3
"""h89sim.py -- drive the H89 build in fujinet-go-h89-desktop's headless H89,
with its FujiNet in process. After FujiNet Golf's tools/h89sim/h89sim.py
(FujiBarrage's, from M.U.L.E.'s).

usage: h89sim.py DISK MAPFILE SCRIPT OUTDIR

Boots Heath CP/M 2.2.04 (64K) from H17 drive 1 with DISK in drive 2 and
runs B:FT. H89SIM_OS=hdos: HDOS 2.0 from H89SIM_BOOT (an .h8d: a fresh
copy each time, it asks the date), MOUNT SY1: and RUN SY1:FT.ABS.
H89SIM_SD: a directory copied to the FujiNet's SD card first. The script,
one command a line (# comments):

    type TEXT           type on the H19's keyboard, a key at a time, each
                        once the program wants a key
    press KEY...        keys by name: RETURN ESC TAB BKSP DELETE SPACE UP
                        DOWN LEFT RIGHT HOME ERASE F1-F5 BLUE RED GRAY
    send TEXT, hit KEY...   the same without waiting (the terminal)
    settle              wait until the program wants a key
    shot NAME           OUTDIR/NAME.png (the H19's picture) and NAME.txt
    wait MS             let the machine run MS milliseconds
    disk NAME           another disk in drive 2: b is the program's, any
                        other name a copy of the boot disk
    debug COMMAND       one of the emulator's debugger's; its answer is printed
    peek SYMBOL [N]     print N bytes at a symbol of the map

The machine is h89_session_run driven step by step through --stdin.
H89SIM_RIG is fujinet-go-h89-desktop (~/Workspace/fujinet-go-h89-desktop-main),
H89SIM_BOOT the boot disk. For CP/M, H89SIM_FNDISK=1 runs B:FNDISK first;
H89SIM_SMALL=1: FT is to say there is no room for it, and CP/M to work on. H89SIM_LIVE=1: no --warp (the terminal, which
waits on the network by the clock). After the run OUTDIR/home has the
disks (boot.h8d, the program's disk as b.h8d) and data/fujinet/SD, the card.
"""
import os
import re
import shutil
import subprocess
import sys
import time

RIG = os.environ.get("H89SIM_RIG", os.path.expanduser("~/Workspace/fujinet-go-h89-desktop-main"))
BOOT = os.environ.get("H89SIM_BOOT", os.path.join(RIG, "tools/disks/boot/cpm-2.2.04-64k.h8d"))
LIVE = os.environ.get("H89SIM_LIVE") == "1"
HDOS = os.environ.get("H89SIM_OS") == "hdos"
PATIENCE = int(os.environ.get("H89SIM_PATIENCE", "120"))      # seconds without a key wanted: stuck
KEYS = {"RETURN": "return", "ESC": "esc", "TAB": "tab", "BKSP": "backspace", "DELETE": "delete",
        "UP": "up", "DOWN": "down", "LEFT": "left", "RIGHT": "right", "HOME": "home",
        "ERASE": "erase", "F1": "f1", "F2": "f2", "F3": "f3", "F4": "f4", "F5": "f5",
        "BLUE": "blue", "RED": "red", "GRAY": "gray"}


def symbols(path):
    syms = {}
    for line in open(path):
        found = re.match(r"(\S+)\s+= \$([0-9A-F]+) ;", line)
        if found:
            syms.setdefault(found.group(1), int(found.group(2), 16))
    return syms


def runner():
    for path in ("build/core/h89_session_run", "build-gnome/core/h89_session_run"):
        if os.path.exists(os.path.join(RIG, path)):
            return os.path.join(RIG, path)
    raise SystemExit("h89sim: no h89_session_run in " + RIG)


class H89:
    def __init__(self, home, disk, warp):
        cmd = [runner(), "--roms", os.path.join(RIG, "tools/roms"), "--home", home, "--timeout", "120"]
        if warp:
            cmd.append("--warp")
        cmd += ["--disk", "h17:1=" + os.path.join(home, "boot.h8d"), "--disk", "h17:2=" + disk, "--stdin"]
        self.proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True, bufsize=1)
        self.log = open(os.path.join(home, "rig.log"), "w")

    def step(self, what):
        """Run one step; its output lines (FujiNet's log prefix taken off)."""
        self.proc.stdin.write(what + "\n")
        self.proc.stdin.flush()
        out = []
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise SystemExit("h89sim: the rig went away during: " + what)
            self.log.write(line)
            line = line.rstrip("\n")
            if line.startswith("[fujinet] "):
                line = line[10:]
            if line.endswith("@@ok") or line.endswith("@@fail"):
                if line.endswith("@@fail"):
                    print("h89sim: step failed: " + what, file=sys.stderr)
                return out
            out.append(line)

    def mem(self, addr, count):
        got = []
        for line in self.step("debug mem 0x%X %d" % (addr, count)):
            found = re.match(r"^[0-9A-F]{4}\s+((?:[0-9A-F]{2} )+)", line + " ")
            if found:
                got += [int(byte, 16) for byte in found.group(1).split()]
        return got[:count]

    def close(self):
        try:
            self.proc.stdin.close()
            self.proc.wait(timeout=20)
        except Exception:
            self.proc.kill()


def main():
    disk, mapfile, script, out = sys.argv[1:5]
    out = os.path.abspath(out)
    home = os.path.join(out, "home")
    shutil.rmtree(home, ignore_errors=True)
    card = os.path.join(home, "data/fujinet/SD")
    os.makedirs(os.path.join(card, "FujiNet"))
    if os.environ.get("H89SIM_SD"):
        shutil.copytree(os.environ["H89SIM_SD"], card, dirs_exist_ok=True)
    shutil.copy(BOOT, os.path.join(home, "boot.h8d"))
    shutil.copy(disk, os.path.join(home, "b.h8d"))
    os.chmod(os.path.join(home, "boot.h8d"), 0o644)
    syms = symbols(mapfile)
    idle_at = syms["_kbd_idle"]
    taken_at = syms["_kbd_taken"]
    machine = H89(home, os.path.join(home, "b.h8d"), warp=not LIVE)
    count = [0]

    def shot(name):
        time.sleep(0.05)                # (the picture is the frame last published)
        ppm = os.path.join(out, name + ".ppm")
        machine.step("ppm " + ppm)
        txt = "\n".join(text for text in machine.step("screen") if not text.startswith("----")
                        and not re.match(r"\d\d:\d\d:\d\d\.\d+ > |CF: dev:", text)) + "\n"
        # (the rig writes the graphics characters' UTF-8 as \xHH)
        txt = re.sub(r"(?:\\x[0-9A-Fa-f]{2})+",
                     lambda hexes: bytes.fromhex(hexes.group(0).replace("\\x", "")).decode("utf-8", "replace"),
                     txt)
        open(os.path.join(out, name + ".txt"), "w").write(txt)
        try:
            from PIL import Image
            Image.open(ppm).save(os.path.join(out, name + ".png"))
            os.remove(ppm)
        except Exception as err:
            print("h89sim: no PNG: %s" % err, file=sys.stderr)
        print("SHOT " + name, file=sys.stderr)

    def idle():
        began = time.time()
        while machine.mem(idle_at, 1) != [1]:
            if time.time() - began > PATIENCE:
                print("STUCK: the program never wanted a key (line %d)" % count[0], file=sys.stderr)
                for look in ("debug regs", "debug mem 0x201B 2") + tuple(filter(None, os.environ.get("H89SIM_LOOK", "").split(";"))):
                    print("\n".join(machine.step(look)), file=sys.stderr)
                shot("stuck")
                raise SystemExit(3)
            machine.step("wait 100")

    def tap(step, wait):
        """A key. With wait: once the program wants one, and then until it
        has taken it (the terminal's keyboard is not at once)."""
        if not wait:
            machine.step(step)
            machine.step("wait 40")
            return
        idle()
        before = machine.mem(taken_at, 1)
        machine.step(step)
        began = time.time()
        while machine.mem(taken_at, 1) == before and time.time() - began < 10:
            machine.step("wait 20")

    try:
        machine.step("until H:")
        machine.step("type B\\r")
        if HDOS:
            # (it asks the date on a disk's first boot: a fresh copy each time)
            for step in ("wait 3000", "type \\x20", "wait 500", "type \\x20", "prompt ACTION? <BOOT>",
                         "type \\r", "prompt DATE (DD-MMM-YY)?", "type 26-DEC-86\\r", "prompt >",
                         "type MOUNT SY1:\\r", "wait 2000", "prompt >",
                         "type %s\\r" % os.environ.get("H89SIM_RUN", "RUN SY1:FT.ABS")):
                machine.step(step)
        else:
            machine.step("until A>")
            machine.step("wait 500")
            machine.step("prompt A>")
            if os.environ.get("H89SIM_FNDISK"):
                for step in ("type B:FNDISK\\r", "until Installed at", "wait 500", "prompt A>"):
                    machine.step(step)
            machine.step("type %s\\r" % os.environ.get("H89SIM_RUN", "B:FT"))
            if os.environ.get("H89SIM_SMALL"):          # (it is to say so, and leave a CP/M that works)
                for step in ("until Not enough memory", "prompt A>", "type DIR\\r", "until MOVCPM17", "prompt A>"):
                    machine.step(step)
                shot("small")
                print("DONE", file=sys.stderr)
                return
        machine.step("until FujiNet File Transfer")     # (its variables mean nothing before)
        for line in open(script):
            count[0] += 1
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            word = line.split(" ", 1)
            if word[0] in ("type", "send"):
                for char in word[1]:
                    tap("type " + ("\\x20" if char == " " else "\\\\" if char == "\\" else char),
                        word[0] == "type")
            elif word[0] in ("press", "hit"):
                for name in word[1].split():
                    tap("type \\x20" if name == "SPACE" else "key " + KEYS[name], word[0] == "press")
            elif word[0] == "settle":
                machine.step("wait 60")
                idle()
                machine.step("wait 60")
            elif word[0] == "shot":
                shot(word[1])
            elif word[0] == "wait":
                machine.step("wait " + word[1])
            elif word[0] == "disk":
                image = os.path.join(home, word[1] + ".h8d")
                if not os.path.exists(image):
                    shutil.copy(BOOT, image)
                machine.step("disk h17:2=" + image)
            elif word[0] == "debug":
                print("\n".join(machine.step(line)), file=sys.stderr)
            elif word[0] == "peek":
                part = word[1].split()
                print("PEEK %s %s" % (part[0], " ".join("%02X" % byte for byte in machine.mem(
                    syms["_" + part[0]], int(part[1]) if len(part) > 1 else 1))), file=sys.stderr)
            else:
                raise SystemExit("h89sim: unknown command: " + line)
        if "STACK_ROOM" in syms:        # (guard.asm painted it)
            low, high = machine.mem(6, 2)
            room = syms["STACK_ROOM"]
            left = []                   # (the debugger shows a little at a time)
            while len(left) < room:
                left += machine.mem(low + 256 * high - room + len(left), min(64, room - len(left)))
            used = room - next((pos for pos, byte in enumerate(left) if byte != 0xA5), room)
            print("STACK %d used of %d, BDOS at %02X%02X" % (used, room, high, low), file=sys.stderr)
        print("DONE", file=sys.stderr)
    finally:
        machine.close()


if __name__ == "__main__":
    main()
