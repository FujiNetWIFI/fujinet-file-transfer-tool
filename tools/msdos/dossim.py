#!/usr/bin/env python3
"""dossim.py -- drive FT.EXE in MAME's IBM PC from a script of keys.

usage: dossim.py EXE MAPFILE SCRIPT OUTDIR

It comes from FujiNet Golf's tools/dossim (and FujiBarrage's, FujiBlast's
and M.U.L.E.'s before it), cut down to what a program that waits on the
keyboard needs. Boots DOSSIM_BOOT (a DOS disk with FUJINET.SYS) in MAME
with the program copied on and an AUTOEXEC.BAT that runs it, no window.
The script, one command a line, '#' for comments:

    wait N              let N of MAME's frames pass
    type TEXT           type on the keyboard (\\n Enter, \\s a space)
    press KEY...        ENTER ESC TAB BKSP SPACE UP DOWN LEFT RIGHT PGUP PGDN
                        HOME END INS DEL F1 ... F10 CLEAR (Ctrl-Backspace)
    settle              wait until the program is waiting for a key
    send TEXT, hit KEY...   type and press without waiting (the terminal
                        never waits for a key)
    shot NAME           OUTDIR/NAME.png, and NAME.txt, the screen's text
    peek SYMBOL [N]     print N bytes at a symbol of the program's data
    mem ADDR [N]        print N bytes of memory at ADDR (hex, absolute)

type and press wait for the program to want a key before each one, and a
program that does not within a minute ends the run with OUTDIR/stuck.png.
Symbols are DGROUP offsets from the linker's map; DGROUP is the CPU's DS
once the program has written 3C C3 into plat_mark.

DOSSIM_FUJINET=127.0.0.1:PORT joins COM1 through a null modem to a
fujinet-pc (RS232 build) listening for BoIP there, at DOSSIM_BAUD.
DOSSIM_FILES: more files for the boot disk. DOSSIM_FLOP2: a disk for B:.
DOSSIM_MAMEARGS: more MAME arguments (-isa1 mda for a monochrome screen).
DOSSIM_SECONDS: the longest a run may take (default 600).
"""
import os
import re
import shutil
import subprocess
import sys

MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame"))
BOOT = os.environ.get("DOSSIM_BOOT", os.path.expanduser(
    "~/Vintage/IBM 5160 PCXT/fn-dos21.img"))
# MAME's RS232_BAUD_* (src/devices/bus/rs232/rs232.h)
BAUDS = {9600: 0x07, 19200: 0x09, 38400: 0x0b, 57600: 0x0c, 115200: 0x0d}
# the 83-key keyboard's fields: the arrows are the number pad's
KEYS = {"ENTER": "Enter", "ESC": "Esc", "TAB": "Tab", "BKSP": "Backspace", "SPACE": "Space",
        "UP": "KP 8", "DOWN": "KP 2", "LEFT": "KP 4", "RIGHT": "KP 6", "PGUP": "KP 9",
        "PGDN": "KP 3", "HOME": "KP 7", "END": "KP 1", "INS": "KP 0", "DEL": "KP ."}
KEYS.update({"F%d" % num: "F%d" % num for num in range(1, 11)})
KEYS["CLEAR"] = "Left Ctrl+Backspace"   # '+': keys held together


def symbols(mapfile):
    """DGROUP offsets: the map's `seg:off  _name` lines."""
    text = open(mapfile).read()
    syms = {}
    for off, name in re.findall(r"^[0-9a-f]{4}:([0-9a-f]{4})[+*]?\s+(_\w+)\s*$", text, re.M):
        syms.setdefault(name[1:], int(off, 16))
    return syms


def make_disk(exe, out):
    disk = os.path.join(out, "a.img")
    shutil.copy(BOOT, disk)
    os.chmod(disk, 0o644)
    for name in ("AUTOEXEC.BAT", "GMAIL.EXE", "NCOPY.EXE", "NGET.EXE", "FMOUNT.EXE",
                 "CFGTSR.EXE", "FLH.EXE", "EDLIN.COM", "CONFIG.BAK", "FUJIPRN.SYS"):
        subprocess.run(["mdel", "-i", disk, "::" + name], capture_output=True)
    bat = os.path.join(out, "autoexec.bat")
    open(bat, "wb").write(b"@ECHO OFF\r\nFT\r\n")
    subprocess.run(["mcopy", "-o", "-i", disk, bat, "::AUTOEXEC.BAT"], check=True)
    subprocess.run(["mcopy", "-o", "-i", disk, exe, "::FT.EXE"], check=True)
    for name in os.environ.get("DOSSIM_FILES", "").split(":"):
        if name:
            subprocess.run(["mcopy", "-o", "-i", disk, name,
                            "::" + os.path.basename(name).upper()], check=True)
    return disk


def main():
    exe, mapfile, script, out = sys.argv[1:5]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    syms = symbols(mapfile)
    steps = []
    for line in open(script):
        line = line.split("#")[0].rstrip()
        if not line.strip():
            continue
        word = line.split()
        cmd = word[0]
        rest = line.split(None, 1)[1] if len(word) > 1 else ""
        if cmd == "wait":
            steps.append(("wait", int(word[1])))
        elif cmd in ("type", "send"):
            text = rest.replace("\\n", "\n").replace("\\s", " ")
            if cmd == "type":
                steps.append(("idle",))
            steps.append(("type", text))
        elif cmd in ("press", "hit"):
            for name in word[1:]:
                if cmd == "press":
                    steps.append(("idle",))
                steps.append(("key", KEYS[name]))
        elif cmd == "settle":
            steps.append(("wait", 6))
            steps.append(("idle",))
            steps.append(("wait", 2))       # the picture is a frame behind
        elif cmd == "shot":
            steps.append(("shot", word[1]))
        elif cmd == "peek":
            steps.append(("peek", word[1], syms[word[1]], int(word[2]) if len(word) > 2 else 1))
        elif cmd == "mem":
            steps.append(("mem", int(word[1], 16), int(word[2]) if len(word) > 2 else 1))
        else:
            sys.exit("unknown command: " + line)

    lua = ["local steps = {"]
    for step in steps:
        if step[0] in ("wait",):
            lua.append('{"wait", %d},' % step[1])
        elif step[0] == "idle":
            lua.append('{"idle"},')
        elif step[0] == "type":
            lua.append('{"type", "%s"},' % step[1].replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n"))
        elif step[0] == "key":
            lua.append('{"key", "%s"},' % step[1])
        elif step[0] == "shot":
            lua.append('{"shot", "%s"},' % step[1])
        elif step[0] == "peek":
            lua.append('{"peek", "%s", %d, %d},' % step[1:])
        elif step[0] == "mem":
            lua.append('{"mem", %d, %d},' % step[1:])
    lua.append("}")
    lua.append("""
local mark_off = %d
local idle_off = %d
local out = "%s"
local baud = %d
local limit = 60 * %d
local cpu = manager.machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
local ds = nil
local i = 1
local frames = 0
local wait_until = nil
local held = {}
local release_at = nil
local late = nil
local late_at = nil
local posted = false
local function a(off) return ds * 16 + off end
local function screen_text(name)
  -- the text page: color at B8000, monochrome at B0000
  local base = 0xB8000
  if (mem:read_u16(0x410) & 0x30) == 0x30 then base = 0xB0000 end
  local f = io.open(out .. "/" .. name .. ".txt", "w")
  for row = 0, 24 do
    local t = {}
    for col = 0, 79 do
      local c = mem:read_u8(base + (row * 80 + col) * 2)
      if c < 32 or c > 126 then c = 46 end
      t[#t + 1] = string.char(c)
    end
    f:write(table.concat(t) .. "\\n")
  end
  f:close()
end
local function snap(name)
  manager.machine.video:snapshot()
  local f = io.open(out .. "/snaps.txt", "a"); f:write(name .. "\\n"); f:close()
end
emu.register_frame_done(function()
  frames = frames + 1
  if frames == 1 and baud >= 0 then
    for tag, port in pairs(manager.machine.ioport.ports) do
      if tag:find("null_modem:RS232_[RT]XBAUD") then
        for name, field in pairs(port.fields) do field.user_value = baud end
      end
    end
  end
  if frames > limit then
    snap("timeout"); print("TIMEOUT"); manager.machine:exit(); return
  end
  if late and frames >= late_at then late:set_value(1); late = nil end
  if release_at then
    if frames < release_at then return end
    for _, f in pairs(held) do f:set_value(0) end
    held = {}; release_at = nil; wait_until = frames + 4
  end
  if ds == nil then
    local d = cpu.state["DS"].value
    if mem:read_u8(d * 16 + mark_off) == 0x3C and mem:read_u8(d * 16 + mark_off + 1) == 0xC3 then
      ds = d
      print(string.format("DGROUP %%04X (frame %%d)", ds, frames))
    else return end
  end
  while i <= #steps do
    local s = steps[i]
    if wait_until then
      if frames < wait_until then return end
      wait_until = nil
    end
    if s[1] == "wait" then
      wait_until = frames + s[2]; i = i + 1
    elseif s[1] == "idle" then
      if mem:read_u8(a(idle_off)) == 1 then
        s.since = nil; i = i + 1
      else
        s.since = s.since or frames
        if frames - s.since > 3600 then
          print("STUCK at step " .. i .. " frame " .. frames ..
                string.format(" CS:IP %%04X:%%04X", cpu.state["CS"].value, cpu.state["IP"].value))
          screen_text("stuck"); snap("stuck"); manager.machine:exit()
        end
        return
      end
    elseif s[1] == "type" then
      if not posted then
        manager.machine.natkeyboard:post(s[2]); posted = true; return
      end
      if manager.machine.natkeyboard.is_posting then return end
      posted = false; wait_until = frames + 6; i = i + 1
    elseif s[1] == "key" then
      -- one key a name: this keyboard has two called Enter, and pressing
      -- both types it twice. Of keys joined by '+' the last goes down two
      -- frames after the others, as a hand does it.
      local names = {}
      for name in s[2]:gmatch("[^+]+") do names[#names + 1] = name end
      for num, name in ipairs(names) do
        local first = nil
        for tag, port in pairs(manager.machine.ioport.ports) do
          if port.fields[name] and (first == nil or tag < first) then first = tag end
        end
        if first then
          local fld = manager.machine.ioport.ports[first].fields[name]
          if num == #names and #names > 1 then late = fld else fld:set_value(1) end
          held[#held + 1] = fld
        end
      end
      if late then late_at = frames + 2 end
      if #held == 0 then print("NOKEY " .. s[2]) end
      release_at = frames + (late and 8 or 4); i = i + 1
      return
    elseif s[1] == "shot" then
      screen_text(s[2]); snap(s[2])
      print("SHOT " .. s[2] .. " frame " .. frames)
      i = i + 1
      return
    elseif s[1] == "mem" then
      local t = {}
      for k = 0, s[3] - 1 do t[#t + 1] = string.format("%%02X", mem:read_u8(s[2] + k)) end
      print("PEEK " .. string.format("%%05X", s[2]) .. " " .. table.concat(t, " "))
      i = i + 1
    elseif s[1] == "peek" then
      local t = {}
      for k = 0, s[4] - 1 do t[#t + 1] = string.format("%%02X", mem:read_u8(a(s[3]) + k)) end
      print("PEEK " .. s[2] .. " " .. table.concat(t, " "))
      i = i + 1
    end
  end
  manager.machine:exit()
end, "dossim")
""" % (syms["plat_mark"], syms["kbd_idle"], out,
       BAUDS.get(int(os.environ.get("DOSSIM_BAUD", "115200")), -1),
       int(os.environ.get("DOSSIM_SECONDS", "600"))))
    luafile = os.path.join(out, "scenario.lua")
    open(luafile, "w").write("\n".join(lua))
    snapdir = os.path.join(out, "raw")
    subprocess.run(["rm", "-rf", snapdir, os.path.join(out, "snaps.txt")])
    disk = make_disk(os.path.abspath(exe), out)
    # DIP switches, as MAME keeps them: "tag,mask,default,value;..."
    cfgdir = os.path.join(out, "cfg")
    subprocess.run(["rm", "-rf", cfgdir])
    if os.environ.get("DOSSIM_DIPS"):
        os.makedirs(cfgdir)
        ports = "".join('<port tag="%s" type="DIPSWITCH" mask="%s" defvalue="%s" value="%s" />' %
                        tuple(one.split(",")) for one in os.environ["DOSSIM_DIPS"].split(";"))
        open(os.path.join(cfgdir, "ibm5150.cfg"), "w").write(
            '<?xml version="1.0"?>\n<mameconfig version="10"><system name="ibm5150">'
            '<input>%s</input></system></mameconfig>\n' % ports)
    cmd = ["./mame", "ibm5150", "-rompath", "roms", "-flop1", disk,
           "-video", "none", "-sound", "none", "-nothrottle", "-snapshot_directory", snapdir,
           "-cfg_directory", os.path.join(out, "cfg"), "-nvram_directory", os.path.join(out, "nvram"),
           "-autoboot_script", luafile, "-skip_gameinfo"]
    if os.environ.get("DOSSIM_FLOP2"):
        cmd += ["-flop2", os.environ["DOSSIM_FLOP2"]]
    cmd += os.environ.get("DOSSIM_MAMEARGS", "").split()
    if os.environ.get("DOSSIM_FUJINET"):
        cmd += ["-isa2:com:serport0", "null_modem", "-bitb", "socket." + os.environ["DOSSIM_FUJINET"]]
        cmd.remove("-nothrottle")       # the FujiNet's clock is real time
    run = subprocess.run(cmd, cwd=MAME, capture_output=True, text=True,
                         timeout=int(os.environ.get("DOSSIM_SECONDS", "600")) + 300)
    if os.environ.get("DOSSIM_VERBOSE"):
        print(run.stdout, run.stderr)
    for line in run.stdout.splitlines():
        if line.startswith(("PEEK", "SHOT", "DGROUP", "TIMEOUT", "STUCK", "NOKEY")):
            print(line)
    names = []
    if os.path.exists(os.path.join(out, "snaps.txt")):
        names = open(os.path.join(out, "snaps.txt")).read().split()
    folder = os.path.join(snapdir, "ibm5150")
    shots = sorted(os.listdir(folder)) if os.path.isdir(folder) else []
    for name, shot in zip(names, shots):
        os.replace(os.path.join(folder, shot), os.path.join(out, name + ".png"))


if __name__ == "__main__":
    main()
