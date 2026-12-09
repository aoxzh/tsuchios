#!/bin/sh
# Host check for IPS/BPS files beside ROMs. The files are empty markers.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/patches_test" \
    "$R/tools/tests/patches_test.c" "$R/src/patches.c" "$R/src/browse.c" "$R/src/util.c"
"$T/patches_test" "$T"
echo "PASS test-patches"
