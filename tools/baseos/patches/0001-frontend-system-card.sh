#!/bin/sh
# 0001 - let the frontend live on the system card (TF1 p7).
#
# BaseOS 1.4.x `/usr/sbin/frontend-session` looks for a frontend only under
# /mnt/sdcard, i.e. the games card (TF2 p1) whenever one is inserted.  That
# forces every tsuchi install to carry a copy of the launcher on the games
# card, so swapping games cards swaps (or loses) the frontend.
#
# rcS already mounts TF1 p7 read-only at /mnt/system (patch 0002 makes sure it
# stays mounted), so the fallback is four lines: pick
# /mnt/system/System/launch_frontend.sh when the active card has none.  TF2
# keeps priority, so BaseOS's own MinUI.zip installer/updater flow is
# untouched.
#
# Idempotent: re-running on a patched rootfs is a no-op, which is what lets
# launch_frontend.sh re-apply it after a BaseOS A/B update replaced the file.
#
# Usage:  sh 0001-frontend-system-card.sh [rootfs-prefix]
#         sh 0001-frontend-system-card.sh /        # on the device
#         sh 0001-frontend-system-card.sh /tmp/root # against a mounted image

set -e

ROOT=${1:-}
ROOT=${ROOT%/}
F="$ROOT/usr/sbin/frontend-session"

# Marker in the comment block; also our "already applied" test.
MARK="tsuchi: the system card (TF1 p7) may hold the frontend too"

TARGET='if [ "$CARD_MISSING" -eq 0 ] && [ -f "$LAUNCH" ]; then'

BLOCK='# tsuchi: the system card (TF1 p7) may hold the frontend too. rcS
# keeps it mounted read-only at /mnt/system (patch 0002), so a launcher kept
# there belongs to the OS and survives games-card swaps.
if [ -z "$LAUNCH" ] && [ -f /mnt/system/System/launch_frontend.sh ]; then
	LAUNCH=/mnt/system/System/launch_frontend.sh
	FRONTEND=generic
	SD=/mnt/system
fi
'

[ -f "$F" ] || {
	echo "0001: $F not found (wrong rootfs? pass the root prefix)" >&2
	exit 1
}

if grep -qF "$MARK" "$F"; then
	if grep -q 'LAUNCH=/mnt/system/System/launch_frontend.sh' "$F"; then
		echo "0001: already applied ($F)"
		exit 0
	fi
	# Upgrading from an earlier version of this patch (they mounted the card
	# themselves and raced rcS's unmount): restore the pristine file.
	if [ -f "$F.baseos-orig" ]; then
		echo "0001: upgrading the earlier version of this patch"
		cp -p "$F.baseos-orig" "$F"
	else
		echo "0001: patched but no $F.baseos-orig backup; restore the file by hand" >&2
		exit 5
	fi
fi

if ! grep -qxF "$TARGET" "$F"; then
	# BaseOS changed the hand-off block: fail loudly instead of patching blind.
	echo "0001: hand-off line not found in $F; upstream layout changed, update this patch" >&2
	exit 2
fi

[ -f "$F.baseos-orig" ] || cp -p "$F" "$F.baseos-orig"

tmp="$F.tsuchi-new"
awk -v block="$BLOCK" -v target="$TARGET" '
	!inserted && $0 == target { printf "%s", block; inserted = 1 }
	{ print }
	END { if (!inserted) exit 3 }
' "$F" > "$tmp" || {
	rc=$?
	rm -f "$tmp"
	echo "0001: failed to insert the fallback block" >&2
	exit "$rc"
}

# Refuse to install a rootfs we just broke: this file is the boot hand-off.
if ! sh -n "$tmp"; then
	rm -f "$tmp"
	echo "0001: patched script failed sh -n, left $F untouched" >&2
	exit 4
fi

chmod 755 "$tmp"
mv "$tmp" "$F"
sync
echo "0001: applied to $F (backup $F.baseos-orig)"
