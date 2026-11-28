#!/usr/bin/env python3
"""Host-side check for the remote-path rule in tools/tsuchi-push.py."""

import importlib.util
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
PATH = os.path.join(ROOT, "tools", "tsuchi-push.py")

spec = importlib.util.spec_from_file_location("tsuchi_push", PATH)
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)


def check(local, remote, expected):
    actual = module.remote_path(local, remote)
    if actual != expected:
        print(f"FAIL: remote_path({local!r}, {remote!r}) = {actual!r}, expected {expected!r}",
              file=sys.stderr)
        raise SystemExit(1)


check("a/game.gba", "/mnt/sdcard/", "/mnt/sdcard/game.gba")
check("a/game.gba", "/mnt/sdcard/game.gba", "/mnt/sdcard/game.gba")
check("roms/", "/mnt/sdcard/Roms/", "/mnt/sdcard/Roms/roms")
check("roms", "/mnt/sdcard/Roms/", "/mnt/sdcard/Roms/roms")
print("PASS test-push-paths")
