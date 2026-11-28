#!/bin/sh
# Game info page under qemu: gamelist.xml + local screenshot + description,
# then an offscreen BMP that actually rendered. No device.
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
D="$T/Roms/FC"
mkdir -p "$D/media/screenshots" "$T/cfg"
: > "$D/001 C 超级马里奥.nes"
cp "$A/icons/status_wifi_off.png" "$D/media/screenshots/001 C 超级马里奥.png"
cat > "$D/gamelist.xml" <<'XML'
<gameList><game>
<path>./001 C 超级马里奥.nes</path>
<name>Super Mario Bros.</name>
<desc>水管工穿越蘑菇王国，救出公主。这是一段足够长的简介，用来测试换行。</desc>
<genre>Platform</genre><developer>Nintendo</developer><publisher>Nintendo</publisher>
<releasedate>19850913T000000</releasedate><rating>0.9</rating><players>1-2</players>
<image>./media/screenshots/001 C 超级马里奥.png</image>
<video>https://example.com/smb.mp4</video>
</game></gameList>
XML

TSUCHI_NO_HW=1 TSUCHI_ROMS="$T/Roms" "$QEMU" "$BIN" --screen gameinfo \
	--assets "$A" --config "$T/cfg" --shot "$T/info.bmp" > "$T/log" 2>&1 ||
	{ echo "FAIL: launcher rc=$?"; tail -20 "$T/log"; exit 1; }
grep -q 'gameinfo: desc=1 image=1 video=1' "$T/log" ||
	{ echo "FAIL: metadata not loaded"; grep gameinfo: "$T/log"; exit 1; }
[ -s "$T/info.bmp" ] || { echo "FAIL: no screenshot"; exit 1; }
head -c 2 "$T/info.bmp" | grep -q BM || { echo "FAIL: not a BMP"; exit 1; }
echo "ok: gamelist/description/screenshot reached the game info page"
echo "PASS test-gameinfo"
