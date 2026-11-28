#!/bin/sh
# Offline test of the online scraper plumbing: fake curl, flat + ScreenScraper
# JSON, cache into gamelist.xml and a local screenshot.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}
mkdir -p "$T/roms" "$T/cfg" "$T/fake"
cat > "$T/fake/curl" <<'EOF'
#!/bin/sh
out=; last=
while [ $# -gt 0 ]; do
	case "$1" in
	-o) out=$2; shift 2 ;;
	*) last=$1; shift ;;
	esac
done
case "$last" in
*image*) cp "$TSUCHI_FAKE_IMG" "$out" ;;
*) cp "$TSUCHI_FAKE_JSON" "$out" ;;
esac
EOF
chmod +x "$T/fake/curl"
printf 'not-a-real-png' > "$T/fake/img.png"
cat > "$T/fake/meta.json" <<'EOF'
{"name":"Flat Name","description":"水管工 & 蘑菇","genre":"Platform",
 "developer":"Nintendo","release":"1985","rating":"4.5","players":"1-2",
 "image":"http://fake/image.png","video":"https://fake/video.mp4"}
EOF
export TSUCHI_CURL="$T/fake/curl" TSUCHI_FAKE_JSON="$T/fake/meta.json" TSUCHI_FAKE_IMG="$T/fake/img.png"
$CC -O1 -Wall -Wextra -Wno-format-truncation -I "$R/src" -o "$T/scraper_test" \
    "$R/tools/tests/scraper_test.c" "$R/src/scraper.c" "$R/src/metadata.c" "$R/src/util.c"
"$T/scraper_test" "$T/roms" "$T/cfg"
grep -q '<name>Flat Name</name>' "$T/roms/gamelist.xml"
grep -q '<video>https://fake/video.mp4</video>' "$T/roms/gamelist.xml"
[ -s "$T/roms/media/screenshots/001 C 超级马里奥.png" ]
echo "ok: gamelist.xml + screenshot written from fake endpoint"

# ---- qemu: the Settings scraper page shows the configured service
BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
A=
for c in "${TSUCHI_ASSETS:-}" "$R/work/dist/tsuchi/tsuchi" "$R/../../../work/dist/tsuchi/tsuchi" "/mnt/sdcard/tsuchi"; do
	[ -n "$c" ] && [ -f "$c/font.ttf" ] && { A=$c; break; }
done
QEMU=${QEMU:-qemu-aarch64}
if [ -x "$BIN" ] && [ -n "$A" ] && command -v "$QEMU" >/dev/null; then
	mkdir -p "$T/qroms/FC" "$T/qcfg"
	: > "$T/qroms/FC/001 C 超级马里奥.nes"
	printf 'url=https://api.screenscraper.fr/api2/jeuInfos.php?romnom=%%NAME%%\n' > "$T/qcfg/scraper.conf"
	TSUCHI_NO_HW=1 TSUCHI_ROMS="$T/qroms" "$QEMU" "$BIN" --screen scrape \
		--assets "$A" --config "$T/qcfg" --shot "$T/scrape.bmp" > "$T/q.log" 2>&1 ||
		{ echo "FAIL qemu"; tail -20 "$T/q.log"; exit 1; }
	grep -q 'scrape page: configured=1 service=ScreenScraper' "$T/q.log" ||
		{ echo "FAIL scraper page"; grep 'scrape page' "$T/q.log"; exit 1; }
	[ -s "$T/scrape.bmp" ] || { echo "FAIL no scrape screenshot"; exit 1; }
	echo "ok: scraper page shows ScreenScraper and renders"
else
	echo "SKIP qemu: missing launcher binary, assets or qemu"
fi
echo "PASS test-scraper"
