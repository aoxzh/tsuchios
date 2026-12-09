#!/bin/sh
# Host check for src/iscale.c. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/iscale_test" \
    "$R/tools/tests/iscale_test.c" "$R/src/iscale.c"
"$T/iscale_test" "$T"
echo "PASS test-iscale"
