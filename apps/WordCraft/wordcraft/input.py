"""evdev input for Anbernic H700 handhelds, with a safe no-device fallback."""

from __future__ import annotations

import glob
import os
import select
import struct
import time

MAPPING = {
    304: "A", 305: "B",
    # H700 units differ: physical X is BTN_C(306) on some, BTN_NORTH(307)
    # on others.  WordCraft has no Y action, so accept either as X.
    306: "X", 307: "X",
    308: "L1", 309: "R1", 314: "L2", 315: "R2",
    17: "DY", 16: "DX",
    103: "UP", 108: "DOWN", 105: "LEFT", 106: "RIGHT",
    310: "SELECT", 311: "START", 312: "MENUF",
    114: "V+", 115: "V-",
    28: "OK",
}

REPEAT_KEYS = {"DY", "DX", "UP", "DOWN", "LEFT", "RIGHT"}
DIRECTION_KEYS = {"DY", "DX", "UP", "DOWN", "LEFT", "RIGHT"}


def _read_name(event_path: str) -> str:
    dev = os.path.basename(event_path)
    try:
        with open(f"/sys/class/input/{dev}/device/name", encoding="utf-8") as f:
            return f.read().strip()
    except Exception:  # noqa: BLE001
        return ""


def find_device(hw_info: int = 1) -> str | None:
    for event_path in sorted(glob.glob("/dev/input/event*")):
        if "ANBERNIC" in _read_name(event_path).upper():
            return event_path
    fallback = f"/dev/input/event{hw_info}"
    if os.path.exists(fallback):
        return fallback
    for event_path in sorted(glob.glob("/dev/input/event*")):
        name = _read_name(event_path).lower()
        if "gpio" in name or "keys" in name:
            return event_path
    return None


class InputManager:
    def __init__(self, hw_info: int = 1) -> None:
        # WORDCRAFT_INPUT_DEVICE is a test hook: it lets an automated run
        # point at a uinput device instead of the real ANBERNIC pad.
        self.path = os.environ.get("WORDCRAFT_INPUT_DEVICE") or find_device(hw_info)
        self.fd: int | None = None
        self.pressed: dict[str, tuple[float, int]] = {}
        self.last_repeat: dict[str, float] = {}
        if self.path:
            try:
                self.fd = os.open(self.path, os.O_RDONLY | os.O_NONBLOCK)
            except Exception:  # noqa: BLE001
                self.fd = None
        self._buf = b""

    @property
    def available(self) -> bool:
        return self.fd is not None

    def poll(self) -> list[tuple[str, int]]:
        """Return (key, signed value) events.

        Anbernic's stock input driver reports D-pad directions as value 1/2 on
        key codes 16/17; 2 means the negative direction.  Other buttons are 1.
        """
        events: list[tuple[str, int]] = []
        if self.fd is not None:
            try:
                ready, _, _ = select.select([self.fd], [], [], 0)
                if ready:
                    chunk = os.read(self.fd, 24 * 64)
                    self._buf += chunk
            except Exception:  # noqa: BLE001
                pass
            while len(self._buf) >= 24:
                raw, self._buf = self._buf[:24], self._buf[24:]
                try:
                    # The kernel's value field is a signed __s32.  Using an
                    # unsigned "I" here turned ABS_HAT0Y -1 (up) into
                    # 4294967295, which the direction code then treated as
                    # positive -- so up and down both moved the selection
                    # the same way.
                    _sec, _usec, etype, code, value = struct.unpack("llHHi", raw)
                except struct.error:
                    continue
                if etype not in (1, 3):
                    continue
                name = MAPPING.get(code)
                if not name:
                    continue
                if etype == 3:
                    if value == 0:
                        self.pressed.pop(name, None)
                        continue
                    # H700 hat axes are -1/0/1, but a few stock kernels
                    # report 1/2 with 2 meaning the negative direction.
                    signed = -1 if value == 2 else (1 if value > 0 else -1)
                    self.pressed[name] = (time.monotonic(), signed)
                    self.last_repeat[name] = time.monotonic()
                    events.append((name, signed))
                    continue
                if value == 0:
                    self.pressed.pop(name, None)
                    self.last_repeat.pop(name, None)
                    continue
                if name in DIRECTION_KEYS:
                    signed = 1 if value == 1 else -1
                else:
                    signed = 1
                self.pressed[name] = (time.monotonic(), signed)
                self.last_repeat[name] = time.monotonic()
                events.append((name, signed))
        now = time.monotonic()
        for name, (started, sign) in list(self.pressed.items()):
            if name not in REPEAT_KEYS:
                continue
            if now - started < 0.38:
                continue
            if now - self.last_repeat.get(name, 0) >= 0.13:
                self.last_repeat[name] = now
                events.append((name, sign))
        return events

    def close(self) -> None:
        if self.fd is not None:
            try:
                os.close(self.fd)
            except Exception:  # noqa: BLE001
                pass
            self.fd = None
