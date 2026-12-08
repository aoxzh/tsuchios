#!/bin/sh
# Host check for per-game turbo mode. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/tmode_test" \
    "$R/tools/tests/tmode_test.c" "$R/src/tmode.c"
"$T/tmode_test" "$T"
echo "PASS test-tmode"
