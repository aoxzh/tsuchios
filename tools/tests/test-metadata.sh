#!/bin/sh
# src/metadata.c on the host: EmulationStation gamelist.xml, entities, sidecar
# descriptions, local Imgs screenshots and the empty case.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Wno-format-truncation -I "$R/src" -o "$T/metadata_test" \
    "$R/tools/tests/metadata_test.c" "$R/src/metadata.c" "$R/src/util.c"
"$T/metadata_test" "$T"
echo "PASS test-metadata"
