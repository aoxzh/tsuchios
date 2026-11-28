#!/bin/sh
# Apply every BaseOS rootfs patch in tools/baseos/patches/ to a device or to
# a mounted rootfs.  All patches are idempotent, so this is safe to run from
# an installer, from CI, or by hand after a BaseOS update.
#
# Usage:
#   sh tools/baseos/apply-patches.sh --device root@tsuchi.local
#   sh tools/baseos/apply-patches.sh --rootfs /mnt/baseos-root
#   sh tools/baseos/apply-patches.sh --dry-run --device ...
#
# --device uses ssh (the device's dropbear account); --rootfs patches a
# directory in place (e.g. an image mounted on the build machine).  BaseOS
# A/B updates replace /usr/sbin/frontend-session, so after an update either
# re-run this or let launch_frontend.sh self-heal on the next boot.

set -e

HERE=$(cd "$(dirname "$0")" && pwd)
PATCHES="$HERE/patches"

MODE=
TARGET=
DRY=0

while [ $# -gt 0 ]; do
	case "$1" in
	--device) MODE=device; TARGET=$2; shift 2 ;;
	--rootfs) MODE=rootfs; TARGET=$2; shift 2 ;;
	--dry-run) DRY=1; shift ;;
	-h|--help) sed -n '2,16p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
	*) echo "unknown argument: $1" >&2; exit 64 ;;
	esac
done

[ -n "$MODE" ] || {
	echo "usage: $0 (--device root@host | --rootfs DIR) [--dry-run]" >&2
	exit 64
}

LIST=$(ls "$PATCHES"/*.sh 2>/dev/null || true)
[ -n "$LIST" ] || { echo "no patches in $PATCHES"; exit 0; }

for p in $LIST; do
	name=$(basename "$p")
	echo "== $name"
	if [ "$DRY" -eq 1 ]; then
		echo "   (dry run) would apply to $MODE $TARGET"
		continue
	fi
	case "$MODE" in
	rootfs)
		sh "$p" "$TARGET"
		;;
	device)
		# BaseOS rootfs is writable; drop the patch in /tmp and run it there.
		scp -q -o StrictHostKeyChecking=accept-new "$p" "$TARGET:/tmp/$name"
		ssh -n -o StrictHostKeyChecking=accept-new "$TARGET" "sh /tmp/$name /; rc=\$?; rm -f /tmp/$name; exit \$rc"
		;;
	esac
done

echo "== patches applied; reboot (or killall frontend-session) to pick them up"
