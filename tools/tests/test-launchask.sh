#!/bin/sh
# Host check for confirm-before-launch. No display.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/launchask_test" \
    "$R/tools/tests/launchask_test.c" "$R/src/launchask.c" "$R/src/sysconf.c"
"$T/launchask_test" "$T"
echo "PASS test-launchask"
