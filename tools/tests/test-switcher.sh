#!/bin/sh
# Game switcher: 4 recent games, auto-save detection, previews, screenshot.
# qemu + the launcher's assets are enough; no device.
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
mkdir -p "$T/Roms/FC" "$T/cfg" "$T/Saves"
for n in "001 C 超级马里奥" "002 C 魂斗罗" "003 C 绿色兵团" "004 C 赤色要塞"; do
	: > "$T/Roms/FC/$n.nes"
	printf '%s\n' "$T/Roms/FC/$n.nes" >> "$T/cfg/history.txt"
done
# first and third have an auto save; only the first has a thumbnail
: > "$T/Saves/001 C 超级马里奥.state.auto"
: > "$T/Saves/003 C 绿色兵团.state.auto"
cp "$A/icons/status_wifi_off.png" "$T/Saves/001 C 超级马里奥.state.auto.png"

TSUCHI_NO_HW=1 TSUCHI_SAVES="$T/Saves" TSUCHI_ROMS="$T/Roms" \
	"$QEMU" "$BIN" --screen switcher --assets "$A" --config "$T/cfg" \
	--shot "$T/sw.bmp" > "$T/log" 2>&1 || { echo "FAIL: launcher rc=$?"; tail -20 "$T/log"; exit 1; }

grep -q 'switcher: 4 recent, page 0, 4 shown' "$T/log" || { echo "FAIL: recent list"; grep switcher: "$T/log"; exit 1; }
grep -q 'switcher: slot 0 gi=0 auto=1' "$T/log" || { echo "FAIL: auto save not detected"; grep switcher: "$T/log"; exit 1; }
grep -q 'switcher: slot 1 gi=1 auto=0' "$T/log" || { echo "FAIL: non-auto marked"; grep switcher: "$T/log"; exit 1; }
[ -s "$T/sw.bmp" ] || { echo "FAIL: no screenshot"; exit 1; }
head -c 2 "$T/sw.bmp" | grep -q BM || { echo "FAIL: screenshot is not BMP"; exit 1; }
echo "ok: 4 recent, auto save detection, screenshot"
echo "PASS test-switcher"
