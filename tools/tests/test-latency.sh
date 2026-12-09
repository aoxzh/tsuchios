#!/bin/sh
# Host check for per-game audio latency. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/latency_test" \
    "$R/tools/tests/latency_test.c" "$R/src/latency.c"
"$T/latency_test" "$T"
echo "PASS test-latency"
