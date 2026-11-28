#!/bin/sh
# Offline check for src/wifi.c: run the launcher's network backend against fake
# wpa_cli / wpa_supplicant tools, so the BaseOS code path (and its shell
# quoting) is exercised without a handheld.
#
#   wsl -d Ubuntu-26.04 -- bash -lc 'sh tools/wifi_selftest.sh'
#
# Needs qemu-aarch64 (same as tools/build_cross.py --smoke).
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
BIN=${1:-$ROOT/work/cross/tsuchi}
TMP=${TMPDIR:-/tmp}/tsuchi-wifi-selftest
LOG="$TMP/wpa_cli.log"
STARTED="$TMP/wpa.started"

rm -rf "$TMP"
mkdir -p "$TMP/bin" "$TMP/card/tsuchi" "$TMP/card/System" "$TMP/card/Roms/FC" "$TMP/cfg"
: > "$LOG"

cat > "$TMP/bin/wpa_supplicant" <<'EOF'
#!/bin/sh
# -B daemonises; the marker makes the fake wpa_cli answer PONG afterwards.
touch "$WPA_STARTED"
exit 0
EOF

cat > "$TMP/bin/wpa_cli" <<'EOF'
#!/bin/sh
# Answer like a supplicant that is already associated.
while [ $# -gt 0 ]; do
	case "$1" in
		-p) SOCK="$2"; shift 2 ;;
		-i) IFACE="$2"; shift 2 ;;
		-a) shift 2 ;;
		-B) shift ;;
		*) break ;;
	esac
done
echo "$*" >> "$WPA_LOG"
case "$1" in
	ping)
		if [ -f "$WPA_STARTED" ]; then echo PONG; else exit 1; fi
		;;
	scan) echo OK ;;
	scan_results)
		printf 'bssid / frequency / signal level / flags / ssid\n'
		printf 'aa:bb:cc:dd:ee:01\t2412\t-42\t[WPA2-PSK-CCMP][ESS]\tExampleNet\n'
		printf 'aa:bb:cc:dd:ee:02\t2437\t-71\t[WPA2-PSK-CCMP][ESS]\tExampleNet\n'
		printf 'aa:bb:cc:dd:ee:03\t5180\t-55\t[ESS]\tOpen Cafe\n'
		printf 'aa:bb:cc:dd:ee:04\t2462\t-88\t[WPA2-PSK-CCMP][ESS]\t\n'
		;;
	add_network) echo 3 ;;
	list_networks)
		printf 'network id / ssid / bssid / flags\n'
		printf '1\tExampleNet\tany\t[CURRENT]\n'
		;;
	status) printf 'wpa_state=COMPLETED\nssid=ExampleNet\nip_address=192.0.2.42\n' ;;
	*) echo OK ;;
esac
EOF

printf '#!/bin/sh\nexit 1\n' > "$TMP/bin/pgrep"
for t in rfkill ip udhcpc killall grep; do
	printf '#!/bin/sh\nexit 0\n' > "$TMP/bin/$t"
done
chmod +x "$TMP"/bin/*

cat > "$TMP/card/System/wifi.conf" <<'EOF'
# seeded by tools/wifi_selftest.sh
ssid=My Net's WiFi
password=p@ss'"word
EOF

if [ -f "$ROOT/assets/default.ttf" ]; then
	cp "$ROOT/assets/default.ttf" "$TMP/card/tsuchi/font.ttf"
else
	echo "wifi_selftest: assets/default.ttf missing; text rendering will fail" >&2
fi
echo x > "$TMP/card/Roms/FC/001 x.nes"

export PATH="$TMP/bin:$PATH"
export WPA_LOG="$LOG"
export WPA_STARTED="$STARTED"
export TSUCHI_WIFI_FAKE=1
export TSUCHI_ASSETS="$TMP/card/tsuchi"
export TSUCHI_CONFIG="$TMP/cfg"
export TSUCHI_ROMS="$TMP/card/Roms"

qemu-aarch64 "$BIN" --wifitest 2>&1 | sed 's/^/  /'

echo "--- $TMP/cfg/wifi/wpa_supplicant.conf ---"
cat "$TMP/cfg/wifi/wpa_supplicant.conf"
echo "--- wpa_cli calls ---"
cat "$LOG"
