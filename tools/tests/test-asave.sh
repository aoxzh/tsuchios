#!/bin/sh
# Host check for per-game auto save and load. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/asave_test" \
    "$R/tools/tests/asave_test.c" "$R/src/asave.c"
"$T/asave_test" "$T"
echo "PASS test-asave"
