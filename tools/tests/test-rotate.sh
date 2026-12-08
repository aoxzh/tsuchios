#!/bin/sh
# Host check for per-game rotation. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/rotate_test" \
    "$R/tools/tests/rotate_test.c" "$R/src/rotate.c"
"$T/rotate_test" "$T"
echo "PASS test-rotate"
