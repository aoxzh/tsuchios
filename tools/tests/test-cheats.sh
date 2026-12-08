#!/bin/sh
# Host check for .cht files beside ROMs. The file body is not reported.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/cheats_test" \
    "$R/tools/tests/cheats_test.c" "$R/src/cheats.c" "$R/src/browse.c" "$R/src/util.c"
"$T/cheats_test" "$T"
echo "PASS test-cheats"
