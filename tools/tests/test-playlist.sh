#!/bin/sh
# src/playlist.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/playlist_test" \
    "$R/tools/tests/playlist_test.c" "$R/src/playlist.c" "$R/src/browse.c" "$R/src/util.c"
"$T/playlist_test" "$T"
echo "PASS test-playlist"
