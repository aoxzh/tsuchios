#!/bin/sh
# SSH service / password control for BaseOS, used by the tsuchi UI and
# tsuchi-ctl.  Dropbear is BaseOS's SSH daemon; the password lives in
# baseos.conf on TF1 (plain-text ssh_password=).
#
#   ssh-ctl.sh status        -> on | off
#   ssh-ctl.sh on | off      -> start/stop dropbear and persist the choice
#   ssh-ctl.sh pass PASSWORD -> rewrite baseos.conf and apply it now
#   ssh-ctl.sh boot          -> called by launch_frontend.sh (enforce off)
set -u

FLAG=/data/tsuchi/ssh.off
KEYS=/data/dropbear
CONF=
MOUNT_RW=0

find_conf() {
	if [ -f /mnt/sdcard/baseos.conf ] && [ -w /mnt/sdcard/baseos.conf ]; then
		CONF=/mnt/sdcard/baseos.conf
		return 0
	fi
	for d in /mnt/system /mnt/tf1; do
		[ -f "$d/baseos.conf" ] || continue
		# access(W_OK) lies for root on a read-only vfat mount, so read the
		# mount options. Only a card that was read-only is remounted, and only
		# that one is put back afterwards (TsuchiOS mounts TF1 read-write;
		# restoring "ro" unconditionally would lock it after a password change).
		if awk -v p="$d" '$2 == p && $4 ~ /(^|,)ro(,|$)/ { f = 1 } END { exit !f }' /proc/mounts; then
			mount -o remount,rw "$d" 2>/dev/null && MOUNT_RW=1
		fi
		CONF="$d/baseos.conf"
		return 0
	done
	# not mounted: bring TF1's FAT partition back temporarily
	if [ -b /dev/mmcblk0p7 ]; then
		mkdir -p /mnt/system 2>/dev/null
		if mountpoint -q /mnt/system 2>/dev/null; then
			mount -o remount,rw /mnt/system 2>/dev/null && MOUNT_RW=1
		else
			mount -t vfat -o rw,utf8,shortname=mixed /dev/mmcblk0p7 /mnt/system 2>/dev/null && MOUNT_RW=2
		fi
		[ -f /mnt/system/baseos.conf ] && { CONF=/mnt/system/baseos.conf; return 0; }
	fi
	return 1
}

release_conf() {
	[ "$MOUNT_RW" = 1 ] && mount -o remount,ro /mnt/system 2>/dev/null
	[ "$MOUNT_RW" = 2 ] && umount /mnt/system 2>/dev/null
	MOUNT_RW=0
}

start_ssh() {
	mkdir -p "$KEYS" 2>/dev/null
	for t in rsa ed25519; do
		k="$KEYS/dropbear_${t}_host_key"
		[ -f "$k" ] || dropbearkey -t "$t" -f "$k" >/dev/null 2>&1
	done
	pidof dropbear >/dev/null 2>&1 && return 0
	dropbear -r "$KEYS/dropbear_rsa_host_key" -r "$KEYS/dropbear_ed25519_host_key" -B 2>/dev/null
}

case "${1:-status}" in
	status)
		if [ -f "$FLAG" ]; then echo off
		elif pidof dropbear >/dev/null 2>&1; then echo on
		else echo off; fi
		;;
	on)
		rm -f "$FLAG"
		start_ssh
		echo on
		;;
	off)
		mkdir -p /data/tsuchi 2>/dev/null
		: > "$FLAG"
		killall dropbear 2>/dev/null
		echo off
		;;
	boot)
		[ -f "$FLAG" ] || exit 0
		# dropbear is started by /etc/init.d/dev around the same time as the
		# frontend; keep killing it for a few seconds so an "off" choice sticks.
		(
			n=0
			while [ "$n" -lt 30 ]; do
				pidof dropbear >/dev/null 2>&1 && killall dropbear 2>/dev/null
				sleep 0.5 2>/dev/null || sleep 1
				n=$((n + 1))
			done
		) >/dev/null 2>&1 &
		;;
	pass)
		PW=${2:-}
		[ -n "$PW" ] || { echo "empty password" >&2; exit 2; }
		case "$PW" in *'
'*) echo "newline not allowed" >&2; exit 2 ;; esac
		find_conf || { echo "baseos.conf not found" >&2; exit 3; }
		TMP=/tmp/baseos.conf.$$
		awk -v pw="$PW" '
			BEGIN { done = 0 }
			/^[ \t]*ssh_password[ \t]*=/ { print "ssh_password=" pw; done = 1; next }
			{ print }
			END { if (!done) print "ssh_password=" pw }
		' "$CONF" > "$TMP" || { rm -f "$TMP"; release_conf; exit 4; }
		if ! cat "$TMP" > "$CONF" 2>/dev/null; then
			echo "cannot write $CONF" >&2
			rm -f "$TMP"; release_conf; exit 5
		fi
		sync
		# Apply immediately: writes /run/shadow, which dropbear reads on login.
		/usr/sbin/baseos-config "$TMP" >/dev/null 2>&1 || true
		rm -f "$TMP"
		release_conf
		echo ok
		;;
	*)
		echo "usage: $0 {status|on|off|boot|pass PASSWORD}" >&2
		exit 1
		;;
esac
