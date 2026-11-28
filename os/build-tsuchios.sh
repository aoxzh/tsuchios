#!/bin/sh
# Build a TsuchiOS image for one model, end to end, from upstream's prepared
# inputs (no vendor .img needed). Runs in Linux/WSL with Docker.
#
#   sh os/build-tsuchios.sh [target]          # default rgcubexx (720x720)
#   sh os/build-tsuchios.sh rgcubexx --stage tools   # only fetch + shared tools
#
#   TSUCHI_PACK=/path/to/pack sh os/build-tsuchios.sh   # launcher included (make_dist.py pack)
#
# Output: work/<target>/tsuchios-<target>-<version>.img.zip  (flash once)
#         work/<target>/tsuchios-<target>-<version>.bosupd   (update payload)
#
# The fast native boot loader is left out: it needs clang, ld.lld and a
# mainline-kernel container. Without it the image boots through the vendor
# loader, as upstream's StockMod build does.
#
# Docker bind-mounts are slow on /mnt/c, so the tree is mirrored into the WSL
# filesystem first and the results are copied back.
set -eu

SRC="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-rgcubexx}"
STAGE="${3:-all}"
[ "${2:-}" = --stage ] || STAGE=all
BUILD="${TSUCHIOS_BUILD_DIR:-$HOME/tsuchios-build}"

step() { printf '\n=== %s  (%s)\n' "$*" "$(date '+%H:%M:%S')"; }

# Build id for /etc/os-release and the .bosupd manifest. The updater takes a
# payload only when it is newer or the same version with a different build, so
# a constant id ("unknown", from the git-less mirror) made every update after
# the first one ineligible. Take the source commit; failing that, a timestamp.
BASEOS_BUILD="${BASEOS_BUILD:-$(git -C "$SRC" describe --always --dirty 2>/dev/null || true)}"
[ -n "$BASEOS_BUILD" ] || BASEOS_BUILD="build-$(date -u +%Y%m%d%H%M%S)"
export BASEOS_BUILD
echo "build id: $BASEOS_BUILD"

step "mirror $SRC -> $BUILD"
mkdir -p "$BUILD"
# Keep $BUILD/work (prepared inputs, tools) between runs; refresh everything else.
tar -C "$SRC" --exclude=./work -cf - . | tar -C "$BUILD" -xf -
cd "$BUILD"
mkdir -p work

# Alpine packages: use a mirror when the official CDN is unreachable (or when
# ALPINE_MIRROR is set), through a docker shim, so no build script changes.
if [ -z "${ALPINE_MIRROR:-}" ] &&
	! curl -fsS -m 10 -o /dev/null https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/APKINDEX.tar.gz 2>/dev/null; then
	# Aliyun: tuna and ustc answer BusyBox wget (used by the QEMU test) with 403.
	ALPINE_MIRROR=https://mirrors.aliyun.com/alpine
	echo "dl-cdn.alpinelinux.org unreachable; Alpine packages from $ALPINE_MIRROR"
fi
if [ -n "${ALPINE_MIRROR:-}" ]; then
	mkdir -p "$BUILD/.shim"
	printf '%s/v3.20/main\n%s/v3.20/community\n' "$ALPINE_MIRROR" "$ALPINE_MIRROR" > "$BUILD/.shim/repositories"
	REAL_DOCKER=$(command -v docker)
	cp tools/docker-alpine-mirror.sh "$BUILD/.shim/docker"
	chmod 755 "$BUILD/.shim/docker"
	export REAL_DOCKER ALPINE_REPOSITORIES="$BUILD/.shim/repositories"
	PATH="$BUILD/.shim:$PATH"
fi

if [ ! -f "work/$TARGET/stock-harvest.tar" ]; then
	step "fetch prepared inputs for $TARGET"
	./fetch-prepared.sh "$TARGET"
fi

if [ ! -x work/tools/busybox ] || ! ./tools/tools-stamp.sh | cmp -s - work/tools/.stamp; then
	step "build shared tools"
	./build-tools.sh
fi
[ "$STAGE" = tools ] && { step "tools stage done"; exit 0; }

step "rootfs"
./build-rootfs.sh "$TARGET"
step "QEMU userspace smoke test"
./test-boot-qemu.sh "$TARGET"
step "image"
./build-image.sh "$TARGET"
if [ -n "${TSUCHI_PACK:-}" ]; then
	# A make_dist.py pack: the launcher goes onto the image's system partition,
	# so the flashed card boots straight into it.
	step "launcher -> system partition"
	./inject-launcher.sh "$TARGET" "$TSUCHI_PACK"
fi
step "update payload"
VERSION="$(tr -d ' \n' < TSUCHIOS_VERSION)"   # ours; the base version stays in os-release
UPDATE_NAME="tsuchios-$TARGET-$VERSION"
export UPDATE_NAME
rm -f "work/$TARGET"/*.bosupd
./build-update.sh "$TARGET"

out="work/$TARGET"
step "package"
img="$out/baseos-$TARGET.img"
[ -f "$img" ] || { echo "no image produced in $out" >&2; exit 1; }
final_img="$out/tsuchios-$TARGET-$VERSION.img"
[ "$img" = "$final_img" ] || { rm -f "$final_img"; ln "$img" "$final_img" 2>/dev/null || cp "$img" "$final_img"; }
rm -f "$out/tsuchios-$TARGET-$VERSION.img.zip"
zip -j -X -q "$out/tsuchios-$TARGET-$VERSION.img.zip" "$final_img"
mkdir -p "$SRC/work/$TARGET"
# Built in place (SRC is the build tree): the files are already there.
if ! [ "$out" -ef "$SRC/work/$TARGET" ]; then
	rm -f "$SRC/work/$TARGET"/*.zip "$SRC/work/$TARGET"/*.bosupd
	cp "$out/tsuchios-$TARGET-$VERSION.img.zip" "$SRC/work/$TARGET/"
	cp "$out"/*.bosupd "$SRC/work/$TARGET/" 2>/dev/null || true
fi
ls -la "$SRC/work/$TARGET/"
step "done"
