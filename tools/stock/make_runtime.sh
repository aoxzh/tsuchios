#!/bin/bash
# Extract the stock 32-bit RetroArch runtime from an Anbernic H700 Stock /
# StockOS-Mod image into a plain directory tree (no ext4 image, no loop mount
# on the handheld).
#
# Easiest usage (one command — automatically detects partitions inside the
# stock image, extracts RetroArch + 91 cores + shaders + overlays + PPSSPP /
# Drastic, and optionally installs straight to an SD card or over SSH):
#
#   # Extract from a StockOS .img / .img.gz / .img.xz / .zip and push via SSH:
#   sudo bash tools/stock/make_runtime.sh --image RGCUBEXX-mod.img --push tsuchi.local
#
#   # Or extract directly onto an inserted SD card (TF2 games card or TF1):
#   sudo bash tools/stock/make_runtime.sh --image RGCUBEXX-mod.img --card /media/$USER/TSUCHIOS
#
#   # Or produce a single drop-in archive (copy to SD card root and reboot):
#   sudo bash tools/stock/make_runtime.sh --image RGCUBEXX-mod.img --archive work/tsuchi-runtime.tar.gz
#
# Manual mount mode is still supported:
#   bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
#
# Output: work/stock/  (copy to /mnt/system/stock/ on TF1 or /mnt/sdcard/stock/ on TF2)
#
# Licences: RetroArch is GPLv3 and each libretro core carries its own licence,
# so these binaries are NOT committed to git. This script rebuilds them from
# the stock image instead; see docs/retroarch-arch.md.

set -euo pipefail

ROOT=
APPFS=
IMAGE=
CARD_DST=
PUSH_HOST=
ARCHIVE_OUT=
OUT=$(cd "$(dirname "$0")/../.." && pwd)/work/stock
CORES=all
ASSETS=1
APPS=1

TMP_WORK=
MOUNTED_DIRS=()

cleanup() {
	for m in "${MOUNTED_DIRS[@]}"; do
		umount "$m" 2>/dev/null || true
	done
	[ -z "$TMP_WORK" ] || rm -rf "$TMP_WORK" 2>/dev/null || true
}
trap cleanup EXIT

usage() {
	sed -n '2,28p' "$0" | sed 's/^# \{0,1\}//'
	exit "${1:-0}"
}

while [ $# -gt 0 ]; do
	case "$1" in
	--image) IMAGE=$2; shift 2 ;;
	--root) ROOT=$2; shift 2 ;;
	--appfs) APPFS=$2; shift 2 ;;
	--out) OUT=$2; shift 2 ;;
	--card) CARD_DST=$2; shift 2 ;;
	--push) PUSH_HOST=$2; shift 2 ;;
	--archive) ARCHIVE_OUT=$2; shift 2 ;;
	--cores) CORES=$2; shift 2 ;;
	--no-assets) ASSETS=0; shift ;;
	--no-apps) APPS=0; shift ;;
	-h|--help) usage 0 ;;
	*) echo "unknown argument: $1" >&2; usage 64 ;;
	esac
done

# Auto-discover rootfs and appfs partitions inside a stock .img / archive.
if [ -n "$IMAGE" ]; then
	[ -f "$IMAGE" ] || { echo "image not found: $IMAGE" >&2; exit 1; }
	TMP_WORK=$(mktemp -d)
	RAW_IMG="$IMAGE"
	case "$IMAGE" in
		*.gz)
			echo "== decompressing $(basename "$IMAGE") ..."
			RAW_IMG="$TMP_WORK/stock.img"
			gzip -dc "$IMAGE" > "$RAW_IMG"
			;;
		*.xz)
			echo "== decompressing $(basename "$IMAGE") ..."
			RAW_IMG="$TMP_WORK/stock.img"
			xz -dc "$IMAGE" > "$RAW_IMG"
			;;
		*.zip)
			echo "== unpacking $(basename "$IMAGE") ..."
			unzip -q "$IMAGE" -d "$TMP_WORK/unz"
			RAW_IMG=$(find "$TMP_WORK/unz" -type f -name '*.img' | head -n1)
			[ -n "$RAW_IMG" ] || { echo "no .img inside $IMAGE" >&2; exit 1; }
			;;
	esac

	echo "== scanning partition table in $(basename "$RAW_IMG")"
	OFFSETS=$(python3 - "$RAW_IMG" <<'PY'
import struct, sys
p = sys.argv[1]
offsets = set()
with open(p, "rb") as f:
    mbr = f.read(512)
    if len(mbr) == 512 and mbr[510:512] == b"\x55\xaa":
        for i in range(4):
            e = mbr[446 + i*16 : 462 + i*16]
            ptype = e[4]
            lba, secs = struct.unpack("<II", e[8:16])
            if ptype and lba and secs and ptype not in (0x05, 0x0f, 0xee):
                offsets.add(lba * 512)
            elif ptype in (0x05, 0x0f) and lba:
                base = lba
                cur = base
                for _ in range(32):
                    f.seek(cur * 512)
                    ebr = f.read(512)
                    if len(ebr) < 512 or ebr[510:512] != b"\x55\xaa":
                        break
                    e0 = ebr[446:462]
                    t0 = e0[4]
                    l0, s0 = struct.unpack("<II", e0[8:16])
                    if t0 and s0:
                        offsets.add((cur + l0) * 512)
                    e1 = ebr[462:478]
                    l1 = struct.unpack("<I", e1[8:12])[0]
                    if not l1:
                        break
                    cur = base + l1
    f.seek(512)
    hdr = f.read(92)
    if len(hdr) == 92 and hdr[0:8] == b"EFI PART":
        part_lba, nparts, esz = struct.unpack("<QII", hdr[72:88])
        f.seek(part_lba * 512)
        for _ in range(min(nparts, 128)):
            pe = f.read(esz)
            if len(pe) < 56:
                break
            if pe[0:16] == b"\x00" * 16:
                continue
            first_lba, last_lba = struct.unpack("<QQ", pe[32:48])
            if first_lba and last_lba >= first_lba:
                offsets.add(first_lba * 512)
for off in sorted(offsets):
    print(off)
PY
)
	[ -n "$OFFSETS" ] || { echo "could not read partition table from $RAW_IMG" >&2; exit 1; }
	idx=0
	for off in $OFFSETS; do
		idx=$((idx + 1))
		mp="$TMP_WORK/p$idx"
		mkdir -p "$mp"
		if mount -o "ro,loop,offset=$off" "$RAW_IMG" "$mp" 2>/dev/null; then
			MOUNTED_DIRS+=("$mp")
			if [ -z "$ROOT" ] && [ -d "$mp/usr/lib32" ]; then
				ROOT="$mp"
				echo "   found stock rootfs at offset $off"
			fi
			if [ -z "$APPFS" ] && [ -x "$mp/deep/retro/retroarch" ]; then
				APPFS="$mp"
				echo "   found stock appfs  at offset $off"
			fi
			if [ -z "$APPFS" ] && [ -x "$mp/mnt/vendor/deep/retro/retroarch" ]; then
				APPFS="$mp/mnt/vendor"
				echo "   found stock appfs  at offset $off (mnt/vendor)"
			fi
		fi
		[ -n "$ROOT" ] && [ -n "$APPFS" ] && break
	done
	[ -n "$ROOT" ] || { echo "could not locate stock rootfs (usr/lib32) inside $IMAGE — run with sudo?" >&2; exit 1; }
	[ -n "$APPFS" ] || { echo "could not locate stock appfs (deep/retro/retroarch) inside $IMAGE" >&2; exit 1; }
fi

[ -n "$ROOT" ] && [ -n "$APPFS" ] || usage 64
RETRO="$APPFS/deep/retro"
[ -x "$RETRO/retroarch" ] || { echo "no $RETRO/retroarch (appfs not mounted?)" >&2; exit 1; }
[ -d "$ROOT/usr/lib32" ] || { echo "no $ROOT/usr/lib32 (stock rootfs not mounted?)" >&2; exit 1; }

# Sanity: this must be the 32-bit build, the whole point of the runtime.
if ! file -b "$RETRO/retroarch" | grep -q "ELF 32-bit.*ARM"; then
	echo "$RETRO/retroarch is not the 32-bit ARM build" >&2
	exit 1
fi

# Keep the stock layout (deep/retro/...) so /mnt/vendor can be a symlink to
# this tree: stock apps and cores that hardcode /mnt/vendor/deep/retro keep
# working, and our own config paths stay identical to the vendor ones.
R="$OUT/deep/retro"
echo "== out: $OUT"
rm -rf "$OUT"
mkdir -p "$R"/{cores,shaders,overlays,assets,info,autoconfig,database} \
         "$OUT"/{lib32,libarmhf}

echo "== binary"
install -m 0755 "$RETRO/retroarch" "$R/retroarch"

echo "== 32-bit libraries (vendor Mali/EGL + deps)"
# -L so the tree is self-contained on FAT (no symlinks).  The stock image also
# has absolute linker-name symlinks (libz.so -> /lib/arm-linux-gnueabihf/...)
# that point outside the mounted image; those are build-time names only, so
# failing to follow them is harmless.
find "$ROOT/usr/lib32" -maxdepth 1 -name '*.so*' \
	-exec cp -L -t "$OUT/lib32" {} + 2>/dev/null || true
find "$ROOT/usr/lib/arm-linux-gnueabihf" -maxdepth 1 -name '*.so*' \
	-exec cp -L -t "$OUT/libarmhf" {} + 2>/dev/null || true
# The 32-bit ELF interpreter, so the runtime does not depend on BaseOS shipping
# it (it does today, but run.sh must work on a bare image too).
if [ -e "$ROOT/usr/lib/arm-linux-gnueabihf/ld-linux-armhf.so.3" ]; then
	cp -a "$ROOT/usr/lib/arm-linux-gnueabihf/ld-linux-armhf.so.3" "$OUT/libarmhf/"
fi

echo "== cores ($CORES)"
if [ "$CORES" = all ]; then
	cp -a "$RETRO"/cores/*.so "$R/cores/"
else
	for c in $CORES; do
		f="$RETRO/cores/${c}_libretro.so"
		[ -f "$f" ] || { echo "   missing core: $c" >&2; continue; }
		cp -a "$f" "$R/cores/"
	done
fi

echo "== shaders + overlays (RetroArch format, GLSL)"
cp -a "$RETRO"/shaders/. "$R/shaders/"
cp -a "$RETRO"/overlays/. "$R/overlays/"

echo "== metadata"
# Everything the stock RetroArch expects beside the cores: BIOS/system files,
# per-core overrides, cheats, remaps, controller layouts, the content
# database and the info files.  ~800 MB, which is exactly what card 1 is for.
for d in info autoconfig database system config cheats filters layouts remaps joydefCFG; do
	mkdir -p "$R/$d"
	cp -a "$RETRO/$d/." "$R/$d/" 2>/dev/null || true
done
# Controller profile with the A/B codes matching the silkscreen (see the file).
mkdir -p "$R/autoconfig/udev"
cp "$(dirname "$0")/autoconfig/udev/ANBERNIC-keys.cfg" "$R/autoconfig/udev/ANBERNIC-keys.cfg"
[ -d "$RETRO/assets" ] && cp -a "$RETRO"/assets/. "$R/assets/" 2>/dev/null || true
[ "$ASSETS" = 0 ] && rm -rf "$R/assets"

# Stock 32-bit apps beside RetroArch: the launcher's app page looks for these
# exact paths through stock-app.sh (PPSSPP / Drastic / OpenBOR / media tools).
if [ "$APPS" = 1 ]; then
	echo "== stock apps (PPSSPP / Drastic / OpenBOR / tools)"
	for d in ppsspp drastic openBOR; do
		if [ -d "$APPFS/deep/$d" ]; then
			mkdir -p "$OUT/deep/$d"
			cp -a "$APPFS/deep/$d/." "$OUT/deep/$d/" 2>/dev/null || true
			echo "   deep/$d"
		fi
	done
	for src in "$APPFS/bin" "$APPFS/deep/bin"; do
		if [ -d "$src" ]; then
			mkdir -p "$OUT/bin"
			cp -a "$src/." "$OUT/bin/" 2>/dev/null || true
			echo "   bin/ ($src)"
		fi
	done
fi

echo "== config"
cat > "$OUT/retroarch-baseos.cfg" <<'CFG'
# RetroArch 32-bit on BaseOS (Anbernic H700). Paths are absolute under
# /mnt/system/stock; run.sh sets LD_LIBRARY_PATH and HOME.
libretro_directory = "/mnt/system/stock/deep/retro/cores"
libretro_info_path = "/mnt/system/stock/deep/retro/info"
assets_directory = "/mnt/system/stock/deep/retro/assets"
# RetroArch 1.22 spells this video_shader_dir; shader_directory is not a key.
video_shader_dir = "/mnt/system/stock/deep/retro/shaders"
video_shader_enable = "false"
overlay_directory = "/mnt/system/stock/deep/retro/overlays"
joypad_autoconfig_dir = "/mnt/system/stock/deep/retro/autoconfig"
video_driver = "gl"
video_context_driver = ""
video_fullscreen = "true"
video_vsync = "true"
video_threaded = "true"
audio_driver = "alsathread"
audio_rate_control = "true"
# Input: SDL2 provides the event loop (the udev *input* driver cannot init
# without a udev daemon), while the udev *joypad* driver reads the properties
# System/stock-input.sh writes into /run/udev/data.
input_driver = "sdl2"
input_joypad_driver = "udev"
menu_driver = "ozone"
quit_on_close_content = "1"
config_save_on_exit = "false"
# info/ lives on the read-only card; caching core info there just spams errors.
core_info_cache_enable = "false"

# Saves and screenshots live on the games card so they survive an OS update.
savefile_directory = "/mnt/sdcard/Saves"
savestate_directory = "/mnt/sdcard/Saves"
screenshot_directory = "/mnt/sdcard/Screenshots"
system_directory = "/mnt/system/stock/deep/retro/system"

# 720x720 square screen: integer scale, no stretching.
video_scale = "1"
video_aspect_ratio = "-1.000000"
video_smooth = "false"
CFG

cp "$(dirname "$0")/run.sh" "$OUT/run.sh"
chmod 0755 "$OUT/run.sh"

echo
du -sh "$OUT"/* 2>/dev/null | sort -h | tail -12

if [ -n "$ARCHIVE_OUT" ]; then
	echo
	echo "== packing drop-in archive: $ARCHIVE_OUT"
	mkdir -p "$(dirname "$ARCHIVE_OUT")"
	tar -C "$(dirname "$OUT")" -czf "$ARCHIVE_OUT" "$(basename "$OUT")"
	echo "== copy $ARCHIVE_OUT to the root of your SD card as tsuchi-runtime.tar.gz and reboot"
fi

if [ -n "$CARD_DST" ]; then
	echo
	echo "== installing runtime onto SD card: $CARD_DST"
	[ -d "$CARD_DST" ] || { echo "card path not found: $CARD_DST" >&2; exit 1; }
	rm -rf "$CARD_DST/stock"
	cp -r "$OUT" "$CARD_DST/stock"
	for _sys in FC SFC GB GBC GBA MD PS PSP NDS N64 PCE PCECD SEGACD \
	            NEOGEO ARCADE FBNEO DREAMCAST SATURN PORTS; do
		mkdir -p "$CARD_DST/Roms/$_sys"
	done
	mkdir -p "$CARD_DST/Bios" "$CARD_DST/Saves" "$CARD_DST/Screenshots" "$CARD_DST/Cheats"
	sync
	echo "== done! Drop ROMs into $CARD_DST/Roms/<SYSTEM>/ and BIOS into $CARD_DST/Bios/"
fi

if [ -n "$PUSH_HOST" ]; then
	case "$PUSH_HOST" in
		*@*) _target="$PUSH_HOST" ;;
		*)   _target="root@$PUSH_HOST" ;;
	esac
	echo
	echo "== pushing runtime to $_target:/mnt/system/stock/ ..."
	ssh "$_target" "osctl syscard rw && rm -rf /mnt/system/stock && mkdir -p /mnt/system/stock"
	tar -C "$OUT" -cf - . | ssh "$_target" "tar -C /mnt/system/stock -xf -"
	ssh "$_target" "sync && osctl syscard ro && (osctl runtime init-dirs >/dev/null 2>&1 || true) && osctl frontend restart"
	echo "== done! Emulators installed and launcher restarted on $_target"
fi

if [ -z "$ARCHIVE_OUT" ] && [ -z "$CARD_DST" ] && [ -z "$PUSH_HOST" ]; then
	echo
	echo "== next (pick the easiest option):"
	echo "   1. Copy $OUT to your games card (TF2) root as stock/   (no SSH needed)"
	echo "   2. Or push over SSH:  bash $0 --root ... --push tsuchi.local"
	echo "   3. Or pack a drop-in archive: --archive work/tsuchi-runtime.tar.gz"
fi
