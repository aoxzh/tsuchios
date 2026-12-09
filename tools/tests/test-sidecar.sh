#!/bin/sh
# Host check for ROMs that have no sidecar image. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/sidecar_test" \
    "$R/tools/tests/sidecar_test.c" "$R/src/sidecar.c" "$R/src/browse.c" "$R/src/util.c"
"$T/sidecar_test" "$T"
echo "PASS test-sidecar"
