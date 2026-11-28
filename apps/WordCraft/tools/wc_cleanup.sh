#!/bin/bash
# Kill only the WordCraft test/installation processes, never Tsuchi or its build.
for pat in "/mnt/mmc/Roms/APPS/WordCraft/main.py" "/mnt/data/wc_test/main.py"; do
    pids=$(ps -eo pid,args | grep -F "$pat" | grep -v grep | awk '{print $1}')
    if [ -n "$pids" ]; then
        echo "killing $pat: $pids"
        kill -9 $pids 2>/dev/null
    fi
done
pids=$(ps -eo pid,comm | awk '$2=="volumeCtrl.dge"{print $1}')
if [ -n "$pids" ]; then
    echo "killing volumeCtrl: $pids"
    kill -9 $pids 2>/dev/null
fi
sleep 1
ps -eo pid,comm,args | grep -E 'WordCraft/main.py|wc_test/main.py|volumeCtrl' | grep -v grep || true
echo cleaned
