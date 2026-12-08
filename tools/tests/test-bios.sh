#!/bin/sh
# Host check for the BIOS report. No display, device, or BIOS image.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/bios_test" \
    "$R/tools/tests/bios_test.c" "$R/src/bios.c"
"$T/bios_test" "$T"
echo "PASS test-bios"
