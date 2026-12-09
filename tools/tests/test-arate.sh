#!/bin/sh
# Host check for per-game audio output rate. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/arate_test" \
    "$R/tools/tests/arate_test.c" "$R/src/arate.c"
"$T/arate_test" "$T"
echo "PASS test-arate"
