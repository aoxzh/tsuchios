#!/bin/sh
# Host check for the settings time-zone list. No device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/zones_test" \
    "$R/tools/tests/zones_test.c" "$R/src/zones.c"
"$T/zones_test"
echo "PASS test-zones"
