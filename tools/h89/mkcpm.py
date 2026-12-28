#!/usr/bin/env python3
"""Finish the H89's CP/M program after the link.

usage: mkcpm.py BASE SIZE LEAST OVL

BASE is the link's output without its suffix (r2r/h89-cpm/ft): BASE.com,
BASE.map, and the BASE_OVL_<n>.bin z80asm wrote for each part linked at the
overlays' window, SIZE bytes from 100H (src/h89-cpm/mmap.inc). The link's
file is the program alone, which starts after the window. FT.COM becomes
part 0, the memory check the CCP starts, filled out to the window's size,
and then the program without its variables: they are zeros, and the start-up
code clears them.

OVL is the overlays' file: a record with the mark "FTOV" and the build's
stamp, then each overlay, filled out to a record. The program's table, after
its own mark, gets the stamp and each overlay's first record and records.

Checked on the way: each overlay fits the window, and the program with the
least memory it makes do with fits a Heath CP/M of LEAST K.
"""
import os
import re
import sys
import zlib

RECORD = 128
OVLS = 6
BDOS64 = 0xE006         # the BDOS's entry in a 64K system


def main():
    base, size, least, out = sys.argv[1], int(sys.argv[2], 0), int(sys.argv[3]), sys.argv[4]
    syms = {}
    for line in open(base + ".map"):
        found = re.match(r"(\S+)\s+= \$([0-9A-F]+) ;", line)
        if found:
            syms.setdefault(found.group(1), int(found.group(2), 16))
    start = 0x100 + size
    head, end, need = syms["__BSS_head"], syms["__BSS_END_tail"], syms["NEED"]
    data = bytearray(open(base + ".com", "rb").read())
    if len(data) != end - start:
        sys.exit("mkcpm: %s.com is %d bytes, the link made %d: packed already?" % (base, len(data), end - start))
    if any(data[head - start:]):
        sys.exit("mkcpm: %s.com has more than zeros past its data" % base)
    del data[head - start:]
    parts = [open("%s_OVL_%d.bin" % (base, num), "rb").read() for num in range(OVLS + 1)]
    for num, part in enumerate(parts):
        if len(part) > size:
            sys.exit("mkcpm: overlay %d is %d bytes, the window %d" % (num, len(part), size))
    mark = data.find(b"FTOV")
    if mark < 0 or data.find(b"FTOV", mark + 1) >= 0:
        sys.exit("mkcpm: the mark FTOV is not there once")
    data[mark + 4:mark + 8] = stamp = zlib.crc32(bytes(data) + b"".join(parts)).to_bytes(4, "little")
    ovl = (b"FTOV" + stamp).ljust(RECORD, b"\0")
    for num in range(1, OVLS + 1):
        count = -(-len(parts[num]) // RECORD)
        data[mark + 6 + 2 * num:mark + 8 + 2 * num] = bytes((len(ovl) // RECORD, count))
        ovl += parts[num].ljust(count * RECORD, b"\0")
    if len(ovl) > 128 * RECORD:
        sys.exit("mkcpm: the overlays are more than one extent, 16K")
    data += bytes(-len(data) % RECORD)
    fits = 64 - (BDOS64 - need) // 1024
    print("FT.COM: program %04X-%04X, variables to %04X, needs %04X: a %dK CP/M; overlays %s of %d"
          % (start, head - 1, end, need, fits,
             " ".join(str(len(part)) for part in parts), size))
    if fits > least:
        os.remove(base + ".com")
        sys.exit("mkcpm: that is more than the %dK it is to run on" % least)
    open(base + ".com", "wb").write(parts[0].ljust(size, b"\0") + data)
    open(out, "wb").write(ovl)
    # z88dk's own FT.COM, beside ours: the program without its first part, no use to run
    raw = os.path.join(os.path.dirname(base), "FT.COM")
    if os.path.exists(raw) and not os.path.samefile(raw, base + ".com"):
        os.remove(raw)


if __name__ == "__main__":
    main()
