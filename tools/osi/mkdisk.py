#!/usr/bin/env python3
"""mkdisk.py BOOT.BIN PROG.BIN OUT.65d -- FT's disk for the Challenger 1P
(after Gmail's tools/osi/mkdisk.py).

Track 0 is BOOT.BIN (tools/osi/boot.s, which the ROM loads at $0E00). Then
the program, and its overlays (PROG.BIN.1 and on: src/osic1p/ovl.c reads
them itself), each on whole tracks, an OS-65D sector of up to 7 pages a
track (8 end too late to step before the next index). The loader's "FN65"
block gets the program's place, for either screen the card may be set to;
the program's "MOVL" table each overlay's first track and pages, then the
program's last track, where the boot leaves the head.

A .65d holds the bytes the 610's ACIA reads of each track, 2304 to a track,
from the index on, with no gaps."""
import sys

TRACK, PAGE, SECTOR_PAGES, TRACKS = 2304, 256, 7, 40
BOOT_AT, LOAD_AT, OVERLAYS = 0x0E00, 0x1000, 7


def bcd(value):
    return (value // 10) << 4 | value % 10


def pages(data):
    return data + bytes(-len(data) % PAGE)


def main():
    boot, prog, out = sys.argv[1:4]
    loader = bytearray(open(boot, "rb").read())
    program = bytearray(pages(open(prog, "rb").read()))
    info, table = loader.find(b"FN65"), program.find(b"MOVL")
    if info < 0 or table < 0:
        sys.exit("mkdisk: no FN65 block in the loader, or no MOVL table in the program")
    track = 1
    parts = [(track, program)]
    track += -(-len(program) // (SECTOR_PAGES * PAGE))
    program[table + 4 + 2 * OVERLAYS] = track - 1
    for num in range(1, OVERLAYS + 1):
        data = pages(open("%s.%d" % (prog, num), "rb").read())
        program[table + 2 + 2 * num:table + 4 + 2 * num] = bytes([track, len(data) // PAGE])
        parts.append((track, data))
        track += -(-len(data) // (SECTOR_PAGES * PAGE))
    if track > TRACKS:
        sys.exit("mkdisk: %d tracks, a disk has %d" % (track, TRACKS))
    block = LOAD_AT.to_bytes(2, "little") * 2 + bytes([len(program) // PAGE, 1])
    loader[info + 4:info + 16] = block * 2

    image = bytearray(TRACK * TRACKS)
    head = bytes([BOOT_AT >> 8, BOOT_AT & 0xFF, (len(loader) + PAGE - 1) // PAGE]) + loader
    image[0:len(head)] = head
    for first, data in parts:
        for idx, start in enumerate(range(0, len(data), SECTOR_PAGES * PAGE)):
            part = data[start:start + SECTOR_PAGES * PAGE]
            raw = bytes([0x43, 0x57, bcd(first + idx), 0x58, 0x76, 1, len(part) // PAGE]) + part + b"GS"
            at = (first + idx) * TRACK
            image[at:at + len(raw)] = raw
    open(out, "wb").write(image)
    print("mkdisk: %s: %d tracks, the program %d pages, overlays %s" % (
        out, track, len(program) // PAGE, " ".join(str(len(data) // PAGE) for _, data in parts[1:])))


if __name__ == "__main__":
    main()
