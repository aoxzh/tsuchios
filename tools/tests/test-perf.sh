#!/bin/sh
# Host benchmark for name-sort prefold and playlist hashing.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O2 -Wall -Wextra -Werror -I "$R/src" -o "$T/perf_test" \
    "$R/tools/tests/perf_test.c" "$R/src/alpha.c"
"$T/perf_test"
echo "PASS test-perf"
