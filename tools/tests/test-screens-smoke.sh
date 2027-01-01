#!/bin/sh
# Render every registered screen offscreen. This is the cheap regression net
# for the ui_* module split: a moved draw function must still produce a frame,
# even when its page has no game or network state.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
A=
for c in "${TSUCHI_ASSETS:-}" "$R/work/dist/tsuchi/tsuchi" "$R/../../../work/dist/tsuchi/tsuchi" "/mnt/sdcard/tsuchi"; do
	[ -n "$c" ] && [ -f "$c/font.ttf" ] && { A=$c; break; }
done
QEMU=${QEMU:-qemu-aarch64}
[ -x "$BIN" ] || { echo "SKIP: no $BIN (tools/build_cross.py)"; exit 0; }
[ -n "$A" ] || { echo "SKIP: no launcher assets (set TSUCHI_ASSETS)"; exit 0; }
command -v "$QEMU" >/dev/null || { echo "SKIP: no $QEMU"; exit 0; }

T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
mkdir -p "$T/cfg"
screens=$(sed -n 's/^[[:space:]]*{SCR_[A-Z0-9_]*, *"\([^"]*\)".*/\1/p' "$R/src/screens.c")
[ -n "$screens" ] || { echo "FAIL: no screen names in src/screens.c"; exit 1; }
n=0
for s in $screens; do
	rm -f "$T/$s.bmp"
	if ! TSUCHI_NO_HW=1 timeout 30 "$QEMU" "$BIN" \
		--assets "$A" --config "$T/cfg" --screen "$s" --shot "$T/$s.bmp" \
		>"$T/$s.log" 2>&1; then
		echo "FAIL: $s did not render"; tail -20 "$T/$s.log"; exit 1
	fi
	[ -s "$T/$s.bmp" ] || { echo "FAIL: $s wrote no BMP"; tail -20 "$T/$s.log"; exit 1; }
	n=$((n + 1))
done
for s in tasks bt browse library bios; do
	if cmp -s "$T/apps.bmp" "$T/$s.bmp"; then
		echo "FAIL: --screen $s rendered identical frame to apps (dispatch fallback?)"; exit 1
	fi
done
echo "PASS test-screens-smoke ($n screens)"
