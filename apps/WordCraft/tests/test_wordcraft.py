"""Headless regression tests for WordCraft (run on the PC or the device)."""
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from wordcraft import data

tmp = Path(tempfile.mkdtemp(prefix="wc-test-"))
data.USER_DIR = tmp
data.PROGRESS_PATH = tmp / "progress.json"

from wordcraft.app import App

app = App(headless=True)


def key(name, value=1):
    app.on_key(name, value)


def reset_app():
    global app
    data.PROGRESS_PATH.unlink(missing_ok=True)
    app = App(headless=True)


def test_home_nav():
    reset_app()
    assert app.nav == 0
    key("DY", -1)
    assert app.nav == 3, app.nav
    key("DY", 1)
    assert app.nav == 0, app.nav
    key("DX", 1)
    assert app.nav == 1, app.nav
    key("UP")
    assert app.nav == 0, app.nav
    key("DOWN")
    assert app.nav == 1, app.nav
    print("home nav OK")


def test_quiz_direction():
    reset_app()
    app.start_session()
    assert app.screen == "session" and app.session["phase"] == "quiz"
    assert app.session["selected"] == 0
    key("DY", 1)
    assert app.session["selected"] == 1
    key("DY", -1)
    assert app.session["selected"] == 0
    key("DX", 1)
    assert app.session["selected"] == 1
    key("DX", -1)
    assert app.session["selected"] == 0
    key("DOWN")
    assert app.session["selected"] == 1
    key("UP")
    assert app.session["selected"] == 0
    print("quiz direction OK")


def test_library_direction():
    reset_app()
    app.screen = "library"
    app._build_library()
    app.library_selected = 0
    key("DY", 1)
    assert app.library_selected == 1
    key("DY", -1)
    assert app.library_selected == 0
    key("DOWN")
    assert app.library_selected == 1
    key("UP")
    assert app.library_selected == 0
    print("library direction OK")


def test_settings_danger():
    reset_app()
    app.screen = "settings"
    app.settings_selected = 4
    app.progress["cards"]["academic"] = {"seen": 1, "due": "2000-01-01", "interval": 1}
    key("DX", -1)  # must not arm the reset
    assert app.reset_armed == 0
    key("LEFT")
    assert app.reset_armed == 0
    key("A")
    assert app.reset_armed > 0
    key("A")
    assert app.progress["cards"] == {}
    assert app.reset_armed == 0
    print("settings danger OK")


def test_session_complete():
    reset_app()
    app.start_session()
    n = len(app.session["queue"])
    for _ in range(n):
        item = app.session["queue"][app.session["index"]]
        correct = next(i for i, o in enumerate(item["options"]) if o.get("correct"))
        app.session["selected"] = correct
        key("A")
        assert app.session["phase"] == "feedback"
        key("A")
    assert app.screen == "result", app.screen
    assert app.result["total"] == n
    print("session complete OK (%d questions)" % n)


def test_library_detail():
    reset_app()
    app.screen = "library"
    app._build_library()
    app.library_selected = 5
    key("A")
    assert app.screen == "detail"
    key("A")  # audio (NullAudio in headless mode)
    key("B")
    assert app.screen == "library"
    key("B")
    assert app.screen == "home"
    print("library detail OK")


def test_menuf_back():
    reset_app()
    app.start_session()
    key("MENUF")
    assert app.screen == "home"
    assert app.running is True
    print("MENUF back OK")


def test_exit():
    reset_app()
    key("B")
    assert app.running is True
    key("B")
    assert app.running is False
    print("double-B exit OK")


def test_all_screens_render():
    reset_app()
    app.progress["cards"]["academic"] = {"seen": 4, "correct": 3, "interval": 2, "due": "2000-01-01", "ease": 2.5}
    app.start_session()
    for screen in ("session", "library", "stats", "settings"):
        app.screen = screen
        if screen == "session":
            app.session["phase"] = "quiz"
        if screen == "library":
            app._build_library()
        img = app.render()
        assert img.size == (720, 720)
    app.session["phase"] = "feedback"
    app.session["feedback"] = {
        "correct": True, "selected": 0, "correct_index": 0,
        "card": {"interval": 2}, "elapsed": 1.0, "chosen_text": "",
    }
    app.screen = "session"
    assert app.render().size == (720, 720)
    app.screen = "result"
    app.result = {
        "correct": 1, "total": 1, "new_count": 1, "seconds": 10, "streak": 1,
        "selected": 0, "headline": "状态极佳", "subline": "", "seed": 1,
    }
    assert app.render().size == (720, 720)
    print("screen render OK")


for fn in [
    test_home_nav, test_quiz_direction, test_library_direction,
    test_settings_danger, test_session_complete, test_library_detail,
    test_menuf_back, test_exit, test_all_screens_render,
]:
    fn()
print("ALL TESTS OK")
