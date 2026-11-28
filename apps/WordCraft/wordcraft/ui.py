"""All screen rendering.  Pure Pillow, so it can be previewed off-device."""

from __future__ import annotations

import math
import os
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

from . import srs
from .theme import C, Canvas, FontBook, blend, line_icon

APP_DIR = Path(__file__).resolve().parent
W = H = 720
M = 36


def _truncate(c: Canvas, text: str, size: int, max_w: int, bold=False) -> str:
    if c.text_w(text, size, bold) <= max_w:
        return text
    while text and c.text_w(text + "…", size, bold) > max_w:
        text = text[:-1]
    return text + "…"


def _fmt_time(seconds: float) -> str:
    seconds = max(0, int(seconds))
    return f"{seconds // 60}:{seconds % 60:02d}"


def _fit_size(c: Canvas, text: str, max_size: int, min_size: int, max_w: int, bold=True) -> int:
    for size in range(max_size, min_size - 1, -2):
        if c.text_w(text, size, bold) <= max_w:
            return size
    return min_size


class Renderer:
    def __init__(self, pack: dict) -> None:
        self.pack = pack
        self.fonts = FontBook()
        self.bg = self._make_bg()
        self._img_cache: dict[tuple[str, int], Image.Image] = {}
        self._status_cache: dict[str, str] = {}

    # ---------- foundation ----------

    def _make_bg(self) -> Image.Image:
        im = Image.new("RGBA", (W, H), C.BG)
        d = ImageDraw.Draw(im)
        for y in range(H):
            t = y / (H - 1)
            r = int(C.BG[0] * (1 - t) + C.BG_2[0] * t)
            g = int(C.BG[1] * (1 - t) + C.BG_2[1] * t)
            b = int(C.BG[2] * (1 - t) + C.BG_2[2] * t)
            d.line((0, y, W, y), fill=(r, g, b, 255))
        # Soft light blooms.
        glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow)
        gd.ellipse((-180, -240, 360, 300), fill=(255, 107, 90, 26))
        gd.ellipse((430, 500, 900, 970), fill=(47, 191, 159, 20))
        glow = glow.filter(ImageFilter.GaussianBlur(90))
        im = Image.alpha_composite(im, glow)
        # Subtle paper grain.
        rng = random.Random(7)
        grain = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        gd = ImageDraw.Draw(grain)
        for _ in range(1100):
            x, y = rng.randrange(W), rng.randrange(H)
            gd.point((x, y), fill=(120, 100, 70, rng.randrange(5, 13)))
        return Image.alpha_composite(im, grain)

    def base(self) -> Canvas:
        return Canvas(self.bg.copy(), self.fonts)

    def _image(self, path: str, size: int) -> Image.Image:
        key = (path, size)
        if key not in self._img_cache:
            # A quiz session only ever touches ~20 pictures; cap the cache so a
            # long browse on a 1 GB device cannot creep upward forever.
            if len(self._img_cache) > 24:
                self._img_cache.clear()
            full = APP_DIR / path
            if full.exists():
                im = Image.open(full).convert("RGB").resize((size, size), Image.LANCZOS)
            else:
                im = Image.new("RGB", (size, size), (225, 218, 205))
                d = ImageDraw.Draw(im)
                d.ellipse((size * .25, size * .25, size * .75, size * .75), fill=(200, 190, 175))
            mask = Image.new("L", (size, size), 0)
            ImageDraw.Draw(mask).rounded_rectangle((0, 0, size - 1, size - 1), radius=max(18, size // 12), fill=255)
            out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
            out.paste(im, (0, 0), mask)
            self._img_cache[key] = out
        return self._img_cache[key]

    def _image_card(self, c: Canvas, path: str, x: int, y: int, size: int, radius: int | None = None):
        radius = radius or max(18, size // 12)
        c.d.rounded_rectangle((x + 4, y + 10, x + size + 4, y + size + 10), radius=radius,
                              fill=C.SHADOW_IMG)
        img = self._image(path, size)
        c.im.alpha_composite(img, (x, y))
        c.d.rounded_rectangle((x, y, x + size, y + size), radius=radius,
                              outline=C.RING, width=2)

    # ---------- shared chrome ----------

    def _topbar(self, c: Canvas, title: str, subtitle: str = "", right: str = "", back: bool = False):
        x = M
        if back:
            c.circle((x + 18, 48), 22, fill=C.CARD, outline=C.LINE)
            c.text((x + 18, 48), "B", 13, C.INK, True, anchor="mm")
            x += 58
        c.text((x, 28), title, 24, C.INK, True)
        if subtitle:
            c.text((x, 58), subtitle, 13, C.MUTED)
        if right:
            c.text((W - M, 42), right, 15, C.MUTED, True, anchor="rm")

    def _bottom_nav(self, c: Canvas, selected: int):
        y0 = 656
        c.d.rectangle((0, y0, W, H), fill=C.PAPER)
        c.d.line((0, y0, W, y0), fill=C.LINE, width=1)
        items = [("home", "学习"), ("book", "词库"), ("chart", "统计"), ("gear", "设置")]
        for i, (icon, label) in enumerate(items):
            cx = 90 + i * 180
            active = i == selected
            color = C.CORAL if active else C.MUTED
            if active:
                c.rr((cx - 38, y0 + 7, cx + 38, y0 + 43), 18, fill=C.CORAL_SOFT)
            line_icon(c, icon, cx, y0 + 25, 19, color, 3)
            c.text((cx, y0 + 49), label, 12, color, active, anchor="mm")

    def _section_title(self, c: Canvas, text: str, y: int, right: str = ""):
        c.text((M, y), text, 20, C.INK, True)
        if right:
            c.text((W - M, y + 3), right, 13, C.MUTED, anchor="ra")

    # ---------- button language ----------
    #
    # There is no touchscreen here: no taps, no swipes, no on-screen keyboards.
    # So every screen ends with a legend of physical keycaps, and every
    # interactive element is reachable by D-pad with a visible focus ring.

    def _keyhints(self, c: Canvas, items, y: int = 690, dark: bool = False,
                  align: str = "center") -> int:
        """Draw `[◀▶] 切换   [A] 进入` style keycaps, centred on y."""
        cap_h, gap = 26, 16
        blocks = []
        total = 0
        for key, label, primary in items:
            kw = max(30, c.text_w(key, 12, True) + 16)
            lw = c.text_w(label, 13) if label else 0
            w = kw + (9 + lw if label else 0)
            blocks.append((key, label, primary, kw, w))
            total += w
        total += gap * max(0, len(blocks) - 1)
        if align == "right":
            x = W - M - total
        elif align == "left":
            x = M
        else:
            x = (W - total) / 2
        for key, label, primary, kw, w in blocks:
            if primary:
                bg, fg, edge = C.CORAL, C.WHITE, None
            elif dark:
                bg, fg, edge = C.NAVY_CAP, C.WHITE, C.NAVY_CAP_EDGE
            else:
                bg, fg, edge = C.CARD, C.INK_2, C.LINE
            c.rr((x, y - cap_h / 2, x + kw, y + cap_h / 2), 8, fill=bg, outline=edge)
            c.text((x + kw / 2, y - 1), key, 12, fg, True, anchor="mm")
            if label:
                c.text((x + kw + 9, y - 1), label, 13,
                       C.WHITE_70 if dark else C.MUTED, anchor="lm")
            x += w + gap
        return total

    def _action_button(self, c: Canvas, box, label: str, key: str | None = None, filled: bool = True):
        """Big primary button with its keycap drawn inside, so the mapping is literal."""
        x0, y0, x1, y1 = box
        cy = (y0 + y1) / 2
        lw = c.text_w(label, 18, True)
        if key:
            cap_w = max(30, c.text_w(key, 12, True) + 16)
            total = lw + 12 + cap_w
            sx = (x0 + x1) / 2 - total / 2
        else:
            cap_w = 0
            sx = (x0 + x1) / 2 - lw / 2
        c.rr(box, (y1 - y0) // 2, fill=C.CORAL if filled else C.CARD,
             outline=None if filled else C.LINE, width=1)
        c.text((sx, cy - 1), label, 18, C.WHITE if filled else C.INK, True, anchor="lm")
        if key:
            kx = sx + lw + 12
            c.rr((kx, cy - 14, kx + cap_w, cy + 14), 9,
                 fill=C.WHITE if filled else C.LINE_2)
            c.text((kx + cap_w / 2, cy - 1), key, 12,
                   C.CORAL_DARK if filled else C.INK_2, True, anchor="mm")

    # ---------- home ----------

    def home(self, d: dict) -> Image.Image:
        c = self.base()
        c.text((M, 24), "词境", 34, C.INK, True)
        c.text((M, 66), "W O R D C R A F T", 10, C.MUTED, True)
        # streak pill
        c.rr((W - 158, 28, W - M, 66), 19, fill=C.GOLD_SOFT)
        line_icon(c, "flame", W - 134, 47, 15, C.GOLD, 2)
        c.text((W - 116, 38), f"{d['streak']} 天", 15, C.INK, True)
        # hero
        x0, y0, x1, y1 = M, 100, W - M, 374
        c.shadow_rr((x0, y0, x1, y1), 30, C.NAVY, C.SHADOW_HERO, 10, 3)
        # subtle constellation inside the card
        for dx, dy, r, a in [(250, 48, 3, 60), (300, 86, 2, 40), (226, 118, 2, 35), (282, 150, 3, 45)]:
            c.circle((x0 + dx, y0 + dy), r, fill=blend(C.WHITE, C.NAVY, a))
        c.d.line((x0 + 250, y0 + 48, x0 + 300, y0 + 86, x0 + 282, y0 + 150),
                 fill=C.NAVY_LINE, width=1)
        c.text((x0 + 28, y0 + 26), "今日学习", 17, C.WHITE_70, True)
        goal = max(1, int(d.get("goal", 20)))
        done = min(int(d.get("today_studied", 0)), goal)
        pct = done / goal
        big = str(max(0, int(d.get("hero_count", d.get("due", 0)))))
        c.text((x0 + 26, y0 + 58), big, 78, C.WHITE, True)
        bw = c.text_w(big, 78, True)
        c.text((x0 + 30 + bw, y0 + 104), d.get("hero_label", "词待复习"), 18, C.WHITE_70, True)
        c.text((x0 + 28, y0 + 168), "复习优先 · 新词补齐", 14, blend(C.WHITE, C.NAVY, 120))
        # progress ring
        cx, cy, r = x1 - 92, y0 + 118, 56
        c.circle((cx, cy), r, outline=C.NAVY_TRACK, width=9)
        if pct > 0:
            c.d.arc((cx - r, cy - r, cx + r, cy + r), -90, -90 + 360 * pct,
                    fill=C.CORAL, width=9)
        c.text((cx, cy - 6), f"{done}/{goal}", 18, C.WHITE, True, anchor="mm")
        c.text((cx, cy + 18), "今日", 11, C.WHITE_70, anchor="mm")
        # CTA: the focus lives on the bottom nav, so dim it when another tab is selected.
        active = d.get("nav", 0) == 0
        cta_fill = C.CORAL if active else C.NAVY_DIM
        cta_text = C.WHITE if active else C.WHITE_70
        c.rr((x0 + 26, y1 - 68, x0 + 276, y1 - 20), 24, fill=cta_fill,
             outline=None if active else C.NAVY_EDGE, width=1)
        # The button carries its own keycap: on a pad with no touch, the glyph on
        # the button *is* the instruction.
        lw = c.text_w("开始学习", 18, True)
        cap = 30
        gx = (x0 + 26 + x0 + 276) / 2 - (lw + 12 + cap) / 2
        c.text((gx, y1 - 44), "开始学习", 18, cta_text, True, anchor="lm")
        ccx = gx + lw + 12 + cap / 2
        c.circle((ccx, y1 - 44), cap / 2, fill=C.CAP_ON_CORAL if active else C.NAVY_GLASS_40)
        c.text((ccx, y1 - 45), "A", 13,
               C.CORAL_DARK if active else C.WHITE_40, True, anchor="mm")
        c.text((x0 + 300, y1 - 53), "约 8 分钟", 13, C.NAVY_FADE)
        # stats
        stats = [
            ("已掌握", str(d.get("mastered", 0)), C.MINT_DARK),
            ("正确率", f"{d.get('accuracy', 0)}%", C.CORAL_DARK),
            ("连续", f"{d.get('streak', 0)} 天", C.GOLD),
        ]
        for i, (label, value, color) in enumerate(stats):
            x = M + i * 220
            c.shadow_rr((x, 392, x + 204, 478), 20, C.CARD, C.SHADOW, 5, 1)
            c.text((x + 18, 408), label, 13, C.MUTED)
            c.text((x + 18, 430), value, 28, color, True)
        # deck
        self._section_title(c, "词库", 502, f"{d.get('deck_count', 120)} 词")
        c.shadow_rr((M, 532, W - M, 616), 22, C.CARD, C.SHADOW, 5, 1)
        c.circle((M + 44, 574), 25, fill=C.CORAL_SOFT)
        line_icon(c, "book", M + 44, 574, 20, C.CORAL_DARK, 3)
        c.text((M + 84, 538), d.get("deck_name", "IELTS · TOEFL 核心"), 19, C.INK, True)
        c.text((M + 84, 566), f"{d.get('deck_count', 120)} 词 · B1–C1 · 6 个主题", 13, C.MUTED)
        # deck progress
        bx0, bx1, by = M + 84, W - M - 36, 596
        c.rr((bx0, by, bx1, by + 6), 3, fill=C.LINE_2)
        c.rr((bx0, by, bx0 + (bx1 - bx0) * d.get("learned", 0) / max(1, d.get("deck_count", 120)), by + 6), 3, fill=C.CORAL)
        line_icon(c, "chevron", W - M - 20, 574, 14, C.MUTED, 3)
        self._keyhints(c, [("◀▶", "切换", False), ("A", "进入", True)], y=636)
        self._bottom_nav(c, d.get("nav", 0))
        return c.im

    # ---------- quiz ----------

    def _quiz_options(self, c: Canvas, options: list[dict], selected: int, state: dict | None = None):
        """Single-column list: one axis, one confirm key.

        This is deliberately not a touch grid.  On a handheld, up/down + A is
        faster and less error-prone than moving a 2D focus around four cards.
        """
        state = state or {}
        for i, opt in enumerate(options[:4]):
            x = M
            y = 396 + i * 58
            w, h = W - 2 * M, 50
            chosen = i == selected
            correct = state.get("correct_index")
            wrong = state.get("wrong_index")
            fill = C.CARD
            border = C.LINE
            text_color = C.INK
            if correct == i:
                fill, border, text_color = C.MINT_SOFT, C.MINT, C.MINT_DARK
            elif wrong == i:
                fill, border, text_color = C.CORAL_SOFT, C.CORAL, C.CORAL_DARK
            elif chosen:
                fill, border = C.CORAL_SOFT, C.CORAL
            c.rr((x, y, x + w, y + h), 15, fill=fill, outline=border,
                 width=2 if (chosen or correct == i or wrong == i) else 1)
            if chosen:
                c.rr((x, y + 10, x + 4, y + h - 10), 2, fill=C.CORAL)
            c.circle((x + 24, y + h // 2), 13, fill=(C.CORAL_SOFT if chosen else (238, 233, 223, 255)))
            c.text((x + 24, y + h // 2), "ABCD"[i], 11,
                   (C.CORAL_DARK if chosen else C.MUTED), True, anchor="mm")
            label = opt.get("zh", "") if state.get("mode", "meaning") == "meaning" else opt.get("word", "")
            c.text((x + 48, y + h // 2), _truncate(c, label, 17, w - 74), 17,
                   text_color, False, anchor="lm")
            if chosen:
                line_icon(c, "chevron", x + w - 22, y + h // 2, 11, C.CORAL_DARK, 2)

    def quiz(self, d: dict) -> Image.Image:
        c = self.base()
        self._topbar(c, d.get("deck_name", "IELTS · TOEFL 核心"), "", f"{d['index'] + 1} / {d['total']}", back=True)
        # progress
        pct = (d["index"]) / max(1, d["total"])
        c.rr((M, 82, W - M, 88), 3, fill=C.LINE_2)
        c.rr((M, 82, M + (W - 2 * M) * pct, 88), 3, fill=C.CORAL)
        item = d["item"]
        mode = d.get("mode", "meaning")
        if mode == "audio":
            c.shadow_rr((M + 12, 104, W - M - 12, 356), 26, C.NAVY, C.SHADOW_HERO, 8, 2)
            cx, cy = W // 2, 202
            c.circle((cx, cy), 60, fill=C.NAVY_GLASS)
            line_icon(c, "speaker", cx, cy, 38, C.CORAL, 5)
            # waveform
            rng = random.Random(item["id"])
            for i in range(19):
                bh = rng.randrange(8, 40)
                bx = cx - 171 + i * 19
                c.rr((bx, 286 - bh // 2, bx + 6, 286 + bh // 2), 3, fill=C.NAVY_WAVE)
            c.text((cx, 326), "听发音，选出正确的单词", 15, C.WHITE_70, anchor="mm")
        else:
            self._image_card(c, item["image"], M + 12, 104, 260, 26)
            # new / review badge
            tag = "NEW" if d.get("is_new") else "REVIEW"
            tag_bg = C.CORAL if d.get("is_new") else C.TAG
            tag_fg = C.WHITE if d.get("is_new") else C.INK_2
            c.rr((M + 26, 118, M + 90, 146), 14, fill=tag_bg)
            c.text((M + 58, 132), tag, 10, tag_fg, True, anchor="mm")
            # word block on the right
            wx = M + 292
            word_size = _fit_size(c, item["word"], 38, 24, 300, True)
            c.text((wx, 124), item["word"], word_size, C.INK, True)
            c.phonetic((wx, 184), item.get("phonetic_uk", ""), 17, C.MUTED)
            c.text((wx, 216), item.get("pos", ""), 12, C.CORAL_DARK, True)
            c.text((wx, 242), "按 X 听发音", 12, C.MUTED_2)
            # small speaker button
            c.circle((W - M - 14, 136), 21, fill=C.CORAL_SOFT)
            line_icon(c, "speaker", W - M - 14, 136, 15, C.CORAL_DARK, 2)
            # decorative rule
            c.d.line((wx, 272, W - M - 14, 272), fill=C.LINE, width=1)
            c.text((wx, 290), "这个词是什么意思？", 16, C.INK_2, True)
        options = d.get("options", [])
        self._quiz_options(c, options, d.get("selected", 0), {"mode": mode, **d.get("state", {})})
        self._keyhints(c, [("▲▼", "选择", False), ("A", "确认", True),
                           ("X", "重听", False), ("B", "退出", False)], y=690)
        return c.im

    def feedback(self, d: dict) -> Image.Image:
        c = self.base()
        self._topbar(c, d.get("deck_name", "IELTS · TOEFL 核心"), "", f"{d['index'] + 1} / {d['total']}", back=True)
        pct = (d["index"] + 1) / max(1, d["total"])
        c.rr((M, 82, W - M, 88), 3, fill=C.LINE_2)
        c.rr((M, 82, M + (W - 2 * M) * pct, 88), 3, fill=C.CORAL)
        item = d["item"]
        correct = d["correct"]
        # top card
        c.shadow_rr((M, 108, W - M, 344), 26, C.CARD, C.SHADOW_20, 6, 2)
        self._image_card(c, item["image"], M + 24, 128, 192, 22)
        x = M + 244
        pill_text = "答对了" if correct else "再记一次"
        pill_bg = C.MINT_SOFT if correct else C.CORAL_SOFT
        pill_fg = C.MINT_DARK if correct else C.CORAL_DARK
        c.rr((x, 128, x + 104, 158), 15, fill=pill_bg)
        line_icon(c, "check" if correct else "x", x + 22, 143, 11, pill_fg, 2)
        c.text((x + 40, 135), pill_text, 13, pill_fg, True)
        if not correct and d.get("chosen_text"):
            c.text((x + 118, 137), "你选：" + _truncate(c, d["chosen_text"], 12, 230),
                   12, C.MUTED)
        c.text((x, 178), _truncate(c, item["word"], 38, 340, True), 38, C.INK, True)
        c.phonetic((x, 228), item.get("phonetic_uk", ""), 16, C.MUTED)
        c.text((x, 258), f"{item.get('pos', '')}  {item.get('zh', '')}", 18, C.INK_2, True)
        c.text((x, 302), f"下次复习：{d.get('next_label', '明天')}", 13, C.CORAL_DARK)
        # example
        c.shadow_rr((M, 366, W - M, 566), 24, C.PAPER, C.SHADOW_MID, 5, 1)
        c.text((M + 24, 384), "例句", 13, C.CORAL_DARK, True)
        eh = c.paragraph((M + 24, 410), item.get("example_en", ""), 19, C.INK, W - 2 * M - 48, False, 7)
        zh_y = 410 + eh + 8
        zh_h = c.paragraph((M + 24, zh_y), item.get("example_zh", ""), 15, C.MUTED, W - 2 * M - 48, False, 5)
        if item.get("tip"):
            c.text((M + 24, zh_y + zh_h + 8), "记忆点", 11, C.CORAL_DARK, True)
            c.paragraph((M + 76, zh_y + zh_h + 8), item["tip"], 12, C.INK_2, W - 2 * M - 100, False, 4)
        # bottom CTA
        self._action_button(c, (M, 586, W - M, 638), "继续", "A")
        self._keyhints(c, [("X", "重听", False), ("B", "返回首页", False)], y=678)
        return c.im

    # ---------- result ----------

    def result(self, d: dict) -> Image.Image:
        c = self.base()
        c.text((W // 2, 54), "本组完成", 16, C.MUTED, True, anchor="mm")
        # confetti
        rng = random.Random(d.get("seed", 3))
        for _ in range(28):
            x, y = rng.randrange(80, W - 80), rng.randrange(80, 260)
            color = rng.choice([C.CORAL, C.MINT, C.GOLD, C.NAVY])
            c.rr((x, y, x + rng.randrange(4, 8), y + rng.randrange(8, 16)), 2, fill=blend(color, C.BG, 90))
        cx, cy, r = W // 2, 250, 104
        c.circle((cx, cy), r + 12, fill=C.CARD)
        c.circle((cx, cy), r, outline=C.LINE_2, width=14)
        pct = d["correct"] / max(1, d["total"])
        if pct > 0:
            c.d.arc((cx - r, cy - r, cx + r, cy + r), -90, -90 + 360 * pct, fill=C.MINT, width=14)
        c.text((cx, cy - 12), f"{d['correct']}/{d['total']}", 46, C.INK, True, anchor="mm")
        c.text((cx, cy + 34), f"正确率 {round(pct * 100)}%", 15, C.MUTED, anchor="mm")
        c.text((cx, 390), d.get("headline", "保持这个节奏"), 26, C.INK, True, anchor="mm")
        c.text((cx, 424), d.get("subline", "复习比新词更重要"), 14, C.MUTED, anchor="mm")
        # stats
        stats = [("新词", str(d.get("new_count", 0))), ("用时", _fmt_time(d.get("seconds", 0))), ("连续", f"{d.get('streak', 0)} 天")]
        for i, (label, value) in enumerate(stats):
            x = M + i * 220
            c.rr((x, 464, x + 204, 536), 18, fill=C.CARD, outline=C.LINE)
            c.text((x + 102, 484), label, 12, C.MUTED, anchor="mm")
            c.text((x + 102, 512), value, 22, C.INK, True, anchor="mm")
        # buttons
        opts = ["再来一组", "回首页"]
        for i, label in enumerate(opts):
            x = M + i * 332
            selected = i == d.get("selected", 0)
            self._action_button(c, (x, 578, x + 316, 636), label,
                                "A" if selected else None, filled=selected)
        self._keyhints(c, [("◀▶", "选择", False), ("A", "确认", True)], y=680)
        return c.im

    # ---------- library ----------

    def library(self, d: dict) -> Image.Image:
        c = self.base()
        self._topbar(c, "词库", "IELTS · TOEFL 核心", f"{d.get('total', 120)} 词")
        filters = ["全部", "未学", "学习中", "已掌握"]
        x = M
        for i, label in enumerate(filters):
            active = i == d.get("filter", 0)
            tw = c.text_w(label, 13, True) + 28
            c.rr((x, 96, x + tw, 126), 15, fill=C.CORAL if active else C.CARD, outline=None if active else C.LINE)
            c.text((x + tw / 2, 111), label, 13, C.WHITE if active else C.MUTED, True, anchor="mm")
            x += tw + 8
        self._keyhints(c, [("◀▶", "筛选", False)], y=111, align="right")
        rows = d.get("rows", [])
        selected = d.get("selected", 0)
        scroll = d.get("scroll", 0)
        y = 146
        for i, row in enumerate(rows):
            idx = scroll + i
            active = idx == selected
            c.rr((M, y, W - M, y + 68), 18, fill=C.CARD if not active else C.PAPER,
                 outline=C.CORAL if active else C.LINE, width=2 if active else 1)
            if active:
                c.rr((M, y + 14, M + 5, y + 54), 3, fill=C.CORAL)
            status = row.get("status", "new")
            dot = {"new": C.LINE, "learning": C.GOLD, "mastered": C.MINT}.get(status, C.LINE)
            c.circle((M + 24, y + 34), 5, fill=dot)
            c.text((M + 42, y + 14), _truncate(c, row["word"], 22, 220, True), 22, C.INK, True)
            c.phonetic((M + 42, y + 42), _truncate(c, row.get("phonetic", ""), 12, 220), 12, C.MUTED)
            c.text((W - M - 44, y + 24), _truncate(c, row.get("zh", ""), 15, 270), 15, C.INK_2, anchor="ra")
            c.text((W - M - 44, y + 45), {"new": "未学", "learning": "学习中", "mastered": "已掌握"}.get(status, ""),
                   11, dot, True, anchor="ra")
            line_icon(c, "chevron", W - M - 18, y + 34, 12, C.MUTED_2, 2)
            y += 76
        # scroll indicator
        if len(d.get("all_rows", [])) > len(rows):
            total = len(d["all_rows"])
            track_y0, track_y1 = 146, 650
            thumb_h = max(40, (track_y1 - track_y0) * len(rows) / total)
            thumb_y = track_y0 + (track_y1 - track_y0 - thumb_h) * scroll / max(1, total - len(rows))
            c.rr((W - 28, track_y0, W - 24, track_y1), 2, fill=C.LINE_2)
            c.rr((W - 28, thumb_y, W - 24, thumb_y + thumb_h), 2, fill=C.CORAL)
        self._keyhints(c, [("▲▼", "滚动", False), ("A", "查看", True), ("B", "返回", False)], y=690)
        return c.im

    def detail(self, d: dict) -> Image.Image:
        c = self.base()
        self._topbar(c, "词卡", d.get("group", ""), "", back=True)
        item = d["item"]
        self._image_card(c, item["image"], M, 100, 248, 26)
        x = M + 276
        c.text((x, 108), _truncate(c, item["word"], 38, 300, True), 38, C.INK, True)
        c.phonetic((x, 160), item.get("phonetic_uk", ""), 16, C.MUTED)
        c.text((x, 190), item.get("pos", ""), 12, C.CORAL_DARK, True)
        c.text((x, 214), item.get("zh", ""), 21, C.INK_2, True)
        status = d.get("status", "new")
        label = {"new": "未学", "learning": "学习中", "mastered": "已掌握"}.get(status, "")
        color = {"new": C.MUTED, "learning": C.GOLD, "mastered": C.MINT}.get(status, C.MUTED)
        c.rr((x, 250, x + 80, 280), 15, fill=blend(color, C.CARD, 28))
        c.text((x + 40, 265), label, 12, color, True, anchor="mm")
        # example
        c.shadow_rr((M, 372, W - M, 548), 22, C.PAPER, C.SHADOW_SOFT, 4, 1)
        c.text((M + 22, 390), "例句", 12, C.CORAL_DARK, True)
        eh = c.paragraph((M + 22, 414), item.get("example_en", ""), 18, C.INK, W - 2 * M - 44, False, 6)
        zh_y = 414 + eh + 6
        zh_h = c.paragraph((M + 22, zh_y), item.get("example_zh", ""), 14, C.MUTED, W - 2 * M - 44, False, 5)
        if item.get("tip"):
            c.text((M + 22, zh_y + zh_h + 8), "记忆点", 10, C.CORAL_DARK, True)
            c.paragraph((M + 72, zh_y + zh_h + 8), item["tip"], 11, C.INK_2, W - 2 * M - 94, False, 4)
        # stats
        card = d.get("card") or {}
        vals = [
            ("复习次数", str(card.get("seen", 0))),
            ("正确", str(card.get("correct", 0))),
            ("间隔", f"{card.get('interval', 0)} 天"),
            ("难度", f"{card.get('ease', 2.5):.2f}"),
        ]
        for i, (label, value) in enumerate(vals):
            x = M + i * 162
            c.rr((x, 560, x + 150, 620), 14, fill=C.CARD, outline=C.LINE)
            c.text((x + 75, 572), label, 10, C.MUTED, anchor="mm")
            c.text((x + 75, 595), value, 17, C.INK, True, anchor="mm")
        c.rr((M, 632, W - M, 692), 26, fill=C.NAVY)
        self._keyhints(c, [("A", "播放发音", True), ("B", "返回词库", False)], y=662, dark=True)
        return c.im

    # ---------- stats ----------

    def stats(self, d: dict) -> Image.Image:
        c = self.base()
        self._topbar(c, "统计", "你的学习轨迹", "")
        # streak card
        c.shadow_rr((M, 96, W - M, 236), 26, C.NAVY, C.SHADOW_HERO_SOFT, 8, 2)
        line_icon(c, "flame", M + 54, 166, 36, C.GOLD, 3)
        c.text((M + 102, 118), "连续学习", 14, C.WHITE_70, True)
        c.text((M + 102, 142), f"{d.get('streak', 0)} 天", 48, C.WHITE, True)
        c.text((M + 102, 200), f"最佳 {d.get('best', 0)} 天", 13, C.WHITE_70)
        c.text((W - M - 24, 124), "本周", 12, C.WHITE_70, True, anchor="ra")
        # week mini bars
        week = d.get("week", [])
        for i, val in enumerate(week):
            bh = 10 + min(56, val * 5)
            bx = W - M - 186 + i * 23
            c.rr((bx, 208 - bh, bx + 12, 208), 5, fill=C.CORAL if i == len(week) - 1 else C.NAVY_WAVE)
        # two cards
        for i, (label, value, color) in enumerate([
            ("已掌握", str(d.get("mastered", 0)), C.MINT_DARK),
            ("总正确率", f"{d.get('accuracy', 0)}%", C.CORAL_DARK),
        ]):
            x = M + i * 332
            c.shadow_rr((x, 258, x + 316, 344), 20, C.CARD, C.SHADOW_MID, 4, 1)
            c.text((x + 20, 276), label, 12, C.MUTED)
            c.text((x + 20, 298), value, 32, color, True)
        # weekly chart
        c.shadow_rr((M, 366, W - M, 548), 22, C.CARD, C.SHADOW_MID, 4, 1)
        c.text((M + 22, 384), "最近 7 天", 14, C.INK, True)
        c.text((W - M - 22, 386), "学习词数", 11, C.MUTED, anchor="ra")
        bars = d.get("week", [0] * 7)
        labels = d.get("week_labels", ["一", "二", "三", "四", "五", "六", "日"])
        maxv = max(1, max(bars))
        for i, val in enumerate(bars):
            bx = M + 34 + i * 84
            bh = int(96 * val / maxv)
            c.rr((bx, 510 - bh, bx + 34, 510), 10, fill=C.CORAL if val else C.LINE_2)
            if val:
                c.text((bx + 17, 490 - bh), str(val), 10, C.CORAL_DARK, True, anchor="mm")
            c.text((bx + 17, 526), labels[i], 11, C.MUTED, anchor="mm")
        # heatmap
        c.shadow_rr((M, 568, W - M, 656), 20, C.CARD, C.SHADOW_SOFT, 4, 1)
        c.text((M + 20, 582), "最近 28 天", 12, C.INK, True)
        c.text((W - M - 20, 584), "少 → 多", 10, C.MUTED_2, anchor="ra")
        heat = d.get("heatmap", [0] * 28)
        for i, val in enumerate(heat):
            x = M + 20 + (i % 14) * 44
            y = 606 + (i // 14) * 22
            if val >= 13:
                color = C.MINT_DARK
            elif val >= 6:
                color = C.MINT
            elif val >= 1:
                color = C.MINT_SOFT
            else:
                color = C.LINE_2
            c.rr((x, y, x + 36, y + 16), 4, fill=color)
        self._keyhints(c, [("B", "返回首页", False)], y=690)
        return c.im

    # ---------- settings ----------

    def settings(self, d: dict) -> Image.Image:
        c = self.base()
        self._topbar(c, "设置", "让复习适合你的节奏", "")
        rows = d.get("rows", [])
        selected = d.get("selected", 0)
        y = 104
        for i, row in enumerate(rows):
            active = i == selected
            c.rr((M, y, W - M, y + 74), 18, fill=C.CARD, outline=C.CORAL if active else C.LINE,
                 width=2 if active else 1)
            c.text((M + 22, y + 16), row["label"], 17, C.CORAL_DARK if row.get("danger") else C.INK, True)
            c.text((M + 22, y + 44), row.get("hint", ""), 11, C.MUTED)
            value = row.get("value", "")
            if row.get("danger"):
                hint = "再按一次 A 确认" if row.get("armed") else "连按两次 A"
                c.text((W - M - 22, y + 36), hint, 12, C.CORAL_DARK, True, anchor="rm")
            else:
                vw = c.text_w(value, 14, True) + 28 + (44 if active else 0)
                vx = W - M - 22 - vw
                c.rr((vx, y + 20, vx + vw, y + 52), 16, fill=C.CORAL_SOFT if active else C.LINE_2)
                c.text((vx + vw / 2, y + 36), value, 14, C.CORAL_DARK if active else C.INK_2, True, anchor="mm")
                if active:
                    line_icon(c, "chevron_l", vx + 14, y + 36, 9, C.CORAL_DARK, 2)
                    line_icon(c, "chevron", vx + vw - 14, y + 36, 9, C.CORAL_DARK, 2)
            y += 84
        # about card
        c.shadow_rr((M, 546, W - M, 640), 20, C.PAPER, C.SHADOW_SOFT, 4, 1)
        c.text((M + 20, 560), "词库", 11, C.CORAL_DARK, True)
        c.text((M + 20, 580), "IELTS · TOEFL 核心 · 120 词 · B1–C1", 13, C.INK_2, True)
        c.text((M + 20, 604), "图片与发音来自 Word Atlas（CC BY 4.0）", 11, C.MUTED)
        c.text((M + 20, 622), "纯本地运行 · 无需联网 · 代码 MIT", 11, C.MUTED)
        self._keyhints(c, [("▲▼", "选择", False), ("◀▶", "调整", False),
                           ("A", "确认", True), ("B", "返回", False)], y=690)
        return c.im
