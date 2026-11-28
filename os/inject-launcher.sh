#!/bin/sh
# Put the tsuchi launcher on the image's system partition (the FAT that
# becomes /mnt/system), so a freshly flashed card boots straight into it.
#
#   sh inject-launcher.sh <target> <pack-dir>
#
# <pack-dir> is a make_dist.py pack (System/ + tsuchi/). The image's FAT is
# 64 MB until expand-storage grows it on first boot, so the bulky optional
# parts stay out: covers.pack (cover art; covers next to the ROMs still work,
# and make_dist.py --install adds the pack later), minui (the emulator
# runtime) and index caches. What goes in is the launcher, its scripts, font,
# icons and icon packs.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:?usage: $0 <target> <pack-dir>}"
PACK="${2:?usage: $0 <target> <pack-dir>}"
IMG="$HERE/work/$TARGET/baseos-$TARGET.img"
[ -f "$IMG" ] || { echo "no image at $IMG" >&2; exit 1; }
[ -x "$PACK/System/tsuchi" ] || [ -f "$PACK/System/tsuchi" ] || { echo "$PACK has no System/tsuchi" >&2; exit 1; }
[ -f "$PACK/System/launch_frontend.sh" ] && [ -f "$PACK/tsuchi/font.ttf" ] || { echo "$PACK is not a tsuchi pack" >&2; exit 1; }

STAGE="$(mktemp -d)"
trap 'rm -rf "$STAGE"' EXIT
cp -r "$PACK/System" "$STAGE/System"
# Never bake Wi-Fi credentials into a published image, even if the pack was
# built with --with-wifi-conf for a private card migration.
rm -f "$STAGE/System/wifi.conf"
# BaseOS rootfs patches are for upstream BaseOS only: TsuchiOS already has
# those changes, and 0001 would rewrite our frontend-session.
rm -rf "$STAGE/System/patches" "$STAGE/System/apply-patches.sh"
mkdir -p "$STAGE/tsuchi"
for item in "$PACK"/tsuchi/*; do
	case "${item##*/}" in covers.pack|minui|index.cache|games.bin) continue ;; esac
	cp -r "$item" "$STAGE/tsuchi/"
done
[ ! -f "$PACK/README.txt" ] || cp "$PACK/README.txt" "$STAGE/"
echo "launcher payload: $(du -sk "$STAGE" | cut -f1) KB"

docker run --rm -i -v "$IMG":/img -v "$STAGE":/pack:ro alpine:3.20 sh -eu <<'IN'
apk add -q mtools sfdisk >/dev/null
# the system partition is the one furthest into the card (expand-storage grows it)
start=$(sfdisk -d /img | awk -F'[=,]' '/start=/ { for (i = 1; i <= NF; i++) if ($i ~ /start/) { s = $(i + 1); gsub(/ /, "", s); if (s + 0 > m) m = s + 0 } } END { print m }')
off=$((start * 512))
export MTOOLS_SKIP_CHECK=1
minfo -i "/img@@$off" >/dev/null || { echo "partition at sector $start is not FAT" >&2; exit 1; }
mcopy -s -o -Q -i "/img@@$off" /pack/* ::/
echo "system partition (sector $start):"
mdir -/ -b -i "/img@@$off" ::/System | sed 's/^/  /' | head -20
mdir -i "/img@@$off" ::/ | tail -2
IN
