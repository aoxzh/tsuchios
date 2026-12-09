#!/bin/sh
# Host check for per-game fast-forward ratio. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/ffwd_test" \
    "$R/tools/tests/ffwd_test.c" "$R/src/ffwd.c"
"$T/ffwd_test" "$T"
echo "PASS test-ffwd"
