#!/usr/bin/env python3
"""Generate Smartisan-style app icons for the tiles that have no vendor icon.

Also copies the extracted Smartisan status-bar icons into assets/appicons with
stable names used by src/ui.c.
"""
import math
import os
import shutil

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "appicons")
STATUS = os.path.join(ROOT, "work", "res", "status")
S = 192
SS = 4
N = S * SS


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def background(top, bottom):
    im = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for y in range(N):
        t = y / (N - 1)
        d.line([(0, y), (N, y)], fill=lerp(top, bottom, t) + (255,))
    # rounded-square mask
    mask = Image.new("L", (N, N), 0)
    md = ImageDraw.Draw(mask)
    md.rounded_rectangle([0, 0, N - 1, N - 1], radius=44 * SS, fill=255)
    im.putalpha(mask)
    # top gloss
    gloss = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    gd = ImageDraw.Draw(gloss)
    gd.ellipse([-N * 0.35, -N * 0.62, N * 1.35, N * 0.42], fill=(255, 255, 255, 26))
    gloss.putalpha(Image.composite(gloss.getchannel("A"), Image.new("L", (N, N), 0), mask))
    im = Image.alpha_composite(im, gloss)
    # inner border
    bd = ImageDraw.Draw(im)
    bd.rounded_rectangle([1 * SS, 1 * SS, N - 1 * SS, N - 1 * SS],
                         radius=43 * SS, outline=(255, 255, 255, 42), width=2 * SS)
    return im


def glyph_layer():
    return Image.new("RGBA", (N, N), (0, 0, 0, 0))


def line(d, pts, w=13, col=(255, 255, 255, 245)):
    d.line(pts, fill=col, width=w * SS, joint="curve")


def gear_icon():
    im = background((92, 98, 110), (54, 58, 67))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    cx = cy = N / 2
    radius = 47 * SS
    # teeth as radial rounded bars
    for i in range(8):
        a = math.radians(i * 45)
        x0 = cx + math.cos(a) * (radius - 7 * SS)
        y0 = cy + math.sin(a) * (radius - 7 * SS)
        x1 = cx + math.cos(a) * (radius + 11 * SS)
        y1 = cy + math.sin(a) * (radius + 11 * SS)
        line(d, [(x0, y0), (x1, y1)], w=15)
    d.ellipse([cx - radius, cy - radius, cx + radius, cy + radius],
              outline=(255, 255, 255, 245), width=13 * SS)
    d.ellipse([cx - 15 * SS, cy - 15 * SS, cx + 15 * SS, cy + 15 * SS],
              outline=(255, 255, 255, 245), width=11 * SS)
    return Image.alpha_composite(im, g)


def monitor_icon():
    im = background((58, 116, 170), (30, 66, 105))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    d.rounded_rectangle([38 * SS, 42 * SS, 154 * SS, 126 * SS], radius=9 * SS,
                        outline=(255, 255, 255, 245), width=11 * SS)
    d.line([(96 * SS, 126 * SS), (96 * SS, 145 * SS)], fill=(255, 255, 255, 245), width=10 * SS)
    d.rounded_rectangle([66 * SS, 145 * SS, 126 * SS, 154 * SS], radius=4 * SS,
                        fill=(255, 255, 255, 245))
    return Image.alpha_composite(im, g)


def wifi_icon():
    im = background((46, 134, 193), (27, 79, 122))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    cx, cy = N / 2, 132 * SS
    for r in (32, 56, 80):
        d.arc([cx - r * SS, cy - r * SS, cx + r * SS, cy + r * SS],
              start=205, end=335, fill=(255, 255, 255, 245), width=12 * SS)
    d.ellipse([cx - 10 * SS, cy - 10 * SS, cx + 10 * SS, cy + 10 * SS],
              fill=(255, 255, 255, 245))
    return Image.alpha_composite(im, g)


def bluetooth_icon():
    im = background((45, 125, 210), (25, 74, 135))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    cx = N / 2
    line(d, [(cx, 38 * SS), (cx, 154 * SS)], w=12)
    line(d, [(cx, 38 * SS), (cx + 38 * SS, 72 * SS)], w=12)
    line(d, [(cx + 38 * SS, 72 * SS), (cx - 32 * SS, 122 * SS)], w=12)
    line(d, [(cx, 154 * SS), (cx + 38 * SS, 120 * SS)], w=12)
    line(d, [(cx + 38 * SS, 120 * SS), (cx - 32 * SS, 70 * SS)], w=12)
    return Image.alpha_composite(im, g)


def bookmark_icon():
    im = background((214, 137, 49), (158, 85, 27))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    d.line([(60 * SS, 44 * SS), (60 * SS, 154 * SS), (96 * SS, 126 * SS),
            (132 * SS, 154 * SS), (132 * SS, 44 * SS)],
           fill=(255, 255, 255, 245), width=12 * SS, joint="curve")
    return Image.alpha_composite(im, g)


def info_icon():
    im = background((201, 74, 70), (139, 43, 42))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    cx = cy = N / 2
    d.ellipse([cx - 54 * SS, cy - 54 * SS, cx + 54 * SS, cy + 54 * SS],
              outline=(255, 255, 255, 245), width=11 * SS)
    d.ellipse([cx - 7 * SS, cy - 38 * SS, cx + 7 * SS, cy - 24 * SS],
              fill=(255, 255, 255, 245))
    d.rounded_rectangle([cx - 6 * SS, cy - 12 * SS, cx + 6 * SS, cy + 38 * SS],
                        radius=6 * SS, fill=(255, 255, 255, 245))
    return Image.alpha_composite(im, g)


def power_icon():
    im = background((104, 112, 124), (59, 64, 73))
    g = glyph_layer()
    d = ImageDraw.Draw(g)
    cx, cy = N / 2, N / 2 + 7 * SS
    d.arc([cx - 47 * SS, cy - 47 * SS, cx + 47 * SS, cy + 47 * SS],
          start=300, end=240, fill=(255, 255, 255, 245), width=13 * SS)
    d.line([(cx, cy - 65 * SS), (cx, cy - 13 * SS)], fill=(255, 255, 255, 245), width=13 * SS)
    return Image.alpha_composite(im, g)


def save(im, name):
    im = im.resize((S, S), Image.LANCZOS)
    im.save(os.path.join(OUT, name), "PNG")
    print("wrote", name)


def main():
    os.makedirs(OUT, exist_ok=True)
    save(gear_icon(), "app_icon_settings.png")
    save(monitor_icon(), "app_icon_system.png")
    save(wifi_icon(), "app_icon_network.png")
    save(bluetooth_icon(), "app_icon_bluetooth.png")
    save(bookmark_icon(), "app_icon_favorites.png")
    save(info_icon(), "app_icon_info.png")
    save(power_icon(), "app_icon_power.png")

    copies = {
        "bat_0.png": "status_bat.png",
        "wifi_1.png": "status_wifi.png",
        "wifi_0.png": "status_wifi_off.png",
        "bluetooth.png": "status_bt.png",
        "spk.png": "status_spk.png",
    }
    for src, dst in copies.items():
        shutil.copyfile(os.path.join(STATUS, src), os.path.join(OUT, dst))
        print("copied", src, "->", dst)


if __name__ == "__main__":
    main()
