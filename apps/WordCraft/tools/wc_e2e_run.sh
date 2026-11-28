#!/bin/bash
# Run the uinput-driven WordCraft E2E test, then restore the stock front-end.
set -u
restore() {
    rm -f /tmp/.next
    systemctl start launcher 2>/dev/null
    sleep 8
}
trap restore EXIT

systemctl stop launcher 2>/dev/null
sleep 1
killall -9 dmenu_ln loadapp.sh 2>/dev/null
sleep 1
killall -9 dmenu.bin 2>/dev/null
sleep 1
python3 /tmp/wc_e2e.py
