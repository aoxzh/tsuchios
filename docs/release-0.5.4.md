# TsuchiOS 0.5.4

Released 2026-12-29. This release focuses on launcher UI polish verified across rendered 720×720 frames, fixing bugs uncovered through full-screen simulation and static analysis, and rewriting the documentation for readability. Earlier tags (`v0.5.0`–`v0.5.3`) are unchanged.

Verified locally with static ARM64 cross-compilation, QEMU user-mode emulation across all 38 registered screens, the host test suite, repository hygiene checks, and strict MkDocs builds. This note does not claim a physical card flash. User guide: <https://aoxzh.github.io/tsuchios/>.

## Downloads

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-0.5.4.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-0.5.4.bosupd` | A/B update package: copy to the games card root and reboot. |
| `tsuchios-rgcubexx-0.5.4-pack.zip` | Launcher binary and UI assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published alongside the release files.

## UI & visual polish

- **Unified handheld keycap footers.** Every launcher screen (including Settings, About, SSH, Themes, Maintenance, Search, Game options, Game details, Quick menu, Switcher, Folder browser, Bluetooth, Screenshots, Hidden, and Library check) now uses consistent rounded button-cap hints instead of mixed plain-text footers.
- **No more blank grey tiles when icons are missing.** Added tinted rounded monogram badges (`ui_sys_badge`) for consoles without PNG icons on the home rail and Systems grid, plus a Classic-pack fallback (`sm_recent.png` → `ap_clock.png`) so the Recent tile never renders as an empty box.
- **Layout & overlap fixes across screens:**
  - Fixed the home rail divider line being clipped on the left half by list background restoration.
  - Fixed `"★ Favorite"` colliding with `"Played N×"` on the cover panel in English mode.
  - Redesigned the **About** page into a balanced two-card layout matching the Play time card, and fixed `"SSH: root@Not connected"` when offline.
  - Fixed first-row overlap with subtitles on **SSH**, **Themes**, **Game options**, **Bluetooth**, **Wi-Fi**, **Books**, and **AI control**.
  - Fixed **Maintenance** (`SCR_TASKS`) overflowing its layout into a scrollable 6-row window with a scrollbar and dedicated Progress card.
  - Fixed **Settings** rendering an orphaned section header at the bottom edge of the viewport, and fixed L/R section jumps skipping hidden settings cleanly.
  - Fixed **Game details** splitting English words mid-word when wrapping descriptions.
  - Fixed **Theme manager** displaying Chinese theme names and mismatched footer labels (`Apps`/`Folder` → `Apply`/`Online catalog`) in English mode.
  - **Game switcher** now falls back to box art when a recent game has no save-state screenshot yet.
  - Polished the **Apps** grid with an accent underline, library count pill, cleaner single-ring selection glow, and higher-contrast AI banner subtitle.

## Bug fixes

- **`--screen` dispatch (`src/main.c`).** All 38 registered screens now route through `screen_from_name()` / `ui_open_screen()` instead of silently falling back to `SCR_APPS` for 11 screens (`bt`, `books`, `reader`, `tasks`, `browse`, `pmcheck`, `bios`, `added`, `shots`, `hidden`, `library`, and `about`). `test-screens-smoke.sh` now also verifies that distinct screens produce distinct frames.
- **Translation-before-truncation (`src/ui_draw.c`).** `ui_fit_text()` now translates strings before measuring and slicing, preventing English truncation (especially in 115% large-text mode) from falling back to broken Chinese prefixes.
- **Async cover queue (`src/gfx.c`).** Protected `card_pending` under `card_mtx`, expanded the ready buffer, and prioritized newest requests so fast scrolling no longer leaves covers stuck pending; missing icons are now cached instead of retrying the SD card at 60 Hz.
- **Safety & robustness:**
  - `src/webdash.c`: guarded `webdash_status()` with a bounded `sb_cat()` helper to eliminate signed-to-unsigned `cap - o` underflow on small buffers.
  - `src/themepack.c`: switched cleanup commands to `shell_quote()` and fixed escaped-backslash quote parsing (`\\"`) in `cobj_end()`.
  - `src/bt.c`: zero-initialized device arrays, guarded `bt_sel` bounds across worker threads, and skipped spawning `bluetoothctl` under `TSUCHI_NO_HW`.
  - `src/wifi.c`: fixed dead array-address null check (`a->config[0]`).
  - `src/saveshare.c`: clamped `snprintf` offsets and removed a duplicated English heading.
  - `src/ui.c`: added `/sys/class/power_supply/battery/capacity` fallback, fixed Quick menu auto-save detection (slot 10), clamped day-of-month when changing year/month on the Date & time screen, JSON-escaped `wifi_ssid` in launcher state output, and clamped brightness to `0..100`.
  - `src/ui_ssh.c`: refreshed SSH status immediately after changing the password so the default-password warning clears right away.
  - `src/ui_books.c`: guarded empty reader page count (`1 / 1` instead of `1 / 0`).

## Documentation

- Rewrote `README.md`, `README.zh-CN.md`, and the main MkDocs user guide pages (both English and Simplified Chinese) for clearer, more natural phrasing.
- Fixed a duplicated heading (`## 安全与隐私## 安全与隐私`) in `README.zh-CN.md`, updated the MCP tool count (`81`), refreshed the Settings and SSH screenshots, and condensed per-game RetroArch `osctl` overrides into a single reference table.

## Updating from 0.5.3

`.bosupd` updates the rootfs slot only; launcher binaries, translations, and assets live on `/mnt/system`. After applying the OTA, copy `tsuchios-rgcubexx-0.5.4-pack.zip` onto `/mnt/system` (`osctl syscard rw`, copy, `osctl syscard ro`), or flash the full `.img.zip`. Settings, saves, and SSH keys in `/data` are preserved.

## Known limits

- No live in-game battery or clock HUD.
- PortMaster on the Apps page checks that bash, Python, and SDL2 are present, without installing or launching ports yet.
- RetroArch, cores, BIOS, cheats, and ROMs are not included in this release.
- Physical-panel validation of 0.5.4 changes is still pending.
