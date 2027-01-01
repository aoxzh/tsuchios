#!/bin/sh
# src/m3u.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/m3u_test" \
    "$R/tools/tests/m3u_test.c" "$R/src/m3u.c" "$R/src/util.c"
"$T/m3u_test" "$T"
echo "PASS test-m3u"
