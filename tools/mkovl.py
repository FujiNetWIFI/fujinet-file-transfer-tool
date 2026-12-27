#!/usr/bin/env python3
"""Pack the Atari build's overlays into FT.OVL and stamp the program.

usage: mkovl.py FT.COM COUNT OUT.OVL

The linker leaves each overlay in a file named after the program, with its
number added. Each goes into a 2048-byte slot:
'F' 'T', the overlay's number, its length (low, high), a two-byte stamp, a
spare byte, then the overlay, padded with zeros. The stamp is a CRC of all
the overlays; the same two bytes are written into FT.COM after the bytes
"FTOV" (src/atari/ovl.c), so the program takes only the FT.OVL it was built
with.
"""
import sys
import zlib

SLOT = 2048
HEAD = 8


def main():
    com, count, out = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    parts = [open("%s.%d" % (com, num), "rb").read() for num in range(1, count + 1)]
    crc = zlib.crc32(b"".join(parts)) & 0xFFFF
    stamp = bytes([crc & 0xFF, crc >> 8])
    with open(out, "wb") as ovl:
        for num, part in enumerate(parts, 1):
            if len(part) > SLOT - HEAD:
                sys.exit("overlay %d is %d bytes, the slot holds %d" % (num, len(part), SLOT - HEAD))
            head = b"FT" + bytes([num, len(part) & 0xFF, len(part) >> 8]) + stamp + b"\0"
            ovl.write((head + part).ljust(SLOT, b"\0"))
    prog = bytearray(open(com, "rb").read())
    mark = prog.find(b"FTOV")
    if mark < 0 or prog.find(b"FTOV", mark + 1) >= 0:
        sys.exit("FTOV must be in %s exactly once" % com)
    prog[mark + 4:mark + 6] = stamp
    open(com, "wb").write(prog)
    print("%s: %d overlays, stamp %04X; largest %d of %d bytes"
          % (out, count, crc, max(len(part) for part in parts), SLOT - HEAD))


if __name__ == "__main__":
    main()
