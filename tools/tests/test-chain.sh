#!/bin/sh
# Host check for per-game swapchain image count. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/chain_test" \
    "$R/tools/tests/chain_test.c" "$R/src/chain.c"
"$T/chain_test" "$T"
echo "PASS test-chain"
