# Install and update

## You need

- An Anbernic **RG CubeXX**, or another H700 handheld you are willing to test yourself. The CubeXX is the unit this project has validated.
- A microSD card. One card is enough. A second card can hold the games.
- A card reader, and balenaEtcher, Raspberry Pi Imager, or `dd`.
- The image `tsuchios-rgcubexx-<version>.img.zip` from [Releases](https://github.com/aoxzh/tsuchios/releases/latest).

## Flash

!!! warning
    Flashing erases the card.

1. Download the `.img.zip` and unzip it. Compare the checksum with `SHA256SUMS.txt`.
2. Flash the `.img` to the card.
3. Insert it as **TF1** (the system slot) and power on. The first boot grows the data partition, then starts the launcher.
4. Put games in `Roms/<SYSTEM>/` on the games card (TF2), or on the same card if you only have one. Optional covers sit next to a ROM as `Imgs/<name>.png`.
5. Change the SSH password. The default is `root`. On the device: **System → SSH**. Or edit `ssh_password=` in `baseos.conf` on the system card before you join a network you do not trust.

With one card, that card is both the system and the games card: `/mnt/sdcard` is writable and `/mnt/system` is read-only.

## Update (A/B)

The OS has two slots. An update writes the slot you are not running. If the new slot never boots cleanly, the next boots fall back.

1. Copy `tsuchios-rgcubexx-<version>.bosupd` to the **root** of the games card.
2. Reboot. The updater writes the inactive slot, checks it, and switches on the following boot. The previous slot stays available.
3. Updating from 0.3.x also needs the pack. Copy the contents of `tsuchios-rgcubexx-<version>-pack.zip` onto `/mnt/system`. Make the card writable first:

```sh
osctl syscard rw
# copy System/ and tsuchi/ from the pack onto /mnt/system
osctl syscard ro
```

The `.bosupd` updates the root filesystem only. The launcher, the English string table, the HUD, and the themes live in the card pack.

Settings, saves, and SSH keys live in `/data` and survive an update. If the first boot after an update stays black, power-cycle once. Repeated failed boots are how the A/B trial gives up and returns to the old slot.

From an agent:

```sh
osctl update <url-or-file> --reboot
```

## Launcher pack only

Use the `-pack.zip` when the OS is already current and you only want a new launcher or new assets. Same `osctl syscard rw` / copy / `osctl syscard ro` / `osctl frontend restart` sequence.

## Stock games runtime

The release image does not redistribute RetroArch, libretro cores, ROMs, or the vendor's app binaries. The runtime this project has tested is the 32-bit RetroArch from the community Anbernic H700 stock-OS modification:

- [Anbernic-H700-RG-xx-StockOS-Modification releases](https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
- Official firmware: <https://win.anbernic.com/download/>

On a computer, mount that stock rootfs and appfs, then:

```sh
bash tools/stock/make_runtime.sh --root /mnt/stock --appfs /mnt/appfs
```

Copy `work/stock/` to `/mnt/system/stock/` on the system card. The Apps page shows PPSSPP, Drastic, and the other stock apps only when their binaries are actually there.

## Where things live

| Path | What |
|---|---|
| `/mnt/system` | System card. Launcher, assets, optional stock runtime. Read-only until `osctl syscard rw`. |
| `/mnt/sdcard` | Games card. `Roms/`, `Saves/`, screenshots. |
| `/data` | Settings, history, collections, SSH keys, logs. Survives updates. |
| `/data/os/boot.log` | Boot trail. Read it before you reboot a device that failed. |
