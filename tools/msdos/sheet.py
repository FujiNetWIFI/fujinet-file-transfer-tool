#!/usr/bin/env python3
"""sheet.py OUT.png SHOT.png ... -- a contact sheet of the PC rig's shots.
MAME's snapshots of an 80-column text screen are 640 x 200: each is shown
at 640 x 400, as a monitor shows it."""
import os
import sys
from PIL import Image, ImageDraw

COLS = 3
out, shots = sys.argv[1], sys.argv[2:]
imgs = [Image.open(name).convert("RGB") for name in shots]
imgs = [img.resize((640, 400), Image.NEAREST) if img.size[1] <= 240 else img for img in imgs]
wid, hgt = imgs[0].size
rows = (len(imgs) + COLS - 1) // COLS
sheet = Image.new("RGB", (COLS * (wid + 8) + 8, rows * (hgt + 28) + 8), (32, 32, 32))
draw = ImageDraw.Draw(sheet)
for num, (name, img) in enumerate(zip(shots, imgs)):
    left = 8 + (num % COLS) * (wid + 8)
    top = 8 + (num // COLS) * (hgt + 28)
    sheet.paste(img, (left, top))
    draw.text((left + 4, top + hgt + 6), os.path.basename(name)[:-4], fill=(220, 220, 220))
sheet.save(out)
