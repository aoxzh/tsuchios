#!/bin/sh
# Render launcher screens offline: the real aarch64 binary under qemu-user,
# real assets (font, icons, covers.pack, games.bin), and a fake games card
# whose empty ROM files match the cover cache, so covers show up as on the
# device. Linux/WSL as root (a private mount namespace provides /mnt/sdcard).
#
#   sh tools/render/render.sh ASSETS OUT.png [launcher args...]
#   sh tools/render/render.sh /mnt/c/.../tsuchi out/home.png --screen home --sys 2 --pos 5
#
# Env: RENDER_HISTORY / RENDER_PLAYTIME / RENDER_PLAYING (see below), TSUCHI_BIN (default work/cross/tsuchi), RENDER_HOME (default /root/tsuchi-render)
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
ASSETS=${1:?assets dir}; OUT=${2:?out.png}; shift 2
BIN=${TSUCHI_BIN:-$REPO/work/cross/tsuchi}
H=${RENDER_HOME:-/root/tsuchi-render}
QEMU=$(command -v qemu-aarch64 || command -v qemu-aarch64-static) || { echo "need qemu-aarch64"; exit 1; }

# The fake games card comes from a games.bin; RENDER_GAMES names one when the
# assets under test have none (the launcher as shipped in the image).
GAMES=${RENDER_GAMES:-$ASSETS/games.bin}
if [ ! -f "$H/.roms-from" ] || [ "$(cat "$H/.roms-from")" != "$GAMES" ]; then
	mkdir -p "$H/sdcard" "$H/config"
	python3 -I "$REPO/tools/render/fake_roms.py" "$GAMES" "$H/sdcard"
	echo "$GAMES" > "$H/.roms-from"
fi
# Fresh state per render; RENDER_HISTORY=<file of ROM paths> seeds "recently played".
rm -f "$H/config/settings.bin" "$H/config/fav.bin" "$H/config/history.txt" "$H/config/playtime.txt" "$H/config/playing"
[ -z "${RENDER_HISTORY:-}" ] || cp "$RENDER_HISTORY" "$H/config/history.txt"
# RENDER_PLAYTIME=<playtime.txt>; RENDER_PLAYING="<seconds ago> <rom>" leaves a session open.
[ -z "${RENDER_PLAYTIME:-}" ] || cp "$RENDER_PLAYTIME" "$H/config/playtime.txt"
if [ -n "${RENDER_PLAYING:-}" ]; then
	up=$(cut -d" " -f1 /proc/uptime); ago=${RENDER_PLAYING%% *}
	echo "$(cat /proc/sys/kernel/random/boot_id) $(echo "$up $ago" | awk '{printf "%.1f", $1-$2}') ${RENDER_PLAYING#* }" > "$H/config/playing"
fi
mkdir -p "$(dirname "$OUT")"
BMP="$H/shot.bmp"; rm -f "$BMP"
unshare -m --propagation private sh -c '
	mkdir -p /mnt/sdcard && mount --bind "'"$H"'/sdcard" /mnt/sdcard
	TSUCHI_ROMS=/mnt/sdcard/Roms "'"$QEMU"'" "'"$BIN"'" --assets "'"$ASSETS"'" --config "'"$H"'/config" --shot "'"$BMP"'" "$@"
' sh "$@" > "$H/render.log" 2>&1 || { tail -20 "$H/render.log"; exit 1; }
[ -s "$BMP" ] || { tail -20 "$H/render.log"; echo "no frame written"; exit 1; }
python3 -I "$REPO/tools/render/bmp2png.py" "$BMP" "$OUT"
echo "$OUT"
