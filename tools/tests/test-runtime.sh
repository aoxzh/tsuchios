#!/bin/sh
# Host check for src/runtime.c and bash syntax of make_runtime.sh / run.sh.
set -eu
R=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/runtime_test" \
    "$R/tools/tests/runtime_test.c" "$R/src/runtime.c"
"$T/runtime_test" "$T"
bash -n "$R/tools/stock/make_runtime.sh"
sh -n "$R/tools/stock/run.sh"
sh -n "$R/os/overlay/usr/sbin/frontend-session"
echo "PASS test-runtime"
