# TsuchiOS 0.5.8

Released 2027-01-02. This is a targeted stability, correctness, and UI bug-fix release on top of 0.5.7. Earlier tags (`v0.5.0`–`v0.5.7`) are unchanged.

Verified with static ARM64 cross-compilation, the full host test suite (98 tests, including new regression coverage for large save directories, multi-disc parsing, >512-game picking, and web console endpoints), repository hygiene checks, strict MkDocs builds, and frame-buffer simulator rendering in both Chinese and English. This release has not been flashed on a physical handheld; physical validation remains focused on the **RG CubeXX**. User guide: <https://aoxzh.github.io/tsuchios/>.

## Downloads

| File | Purpose |
|---|---|
| `tsuchios-rgcubexx-0.5.8.img.zip` | Full disk image for the system card (TF1). Flash once; includes the OS, launcher, and HUD. |
| `tsuchios-rgcubexx-0.5.8.bosupd` | A/B update package: copy to the games card root and reboot. |
| `tsuchios-rgcubexx-0.5.8-pack.zip` | Launcher binary and UI assets only, for updating an existing card without reflashing. |

`SHA256SUMS.txt` is published alongside the release files.

## What's fixed

### Core scan, save scanner, and multi-disc playlists
- **Save directory 64-file cutoff (`src/savescan.c`):** `saves_for_stem()` previously stopped reading `/mnt/sdcard/Saves` after the first 64 directory entries regardless of filename, hiding save states for games once the folder held more than a dozen titles. Matching is now filtered directly during `readdir()`. Also prevents `.state10` from colliding with slot `10` (`.state.auto`).
- **Playlist hash-table hang (`src/data.c`):** `hide_playlist_members()` capped its open-addressed hash table at 8,192 slots; folders with ≥8,192 playlist references filled the table completely and looped forever. The table now grows dynamically up to 1M slots, deduplicates repeated references, and falls back safely on OOM.
- **Multi-disc `.m3u` parser & scan cap (`src/m3u.c`, `src/ui_m3u.c`):**
  - Fixed a UTF-8 bounds off-by-one in `disc_parse()`, fixed the Traditional `盤` byte check, added prefix Chinese markers (`盘N` / `碟N` / `盤N`), and stripped opening `[`, `(`, and full-width `（` brackets cleanly (`Game [Disc 1]` no longer writes `Game [.m3u`).
  - Staging groups now grow dynamically before filtering `ndisc >= 2`, so single-disc files can no longer starve real multi-disc sets.
  - Writing a `.m3u` now invalidates `index.cache` and keeps the list cursor in place; pressing **B** restores the Apps list if opened directly.

### Random picker & save-state manager UI
- **Random picker cap & cover overlap (`src/pick.c`, `src/ui_pick.c`):**
  - Replaced the fixed 512-game array in `pick_choose()` with O(1)-memory reservoir sampling and a 32-bit hash mixer so libraries with >512 games are sampled uniformly and least-played mode never misses games past index 512.
  - Expanded the picker card container so 300×340 cover art no longer overlaps the game title/system line or overflows the frame, moved `ids[MAX_GAMES]` off the stack, added play-history metadata below the title, and avoided back-to-back repeats on **X** reroll.
- **Save-state manager (`src/ui_savemgr.c`, `src/ui.c`):**
  - Opening Save Manager from Apps now tracks the currently highlighted Home game instead of reusing a stale `opt_game`.
  - Save sizes under 1 MB now render as KB/B instead of `0.0 MB` in both Save Manager and Game Options.
  - Returning to Game Options after deleting or restoring a slot immediately refreshes the slot list and preview thumbnail; added missing `opt_game` bounds guards and freed thumbnails on launch.

### Web console & compiler hygiene
- **Web Console (`src/webdash.c`):**
  - Fixed Most Played durations always showing `0m` (dashboard JS read `x.seconds` while `/api/status` emits `secs`).
  - Fixed missing NUL terminator in `/api/overrides` path construction (`memcpy` of 15 bytes without `\0`).
  - Fixed JSON comma placement when rows are skipped in `/api/dupes` and `/api/missing`, and looped `read()` in `/api/shot-file` to handle short reads / `EINTR`.
- **Clean strict warnings (`src/data.c`, `src/gfx.c`, `src/ui_netplay.c`):** Resolved remaining `-Wsign-compare`, `-Wmissing-field-initializers`, `-Wtype-limits`, and `-Wformat-truncation` warnings.

## Updating from 0.5.7

`.bosupd` updates the rootfs slot only; launcher binaries, translations, and assets live on `/mnt/system`. After applying the OTA, copy `tsuchios-rgcubexx-0.5.8-pack.zip` onto `/mnt/system` (`osctl syscard rw`, copy, `osctl syscard ro`), or flash the full `.img.zip`. Settings, saves, and SSH keys in `/data` are preserved.

## Known limits

- Always-on corner battery/clock HUD still requires a display compositor; on-demand status is provided via `MENU + X` and automatic low-battery OSD toasts.
- PortMaster on the Apps page checks that bash, Python, and SDL2 are present, without installing or launching ports yet.
- RetroArch, cores, BIOS, cheats, and ROMs are not included in this release.
- This release has not been flashed on a physical handheld. Physical testing of 0.5.7/0.5.8 changes and H700 models outside the RG CubeXX is still pending.
