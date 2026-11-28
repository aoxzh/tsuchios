#!/usr/bin/env python3
"""WordCraft — StockOS MOD entry point.

The launcher runs `python3 main.py` with the app directory as CWD, exactly like
the bundled Clock app.  Everything else lives in the `wordcraft` package.
"""

from __future__ import annotations

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from wordcraft.main import main  # noqa: E402

if __name__ == "__main__":
    main()
