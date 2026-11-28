#!/bin/bash
set -u
DM=/mnt/vendor/ctrl/dmenu_ln
BAK=/mnt/vendor/ctrl/dmenu_ln.stock
if [ -f "$BAK" ]; then
    cp -a "$BAK" "$DM"
    echo "restored $DM from backup"
else
    echo "ERROR: backup $BAK not found"
fi
touch /mnt/data/tsuchi/stock
sync
echo "stock flag set; reboot to return to the stock launcher"
