#!/bin/sh
# src/pick.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/pick_test" \
    "$R/tools/tests/pick_test.c" "$R/src/pick.c"
"$T/pick_test"
echo "PASS test-pick"
