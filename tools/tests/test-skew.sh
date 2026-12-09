#!/bin/sh
# Host check for per-game audio timing skew. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/skew_test" \
    "$R/tools/tests/skew_test.c" "$R/src/skew.c"
"$T/skew_test" "$T"
echo "PASS test-skew"
