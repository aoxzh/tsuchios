#!/bin/sh
# src/savescan.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/savescan_test" \
    "$R/tools/tests/savescan_test.c" "$R/src/savescan.c" "$R/src/util.c"
"$T/savescan_test" "$T"
echo "PASS test-savescan"
