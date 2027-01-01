# TsuchiOS 0.5.6

Released 2027-01-01. This release significantly closes the feature gap against peer H700 custom firmwares (muOS, Knulli, OnionOS, MinUI): it brings per-game performance and display tuning directly into the Game Options UI, adds native RetroAchievements, per-game RetroArch `.cht` cheat toggles, LAN Netplay (`-H` Host / `-C` Client), live in-game clock/battery/temperature OSD and low-battery auto-save protection, and a redesigned bilingual Web Console. Earlier tags (`v0.5.0`–`v0.5.5`) are unchanged.

Verified locally with static ARM64 cross-compilation, rendered UI verification across new English and Chinese screens, the full host test suite (94/94 tests passing across all 41 registered screens), repository hygiene checks, and strict MkDocs builds. Physical hardware validation remains focused on the **RG CubeXX**; on-device verification of 0.5.6 features and other H700 models is still pending. User guide: <https://aoxzh.github.io/tsuchios/>.

## Downloads

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-0.5.6.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-0.5.6.bosupd` | A/B update package: copy to the games card root and reboot. |
| `tsuchios-rgcubexx-0.5.6-pack.zip` | Launcher binary and UI assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published alongside the release files.

## What's new

### Per-game tuning & Cheat toggle UI
- **Scrollable Game Options (`SCR_GAMEOPTS`, `src/ui.c`):** Pressing `X` on any game now exposes per-game **CPU mode** (`gov`), **Aspect ratio** (`aspect`), **Integer scale** (`iscale`), **Bilinear filter** (`vsmooth`), **Rewind** (`rewind`), **Auto save / resume** (`asave`), and **Threaded video** (`vthread`) directly on the handheld, sharing the exact same `<config>/game-*.txt` files read by `play.sh` and `osctl`. Active overrides are highlighted and summarized in the header.
- **Per-game `.cht` cheat toggles (`src/cheats.c`, `src/ui_cheats.c`, `SCR_CHEATS`):** Parses and atomically updates RetroArch `<rom>.cht` sidecar files right from **Game options → Cheats**, with checkboxes, hex code previews, `A` toggle, and `X` disable-all. When any cheat is enabled, `play.sh` stages the `.cht` file into `/tmp/tsuchi-cheats/` and enables `apply_cheats_after_load = "true"` in RetroArch.

### Native RetroAchievements & LAN Netplay
- **RetroAchievements (`src/cheevos.c`, `src/ui_cheevos.c`, `SCR_CHEEVOS`):** Dedicated **Settings → Games → RetroAchievements** screen (reusing the on-screen keyboard for username and password) plus `osctl cheevos status|on|off|hardcore|user|pass`. Credentials are stored with mode `0600` in `<config>/cheevos.conf`, sanitized against config injection, never logged, and applied via a transient `0600` RetroArch override config on launch.
- **LAN Netplay (`src/netplay.c`, `src/ui_netplay.c`, `SCR_NETPLAY`):** Dedicated **Settings → Games → LAN Netplay** screen (Host / Client / Off, host IP, port, nickname, delay frames, spectator mode) plus `osctl netplay`. `play.sh` automatically passes `-H --port <p> --nick <n>` (Host) or `-C <ip> --port <p> --nick <n>` (Client) alongside `/tmp/tsuchi-netplay.cfg` to RetroArch.
- Also fixed a bug where pressing `B` to cancel the SSH password on-screen keyboard returned to **Network** instead of **SSH**.

### In-game status OSD & save protection (`src/power.c`)
- **On-demand live status toast (`MENU + X`):** Displays current clock (respecting 12/24h setting), live battery percentage & charging status, and SoC temperature right over running RetroArch games via `SHOW_MSG`.
- **Automatic low-battery warning & critical auto-save:** Polls battery every 30 seconds in-game (when discharging), displaying a warning + haptic pulse at or below the configured low-battery threshold (default 15%), and triggering an urgent warning + `SAVE_STATE` + `SAVE_FILES` at `<= 5%`.
- **Safe sleep & timed power-off auto-save:** When `auto_save` is enabled, entering sleep/lid-sleep in-game sends `SAVE_STATE` + `SAVE_FILES` before pausing; timed `off_after_sleep` power-off flushes SRAM and quits RetroArch cleanly before powering down.

### Enhanced LAN Web Console (`src/webdash.c`)
- Redesigned `GET /` into a responsive dark-theme bilingual dashboard featuring KPI cards (device model, battery & clock, ROM/cheat counts, RetroAchievements & Netplay status), an interactive per-system ROM distribution bar chart linking into `/library`, a Most Played leaderboard, a live **Screenshots Gallery**, Maintenance buttons, and a collapsible raw JSON drawer.
- Added safe read-only endpoints: `GET /api/device`, `GET /api/cheevos` (password redacted), `GET /api/netplay`, and `GET /api/shot-file?name=...` (strictly restricted to image files inside the screenshots folder with `O_NOFOLLOW` and path-traversal rejection).

### Tests & translations
- Synced `lang/en.txt` to **758/758** translated strings (0 missing, 0 stale).
- Added `tools/tests/test-cheevos.sh`, `tools/tests/test-netplay.sh`, expanded `tools/tests/test-cheats.sh` and `tools/tests/test-webdash.sh` — **94/94** host tests passing.

## Updating from 0.5.5

`.bosupd` updates the rootfs slot only; launcher binaries, translations, and assets live on `/mnt/system`. After applying the OTA, copy `tsuchios-rgcubexx-0.5.6-pack.zip` onto `/mnt/system` (`osctl syscard rw`, copy, `osctl syscard ro`), or flash the full `.img.zip`. Settings, saves, and SSH keys in `/data` are preserved.

## Known limits

- Always-on corner battery/clock HUD still requires a display compositor; on-demand status is provided via `MENU + X` and automatic low-battery OSD toasts.
- PortMaster on the Apps page checks that bash, Python, and SDL2 are present, without installing or launching ports yet.
- RetroArch, cores, BIOS, cheats, and ROMs are not included in this release.
- Physical hardware testing of 0.5.6 features and H700 models outside the RG CubeXX is still pending.
