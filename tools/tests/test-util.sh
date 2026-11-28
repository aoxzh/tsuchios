#!/bin/sh
# src/util.c on the host: path, string, quoting and file edge cases.
# No device, display or qemu needed.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/util_test" \
    "$R/tools/tests/util_test.c" "$R/src/util.c"
"$T/util_test" "$T"
echo "PASS test-util"
