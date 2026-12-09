#!/bin/sh
# Host check for per-game volume offset. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/gvol_test" \
    "$R/tools/tests/gvol_test.c" "$R/src/gvol.c"
"$T/gvol_test" "$T"
echo "PASS test-gvol"
