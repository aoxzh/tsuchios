#!/bin/sh
# src/gov.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/gov_test" \
    "$R/tools/tests/gov_test.c" "$R/src/gov.c"
"$T/gov_test" "$T"
echo "PASS test-gov"
