#!/bin/sh
# src/reset.c on the host. No device or qemu.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/cfg"
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/reset_test" \
    "$R/tools/tests/reset_test.c" "$R/src/reset.c"
"$T/reset_test" "$T/cfg"
echo "PASS test-reset"
