#!/bin/sh
# Host check for names inside one playlist. No display or device.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/tracks_test" \
    "$R/tools/tests/tracks_test.c" "$R/src/playlist.c" "$R/src/util.c" "$R/src/browse.c"
"$T/tracks_test" "$T"
echo "PASS test-tracks"
