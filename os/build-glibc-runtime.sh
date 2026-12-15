#!/bin/sh
# Build the glibc userland PortMaster needs, into <tools>/glibc-runtime.tar:
#
#   usr/bin/python3.10, usr/bin/python3   Ubuntu 22.04's own Python, unpacked
#   usr/lib/python3.10/                    from the jammy arm64 debs (stdlib,
#                                          precompiled, tests/IDLE/tk dropped)
#   usr/lib/aarch64-linux-gnu/libmpdec.so.3 ... the few Python deps the stock
#                                          harvest does not already carry
#   usr/lib/libSDL2-2.0.so.0               SDL 2.28 with the Mali fbdev video
#   usr/lib/libSDL2_{ttf,image,mixer}...   driver (the GPU blob is fbdev, so
#   usr/lib/libSDL2_gfx-1.0.so.0           no KMS/DRM), plus the add-on libs
#                                          PortMaster's GUI loads through pysdl2
#
# Everything is built in an ubuntu:22.04 linux/arm64 container: glibc 2.35, the
# same as the stock firmware the rootfs libraries are harvested from, so the
# result links against what is already in the image. The Mali blob itself is
# not linked: SDL dlopens libEGL.so.1/libGLESv2.so.2, which on the device are
# the stock shims over /usr/lib/libmali.so.0.
#
#   sh os/build-glibc-runtime.sh [tools-dir]     (default: os/work/tools)
#
# UBUNTU_PORTS_MIRROR replaces http://ports.ubuntu.com/ubuntu-ports where that
# is unreachable. Sources are pinned by sha256.
set -eu

HERE="$(cd "$(dirname "$0")" && pwd)"
# shellcheck source=tools/docker-platform.sh
. "$HERE/tools/docker-platform.sh"
TOOLS="${1:-$HERE/work/tools}"
mkdir -p "$TOOLS"
rm -f "$TOOLS/glibc-runtime.tar"

docker run --rm --platform "$BASEOS_DOCKER_PLATFORM_AARCH64" -v "$TOOLS":/out \
  -e UBUNTU_PORTS_MIRROR="${UBUNTU_PORTS_MIRROR:-}" ubuntu:22.04 bash -euc '
  export DEBIAN_FRONTEND=noninteractive
  if [ -n "$UBUNTU_PORTS_MIRROR" ]; then
    sed -i "s|http://ports.ubuntu.com/ubuntu-ports|$UBUNTU_PORTS_MIRROR|g" /etc/apt/sources.list
  fi
  apt-get update -qq
  apt-get install -y -qq --no-install-recommends \
    build-essential pkg-config ca-certificates wget file \
    libfreetype-dev libegl-dev libgles-dev libasound2-dev libudev-dev >/dev/null

  S=/stage; rm -rf "$S"; mkdir -p "$S/usr/lib" "$S/usr/bin"
  cd /tmp

  fetch() {  # url sha256
    f=${1##*/}
    wget -q "$1"
    echo "$2  $f" | sha256sum -c - >/dev/null
    tar xf "$f"
  }

  ## SDL2. Upstream SDL has no Mali fbdev backend; this is JohnnyonFlame'\''s
  ## SDL 2.28 tree with one (src/video/mali-fbdev, plus a GPU blitter for
  ## scaling/rotation), the SDL PortMaster uses on the stock H700 firmwares.
  ## Mali fbdev is the only video driver that can reach the panel on this
  ## kernel; dummy/offscreen stay for headless use (and the tests). Audio and
  ## udev are dlopened, so the harvested libasound/libudev serve.
  SDL_COMMIT=d4a7d7503524cc469fe775242f3f925d4dd56c88
  wget -q -O sdl-malifbdev.tar.gz \
    "https://github.com/JohnnyonFlame/SDL-malifbdev-rot/archive/$SDL_COMMIT.tar.gz"
  echo "6485a6178a4a1554a30d7f7f68b55c3af4d2a52daea489bb09d3b479626c4d1a  sdl-malifbdev.tar.gz" \
    | sha256sum -c - >/dev/null
  tar xf sdl-malifbdev.tar.gz
  cd "SDL-malifbdev-rot-$SDL_COMMIT"
  ./configure --prefix=/usr --libdir=/usr/lib \
    CFLAGS="-O2 -DEGL_NO_X11" \
    --enable-video-mali --enable-video-opengles --enable-video-opengles2 \
    --disable-video-opengl --disable-video-vulkan \
    --disable-video-x11 --disable-video-wayland --disable-video-kmsdrm \
    --disable-video-rpi --disable-video-vivante \
    --enable-alsa --enable-alsa-shared --disable-pulseaudio --disable-pipewire \
    --disable-jack --disable-sndio --disable-esd --disable-arts --disable-nas \
    --enable-libudev --disable-dbus --disable-ime --disable-ibus --disable-fcitx \
    --disable-hidapi-libusb --disable-static > /tmp/sdl-configure.log
  grep -q "^#define SDL_VIDEO_DRIVER_MALI 1" include/SDL_config.h \
    || { tail -40 /tmp/sdl-configure.log; echo "SDL2: Mali video driver not enabled" >&2; exit 1; }
  make -j"$(nproc)" >/dev/null 2>&1 || make
  make install >/dev/null
  cd /tmp

  ## SDL2_ttf: the harvested FreeType (same jammy build), no HarfBuzz.
  fetch https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz \
    0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd
  cd SDL2_ttf-2.24.0
  ./configure --prefix=/usr --libdir=/usr/lib --disable-static \
    --disable-harfbuzz --disable-freetype-builtin >/dev/null
  make -j"$(nproc)" >/dev/null 2>&1 || make
  make install >/dev/null
  cd /tmp

  ## SDL2_image: PNG/JPG/BMP/... through its built-in stb_image, no new libs.
  fetch https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.12/SDL2_image-2.8.12.tar.gz \
    393f5efb50536ec13ca4f4affb69cc9966d3c3f969e6c5e701faddf9f9785381
  cd SDL2_image-2.8.12
  ./configure --prefix=/usr --libdir=/usr/lib --disable-static \
    --enable-stb-image --disable-avif --disable-jxl --disable-tif --disable-webp \
    --disable-png-shared --disable-jpg-shared >/dev/null
  make -j"$(nproc)" >/dev/null 2>&1 || make
  make install >/dev/null
  cd /tmp

  ## SDL2_mixer: WAV/OGG/MP3/FLAC/MIDI from its bundled single-file decoders.
  fetch https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.8.2/SDL2_mixer-2.8.2.tar.gz \
    938dff531d00ace2296557a6599abe6f34599e2f34f0a4a08a397e2ccac8b8f7
  cd SDL2_mixer-2.8.2
  ./configure --prefix=/usr --libdir=/usr/lib --disable-static \
    --enable-music-ogg-stb --enable-music-mp3-minimp3 --enable-music-flac-drflac \
    --enable-music-midi-timidity --disable-music-midi-fluidsynth \
    --disable-music-mod-xmp --disable-music-mod-modplug --disable-music-opus \
    --disable-music-wavpack --disable-music-gme >/dev/null
  make -j"$(nproc)" >/dev/null 2>&1 || make
  make install >/dev/null
  cd /tmp

  ## SDL2_gfx (pugwash draws a few primitives with it).
  fetch https://www.ferzkopp.net/Software/SDL2_gfx/SDL2_gfx-1.0.4.tar.gz \
    63e0e01addedc9df2f85b93a248f06e8a04affa014a835c2ea34bfe34e576262
  cd SDL2_gfx-1.0.4
  ./configure --prefix=/usr --libdir=/usr/lib --disable-static --disable-mmx \
    --build=aarch64-unknown-linux-gnu >/dev/null
  make -j"$(nproc)" >/dev/null 2>&1 || make
  make install >/dev/null
  cd /tmp

  # Runtime objects only. The unversioned .so names stay: pysdl2 (and some
  # ports) look for libSDL2.so / libSDL2_ttf.so.
  for l in libSDL2 libSDL2_ttf libSDL2_image libSDL2_mixer libSDL2_gfx; do
    cp -a /usr/lib/$l*.so* "$S/usr/lib/"
  done
  rm -f "$S"/usr/lib/*.la
  strip --strip-unneeded "$S"/usr/lib/libSDL2*.so.*.*

  ## Python 3.10 exactly as Ubuntu 22.04 ships it. The stock harvest already
  ## has libssl3/libffi8/libsqlite3/libbz2/liblzma/libreadline. It also has
  ## libexpat.so.1, but the jammy python3.10 (3.10.12-1~22.04.19, CVE-2026-7210)
  ## calls XML_SetHashSalt16Bytes, which only exists in libexpat1
  ## 2.4.7-1ubuntu0.12 and later. The harvest copy is older, so Python dies
  ## at startup with "undefined symbol: XML_SetHashSalt16Bytes". Download the
  ## matching jammy library and let this tar replace the harvest file: the
  ## rootfs unpacks glibc-runtime.tar after stock-harvest.tar, same SONAME.
  mkdir -p /tmp/deb && cd /tmp/deb
  apt-get download -qq python3.10-minimal libpython3.10-minimal libpython3.10-stdlib \
    libmpdec3 libncursesw6 libuuid1 libexpat1 >/dev/null
  ## Libraries ports expect from the system: libevdev for oga_controls (the
  ## pad-to-keyboard helper of older ports), OpenAL for the LOVE runtime.
  apt-get download -qq libevdev2 libopenal1 libsndio7.0 libbsd0 libmd0 >/dev/null
  for d in *.deb; do dpkg -x "$d" /tmp/py; done
  cd /tmp
  cp -a /tmp/py/usr/bin/python3.10 "$S/usr/bin/"
  ln -s python3.10 "$S/usr/bin/python3"
  cp -a /tmp/py/usr/lib/python3.10 "$S/usr/lib/"
  mkdir -p "$S/usr/lib/aarch64-linux-gnu"
  # jammy debs predate merged /usr: some put their libs under /lib.
  for l in libmpdec.so.3 libncursesw.so.6 libuuid.so.1 libexpat.so.1 \
           libevdev.so.2 libopenal.so.1 libsndio.so.7.0 libbsd.so.0 libmd.so.0; do
    src=
    for d in /tmp/py/usr/lib/aarch64-linux-gnu /tmp/py/lib/aarch64-linux-gnu; do
      [ -e "$d/$l" ] && { src="$d/$l"; break; }
    done
    [ -n "$src" ] || { echo "missing $l in the downloaded debs" >&2; exit 1; }
    cp -L "$src" "$S/usr/lib/aarch64-linux-gnu/$l"
  done
  nm -D "$S/usr/lib/aarch64-linux-gnu/libexpat.so.1" | grep -q XML_SetHashSalt16Bytes \
    || { echo "libexpat is missing XML_SetHashSalt16Bytes; python 3.10 will not start" >&2; exit 1; }
  P="$S/usr/lib/python3.10"
  rm -rf "$P/test" "$P/idlelib" "$P/tkinter" "$P/turtledemo" "$P/ensurepip" \
    "$P/lib2to3/tests" "$P/distutils/tests" "$P/unittest/test" "$P/ctypes/test" \
    "$P/sqlite3/test" "$P/tkinter" "$P/lib-dynload/_tkinter"* \
    "$P/lib-dynload/_dbm"* "$P/lib-dynload/_gdbm"*
  find "$P" -name __pycache__ -prune -exec rm -rf {} +
  # Precompiled once here: /usr/lib is a read-only squashfs on the device, so
  # Python could never cache its own bytecode there. Hash-based .pyc do not
  # depend on file mtimes surviving the image build.
  PYTHONHOME=/tmp/py/usr /tmp/py/usr/bin/python3.10 -E -m compileall -q -j0 \
    --invalidation-mode unchecked-hash -s "$S" -p / "$P" >/dev/null
  # OpenSSL (jammy) looks for its trust store under /usr/lib/ssl.
  mkdir -p "$S/usr/lib/ssl"
  ln -s /etc/ssl/certs "$S/usr/lib/ssl/certs"
  ln -s /etc/ssl/certs/ca-certificates.crt "$S/usr/lib/ssl/cert.pem"

  file "$S/usr/bin/python3.10" "$S"/usr/lib/libSDL2-2.0.so.0.*
  du -sh "$S"
  tar -C "$S" -cf /out/glibc-runtime.tar usr
'
ls -lh "$TOOLS/glibc-runtime.tar"
