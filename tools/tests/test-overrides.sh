#!/bin/sh
# Host check for per-game core overrides. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/overrides_test" \
    "$R/tools/tests/overrides_test.c" "$R/src/overrides.c"
"$T/overrides_test" "$T"
echo "PASS test-overrides"
