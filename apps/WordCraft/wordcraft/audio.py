"""Tiny non-blocking audio helper built around aplay (present on StockOS)."""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

APP_DIR = Path(__file__).resolve().parent


class Audio:
    def __init__(self) -> None:
        self.enabled = True
        self._player = None
        self._cmd = None
        for cmd in (["aplay", "-q"], ["paplay"], ["ffplay", "-nodisp", "-autoexit", "-loglevel", "quiet"]):
            if shutil.which(cmd[0]):
                self._cmd = cmd
                break

    def play(self, relative_path: str) -> None:
        if not self.enabled or not self._cmd:
            return
        path = APP_DIR / relative_path
        if not path.exists():
            return
        try:
            if self._player and self._player.poll() is None:
                self._player.terminate()
                try:
                    self._player.wait(timeout=0.25)
                except Exception:  # noqa: BLE001
                    pass
            self._player = subprocess.Popen(
                [*self._cmd, str(path)],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
        except Exception:  # noqa: BLE001
            pass

    def stop(self) -> None:
        if self._player and self._player.poll() is None:
            try:
                self._player.terminate()
                self._player.wait(timeout=0.25)
            except Exception:  # noqa: BLE001
                pass
