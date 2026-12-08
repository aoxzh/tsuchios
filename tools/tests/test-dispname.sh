#!/bin/sh
# Host check for the file-name display switch. No display.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/dispname_test" \
    "$R/tools/tests/dispname_test.c" "$R/src/dispname.c" "$R/src/sysconf.c"
"$T/dispname_test" "$T"
echo "PASS test-dispname"
