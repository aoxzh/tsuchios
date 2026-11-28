#!/bin/sh
# Offline check for tools/baseos/System/wifi-up.sh (the card-side BaseOS
# Wi-Fi bring-up). Uses fake wpa_supplicant / wpa_cli / ip / udhcpc and the
# loopback interface as a stand-in for wlan0.
#
#   sh tools/wifi_up_selftest.sh
set -e

ROOT=$(cd "$(dirname "$0")/.." && pwd)
TMP=${TMPDIR:-/tmp}/tsuchi-wifiup-test
LOG="$TMP/wpa_cli.log"
IPLOG="$TMP/ip.log"
STARTED="$TMP/wpa.started"

rm -rf "$TMP"
mkdir -p "$TMP/bin" "$TMP/cfg" "$TMP/card/System"
: > "$LOG"
: > "$IPLOG"

cat > "$TMP/bin/wpa_supplicant" <<'EOF'
#!/bin/sh
touch "$WPA_STARTED"
exit 0
EOF

cat > "$TMP/bin/wpa_cli" <<'EOF'
#!/bin/sh
while [ $# -gt 0 ]; do
	case "$1" in
		-p) shift 2 ;;
		-i) shift 2 ;;
		-a) shift 2 ;;
		-B) shift ;;
		*) break ;;
	esac
done
echo "$*" >> "$WPA_LOG"
case "$1" in
	ping) [ -f "$WPA_STARTED" ] && echo PONG || exit 1 ;;
	*) echo OK ;;
esac
EOF

cat > "$TMP/bin/ip" <<'EOF'
#!/bin/sh
echo "ip $*" >> "$IP_LOG"
exit 0
EOF

cat > "$TMP/bin/udhcpc" <<'EOF'
#!/bin/sh
echo "udhcpc $*" >> "$IP_LOG"
exit 0
EOF

for t in rfkill; do
	printf '#!/bin/sh\nexit 0\n' > "$TMP/bin/$t"
done
chmod +x "$TMP"/bin/*
# fake killall: "-0 udhcpc" answers from $UDHCPC_RUNNING (1 = a client runs),
# every other call is recorded.
cat > "$TMP/bin/killall" <<'EOF'
#!/bin/sh
if [ "$1" = -0 ]; then [ "${UDHCPC_RUNNING:-0}" = 1 ]; exit $?; fi
echo "killall $*" >> "$IP_LOG"
exit 0
EOF
chmod +x "$TMP/bin/killall"

cat > "$TMP/card/System/wifi.conf" <<'EOF'
# test credentials: quotes and backslashes must survive the seed step
ssid=My Net's WiFi
password=p@ss'"\word
EOF

run() {
	PATH="$TMP/bin:$PATH" \
	WPA_LOG="$LOG" WPA_STARTED="$STARTED" IP_LOG="$IPLOG" \
	TSUCHI_CONFIG="$TMP/cfg" TSUCHI_CARD="$TMP/card" TSUCHI_WIFI_IFACE=lo \
		sh "$ROOT/tools/baseos/System/wifi-up.sh"
}

fail() { echo "FAIL: $*" >&2; echo "--- wifi.log ---" >&2; cat "$TMP/cfg/wifi.log" >&2 2>/dev/null; exit 1; }

run

CONF="$TMP/cfg/wifi/wpa_supplicant.conf"
[ -f "$CONF" ] || fail "no supplicant config written"
grep -q 'ctrl_interface=/tmp/tsuchi-wifi' "$CONF" || fail "wrong ctrl_interface"
grep -q 'ssid="My Net'\''s WiFi"' "$CONF" || fail "ssid not escaped correctly"
grep -q 'psk="p@ss'\''\\"\\\\word"' "$CONF" || fail "psk not escaped correctly"
grep -q 'add_network\|scan' "$LOG" && fail "should not scan at boot"
grep -q '^ping$' "$LOG" || fail "supplicant was never probed"
grep -q 'udhcpc -i lo -b' "$IPLOG" || fail "udhcpc was not started"

# Second run must reuse the daemon and not seed a second network block.
COUNT1=$(grep -c '^network=' "$CONF")
run
COUNT2=$(grep -c '^network=' "$CONF")
[ "$COUNT1" = "$COUNT2" ] || fail "second run duplicated the network block"

echo "  ok: config seeded, supplicant reused, dhcp started"

# wpa_cli -a hook: one udhcpc for the session, the address survives a
# disconnect (regression: every wake from sleep killed udhcpc and started a
# fresh one, which deletes the address first: 30-80 s off the network).
ACT="$TMP/cfg/wifi/wpa_action.sh"
[ -x "$ACT" ] || fail "no wpa_action.sh written"
hook() { : > "$IPLOG"; PATH="$TMP/bin:$PATH" IP_LOG="$IPLOG" UDHCPC_RUNNING=$1 sh "$ACT" lo "$2"; sleep 0.2; }
hook 1 DISCONNECTED
[ -s "$IPLOG" ] && fail "DISCONNECTED touched DHCP: $(cat "$IPLOG")"
hook 1 CONNECTED
grep -q 'killall -USR1 udhcpc' "$IPLOG" || fail "CONNECTED did not ask the running udhcpc to renew"
grep -q '^udhcpc' "$IPLOG" && fail "CONNECTED started a second udhcpc"
grep -q 'killall udhcpc' "$IPLOG" && fail "CONNECTED killed udhcpc"
hook 0 CONNECTED
grep -q 'udhcpc -i lo -b' "$IPLOG" || fail "CONNECTED without a client did not start one"
# start_dhcp with a client already running must not start another
: > "$IPLOG"; export UDHCPC_RUNNING=1; run; unset UDHCPC_RUNNING
grep -q '^udhcpc' "$IPLOG" && fail "a second udhcpc was started while one runs"
echo "  ok: wpa hook keeps the address on disconnect, renews on connect, one udhcpc"
echo "--- $CONF ---"
cat "$CONF"
echo "--- wifi.log ---"
cat "$TMP/cfg/wifi.log"
echo "--- wpa_cli calls ---"
cat "$LOG"
