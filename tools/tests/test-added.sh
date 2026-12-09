#!/bin/sh
# Host check for ROM file times. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/added_test" \
    "$R/tools/tests/added_test.c" "$R/src/added.c" "$R/src/browse.c"
"$T/added_test" "$T"
echo "PASS test-added"
