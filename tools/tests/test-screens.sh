#!/bin/sh
# src/screens.c on the host: every page has a unique name, remote pages
# round-trip, aliases work, and unknown pages are refused.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/screens_test" \
    "$R/tools/tests/screens_test.c" "$R/src/screens.c"
"$T/screens_test"
echo "PASS test-screens"
