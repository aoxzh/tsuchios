#!/bin/sh
# src/bootlast.c on the host. No display or device.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/bootlast_test" \
    "$R/tools/tests/bootlast_test.c" "$R/src/bootlast.c" "$R/src/hidden.c" "$R/src/sysconf.c"
"$T/bootlast_test" "$T"
# The setting itself: default off, and 1 survives a reload.
python3 - "$T" "$R" <<'PY'
import os, subprocess, sys, textwrap, tempfile
root, repo = sys.argv[1], sys.argv[2]
src = os.path.join(root, "boot_setting.c")
open(src, "w").write(textwrap.dedent("""
    #include "tsuchi.h"
    #include <stdio.h>
    int main(int argc, char **argv) {
        (void)argc;
        sysconf_load(argv[1]);
        if (sysconf_get(SC_BOOT_LAST) != 0) return 1;
        if (sysconf_key("boot_last") != SC_BOOT_LAST) return 2;
        sysconf_set(SC_BOOT_LAST, 1);
        if (sysconf_save(argv[1]) != 0) return 3;
        sysconf_load(argv[1]);
        if (sysconf_get(SC_BOOT_LAST) != 1) return 4;
        if (!boot_last_on(sysconf_get(SC_BOOT_LAST))) return 5;
        return 0;
    }
"""))
exe = os.path.join(root, "boot_setting")
subprocess.check_call(["cc", "-O1", "-Wall", "-Wextra", "-Werror", "-I", os.path.join(repo, "src"),
                       "-o", exe, src, os.path.join(repo, "src/sysconf.c"), os.path.join(repo, "src/bootlast.c"),
                       os.path.join(repo, "src/hidden.c")])
cfg = os.path.join(root, "cfg")
os.mkdir(cfg)
subprocess.check_call([exe, cfg])
PY
echo "PASS test-bootlast"
