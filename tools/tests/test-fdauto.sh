#!/bin/sh
# Host check for per-game automatic frame delay. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/fdauto_test" \
    "$R/tools/tests/fdauto_test.c" "$R/src/fdauto.c"
"$T/fdauto_test" "$T"
echo "PASS test-fdauto"
