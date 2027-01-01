#!/bin/sh
# src/webdash.c on the host: status JSON and the loopback page.
# No device, display or qemu needed.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
$CC -O1 -Wall -Wextra -Werror -I "$R/src" -o "$T/webdash_test" \
    "$R/tools/tests/webdash_test.c" "$R/src/webdash.c" "$R/src/tasks.c" "$R/src/backups.c" "$R/src/browse.c" \
    "$R/src/activity.c" "$R/src/savescan.c" "$R/src/util.c" "$R/src/dupes.c" "$R/src/alpha.c" \
    "$R/src/playlist.c" "$R/src/scale.c" "$R/src/iscale.c" "$R/src/amute.c" \
    "$R/src/vsmooth.c" "$R/src/rewind.c" "$R/src/ffwd.c" "$R/src/gvol.c" "$R/src/aspect.c" "$R/src/rotate.c" "$R/src/ahead.c" "$R/src/fdelay.c" "$R/src/asave.c" "$R/src/crop.c" "$R/src/latency.c" "$R/src/vsync.c" "$R/src/audsync.c" "$R/src/bfi.c" "$R/src/rstep.c" "$R/src/ffskip.c" "$R/src/hsync.c" "$R/src/arate.c" "$R/src/chain.c" "$R/src/sindex.c" "$R/src/skew.c" "$R/src/sram.c" "$R/src/vswap.c" "$R/src/ipoll.c" "$R/src/rbuf.c" "$R/src/resamp.c" "$R/src/mlat.c" "$R/src/tper.c" "$R/src/rctl.c" "$R/src/fdauto.c" "$R/src/tmode.c" "$R/src/clockfmt.c" \
    "$R/src/sysconf.c" "$R/src/bios.c" "$R/src/sidecar.c" "$R/src/added.c" "$R/src/bootlast.c" "$R/src/hidden.c" \
    "$R/src/overrides.c" "$R/src/batlow.c" "$R/src/patches.c" "$R/src/uisound.c" \
    "$R/src/dispname.c" "$R/src/shots.c" "$R/src/counts.c" "$R/src/launchask.c" \
    "$R/src/cheats.c" "$R/src/zones.c" "$R/src/device.c" "$R/src/cheevos.c" "$R/src/netplay.c"
"$T/webdash_test" "$T"
echo "PASS test-webdash"
