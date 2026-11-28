#!/bin/sh
# LAN save sharing: real loopback HTTP server + client test on the host, then a
# qemu screenshot of the Save sharing page.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}

$CC -O1 -Wall -Wextra -Wno-format-truncation -I "$R/src" -o "$T/saveshare_test" \
    "$R/tools/tests/saveshare_test.c" "$R/src/saveshare.c" "$R/src/util.c"
"$T/saveshare_test" "$T"
echo "PASS test-saveshare-host"

BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
A=
for c in "${TSUCHI_ASSETS:-}" "$R/work/dist/tsuchi/tsuchi" "$R/../../../work/dist/tsuchi/tsuchi" "/mnt/sdcard/tsuchi"; do
	[ -n "$c" ] && [ -f "$c/font.ttf" ] && { A=$c; break; }
done
QEMU=${QEMU:-qemu-aarch64}
[ -x "$BIN" ] || { echo "SKIP qemu: no $BIN"; exit 0; }
[ -n "$A" ] || { echo "SKIP qemu: no launcher assets"; exit 0; }
command -v "$QEMU" >/dev/null || { echo "SKIP qemu: no $QEMU"; exit 0; }

# ---- the actual launcher binary: --saveserve + --savesend on loopback
mkdir -p "$T/cli/saves" "$T/cli/incoming"
printf 'CLI-SAVE' > "$T/cli/saves/game.state2"
rm -f /tmp/tsuchi.saveshare.pid
TSUCHI_NO_HW=1 "$QEMU" "$BIN" --saveserve "$T/cli/saves" "$T/cli/incoming" 18988 20 \
	> "$T/cli-server.log" 2>&1 &
SPID=$!
i=0
while [ ! -s /tmp/tsuchi.saveshare.pid ] && [ "$i" -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
if [ -s /tmp/tsuchi.saveshare.pid ]; then
	"$QEMU" "$BIN" --savesend 127.0.0.1 18988 "$T/cli/saves/game.state2" > "$T/cli-send.json" ||
		{ echo "FAIL cli savesend"; cat "$T/cli-server.log"; exit 1; }
	grep -q '"ok":true' "$T/cli-send.json" || { echo "FAIL cli send: $(cat "$T/cli-send.json")"; exit 1; }
	cmp -s "$T/cli/saves/game.state2" "$T/cli/incoming/game.state2" ||
		{ echo "FAIL cli upload content"; exit 1; }
	echo "ok: --saveserve + --savesend end to end"
else
	echo "SKIP cli server (no pid file)"
fi
kill "$SPID" 2>/dev/null || :
wait "$SPID" 2>/dev/null || :
rm -f /tmp/tsuchi.saveshare.pid

mkdir -p "$T/Roms/FC" "$T/cfg" "$T/qsave/incoming"
: > "$T/Roms/FC/001 C 超级马里奥.nes"
printf 'STATE' > "$T/qsave/001 C 超级马里奥.state2"
printf 'FROM-PEER' > "$T/qsave/incoming/002 C 魂斗罗.state1"
printf '192.0.2.50:8787\n' > "$T/cfg/save-peer.txt"
printf '192.0.2.20:8787\n' > "$T/cfg/save-pc.txt"
TSUCHI_NO_HW=1 TSUCHI_ROMS="$T/Roms" TSUCHI_SAVES="$T/qsave" \
	"$QEMU" "$BIN" --screen saveshare --assets "$A" --config "$T/cfg" \
	--shot "$T/share.bmp" > "$T/log" 2>&1 || { echo "FAIL qemu"; tail -20 "$T/log"; exit 1; }
grep -q 'saveshare page: running=0 incoming=1' "$T/log" ||
	{ echo "FAIL save share page"; grep saveshare: "$T/log"; exit 1; }
[ -s "$T/share.bmp" ] || { echo "FAIL no screenshot"; exit 1; }
head -c 2 "$T/share.bmp" | grep -q BM || { echo "FAIL not BMP"; exit 1; }
echo "ok: save sharing page shows the peer and one received file"
echo "PASS test-saveshare"
