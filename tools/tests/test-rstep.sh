#!/bin/sh
# Host check for per-game rewind step. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/rstep_test" \
    "$R/tools/tests/rstep_test.c" "$R/src/rstep.c"
"$T/rstep_test" "$T"
echo "PASS test-rstep"
