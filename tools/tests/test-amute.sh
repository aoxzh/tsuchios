#!/bin/sh
# Host check for per-game audio mute. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/amute_test" \
    "$R/tools/tests/amute_test.c" "$R/src/amute.c"
"$T/amute_test" "$T"
echo "PASS test-amute"
