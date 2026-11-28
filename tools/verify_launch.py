#!/usr/bin/env python3
"""Verify the Tsuchi launch chain prerequisites on the H700.

Reads work/games.bin (EMBR1, 244 bytes/system + 412 bytes/game), then checks
over SSH (via tools/devssh.py) that every path ui_launch_game() would need is
present on the device:

  ltype 0/4/5 : /mnt/vendor/deep/retro/cores/<core> + RA_launch.sh
  ltype 1     : /mnt/vendor/ctrl/setNDS.sh
  ltype 2     : /mnt/vendor/deep/ppsspp/PPSSPPSDL
  ltype 3     : /bin/bash + the first game (port script)
  ltype 6     : /mnt/vendor/bin/portsCtrl.dge + the first game (.pak)

It also checks the first ROM of every system and the special first game
(007加强版 / FC), printing the exact command ui_launch_game() would write to
/tmp/.next.

Usage:
    python tools/verify_launch.py [--games work/games.bin] [--quiet]

Exit codes: 0 = all present, 1 = missing/non-executable path, 2 = parse/SSH error.
"""
from __future__ import annotations

import argparse
import base64
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
try:
    import devssh
except Exception as exc:  # pragma: no cover - import guard
    print("ERROR: cannot import tools/devssh.py (paramiko installed?): %s" % exc)
    raise SystemExit(2)

MAGIC = b"EMBR1\0\0\0"
SYS_SIZE = 244
GAME_SIZE = 412

CORES = "/mnt/vendor/deep/retro/cores"
RA_LAUNCH = "/mnt/mod/ctrl/RA_launch.sh"
RA_BIN = "/mnt/vendor/deep/retro/retroarch"
SET_NDS = "/mnt/vendor/ctrl/setNDS.sh"
DRASTIC = "/mnt/vendor/deep/drastic/drastic"
PPSSPP = "/mnt/vendor/deep/ppsspp/PPSSPPSDL"
PORTS_CTRL = "/mnt/vendor/bin/portsCtrl.dge"
BASH = "/bin/bash"

EXPECTED_GAME0_TITLE = "007加强版"
EXPECTED_GAME0_ROM = "/mnt/sdcard/Roms/FC/007加强版.nes"
EXPECTED_FC_CORE = "fceumm_libretro.so"


def cstr(raw: bytes) -> str:
    return raw.split(b"\0", 1)[0].decode("utf-8", "replace")


def parse_games(path: Path):
    data = path.read_bytes()
    if len(data) < 24 or data[:8] != MAGIC:
        raise ValueError("%s: bad EMBR1 header" % path)
    ver, ns, ng, _res = struct.unpack_from("<IIII", data, 8)
    need = 24 + ns * SYS_SIZE + ng * GAME_SIZE
    if len(data) < need:
        raise ValueError(
            "%s: truncated (need %d, have %d)" % (path, need, len(data))
        )

    systems = []
    off = 24
    for _ in range(ns):
        b = data[off : off + SYS_SIZE]
        off += SYS_SIZE
        first, count, accent = struct.unpack_from("<III", b, 152)
        ltype = struct.unpack_from("<I", b, 232)[0]
        systems.append(
            {
                "id": cstr(b[0:24]),
                "name": cstr(b[24:88]),
                "icon": cstr(b[88:152]),
                "first": first,
                "count": count,
                "accent": accent,
                "core": cstr(b[168:232]),
                "ltype": ltype,
            }
        )

    games = []
    off = 24 + ns * SYS_SIZE
    for _ in range(ng):
        b = data[off : off + GAME_SIZE]
        off += GAME_SIZE
        sysidx, flags, cover_off, cover_size = struct.unpack_from("<IIII", b, 0)
        games.append(
            {
                "sys": sysidx,
                "flags": flags,
                "cover_off": cover_off,
                "cover_size": cover_size,
                "title": cstr(b[28:156]),
                "rom": cstr(b[156:412]),
            }
        )
    return ver, systems, games, len(data)


class Check:
    __slots__ = ("path", "need_exec", "status")

    def __init__(self, path: str, need_exec: bool):
        self.path = path
        self.need_exec = need_exec
        self.status = "?"


class Registry:
    def __init__(self):
        self.items: list[Check] = []
        self.by_key: dict[tuple[str, bool], Check] = {}

    def add(self, path: str, need_exec: bool = False) -> Check:
        key = (path, need_exec)
        ch = self.by_key.get(key)
        if ch is None:
            ch = Check(path, need_exec)
            self.items.append(ch)
            self.by_key[key] = ch
        return ch


def shq(s: str) -> str:
    return "'" + s.replace("'", "'\\''") + "'"


def remote_fill(checks: list[Check]) -> None:
    """One SSH round-trip: test -e / -x for every unique path."""
    if not checks:
        return
    lines = ["#!/bin/sh"]
    for i, ch in enumerate(checks):
        p = shq(ch.path)
        lines.append("if [ -e %s ]; then" % p)
        if ch.need_exec:
            lines.append(
                "  if [ -x %s ]; then echo 'V %d OK'; else echo 'V %d NOEXEC'; fi"
                % (p, i, i)
            )
        else:
            lines.append("  echo 'V %d OK'" % i)
        lines.append("else")
        lines.append("  echo 'V %d MISS'" % i)
        lines.append("fi")
    script = "\n".join(lines) + "\n"
    payload = base64.b64encode(script.encode("utf-8")).decode("ascii")
    try:
        rc, out, err = devssh.run(
            "echo %s | base64 -d | sh" % shq(payload), timeout=90
        )
    except Exception as exc:
        raise RuntimeError("SSH failed: %s" % exc) from exc
    seen = 0
    for line in out.splitlines():
        if not line.startswith("V "):
            continue
        parts = line.split()
        if len(parts) != 3:
            continue
        idx, status = int(parts[1]), parts[2]
        if 0 <= idx < len(checks):
            checks[idx].status = status
            seen += 1
    if seen != len(checks) or rc != 0:
        raise RuntimeError(
            "remote check incomplete (rc=%s, %d/%d results)\nstdout:\n%s\nstderr:\n%s"
            % (rc, seen, len(checks), out, err)
        )


def esc_shell(s: str) -> str:
    """Mirror src/ui.c esc_shell(): always wrap in single quotes."""
    return "'" + s.replace("'", "'\\''") + "'"


def check_line(label: str, ch: Check) -> str:
    return "%-14s %-7s %s" % (label, ch.status, ch.path)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument(
        "--games",
        default=str(Path(__file__).resolve().parent.parent / "work" / "games.bin"),
        help="path to games.bin (default: work/games.bin)",
    )
    ap.add_argument(
        "--quiet", action="store_true", help="only print failures and the summary"
    )
    args = ap.parse_args()

    path = Path(args.games)
    try:
        ver, systems, games, size = parse_games(path)
    except Exception as exc:
        print("ERROR: %s" % exc)
        return 2

    print("games.bin : %s (%d bytes, ver %d, %d systems, %d games)"
          % (path, size, ver, len(systems), len(games)))
    print("remote    : %s@%s" % (devssh.USER, devssh.HOST))
    print()

    reg = Registry()
    global_checks = [
        ("RA_launch.sh", reg.add(RA_LAUNCH, need_exec=True)),
        ("retroarch", reg.add(RA_BIN, need_exec=True)),
    ]
    per_system: list[
        tuple[int, dict, list[tuple[str, Check]], Check | None, dict | None]
    ] = []
    warnings: list[str] = []

    for si, s in enumerate(systems):
        lt = s["ltype"]
        core = s["core"]
        checks: list[tuple[str, Check]] = []

        if lt == 1:
            checks.append(("setNDS.sh", reg.add(SET_NDS, need_exec=True)))
            # setNDS.sh does: cd /mnt/vendor/deep/drastic && ./drastic <rom>
            checks.append(("drastic", reg.add(DRASTIC, need_exec=True)))
            warnings.append(
                "%s: ui_launch_game calls '%s <rom>' but the device script expects "
                "'%s run <rom>' (no action without the 'run' subcommand)"
                % (s["id"], SET_NDS, SET_NDS)
            )
        elif lt == 2:
            checks.append(("PPSSPPSDL", reg.add(PPSSPP, need_exec=True)))
        elif lt == 3:
            checks.append(("bash", reg.add(BASH, need_exec=True)))
        elif lt == 6:
            checks.append(("portsCtrl", reg.add(PORTS_CTRL, need_exec=True)))
        else:
            if lt not in (0, 4, 5):
                warnings.append(
                    "%s: unknown ltype=%d, ui_launch_game falls through to RA_launch.sh"
                    % (s["id"], lt)
                )
            if lt in (4, 5):
                warnings.append(
                    "%s: ltype=%d uses the RA_launch.sh fallback (not a dedicated path)"
                    % (s["id"], lt)
                )
            if core:
                cchk = reg.add(CORES + "/" + core)
                checks.append(("core", cchk))
            else:
                warnings.append("%s: ltype=%d has an empty core" % (s["id"], lt))
            checks.append(("RA_launch.sh", reg.add(RA_LAUNCH, need_exec=True)))

        first = None
        romchk = None
        if s["count"] > 0:
            gi = s["first"]
            if 0 <= gi < len(games) and games[gi]["sys"] == si:
                first = games[gi]
            else:
                warnings.append(
                    "%s: system.first=%d does not point at a game of this system"
                    % (s["id"], gi)
                )
            if first is not None and first["rom"]:
                romchk = reg.add(first["rom"])
                checks.append(("first ROM", romchk))
            elif first is not None:
                warnings.append("%s: first game has an empty rom path" % s["id"])
        per_system.append((si, s, checks, romchk, first))

    # Special: game 0 must be the FC 007 title, with the expected command.
    g0 = games[0] if games else None
    s0 = systems[g0["sys"]] if g0 is not None and 0 <= g0["sys"] < len(systems) else None
    game0_checks: list[tuple[str, Check]] = []
    if g0 is not None and s0 is not None:
        game0_checks.append(("RA_launch.sh", reg.add(RA_LAUNCH, need_exec=True)))
        if s0["core"]:
            game0_checks.append(("FC core", reg.add(CORES + "/" + s0["core"])))
        game0_checks.append(("ROM (actual)", reg.add(g0["rom"])))
        if g0["rom"] != EXPECTED_GAME0_ROM:
            game0_checks.append(("ROM (expected)", reg.add(EXPECTED_GAME0_ROM)))
        if g0["title"] != EXPECTED_GAME0_TITLE:
            warnings.append(
                "game 0 title is %r, expected %r" % (g0["title"], EXPECTED_GAME0_TITLE)
            )
        if s0["id"] != "FC":
            warnings.append("game 0 belongs to %s, expected FC" % s0["id"])
        if s0["core"] != EXPECTED_FC_CORE:
            warnings.append(
                "FC core is %r, expected %r" % (s0["core"], EXPECTED_FC_CORE)
            )
    else:
        warnings.append("game 0 missing or points at an invalid system")

    # Single remote batch for every unique path.
    try:
        remote_fill(reg.items)
    except Exception as exc:
        print("ERROR: %s" % exc)
        return 2

    if not args.quiet:
        print("=== global ===")
        for label, ch in global_checks:
            print("  " + check_line(label, ch))
        print()
        print("=== systems ===")
        for si, s, checks, romchk, first in per_system:
            head = "[%2d] %-10s %-14s ltype=%d%s" % (
                si,
                s["id"],
                s["name"],
                s["ltype"],
                ("  core=" + s["core"]) if s["core"] else "",
            )
            print(head)
            bits = ["%s=%s" % (label, ch.status) for label, ch in checks]
            if first is not None:
                bits.append("first=%s" % first["title"])
            print("     " + "  ".join(bits))
            for label, ch in checks:
                if ch.status != "OK":
                    print("     ! " + check_line(label, ch))

        print()
        print("=== game 0 (special) ===")
        if g0 is not None and s0 is not None:
            line = "%s %s %s" % (
                RA_LAUNCH,
                esc_shell(s0["core"]),
                esc_shell(g0["rom"]),
            )
            print("title     : %s (%s)" % (g0["title"], s0["id"]))
            print("next line : %s" % line)
            print("next file :")
            print("  #!/bin/sh")
            print("  export LD_LIBRARY_PATH=/usr/lib32:/usr/lib:/mnt/vendor/lib")
            print("  " + line)
            print("  sync")
            for label, ch in game0_checks:
                print("  " + check_line(label, ch))
        else:
            print("  <game 0 unavailable>")

        if warnings:
            print()
            print("=== warnings ===")
            for w in warnings:
                print("WARN " + w)

    missing = [c for c in reg.items if c.status == "MISS"]
    noexec = [c for c in reg.items if c.status == "NOEXEC"]
    bad = missing + noexec

    print()
    print("=== summary ===")
    print(
        "paths checked: %d  ok: %d  missing: %d  not executable: %d  warnings: %d"
        % (
            len(reg.items),
            len(reg.items) - len(bad),
            len(missing),
            len(noexec),
            len(warnings),
        )
    )
    if bad:
        print("MISSING / UNUSABLE:")
        for ch in bad:
            kind = "MISSING" if ch.status == "MISS" else "NOT EXECUTABLE"
            print("  %-14s %s" % (kind, ch.path))
        print("RESULT: FAIL")
        return 1
    print("RESULT: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
