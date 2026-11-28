#!/bin/sh
# Build and run tools/tests/input_after_game_test.c with the host compiler
# (Linux / WSL: needs linux/input.h).
#
#   sh tools/tests/test-input-after-game.sh
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${TMPDIR:-/tmp}/tsuchi-input-after-game
${CC:-cc} -O1 -Wall -Wno-unused-function -Wno-misleading-indentation -Wno-comment -I"$HERE/../../src" -o "$OUT" "$HERE/input_after_game_test.c" "$HERE/../../src/screens.c"
"$OUT"
