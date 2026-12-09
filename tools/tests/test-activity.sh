#!/bin/sh
# src/activity.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/activity_test" \
    "$R/tools/tests/activity_test.c" "$R/src/activity.c"
"$T/activity_test" "$T"
echo "PASS test-activity"
