#!/bin/sh
# Offline PortMaster smoke test on the built TsuchiOS rootfs.
#
# The rootfs itself becomes an arm64 container (docker import), run under the
# host's qemu-aarch64 binfmt with --network none, so every check below works
# without the internet and with only what the image ships:
#
#   bash        static bash 5, arrays, [[ ]], process substitution
#   python      3.10, the stdlib modules with native parts, CA bundle
#   SDL         libSDL2 (Mali fbdev build) lists the "mali" driver, draws a
#               frame with the dummy driver; SDL2_ttf/image/mixer/gfx load
#   PortMaster  tsuchi-portmaster unpacks the bundled release onto a fake
#               games card; harbourmaster --help runs; every module the GUI
#               (pugwash) imports resolves, pysdl2 finds all five SDL libs;
#               control.txt + mod_TsuchiOS.txt work the way a port sources
#               them; the PortMaster.sh stub loads the tsuchi launch hooks
#
# Linux/WSL with Docker (and binfmt for arm64, as the image build needs).
#
#   sh tools/tests/test-portmaster.sh [rootfs.tar]
#   (default: $TSUCHIOS_BUILD_DIR/work/rgcubexx/rootfs.tar, ~/tsuchios-build)
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=${TSUCHIOS_BUILD_DIR:-$HOME/tsuchios-build}
ROOTFS=${1:-$BUILD/work/${TARGET:-rgcubexx}/rootfs.tar}
command -v docker >/dev/null || { echo "SKIP: no docker"; exit 0; }
[ -f "$ROOTFS" ] || { echo "SKIP: no rootfs at $ROOTFS (build it first)"; exit 0; }

IMG="tsuchios-pmtest:$$"
T=$(mktemp -d)
trap 'docker rmi -f "$IMG" >/dev/null 2>&1 || true; rm -rf "$T"' EXIT

docker import --platform linux/arm64 \
	--change 'ENV PATH=/usr/sbin:/usr/bin:/sbin:/bin' \
	"$ROOTFS" "$IMG" >/dev/null

cp "$REPO/tools/tests/portmaster-smoke.inside.sh" "$T/inside.sh"
docker run --rm --platform linux/arm64 --network none \
	--tmpfs /run --tmpfs /tmp \
	-v "$T/inside.sh:/inside.sh:ro" \
	"$IMG" /usr/bin/bash /inside.sh
