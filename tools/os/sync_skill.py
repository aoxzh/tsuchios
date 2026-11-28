#!/usr/bin/env python3
"""Build the Claude Code skill from the device's own agent manual.

The device prints `os/overlay/usr/share/os/AGENTS.md` with `osctl agents`.
This script prepends the skill frontmatter and demotes the manual's headings
one level, so the two documents cannot disagree.

  python tools/os/sync_skill.py           # rewrite the skill
  python tools/os/sync_skill.py --check   # exit 1 when the committed skill is stale
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = ROOT / "tools" / "os" / "skill-header.md"
MANUAL = ROOT / "os" / "overlay" / "usr" / "share" / "os" / "AGENTS.md"
OUT = ROOT / ".claude" / "skills" / "tsuchi-device" / "SKILL.md"


def build() -> str:
    header = HEADER.read_text(encoding="utf-8")
    lines = MANUAL.read_text(encoding="utf-8").splitlines(keepends=True)
    if lines:
        if lines[0].startswith("# "):
            lines[0] = "## " + lines[0][2:]
        for index in range(1, len(lines)):
            if lines[index].startswith("## "):
                lines[index] = "### " + lines[index][3:]
    return header + "".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the skill is stale")
    args = parser.parse_args()

    expected = build()
    if args.check:
        actual = OUT.read_text(encoding="utf-8") if OUT.exists() else ""
        if actual != expected:
            print("skill is stale: run sh tools/os/sync-skill.sh", file=sys.stderr)
            return 1
        print("skill up to date")
        return 0

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(expected, encoding="utf-8", newline="")
    print(f"wrote {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
