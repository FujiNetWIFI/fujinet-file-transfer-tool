#!/usr/bin/env python3
"""Finish the H89's HDOS program after the link.

usage: mkhdos.py BASE WINDOW SIZE TOP

BASE is the link's output without its suffix (r2r/h89-hdos/ft): BASE.abs,
BASE.map, and the BASE_OVL_<n>.bin z80asm wrote for each overlay that
src/hdos/mmap.inc declares. FT.ABS becomes what HDOS loads (the 8-byte
header and the program), filled out to a sector, and then each overlay,
filled out to one; the program's table of them, after its mark "FTOV", is
filled in: for each overlay its first sector in the file (two bytes) and
its sectors (one). HDOS leaves the program's file open on channel -1, and
src/hdos/ovl.c reads the overlays from there.

Checked on the way: each overlay, in whole sectors, fits the window
(SIZE bytes at WINDOW),
and the program's variables end under TOP: the most HDOS leaves a program
with the FujiNet's driver FN: loaded, less the room the stack is to have
above them.
"""
import os
import re
import struct
import sys

SECTOR = 256
OVLS = 6


def main():
    base = sys.argv[1]
    window, size, top = (int(text, 0) for text in sys.argv[2:5])
    data = bytearray(open(base + ".abs", "rb").read())
    if data[0] != 0xFF or data[1] != 0x00:
        sys.exit("mkhdos: %s.abs is not an HDOS program" % base)
    load, length = struct.unpack_from("<HH", data, 2)
    if len(data) != 8 + length:
        sys.exit("mkhdos: %s.abs is %d bytes, its header says %d: packed already?"
                 % (base, len(data), 8 + length))
    mark = data.find(b"FTOV")
    if mark < 0 or data.find(b"FTOV", mark + 1) >= 0:
        sys.exit("mkhdos: the mark FTOV is not there once")
    end = None
    for line in open(base + ".map"):
        found = re.match(r"__BSS_END_tail\s+= \$([0-9A-F]+) ;", line)
        if found:
            end = int(found.group(1), 16)
    if end is None:
        sys.exit("mkhdos: no __BSS_END_tail in the map")
    data += bytes(-len(data) % SECTOR)
    sizes = []
    for num in range(1, OVLS + 1):
        part = open("%s_OVL_%d.bin" % (base, num), "rb").read()
        sizes.append(len(part))
        sectors = (len(part) + SECTOR - 1) // SECTOR
        if sectors * SECTOR > size:     # (whole sectors are read into the window)
            sys.exit("mkhdos: overlay %d is %d bytes, %d sectors, the window %d"
                     % (num, len(part), sectors, size))
        struct.pack_into("<HB", data, mark + 4 + 3 * (num - 1), len(data) // SECTOR, sectors)
        data += part + bytes(-len(part) % SECTOR)
    open(base + ".abs", "wb").write(data)
    print("FT.ABS: program %04X-%04X, variables to %04X (%d under %04X), overlays %s of %d at %04X"
          % (load, load + length - 1, end, top - end, top,
             " ".join(str(one) for one in sizes), size, window))
    if end > top:
        os.remove(base + ".abs")
        sys.exit("mkhdos: the program ends %d bytes past %04X" % (end - top, top))


if __name__ == "__main__":
    main()
