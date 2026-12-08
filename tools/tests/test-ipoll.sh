#!/bin/sh
# Host check for per-game input poll timing. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/ipoll_test" \
    "$R/tools/tests/ipoll_test.c" "$R/src/ipoll.c"
"$T/ipoll_test" "$T"
echo "PASS test-ipoll"
