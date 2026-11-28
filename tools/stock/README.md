# Stock 32-bit RetroArch runtime on TsuchiOS

TsuchiOS ships no emulator binaries — by design.
The Anbernic **stock mod image** (`RGCUBEXX-V1.0.7-BASE-20260525-mod-v3.9.9`)
does: RetroArch 1.22 (32-bit), 91 libretro cores, RetroArch shader and overlay
collections, plus the 32-bit vendor GL stack (`libmali.so.0.20.0` → real GPU).

## Download

The tested image is the community Anbernic H700 Stock OS Modification for RG CubeXX:

- Releases: <https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases>
- RG CubeXX files: `RGCUBEXX-V1.0.7-BASE-20260525-mod-v3.9.9.7z.001` and `.002`

The official Anbernic firmware is at <https://win.anbernic.com/download/>.
TsuchiOS does not redistribute either image; download it from the source above.

This directory turns that image into a plain directory tree on **card 1**
(TF1 p7, mounted read-only at `/mnt/system`), so:

* no ext4 image, no `mount -o loop`, no resize/fsck failures on FAT;
* one file can be updated at a time over SSH;
* the 26 GB of card 1 is used for read-only system assets, while the frontend,
  saves and ROMs stay on the games card.

Why 32-bit and not the aarch64 `retroarch64` also present in the stock appfs:
**the GPU driver exists only as a 32-bit blob.** aarch64 EGL on this image is
Mesa llvmpipe (software), which cannot run GLSL shaders at 720×720×60. The
full reasoning, including how the shader/overlay collections are preserved, is
in [`docs/retroarch-arch.md`](../../docs/retroarch-arch.md).

## Build the runtime (on a PC, no handheld needed)

Stock image layout, for reference:

| Partition | Offset | Contents we need |
|---|---|---|
| rootfs (Ubuntu 22.04) | `222298112` | `/usr/lib32`, `/usr/lib/arm-linux-gnueabihf` |
| appfs (`appfs`, ext4) | `7738490880` | `deep/retro/{retroarch,cores,shaders,overlays,...}` |

```sh
sudo mkdir -p /mnt/stock /mnt/appfs
sudo mount -o ro,loop,offset=$((222298112))  RGCUBEXX-...-mod-v3.9.9.img /mnt/stock
sudo mount -o ro,loop,offset=$((7738490880)) RGCUBEXX-...-mod-v3.9.9.img /mnt/appfs

bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
# -> work/stock/  (~1.1 GB: 772 MB cores, 59 MB shaders, 237 MB 32-bit libs)
```

Useful flags:

```sh
--cores fceumm,gambatte,snes9x,mupen64plus_next,pcsx_rearmed   # ~30 MB
--no-assets                                                    # no Ozone icons
--no-apps                                                      # skip PPSSPP / Drastic / OpenBOR / media tools
--out /mnt/e/stock                                             # build on the card
```

## Install on the handheld

Card 1 (TF1 p7) is mounted **read-only** at `/mnt/system` while the games card
is the active card, so remount it writable for the copy:

```sh
ssh root@<device> 'mount -o remount,rw /mnt/system'
scp -r work/stock root@<device>:/mnt/system/
ssh root@<device> 'sync; mount -o remount,ro /mnt/system'
```

Then, over SSH:

```sh
/mnt/system/stock/run.sh --core fceumm '/mnt/sdcard/Roms/FC/007加强版.nes'
```

## Layout on the card

```
/mnt/system/stock/
  retroarch                 stock 32-bit binary (12.8 MB)
  retroarch-baseos.cfg      paths tuned for /mnt/system/stock
  run.sh                    launcher: 32-bit loader + LD_LIBRARY_PATH
  cores/*.so                91 32-bit cores
  shaders/ overlays/        RetroArch .glslp/.slangp + overlay PNGs
  assets32/ info/ autoconfig/ database/
  lib32/ libarmhf/          vendor Mali/EGL/SDL2 + armhf deps + ld-linux
  deep/ppsspp/              standalone PSP emulator (when present in appfs)
  deep/drastic/             standalone NDS emulator (when present)
  deep/openBOR/             OpenBOR
  bin/                      music / video / ebook / PDF / files / bili
/data/retroarch/            writable HOME (config, saves, states)
```

## Licences

RetroArch is GPLv3; libretro cores carry their own licences. The binaries are
**not** committed to this repository — `make_runtime.sh` rebuilds them from an
image the user already owns. When publishing a ready-made pack, ship the
corresponding source or a written offer, as the GPL requires.
