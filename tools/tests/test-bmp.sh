#!/bin/sh
# save_bmp header writes, including under UBSan when the compiler has it.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
SAN=
if echo 'int main(void){return 0;}' | $CC -fsanitize=undefined -x c - -o "$T/san" 2>/dev/null; then
    SAN="-fsanitize=undefined"
fi
$CC -O1 -w $SAN -I "$R/src" -c "$R/src/gfx.c" -o "$T/gfx.o"
$CC -O1 -Wall -Wextra -Werror $SAN -I "$R/src" -c "$R/tools/tests/bmp_test.c" -o "$T/bmp_test.o"
$CC $SAN -o "$T/bmp_test" "$T/bmp_test.o" "$T/gfx.o" -lm -lpthread
"$T/bmp_test" "$T"
echo "PASS test-bmp"
