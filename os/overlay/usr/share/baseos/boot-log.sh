# Shared by BaseOS boot scripts. Append across boots, without forcing a sync.
# Never touch the frontend card while the USB host owns it.
select_early_boot_log() {
	LOG=/data/baseos-boot.log
	( : >> "$LOG" ) 2>/dev/null || LOG=/tmp/baseos-boot.log
}

select_boot_log() {
	LOG=/tmp/baseos-boot.log
	if [ ! -s /run/usb-storage-device ] \
		&& mountpoint -q /mnt/sdcard 2>/dev/null \
		&& ( : >> /mnt/sdcard/baseos-boot.log ) 2>/dev/null; then
		LOG=/mnt/sdcard/baseos-boot.log
	fi
}

log() {
	{ read -r log_uptime log_idle < /proc/uptime
		printf '%s %s\n' "$log_uptime" "$*" >> "$LOG"; } 2>/dev/null || :
	[ "$LOG" = "$OS_TRAIL" ] || trail "$*"
}

# The trail: a persistent log on /data that every boot writes from the moment
# /data is mounted, before any card is touched. Unlike $LOG it is never moved
# to a card or deleted, so a start that dies before (or while) mounting a card
# still says how far it got, and reading it needs no card reader: hot-plug the
# games card back after a one-card boot and `cat /data/os/boot.log`.
# Every log() line lands here too. Rotated once per boot at 256 KiB.
OS_TRAIL=/data/os/boot.log
trail() {
	{ read -r trail_uptime trail_idle < /proc/uptime
		printf '%s %s\n' "$trail_uptime" "$*" >> "$OS_TRAIL"; } 2>/dev/null || :
}
trail_rotate() {
	/bin/mkdir -p /data/os 2>/dev/null || return 0
	[ -f "$OS_TRAIL" ] || return 0
	trail_size=$(wc -c 2>/dev/null < "$OS_TRAIL") || return 0
	[ "${trail_size:-0}" -lt 262144 ] || mv -f "$OS_TRAIL" "$OS_TRAIL.1" 2>/dev/null
	return 0
}

# Pre-card update checks and expansion run synchronously in rcS. Preserve their
# diagnostics until rcS (or a later session mount retry) can append to the card.
flush_early_boot_log() {
	[ "$LOG" = /mnt/sdcard/baseos-boot.log ] || return 0
	if [ -f /data/baseos-boot.log ]; then
		{ cat /data/baseos-boot.log >> "$LOG" \
			&& rm -f /data/baseos-boot.log; } 2>/dev/null || :
	fi
}
