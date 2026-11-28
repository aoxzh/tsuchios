#!/bin/sh
# collections.c on the host: create, membership, removal, save/reload, limit.
# No device, display or qemu needed.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/cfg"
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -I "$R/src" -o "$T/collections_test" \
    "$R/tools/tests/collections_test.c" "$R/src/collections.c"
"$T/collections_test" "$T/cfg"
echo "PASS test-collections"
