#!/usr/bin/env bash
# mkdisks.sh -- H89 disk images (.h8d, 100K hard-sector) with the program:
#   r2r/h89-cpm/ft-cpm.h8d     FT.COM and FT.OVL, a data disk for
#                              CP/M's second drive
#   r2r/h89-hdos/ft-hdos.h8d   FT.ABS, for SY1: (MOUNT SY1:, RUN SY1:FT)
# Needs both builds; the images are made by z88dk's appmake in defoogi.
set -euo pipefail
cd "$(dirname "$0")/../.."
cp r2r/h89-cpm/ft.com build/FT.COM
cp r2r/h89-cpm/FT.OVL build/FT.OVL
defoogi sh -c 'cd build && z88dk-appmake +cpmdisk -f hz89 --container raw --no-com-file -b FT.COM -a FT.OVL -o ft-cpm.h8d' > /dev/null
python3 tools/h89/cpm-dir-fixup.py build/ft-cpm.h8d
mv build/ft-cpm.h8d r2r/h89-cpm/ft-cpm.h8d
defoogi python3 tools/h89/hdosfs.py blank r2r/h89-hdos/ft-hdos.h8d --label FT > /dev/null
python3 -I tools/h89/hdosfs.py put r2r/h89-hdos/ft-hdos.h8d r2r/h89-hdos/ft.abs --name FT.ABS
python3 -I tools/h89/hdosfs.py ls r2r/h89-hdos/ft-hdos.h8d --check | head -2
