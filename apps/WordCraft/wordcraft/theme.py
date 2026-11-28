"""Visual language for WordCraft: warm paper, ink, coral and mint."""

from __future__ import annotations

import os
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

APP_DIR = Path(__file__).resolve().parent
ASSETS = APP_DIR / "assets"
FONT_DIR = ASSETS / "fonts"


class C:
    BG = (247, 242, 232, 255)
    BG_2 = (241, 232, 218, 255)
    PAPER = (255, 252, 246, 255)
    CARD = (255, 255, 255, 255)
    INK = (30, 36, 48, 255)
    INK_2 = (55, 63, 78, 255)
    MUTED = (122, 127, 138, 255)
    MUTED_2 = (154, 158, 166, 255)
    LINE = (230, 222, 208, 255)
    LINE_2 = (239, 233, 223, 255)
    CORAL = (255, 107, 90, 255)
    CORAL_DARK = (226, 78, 61, 255)
    CORAL_SOFT = (255, 226, 219, 255)
    MINT = (47, 191, 159, 255)
    MINT_DARK = (26, 148, 121, 255)
    MINT_SOFT = (219, 246, 238, 255)
    GOLD = (242, 181, 68, 255)
    GOLD_SOFT = (255, 241, 205, 255)
    NAVY = (32, 40, 54, 255)
    NAVY_2 = (43, 53, 70, 255)
    WHITE = (255, 255, 255, 255)
    SHADOW = (80, 62, 40, 22)


def blend(fg, bg, a: int):
    """Flatten a translucent colour onto a known backdrop.

    Pillow writes RGBA tuples straight into the buffer instead of compositing,
    and the device uploads that buffer as an alpha-blended texture over black.
    Any half-transparent fill therefore turns into a see-through hole, so every
    tint in this UI is resolved to an opaque colour up front.
    """
    t = max(0, min(255, a)) / 255.0
    return (round(fg[0] * t + bg[0] * (1 - t)),
            round(fg[1] * t + bg[1] * (1 - t)),
            round(fg[2] * t + bg[2] * (1 - t)), 255)


# Tints resolved against the surface they actually sit on.
C.WHITE_70 = blend(C.WHITE, C.NAVY, 178)
C.WHITE_40 = blend(C.WHITE, C.NAVY, 102)
C.SHADOW = blend((80, 62, 40), C.BG, 18)
C.SHADOW_20 = blend((80, 62, 40), C.BG, 20)
C.SHADOW_MID = blend((80, 62, 40), C.BG, 16)
C.SHADOW_SOFT = blend((80, 62, 40), C.BG, 14)
C.SHADOW_HERO = blend((50, 38, 24), C.BG, 38)
C.SHADOW_HERO_SOFT = blend((50, 38, 24), C.BG, 32)
C.SHADOW_IMG = blend((72, 55, 35), C.BG, 30)
C.RING = (245, 243, 239, 255)
C.TAG = (252, 251, 248, 255)
C.CAP_ON_CORAL = blend(C.WHITE, C.CORAL, 240)
C.NAVY_GLASS_40 = blend(C.WHITE, C.NAVY, 40)
# Navy-on-navy furniture.
C.NAVY_DOT = blend(C.WHITE, C.NAVY, 45)
C.NAVY_LINE = blend(C.WHITE, C.NAVY, 22)
C.NAVY_TRACK = blend(C.WHITE, C.NAVY, 35)
C.NAVY_DIM = blend(C.WHITE, C.NAVY, 16)
C.NAVY_EDGE = blend(C.WHITE, C.NAVY, 28)
C.NAVY_GLASS = blend(C.WHITE, C.NAVY, 20)
C.NAVY_WAVE = blend(C.WHITE, C.NAVY, 70)
C.NAVY_CAP = blend(C.WHITE, C.NAVY, 30)
C.NAVY_CAP_EDGE = blend(C.WHITE, C.NAVY, 52)
C.NAVY_FADE = blend(C.WHITE, C.NAVY, 110)


def _font_candidates(bold: bool) -> list[str]:
    name = "Bold" if bold else "Regular"
    return [
        str(FONT_DIR / f"NotoSansSC-{name}.otf"),
        "/mnt/vendor/bin/default.ttf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
        "C:/Windows/Fonts/msyhbd.ttc" if bold else "C:/Windows/Fonts/msyh.ttc",
        "C:/Windows/Fonts/simhei.ttf",
    ]


class FontBook:
    def __init__(self) -> None:
        self._cache: dict[tuple[int, bool], ImageFont.FreeTypeFont] = {}
        self._phonetic_cache: dict[int, ImageFont.FreeTypeFont] = {}
        self._paths: dict[bool, str | None] = {}
        for bold in (False, True):
            for p in _font_candidates(bold):
                if os.path.exists(p):
                    self._paths[bold] = p
                    break
            else:
                self._paths[bold] = None
        self._phonetic_path = next((p for p in [
            str(FONT_DIR / "DejaVuSans.ttf"),
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
            "C:/Windows/Fonts/segoeui.ttf",
        ] if os.path.exists(p)), self._paths[False])

    def get(self, size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
        key = (size, bold)
        if key not in self._cache:
            path = self._paths[bold] or self._paths[False]
            if path:
                self._cache[key] = ImageFont.truetype(path, size)
            else:
                self._cache[key] = ImageFont.load_default()
        return self._cache[key]

    def phonetic(self, size: int) -> ImageFont.FreeTypeFont:
        if size not in self._phonetic_cache:
            if self._phonetic_path:
                self._phonetic_cache[size] = ImageFont.truetype(self._phonetic_path, size)
            else:
                self._phonetic_cache[size] = self.get(size)
        return self._phonetic_cache[size]

    @property
    def has_cjk(self) -> bool:
        path = self._paths[False]
        return bool(path and ("Noto" in path or "msyh" in path or "simhei" in path or "default" in path))


class Canvas:
    def __init__(self, image: Image.Image, fonts: FontBook) -> None:
        self.im = image
        self.d = ImageDraw.Draw(image)
        self.f = fonts

    def text(self, xy, text, size=20, color=C.INK, bold=False, anchor="la", spacing=4):
        self.d.multiline_text(xy, text, font=self.f.get(size, bold), fill=color,
                              anchor=anchor, spacing=spacing)

    def text_w(self, text: str, size: int, bold: bool = False) -> int:
        box = self.d.textbbox((0, 0), text, font=self.f.get(size, bold))
        return box[2] - box[0]

    def phonetic(self, xy, text: str, size: int = 16, color=C.MUTED, anchor="la"):
        self.d.text(xy, text, font=self.f.phonetic(size), fill=color, anchor=anchor)

    def wrap(self, text: str, size: int, max_width: int, bold: bool = False) -> list[str]:
        font = self.f.get(size, bold)
        lines: list[str] = []
        for raw in text.split("\n"):
            if not raw:
                lines.append("")
                continue
            if " " in raw:
                current = ""
                for word in raw.split(" "):
                    trial = word if not current else current + " " + word
                    if self.d.textlength(trial, font=font) <= max_width or not current:
                        current = trial
                    else:
                        lines.append(current)
                        current = word
                if current:
                    lines.append(current)
            else:
                current = ""
                for ch in raw:
                    trial = current + ch
                    if self.d.textlength(trial, font=font) <= max_width or not current:
                        current = trial
                    else:
                        lines.append(current)
                        current = ch
                if current:
                    lines.append(current)
        return lines

    def paragraph(self, xy, text, size=18, color=C.INK_2, max_width=600,
                  bold=False, line_gap=7, anchor="la"):
        lines = self.wrap(text, size, max_width, bold)
        font = self.f.get(size, bold)
        ascent, descent = font.getmetrics()
        line_h = ascent + descent + line_gap
        x, y = xy
        for i, line in enumerate(lines):
            self.d.text((x, y + i * line_h), line, font=font, fill=color, anchor=anchor)
        return len(lines) * line_h

    def rr(self, xy, r, fill=None, outline=None, width=1):
        self.d.rounded_rectangle(xy, radius=r, fill=fill, outline=outline, width=width)

    def circle(self, xy, r, fill=None, outline=None, width=1):
        self.d.ellipse((xy[0] - r, xy[1] - r, xy[0] + r, xy[1] + r),
                       fill=fill, outline=outline, width=width)

    def shadow_rr(self, xy, r, fill, shadow=C.SHADOW, dy=6, spread=2):
        x0, y0, x1, y1 = xy
        self.d.rounded_rectangle((x0 - spread, y0 + dy - spread, x1 + spread, y1 + dy + spread),
                                 radius=r + spread, fill=shadow)
        self.d.rounded_rectangle(xy, radius=r, fill=fill)

    def pill(self, xy, text, size=16, fg=C.WHITE, bg=C.CORAL, pad_x=14, pad_y=7,
             bold=True, outline=None):
        x, y = xy
        tw = self.text_w(text, size, bold)
        h = size + pad_y * 2
        w = tw + pad_x * 2
        self.rr((x, y, x + w, y + h), h // 2, fill=bg, outline=outline)
        self.text((x + w / 2, y + h / 2 + 1), text, size, fg, bold, anchor="mm")
        return w, h


def line_icon(c: Canvas, name: str, cx: float, cy: float, size: int, color=C.INK, width=3):
    """Small hand-drawn line icons, no external icon font required."""
    s = size / 2
    d = c.d
    if name == "flame":
        d.polygon([(cx, cy - s), (cx + s * .75, cy - s * .05), (cx + s * .55, cy + s * .65),
                   (cx, cy + s), (cx - s * .55, cy + s * .65), (cx - s * .72, cy + s * .05),
                   (cx - s * .18, cy - s * .25), (cx - s * .05, cy - s * .55)],
                  fill=color)
        d.ellipse((cx - s * .28, cy + s * .18, cx + s * .28, cy + s * .72), fill=C.BG)
    elif name == "book":
        d.rounded_rectangle((cx - s, cy - s * .8, cx + s, cy + s * .8), radius=3, outline=color, width=width)
        d.line((cx, cy - s * .75, cx, cy + s * .75), fill=color, width=width)
        for i in range(3):
            y = cy - s * .35 + i * s * .35
            d.line((cx - s * .72, y, cx - s * .18, y), fill=color, width=max(2, width - 1))
    elif name == "chart":
        base = cy + s * .85
        for i, h in enumerate((.65, .9, 1.15)):
            x = cx - s * .72 + i * s * .62
            d.rounded_rectangle((x, base - s * h, x + s * .42, base),
                                radius=max(1, int(s * .2)), fill=color)
    elif name == "home":
        d.line((cx - s * .8, cy - s * .02, cx, cy - s * .72, cx + s * .8, cy - s * .02),
               fill=color, width=width, joint="curve")
        d.line((cx - s * .54, cy - s * .12, cx - s * .54, cy + s * .7), fill=color, width=width)
        d.line((cx + s * .54, cy - s * .12, cx + s * .54, cy + s * .7), fill=color, width=width)
        d.line((cx - s * .54, cy + s * .7, cx + s * .54, cy + s * .7), fill=color, width=width)
        d.rectangle((cx - s * .17, cy + s * .16, cx + s * .17, cy + s * .7),
                    outline=color, width=max(1, width - 1))
    elif name == "gear":
        c.circle((cx, cy), s * .62, outline=color, width=width)
        c.circle((cx, cy), s * .18, fill=color)
        for i in range(8):
            import math
            a = i * math.pi / 4
            x1, y1 = cx + math.cos(a) * s * .72, cy + math.sin(a) * s * .72
            x2, y2 = cx + math.cos(a) * s, cy + math.sin(a) * s
            d.line((x1, y1, x2, y2), fill=color, width=width)
    elif name == "speaker":
        d.polygon([(cx - s * .8, cy - s * .3), (cx - s * .3, cy - s * .3), (cx + s * .1, cy - s * .7),
                   (cx + s * .1, cy + s * .7), (cx - s * .3, cy + s * .3), (cx - s * .8, cy + s * .3)],
                  fill=color)
        for r in (s * .5, s * .85):
            d.arc((cx - r, cy - r, cx + r, cy + r), -55, 55, fill=color, width=width)
    elif name == "check":
        d.line((cx - s * .7, cy, cx - s * .1, cy + s * .55, cx + s * .75, cy - s * .6),
               fill=color, width=width + 1, joint="curve")
    elif name == "x":
        d.line((cx - s * .55, cy - s * .55, cx + s * .55, cy + s * .55), fill=color, width=width + 1)
        d.line((cx + s * .55, cy - s * .55, cx - s * .55, cy + s * .55), fill=color, width=width + 1)
    elif name == "chevron":
        d.line((cx - s * .35, cy - s * .55, cx + s * .25, cy, cx - s * .35, cy + s * .55),
               fill=color, width=width + 1, joint="curve")
    elif name == "chevron_l":
        d.line((cx + s * .35, cy - s * .55, cx - s * .25, cy, cx + s * .35, cy + s * .55),
               fill=color, width=width + 1, joint="curve")
    elif name == "arrow":
        d.line((cx - s * .75, cy, cx + s * .7, cy), fill=color, width=max(2, width - 1))
        d.line((cx + s * .18, cy - s * .46, cx + s * .72, cy), fill=color, width=max(2, width - 1))
        d.line((cx + s * .18, cy + s * .46, cx + s * .72, cy), fill=color, width=max(2, width - 1))
    elif name == "plus":
        d.line((cx - s * .6, cy, cx + s * .6, cy), fill=color, width=width + 1)
        d.line((cx, cy - s * .6, cx, cy + s * .6), fill=color, width=width + 1)
    elif name == "play":
        d.polygon([(cx - s * .45, cy - s * .7), (cx + s * .7, cy),
                   (cx - s * .45, cy + s * .7)], fill=color)
