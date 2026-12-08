#!/bin/sh
# Host check for per-game aspect ratio. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/aspect_test" \
    "$R/tools/tests/aspect_test.c" "$R/src/aspect.c"
"$T/aspect_test" "$T"
echo "PASS test-aspect"
