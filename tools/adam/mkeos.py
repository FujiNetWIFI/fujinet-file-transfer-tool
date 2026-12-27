#!/usr/bin/env python3
"""mkeos.py: EOS disks (.dsk, 160K) and tapes (.ddp, 256K) on the host.

  mkeos.py make OUT [--boot FT.ddp] [FILE=NAME.T ...]
  mkeos.py ls IMAGE
  mkeos.py get IMAGE NAME.T OUT

make: an empty medium with a three-block directory. --boot: z88dk's image
of the program (its loader in block 0, the program from block 1 on); the
program goes in as the file FT.2, and the loader in block 0 is told where
that starts, so the medium boots it and is an EOS medium all the same.
Names are as FT shows them: the letter after the dot is the EOS type, a
digit a control character (2 = control-B, a program for EOS).

Checked against eosfs (github.com/tschak909/eosfs), whose description of
the directory this follows."""
import struct
import sys

BLOCK, ENT, PER, DIRS = 1024, 26, 39, 3
LOADER_START = bytes([0x11, 0x01, 0x00])        # ld de,1: the program's first block


def spots(name, num):
    """Where a block's two halves are in the image: a .dsk has its sectors 5:1."""
    if name.lower().endswith(".ddp"):
        return num * BLOCK, num * BLOCK + 512
    return num * BLOCK, num * BLOCK + (5 * 512 if num % 4 < 2 else 5 * 512 - 4096)


def get_block(name, img, num):
    one, two = spots(name, num)
    return bytes(img[one:one + 512] + img[two:two + 512])


def put_block(name, img, num, data):
    data = data + bytes(BLOCK - len(data))
    one, two = spots(name, num)
    img[one:one + 512] = data[:512]
    img[two:two + 512] = data[512:]


def eos_name(text):
    base, kind = text.rsplit(".", 1)
    code = int(kind) if kind.isdigit() else ord(kind)
    return (base.encode() + bytes([code, 3])).ljust(12)


def shown(raw):
    text = raw[:raw.index(3)]
    kind = chr(text[-1] + 48) if text[-1] < 10 else chr(text[-1])
    return text[:-1].decode("latin-1") + "." + kind


def entry(name, attr, start, room, used, last):
    return (name.ljust(12)[:12] + bytes([attr]) + struct.pack("<IHHH", start, room, used, last)
            + bytes([86, 12, 26]))


def make(out, boot, files):
    count = 256 if out.lower().endswith(".ddp") else 160
    img = bytearray(count * BLOCK)
    items = []
    loader = b""
    if boot:
        data = open(boot, "rb").read()
        loader = data[:BLOCK]
        if loader.count(LOADER_START) != 1:
            sys.exit("mkeos: %s: not the loader this knows" % boot)
        many = loader[loader.index(b"\xd3\x7f\x06") + 3]        # ld b,blocks
        prog = data[BLOCK:BLOCK * (1 + many)]
        if len(data) > BLOCK * (1 + many) and any(data[BLOCK * (1 + many):]):
            sys.exit("mkeos: %s has more than its loader loads" % boot)
        items.append((eos_name("FT.2"), prog))
        loader = loader.replace(LOADER_START, bytes([0x11]) + struct.pack("<H", 1 + DIRS))
    for spec in files:
        host, name = spec.rsplit("=", 1)
        items.append((eos_name(name), open(host, "rb").read()))
    put_block(out, img, 0, loader)
    ents = [entry(b"FT\x03", 0x80 | DIRS, 0xFF00AA55, count, 0, 0),
            entry(b"BOOT\x03", 0x88, 0, 1, 1, 0),
            entry(b"DIRECTORY\x03", 0xC8, 1, DIRS, DIRS, BLOCK)]
    at = 1 + DIRS
    for name, data in items:
        used = max(1, (len(data) + BLOCK - 1) // BLOCK)
        if at + used > count:
            sys.exit("mkeos: %s is full" % out)
        for num in range(used):
            put_block(out, img, at + num, data[num * BLOCK:(num + 1) * BLOCK])
        ents.append(entry(name, 0x10, at, used, used, len(data) - (used - 1) * BLOCK))
        at += used
    ents.append(entry(b"BLOCKS LEFT\x03", 0x01, at, count - at, 0, 0))
    for num in range(DIRS):
        put_block(out, img, 1 + num, b"".join(ents[num * PER:(num + 1) * PER]))
    open(out, "wb").write(img)


def read(name):
    """Files as (name, attribute, start, room, used, last); the free blocks; faults."""
    img = open(name, "rb").read()
    files, bad, taken = [], [], {}
    first = get_block(name, img, 1)
    dirs = first[12] & 0x7F
    for num in range(dirs * PER):
        raw = get_block(name, img, 1 + num // PER)[num % PER * ENT:][:ENT]
        start, room, used, last = struct.unpack_from("<IHHH", raw, 13)
        if num == 0:
            continue
        if raw[12] & 1:
            if start + room != len(img) // BLOCK:
                bad.append("BLOCKS LEFT ends at %d" % (start + room))
            return img, files, (start, room), bad
        for block in range(start, start + room):
            if block in taken:
                bad.append("block %d is in two files" % block)
            taken[block] = 1
        if used > room:
            bad.append("%r uses more than it has" % raw[:12])
        if not raw[12] & 0x0C:
            files.append((shown(raw), raw[12], start, room, used, last))
    return img, files, None, bad + ["no BLOCKS LEFT"]


def main():
    args = sys.argv[1:]
    if args[:1] == ["make"] and len(args) > 1:
        boot = None
        rest = args[2:]
        if rest[:1] == ["--boot"]:
            boot, rest = rest[1], rest[2:]
        make(args[1], boot, rest)
        return
    if args[:1] == ["ls"]:
        _, files, free, bad = read(args[1])
        for name, attr, start, room, used, last in files:
            print("%-13s %7d  attr %02X  blocks %d-%d of %d" % (
                name, (used - 1) * BLOCK + last if used else 0, attr, start, start + used - 1, room))
        print("free %s" % (free,))
        for one in bad:
            print("PROBLEM: " + one)
        sys.exit(1 if bad else 0)
    if args[:1] == ["get"]:
        img, files, _, _ = read(args[1])
        for name, _, start, _, used, last in files:
            if name == args[2]:
                data = b"".join(get_block(args[1], img, start + num) for num in range(used))
                open(args[3], "wb").write(data[:(used - 1) * BLOCK + last])
                return
        sys.exit("mkeos: no %s there" % args[2])
    sys.exit(__doc__)


if __name__ == "__main__":
    main()
