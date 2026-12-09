#!/bin/sh
# Host check for per-game audio resampler. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/resamp_test" \
    "$R/tools/tests/resamp_test.c" "$R/src/resamp.c"
"$T/resamp_test" "$T"
echo "PASS test-resamp"
