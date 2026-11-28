"""WordCraft application state machine."""

from __future__ import annotations

import math
import os
import time
from datetime import date, timedelta

from . import data, srs
from .audio import Audio
from .theme import C, Canvas
from .ui import Renderer, _fmt_time


class NullAudio:
    enabled = False

    def play(self, _path: str) -> None:
        pass

    def stop(self) -> None:
        pass


class App:
    def __init__(self, headless: bool = False) -> None:
        self.headless = headless
        self.pack = data.load_pack()
        self.progress = data.load_progress()
        self.renderer = Renderer(self.pack)
        self.audio = NullAudio() if headless else Audio()
        self.audio.enabled = bool(self.progress.get("settings", {}).get("sound", True))
        self.display = None
        self.input = None
        self.running = True
        self.dirty = True
        self.screen = "home"
        self.nav = 0
        self.session = None
        self.result = None
        self.toast_msg = ""
        self.toast_until = 0.0
        self.exit_armed = 0.0
        self.reset_armed = 0.0
        self.frame_no = 0
        self.library_filter = 0
        self.library_selected = 0
        self.library_words: list[dict] = []
        self.settings_selected = 0
        if not headless:
            from .display import Display
            from .input import InputManager
            self.display = Display()
            self.input = InputManager(1)
        self._build_library()

    # ---------- helpers ----------

    def toast(self, msg: str, seconds: float = 1.5) -> None:
        self.toast_msg = msg
        self.toast_until = time.monotonic() + seconds
        self.dirty = True

    def _today_history(self) -> dict:
        return self.progress.get("history", {}).get(srs.today(), {})

    def _home_data(self) -> dict:
        st = data.stats(self.pack, self.progress)
        due, new = st["due"], st["new"]
        if due:
            hero_count, hero_label = due, "词待复习"
        elif new:
            hero_count, hero_label = new, "词待学习"
        else:
            hero_count, hero_label = st["today_studied"], "今日已完成"
        return {
            "due": due, "new": new, "hero_count": hero_count, "hero_label": hero_label,
            "learned": st["learned"], "mastered": st["mastered"], "accuracy": st["accuracy"],
            "streak": self.progress.get("streak", {}).get("current", 0),
            "goal": int(self.progress.get("daily_goal", 20)),
            "today_studied": st["today_studied"],
            "deck_name": self.pack.get("name", "IELTS · TOEFL 核心"),
            "deck_count": st["total"], "nav": self.nav,
        }

    def _build_library(self) -> None:
        cards = self.progress.get("cards", {})
        words = []
        for w in self.pack["words"]:
            st = srs.status(cards.get(w["id"]))
            if self.library_filter == 1 and st != "new":
                continue
            if self.library_filter == 2 and st != "learning":
                continue
            if self.library_filter == 3 and st != "mastered":
                continue
            words.append({**w, "status": st, "phonetic": w.get("phonetic_uk", "")})
        self.library_words = words
        if not words:
            self.library_selected = 0
        else:
            self.library_selected = max(0, min(self.library_selected, len(words) - 1))

    def _library_data(self) -> dict:
        self._build_library()
        visible = 6
        selected = self.library_selected
        scroll = max(0, min(selected - visible + 1, max(0, len(self.library_words) - visible)))
        rows = self.library_words[scroll:scroll + visible]
        return {
            "rows": rows, "all_rows": self.library_words, "selected": selected,
            "scroll": scroll, "filter": self.library_filter,
            "total": len(self.library_words),
        }

    def _stats_data(self) -> dict:
        st = data.stats(self.pack, self.progress)
        hist = self.progress.get("history", {})
        week, labels = [], []
        for i in range(6, -1, -1):
            day = date.today() - timedelta(days=i)
            week.append(int(hist.get(day.isoformat(), {}).get("studied", 0)))
            labels.append("一二三四五六日"[day.weekday()])
        heat = []
        for i in range(27, -1, -1):
            day = date.today() - timedelta(days=i)
            heat.append(int(hist.get(day.isoformat(), {}).get("studied", 0)))
        streak = self.progress.get("streak", {})
        return {
            **st, "week": week, "week_labels": labels, "heatmap": heat,
            "streak": streak.get("current", 0), "best": streak.get("best", 0),
        }

    def _settings_data(self) -> dict:
        s = self.progress.get("settings", {})
        rows = [
            {"label": "每日目标", "hint": "新词 + 复习的上限", "value": f"{self.progress.get('daily_goal', 20)} 词"},
            {"label": "自动发音", "hint": "进入卡片时播放单词", "value": "开" if s.get("autoplay", True) else "关"},
            {"label": "音效", "hint": "答题反馈音", "value": "开" if s.get("sound", True) else "关"},
            {"label": "混合题型", "hint": "每三题插入一道听音选词", "value": "开" if s.get("mixed", True) else "关"},
            {"label": "重置进度", "hint": "清除所有学习记录", "value": "重置", "danger": True,
             "armed": time.monotonic() - self.reset_armed < 2.5},
        ]
        return {"rows": rows, "selected": self.settings_selected}

    # ---------- session ----------

    def start_session(self) -> None:
        queue = data.build_queue(self.pack, self.progress)
        if not queue:
            self.toast("今天没有待学习的词")
            return
        self.session = {
            "queue": queue, "index": 0, "answers": [], "phase": "quiz",
            "selected": 0, "started": time.monotonic(), "item_started": time.monotonic(),
            "feedback": None,
        }
        self.screen = "session"
        self._enter_quiz()

    def _enter_quiz(self) -> None:
        s = self.session
        item = s["queue"][s["index"]]
        s["phase"] = "quiz"
        s["selected"] = 0
        s["item_started"] = time.monotonic()
        s["feedback"] = None
        settings = self.progress.get("settings", {})
        if item.get("audio") and (settings.get("autoplay", True) or item.get("quiz") == "audio"):
            self.audio.play(item["audio"])
        self.dirty = True

    def _submit(self) -> None:
        s = self.session
        item = s["queue"][s["index"]]
        correct_idx = next((i for i, o in enumerate(item["options"]) if o.get("correct")), 0)
        selected = s["selected"]
        correct = selected == correct_idx
        elapsed = time.monotonic() - s["item_started"]
        card = data.record_answer(self.progress, self.pack, item, correct, elapsed)
        s["answers"].append(correct)
        mode = item.get("quiz", "meaning")
        chosen = item["options"][selected]
        s["feedback"] = {
            "correct": correct, "selected": selected, "correct_index": correct_idx,
            "card": card, "elapsed": elapsed,
            "chosen_text": chosen.get("word" if mode == "audio" else "zh", ""),
        }
        s["phase"] = "feedback"
        if self.audio.enabled:
            self.audio.play("assets/sfx/correct.wav" if correct else "assets/sfx/wrong.wav")
        self.dirty = True

    def _next(self) -> None:
        s = self.session
        s["index"] += 1
        if s["index"] >= len(s["queue"]):
            total = len(s["answers"])
            correct = sum(1 for x in s["answers"] if x)
            pct = correct / max(1, total)
            if pct >= 0.9:
                headline, subline = "状态极佳", "这组词已经很稳了"
            elif pct >= 0.7:
                headline, subline = "稳步前进", "错词会在今天再出现"
            else:
                headline, subline = "再练一轮", "先记住画面，再记单词"
            self.result = {
                "correct": correct, "total": total,
                "new_count": sum(1 for x in s["queue"] if x.get("is_new")),
                "seconds": time.monotonic() - s["started"],
                "streak": self.progress.get("streak", {}).get("current", 0),
                "selected": 0, "headline": headline, "subline": subline,
                "seed": int(time.time()),
            }
            self.screen = "result"
        else:
            self._enter_quiz()

    # ---------- input ----------

    def on_key(self, name: str, value: int = 1) -> None:
        self.dirty = True
        if name == "MENUF":
            # Treat the extra function key as Back.  It used to quit the app
            # outright, which made a stray L2/menu press close the session.
            self._back()
            return
        if name == "B":
            self._back()
            return
        if self.screen == "home":
            self._home_key(name, value)
        elif self.screen == "session":
            self._session_key(name, value)
        elif self.screen == "result":
            self._result_key(name)
        elif self.screen == "library":
            self._library_key(name, value)
        elif self.screen == "detail":
            if name in ("A", "START", "OK"):
                self.audio.play(self.library_words[self.library_selected]["audio"])
        elif self.screen == "settings":
            self._settings_key(name, value)

    def _back(self) -> None:
        if self.screen == "settings":
            self.reset_armed = 0
        if self.screen == "home":
            now = time.monotonic()
            if now - self.exit_armed < 2.2:
                self.running = False
            else:
                self.exit_armed = now
                self.toast("再按一次 B 退出")
            return
        if self.screen in ("session", "result"):
            self.screen = "home"
            self.session = None
            self.result = None
            self.toast("进度已保存")
        elif self.screen == "detail":
            self.screen = "library"
        else:
            self.screen = "home"

    def _home_key(self, name: str, value: int = 1) -> None:
        if name == "DX":
            self.nav = (self.nav + (1 if value > 0 else -1)) % 4
        elif name == "DY":
            self.nav = (self.nav + (1 if value > 0 else -1)) % 4
        elif name == "LEFT":
            self.nav = (self.nav - 1) % 4
        elif name == "RIGHT":
            self.nav = (self.nav + 1) % 4
        elif name == "UP":
            self.nav = (self.nav - 1) % 4
        elif name == "DOWN":
            self.nav = (self.nav + 1) % 4
        elif name in ("A", "START", "OK"):
            if self.nav == 0:
                self.start_session()
            elif self.nav == 1:
                self.screen = "library"
                self._build_library()
            elif self.nav == 2:
                self.screen = "stats"
            else:
                self.screen = "settings"

    def _session_key(self, name: str, value: int = 1) -> None:
        s = self.session
        if not s:
            return
        if s["phase"] == "quiz":
            if name in ("DX", "DY"):
                delta = 1 if value > 0 else -1
                s["selected"] = (s["selected"] + delta) % 4
            elif name in ("LEFT", "UP"):
                s["selected"] = (s["selected"] - 1) % 4
            elif name in ("RIGHT", "DOWN"):
                s["selected"] = (s["selected"] + 1) % 4
            elif name in ("A", "START", "OK"):
                self._submit()
            elif name == "X":
                self.audio.play(s["queue"][s["index"]]["audio"])
        else:
            if name in ("A", "START", "OK"):
                self._next()
            elif name == "X":
                self.audio.play(s["queue"][s["index"]]["audio"])

    def _result_key(self, name: str) -> None:
        if name in ("DX", "LEFT", "RIGHT", "DY", "UP", "DOWN"):
            self.result["selected"] ^= 1
        elif name in ("A", "START", "OK"):
            if self.result["selected"] == 0:
                self.start_session()
            else:
                self.screen = "home"

    def _library_key(self, name: str, value: int = 1) -> None:
        if name == "DX":
            self.library_filter = (self.library_filter + (1 if value > 0 else -1)) % 4
            self.library_selected = 0
            self._build_library()
        elif name in ("LEFT", "RIGHT"):
            self.library_filter = (self.library_filter + (-1 if name == "LEFT" else 1)) % 4
            self.library_selected = 0
            self._build_library()
        elif name == "DY":
            if not self.library_words:
                return
            self.library_selected = max(0, min(len(self.library_words) - 1,
                                              self.library_selected + (1 if value > 0 else -1)))
        elif name in ("UP", "DOWN"):
            if not self.library_words:
                return
            self.library_selected = max(0, min(len(self.library_words) - 1,
                                              self.library_selected + (-1 if name == "UP" else 1)))
        elif name in ("A", "START", "OK"):
            if self.library_words:
                self.screen = "detail"

    def _settings_key(self, name: str, value: int = 1) -> None:
        rows = self._settings_data()["rows"]
        if name == "DY":
            self.settings_selected = (self.settings_selected + (1 if value > 0 else -1)) % len(rows)
            self.reset_armed = 0
        elif name in ("UP", "DOWN"):
            self.settings_selected = (self.settings_selected + (-1 if name == "UP" else 1)) % len(rows)
            self.reset_armed = 0
        elif name in ("DX", "LEFT", "RIGHT", "A", "START", "OK"):
            idx = self.settings_selected
            s = self.progress.setdefault("settings", {})
            if idx == 4:
                # Only A/START may arm or confirm the destructive reset.
                if name not in ("A", "START", "OK"):
                    return
                now = time.monotonic()
                if now - self.reset_armed < 2.5:
                    self.progress = data.default_progress()
                    data.save_progress(self.progress)
                    self.reset_armed = 0
                    self.audio.enabled = bool(self.progress["settings"].get("sound", True))
                    self.library_filter = 0
                    self.library_selected = 0
                    self.toast("学习进度已重置")
                else:
                    self.reset_armed = now
                    self.toast("再按一次 A 确认重置")
                    return
            direction = 1
            if name == "DX":
                direction = 1 if value > 0 else -1
            elif name == "LEFT":
                direction = -1
            if idx == 0:
                goals = [10, 20, 30, 40]
                cur = int(self.progress.get("daily_goal", 20))
                try:
                    pos = goals.index(cur)
                except ValueError:
                    pos = 1
                pos = (pos + direction) % len(goals)
                self.progress["daily_goal"] = goals[pos]
            elif idx == 1:
                s["autoplay"] = not s.get("autoplay", True)
            elif idx == 2:
                s["sound"] = not s.get("sound", True)
                self.audio.enabled = bool(s["sound"])
            elif idx == 3:
                s["mixed"] = not s.get("mixed", True)
            data.save_progress(self.progress)
            self.dirty = True

    # ---------- rendering ----------

    def render(self):
        if self.screen == "home":
            img = self.renderer.home(self._home_data())
        elif self.screen == "session" and self.session:
            s = self.session
            item = s["queue"][s["index"]]
            if s["phase"] == "quiz":
                img = self.renderer.quiz({
                    "item": item, "index": s["index"], "total": len(s["queue"]),
                    "options": item["options"], "selected": s["selected"],
                    "mode": item.get("quiz", "meaning"), "is_new": item.get("is_new", False),
                    "deck_name": self.pack.get("name", ""), "state": {},
                })
            else:
                fb = s["feedback"]
                img = self.renderer.feedback({
                    "item": item, "index": s["index"], "total": len(s["queue"]),
                    "correct": fb["correct"], "selected": fb["selected"],
                    "next_label": srs.next_label(fb["card"]),
                    "chosen_text": fb.get("chosen_text", ""),
                    "deck_name": self.pack.get("name", ""),
                })
        elif self.screen == "result" and self.result:
            img = self.renderer.result(self.result)
        elif self.screen == "library":
            img = self.renderer.library(self._library_data())
        elif self.screen == "detail" and self.library_words:
            item = self.library_words[self.library_selected]
            card = self.progress.get("cards", {}).get(item["id"])
            img = self.renderer.detail({
                "item": item, "status": item.get("status", "new"),
                "card": card, "group": item.get("group", ""),
            })
        elif self.screen == "stats":
            img = self.renderer.stats(self._stats_data())
        elif self.screen == "settings":
            img = self.renderer.settings(self._settings_data())
        else:
            img = self.renderer.home(self._home_data())
        if self.toast_msg:
            img = self._draw_toast(img, self.toast_msg)
        return img

    def _draw_toast(self, img, msg: str):
        c = Canvas(img.copy(), self.renderer.fonts)
        w = c.text_w(msg, 14, True) + 40
        x = (720 - w) // 2
        y = 600
        c.rr((x, y, x + w, y + 42), 21, fill=(30, 36, 48, 235))
        c.text((360, y + 21), msg, 14, C.WHITE, True, anchor="mm")
        return c.im

    def run(self) -> None:
        shot_dir = os.environ.get("WORDCRAFT_FRAME_DIR")
        if shot_dir:
            os.makedirs(shot_dir, exist_ok=True)
        try:
            while self.running:
                if self.input:
                    for name, value in self.input.poll():
                        self.on_key(name, value)
                if self.toast_msg and time.monotonic() > self.toast_until:
                    self.toast_msg = ""
                    self.dirty = True
                if self.dirty and self.display:
                    img = self.render()
                    self.display.present(img)
                    if shot_dir:
                        self.frame_no += 1
                        img.save(os.path.join(shot_dir, "%04d.png" % self.frame_no))
                    self.dirty = False
                time.sleep(0.012)
        finally:
            if self.input:
                self.input.close()
            if self.display:
                self.display.close()
