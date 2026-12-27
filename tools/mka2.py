#!/usr/bin/env python3
"""Finish the Apple II's FT.SYSTEM after the link.

usage: mka2.py FT.a2s [RAW]

cc65's link leaves FT.a2s: an AppleSingle header, the program, and after
it the overlays (src/apple2/ovl.c); and FT.a2s.boot, the code that unpacks
the program (src/apple2/boot.s). This puts a sum of each overlay's bytes
into the program (after its mark "FTOV"), packs the program, and writes
FT.a2s again as header, unpacker, packed program, overlays. RAW, when
given, gets the same without the AppleSingle header, as the file is on a
ProDOS disk (type SYS, loaded at $2000: name it FT.SYSTEM#FF2000).

ProDOS loads a system program whole between $2000 and $BF00, so neither
the file nor the program unpacked can be longer than $9F00 bytes.

The packing (boot.s has the other side of it): pieces, each led by a byte.
  00-7F  that many bytes and one more follow as they are
  80-BF  copy (byte - 80h) + 3 bytes from 1 to 256 back; the distance
         less 1 follows
  C0-FE  copy (byte - C0h) + 4 bytes from up to 65535 back; the distance
         follows, low byte first
  FF     the end
"""
import struct
import sys

HEADER = 58
LIMIT = 0x9F00
LOAD = 0x2000
OVLS = 5
NEAR_MAX = 66
FAR_MAX = 66


def longest(data, pos, low, least, most):
    """Longest run at pos that also starts in [low, pos): (length, start)."""
    most = min(most, len(data) - pos)
    if most < least or low >= pos:
        return 0, 0
    if data.rfind(data[pos:pos + least], low, pos + least - 1) < 0:
        return 0, 0
    good, bad = least, most + 1
    while bad - good > 1:
        mid = (good + bad) // 2
        if data.rfind(data[pos:pos + mid], low, pos + mid - 1) >= 0:
            good = mid
        else:
            bad = mid
    return good, data.rfind(data[pos:pos + good], low, pos + good - 1)


def pack(data):
    """The fewest bytes that unpack to data."""
    data = bytes(data)
    size = len(data)
    big = 1 << 30
    # cost to reach each place, with a run of plain bytes open (lit) or not
    shut = [big] * (size + 1)
    lit = [big] * (size + 1)
    how_shut = [None] * (size + 1)      # (from, length, distance)
    how_lit = [None] * (size + 1)       # True: the run was opened here
    shut[0] = 0
    for pos in range(size):
        best = min(shut[pos], lit[pos])
        if lit[pos] + 1 < lit[pos + 1]:
            lit[pos + 1] = lit[pos] + 1
            how_lit[pos + 1] = False
        if shut[pos] + 2 < lit[pos + 1]:
            lit[pos + 1] = shut[pos] + 2
            how_lit[pos + 1] = True
        length, start = longest(data, pos, max(0, pos - 256), 3, NEAR_MAX)
        for part in range(3, length + 1):
            if best + 2 < shut[pos + part]:
                shut[pos + part] = best + 2
                how_shut[pos + part] = (pos, part, pos - start)
        length, start = longest(data, pos, max(0, pos - 65535), 4, FAR_MAX)
        for part in range(4, length + 1):
            if best + 3 < shut[pos + part]:
                shut[pos + part] = best + 3
                how_shut[pos + part] = (pos, part, pos - start)
    # walk back from the end
    pieces = []
    pos = size
    in_lit = lit[size] < shut[size]
    while pos:
        if in_lit:
            end = pos
            while not how_lit[pos]:
                pos -= 1
            pos -= 1
            pieces.append(("lit", pos, end))
            in_lit = False
        else:
            start, length, dist = how_shut[pos]
            pieces.append(("copy", length, dist))
            pos = start
            in_lit = lit[pos] < shut[pos]
    out = bytearray()
    for piece in reversed(pieces):
        if piece[0] == "lit":
            for spot in range(piece[1], piece[2], 128):
                run = data[spot:min(spot + 128, piece[2])]
                out.append(len(run) - 1)
                out += run
        elif piece[2] <= 256 and piece[1] <= NEAR_MAX:
            out += bytes([0x80 + piece[1] - 3, piece[2] - 1])
        else:
            out += bytes([0xC0 + piece[1] - 4, piece[2] & 255, piece[2] >> 8])
    out.append(0xFF)
    return bytes(out)


def unpack(packed):
    out = bytearray()
    pos = 0
    while True:
        lead = packed[pos]
        pos += 1
        if lead == 0xFF:
            return bytes(out)
        if lead < 0x80:
            out += packed[pos:pos + lead + 1]
            pos += lead + 1
            continue
        if lead < 0xC0:
            length, dist = lead - 0x80 + 3, packed[pos] + 1
            pos += 1
        else:
            length, dist = lead - 0xC0 + 4, packed[pos] | packed[pos + 1] << 8
            pos += 2
        for turn in range(length):
            out.append(out[-dist])


def main():
    name = sys.argv[1]
    data = bytearray(open(name, "rb").read())
    boot = bytearray(open(name + ".boot", "rb").read())
    body = data[HEADER:]
    tab = body.find(b"FTTB")
    put = body.find(b"FTOV")
    if tab < 0 or put < 0 or body.find(b"FTTB", tab + 1) >= 0 or body.find(b"FTOV", put + 1) >= 0:
        sys.exit("mka2: the marks FTTB and FTOV are not each there once")
    sizes = struct.unpack_from("<%dH" % (OVLS + 1), body, tab + 4)
    if sum(sizes) != len(body):
        sys.exit("mka2: the table says %d bytes, the file has %d" % (sum(sizes), len(body)))
    start = sizes[0]
    for num, size in enumerate(sizes[1:]):
        body[put + 4 + num] = sum(body[start:start + size]) & 0xFF
        start += size
    program, overlays = bytes(body[:sizes[0]]), bytes(body[sizes[0]:])
    packed = pack(program)
    if unpack(packed) != program:
        sys.exit("mka2: the packed program does not unpack to itself")
    base = len(boot) + len(packed)
    struct.pack_into("<3H", boot, len(boot) - 6, len(packed), LOAD + tab + 4, base)
    body = bytes(boot) + packed + overlays
    struct.pack_into(">I", data, 34, len(body))
    open(name, "wb").write(bytes(data[:HEADER]) + body)
    if len(sys.argv) > 2:
        open(sys.argv[2], "wb").write(body)
    print("FT.SYSTEM: program %d packed to %d, overlays %s, in all %d of %d bytes"
          % (len(program), len(packed), " ".join(str(size) for size in sizes[1:]),
             len(body), LIMIT))
    if len(body) > LIMIT or len(program) > LIMIT - 16:
        sys.exit("mka2: too long for ProDOS to load")


if __name__ == "__main__":
    main()
