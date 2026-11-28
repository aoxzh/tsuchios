#!/bin/sh
# 0002 - keep the system card mounted for the frontend session.
#
# rcS mounts TF1 p7 read-only at /mnt/system to read baseos.conf and then
# unmounts it in the background:
#
#     [ "$TF1_CONFIG_MOUNTED" -eq 0 ] || /bin/umount /mnt/system &
#
# That is fine for BaseOS's own design (the frontend always comes from the
# games card), but it races with any frontend that wants to keep the launcher
# on the system card: the mount disappears while the launcher script is still
# running from it.  vfat also refuses a second mount of the same device
# (EBUSY), so "just mount it again" is a race, not a fix.
#
# Keep it mounted instead.  TF1 stays read-only, the card is only visible to
# root, and everything BaseOS does with it (baseos.conf, SSH password edits
# via `mount -o remount,rw /mnt/system`) keeps working.
#
# Idempotent. Usage: sh 0002-baseos-tf1-stay-mounted.sh [rootfs-prefix]

set -e

ROOT=${1:-}
ROOT=${ROOT%/}
F="$ROOT/etc/init.d/rcS"

MARK="# tsuchi: keep TF1 mounted"

[ -f "$F" ] || {
	echo "0002: $F not found (wrong rootfs? pass the root prefix)" >&2
	exit 1
}

if grep -qF "$MARK" "$F"; then
	echo "0002: already applied ($F)"
	exit 0
fi

TARGET='[ "$TF1_CONFIG_MOUNTED" -eq 0 ] || /bin/umount /mnt/system &'

if ! grep -qxF "$TARGET" "$F"; then
	echo "0002: umount line not found in $F; upstream layout changed, update this patch" >&2
	exit 2
fi

[ -f "$F.baseos-orig" ] || cp -p "$F" "$F.baseos-orig"

tmp="$F.tsuchi-new"
awk -v marker="$MARK" -v target="$TARGET" '
	!done && $0 == target {
		printf "# %s read-only at /mnt/system: a frontend kept on the system\n", "tsuchi: keep TF1 mounted"
		printf "# card would be unmounted out from under itself, and vfat refuses a\n"
		printf "# second mount of the same device, so this cannot be re-mounted later.\n"
		done = 1
		next
	}
	{ print }
	END { if (!done) exit 3 }
' "$F" > "$tmp" || {
	rc=$?
	rm -f "$tmp"
	echo "0002: failed to patch $F" >&2
	exit "$rc"
}

if ! sh -n "$tmp"; then
	rm -f "$tmp"
	echo "0002: patched rcS failed sh -n, left $F untouched" >&2
	exit 4
fi

chmod 755 "$tmp"
mv "$tmp" "$F"
sync
echo "0002: applied to $F (backup $F.baseos-orig)"
