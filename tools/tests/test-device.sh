#!/bin/sh
# H700 device profile parsing across BaseOS targets (src/device.c).
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/device_test" \
    "$R/tools/tests/device_test.c" "$R/src/device.c"
"$T/device_test" "$T"
echo "PASS test-device"
