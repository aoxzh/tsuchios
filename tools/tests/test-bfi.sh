#!/bin/sh
# Host check for per-game black frame insertion. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/bfi_test" \
    "$R/tools/tests/bfi_test.c" "$R/src/bfi.c"
"$T/bfi_test" "$T"
echo "PASS test-bfi"
