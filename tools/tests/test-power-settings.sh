#!/bin/sh
# Offline checks for system.conf, the RetroArch override, the power daemon's
# lifecycle and the sleep script. Linux/WSL with qemu-aarch64 (the launcher is
# an aarch64 binary). Nothing here touches real hardware: hardware writes are
# off (TSUCHI_NO_HW) and the sleep script writes to a file, not /sys/power.
#
#   sh tools/tests/test-power-settings.sh
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
BIN=${TSUCHI_BIN:-$REPO/work/cross/tsuchi}
QEMU=$(command -v qemu-aarch64 || command -v qemu-aarch64-static) || { echo "SKIP: no qemu-aarch64"; exit 0; }
[ -x "$BIN" ] || { echo "SKIP: no $BIN (tools/build_cross.py)"; exit 0; }
T=$(mktemp -d); trap 'kill $PD 2>/dev/null || true; rm -rf "$T"' EXIT
PD=
fail() { echo "FAIL: $*"; exit 1; }
run() { TSUCHI_NO_HW=1 "$QEMU" "$BIN" --config "$T/cfg" "$@"; }

# 1. defaults, then --set round-trips and leaves unknown keys alone
mkdir -p "$T/cfg"
printf 'future_key=7\n' > "$T/cfg/system.conf"
out=$(run --get)
echo "$out" | grep -q '"sleep_after":15' || fail "default sleep_after: $out"
echo "$out" | grep -q '"intro":1' || fail "default intro"
run --set sleep_after=30 --set ab_swap=1 >/dev/null
grep -qx 'sleep_after=30' "$T/cfg/system.conf" || fail "sleep_after not saved"
grep -qx 'future_key=7' "$T/cfg/system.conf" || fail "unknown key dropped"
run --set bogus=1 >/dev/null 2>&1 && fail "unknown key accepted"

# 2. RetroArch override follows the mapping
O="$T/cfg/retroarch-override.cfg"
[ -f "$O" ] || fail "no override written"
grep -qx 'network_cmd_enable = "true"' "$O" || fail "network commands off"
grep -qx 'savestate_auto_save = "true"' "$O" || fail "quick save default off"
grep -qx 'savestate_auto_load = "false"' "$O" || fail "quick resume default on"
run --set auto_resume=1 --set auto_save=0 >/dev/null
grep -qx 'savestate_auto_save = "false"' "$O" || fail "quick save toggle"
grep -qx 'savestate_auto_load = "true"' "$O" || fail "quick resume toggle"
run --set auto_resume=0 --set auto_save=1 >/dev/null
# ab_swap=1: logical a is driven by physical B (BTN_EAST, RA index 1),
# b by physical A (BTN_SOUTH, RA index 0)
grep -qx 'input_player1_a_btn = "1"' "$O" || fail "A/B swap: $(grep player1_a_btn "$O")"
grep -qx 'input_player1_b_btn = "0"' "$O" || fail "A/B swap b"
grep -qx 'input_player1_x_btn = "3"' "$O" || fail "x untouched"
grep -qx 'input_enable_hotkey_btn = "12"' "$O" || fail "menu index"
grep -qx 'input_menu_toggle_btn = "nul"' "$O" || fail "menu alone = daemon"
grep -qx 'input_save_state_btn = "5"' "$O" || fail "save = R1"
# remap: logical START driven by physical SELECT (8 -> RA index 6)
run --set km_start=8 >/dev/null
grep -qx 'input_player1_start_btn = "6"' "$O" || fail "remap start: $(grep player1_start "$O")"
# hotkey off
run --set hk_shot=11 >/dev/null
grep -qx 'input_screenshot_btn = "nul"' "$O" || fail "hotkey off"
run --set ab_swap=0 --set km_start=9 >/dev/null
grep -qx 'input_player1_a_btn = "0"' "$O" || fail "A/B restored"

# 3. power daemon: starts once, reloads on SIGHUP, stops on SIGTERM
rm -f /tmp/tsuchi-powerd.pid
"$QEMU" "$BIN" --powerd --config "$T/cfg" & PD=$!
i=0; while [ ! -s /tmp/tsuchi-powerd.pid ] && [ $i -lt 50 ]; do sleep 0.1; i=$((i+1)); done
[ -s /tmp/tsuchi-powerd.pid ] || fail "daemon wrote no pid file"
"$QEMU" "$BIN" --powerd --config "$T/cfg" 2>&1 | grep -q "already running" || fail "second daemon started"
kill -HUP "$(cat /tmp/tsuchi-powerd.pid)"
sleep 0.5
kill -0 "$PD" || fail "daemon died on SIGHUP"
kill -TERM "$PD"; wait "$PD" 2>/dev/null || true; PD=
[ ! -e /tmp/tsuchi-powerd.pid ] || fail "pid file left behind"
grep -q "powerd start" "$T/cfg/powerd.log" || fail "no daemon log"

# 4. sleep script: syntax, lock, and the suspend write
sh -n "$REPO/os/overlay/usr/sbin/tsuchi-sleep"
sh -n "$REPO/os/overlay/usr/sbin/tsuchi-hdmi"
: > "$T/state"
TSUCHI_SLEEP_LOCK="$T/sleep.lock" TSUCHI_POWER_STATE="$T/state" TSUCHI_CONFIG="$T/cfg" TSUCHI_OFF_AFTER_H=0 sh "$REPO/os/overlay/usr/sbin/tsuchi-sleep"
[ "$(cat "$T/state")" = mem ] || fail "sleep script did not write mem"
grep -q resume "$T/cfg/sleep.log" || fail "sleep script did not log resume"
[ ! -e "$T/sleep.lock" ] || fail "lock left behind"

echo "PASS test-power-settings"
