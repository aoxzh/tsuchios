#!/bin/sh
# Put this OS's init scripts onto a device that runs a BaseOS rootfs, over SSH.
#
# Until the image build runs here (it needs Docker), this is how the OS reaches
# the device: the kernel, drivers and A/B slots stay as flashed, and the files
# that decide boot behaviour are replaced with ours. Each original is kept once
# as <file>.upstream, so `--restore` puts the device back exactly.
#
#   sh os/install-to-device.sh root@tsuchi.local            # install, then reboot
#   sh os/install-to-device.sh root@tsuchi.local --restore  # back to upstream
#
# The files are syntax-checked on the device before any of them is moved into
# place; a failed check changes nothing. Patches 0001/0002 are superseded:
# installing over a patched rootfs simply replaces those files.
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
DEV=${1:?usage: $0 root@host [--restore]}
MODE=${2:-install}
SSH="ssh -o StrictHostKeyChecking=accept-new"
SCP="scp -q -o StrictHostKeyChecking=accept-new"

FILES="
/etc/init.d/rcS
/etc/init.d/dev
/usr/sbin/frontend-session
/usr/sbin/baseos-config
/usr/share/baseos/boot-log.sh
/usr/sbin/os-input-props
/usr/bin/osctl
/usr/bin/timedatectl
/etc/motd
/usr/share/os/AGENTS.md
"

if [ "$MODE" = --restore ]; then
	$SSH "$DEV" 'set -e
		for f in '"$(echo $FILES)"'; do
			if [ -f "$f.upstream" ]; then cp -p "$f.upstream" "$f"; echo "restored $f"
			else case "$f" in /usr/sbin/os-input-props|/usr/bin/osctl|/usr/share/os/AGENTS.md|/etc/motd) rm -f "$f" ;; esac
			fi
		done
		sync'
	echo "restored; reboot to use upstream BaseOS behaviour"
	exit 0
fi

STAGE=/tmp/os-stage
$SSH "$DEV" "rm -rf $STAGE && mkdir -p $STAGE"
for f in $FILES; do
	$SCP "$HERE/overlay$f" "$DEV:$STAGE/$(basename "$f")"
done

$SSH "$DEV" 'set -e
	S='"$STAGE"'
	for f in '"$(echo $FILES)"'; do
		case "$f" in *.md|/etc/motd) continue ;; esac
		sh -n "$S/$(basename "$f")" || { echo "syntax check failed: $f; nothing changed"; exit 1; }
	done
	mount -o remount,rw / 2>/dev/null || true
	for f in '"$(echo $FILES)"'; do
		[ ! -f "$f" ] || [ -f "$f.upstream" ] || cp -p "$f" "$f.upstream"
		mkdir -p "$(dirname "$f")"
		cp "$S/$(basename "$f")" "$f.new"
		case "$f" in *.md|*.sh|/etc/motd) chmod 644 "$f.new" ;; *) chmod 755 "$f.new" ;; esac
		mv -f "$f.new" "$f"
		echo "installed $f"
	done
	rm -rf "$S"
	sync'
echo "done; reboot the device. Then: ssh $DEV cat /data/os/boot.log"
