#!/bin/sh
# Card-side Wi-Fi bring-up for BaseOS, independent of the frontend.
#
# BaseOS deliberately leaves credentials, association and DHCP to the
# frontend.  Doing the same work here as well means SSH comes up even when
# the launcher is stuck, crashing or has no usable key map -- the whole point
# of not having to pull the SD card to debug.
#
# Credentials (optional, read once):
#   <card>/System/wifi.conf
#     # comments allowed
#     ssid=ExampleNet
#     password=secret          (omit for an open network)
#
# Everything else mirrors NextUI's etc/wifi/wifi_init.sh and shares its state
# with the launcher, so whichever process wins the race the other one reuses
# the running supplicant:
#   config  $TSUCHI_CONFIG/wifi/wpa_supplicant.conf
#   socket  /tmp/tsuchi-wifi
#
# Usage: TSUCHI_CONFIG=/mnt/data/tsuchi TSUCHI_CARD=/mnt/sdcard sh wifi-up.sh
# Log:   $TSUCHI_CONFIG/wifi.log

IFACE=${TSUCHI_WIFI_IFACE:-wlan0}
SOCK=/tmp/tsuchi-wifi
LOCK=/tmp/tsuchi-wifi.lock
CONFIG=${TSUCHI_CONFIG:-/mnt/data/tsuchi}
CARD=${TSUCHI_CARD:-/mnt/sdcard}
DIR="$CONFIG/wifi"
CONF="$DIR/wpa_supplicant.conf"
ACTION="$DIR/wpa_action.sh"
LOG="$CONFIG/wifi.log"

mkdir -p "$CONFIG" "$DIR" "$SOCK" 2>/dev/null

log() {
	printf '%s wifi-up: %s\n' "$(date +%H:%M:%S 2>/dev/null)" "$*" >> "$LOG" 2>/dev/null
}

tool() {
	# PATH first (tests and wrappers), then the usual absolute locations.
	p=$(command -v "$1" 2>/dev/null)
	[ -n "$p" ] && { printf '%s' "$p"; return 0; }
	for d in /usr/sbin /sbin /usr/bin /bin; do
		[ -x "$d/$1" ] && { printf '%s' "$d/$1"; return 0; }
	done
	printf '%s' "$1"
}

IP=$(tool ip)
RFKILL=$(tool rfkill)
WPASUP=$(tool wpa_supplicant)
WPACLI=$(tool wpa_cli)
UDHCPC=$(tool udhcpc)
KILLALL=$(tool killall)

wpa() { "$WPACLI" -p "$SOCK" -i "$IFACE" "$@" 2>/dev/null; }

alive() { wpa ping | grep -q PONG; }

write_conf() {
	[ -f "$CONF" ] && return 0
	{
		echo "ctrl_interface=$SOCK"
		echo "disable_scan_offload=1"
		echo "update_config=1"
		echo "wowlan_triggers=any"
		echo
	} > "$CONF"
}

seed() {
	grep -q 'ssid=' "$CONF" 2>/dev/null && return 0
	src=
	for c in "$CARD/System/wifi.conf" /mnt/system/System/wifi.conf \
	         /mnt/sdcard/System/wifi.conf "$CONFIG/wifi.conf"; do
		[ -r "$c" ] && { src=$c; break; }
	done
	[ -n "$src" ] || return 0

	ssid= pass=
	while IFS= read -r line; do
		line=$(printf '%s' "$line" | tr -d '\r')
		case "$line" in
			''|'#'*) continue ;;
			ssid=*) ssid=${line#ssid=} ;;
			password=*) pass=${line#password=} ;;
			psk=*) pass=${line#psk=} ;;
		esac
	done < "$src"
	[ -n "$ssid" ] || return 0

	# Strip surrounding quotes, then escape for the supplicant's parser.
	ssid=${ssid#\"}; ssid=${ssid%\"}
	pass=${pass#\"}; pass=${pass%\"}
	ssid=$(printf '%s' "$ssid" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g')
	pass=$(printf '%s' "$pass" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g')

	{
		echo "network={"
		printf '\tssid="%s"\n' "$ssid"
		if [ -n "$pass" ]; then
			printf '\tpsk="%s"\n' "$pass"
		else
			printf '\tkey_mgmt=NONE\n'
		fi
		echo "}"
	} >> "$CONF"
	log "seeded credentials from $src (ssid=$ssid)"
}

# wpa_cli -a hook. Same script as src/wifi.c writes (whichever starts last
# writes it); keep the two identical.
# One udhcpc for the whole session, and the address survives a disconnect.
# The old hook killed udhcpc on DISCONNECTED and started a new one on
# CONNECTED: every wake from sleep (tsuchi-sleep takes wlan0 down) did that,
# a fresh udhcpc first deletes the address, and when its first DISCOVERs went
# out before the 4-way handshake finished it waited 20 s per retry round, so
# the device was off the network for 30-80 s after waking. Now CONNECTED asks
# the running client to renew (it keeps the address meanwhile and only drops
# it on a NAK, i.e. a different network); a client is started only if none
# runs, with short retries.
write_action() {
	cat > "$ACTION" <<EOF
#!/bin/sh
IFACE="\$1"
EVENT="\$2"
case "\$EVENT" in
	CONNECTED)
		if $KILLALL -0 udhcpc 2>/dev/null; then
			$KILLALL -USR1 udhcpc 2>/dev/null
		else
			$UDHCPC -i "\$IFACE" -b -t 5 -T 2 -A 3 >/dev/null 2>&1 &
		fi
		;;
esac
EOF
	chmod +x "$ACTION" 2>/dev/null
}

has_ipv4() { "$IP" -4 addr show dev "$IFACE" 2>/dev/null | grep -q 'inet '; }

start_dhcp() {
	has_ipv4 && return 0
	# one client only: a running one is still working on a lease
	$KILLALL -0 udhcpc 2>/dev/null && return 0
	log "starting udhcpc"
	"$UDHCPC" -i "$IFACE" -b -t 5 -T 2 -A 3 >/dev/null 2>&1 &
}

wait_iface() {
	n=0
	while [ ! -d "/sys/class/net/$IFACE" ]; do
		[ "$n" -ge 60 ] && return 1
		sleep 0.5 2>/dev/null || sleep 1
		n=$((n + 1))
	done
	return 0
}

# Avoid two copies racing on a hot restart of the frontend.
if ! mkdir "$LOCK" 2>/dev/null; then
	alive && { log "already running"; start_dhcp; exit 0; }
	rmdir "$LOCK" 2>/dev/null
	mkdir "$LOCK" 2>/dev/null || exit 0
fi
trap 'rmdir "$LOCK" 2>/dev/null' EXIT INT TERM

write_conf
seed
write_action

if ! wait_iface; then
	log "$IFACE did not appear within 30 s"
	exit 1
fi
log "$IFACE present"

"$RFKILL" unblock wifi 2>/dev/null
"$IP" link set "$IFACE" up 2>/dev/null

if ! alive; then
	log "starting $WPASUP"
	"$WPASUP" -B -i "$IFACE" -c "$CONF" -C "$SOCK" >/dev/null 2>&1
	i=0
	while [ "$i" -lt 20 ] && ! alive; do
		sleep 0.25 2>/dev/null || sleep 1
		i=$((i + 1))
	done
fi

if alive; then
	log "supplicant up"
	if ! pgrep -f "wpa_cli.*tsuchi-wifi" >/dev/null 2>&1; then
		"$WPACLI" -B -p "$SOCK" -i "$IFACE" -a "$ACTION" >/dev/null 2>&1 &
	fi
	start_dhcp
else
	log "supplicant did not answer"
fi
