#!/bin/sh
# src/alpha.c on the host: pinyin buckets, name order, letter seek, search aliases.
# No device, display or qemu needed.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/alpha_test" \
    "$R/tools/tests/alpha_test.c" "$R/src/alpha.c"
"$T/alpha_test"
echo "PASS test-alpha"
