#!/bin/sh
# Host check for confirm-before-launch. No display.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/launchask_test" \
    "$R/tools/tests/launchask_test.c" "$R/src/launchask.c" "$R/src/sysconf.c"
"$T/launchask_test" "$T"
# ui_launch_path must not clear confirm_skip before handing a library ROM
# to ui_launch_game. That clear made boot_last=1 + confirm_launch=1 stop
# on the dialog, and made 最近加入 / 目录 ask twice.
python3 - "$R/src/ui.c" <<'PY'
import pathlib, sys
text = pathlib.Path(sys.argv[1]).read_text()
start = text.find("void ui_launch_path(")
end = text.find("\nstatic void launch_prepared(", start)
if start < 0 or end < 0:
    raise SystemExit("cannot find ui_launch_path")
body = text[start:end]
game = body.find("ui_launch_game(")
clear = body.find("confirm_skip=0", game)
# The only clear after the hand-off is for a path that is not in the library.
if game < 0 or clear < 0:
    raise SystemExit("ui_launch_path clears confirm_skip before ui_launch_game")
between = body[body.find("game_find_rom"):game]
if "confirm_skip=0" in between:
    raise SystemExit("ui_launch_path clears confirm_skip before ui_launch_game")
print("launch path keeps the confirm skip")
PY
echo "PASS test-launchask"
