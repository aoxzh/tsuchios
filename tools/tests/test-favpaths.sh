#!/bin/sh
# src/favpaths.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/favpaths_test" \
    "$R/tools/tests/favpaths_test.c" "$R/src/favpaths.c"
"$T/favpaths_test" "$T"
echo "PASS test-favpaths"
