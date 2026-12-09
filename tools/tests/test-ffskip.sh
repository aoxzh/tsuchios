#!/bin/sh
# Host check for per-game fast-forward frame skip. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/ffskip_test" \
    "$R/tools/tests/ffskip_test.c" "$R/src/ffskip.c"
"$T/ffskip_test" "$T"
echo "PASS test-ffskip"
