#!/bin/sh
# Tsuchi launcher guard: start the launcher, fall back to the stock dmenu if it
# fails to draw within 15s, crashes, or stops updating its heartbeat.
export LD_LIBRARY_PATH=/usr/lib32:/usr/lib:/mnt/vendor/lib

STOCK=/mnt/data/tsuchi/stock
SDSTOCK=/mnt/sdcard/tsuchi/stock
FBTEST=/mnt/sdcard/tsuchi/fbtest
LOG=/mnt/data/tsuchi/tsuchi.log
HEART=/tmp/tsuchi.alive

# Never execute a launch script left over from a previous session. dmenu_ln
# runs /tmp/.next only after tsuchi exits normally; a stale file here would
# otherwise relaunch the last game after a crash or reboot.
rm -f /tmp/.next

if [ -f "$STOCK" ] || [ -f "$SDSTOCK" ]; then
    exec /mnt/vendor/bin/dmenu.bin
fi
if [ -f "$FBTEST" ]; then
    exec /mnt/data/tsuchi/fbtest
fi

fail_stock() {
    echo "[guard] $1; disabling tsuchi and rebooting to stock" >>"$LOG"
    touch "$SDSTOCK"
    sync
    reboot
    sleep 30
    exec /mnt/vendor/bin/dmenu.bin
}

rm -f "$HEART"
/mnt/data/tsuchi/tsuchi >>"$LOG" 2>&1 &
pid=$!

i=0
while [ $i -lt 15 ]; do
    if [ -f "$HEART" ]; then break; fi
    if ! kill -0 $pid 2>/dev/null; then break; fi
    sleep 1
    i=$((i+1))
done

if [ ! -f "$HEART" ]; then
    kill -9 $pid 2>/dev/null
    wait $pid 2>/dev/null
    fail_stock "tsuchi did not start"
fi

# Watchdog: heartbeat must be refreshed every second.
while kill -0 $pid 2>/dev/null; do
    sleep 2
    if [ -f "$HEART" ]; then
        now=$(date +%s)
        mt=$(stat -c %Y "$HEART" 2>/dev/null || echo 0)
        if [ $((now-mt)) -gt 20 ]; then
            kill -9 $pid 2>/dev/null
            wait $pid 2>/dev/null
            fail_stock "heartbeat stale"
        fi
    fi
done

wait $pid
rc=$?
if [ $rc -ne 0 ]; then
    fail_stock "tsuchi crashed rc=$rc"
fi
exit 0
