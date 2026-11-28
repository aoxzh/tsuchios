#!/bin/sh
# Tsuchi launcher entry point for BaseOS.
#
# Card layout:
#   <card>/System/launch_frontend.sh   (this file)
#   <card>/System/tsuchi              (the launcher binary)
#   <card>/tsuchi/                    (assets: font.ttf icons/ covers.pack sfx/ tex/)
#   <card>/Roms/<SYSTEM>/...           (game card layout, same as stock)
#
# BaseOS runs this from the card root, so everything below is resolved
# relative to the script and then probed for the usual mount points.

SELF_DIR=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
CARD=$(cd "$SELF_DIR/.." 2>/dev/null && pwd)

# Everything this script and the launcher print goes to a writable card first:
# BaseOS sends our stdout to /tmp/generic.log, a tmpfs file that is gone after
# the reboot a failure forces, so a launcher that died before drawing used to
# leave no trace anywhere. The launcher card may be read-only (/mnt/system when
# the games card is active), hence the list.
# BusyBox `test -w` says yes to root even on a read-only mount (it skips the
# access() check), and a failed `exec >>` ends the script: probe by opening.
can_write() { ( : >>"$1" ) 2>/dev/null; }
LOGFILE=
for d in "$CARD" /mnt/sdcard /tmp; do
    [ -d "$d" ] && can_write "$d/tsuchi-boot.log" || continue
    LOGFILE="$d/tsuchi-boot.log"
    break
done
[ -n "$LOGFILE" ] && exec >>"$LOGFILE" 2>&1
echo "--- launcher $(date 2>/dev/null) --- card=$CARD log=$LOGFILE uptime=$(cut -d' ' -f1 /proc/uptime 2>/dev/null)"
# An empty `tsuchi-debug` file on the games card turns on shell tracing for the
# next boot: remove it once the failure is understood.
[ -f /mnt/sdcard/tsuchi-debug ] && set -x

BIN=""
for c in "$SELF_DIR/tsuchi" "$CARD/System/tsuchi" "$SELF_DIR/frontend"; do
    if [ -x "$c" ] || [ -f "$c" ]; then BIN="$c"; break; fi
done
if [ -z "$BIN" ]; then
    echo "tsuchi: binary not found next to $SELF_DIR" >&2
    exit 127
fi
chmod +x "$BIN" 2>/dev/null

# Assets: the directory that holds font.ttf / icons / covers.pack / sfx / tex.
ASSETS=""
for d in "$CARD/tsuchi" "$SELF_DIR/assets" /mnt/sdcard/tsuchi /mnt/mmc/tsuchi \
         /mnt/tf2/tsuchi /mnt/tf1/tsuchi /data/tsuchi /userdata/tsuchi; do
    if [ -f "$d/font.ttf" ]; then ASSETS="$d"; break; fi
done
if [ -z "$ASSETS" ]; then
    echo "tsuchi: assets not found (need font.ttf); looked in $CARD/tsuchi and /mnt/*/tsuchi" >&2
    exit 1
fi

# Writable place for settings.bin / fav.bin / logs.
CONFIG=""
for d in /data/tsuchi /mnt/data/tsuchi /userdata/tsuchi /var/lib/tsuchi; do
    mkdir -p "$d" 2>/dev/null
    if can_write "$d/.wtest"; then rm -f "$d/.wtest"; CONFIG="$d"; break; fi
done
if [ -z "$CONFIG" ]; then
    CONFIG=/tmp/tsuchi
    mkdir -p "$CONFIG"
fi

# Card roles, the /mnt/vendor alias for the stock runtime and the joypad udev
# properties are the OS's job now (os/overlay/etc/init.d/rcS): /mnt/system is
# the system card for the whole session. The fallback mount below only matters
# on an upstream BaseOS rootfs, which unmounts TF1 after reading baseos.conf.
# (The old patch self-heal is gone on purpose: on our rootfs it would graft
# patch 0001 onto a frontend-session that no longer needs it.)
if [ -b /dev/mmcblk0p7 ] && ! mountpoint -q /mnt/system 2>/dev/null; then
    mkdir -p /mnt/system 2>/dev/null
    mount -t vfat -o ro,utf8,shortname=mixed /dev/mmcblk0p7 /mnt/system 2>/dev/null || true
fi

# ROM roots, highest priority first. Tsuchi scans all of them.
ROMS=""
for r in /mnt/sdcard/Roms /mnt/system/Roms /mnt/mmc/Roms /mnt/tf2/Roms /data/Roms \
         "$CARD/Roms" "$CARD/Games"; do
    [ -d "$r" ] || continue
    if [ -z "$ROMS" ]; then ROMS="$r"; else ROMS="$ROMS:$r"; fi
done

# Emulator hand-off: NextUI's MinUI runtime ships beside the launcher
# (tsuchi/minui/h700). play.sh maps a core name to a core file and runs it.
# TSUCHI_INLINE_LAUNCH makes tsuchi wait for the game and redraw afterwards,
# because BaseOS will not relaunch the frontend by itself.
# play.sh prefers the stock 32-bit RetroArch (card 1, <card>/stock); MinUI is
# only its fallback. Requiring MinUI here meant a card with just the stock
# runtime could not start any game. Same runtime probe as play.sh.
RUNTIME=""
for d in "$CARD/stock" /mnt/system/stock /mnt/vendor; do
    [ -x "$d/deep/retro/retroarch" ] && { RUNTIME="stock:$d"; break; }
done
[ -z "$RUNTIME" ] && [ -f "$CARD/tsuchi/minui/h700/bin/minarch.elf" ] && RUNTIME="minui"
if [ -f "$CARD/System/play.sh" ] && [ -n "$RUNTIME" ]; then
    TSUCHI_LAUNCH="sh $CARD/System/play.sh %SYS% %CORE% %ROM%"
    TSUCHI_PLAY="$CARD/System/play.sh"
    TSUCHI_INLINE_LAUNCH=1
fi
echo "runtime=${RUNTIME:-none (no stock/ or MinUI on any card: games cannot start)}"
# Nothing on BaseOS relaunches the frontend, whatever runs (an emulator or a
# PortMaster port), so always wait for it there.
[ -f /etc/baseos-release ] && TSUCHI_INLINE_LAUNCH=1

export TSUCHI_ASSETS="$ASSETS"
export TSUCHI_CONFIG="$CONFIG"
[ -n "$ROMS" ] && export TSUCHI_ROMS="$ROMS"
[ -n "$TSUCHI_LAUNCH" ] && export TSUCHI_LAUNCH
[ -n "$TSUCHI_PLAY" ] && export TSUCHI_PLAY
[ -n "$TSUCHI_INLINE_LAUNCH" ] && export TSUCHI_INLINE_LAUNCH

# Wi-Fi before the frontend: BaseOS does not manage credentials, so this
# background script starts wpa_supplicant + udhcpc from System/wifi.conf.
# It runs in parallel with the launcher (its own thread does the same thing
# and reuses the supplicant socket), because SSH must come up even when the
# launcher is stuck or has no usable key/input setup.
# SSH off flag (set from the UI): keep dropbear from coming back this boot.
SSHCTL=""
for s in "$CARD/System/ssh-ctl.sh" /mnt/system/System/ssh-ctl.sh; do
    [ -f "$s" ] && { SSHCTL="$s"; break; }
done
[ -n "$SSHCTL" ] && (sh "$SSHCTL" boot >/dev/null 2>&1 &)

WIFI_UP=""
for w in "$CARD/System/wifi-up.sh" /mnt/system/System/wifi-up.sh \
         /mnt/sdcard/System/wifi-up.sh /mnt/mmc/System/wifi-up.sh; do
    [ -f "$w" ] && { WIFI_UP="$w"; break; }
done
if [ -n "$WIFI_UP" ]; then
    TSUCHI_CONFIG="$CONFIG" TSUCHI_CARD="$CARD" sh "$WIFI_UP" >/dev/null 2>&1 &
fi

# Power daemon: POWER short/long press, idle screen-off and sleep, MENU+VOL
# brightness, HDMI hot-plug. Same binary in --powerd mode; it keeps running
# while games own the screen and exits with the session. One instance only
# (it checks its pid file), so a launcher restart does not stack daemons.
"$BIN" --powerd --config "$CONFIG" >/dev/null 2>&1 &

{
    echo "--- $(date 2>/dev/null) ---"
    echo "bin=$BIN assets=$ASSETS config=$CONFIG roms=$ROMS launch=$TSUCHI_LAUNCH inline=$TSUCHI_INLINE_LAUNCH"
} >> "$CONFIG/tsuchi.log" 2>/dev/null

echo "bin=$BIN assets=$ASSETS config=$CONFIG roms=$ROMS launch=$TSUCHI_LAUNCH inline=$TSUCHI_INLINE_LAUNCH"

# Do not exec the launcher: it is a long-lived process that can die from a
# signal, and `exec` here would take the shell with it, losing the exit status
# -- the one fact the next boot needs. Run it, record how it ended, sync.
"$BIN"
rc=$?
echo "launcher: tsuchi exited rc=$rc uptime=$(cut -d' ' -f1 /proc/uptime 2>/dev/null)"
sync
exit "$rc"
