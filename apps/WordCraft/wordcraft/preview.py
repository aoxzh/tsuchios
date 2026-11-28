#!/usr/bin/env python3
"""Generate PNG mockups without a device or SDL2."""

from __future__ import annotations

import random
from datetime import date, timedelta
from pathlib import Path

from . import data, srs
from .ui import Renderer

OUT = Path(__file__).resolve().parents[1] / "previews"


def fake_progress(pack: dict) -> dict:
    p = data.default_progress()
    p["daily_goal"] = 20
    p["streak"] = {"current": 4, "best": 9, "last": date.today().isoformat()}
    rng = random.Random(11)
    for i, w in enumerate(pack["words"][:44]):
        seen = rng.randrange(1, 9)
        correct = max(0, seen - rng.randrange(0, 3))
        interval = rng.choice([1, 2, 3, 5, 8, 14, 25, 40])
        p["cards"][w["id"]] = {
            "reps": rng.randrange(1, 5), "interval": interval,
            "ease": round(rng.uniform(1.8, 2.9), 2),
            "due": (date.today() + timedelta(days=rng.randrange(-1, 12))).isoformat(),
            "lapses": rng.randrange(0, 2), "seen": seen, "correct": correct,
            "last": (date.today() - timedelta(days=rng.randrange(1, 10))).isoformat(),
        }
    for i in range(28):
        d = (date.today() - timedelta(days=27 - i)).isoformat()
        # A believable ramp: quiet weekends, a few gaps, busy weekdays.
        studied = 0 if i in (4, 11, 19) else rng.randrange(3, 24)
        p["history"][d] = {
            "studied": studied,
            "correct": int(studied * rng.uniform(0.6, 0.95)),
            "new": rng.randrange(0, 8),
        }
    return p


def main() -> None:
    OUT.mkdir(exist_ok=True)
    pack = data.load_pack()
    progress = fake_progress(pack)
    r = Renderer(pack)
    st = data.stats(pack, progress)

    home = {
        "due": st["due"], "new": st["new"], "hero_count": st["due"] or st["new"],
        "hero_label": "词待复习" if st["due"] else "词待学习",
        "learned": st["learned"], "mastered": st["mastered"], "accuracy": st["accuracy"],
        "streak": progress["streak"]["current"], "goal": 20,
        "today_studied": st["today_studied"], "deck_name": pack["name"],
        "deck_count": st["total"], "nav": 0,
    }
    r.home(home).save(OUT / "01_home.png")

    item = pack["words"][3]
    r.quiz({
        "item": item, "index": 2, "total": 20, "options": item["options"],
        "selected": 1, "mode": "meaning", "is_new": True,
        "deck_name": pack["name"], "state": {},
    }).save(OUT / "02_quiz.png")

    r.quiz({
        "item": item, "index": 6, "total": 20, "options": item["options"],
        "selected": 0, "mode": "audio", "is_new": False,
        "deck_name": pack["name"], "state": {},
    }).save(OUT / "03_audio.png")

    r.feedback({
        "item": item, "index": 2, "total": 20, "correct": True,
        "selected": 1, "next_label": "3 天后", "deck_name": pack["name"],
    }).save(OUT / "04_feedback.png")

    r.feedback({
        "item": item, "index": 2, "total": 20, "correct": False,
        "selected": 0, "next_label": "稍后再练", "deck_name": pack["name"],
        "chosen_text": "研究；调查",
    }).save(OUT / "05_wrong.png")

    r.result({
        "correct": 18, "total": 20, "new_count": 8, "seconds": 272,
        "streak": 4, "selected": 0, "headline": "状态极佳",
        "subline": "这组词已经很稳了", "seed": 5,
    }).save(OUT / "06_result.png")

    cards = progress["cards"]
    words = []
    for w in pack["words"]:
        words.append({**w, "status": srs.status(cards.get(w["id"])), "phonetic": w.get("phonetic_uk", "")})
    r.library({
        "rows": words[12:18], "all_rows": words, "selected": 13,
        "scroll": 12, "filter": 0, "total": len(words),
    }).save(OUT / "07_library.png")

    r.detail({
        "item": pack["words"][3], "status": "learning",
        "card": progress["cards"].get(pack["words"][3]["id"]), "group": pack["words"][3]["group"],
    }).save(OUT / "08_detail.png")

    hist = progress["history"]
    week, labels = [], []
    for i in range(6, -1, -1):
        d = date.today() - timedelta(days=i)
        week.append(int(hist.get(d.isoformat(), {}).get("studied", 0)))
        labels.append("一二三四五六日"[d.weekday()])
    heat = []
    for i in range(27, -1, -1):
        d = date.today() - timedelta(days=i)
        heat.append(int(hist.get(d.isoformat(), {}).get("studied", 0)))
    r.stats({
        **st, "week": week, "week_labels": labels, "heatmap": heat,
        "streak": progress["streak"]["current"], "best": progress["streak"]["best"],
    }).save(OUT / "09_stats.png")

    r.settings({
        "rows": [
            {"label": "每日目标", "hint": "新词 + 复习的上限", "value": "20 词"},
            {"label": "自动发音", "hint": "进入卡片时播放单词", "value": "开"},
            {"label": "音效", "hint": "答题反馈音", "value": "开"},
            {"label": "混合题型", "hint": "每三题插入一道听音选词", "value": "开"},
            {"label": "重置进度", "hint": "清除所有学习记录", "value": "重置", "danger": True},
        ],
        "selected": 1,
    }).save(OUT / "10_settings.png")
    print(f"Wrote previews to {OUT}")


if __name__ == "__main__":
    main()
