#!/bin/sh
# src/dupes.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/dupes_test" \
    "$R/tools/tests/dupes_test.c" "$R/src/dupes.c" "$R/src/browse.c" "$R/src/alpha.c" "$R/src/util.c"
"$T/dupes_test" "$T"
echo "PASS test-dupes"
