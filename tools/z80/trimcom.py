#!/usr/bin/env python3
"""trimcom.py FILE.com FILE.map -- cut a z88dk CP/M program's variables off
its end: they are zeros in the file, and the start-up code clears them. And
have it start at _cpm_guard (src/adam_cpm/guard.asm), which goes on, if there
is memory enough, to where the program's first jump went."""
import re
import sys

START = bytes.fromhex("EB04EBC3")       # z88dk's first bytes, up to the jump's address

data = bytearray(open(sys.argv[1], "rb").read())
syms = {}
for line in open(sys.argv[2]):
    found = re.match(r"(\S+)\s+= \$([0-9A-F]+) ;", line)
    if found:
        syms.setdefault(found.group(1), int(found.group(2), 16))
head = syms["__BSS_head"] - 0x100
if any(data[head:]):
    sys.exit("trimcom: %s has more than zeros past its data" % sys.argv[1])
guard, onward = syms["_cpm_guard"], syms["_cpm_guard_go"] - 0x100
if data[:4] != START or data[onward:onward + 3] != b"\xC3\0\0":
    sys.exit("trimcom: %s does not start as expected" % sys.argv[1])
data[onward + 1:onward + 3] = data[4:6]
data[4:6] = guard.to_bytes(2, "little")
open(sys.argv[1], "wb").write(data[:head] + bytes(-head % 128))
print("%s: %d bytes, was %d" % (sys.argv[1], head + -head % 128, len(data)))
