#!/bin/sh
# Hardware validation checklist for a TsuchiOS handheld.
#
# Run it on the device (SSH, ADB or a terminal):
#   ssh root@tsuchi.local 'sh -s' < tools/validate-hardware.sh
#
# It checks the parts a script can see; the visual and pairing steps that need
# a person are printed at the end. Exit 0 means every automated check passed.
set -u
fail=0
ok()   { printf 'PASS  %s\n' "$*"; }
bad()  { printf 'FAIL  %s\n' "$*"; fail=$((fail + 1)); }
todo() { printf 'TODO  %s\n' "$*"; }

echo "== TsuchiOS hardware validation =="
echo "date: $(date 2>/dev/null)"
echo "kernel: $(uname -r 2>/dev/null)"
echo "release: $(sed -n 's/^TSUCHIOS_VERSION=//p' /etc/os-release 2>/dev/null)"
echo "board: $(cat /mnt/vendor/oem/board.ini 2>/dev/null | head -n1)"

echo
echo "== display =="
modes=$(cat /sys/class/graphics/fb0/modes 2>/dev/null)
[ -n "$modes" ] && ok "fb0 modes: $modes" || bad "no /sys/class/graphics/fb0/modes"
size=$(cat /sys/class/graphics/fb0/virtual_size 2>/dev/null)
[ -n "$size" ] && ok "fb0 virtual size: $size" || bad "no fb0 virtual_size"
if command -v osctl >/dev/null 2>&1; then
	osctl doctor >/tmp/hw-doctor.json 2>/dev/null && ok "osctl doctor" || bad "osctl doctor"
	osctl ui screen home >/dev/null 2>&1 && ok "ui screen home ack" || bad "ui screen home"
	osctl shot /tmp/hw-home.bmp >/dev/null 2>&1 && [ -s /tmp/hw-home.bmp ] \
		&& ok "screenshot /tmp/hw-home.bmp" || bad "screenshot"
	osctl ui key down >/dev/null 2>&1 && ok "ui key down ack" || bad "ui key down"
	osctl save status >/dev/null 2>&1 && ok "save sharing status" || bad "save sharing status"
else
	bad "osctl not in PATH"
fi

echo
echo "== radios =="
if command -v osctl >/dev/null 2>&1; then
	osctl wifi status >/tmp/hw-wifi.json 2>/dev/null && ok "wifi status" || bad "wifi status"
fi
if command -v bluetoothctl >/dev/null 2>&1; then
	bluetoothctl show 2>/dev/null | grep -q "Powered: yes" \
		&& ok "bluetooth powered" || todo "bluetooth not powered (turn it on from the Bluetooth page)"
else
	todo "bluetoothctl not installed"
fi

echo
echo "== stock apps / cores =="
for p in \
	/mnt/system/stock/deep/retro/retroarch \
	/mnt/system/stock/deep/ppsspp/PPSSPPSDL \
	/mnt/system/stock/deep/drastic/drastic \
	/mnt/system/stock/deep/openBOR/OpenBOR.dge \
	/mnt/vendor/deep/ppsspp/PPSSPPSDL \
	/mnt/vendor/deep/drastic/drastic; do
	[ -e "$p" ] && ok "present: $p"
done
cores=$(osctl cores 2>/dev/null | wc -l)
[ "$cores" -gt 0 ] && ok "installed cores: $cores" || bad "osctl cores is empty"

echo
echo "== update plumbing =="
command -v curl >/dev/null 2>&1 && ok "curl" || command -v wget >/dev/null 2>&1 && ok "wget" || bad "neither curl nor wget"
if command -v osctl >/dev/null 2>&1; then
	osctl update >/dev/null 2>&1; [ $? -eq 2 ] && ok "osctl update usage" || bad "osctl update usage"
fi

echo
echo "== human checks =="
todo "640x480 / 720x480 / 480x640 panel: text readable, no clipping, correct orientation"
todo "Bluetooth PIN/confirmation device: Bluetooth page -> SELECT -> type code -> A"
todo "PSP / NDS / OpenBOR: launch one game from each stock app and return with MENU+SELECT"
todo "OTA: copy a .bosupd to the card root or run osctl update <url>, reboot, confirm the version"
todo "screenshots: review /tmp/hw-home.bmp and compare with docs/img"

echo
if [ "$fail" -eq 0 ]; then
	echo "AUTOMATED CHECKS PASSED; finish the human checks above"
	exit 0
fi
echo "AUTOMATED CHECKS FAILED: $fail"
exit 1
