#!/bin/sh
# Large-text accessibility: preference persists, the renderer scales 115%,
# and a screenshot actually changes. qemu only; no device.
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
mkdir -p "$T/Roms/FC" "$T/off" "$T/on"
: > "$T/Roms/FC/001 C 超级马里奥.nes"
printf 'large_text=0\n' > "$T/off/system.conf"

run() { TSUCHI_NO_HW=1 TSUCHI_ROMS="$T/Roms" "$QEMU" "$BIN" "$@" --assets "$A"; }

# default: 100%
run --config "$T/off" --screen apps --shot "$T/off.bmp" > "$T/off.log" 2>&1
grep -q 'text scale: 100%' "$T/off.log" || { echo "FAIL: default scale"; grep 'text scale' "$T/off.log"; exit 1; }

# --set writes system.conf and --get reads it back (saved preference)
run --config "$T/on" --set large_text=1 > "$T/set.log" 2>&1
grep -qx 'large_text=1' "$T/on/system.conf" || { echo "FAIL: preference not saved"; cat "$T/on/system.conf"; exit 1; }
run --config "$T/on" --get | grep -q '"large_text":1' || { echo "FAIL: preference not read back"; exit 1; }

# 115% and a visibly different frame
run --config "$T/on" --screen apps --shot "$T/on.bmp" > "$T/on.log" 2>&1
grep -q 'text scale: 115%' "$T/on.log" || { echo "FAIL: large scale"; grep 'text scale' "$T/on.log"; exit 1; }
[ -s "$T/on.bmp" ] || { echo "FAIL: no large screenshot"; exit 1; }
cmp -s "$T/off.bmp" "$T/on.bmp" && { echo "FAIL: large text did not change the frame"; exit 1; }
echo "ok: preference saved/read, 100% vs 115%, frame changed"
echo "PASS test-large-text"
