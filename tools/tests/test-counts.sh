#!/bin/sh
# Host check for per-system ROM counts. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/counts_test" \
    "$R/tools/tests/counts_test.c" "$R/src/counts.c" "$R/src/browse.c"
"$T/counts_test" "$T"
echo "PASS test-counts"
