#!/bin/sh
# SSH login on the built TsuchiOS rootfs, the way an agent or a person
# connects: ssh_password=root in baseos.conf, then a real password login to
# dropbear. Regression: 0.3.0 shipped an /etc/shells listing only /bin/bash,
# so dropbear rejected root (/bin/sh) with "has invalid shell" whatever the
# password was.
#
# Linux/WSL with Docker and binfmt for arm64 (as the image build needs).
#
#   sh tools/tests/test-ssh-login.sh [rootfs.tar]
#   (default: $TSUCHIOS_BUILD_DIR/work/rgcubexx/rootfs.tar, ~/tsuchios-build)
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${TSUCHIOS_BUILD_DIR:-$HOME/tsuchios-build}
ROOTFS=${1:-$BUILD/work/${TARGET:-rgcubexx}/rootfs.tar}
command -v docker >/dev/null || { echo "SKIP: no docker"; exit 0; }
[ -f "$ROOTFS" ] || { echo "SKIP: no rootfs at $ROOTFS (build it first)"; exit 0; }

IMG="tsuchios-sshtest:$$"
trap 'docker rmi -f "$IMG" >/dev/null 2>&1 || true' EXIT
docker import --platform linux/arm64 \
	--change 'ENV PATH=/usr/sbin:/usr/bin:/sbin:/bin' "$ROOTFS" "$IMG" >/dev/null
docker run --rm --platform linux/arm64 --network none --tmpfs /run --tmpfs /tmp \
	-v "$REPO/tools/tests/ssh-login.inside.sh:/inside.sh:ro" \
	"$IMG" /bin/sh /inside.sh
echo "PASS test-ssh-login"
