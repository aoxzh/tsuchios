#!/bin/sh
# Host check for per-game turbo period. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/tper_test" \
    "$R/tools/tests/tper_test.c" "$R/src/tper.c"
"$T/tper_test" "$T"
echo "PASS test-tper"
