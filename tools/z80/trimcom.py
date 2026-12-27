#!/usr/bin/env python3
"""trimcom.py FILE.com FILE.map -- cut a z88dk CP/M program's variables off
its end: they are zeros in the file, and the start-up code clears them."""
import re
import sys

data = open(sys.argv[1], "rb").read()
head = int(re.search(r"^__BSS_head\s+= \$([0-9A-F]+)", open(sys.argv[2]).read(), re.M).group(1), 16) - 0x100
if any(data[head:]):
    sys.exit("trimcom: %s has more than zeros past its data" % sys.argv[1])
open(sys.argv[1], "wb").write(data[:head] + bytes(-head % 128))
print("%s: %d bytes, was %d" % (sys.argv[1], head + -head % 128, len(data)))
