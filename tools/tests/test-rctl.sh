#!/bin/sh
# Host check for per-game dynamic rate control. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/rctl_test" \
    "$R/tools/tests/rctl_test.c" "$R/src/rctl.c"
"$T/rctl_test" "$T"
echo "PASS test-rctl"
