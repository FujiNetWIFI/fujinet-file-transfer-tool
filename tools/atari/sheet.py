#!/usr/bin/env python3
"""sheet.py OUT.png SHOT.png ... -- a contact sheet of rig screenshots."""
import os
import sys
from PIL import Image, ImageDraw

COLS = 4
out, shots = sys.argv[1], sys.argv[2:]
ims = [Image.open(name) for name in shots]
wid, hgt = ims[0].size
rows = (len(ims) + COLS - 1) // COLS
sheet = Image.new("RGB", (COLS * (wid + 8) + 8, rows * (hgt + 28) + 8), (32, 32, 32))
draw = ImageDraw.Draw(sheet)
for num, (name, img) in enumerate(zip(shots, ims)):
    left = 8 + (num % COLS) * (wid + 8)
    top = 8 + (num // COLS) * (hgt + 28)
    sheet.paste(img, (left, top))
    draw.text((left + 4, top + hgt + 6), os.path.basename(name)[:-4], fill=(220, 220, 220))
sheet.save(out)
