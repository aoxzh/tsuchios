#!/bin/sh
# src/tasks.c on the host: config check and the two cache clears.
# No device, display or qemu needed.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/cfg"
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/tasks_test" \
    "$R/tools/tests/tasks_test.c" "$R/src/tasks.c" "$R/src/backups.c"
"$T/tasks_test" "$T/cfg"
echo "PASS test-tasks"
