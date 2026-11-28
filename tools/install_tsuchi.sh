#!/bin/bash
set -u
DM=/mnt/vendor/ctrl/dmenu_ln
BAK=/mnt/vendor/ctrl/dmenu_ln.stock
if [ ! -x /mnt/data/tsuchi/tsuchi ]; then echo "ERROR: /mnt/data/tsuchi/tsuchi missing"; exit 1; fi
if [ ! -f /mnt/data/tsuchi/tsuchi_guard.sh ]; then echo "ERROR: guard missing"; exit 1; fi
mkdir -p /mnt/data/tsuchi
if [ ! -f "$BAK" ]; then cp -a "$DM" "$BAK"; echo "backup: $BAK"; fi
python3 - <<'PY'
import os,sys
p='/mnt/vendor/ctrl/dmenu_ln'
s=open(p,encoding='utf-8',errors='replace').read()
if 'tsuchi_guard' in s:
    print('already patched')
else:
    old='CMD="/mnt/vendor/bin/dmenu.bin"'
    if old not in s:
        print('ERROR: anchor not found'); sys.exit(2)
    new=old+'\nif [ -x /mnt/data/tsuchi/tsuchi ] && [ -f /mnt/data/tsuchi/tsuchi_guard.sh ]; then\n\tCMD="/mnt/data/tsuchi/tsuchi_guard.sh"\nfi'
    s=s.replace(old,new,1)
    tmp='/mnt/vendor/ctrl/dmenu_ln.new'
    open(tmp,'w',encoding='utf-8').write(s)
    os.chmod(tmp,0o755)
    os.replace(tmp,p)
    print('patched')
PY
if [ $? -ne 0 ]; then echo "ERROR: patch failed"; exit 2; fi
rm -f /mnt/data/tsuchi/stock
echo "=== dmenu_ln head ==="
head -25 "$DM"
echo "=== ready: reboot to test tsuchi; run restore_stock.sh to revert ==="
