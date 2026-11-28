#!/bin/sh
# Letterbox geometry for every supported panel, without a framebuffer.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/scale_test" \
    "$R/tools/tests/scale_test.c" "$R/src/scale.c"
"$T/scale_test"
echo "PASS test-scale"
