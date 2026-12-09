#!/bin/sh
# src/browse.c and src/pmcheck.c on the host.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/roms" "$T/root"
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/browse_test" \
    "$R/tools/tests/browse_test.c" "$R/src/browse.c"
"$T/browse_test" "$T/roms"
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/pmcheck_test" \
    "$R/tools/tests/pmcheck_test.c" "$R/src/pmcheck.c"
"$T/pmcheck_test" "$T/root"
echo "PASS test-browse"
