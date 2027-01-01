#!/bin/sh
# src/cheevos.c, play.sh cheevos.conf hook, and osctl cheevos on the host.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T" /tmp/tsuchi-cheevos.cfg' EXIT

cc -O1 -Wall -Wextra -Werror -I"$R/src" \
    "$R/tools/tests/cheevos_test.c" "$R/src/cheevos.c" \
    -o "$T/cheevos_test"
"$T/cheevos_test"

# Test osctl cheevos CLI (status, user, pass, hardcore, on/off, redaction)
CFG="$T/cfg"
mkdir -p "$CFG"
OUT=$(TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" cheevos status)
echo "$OUT" | grep -q '"enable":false'
TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" cheevos user "alice" >/dev/null
TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" cheevos pass "hunter2" >/dev/null
TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" cheevos hardcore 1 >/dev/null
OUT=$(TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" cheevos on)
echo "$OUT" | grep -q '"enable":true'
echo "$OUT" | grep -q '"hardcore":true'
echo "$OUT" | grep -q '"username":"alice"'
echo "$OUT" | grep -q '"has_password":true'
! echo "$OUT" | grep -q 'hunter2'

# Test play.sh reading cheevos.conf and generating 0600 /tmp/tsuchi-cheevos.cfg
CARD="$T/card"
mkdir -p "$CARD/System" "$CARD/stock/deep/retro/cores" "$CARD/Roms/GBA" "$CARD/Saves"
cp "$R/tools/baseos/System/play.sh" "$CARD/System/play.sh"
printf '#!/bin/sh\nexit 0\n' > "$CARD/stock/deep/retro/retroarch"
chmod +x "$CARD/stock/deep/retro/retroarch"
: > "$CARD/stock/deep/retro/cores/mgba_libretro.so"
printf '#!/bin/sh\necho "RUN_ARGS: $*" > "%s/run.args"\n' "$T" > "$CARD/stock/run.sh"
chmod +x "$CARD/stock/run.sh"
printf 'rom' > "$CARD/Roms/GBA/test.gba"

TSUCHI_CONFIG="$CFG" TSUCHI_HUD=0 sh "$CARD/System/play.sh" GBA mgba "$CARD/Roms/GBA/test.gba"
grep -q '/tmp/tsuchi-cheevos.cfg' "$T/run.args"
grep -q 'cheevos_enable = "true"' /tmp/tsuchi-cheevos.cfg
grep -q 'cheevos_username = "alice"' /tmp/tsuchi-cheevos.cfg
grep -q 'cheevos_hardcore_mode_enable = "true"' /tmp/tsuchi-cheevos.cfg
# Password must never appear in play log
! grep -q 'hunter2' "$CARD/tsuchi-play.log"

echo "PASS test-cheevos"
