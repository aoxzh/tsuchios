#!/bin/sh
# Host check for per-game save-slot advance. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/sindex_test" \
    "$R/tools/tests/sindex_test.c" "$R/src/sindex.c"
"$T/sindex_test" "$T"
echo "PASS test-sindex"
