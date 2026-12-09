#!/bin/sh
# Host check for per-game swap interval. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/vswap_test" \
    "$R/tools/tests/vswap_test.c" "$R/src/vswap.c"
"$T/vswap_test" "$T"
echo "PASS test-vswap"
