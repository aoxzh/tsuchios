# Install and update

## What you'll need

- An Anbernic **RG CubeXX** (tested by this project) or another H700 handheld you are willing to test.
- One microSD card (or two, if you prefer to keep ROMs on a separate TF2 card).
- A card reader and a flashing tool such as balenaEtcher, Raspberry Pi Imager, or `dd`.
- The release image `tsuchios-rgcubexx-<version>.img.zip` from [Releases](https://github.com/aoxzh/tsuchios/releases/latest).

## First-time flash

!!! warning
    Flashing erases all existing data on the microSD card.

1. Download `.img.zip`, extract it, and verify its hash against `SHA256SUMS.txt`.
2. Write the `.img` file to your microSD card.
3. Insert the card into **TF1** (system slot) and power on. First boot automatically expands the `/data` partition and launches TsuchiOS.
4. Copy your games into `Roms/<SYSTEM>/` on TF2 (or on the same card if using a single-card setup). Optional box art goes next to your ROMs as `Imgs/<name>.png`.
5. Change the default SSH password (`root`) before connecting to an untrusted network — either on-device under **System → SSH**, or by editing `ssh_password=` in `baseos.conf` on TF1.

In a single-card setup, the same card serves both roles: `/mnt/sdcard` is mounted read-write for games and saves, while `/mnt/system` stays read-only for safety.

## A/B system updates

TsuchiOS maintains two rootfs slots. Updates always write to the inactive slot; if the new slot fails to boot cleanly, the bootloader automatically falls back to the previous working slot.

1. Copy `tsuchios-rgcubexx-<version>.bosupd` to the **root** directory of your games card.
2. Reboot. The updater flashes and verifies the inactive slot, then boots into it on the next restart.
3. To update the launcher binary, translations, HUD, and themes alongside the OS (required when upgrading from 0.3.x), copy the contents of `tsuchios-rgcubexx-<version>-pack.zip` into `/mnt/system`:

```sh
osctl syscard rw
# copy System/ and tsuchi/ from the pack onto /mnt/system
osctl syscard ro
```

Because `.bosupd` only updates the root filesystem, keeping the card pack in sync ensures you get launcher fixes and new UI assets too.

Settings, saves, and SSH keys live in `/data` and stay untouched across updates. If the screen stays blank on the first boot after an update, power-cycle the handheld — repeated failed boots trigger the automatic rollback to the previous slot.

You can also trigger an update remotely over SSH:

```sh
osctl update <url-or-file> --reboot
```

## Updating the launcher pack only

If your rootfs is already up to date and you only want a newer launcher or assets, use `-pack.zip` with the same sequence: `osctl syscard rw`, copy files onto `/mnt/system`, `osctl syscard ro`, and `osctl frontend restart`.

## One-command emulator runtime setup (all 91 cores at once)

The release image does not redistribute RetroArch, libretro cores, ROMs, or vendor binaries — however, **you never need to install emulators one by one**. See the [5-Minute Quickstart](quickstart.md) for the shortest walkthrough, or run one automated command on a community Anbernic H700 Stock OS Modification image:

- [Anbernic-H700-RG-xx-StockOS-Modification releases](https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
- Official firmware: <https://win.anbernic.com/download/>

On Linux or WSL, `--image` automatically detects the partitions inside the `.img` / `.img.gz` / `.img.xz` / `.zip`, extracts RetroArch + 91 cores + shaders + PPSSPP/Drastic, and installs in one step:

```sh
# Extract and push straight to the handheld over SSH (handles syscard rw/ro + folder init)
sudo bash tools/stock/make_runtime.sh --image <stock-image> --push tsuchi.local

# Or write directly to an SD card in your card reader (TF2 drop-in works without SSH)
sudo bash tools/stock/make_runtime.sh --image <stock-image> --card /media/$USER/TSUCHIOS
```

If you already have an extracted `stock/` folder or a `tsuchi-runtime.tar.gz` archive, drop it onto the root of your games card (TF2): `stock/` works immediately without touching read-only TF1, and `tsuchi-runtime.tar.gz` auto-imports on next boot. User BIOS files go straight into `Bios/` on your games card.

## Partition & folder layout

| Path | Contents |
|---|---|
| `/mnt/system` | System card: launcher binary, UI assets, optional stock runtime. Mounted read-only until `osctl syscard rw`. |
| `/mnt/sdcard` | Games card: `Roms/`, `Saves/`, screenshots, and backups. |
| `/data` | Persistent user data: settings, play history, collections, SSH keys, and logs. Preserved across updates. |
| `/data/os/boot.log` | Boot diagnostics log — check this first if something goes wrong during startup. |
