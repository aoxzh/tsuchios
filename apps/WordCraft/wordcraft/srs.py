"""A small, deterministic SM-2 style scheduler.

We deliberately keep the model explainable: three grades (again / hard / good),
an ease factor, and day-based intervals.  It is not a full FSRS implementation,
but it gives real spaced repetition instead of a linear flashcard carousel.
"""

from __future__ import annotations

from dataclasses import dataclass
from datetime import date, timedelta


@dataclass
class CardState:
    reps: int = 0
    interval: int = 0
    ease: float = 2.5
    due: str = ""
    lapses: int = 0
    seen: int = 0
    correct: int = 0
    last: str = ""


def today() -> str:
    return date.today().isoformat()


def add_days(days: int) -> str:
    return (date.today() + timedelta(days=max(0, days))).isoformat()


def is_due(card: dict | None) -> bool:
    if not card:
        return True
    due = card.get("due") or today()
    return due <= today()


def review(card: dict | None, quality: int) -> dict:
    """Return an updated card dict.

    quality: 1 = again, 3 = hard, 4 = good, 5 = easy.
    """
    c = dict(card or {})
    c.setdefault("reps", 0)
    c.setdefault("interval", 0)
    c.setdefault("ease", 2.5)
    c.setdefault("lapses", 0)
    c.setdefault("seen", 0)
    c.setdefault("correct", 0)
    c["seen"] = int(c["seen"]) + 1
    if quality >= 3:
        c["correct"] = int(c["correct"]) + 1

    if quality < 3:
        c["reps"] = 0
        c["interval"] = 0
        c["lapses"] = int(c["lapses"]) + 1
        c["ease"] = max(1.3, float(c["ease"]) - 0.2)
        c["due"] = today()
    else:
        reps = int(c["reps"])
        if reps == 0:
            interval = 1
        elif reps == 1:
            interval = 3
        else:
            interval = max(1, round(int(c["interval"]) * float(c["ease"])))
        if quality == 3:
            interval = max(1, round(interval * 0.7))
        elif quality == 5:
            interval = max(1, round(interval * 1.3))
        c["reps"] = reps + 1
        c["interval"] = interval
        c["due"] = add_days(interval)
        ease = float(c["ease"]) + 0.1 - (5 - quality) * (0.08 + (5 - quality) * 0.02)
        c["ease"] = min(3.2, max(1.3, ease))

    c["last"] = today()
    return c


def status(card: dict | None) -> str:
    if not card or not card.get("seen"):
        return "new"
    if int(card.get("interval", 0)) >= 21:
        return "mastered"
    return "learning"


def next_label(card: dict | None) -> str:
    """Short relative date, e.g. 明天 / 3 天后 / 2 个月后."""
    if not card:
        return "现在"
    interval = int(card.get("interval", 0))
    if interval <= 0:
        return "稍后再练"
    if interval == 1:
        return "明天"
    if interval < 30:
        return f"{interval} 天后"
    return f"{round(interval / 30)} 个月后"
