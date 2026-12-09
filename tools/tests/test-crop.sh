#!/bin/sh
# Host check for per-game overscan crop. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/crop_test" \
    "$R/tools/tests/crop_test.c" "$R/src/crop.c"
"$T/crop_test" "$T"
echo "PASS test-crop"
