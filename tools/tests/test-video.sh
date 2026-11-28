#!/bin/sh
# Host test for the external video player: command construction, quoting and
# the "no player installed" fallback. No network, no real player.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Wno-format-truncation -I "$R/src" -o "$T/video_test" \
    "$R/tools/tests/video_test.c" "$R/src/video.c" "$R/src/util.c"
"$T/video_test" "$T"
echo "PASS test-video"
