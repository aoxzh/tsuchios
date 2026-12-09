#!/bin/sh
# Host check for the launcher click-sound switch. No audio device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/uisound_test" \
    "$R/tools/tests/uisound_test.c" "$R/src/uisound.c" "$R/src/sysconf.c"
"$T/uisound_test" "$T"
echo "PASS test-uisound"
