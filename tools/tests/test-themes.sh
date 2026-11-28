#!/bin/sh
# Theme packages: host import/store test, then a qemu screenshot of the theme
# manager with a folder theme, a local zip and a store entry.
set -eu
R=$(cd "$(dirname "$0")/../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
CC=${CC:-cc}

# ---- host: import root/folder zips, reject bad/evil, parse store list
command -v zip >/dev/null || { echo "SKIP: no zip"; exit 0; }
command -v unzip >/dev/null || { echo "SKIP: no unzip"; exit 0; }
S="$T/src"; mkdir -p "$S/root" "$S/folder/MyTheme" "$S/bad" "$T/themes"
printf 'name=Root\naccent=#ff8800\n' > "$S/root/theme.txt"; printf 'png' > "$S/root/bg.png"
printf 'name=Folder\naccent=#22aaff\n' > "$S/folder/MyTheme/theme.txt"
printf 'readme\n' > "$S/bad/readme.txt"
(cd "$S/root" && zip -q "$T/root.zip" theme.txt bg.png)
(cd "$S/folder" && zip -qr "$T/folder.zip" MyTheme)
(cd "$S/bad" && zip -q "$T/bad.zip" readme.txt)
mkdir -p "$S/link"; printf 'name=Link\n' > "$S/link/theme.txt"; ln -s /etc/passwd "$S/link/passwd"
(cd "$S/link" && zip -qry "$T/link.zip" .)
python3 - "$T/evil.zip" <<'PY'
import sys, zipfile
with zipfile.ZipFile(sys.argv[1], "w") as z:
    z.writestr("../escaped.txt", "x")
    z.writestr("theme.txt", "name=Evil\n")
PY
# fake curl: the online theme catalog index
mkdir -p "$T/fake"
cat > "$T/fake/curl" <<'EOF'
#!/bin/sh
out=; last=
while [ $# -gt 0 ]; do
	case "$1" in
	-o) out=$2; shift 2 ;;
	*) last=$1; shift ;;
	esac
done
cp "$TSUCHI_FAKE_CATALOG" "$out"
EOF
chmod +x "$T/fake/curl"
cat > "$T/catalog.json" <<'EOF'
{"themes":[{"name":"Neon Nights","author":"kim","version":"1.2","url":"https://example.com/neon.zip"},
{"name":"Paper","url":"https://example.com/paper.zip"}]}
EOF
$CC -O1 -Wall -Wextra -Wno-format-truncation -I "$R/src" -o "$T/themepack_test" \
    "$R/tools/tests/themepack_test.c" "$R/src/themepack.c" "$R/src/util.c"
TSUCHI_CURL="$T/fake/curl" TSUCHI_FAKE_CATALOG="$T/catalog.json" TSUCHI_CATALOG_URL="https://example.com/catalog.json" \
    "$T/themepack_test" "$T/themes" "$T/root.zip" "$T/folder.zip" "$T/bad.zip" "$T/evil.zip" "$T/link.zip"
echo "PASS test-themepack"

# ---- qemu: manager listing and screenshot
BIN=${TSUCHI_BIN:-$R/work/cross/tsuchi}
A=
for c in "${TSUCHI_ASSETS:-}" "$R/work/dist/tsuchi/tsuchi" "$R/../../../work/dist/tsuchi/tsuchi" "/mnt/sdcard/tsuchi"; do
	[ -n "$c" ] && [ -f "$c/font.ttf" ] && { A=$c; break; }
done
QEMU=${QEMU:-qemu-aarch64}
[ -x "$BIN" ] || { echo "SKIP qemu: no $BIN"; exit 0; }
[ -n "$A" ] || { echo "SKIP qemu: no launcher assets"; exit 0; }
command -v "$QEMU" >/dev/null || { echo "SKIP qemu: no $QEMU"; exit 0; }
TA="$T/assets"; mkdir -p "$TA/themes/Neon" "$T/cfg"
ln -s "$A/icons" "$TA/icons"; ln -s "$A/tex" "$TA/tex"; cp "$A/font.ttf" "$TA/font.ttf"
printf 'name=Neon\naccent=#ff2fb3\nbg_top=#120028\nbg_bottom=#030008\n' > "$TA/themes/Neon/theme.txt"
(cd "$S/folder" && zip -qr "$TA/themes/Pack.zip" MyTheme)
printf 'Store Theme|https://example.com/theme.zip\n' > "$TA/themes/store.txt"
printf 'catalog=https://example.com/catalog.json\n' > "$T/cfg/theme-store.conf"
cp "$T/catalog.json" "$T/cfg/theme-catalog.json"
TSUCHI_NO_HW=1 "$QEMU" "$BIN" --screen themes --assets "$TA" --config "$T/cfg" \
	--shot "$T/themes.bmp" > "$T/qemu.log" 2>&1 || { echo "FAIL qemu"; tail -20 "$T/qemu.log"; exit 1; }
grep -q 'themes manager: 7 rows (3 themes, 1 zips, 2 catalog)' "$T/qemu.log" || { echo "FAIL manager rows"; grep 'themes' "$T/qemu.log"; exit 1; }
[ -s "$T/themes.bmp" ] || { echo "FAIL no screenshot"; exit 1; }
head -c 2 "$T/themes.bmp" | grep -q BM || { echo "FAIL not BMP"; exit 1; }
echo "ok: manager lists themes + zip + store + catalog and renders"
echo "PASS test-themes"
