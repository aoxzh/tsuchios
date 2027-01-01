# TsuchiOS 0.5.7

Released 2027-01-01. This release lands the next performance and handheld-UX round on top of 0.5.6: faster library sort, playlist collapse, scan-cache load, and search, plus a save-state manager, a multi-disc `.m3u` helper, and a random / unplayed / least-played picker. Earlier tags (`v0.5.0`–`v0.5.6`) are unchanged.

Verified locally with static ARM64 cross-compilation, an ARM64 QEMU VM pass (34/34 checks, including `saves copy` / `saves delete` / `playlist` / `playlist make` and live launcher UI cycling), ASan/UBSan/LeakSanitizer with a virtual framebuffer (0 sanitizer, leak, or fd-leak reports), the full host test suite, repository hygiene checks, and strict MkDocs builds. A 3,750-game library cold start measured about 90 ms on x86 and 115 ms under ASan. Physical hardware validation remains focused on the **RG CubeXX**; this build has not been flashed on a physical handheld. User guide: <https://aoxzh.github.io/tsuchios/>.

## Downloads

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-0.5.7.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-0.5.7.bosupd` | A/B update package: copy to the games card root and reboot. |
| `tsuchios-rgcubexx-0.5.7-pack.zip` | Launcher binary and UI assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published alongside the release files.

## What's new

### Performance
- **Name-sort prefold (`src/alpha.c`, `src/data.c`):** Name order now folds each title once, then compares the cached pinyin keys. Host measurement: 4000 titles 6.65 ms → 0.93 ms; `test-perf` 2500 titles 2.98 ms → 0.19 ms.
- **Hashed playlist hide (`src/data.c`):** Multi-disc collapse looks up referenced basenames in a hash set instead of scanning every playlist row for every file. Host measurement: 2048 files × 800 refs × 50 repeats 237 ms → 3.5 ms; `test-perf` 31.78 ms → 0.55 ms.
- **Single-read scan cache (`src/data.c`):** `index.cache` is read into memory once and parsed from that buffer, avoiding thousands of tiny `fread` calls on a warm boot.
- **Search fast-path (`src/ui.c`):** Search reuses one hit buffer and skips a title whose pinyin and letters cannot contain the first query byte.

### Save-state manager, multi-disc playlists, and picker
- **Save-state manager (`src/savemgr.c`, `src/ui_savemgr.c`, `SCR_SAVEMGR`):** Apps → 存档管理, Game options → 存档 → A, or `osctl ui screen savemgr`. Lists RetroArch slots with thumbnail, size, and time. **A** launches from that slot, **X** deletes the slot and its thumbnail after confirm, **Y** copies the selected slot onto slot 0. SRAM is never touched. CLI: `osctl saves <rom>`, `osctl saves delete <rom> <slot>`, `osctl saves copy <rom> <from> <to>`.
- **Multi-disc `.m3u` helper (`src/m3u.c`, `src/ui_m3u.c`, `SCR_PLAYLIST`):** Apps → 多碟列表 or `osctl ui screen playlist` finds Disc 1 / Disc 2 sets that have no `.m3u` yet. **A** writes the playlist and does not delete disc files. CLI: `osctl playlist`, `osctl playlist make <folder> <stem>`.
- **Random picker (`src/pick.c`, `src/ui_pick.c`, `SCR_PICK`):** Apps → 随机挑选 or `osctl ui screen pick`. **L/R** switches All / Unplayed / Least played, **X** rerolls, **A** launches. Hidden games are skipped.

### Tests & translations
- Synced `lang/en.txt` to **790/790** translated strings (0 missing, 0 stale).
- Added `tools/tests/test-perf.sh`, `test-savemgr.sh`, `test-m3u.sh`, and `test-pick.sh`. Host suite and qemu screen smoke cover the 44 registered screens.

## Updating from 0.5.6

`.bosupd` updates the rootfs slot only; launcher binaries, translations, and assets live on `/mnt/system`. After applying the OTA, copy `tsuchios-rgcubexx-0.5.7-pack.zip` onto `/mnt/system` (`osctl syscard rw`, copy, `osctl syscard ro`), or flash the full `.img.zip`. Settings, saves, and SSH keys in `/data` are preserved.

## Known limits

- Always-on corner battery/clock HUD still requires a display compositor; on-demand status is provided via `MENU + X` and automatic low-battery OSD toasts.
- PortMaster on the Apps page checks that bash, Python, and SDL2 are present, without installing or launching ports yet.
- RetroArch, cores, BIOS, cheats, and ROMs are not included in this release.
- This release has not been flashed on a physical handheld. Physical testing of 0.5.7 features and H700 models outside the RG CubeXX is still pending.
