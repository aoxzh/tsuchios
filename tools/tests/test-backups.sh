#!/bin/sh
# src/backups.c on the host. No device or qemu.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/bak"
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/backups_test" \
    "$R/tools/tests/backups_test.c" "$R/src/backups.c"
"$T/backups_test" "$T/bak"
echo "PASS test-backups"
