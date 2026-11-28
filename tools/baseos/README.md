# Tsuchi on BaseOS

[BaseOS](https://github.com/pvaibhav/BaseOS) replaces the stock Anbernic Ubuntu
userland with a small BusyBox system and hands the screen to a frontend.
Tsuchi can be that frontend.

## Card layout

```
<card>/
  System/
    launch_frontend.sh      <- from tools/baseos/System/
    wifi-up.sh              <- card-side Wi-Fi/SSH bring-up (background)
    wifi.conf               <- optional: ssid= / password=
    tsuchi                  <- work/cross/tsuchi (static aarch64)
    play.sh                 <- NextUI/MinUI runtime launcher (games)
  tsuchi/                   <- assets, copied from the stock card
    font.ttf  icons/  tex/  sfx/  covers.pack  minui/h700/
  Roms/                     <- unchanged game layout
  baseos.conf               <- hostname= / mdns= / ssh_password=
```

`launch_frontend.sh` is used instead of `System/frontend` because the launcher
wants environment variables (`TSUCHI_ASSETS`, `TSUCHI_CONFIG`, `TSUCHI_ROMS`).
BaseOS runs scripts through `/bin/sh` and does not need the executable bit, but
`chmod +x` does no harm.

### Where the frontend lives (distribution model)

Upstream BaseOS looks for a frontend only on the card it mounts at
`/mnt/sdcard` — the games card (TF2 p1) when one is inserted, otherwise the
boot card's FAT partition (p7). That forces a copy of the launcher onto every
games card and makes swapping cards swap the frontend.

`patches/0001-frontend-system-card.sh` adds a four-line fallback so
`/mnt/system/System/launch_frontend.sh` (card 1, mounted read-only by rcS) is
used when the active card has no launcher. Result:

* **two cards** (the normal H700 setup): the launcher lives on the OS card,
  the games card holds only `Roms/` and `Saves/` and can be swapped freely
* **one card**: unchanged — p7 is mounted as `/mnt/sdcard` and found normally
* BaseOS's own `MinUI.zip` installer/updater still wins when it puts a
  launcher on the active card, so upstream installs keep working

Card 1 is read-only at runtime, so updating the launcher over SSH needs a
remount first (`System/ssh-ctl.sh` already does exactly that for
`baseos.conf`):

```sh
ssh root@<ip> 'mount -o remount,rw /mnt/system'
scp work/cross/tsuchi root@<ip>:/mnt/system/System/tsuchi
ssh root@<ip> 'mount -o remount,ro /mnt/system; killall tsuchi'
```

BaseOS A/B updates replace `/usr/sbin/frontend-session`, taking the patch with
them. Re-apply it after every update:

```sh
sh tools/baseos/apply-patches.sh --device root@<ip>   # idempotent
```

`launch_frontend.sh` also self-heals, but only while it is running — after an
OS update the fallback is gone *before* the launcher starts, so the patch on
the card is the thing to run (`System/apply-patches.sh`, shipped in the pack).

Build and install the pack with:

```sh
python tools/make_dist.py --from <card>                 # work/dist/tsuchi (~57 MB)
python tools/make_dist.py --from <card> --no-runtime    # ~12 MB, add emulators later
python tools/make_dist.py --from <card> --install <card>    # dry run, then --apply
python tools/make_dist.py --from <card> --with-wifi-conf --install <card> --apply
```

`--with-wifi-conf` copies `System/wifi.conf` from the source card as well; use
it only when migrating your own cards, since the file contains a plain-text
password. A pack without it seeds no credentials and waits for the user to
create `System/wifi.conf` on the target card.

`--from` supplies the assets (and the MinUI runtime); the binary always comes
from `work/cross/tsuchi`, so the pack matches the current source build.

## Building

```sh
aarch64-linux-gnu-gcc -O2 -static -o work/cross/tsuchi src/*.c -lm -lpthread
sh tools/wifi_selftest.sh          # backend against fake wpa_cli/wpa_supplicant
sh tools/wifi_up_selftest.sh       # card-side wifi-up.sh against fake tools
python tools/make_dist.py --from <card> # assemble the distribution pack
```

`python tools/build_cross.py --smoke` does the same from Windows through WSL.
The result is a **static** aarch64 binary with no shared library dependencies
(audio talks to `/dev/snd/pcmC0D0p` through the kernel PCM ioctls).

## Wi-Fi and SSH

BaseOS brings `wlan0` up but deliberately leaves credentials, association and
DHCP to the frontend. Two things now do that work:

1. `src/wifi.c` in the launcher (network page, status bar, `wifi.conf` seeding).
   It resolves `/usr/sbin/wpa_supplicant` and `/usr/sbin/wpa_cli` (harvested from
   the stock firmware into BaseOS), then starts the supplicant on
   `/tmp/tsuchi-wifi` and runs BusyBox `udhcpc` on connect.
2. `System/wifi-up.sh`, started in the background by `launch_frontend.sh`
   **before** the launcher. It does the same bring-up from the card, so SSH is
   reachable even if the launcher is stuck or the key mapping is wrong.

Both share `$TSUCHI_CONFIG/wifi/wpa_supplicant.conf` (normally
`/data/tsuchi/wifi/…`) and reuse whatever supplicant is already running.

Credentials come from `System/wifi.conf`, read once:

```
# comments allowed
ssid=MyNetwork
password=secret        # omit for an open network
```

Then, from any machine on the same network:

```sh
ssh root@<hostname>.local      # hostname= in baseos.conf, default: model id
# or, if mDNS is unavailable, use the DHCP address
ssh root@192.0.2.x           # password: ssh_password= in baseos.conf (default root)
```

Diagnostics land in `$TSUCHI_CONFIG/wifi.log` (card script) and
`<card>/tsuchi-boot.log` (launcher, `wifi:` lines). If `wlan0` never appears,
check `/data/wifi-slow-radio` and BaseOS's `baseos: wifi:` kernel messages
(see BaseOS docs/05-runtime-power-network.md).

## SSH

SSH is BaseOS's dropbear, not a tsuchi setting. The host is
`<hostname>.local` (`hostname=` in `baseos.conf`, provisioned as `tsuchi`) and
the password is `ssh_password=` from TF1's `baseos.conf` (default `root`).
The 系统信息 page shows `SSH: root@<ip>`; the address also appears on the
network page. Changing the password needs TF1's BASEOS volume in a PC reader
(the FAT partition is not mounted while TF2 is the active card), then a reboot.

## Bluetooth

The 蓝牙 page (系统 → 蓝牙, or the home tile) is a real BlueZ UI:

* `A` pair/connect, `X` disconnect, `Y` scan, `START` power on/off
* `src/bt.c` attaches hci0 through `/mnt/vendor/ctrl/setBluetooth.sh`,
  starts `bluetoothd` through the BaseOS systemctl shim, sets
  `power on`/`pairable on`, and runs `bluealsa -p a2dp-source` for audio
* pairing uses the NoInputNoOutput (Just Works) agent; devices that require a
  PIN or on-screen confirmation are not supported yet

## Remote access and agents

The 系统 → SSH / 远程 page toggles dropbear (`System/ssh-ctl.sh on|off`), shows
`root@<ip>`, and edits `ssh_password=` in TF1's `baseos.conf` (mounted rw for
the write, then remounted ro). `baseos-config` applies the new hash to
`/run/shadow` immediately.

For computer-side AI agents there is a stable CLI + MCP server:

```sh
sh /mnt/sdcard/System/tsuchi-ctl state
sh /mnt/sdcard/System/tsuchi-ctl key a
sh /mnt/sdcard/System/tsuchi-ctl screen net
sh /mnt/sdcard/System/tsuchi-ctl shot /mnt/sdcard/shot.bmp
sh /mnt/sdcard/System/tsuchi-ctl launch 火影
sh /mnt/sdcard/System/tsuchi-ctl ssh status
```

`tools/tsuchi-mcp/tsuchi_mcp.py` exposes those as MCP tools over SSH
(`tsuchi_state`, `tsuchi_press`, `tsuchi_screenshot`, ...). No HTTP port is
opened; the device's SSH account is the trust boundary.

## Storage: card 1 vs card 2

TF1's FAT partition is mounted read-only at `/mnt/system` while TF2 is the
active card. It is the right place for **read-only assets**: libretro cores
(`Emus/h700`), apps (`apps/<name>/launch.sh`), BIOS and covers. The launcher
pack, saves and config stay on TF2 or `/data`, so nothing writes to the OS card.

The extra aarch64 cores from `MustardOS/extra` are installed under
`/mnt/system/Emus/h700/extra/` (NDS, PSP, N64, Dreamcast, Saturn, ...).

## Emulator runtime status

MinUI's `minarch.elf` segfaults on BaseOS (its custom SDL2 uses the Mali
fbdev winsys and cannot create a window on fb0), so MinUI is not the runtime.

The runtime is the **stock 32-bit RetroArch** from the Anbernic stock mod
appfs: `retroarch` (1.22, 12.8 MB) + 91 cores + RetroArch shader/overlay
collections + the vendor 32-bit GL stack (`libmali.so.0.20.0` → real GPU).
`tools/stock/make_runtime.sh` extracts it into a plain directory tree on card 1
(`/mnt/system/stock/deep/retro/...`), and `/mnt/system/stock/run.sh` starts it
with the 32-bit loader and `LD_LIBRARY_PATH`.

32-bit is deliberate: the GPU driver exists only as a 32-bit blob, so the
aarch64 `retroarch64` in the same appfs would render through Mesa llvmpipe and
lose GPU shaders. Full reasoning in `docs/retroarch-arch.md`.

## Input

Every `/dev/input/event*` node is attached and its name logged
(`input: /dev/input/event1 [ANBERNIC-keys]`). If a button does the wrong thing
(or nothing), run over SSH/adb while the launcher is up:

```sh
/mnt/sdcard/System/tsuchi --keylog 20
```

It prints raw `type/code/name/value` for each press without touching the
display, so the physical button → evdev code table can be checked without
rebuilding. The mapping itself follows NextUI's H700 platform header
(`workspace/h700/platform/platform.h`).

## Updating over the network

With the frontend card (TF2) mounted read-write, no card swap is needed:

```sh
scp work/cross/tsuchi root@tsuchi.local:/mnt/sdcard/System/tsuchi
ssh root@tsuchi.local killall tsuchi     # BaseOS respawns frontend-session
```

`/tmp/tsuchi.input` accepts the normal key names (`up`, `down`, `a`, ...) plus
`screen=apps|net|bt|info|system|settings` for remote page jumps; combined with
`dd if=/dev/fb0` this gives screenshots without touching the device.

## Emulator hand-off

On the stock firmware the launcher writes `/tmp/.next`, which the vendor's
`dmenu_ln` runs. BaseOS has no such script, so the exit → game → relaunch loop
comes from the frontend side.

1. A launch command: `TSUCHI_LAUNCH="$CARD/System/play.sh %SYS% %CORE% %ROM%"`
   (play.sh picks a core from `tsuchi/minui/h700/` and execs `minarch.elf`).
2. `TSUCHI_INLINE_LAUNCH=1` makes the launcher fork/exec the emulator, wait,
   re-init the display/audio and redraw at the same position.

## What works without changes

* display: `disp.c` drives `/dev/fb0` (720x720x32) with the vendor kernel driver
* input: every `/dev/input/event*` node is attached, unknown codes logged once
* audio: raw kernel PCM, no ALSA library
* battery / Wi-Fi state: same sysfs paths as stock
* library scan: same `Roms/<SYSTEM>/` layout, configurable via `TSUCHI_ROMS`
* SSH/SFTP: BaseOS `dropbear` + `wpa_supplicant`, independent of the launcher

## Known gaps on BaseOS

* **brightness** uses the vendor `/dev/disp` ioctl; if the node is absent the
  launcher silently skips it
* **books / store / installed apps** point at stock paths (`/mnt/sdcard/Books`,
  `/mnt/vendor/...`) and will show empty lists
* BaseOS has no NetworkManager, so anything that expects `nmcli` is dead there;
  the Wi-Fi backend above is the replacement
