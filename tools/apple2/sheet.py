#!/usr/bin/env python3
"""sheet.py OUT.png SHOT.png ... -- a contact sheet of the Apple II rig's shots.
The emulator's picture leaves every other line dark, as a monitor's scan
lines; here each is filled from the line above so the text reads."""
import os
import sys
from PIL import Image, ImageDraw

COLS = 3
out, shots = sys.argv[1], sys.argv[2:]


def whole(name):
    img = Image.open(name).convert("RGB")
    wid, hgt = img.size
    rows = [img.crop((0, row, wid, row + 1)) for row in range(0, hgt, 2)]
    for num, row in enumerate(rows):
        img.paste(row, (0, 2 * num + 1))
    return img


imgs = [whole(name) for name in shots]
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
