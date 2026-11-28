#!/bin/bash
# Extract the stock 32-bit RetroArch runtime from the Anbernic stock-mod image
# into a plain directory tree (no ext4 image, no loop mount on the handheld).
#
# Why a directory and not an image: the runtime is read-only data, the card is
# FAT, and a 3.8 GB ext4 image on FAT means loop-mount, resize and fsck
# problems for zero benefit. A directory can be updated one file at a time.
#
# Input is a machine with the stock image attached, typically WSL:
#
#   # stock rootfs (Ubuntu 22.04, has /usr/lib32 + /usr/lib/arm-linux-gnueabihf)
#   sudo mount -o ro,loop,offset=$((222298112)) RGCUBEXX-...-mod-v3.9.9.img /mnt/stock
#   # stock appfs (has deep/retro/retroarch + 91 cores + shaders + overlays)
#   sudo mount -o ro,loop,offset=$((7738490880)) RGCUBEXX-...-mod-v3.9.9.img /mnt/appfs
#
#   bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
#
# Output: work/stock/  (copy to the handheld as /mnt/system/stock/)
#
# Licences: RetroArch is GPLv3 and each libretro core carries its own licence,
# so these binaries are NOT committed to git. This script rebuilds them from
# the stock image instead; see docs/retroarch-arch.md.

set -euo pipefail

ROOT=
APPFS=
OUT=$(cd "$(dirname "$0")/../.." && pwd)/work/stock
CORES=all
ASSETS=1
APPS=1

usage() {
	sed -n '2,26p' "$0" | sed 's/^# \{0,1\}//'
	exit "${1:-0}"
}

while [ $# -gt 0 ]; do
	case "$1" in
	--root) ROOT=$2; shift 2 ;;
	--appfs) APPFS=$2; shift 2 ;;
	--out) OUT=$2; shift 2 ;;
	--cores) CORES=$2; shift 2 ;;
	--no-assets) ASSETS=0; shift ;;
	--no-apps) APPS=0; shift ;;
	-h|--help) usage 0 ;;
	*) echo "unknown argument: $1" >&2; usage 64 ;;
	esac
done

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
echo
echo "== next: scp -r $OUT root@<device>:/mnt/system/   (TF1 p7 remounted rw)"
