#!/usr/bin/env python3
"""Tile any number of screenshots, each labelled with its file name, into one contact sheet.

  python3 -I godot_contact_sheet.py OUT.png [--cols N] [--width W] IMG...

Also writes OUT.jpg, a copy under 400 KB (quality and then size lowered until it fits).
"""
import argparse, io, math, os

from PIL import Image, ImageDraw, ImageFont

ap = argparse.ArgumentParser()
ap.add_argument("out")
ap.add_argument("imgs", nargs="+")
ap.add_argument("--cols", type=int, default=0)
ap.add_argument("--width", type=int, default=560, help="width of one tile in pixels")
a = ap.parse_args()
imgs = [p for p in a.imgs if os.path.exists(p)]
if not imgs:
    raise SystemExit("no images")
cols = a.cols or max(1, min(6, math.ceil(math.sqrt(len(imgs) * 1.2))))
rows = math.ceil(len(imgs) / cols)
first = Image.open(imgs[0])
tw = a.width
th = round(tw * first.height / first.width)
lab = 26
try:
    font = ImageFont.truetype("DejaVuSans.ttf", 18)
except OSError:
    font = ImageFont.load_default()
sheet = Image.new("RGB", (cols * tw, rows * (th + lab)), (24, 24, 24))
d = ImageDraw.Draw(sheet)
for i, p in enumerate(imgs):
    r, c = divmod(i, cols)
    im = Image.open(p).convert("RGB").resize((tw, th), Image.LANCZOS)
    x, y = c * tw, r * (th + lab)
    sheet.paste(im, (x, y + lab))
    d.text((x + 6, y + 3), os.path.splitext(os.path.basename(p))[0], fill=(230, 230, 230), font=font)
sheet.save(a.out)
jpg = os.path.splitext(a.out)[0] + ".jpg"
im = sheet
while True:
    for q in (85, 75, 65, 55):
        buf = io.BytesIO()
        im.save(buf, "JPEG", quality=q, optimize=True)
        if buf.tell() < 400 * 1024:
            open(jpg, "wb").write(buf.getvalue())
            print("CONTACT", a.out, jpg, f"{buf.tell() // 1024} KB", f"{len(imgs)} images")
            raise SystemExit(0)
    im = im.resize((int(im.width * 0.8), int(im.height * 0.8)), Image.LANCZOS)
