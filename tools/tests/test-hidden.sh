#!/bin/sh
# src/hidden.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/hidden_test" \
    "$R/tools/tests/hidden_test.c" "$R/src/hidden.c"
"$T/hidden_test" "$T"
echo "PASS test-hidden"
