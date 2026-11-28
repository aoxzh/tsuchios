#!/usr/bin/env python3
"""Build the WordCraft word pack, images, audio and subset fonts.

Data source: Word Atlas (https://github.com/designfuchen/word-atlas)
  - app code: MIT
  - word text / illustrations / recordings: CC BY 4.0

This script is a development tool. The generated app does not need it at runtime.
"""

from __future__ import annotations

import json
import os
import random
import re
import shutil
import subprocess
import sys
import urllib.request
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "wordcraft"
ASSETS = APP / "assets"
IMG_DIR = ASSETS / "img"
AUDIO_DIR = ASSETS / "audio"
FONT_DIR = ASSETS / "fonts"
CACHE = ROOT / ".cache"

DATA_URL = "https://raw.githubusercontent.com/designfuchen/word-atlas/main/data/word-atlas.json"
IMG_URL = "https://raw.githubusercontent.com/designfuchen/word-atlas/main/public/atlas/img/{word}.webp"
AUDIO_URL = "https://raw.githubusercontent.com/designfuchen/word-atlas/main/public/atlas/audio/uk/{word}.mp3"

GROUPS = {
    "Academic": [
        "academic", "assessment", "comprehension", "curriculum", "discipline",
        "literacy", "motivation", "qualification", "scholar", "thesis",
        "hypothesis", "research", "theory", "analysis", "evidence",
        "critical", "logic", "consistency", "reference", "explanation",
    ],
    "Science": [
        "experiment", "variable", "procedure", "accurate", "accuracy",
        "mechanism", "radiation", "renewable", "sustainable", "ecosystem",
        "habitat", "climate", "pollution", "efficiency", "innovation",
        "digital", "satellite", "formula", "automatic", "carbon",
    ],
    "Society": [
        "economy", "inflation", "income", "currency", "investment",
        "subsidy", "welfare", "population", "migration", "culture",
        "tradition", "identity", "community", "institution", "policy",
        "democracy", "campaign", "diversity", "law", "participant",
    ],
    "Work": [
        "entrepreneur", "negotiate", "contract", "recruit", "candidate",
        "professional", "strategy", "management", "administration", "deadline",
        "budget", "market", "consumer", "supply", "demand",
        "goods", "business", "staff", "facility", "profit",
    ],
    "Environment": [
        "conservation", "species", "extinction", "drought", "flood",
        "tourism", "destination", "transport", "congestion", "suburb",
        "urban", "recycle", "organic", "landfill", "fertilizer",
        "polar", "marine", "wildlife", "emission", "consumption",
    ],
    "Health": [
        "nutrition", "protein", "digestion", "symptom", "therapy",
        "remedy", "prevention", "obesity", "mental", "stress",
        "fitness", "lifestyle", "motivate", "philosophy", "principle",
        "perspective", "insight", "immune", "diagnose", "disease",
    ],
}

# Some words have a more useful academic sense/example than the first one.
SENSE_OVERRIDES = {
    "variable": (1, 1),
    "reference": (1, 1),
}


def http_get(url: str, dst: Path) -> bool:
    if dst.exists() and dst.stat().st_size > 100:
        return True
    req = urllib.request.Request(url, headers={"User-Agent": "WordCraft-Build/1.0"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r, open(dst, "wb") as f:
            shutil.copyfileobj(r, f)
        return dst.stat().st_size > 100
    except Exception as exc:  # noqa: BLE001
        print(f"  ! download failed: {url} ({exc})")
        if dst.exists():
            dst.unlink()
        return False


def load_dataset() -> dict[str, dict]:
    CACHE.mkdir(parents=True, exist_ok=True)
    path = CACHE / "word-atlas.json"
    if not path.exists():
        print("Downloading Word Atlas dataset ...")
        if not http_get(DATA_URL, path):
            raise SystemExit("Could not download the word dataset.")
    data = json.loads(path.read_text(encoding="utf-8"))
    return {x["w"].lower(): x for x in data}


def ffmpeg_exe() -> str | None:
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except Exception:  # noqa: BLE001
        return shutil.which("ffmpeg")


def convert_image(src: Path, dst: Path) -> None:
    im = Image.open(src).convert("RGB")
    w, h = im.size
    side = min(w, h)
    im = im.crop(((w - side) // 2, (h - side) // 2, (w + side) // 2, (h + side) // 2))
    im = im.resize((420, 420), Image.LANCZOS)
    im.save(dst, "JPEG", quality=88, optimize=True)


def convert_audio(src: Path, dst: Path, ffmpeg: str | None) -> None:
    if ffmpeg:
        subprocess.run(
            [ffmpeg, "-y", "-loglevel", "error", "-i", str(src),
             "-ac", "1", "-ar", "22050", "-sample_fmt", "s16", str(dst)],
            check=False,
        )
    if not dst.exists() or dst.stat().st_size < 100:
        # Last resort: keep the mp3; the app will simply skip unsupported audio.
        shutil.copyfile(src, dst.with_suffix(".mp3"))


def main() -> None:
    for d in (IMG_DIR, AUDIO_DIR, FONT_DIR, CACHE):
        d.mkdir(parents=True, exist_ok=True)

    dataset = load_dataset()
    ffmpeg = ffmpeg_exe()
    if not ffmpeg:
        print("Warning: ffmpeg not found; audio will stay as MP3.")

    words: list[dict] = []
    missing: list[str] = []
    for group, items in GROUPS.items():
        for word in items:
            src = dataset.get(word)
            if not src:
                missing.append(word)
                continue
            sense_idx, example_idx = SENSE_OVERRIDES.get(word, (0, 0))
            sense_idx = min(sense_idx, len(src["senses"]) - 1)
            example_idx = min(example_idx, len(src["ex"]) - 1) if src.get("ex") else 0
            sense = src["senses"][sense_idx]
            example = src["ex"][example_idx] if src.get("ex") else {"en": "", "zh": ""}
            words.append({
                "id": word,
                "word": src["w"],
                "phonetic_uk": src.get("uk", ""),
                "phonetic_us": src.get("us", ""),
                "pos": sense.get("pos", ""),
                "zh": sense.get("zh", ""),
                "en": sense.get("en", ""),
                "example_en": example.get("en", ""),
                "example_zh": example.get("zh", ""),
                "cefr": src.get("cefr", ""),
                "topic": src.get("topic", ""),
                "tip": src.get("tip", ""),
                "collocations": src.get("col", [])[:2],
                "group": group,
                "image": f"assets/img/{word}.jpg",
                "audio": f"assets/audio/{word}.wav",
            })

    if missing:
        print("Missing words:", missing)
    if len(words) != 120:
        print(f"Warning: expected 120 words, got {len(words)}")

    # Distractors: same group, unique Chinese glosses, deterministic per word.
    by_group: dict[str, list[dict]] = {}
    for w in words:
        by_group.setdefault(w["group"], []).append(w)
    for w in words:
        pool = [x for x in by_group[w["group"]] if x["id"] != w["id"] and x["zh"] != w["zh"]]
        rng = random.Random(w["id"])
        rng.shuffle(pool)
        opts = [{"word": w["word"], "zh": w["zh"], "correct": True}]
        for x in pool[:3]:
            opts.append({"word": x["word"], "zh": x["zh"], "correct": False})
        rng.shuffle(opts)
        w["options"] = opts

    words.sort(key=lambda x: (list(GROUPS).index(x["group"]), x["word"]))
    (APP / "words.json").write_text(
        json.dumps({
            "version": 1,
            "name": "IELTS · TOEFL 核心",
            "description": "120 个雅思/托福高频学术词，按主题分为 6 组。",
            "source": "Word Atlas · https://github.com/designfuchen/word-atlas",
            "license": "Word text, illustrations and recordings: CC BY 4.0",
            "groups": list(GROUPS),
            "words": words,
        }, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )
    print(f"Wrote {len(words)} words -> {APP / 'words.json'}")

    # Download and convert media.
    jobs = []
    with ThreadPoolExecutor(max_workers=8) as ex:
        for w in words:
            raw_img = CACHE / f"{w['id']}.webp"
            raw_audio = CACHE / f"{w['id']}.mp3"
            jobs.append((ex.submit(http_get, IMG_URL.format(word=w["id"]), raw_img), "img", w, raw_img))
            jobs.append((ex.submit(http_get, AUDIO_URL.format(word=w["id"]), raw_audio), "audio", w, raw_audio))
        for fut, kind, w, raw in jobs:
            ok = fut.result()
            if not ok:
                continue
            if kind == "img":
                convert_image(raw, IMG_DIR / f"{w['id']}.jpg")
            else:
                convert_audio(raw, AUDIO_DIR / f"{w['id']}.wav", ffmpeg)

    print(f"Images: {len(list(IMG_DIR.glob('*.jpg')))}  Audio: {len(list(AUDIO_DIR.glob('*.wav')))}")

    # Font subsets.
    import string as _string
    chars = set(_string.ascii_letters + _string.digits + _string.punctuation)
    chars.update(" –—…·、，。；：！？（）【】《》“”‘’－")
    # Keycap glyphs used by the on-screen button legend.
    chars.update("▲▼◀▶↑↓←→•·")
    for w in words:
        for key in ("word", "phonetic_uk", "phonetic_us", "pos", "zh", "en", "example_en", "example_zh", "tip"):
            chars.update(w.get(key, ""))
        for col in w.get("collocations", []):
            chars.update(col)
    # Every Chinese character used by the app source, so the subset is complete.
    for py in APP.glob("*.py"):
        try:
            chars.update(py.read_text(encoding="utf-8"))
        except Exception:  # noqa: BLE001
            pass
    ui_strings = ROOT / "tools" / "ui_strings.txt"
    if ui_strings.exists():
        chars.update(ui_strings.read_text(encoding="utf-8"))
    chars.update("词境今日学习复习已掌握正确率连续天开始继续词库统计设置")
    chars = "".join(sorted(chars))
    (CACHE / "chars.txt").write_text(chars, encoding="utf-8")

    for weight in ("Regular", "Bold"):
        src = CACHE / f"NotoSansCJKsc-{weight}.otf"
        dst = FONT_DIR / f"NotoSansSC-{weight}.otf"
        if not src.exists():
            print(f"Missing font source {src}; keeping existing subset if any.")
            continue
        cmd = [
            sys.executable, "-m", "fontTools.subset", str(src),
            f"--text-file={CACHE / 'chars.txt'}",
            f"--output-file={dst}",
            "--layout-features=*",
            "--no-hinting",
        ]
        subprocess.run(cmd, check=False)
        print(f"Font {weight}: {dst.stat().st_size // 1024} KB")

    make_icon(FONT_DIR / "NotoSansSC-Bold.otf")
    print("Done.")


def make_icon(font_path: Path) -> None:
    size = 512
    im = Image.new("RGBA", (size, size), (247, 242, 232, 255))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle((48, 48, size - 48, size - 48), 108, fill=(32, 40, 54, 255))
    d.rounded_rectangle((76, 76, size - 76, size - 76), 88, outline=(255, 107, 90, 255), width=4)
    try:
        f = ImageFont.truetype(str(font_path), 250)
    except Exception:  # noqa: BLE001
        f = ImageFont.load_default()
    d.text((size // 2, size // 2 - 18), "词", font=f, fill=(247, 242, 232, 255), anchor="mm")
    try:
        sf = ImageFont.truetype(str(font_path), 34)
        d.text((size // 2, size - 104), "WORDCRAFT", font=sf, fill=(255, 107, 90, 255), anchor="mm")
    except Exception:  # noqa: BLE001
        pass
    out = ROOT / "Imgs" / "WordCraft.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    im.resize((256, 256), Image.LANCZOS).save(out)
    print(f"Icon -> {out}")


if __name__ == "__main__":
    main()
