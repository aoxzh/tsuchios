#!/bin/sh
# Host check for the launcher 12-hour clock. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/clock_test" \
    "$R/tools/tests/clock_test.c" "$R/src/clockfmt.c" "$R/src/sysconf.c"
"$T/clock_test" "$T"
echo "PASS test-clock"
