#!/bin/sh
# src/vthread.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/vthread_test" \
    "$R/tools/tests/vthread_test.c" "$R/src/vthread.c"
"$T/vthread_test" "$T"
echo "PASS test-vthread"
