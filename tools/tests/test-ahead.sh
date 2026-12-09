#!/bin/sh
# Host check for per-game run-ahead. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/ahead_test" \
    "$R/tools/tests/ahead_test.c" "$R/src/ahead.c"
"$T/ahead_test" "$T"
echo "PASS test-ahead"
