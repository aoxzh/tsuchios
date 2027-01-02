# 5-Minute Zero-Friction Quickstart

> Goal: **No hunting for individual emulators, no manual partition byte offsets, no creating 20 folders by hand.** Three steps from a blank card to playing games.

## Overview: Three Steps

1. **Flash TsuchiOS and boot once** — First boot automatically expands storage and creates all standard `Roms/`, `Bios/`, `Saves/`, `Screenshots/`, and `Cheats/` folders for you.
2. **Install all 91 emulator cores in one shot** — Run one automated command on a stock H700 image (no manual `mount` or offsets), or simply copy `stock/` onto your games card root (no SSH needed).
3. **Drop in ROMs & BIOS and play** — Open **Apps → Emulator cores** on the handheld anytime to verify core readiness and check BIOS files.

---

## Step 1: Flash & Boot Once (Auto-Creates Folders)

1. Download `tsuchios-rgcubexx-<version>.img.zip` from [Releases](https://github.com/aoxzh/tsuchios/releases/latest) and extract the `.img`.
2. Write the `.img` to a microSD card with [Raspberry Pi Imager](https://www.raspberrypi.com/software/) or [balenaEtcher](https://etcher.balena.io/).
3. Insert the card into **TF1** (plus an empty FAT32/exFAT games card in **TF2** if using two cards) and power on.
4. On first boot, TsuchiOS automatically:
   - Expands storage to fill the card;
   - Creates 19 standard `Roms/<SYSTEM>/` folders (`FC`, `SFC`, `GB`, `GBC`, `GBA`, `MD`, `PS`, `PSP`, `NDS`, `N64`, `PCE`, `NEOGEO`, `FBNEO`, `DREAMCAST`, `SATURN`, `PORTS`, etc.) plus `Bios/`, `Saves/`, `Screenshots/`, and `Cheats/`.

!!! tip "Swapped to a fresh games card later?"
    Open **Apps → Emulator cores** on the handheld and press **`X` (Init folders)** to recreate every missing folder with one button press.

---

## Step 2: Install All 91 Cores at Once (Pick the Easiest Way)

Because of open-source and vendor licensing, the release image does not bundle RetroArch or proprietary binaries. **You do not need to install emulators one by one** — the Anbernic H700 Stock OS Mod image already contains **RetroArch 1.22 + 91 libretro cores + 700+ shaders + PPSSPP + Drastic**, and TsuchiOS extracts the entire bundle automatically.

Download one H700 stock image (`.img`, `.img.gz`, `.img.xz`, or `.zip` — no need to unzip manually):

- Community Stock OS Mod (recommended): [Anbernic-H700-RG-xx-StockOS-Modification Releases](https://github.com/cbepx-me/Anbernic-H700-RG-xx-StockOS-Modification/releases)
- Official Anbernic firmware: <https://win.anbernic.com/download/>

Then pick whichever method fits your setup best:

### Option A: One Command via Wi-Fi / SSH (Easiest on Linux / WSL)

No partition offsets, no manual `mount`, no `osctl syscard rw`:

```sh
sudo bash tools/stock/make_runtime.sh --image <downloaded-stock-image> --push tsuchi.local
```

This single command detects the partitions inside the image, extracts all 91 cores + shaders + PPSSPP/Drastic, unlocks TF1, transfers the runtime, re-locks TF1, initializes folders, and restarts the launcher.

### Option B: One Command Directly to an SD Card Reader (No Wi-Fi Needed)

Insert your games card (TF2) or single card into your PC and run:

```sh
sudo bash tools/stock/make_runtime.sh --image <downloaded-stock-image> --card /media/$USER/TSUCHIOS
```

### Option C: Zero-SSH Drag-and-Drop onto TF2 (Windows / macOS Friendly)

If you already have an extracted `stock/` folder or a `tsuchi-runtime.tar.gz` archive:

- **Drop `stock/` directly onto your games card (TF2) root** (`/mnt/sdcard/stock/`) — TsuchiOS detects and runs it directly without touching read-only TF1!
- **Or drop `tsuchi-runtime.tar.gz`** (created with `--archive work/tsuchi-runtime.tar.gz`) onto the games card root and **reboot** — TsuchiOS auto-installs it during boot and renames the archive to `.installed`.

!!! info "How do I know emulators are ready?"
    Check the **Emulator cores** row in the first-run wizard or open **Apps → Emulator cores** — a green banner confirms **Ready (91 cores)** along with per-system status badges.

---

## Step 3: Add ROMs, BIOS, and Cheats

Put your games card in your PC (or enable **Settings → USB storage**) and drop files into the pre-created folders:

| System | ROM Folder | Common Extensions | Default Core | BIOS Needed? |
|---|---|---|---|---|
| NES / FC | `Roms/FC/` | `.nes` `.zip` | `fceumm` | No |
| SNES / SFC | `Roms/SFC/` | `.sfc` `.smc` `.zip` | `snes9x2005_plus` | No |
| GB / GBC | `Roms/GB/` `Roms/GBC/` | `.gb` `.gbc` `.zip` | `gambatte` | No |
| GBA | `Roms/GBA/` | `.gba` `.zip` | `mgba` | No |
| Genesis / Arcade | `Roms/MD/` `Roms/NEOGEO/` `Roms/FBNEO/` | `.md` `.zip` | `genesis_plus_gx` / `fbneo` | `neogeo.zip` for Neo Geo |
| PlayStation (PS1) | `Roms/PS/` | `.chd` `.pbp` `.cue` `.m3u` | `pcsx_rearmed` | Recommended: `scph5501.bin` in `Bios/` |
| PSP | `Roms/PSP/` | `.iso` `.cso` `.chd` | `ppsspp` | No |
| Nintendo DS | `Roms/NDS/` | `.nds` `.zip` | `melonds` / Drastic | `bios7.bin`, `bios9.bin`, `firmware.bin` in `Bios/` |
| Nintendo 64 | `Roms/N64/` | `.z64` `.n64` `.v64` | `mupen64plus_next` | No |
| Dreamcast / Saturn | `Roms/DREAMCAST/` `Roms/SATURN/` | `.chd` `.gdi` `.cue` | `flycast` / `yabasanshiro` | Saturn: `sega_101.bin` in `Bios/` |

### Time-Saving Built-In Tools

- **Drop BIOS straight into `Bios/` on your games card:** No need to remount read-only TF1. TsuchiOS automatically merges your `Bios/` folder with stock system files at launch. Press **`Y`** inside **Apps → Emulator cores** to see what's missing.
- **Auto-merge multi-disc games:** Drop `Game (Disc 1).chd` and `Game (Disc 2).chd` into `Roms/PS/`, then open **Apps → Multi-disc playlists** and press **`A`** to generate the `.m3u`.
- **Per-game cheats:** Place `<game>.cht` beside the ROM, then press **`X` → Cheats** on that game to toggle individual codes.
- **Unified screenshots & saves:** In-game and launcher screenshots live in `Screenshots/` (viewable in **Apps → Screenshots** and the Web Console on port `8765`); save states live in `Saves/` (manageable in **Apps → Save states**).

---

## 1-Minute Troubleshooting

- **Game won't launch / "no emulator runtime"?**
  Open **Apps → Emulator cores**. If the banner is amber, copy `stock/` (or `tsuchi-runtime.tar.gz`) onto TF1 or TF2 using Step 2 above.
- **PS1 / NDS / Saturn boots to a black screen?**
  Press **`Y`** in **Apps → Emulator cores** to check BIOS status and drop the missing files into `Bios/` on your games card.
- **Added new ROMs but don't see them yet?**
  Open **Apps → Maintenance → Rescan** (or reboot).
