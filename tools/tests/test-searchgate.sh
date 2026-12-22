#!/bin/sh
# Search follows hide and favourites-only. No display.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/searchgate_test" \
    "$R/tools/tests/searchgate_test.c" "$R/src/searchgate.c"
"$T/searchgate_test"
echo "PASS test-searchgate"
