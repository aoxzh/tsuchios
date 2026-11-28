"""Word pack loading and persistent learning state."""

from __future__ import annotations

import json
import os
import random
from datetime import date, timedelta
from pathlib import Path

from . import srs

APP_DIR = Path(__file__).resolve().parent
PACK_PATH = APP_DIR / "words.json"


def _user_dir() -> Path:
    candidates = [
        APP_DIR / "userdata",
        Path("/mnt/mmc/Roms/APPS/WordCraft/userdata"),
        Path.home() / ".wordcraft",
    ]
    for p in candidates:
        try:
            p.mkdir(parents=True, exist_ok=True)
            test = p / ".write_test"
            test.write_text("ok", encoding="utf-8")
            test.unlink()
            return p
        except Exception:  # noqa: BLE001
            continue
    return Path("/tmp")


USER_DIR = _user_dir()
PROGRESS_PATH = USER_DIR / "progress.json"


def load_pack() -> dict:
    with open(PACK_PATH, encoding="utf-8") as f:
        return json.load(f)


def default_progress() -> dict:
    return {
        "version": 1,
        "daily_goal": 20,
        "settings": {"sound": True, "autoplay": True, "mixed": True},
        "cards": {},
        "history": {},
        "streak": {"current": 0, "best": 0, "last": ""},
        "created": date.today().isoformat(),
    }


def load_progress() -> dict:
    if PROGRESS_PATH.exists():
        try:
            data = json.loads(PROGRESS_PATH.read_text(encoding="utf-8"))
            base = default_progress()
            base.update(data)
            base["settings"] = {**default_progress()["settings"], **data.get("settings", {})}
            return base
        except Exception:  # noqa: BLE001
            pass
    return default_progress()


def save_progress(p: dict) -> None:
    tmp = PROGRESS_PATH.with_suffix(".tmp")
    tmp.write_text(json.dumps(p, ensure_ascii=False, indent=2), encoding="utf-8")
    os.replace(tmp, PROGRESS_PATH)


def stats(pack: dict, progress: dict) -> dict:
    cards = progress.get("cards", {})
    total = len(pack["words"])
    learned = sum(1 for w in pack["words"] if cards.get(w["id"], {}).get("seen"))
    mastered = sum(1 for w in pack["words"] if srs.status(cards.get(w["id"])) == "mastered")
    seen = sum(int(c.get("seen", 0)) for c in cards.values())
    correct = sum(int(c.get("correct", 0)) for c in cards.values())
    accuracy = round(correct / seen * 100) if seen else 0
    due = sum(1 for w in pack["words"] if cards.get(w["id"]) and srs.is_due(cards[w["id"]]))
    new = total - learned
    today_key = srs.today()
    h = progress.get("history", {}).get(today_key, {})
    return {
        "total": total, "learned": learned, "mastered": mastered,
        "accuracy": accuracy, "due": due, "new": new,
        "today_studied": int(h.get("studied", 0)),
        "today_correct": int(h.get("correct", 0)),
        "today_new": int(h.get("new", 0)),
    }


def build_queue(pack: dict, progress: dict, limit: int | None = None) -> list[dict]:
    """Due reviews first, then new words, with a stable random order."""
    cards = progress.get("cards", {})
    goal = int(progress.get("daily_goal", 20))
    limit = limit or goal
    due_words = [w for w in pack["words"] if cards.get(w["id"]) and srs.is_due(cards.get(w["id"]))]
    new_words = [w for w in pack["words"] if not cards.get(w["id"], {}).get("seen")]
    rng = random.Random(f"{date.today().isoformat()}-{len(cards)}")
    rng.shuffle(due_words)
    rng.shuffle(new_words)
    queue: list[dict] = []
    for w in due_words:
        if len(queue) >= limit:
            break
        queue.append({**w, "quiz": "meaning", "is_new": False})
    for w in new_words:
        if len(queue) >= limit:
            break
        queue.append({**w, "quiz": "meaning", "is_new": True})
    # If everything is learned and nothing is due, offer a free review.
    if not queue:
        pool = list(pack["words"])
        rng.shuffle(pool)
        for w in pool[:min(limit, len(pool))]:
            queue.append({**w, "quiz": "meaning", "is_new": False})
    if progress.get("settings", {}).get("mixed", True):
        for i, item in enumerate(queue):
            if i % 3 == 2 and item.get("audio"):
                item["quiz"] = "audio"
    return queue


def record_answer(progress: dict, pack: dict, item: dict, correct: bool, elapsed: float) -> dict:
    cards = progress.setdefault("cards", {})
    old = cards.get(item["id"])
    if correct:
        quality = 5 if elapsed <= 2.5 else 4
        if elapsed > 9:
            quality = 3
    else:
        quality = 1
    cards[item["id"]] = srs.review(old, quality)

    today_key = srs.today()
    history = progress.setdefault("history", {})
    h = history.setdefault(today_key, {"studied": 0, "correct": 0, "new": 0})
    h["studied"] = int(h.get("studied", 0)) + 1
    if correct:
        h["correct"] = int(h.get("correct", 0)) + 1
    if item.get("is_new"):
        h["new"] = int(h.get("new", 0)) + 1

    streak = progress.setdefault("streak", {"current": 0, "best": 0, "last": ""})
    if streak.get("last") != today_key:
        last = streak.get("last") or ""
        if last == (date.today() - timedelta(days=1)).isoformat():
            streak["current"] = int(streak.get("current", 0)) + 1
        elif last == today_key:
            pass
        else:
            streak["current"] = 1
        streak["last"] = today_key
        streak["best"] = max(int(streak.get("best", 0)), int(streak["current"]))
    save_progress(progress)
    return cards[item["id"]]
