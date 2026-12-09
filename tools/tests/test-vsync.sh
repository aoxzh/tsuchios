#!/bin/sh
# Host check for per-game vertical sync. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/vsync_test" \
    "$R/tools/tests/vsync_test.c" "$R/src/vsync.c"
"$T/vsync_test" "$T"
echo "PASS test-vsync"
