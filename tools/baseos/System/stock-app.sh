#!/bin/sh
# Launch one of the stock 32-bit applications from the stock runtime tree.
#
#   stock-app.sh retroarch|ppsspp|drastic|openbor|music|video|ebook|pdf|files|bili
#
# The runtime lives on card 1 as plain directories (tools/stock/make_runtime.sh),
# so there is no vendor image and no loop mount:
#   $STOCK/deep/{retro,ppsspp,drastic,openBOR}
#   $STOCK/bin/{music,video,ebook,pdf,fileM,wiliwili}
# BaseOS supplies the ARMHF loader and the stock fbdev Mali/SDL2 in /usr/lib32.
set -u

STOCK=/mnt/system/stock
[ -d "$STOCK/deep" ] || STOCK=/mnt/vendor

LD_LIBRARY_PATH="$STOCK/lib:$STOCK/lib32:$STOCK/libarmhf:/usr/lib32:/usr/lib/arm-linux-gnueabihf:/usr/lib"
export LD_LIBRARY_PATH
export HOME=/data/home
export XDG_CONFIG_HOME=/data/home/.config
mkdir -p "$HOME" "$XDG_CONFIG_HOME" 2>/dev/null

run_in() {
	dir=$1
	shift
	cd "$dir" || exit 1
	exec "$@"
}

case "${1:-}" in
	retroarch)
		# run.sh owns the loader, LD_LIBRARY_PATH and the config paths.
		exec sh "$STOCK/run.sh"
		;;
	ppsspp)
		run_in "$STOCK/deep/ppsspp" ./PPSSPPSDL
		;;
	drastic)
		run_in "$STOCK/deep/drastic" ./drastic
		;;
	openbor)
		run_in "$STOCK/deep/openBOR" ./OpenBOR.dge
		;;
	music)
		run_in "$STOCK/bin/music" ./ap.dge
		;;
	video)
		run_in "$STOCK/bin/video" ./vp.dge
		;;
	ebook)
		run_in "$STOCK/bin/ebook" ./reader_sdcard.dge
		;;
	pdf)
		run_in "$STOCK/bin/pdf" ./green
		;;
	files)
		run_in "$STOCK/bin/fileM" ./dinguxCommand_zh.dge
		;;
	bili)
		run_in "$STOCK/bin/wiliwili" ./wiliwili
		;;
	*)
		echo "usage: $0 retroarch|ppsspp|drastic|openbor|music|video|ebook|pdf|files|bili" >&2
		exit 2
		;;
esac
