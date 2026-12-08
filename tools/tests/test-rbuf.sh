#!/bin/sh
# Host check for per-game rewind buffer size. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/rbuf_test" \
    "$R/tools/tests/rbuf_test.c" "$R/src/rbuf.c"
"$T/rbuf_test" "$T"
echo "PASS test-rbuf"
