#!/bin/sh
# launch_frontend.sh in the card layouts rcS builds, with BusyBox sh:
#   one card: the card rw at /mnt/sdcard, a read-only bind of it at /mnt/system
#   two cards: system card read-only at /mnt/system, games card rw at /mnt/sdcard
# Regression: BusyBox `test -w` is true for root on a read-only mount, so the
# script picked /mnt/system for its log, `exec >>` failed and it exited rc=1
# before starting the launcher (device: "Frontend exited rc=1 after 0s").
# Needs Docker (privileged, for the bind mounts).
set -eu
command -v docker >/dev/null || { echo "SKIP: no docker"; exit 0; }
R=$(cd "$(dirname "$0")/../.." && pwd)
for layout in one two; do
	docker run --rm --privileged -i -e LAYOUT=$layout \
		-v "$R/tools/baseos/System/launch_frontend.sh":/in/launch_frontend.sh:ro \
		alpine:3.20 sh -eu <<'IN'
mkdir -p /card/System /card/tsuchi /games /mnt/sdcard /mnt/system /data
cp /in/launch_frontend.sh /card/System/launch_frontend.sh
printf '#!/bin/sh\ncase "$1" in --powerd) exit 0;; esac\necho "fake tsuchi ran launch=$TSUCHI_LAUNCH"\n' > /card/System/tsuchi
# Stock 32-bit RetroArch runtime only, no MinUI: games must still launch.
mkdir -p /card/stock/deep/retro && : > /card/System/play.sh
printf '#!/bin/sh\n' > /card/stock/deep/retro/retroarch && chmod +x /card/stock/deep/retro/retroarch
chmod +x /card/System/tsuchi
: > /card/tsuchi/font.ttf
if [ "$LAYOUT" = one ]; then
	mount -o bind /card /mnt/sdcard
	mount -o bind /mnt/sdcard /mnt/system && mount -o remount,ro,bind /mnt/system
else
	mount -o bind /card /mnt/system && mount -o remount,ro,bind /mnt/system
	mount -o bind /games /mnt/sdcard
fi
cd /mnt/system
rc=0; /bin/sh /mnt/system/System/launch_frontend.sh > /tmp/fe.log 2>&1 || rc=$?
[ "$rc" = 0 ] || { echo "FAIL ($LAYOUT card): rc=$rc"; cat /tmp/fe.log; exit 1; }
grep -q 'fake tsuchi ran' /mnt/sdcard/tsuchi-boot.log \
	|| { echo "FAIL ($LAYOUT card): launcher did not run or log not on /mnt/sdcard"; exit 1; }
grep -q 'config=/data/tsuchi' /mnt/sdcard/tsuchi-boot.log || { echo "FAIL ($LAYOUT card): config dir"; exit 1; }
grep -q 'fake tsuchi ran launch=sh /mnt/system/System/play.sh %SYS% %CORE% %ROM%' /mnt/sdcard/tsuchi-boot.log \
	|| { echo "FAIL ($LAYOUT card): no game launch with only the stock runtime"; cat /mnt/sdcard/tsuchi-boot.log; exit 1; }
echo "ok: $LAYOUT-card layout starts the launcher and logs to /mnt/sdcard"
IN
done
echo "PASS test-onecard-launch"
