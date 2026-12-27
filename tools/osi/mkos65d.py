#!/usr/bin/env python3
"""mkos65d.py: OS-65D V3 data disks (.65d) on the host, for FT's tests.

  mkos65d.py make OUT [FILE=NAME ...]   files as PUT stores them: a sector of up
                                        to eight pages a track, 0s to the page
  mkos65d.py ls IMAGE                   the directory; exit 1 when something is wrong
  mkos65d.py get IMAGE NAME OUT         a file's sectors, one after another

The layout is fujinet-osi's tools/os65d.py's: 40 tracks of 2304 bytes, each
43 57 <track, BCD> 58, then sectors 76 <number> <pages> data 47 53; the
directory is track 12's sectors 1 and 2."""
import sys

TRACK, TRACKS, PAGE, DIR = 2304, 40, 256, 12


def bcd(val):
    return (val // 10) << 4 | val % 10


def unbcd(val):
    return (val >> 4) * 10 + (val & 15)


def pack(num, sectors):
    raw = bytes([0x43, 0x57, bcd(num), 0x58])
    for sec, data in sectors:
        raw += bytes([0x76, sec, len(data) // PAGE]) + data + b"GS"
    assert len(raw) <= TRACK
    return raw + bytes(TRACK - len(raw))


def sectors(img, num):
    raw = img[num * TRACK:(num + 1) * TRACK]
    if raw[:4] != bytes([0x43, 0x57, bcd(num), 0x58]):
        raise ValueError("track %d has no header" % num)
    pos, found = 4, []
    while pos + 3 < TRACK and raw[pos] == 0x76:
        end = pos + 3 + raw[pos + 2] * PAGE
        if raw[end:end + 2] != b"GS":
            raise ValueError("track %d sector %d has no end mark" % (num, raw[pos + 1]))
        found.append((raw[pos + 1], raw[pos + 3:end]))
        pos = end + 2
    return found


def entries(img):
    area = dict(sectors(img, DIR))
    raw = area[1] + area[2]
    return [(raw[at:at + 6].decode("latin-1").rstrip(), unbcd(raw[at + 6]), unbcd(raw[at + 7]))
            for at in range(0, 512, 8) if raw[at:at + 6] != b"######"]


def main():
    args = sys.argv[1:]
    if args[:1] == ["make"]:
        img = bytearray(TRACK * TRACKS)
        for num in range(1, TRACKS):
            img[num * TRACK:(num + 1) * TRACK] = pack(num, [])
        listing, at = b"OS65D3" + bytes([0, bcd(DIR)]), DIR + 1
        for spec in args[2:]:
            host, name = spec.rsplit("=", 1)
            data = open(host, "rb").read()
            data += bytes(-len(data) % PAGE)
            first = at
            for start in range(0, len(data), 8 * PAGE):
                img[at * TRACK:(at + 1) * TRACK] = pack(at, [(1, data[start:start + 8 * PAGE])])
                at += 1
            listing += name.ljust(6).encode() + bytes([bcd(first), bcd(at - 1)])
        listing += (b"######\0\0" * 64)[:512 - len(listing)]
        img[DIR * TRACK:(DIR + 1) * TRACK] = pack(DIR, [(1, listing[:256]), (2, listing[256:]), (3, b"\x55" * 512)])
        open(args[1], "wb").write(img)
    elif args[:1] == ["ls"]:
        img, used, bad = open(args[1], "rb").read(), {}, 0
        if [sec for sec, _ in sectors(img, DIR)] != [1, 2, 3] or dict(sectors(img, DIR))[3] != b"\x55" * 512:
            print("PROBLEM: the directory track lost its other sector")
            bad = 1
        for name, first, last in entries(img):
            size = 0
            for num in range(first, last + 1):
                if num in used:
                    print("PROBLEM: track %d is %s's and %s's" % (num, used[num], name))
                    bad = 1
                used[num] = name
                if name != "OS65D3":
                    size += sum(len(data) for _, data in sectors(img, num))
            print("%-6s tracks %d-%d, %d bytes" % (name, first, last, size))
        sys.exit(bad)
    elif args[:1] == ["get"]:
        img = open(args[1], "rb").read()
        for name, first, last in entries(img):
            if name == args[2]:
                open(args[3], "wb").write(b"".join(data for num in range(first, last + 1)
                                                   for _, data in sectors(img, num)))
                return
        sys.exit("mkos65d: no %s there" % args[2])
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
