#!/bin/sh
# Simulate BaseOS card hand-off and frontend discovery with the REAL scripts,
# so "it hangs at the boot logo" can be debugged without a device reboot.
#
# Host requirements: Linux (WSL is fine), root, mount namespaces.
#
# Variants, each in its own mount namespace:
#   stock   BaseOS as shipped, games card inserted and carrying no frontend:
#           rcS mounts the system card (TF1 p7) read-only at /mnt/system,
#           unmounts it in the background, and frontend-session only looks on
#           /mnt/sdcard (the games card).
#   v1      patch 0001 v1: the fallback reads /mnt/system but nothing keeps it
#           mounted. This is the configuration that produced "ADD FRONTEND TO
#           SD CARD" on the device.
#   system  patch 0002 (rcS keeps TF1 mounted) + patch 0001 v4 (fallback uses
#           it): the frontend lives on the system card, the games card holds
#           Roms/ only.
#   os      our own OS (os/overlay): rcS mounts the system card for the whole
#           session, frontend-session runs its frontend first, without exec,
#           and records the exit status in /data/os/boot.log.
#   os-one  our OS with only the system card: p7 is /mnt/sdcard (rw) and
#           /mnt/system is a read-only bind of it.
#
# Usage: sh tools/baseos/sim/boot-path-sim.sh [stock|v1|system|os|os-one|all]

set -u

REPO=$(cd "$(dirname "$0")/../../.." && pwd)
BASEOS=${BASEOS:-/tmp/baseos}          # clone of github.com/pvaibhav/BaseOS
WORK=${WORK:-/tmp/tsuchi-sim}
OVERLAY="$BASEOS/overlay"
OS_OVERLAY="$REPO/os/overlay"

die() { echo "sim: $*" >&2; exit 1; }

[ -f "$OVERLAY/usr/sbin/frontend-session" ] || \
	die "BaseOS clone not found at $BASEOS (git clone https://github.com/pvaibhav/BaseOS)"
[ -f "$REPO/tools/baseos/patches/0001-frontend-system-card.sh" ] || die "patch 0001 missing"
[ "$(id -u)" = 0 ] || die "run as root (mount namespaces)"

# ---------------------------------------------------------------- fixtures
# card1 = system card (TF1 p7): launcher, assets, patches.
# card2 = games card (TF2 p1): Roms/ only, no frontend.
build_fixtures() {
	rm -rf "$WORK"
	mkdir -p "$WORK/card1/System/patches" "$WORK/card1/tsuchi" \
	         "$WORK/card2/Roms/FC" "$WORK/card2/System" "$WORK/data" "$WORK/run"

	cp "$REPO/tools/baseos/System/launch_frontend.sh" "$WORK/card1/System/"
	cp "$REPO/tools/baseos/System/play.sh" "$WORK/card1/System/"
	cp "$REPO/tools/baseos/patches/0001-frontend-system-card.sh" "$WORK/card1/System/patches/"
	: > "$WORK/card1/tsuchi/font.ttf"
	: > "$WORK/card1/tsuchi/covers.pack"
	: > "$WORK/card2/Roms/FC/1942.nes"

	# The launcher binary: a stand-in that records how it was started. It lives
	# on the read-only system card, exactly like the real one.
	cat > "$WORK/card1/System/tsuchi" <<'EOF'
#!/bin/sh
printf 'TSUCHI STARTED assets=%s config=%s roms=%s cwd=%s\n' \
	"$TSUCHI_ASSETS" "$TSUCHI_CONFIG" "$TSUCHI_ROMS" "$PWD" >> /mnt/sdcard/sim-tsuchi.log
EOF
	chmod 755 "$WORK/card1/System/tsuchi"

	cp "$OVERLAY/usr/sbin/frontend-session" "$WORK/frontend-session.stock"

	# patch 0001 v1: read /mnt/system, assuming rcS left it mounted.
	awk '/^if \[ "\$CARD_MISSING" -eq 0 \] && \[ -f "\$LAUNCH" \]; then/ {
		print "# tsuchi: the system card (TF1 p7) may hold the frontend too"
		print "if [ -z \"$LAUNCH\" ] && [ -f /mnt/system/System/launch_frontend.sh ]; then"
		print "\tLAUNCH=/mnt/system/System/launch_frontend.sh"
		print "\tFRONTEND=generic"
		print "\tSD=/mnt/system"
		print "fi"
	} { print }' "$WORK/frontend-session.stock" > "$WORK/frontend-session.v1"

	# patch 0001 v4 (current in the repo) applied to a root tree.
	mkdir -p "$WORK/root2/usr/sbin"
	cp "$WORK/frontend-session.stock" "$WORK/root2/usr/sbin/frontend-session"
	sh "$REPO/tools/baseos/patches/0001-frontend-system-card.sh" "$WORK/root2" >/dev/null || \
		die "patch 0001 does not apply to BaseOS HEAD - it drifted"
	sh -n "$WORK/root2/usr/sbin/frontend-session" || die "patched session is not valid sh"
	cp "$WORK/root2/usr/sbin/frontend-session" "$WORK/frontend-session.system"
}

# ---------------------------------------------------------------- runner
# $1 variant  $2 frontend-session  $3 unmount|keep|one  (what rcS left mounted)
# $4 overlay that provides boot-log.sh (upstream unless given)
run_variant() {
	variant=$1 script=$2 keepit=$3 overlay=${4:-$OVERLAY}
	rm -rf "$WORK/data"; mkdir -p "$WORK/data"
	rm -f "$WORK/run/os-frontend-fails"

	rm -rf "$WORK/usrsbin"; mkdir -p "$WORK/usrsbin"
	cp "$script" "$WORK/usrsbin/frontend-session"
	printf '#!/bin/sh\necho "$*" >> /mnt/sdcard/sim-update.log\n' > "$WORK/usrsbin/baseos-update"
	# No real waiting: BaseOS own session test stubs sleep the same way.
	printf '#!/bin/sh\nexit 0\n' > "$WORK/usrsbin/sleep"
	chmod 755 "$WORK/usrsbin/frontend-session" "$WORK/usrsbin/baseos-update" "$WORK/usrsbin/sleep"

	echo "------------------------------ $variant"
	timeout 30 unshare -m --propagation private sh -c '
		W='"$WORK"'; keep='"$keepit"'
		mkdir -p /mnt/system /mnt/sdcard /data /run /usr/share/baseos
		if [ "$keep" = keep ]; then
			# patch 0002: TF1 stays mounted read-only for the whole session.
			mount --bind "$W/card1" /mnt/system
			mount -o remount,ro,bind /mnt/system
		fi
		# keep=unmount models rcS: mounted for baseos.conf, then unmounted in
		# the background. /mnt/system is an empty directory afterwards.
		if [ "$keep" = one ]; then
			# our rcS with one card: p7 rw at /mnt/sdcard, ro bind at /mnt/system.
			mount --bind "$W/card1" /mnt/sdcard
			mount --bind /mnt/sdcard /mnt/system
			mount -o remount,ro,bind /mnt/system
		else
			mount --bind "$W/card2" /mnt/sdcard
		fi
		mount --bind "$W/data" /data
		mount --bind "$W/run" /run
		ln -sfn /mnt/sdcard /mnt/SDCARD
		# A private /usr/sbin keeps the host out of the simulation.
		mount --bind "$W/usrsbin" /usr/sbin
		mkdir -p /usr/share/baseos
		: > /usr/share/baseos/boot-log.sh
		mount --bind '"$overlay"'/usr/share/baseos/boot-log.sh \
			/usr/share/baseos/boot-log.sh
		[ -e /dev/mali0 ] || : > /dev/mali0
		rm -f /mnt/sdcard/sim-tsuchi.log /mnt/sdcard/sim-update.log \
			/mnt/sdcard/baseos-boot.log
		export PATH=/usr/sbin:/usr/bin:/bin:/sbin
		# BusyBox init respawns the session; a frontend that returns is a crash.
		n=0; rc=0
		while [ $n -lt 3 ]; do
			n=$((n + 1))
			sh /usr/sbin/frontend-session
			rc=$?
			[ -s /mnt/sdcard/sim-tsuchi.log ] && break
		done
		echo "respawns=$n last_rc=$rc"
	' > "$WORK/out.$variant" 2>&1
	sed "s/^/  /" "$WORK/out.$variant"

	games=card2; [ "$keepit" != one ] || games=card1
	tsuchi_log=$(cat "$WORK/$games/sim-tsuchi.log" 2>/dev/null || echo 'never started')
	trail_log=$(grep -h 'Frontend exited' "$WORK/data/os/boot.log" 2>/dev/null | tail -1)
	boot_log=$(tail -3 "$WORK/$games/baseos-boot.log" 2>/dev/null | tr '\n' '|')
	echo "  tsuchi: $tsuchi_log"
	echo "  log:    $boot_log"
	case $variant in
	stock|v1)
		case $tsuchi_log in
		'never started') echo "  PASS   no frontend found, as on the device" ;;
		*) echo "  FAIL   a frontend started from a card BaseOS never looks at"
		   exit 1 ;;
		esac ;;
	system)
		case $tsuchi_log in
		*'assets=/mnt/system/tsuchi'*'roms=/mnt/sdcard/Roms'*)
			echo "  PASS   launcher runs from the read-only system card, Roms from the games card" ;;
		*) echo "  FAIL   the system card frontend did not run"; exit 1 ;;
		esac ;;
	os|os-one)
		echo "  trail:  $trail_log"
		case $tsuchi_log in
		*'assets=/mnt/system/tsuchi'*'cwd=/mnt/system'*) ;;
		*) echo "  FAIL   the system card frontend did not run"; exit 1 ;;
		esac
		case $trail_log in
		*'Frontend exited rc=0'*) ;;
		*) echo "  FAIL   no exit status in /data/os/boot.log"; exit 1 ;;
		esac
		[ -s "$WORK/data/os/frontend.log" ] \
			|| { echo "  FAIL   no /data/os/frontend.log"; exit 1; }
		echo "  PASS   system card frontend ran; exit status and output kept on /data" ;;
	esac
}

build_fixtures
case "${1:-all}" in
	stock)  run_variant stock  "$WORK/frontend-session.stock"  unmount ;;
	v1)     run_variant v1     "$WORK/frontend-session.v1"     unmount ;;
	system) run_variant system "$WORK/frontend-session.system" keep ;;
	os)     run_variant os     "$OS_OVERLAY/usr/sbin/frontend-session" keep "$OS_OVERLAY" ;;
	os-one) run_variant os-one "$OS_OVERLAY/usr/sbin/frontend-session" one  "$OS_OVERLAY" ;;
	all)
		run_variant stock  "$WORK/frontend-session.stock"  unmount
		run_variant v1     "$WORK/frontend-session.v1"     unmount
		run_variant system "$WORK/frontend-session.system" keep
		run_variant os     "$OS_OVERLAY/usr/sbin/frontend-session" keep "$OS_OVERLAY"
		run_variant os-one "$OS_OVERLAY/usr/sbin/frontend-session" one  "$OS_OVERLAY"
		echo "sim: all variants behave as documented"
		;;
	*) die "usage: $0 [stock|v1|system|os|os-one|all]" ;;
esac
