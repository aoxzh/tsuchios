#!/bin/sh
# Host check for per-game hard sync. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/hsync_test" \
    "$R/tools/tests/hsync_test.c" "$R/src/hsync.c"
"$T/hsync_test" "$T"
echo "PASS test-hsync"
