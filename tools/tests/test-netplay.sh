#!/bin/sh
# src/netplay.c, osctl netplay CLI, and play.sh -H / -C integration on the host.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T" /tmp/tsuchi-netplay.cfg' EXIT

cc -O1 -Wall -Wextra -Werror -I"$R/src" \
    "$R/tools/tests/netplay_test.c" "$R/src/netplay.c" \
    -o "$T/netplay_test"
"$T/netplay_test"

CFG="$T/cfg"
mkdir -p "$CFG"
OUT=$(TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" netplay status)
echo "$OUT" | grep -q '"mode":"off"'

CARD="$T/card"
mkdir -p "$CARD/System" "$CARD/stock/deep/retro/cores" "$CARD/Roms/GBA" "$CARD/Saves"
cp "$R/tools/baseos/System/play.sh" "$CARD/System/play.sh"
printf '#!/bin/sh\nexit 0\n' > "$CARD/stock/deep/retro/retroarch"
chmod +x "$CARD/stock/deep/retro/retroarch"
: > "$CARD/stock/deep/retro/cores/mgba_libretro.so"
printf '#!/bin/sh\necho "RUN_ARGS: $*" > "%s/run.args"\n' "$T" > "$CARD/stock/run.sh"
chmod +x "$CARD/stock/run.sh"
printf 'rom' > "$CARD/Roms/GBA/test.gba"

# Host mode via osctl + play.sh
TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" netplay port 55436 >/dev/null
TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" netplay nick "PlayerOne" >/dev/null
OUT=$(TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" netplay host)
echo "$OUT" | grep -q '"mode":"host"'
TSUCHI_CONFIG="$CFG" TSUCHI_HUD=0 sh "$CARD/System/play.sh" GBA mgba "$CARD/Roms/GBA/test.gba"
grep -q -- '-H --port 55436 --nick PlayerOne' "$T/run.args"
grep -q '/tmp/tsuchi-netplay.cfg' "$T/run.args"

# Client mode via osctl + play.sh
OUT=$(TSUCHI_CONFIG="$CFG" sh "$R/os/overlay/usr/bin/osctl" netplay client 192.0.2.42)
echo "$OUT" | grep -q '"mode":"client"'
TSUCHI_CONFIG="$CFG" TSUCHI_HUD=0 sh "$CARD/System/play.sh" GBA mgba "$CARD/Roms/GBA/test.gba"
grep -q -- '-C 192.0.2.42 --port 55436 --nick PlayerOne' "$T/run.args"

echo "PASS test-netplay"
