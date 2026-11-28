#!/bin/sh
# BaseOS ships no udev daemon, so /run/udev/data is empty.  RetroArch's udev
# input driver enumerates gamepads by the ID_INPUT_JOYSTICK property, which
# libudev reads from that directory, so without it RetroArch sees no pads and
# aborts with "Cannot initialize input driver".
#
# Synthesise the two lines an input rule would have written, but only for
# devices that the kernel also exposes through joydev (an /sys/class/input/js*
# node).  That keeps the power key and the function-key keyboard out of the
# joypad list, which would otherwise show up as phantom players.
#
# Idempotent and cheap; safe to run on every launch.

set -u

data=/run/udev/data
[ -d /sys/class/input ] || exit 0

for e in /sys/class/input/event*; do
	[ -e "$e/dev" ] || continue
	dev=$(cat "$e/dev" 2>/dev/null) || continue
	[ -n "$dev" ] || continue

	# Same underlying device as a joystick node?
	target=$(readlink -f "$e/device" 2>/dev/null)
	[ -n "$target" ] || continue
	has_js=0
	for j in /sys/class/input/js*; do
		[ -e "$j/device" ] || continue
		[ "$(readlink -f "$j/device" 2>/dev/null)" = "$target" ] || continue
		has_js=1
		break
	done
	[ "$has_js" = 1 ] || continue

	mkdir -p "$data" 2>/dev/null || exit 0
	printf 'E:ID_INPUT=1\nE:ID_INPUT_JOYSTICK=1\n' > "$data/c$dev" 2>/dev/null || true
done

exit 0
