#!/usr/bin/env python3
"""trail.py RUN.log MAP [N] -- the last N jumps (120) before adamrig's trap,
with the program's names."""
import re
import sys

line = [one for one in open(sys.argv[1]) if one.startswith("TRAP")][0]
head, jumps = line.split("by way of")
text = open(sys.argv[2]).read()
syms = sorted({(int(addr, 16), name) for name, addr in re.findall(r"^(_\w+|\w+)\s+= \$(\w+) ; addr", text, re.M)
               if not name.startswith(("l_", "__"))})
end = int(re.search(r"^__BSS_END_tail\s+= \$(\w+)", text, re.M).group(1), 16)


def name(addr):
    if addr < syms[0][0] or addr >= end:
        return "%04X" % addr
    base = [one for one in syms if one[0] <= addr][-1]
    return "%s+%X" % (base[1], addr - base[0])


print(head)
last, times = None, 0
for jump in jumps.split()[-int(sys.argv[3] if len(sys.argv) > 3 else 120):] + [None]:
    if jump == last:
        times += 1
        continue
    if last:
        print(" > ".join(name(int(one, 16)) for one in last.split(">")) + (" x%d" % times if times > 1 else ""))
    last, times = jump, 1
