#!/bin/sh
# Run the stock 32-bit RetroArch on BaseOS (Anbernic H700).
#
# RetroArch comes from the stock mod appfs; the 32-bit GL stack is the vendor
# Mali blob. Neither lives in BaseOS's aarch64 userland, so everything is
# resolved from /mnt/system/stock (TF1 p7, read-only) with writes going to a
# writable card. See docs/retroarch-arch.md for why 32-bit.
#
# Usage:
#   /mnt/system/stock/run.sh                                    # RetroArch menu
#   /mnt/system/stock/run.sh --core fceumm game.nes             # pick core by name
#   /mnt/system/stock/run.sh --core fceumm --shader crt/crt-aperture.glslp game.nes
#   /mnt/system/stock/run.sh --core fceumm --overlay fc/default.cfg game.nes
#   /mnt/system/stock/run.sh -L /path/core.so rom               # raw RetroArch args
#
# --shader / --overlay take a path relative to stock/deep/retro/{shaders,overlays}
# (or an absolute path); the stock collections are 707 presets and 31 bezels.
#
# Environment:
#   TSUCHI_STOCK   runtime dir        (default /mnt/system/stock)
#   TSUCHI_CONFIG  writable dir       (default /data/retroarch)

_self_dir=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
if [ -n "${TSUCHI_STOCK:-}" ]; then
	STOCK=$TSUCHI_STOCK
elif [ -n "$_self_dir" ] && [ -x "$_self_dir/deep/retro/retroarch" ]; then
	STOCK=$_self_dir
else
	STOCK=/mnt/system/stock
fi
R="$STOCK/deep/retro"          # stock appfs layout, so /mnt/vendor can alias it
BIN="$R/retroarch"

[ -x "$BIN" ] || {
	echo "run.sh: $BIN not found (is TF1/TF2 mounted with stock/?)" >&2
	exit 127
}

# Stock apps and cores hardcode /mnt/vendor/deep/retro; point it at our tree.
# /mnt is on the writable rootfs, so the alias is cheap (recreated per boot).
if [ -L /mnt/vendor ] || [ ! -e /mnt/vendor ]; then
	ln -sfn "$STOCK" /mnt/vendor 2>/dev/null || true
fi

# Writable home: RetroArch insists on a config dir and the saves live there.
CONFIG=${TSUCHI_CONFIG:-}
if [ -z "$CONFIG" ]; then
	for d in /data/retroarch /mnt/sdcard/retroarch /tmp/retroarch; do
		mkdir -p "$d" 2>/dev/null && [ -w "$d" ] && { CONFIG=$d; break; }
	done
fi
[ -n "$CONFIG" ] || CONFIG=/tmp/retroarch
mkdir -p "$CONFIG/saves" "$CONFIG/states" 2>/dev/null

# First run copies the tuned config; rewrite /mnt/system/stock paths when
# running directly from a TF2 drop-in /mnt/sdcard/stock directory.
CFG="$CONFIG/retroarch.cfg"
if [ ! -f "$CFG" ]; then
	cp "$STOCK/retroarch-baseos.cfg" "$CFG" 2>/dev/null || true
fi
if [ "$STOCK" != "/mnt/system/stock" ] && [ -f "$CFG" ]; then
	sed "s|/mnt/system/stock|$STOCK|g" "$STOCK/retroarch-baseos.cfg" > "$CFG" 2>/dev/null || true
fi

# BaseOS has no udev daemon; RetroArch's udev input driver needs the joypad
# properties in /run/udev/data before it initialises.
[ -x "$STOCK/../System/stock-input.sh" ] && sh "$STOCK/../System/stock-input.sh" 2>/dev/null
[ -x /mnt/system/System/stock-input.sh ] && sh /mnt/system/System/stock-input.sh 2>/dev/null

# 32-bit libraries: the vendor Mali/EGL blob plus the stock armhf userland.
LD_LIBRARY_PATH="$STOCK/lib32:$STOCK/libarmhf${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LD_LIBRARY_PATH
export HOME="$CONFIG"
export XDG_CONFIG_HOME="$CONFIG"
export SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-alsa}

# Options first (-v, --core, --shader, --overlay), then the raw RetroArch
# arguments (normally just the ROM).
VERBOSE=
CORE=
EXTRA=
while [ $# -gt 0 ]; do
	case "$1" in
	-v|--verbose)
		VERBOSE=-v
		shift
		;;
	--core)
		[ -n "${2:-}" ] || { echo "run.sh: --core needs a name" >&2; exit 64; }
		CORE=$2
		shift 2
		;;
	--shader)
		[ -n "${2:-}" ] || { echo "run.sh: --shader needs a preset" >&2; exit 64; }
		case "$2" in
		/*) EXTRA="$EXTRA --set-shader $2" ;;
		*)  EXTRA="$EXTRA --set-shader $R/shaders/$2" ;;
		esac
		shift 2
		;;
	--overlay)
		[ -n "${2:-}" ] || { echo "run.sh: --overlay needs a .cfg" >&2; exit 64; }
		case "$2" in
		/*) ov=$2 ;;
		*)  ov="$R/overlays/$2" ;;
		esac
		printf 'input_overlay = "%s"\ninput_overlay_enable = "true"\n' "$ov" \
			> "$CONFIG/overlay.cfg"
		EXTRA="$EXTRA --appendconfig $CONFIG/overlay.cfg"
		shift 2
		;;
	*)
		break
		;;
	esac
done

# --core NAME -> -L <stock>/cores/NAME_libretro.so
if [ -n "$CORE" ]; then
	case "$CORE" in
	*/*|*.so) core=$CORE ;;
	*) core="$R/cores/${CORE}_libretro.so" ;;
	esac
	set -- -L "$core" --config "$CFG" "$@"
else
	set -- --config "$CFG" "$@"
fi
# shellcheck disable=SC2086
[ -n "$EXTRA" ] && set -- $EXTRA "$@"
# shellcheck disable=SC2086
[ -n "$VERBOSE" ] && set -- -v "$@"

# BaseOS ships the 32-bit loader at /lib/ld-linux-armhf.so.3; fall back to our
# copy (via the loader itself) so the runtime stays self-contained on an image
# that lacks it.
if [ -e /lib/ld-linux-armhf.so.3 ]; then
	exec "$BIN" "$@"
fi
exec "$STOCK/libarmhf/ld-linux-armhf.so.3" --library-path "$LD_LIBRARY_PATH" "$BIN" "$@"
