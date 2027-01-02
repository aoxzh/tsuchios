# TsuchiOS 0.5.9

Released 2027-01-02. This release focuses on cutting setup friction so new users don't have to manually install emulators or build 20 folders by hand, alongside closing muOS parity gaps and fixing BIOS, screenshot, and core-counting bugs. Earlier tags (`v0.5.0`–`v0.5.8`) are unchanged.

Verified locally with static ARM64 cross-compilation, the full host test suite (99 tests, including new unit coverage for runtime probing/folder scaffolding, >64 screenshot newest-retention, and BIOS lookup), repository hygiene checks, strict MkDocs builds, and frame-buffer simulator screenshots in both Chinese and English. This build has not been flashed on a physical handheld; physical validation remains focused on the **RG CubeXX**. User guide: <https://aoxzh.github.io/tsuchios/>.

## Downloads

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-0.5.9.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-0.5.9.bosupd` | A/B update package: copy to the games card root and reboot. |
| `tsuchios-rgcubexx-0.5.9-pack.zip` | Launcher binary and UI assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published alongside the release files.

## What's new & fixed

### Zero-friction emulator runtime & card setup
- **One-command runtime extraction & install (`tools/stock/make_runtime.sh`):** Added `--image <stock.img|.img.gz|.img.xz|.zip>` with automatic MBR/GPT partition discovery and read-only auto-mounting (no manual `fdisk` offsets or `mount` commands), plus `--push <host>` (one-command SSH install with automatic `syscard rw/ro` + launcher restart), `--card <mountpoint>` (writes `stock/` + creates all `Roms/`/`Bios/`/`Saves/` folders), and `--archive <out.tar.gz>` (drop-in archive).
- **TF2 drop-in `stock/` runtime & boot auto-import (`play.sh`, `tools/stock/run.sh`, `frontend-session`, `osctl`):** Users can now drop `stock/` directly onto their writable games card (`/mnt/sdcard/stock/`) with zero SSH and zero TF1 remounts, or drop `tsuchi-runtime.tar.gz`/`.zip` onto the card root for automatic installation on boot.
- **First-boot folder auto-scaffold (`frontend-session`, `src/runtime.c`, `osctl runtime init-dirs`):** First boot automatically creates all 19 popular `Roms/<SYSTEM>/` folders plus `Bios/`, `Saves/`, `Screenshots/`, and `Cheats/` (matching muOS's automatic storage layout).
- **Emulator Runtime & Cores Manager (`src/runtime.c`, `src/ui_cores.c`, `SCR_CORES`) & upgraded Setup Wizard (`src/ui_ai.c`):** Replaces the brief core-count toast with a dedicated screen showing runtime readiness, 16 per-system core badges, standalone PPSSPP/Drastic status, one-press folder init (`X`), and direct BIOS check (`Y`). Added an **Emulator cores** row to the first-run setup wizard (`SCR_SETUP`).
- **5-Minute Zero-Friction Quickstart Guide (`site/docs/{zh,en}/quickstart.md`):** Added a plain-language 3-step beginner guide covering flashing, one-shot 91-core setup, ROM/BIOS folder cheat sheet, and 1-minute troubleshooting.

### Bug fixes
- **Writable `/mnt/sdcard/Bios` support (`src/bios.c`, `tools/baseos/System/play.sh`):** Fixed `bios_folder()` stopping at read-only `/mnt/system/stock/deep/retro/system` and ignoring user-added BIOS files on the games card. `play.sh` now merges stock BIOS and `/mnt/sdcard/Bios` into `/tmp/tsuchi-bios` automatically so RetroArch finds user BIOS files without remounting TF1.
- **Unified screenshots & >64 newest retention (`src/shots.c`, `osctl`):** Fixed `shot_list()` dropping newer screenshots when a folder exceeded 64 files in arbitrary `readdir()` order (now retains the 64 newest by mtime), and unified `shots_folder()` / `osctl shot` with RetroArch's `/mnt/sdcard/Screenshots` so in-game screenshots appear in both the launcher and Web Console gallery.
- **Core double-counting fix (`src/data.c`):** Deduplicated core directories by `(st_dev, st_ino)` in `cores_installed_count()` so the `/mnt/vendor -> /mnt/system/stock` symlink no longer double-counts 91 cores as 182.

### Tests & translations
- Synced `lang/en.txt` to **805/805** translated strings (0 missing, 0 stale, 0 format mismatches).
- Added `tools/tests/test-runtime.sh` (`runtime_test.c`) and expanded `shots_test.c` (75-file newest retention) and `bios_test.c`. Host suite now runs **99 tests** including 45-screen QEMU smoke verification.

## Updating from 0.5.8

`.bosupd` updates the rootfs slot only; launcher binaries, translations, and assets live on `/mnt/system`. After applying the OTA, copy `tsuchios-rgcubexx-0.5.9-pack.zip` onto `/mnt/system` (`osctl syscard rw`, copy, `osctl syscard ro`), or flash the full `.img.zip`. Settings, saves, and SSH keys in `/data` are preserved.

## Known limits

- Always-on corner battery/clock HUD still requires a display compositor; on-demand status is provided via `MENU + X` and automatic low-battery OSD toasts.
- PortMaster on the Apps page checks that bash, Python, and SDL2 are present, without installing or launching ports yet.
- RetroArch, cores, BIOS, cheats, and ROMs are not included in this release; see the [5-Minute Quickstart](https://aoxzh.github.io/tsuchios/quickstart/) for one-command extraction.
- This release has not been flashed on a physical handheld. Physical testing of 0.5.7–0.5.9 changes and H700 models outside the RG CubeXX is still pending.
