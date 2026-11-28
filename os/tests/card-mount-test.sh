#!/bin/sh
# Run the card-role block of our rcS against real FAT images on loop devices.
#
# The block is cut out of os/overlay/etc/init.d/rcS verbatim (between the
# "Card roles are fixed" comment and the /run/os-card-mode line), with only the
# two device names pointed at loop devices, so this tests the shipped code.
#
# Host: Linux (WSL is fine), root, util-linux, dosfstools.
# Usage: sh os/tests/card-mount-test.sh
set -u

HERE=$(cd "$(dirname "$0")/.." && pwd)
RCS="$HERE/overlay/etc/init.d/rcS"
W=${WORK:-/tmp/os-card-test}
FAIL=0

[ "$(id -u)" = 0 ] || { echo "run as root"; exit 1; }
command -v mkfs.vfat >/dev/null || { echo "need dosfstools"; exit 1; }

rm -rf "$W"; mkdir -p "$W"
sed -n '/^# Card roles are fixed/,/^printf .*os-card-mode/p' "$RCS" > "$W/block.sh"
[ -s "$W/block.sh" ] || { echo "card block not found in rcS"; exit 1; }

mkimg() { # file label
	truncate -s 64M "$1"
	mkfs.vfat -n "$2" "$1" >/dev/null
}

# $1 name  $2 tf2: good|none|broken  $3.. expectations (shell tests)
run() {
	name=$1 tf2=$2; shift 2
	mkimg "$W/tf1.img" SYSTEM
	TF1=$(losetup -f --show "$W/tf1.img")
	# Put a file on TF1 so we can see it through both mount points.
	mkdir -p "$W/m"; mount "$TF1" "$W/m"; mkdir -p "$W/m/System"
	echo hi > "$W/m/System/launch_frontend.sh"; umount "$W/m"
	TF2=/dev/null-none
	case $tf2 in
	good)   mkimg "$W/tf2.img" GAMES; TF2=$(losetup -f --show "$W/tf2.img") ;;
	broken) truncate -s 64M "$W/tf2.img"; TF2=$(losetup -f --show "$W/tf2.img") ;;
	esac

	unshare -m --propagation private sh -c '
		W='"$W"'
		mkdir -p "$W/root/mnt/system" "$W/root/mnt/sdcard" "$W/root/run" "$W/data/os"
		mount -t tmpfs tmpfs /mnt 2>/dev/null || true
		mkdir -p /mnt/system /mnt/sdcard
		mount --bind "$W/root/run" /run
		mkdir -p /data; mount --bind "$W/data" /data
		trail() { echo "trail: $*" >> /data/os/boot.log; }
		USB_STORAGE_MODE=0
		sed -e "s|^TF1=/dev/mmcblk0p7|TF1='"$TF1"'|" \
		    -e "s|^TF2=/dev/mmcblk1p1|TF2='"$TF2"'|" \
		    -e "s|/usr/sbin/fsck.fat|fsck.fat|g" \
		    "$W/block.sh" > "$W/block.run"
		. "$W/block.run"
		sleep 2   # let a background fsck finish
		{
			echo "mode=$CARD_MODE"
			grep -E " /mnt/(system|sdcard) " /proc/mounts | awk "{print \$1, \$2, \$4}"
			[ -f /mnt/system/System/launch_frontend.sh ] && echo "system-has-frontend"
			touch /mnt/system/x 2>/dev/null && echo "system-writable" || echo "system-readonly"
			touch /mnt/sdcard/x 2>/dev/null && echo "sdcard-writable" || echo "sdcard-readonly"
			[ -e /run/os-tf2-checking ] && echo "tf2-still-checking"
		} > "$W/result"
	'
	cat "$W/data/os/boot.log" >> "$W/result" 2>/dev/null
	rm -f "$W/data/os/boot.log"
	ok=1
	for t in "$@"; do
		grep -q -e "$t" "$W/result" || { ok=0; echo "  missing: $t"; }
	done
	if [ "$ok" = 1 ]; then echo "PASS $name"; else
		echo "FAIL $name"; sed 's/^/    /' "$W/result"; FAIL=1; fi
	losetup -d "$TF1"; [ "$tf2" = none ] || losetup -d "$TF2"
	rm -f "$W/tf1.img" "$W/tf2.img"
}

# Both cards are read-write and mounted with flush (see the rcS comment).
run "two cards"          good   "mode=two" "system-has-frontend" "system-writable" "sdcard-writable" \
	"/mnt/system rw,.*flush" "/mnt/sdcard rw,.*flush"
run "system card only"   none   "mode=one" "system-has-frontend" "system-writable" "sdcard-writable" \
	"/mnt/sdcard rw,.*flush"
run "games card broken"  broken "mode=one" "system-has-frontend" "system-writable" "sdcard-writable" \
	"did not mount; checking it in the background" "background fsck.fat exit"
[ "$FAIL" = 0 ] && echo "card-mount: all cases pass"
exit "$FAIL"
