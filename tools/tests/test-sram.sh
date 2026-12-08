#!/bin/sh
# Host check for per-game SRAM autosave interval. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/sram_test" \
    "$R/tools/tests/sram_test.c" "$R/src/sram.c"
"$T/sram_test" "$T"
echo "PASS test-sram"
