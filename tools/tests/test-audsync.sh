#!/bin/sh
# Host check for per-game audio sync. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/audsync_test" \
    "$R/tools/tests/audsync_test.c" "$R/src/audsync.c"
"$T/audsync_test" "$T"
echo "PASS test-audsync"
