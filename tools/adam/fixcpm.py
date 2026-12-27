#!/usr/bin/env python3
"""fixcpm.py DISK.dsk -- mend the Adam CP/M boot disk MekkoGX starts from.

blank160-bootable.dsk (retrobattlestations.com) has sector 24 filled with
E5: 512 bytes in the middle of the BDOS, D600H on, where it writes to disks.
It boots, lists and reads, and the first write runs into nothing. All its
other system sectors are those of a good Coleco CP/M 2.2 disk;
bdos-hole.bin is that disk's sector 24, Digital Research's BDOS as linked
for this system."""
import os
import sys

SECTOR, HOLE = 512, 24
disk = bytearray(open(sys.argv[1], "rb").read())
part = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "bdos-hole.bin"), "rb").read()
here = disk[HOLE * SECTOR:(HOLE + 1) * SECTOR]
if here == part:
    sys.exit(0)
if here.count(0xE5) < SECTOR - 16:
    sys.exit("fixcpm: %s: sector %d is not the hole this knows" % (sys.argv[1], HOLE))
disk[HOLE * SECTOR:(HOLE + 1) * SECTOR] = part
open(sys.argv[1], "wb").write(disk)
print("%s: the BDOS mended" % sys.argv[1])
