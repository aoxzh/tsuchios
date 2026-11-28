#!/bin/sh
# Agent receipt: a FIFO key is acknowledged only after the launcher handles it.
# No device, no Docker: the real aarch64 binary under qemu writes /tmp/tsuchi.ack.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
A=
for c in "${TSUCHI_ASSETS:-}" "$R/work/dist/tsuchi/tsuchi" "/mnt/sdcard/tsuchi"; do
	[ -n "$c" ] && [ -f "$c/font.ttf" ] && { A=$c; break; }
done
QEMU=${QEMU:-qemu-aarch64}
[ -x "$BIN" ] || { echo "SKIP: no $BIN (tools/build_cross.py)"; exit 0; }
[ -n "$A" ] || { echo "SKIP: no launcher assets (set TSUCHI_ASSETS)"; exit 0; }
command -v "$QEMU" >/dev/null || { echo "SKIP: no $QEMU"; exit 0; }

T=$(mktemp -d)
trap 'rm -rf "$T"; rm -f /tmp/tsuchi.input /tmp/tsuchi.ack' EXIT
mkdir -p "$T/cfg" "$T/Roms/FC"
: > "$T/Roms/FC/001 C test game.nes"
rm -f /tmp/tsuchi.input /tmp/tsuchi.ack

TSUCHI_ROMS="$T/Roms" "$QEMU" "$BIN" \
	--assets "$A" --config "$T/cfg" --fifo-test 8 > "$T/log" 2>&1 &
pid=$!
i=0
while [ ! -p /tmp/tsuchi.input ] && [ "$i" -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
[ -p /tmp/tsuchi.input ] || { echo "FAIL: FIFO not created"; cat "$T/log"; exit 1; }

printf 'a\n' > /tmp/tsuchi.input
i=0
while [ ! -s /tmp/tsuchi.ack ] && [ "$i" -lt 50 ]; do sleep 0.1; i=$((i + 1)); done
grep -Eq '^[0-9]+ a$' /tmp/tsuchi.ack 2>/dev/null || {
	echo "FAIL: key was not acknowledged"; cat "$T/log"; exit 1;
}
wait "$pid" 2>/dev/null || true
echo "ok: key command acknowledged as $(cat /tmp/tsuchi.ack)"
echo "PASS test-ui-ack"
