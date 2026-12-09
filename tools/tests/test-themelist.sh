#!/bin/sh
# src/themelist.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/themelist_test" \
    "$R/tools/tests/themelist_test.c" "$R/src/themelist.c"
"$T/themelist_test" "$T"
echo "PASS test-themelist"
