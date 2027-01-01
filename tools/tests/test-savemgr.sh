#!/bin/sh
# src/savemgr.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/savemgr_test" \
    "$R/tools/tests/savemgr_test.c" "$R/src/savemgr.c" "$R/src/util.c"
"$T/savemgr_test" "$T"
echo "PASS test-savemgr"
