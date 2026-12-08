#!/bin/sh
# Host check for per-game max frame latency. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/mlat_test" \
    "$R/tools/tests/mlat_test.c" "$R/src/mlat.c"
"$T/mlat_test" "$T"
echo "PASS test-mlat"
