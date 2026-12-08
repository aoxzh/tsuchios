#!/bin/sh
# Host check for per-game frame delay. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/fdelay_test" \
    "$R/tools/tests/fdelay_test.c" "$R/src/fdelay.c"
"$T/fdelay_test" "$T"
echo "PASS test-fdelay"
