#!/bin/sh
# In-game quick menu: host state/command test, then a qemu screenshot of the
# pause screen (no game process needed).
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}

$CC -O1 -Wall -Wextra -Wno-format-truncation -I "$R/src" -o "$T/quickmenu_test" \
    "$R/tools/tests/quickmenu_test.c" "$R/src/quickmenu.c" "$R/src/ra.c" "$R/src/util.c"
"$T/quickmenu_test" "$T"
echo "PASS test-quickmenu-host"

BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
A=
for c in "${TSUCHI_ASSETS:-}" "$R/work/dist/tsuchi/tsuchi" "$R/../../../work/dist/tsuchi/tsuchi" "/mnt/sdcard/tsuchi"; do
	[ -n "$c" ] && [ -f "$c/font.ttf" ] && { A=$c; break; }
done
QEMU=${QEMU:-qemu-aarch64}
[ -x "$BIN" ] || { echo "SKIP qemu: no $BIN"; exit 0; }
[ -n "$A" ] || { echo "SKIP qemu: no launcher assets"; exit 0; }
command -v "$QEMU" >/dev/null || { echo "SKIP qemu: no $QEMU"; exit 0; }

printf '%s\n' "$$" > "$T/ingame"
TSUCHI_INGAME="$T/ingame" "$QEMU" "$BIN" --ra-cmd status > "$T/status.json" ||
	{ echo "FAIL ra-cmd status"; exit 1; }
grep -q '"running":true' "$T/status.json" || { echo "FAIL status: $(cat "$T/status.json")"; exit 1; }
TSUCHI_RA_PORT=55679 "$QEMU" "$BIN" --ra-cmd save > "$T/save.json" ||
	{ echo "FAIL ra-cmd save"; exit 1; }
grep -q '"command":"SAVE_STATE"' "$T/save.json" || { echo "FAIL save: $(cat "$T/save.json")"; exit 1; }
echo "ok: --ra-cmd status/save"

mkdir -p "$T/Roms/FC" "$T/cfg" "$T/qsave"
: > "$T/Roms/FC/001 C 超级马里奥.nes"
printf 'PAUSED-STATE' > "$T/qsave/001 C 超级马里奥.state2"
printf 'thumb' > "$T/qsave/001 C 超级马里奥.state2.png"
TSUCHI_NO_HW=1 TSUCHI_ROMS="$T/Roms" TSUCHI_SAVES="$T/qsave" \
	"$QEMU" "$BIN" --screen quickmenu --assets "$A" --config "$T/cfg" \
	--shot "$T/qm.bmp" > "$T/log" 2>&1 || { echo "FAIL qemu"; tail -20 "$T/log"; exit 1; }
grep -q 'quickmenu: open game=0 slot=2 rows=5 promote=2' "$T/log" ||
	{ echo "FAIL quick menu state"; grep quickmenu: "$T/log"; exit 1; }
[ -s "$T/qsave/001 C 超级马里奥.state.auto" ] || { echo "FAIL no promoted auto state"; exit 1; }
[ -s "$T/qm.bmp" ] || { echo "FAIL no screenshot"; exit 1; }
head -c 2 "$T/qm.bmp" | grep -q BM || { echo "FAIL not BMP"; exit 1; }
echo "ok: quick menu shows the paused game, slotted state and rows"
echo "PASS test-quickmenu"
