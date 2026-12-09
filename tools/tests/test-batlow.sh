#!/bin/sh
# Host check for the launcher low-battery tint. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/batlow_test" \
    "$R/tools/tests/batlow_test.c" "$R/src/batlow.c" "$R/src/sysconf.c"
"$T/batlow_test" "$T"
echo "PASS test-batlow"
