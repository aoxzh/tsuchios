#!/usr/bin/env python3
"""WordCraft entry point."""

from __future__ import annotations

import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))


def main() -> None:
    if "--preview" in sys.argv:
        from wordcraft.preview import main as make_previews
        make_previews()
        return
    from wordcraft.app import App
    App().run()


if __name__ == "__main__":
    main()
