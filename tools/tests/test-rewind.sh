#!/bin/sh
# Host check for per-game rewind. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/rewind_test" \
    "$R/tools/tests/rewind_test.c" "$R/src/rewind.c"
"$T/rewind_test" "$T"
echo "PASS test-rewind"
