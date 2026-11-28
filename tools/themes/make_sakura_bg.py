#!/usr/bin/env python3
"""Generate themes/sakura-bg.png: plum night with blurred cherry-blossom
petals, drawn procedurally (no third-party art). Deterministic.

  python3 tools/themes/make_sakura_bg.py themes/sakura-bg.png
"""
import math
import random
import sys

from PIL import Image, ImageDraw, ImageFilter

W = H = 720
out = sys.argv[1] if len(sys.argv) > 1 else "themes/sakura-bg.png"
rnd = random.Random(20261122)

# vertical gradient: plum at the top to near-black at the bottom
img = Image.new("RGB", (W, H))
px = img.load()
top, bot = (66, 34, 52), (20, 11, 17)
for y in range(H):
    t = y / (H - 1)
    c = tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3))
    for x in range(W):
        px[x, y] = c


def petal(draw, cx, cy, r, ang, col):
    # five-lobed blossom: overlapping ellipses around the centre
    for k in range(5):
        a = ang + k * 2 * math.pi / 5
        ex, ey = cx + math.cos(a) * r * 0.55, cy + math.sin(a) * r * 0.55
        draw.ellipse([ex - r * 0.5, ey - r * 0.5, ex + r * 0.5, ey + r * 0.5], fill=col)


# far layer: many small, very blurred blossoms; near layer: fewer, sharper
for count, rmin, rmax, alpha, blur in ((40, 10, 22, 60, 9), (14, 18, 34, 90, 3)):
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    for _ in range(count):
        # denser toward the top right, like a branch out of frame
        x = int(W * (0.35 + 0.65 * rnd.random() ** 0.7))
        y = int(H * 0.75 * rnd.random() ** 1.6)
        r = rnd.uniform(rmin, rmax)
        col = (240 + rnd.randint(-10, 10), 150 + rnd.randint(-20, 20), 180 + rnd.randint(-15, 15), alpha)
        petal(d, x, y, r, rnd.uniform(0, math.pi), col)
    layer = layer.filter(ImageFilter.GaussianBlur(blur))
    img.paste(layer, (0, 0), layer)

img.save(out, optimize=True)
print(out)
