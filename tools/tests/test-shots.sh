#!/bin/sh
# Host check for the screenshot list. The files are markers, not images.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/shots_test" \
    "$R/tools/tests/shots_test.c" "$R/src/shots.c"
"$T/shots_test" "$T"
echo "PASS test-shots"
