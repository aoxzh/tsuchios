#!/bin/sh
# Host check for per-game video smooth. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/vsmooth_test" \
    "$R/tools/tests/vsmooth_test.c" "$R/src/vsmooth.c"
"$T/vsmooth_test" "$T"
echo "PASS test-vsmooth"
