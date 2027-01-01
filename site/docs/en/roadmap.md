# Roadmap

The live engineering checklists are maintained directly in the repository:
[`docs/muos-gap.md`](https://github.com/aoxzh/tsuchios/blob/main/docs/muos-gap.md) tracks feature parity against MustardOS (in Chinese), and [`docs/settings-parity.md`](https://github.com/aoxzh/tsuchios/blob/main/docs/settings-parity.md) maps every setting and power behavior to its implementation. This page is a high-level summary; if anything differs, the repo files are the source of truth.

As an everyday retro handheld OS, TsuchiOS covers roughly **60%** of MustardOS Andromeda's breadth, with the entire core loop (boot → browse → play → suspend/resume) solid. At the same time, it intentionally pushes ahead in a few areas — two-second boot, A/B rollback updates, native pinyin search/jumping, and first-class AI-agent control — without trading those away for heavier layers.

## What's already built

- **Fast browsing & search:** `L2`/`R2` letter jump (`osctl ui letter M`, Chinese grouped by pinyin), Recent history, Favorites, up to 8 custom collections, three sort modes, and play-time tracking.
- **Per-game control:** scrollable **Game Options** (`X`) with per-game core override, `.cht` **Cheats** toggle screen (`SCR_CHEATS`), CPU performance mode, aspect ratio, integer scaling, bilinear filter, rewind, auto save/resume, threaded video, save-state previews, hide/unhide (`Game options → Hide` / `Apps → Hidden`), and optional boot-to-last-game (`Settings → Games → Boot to last game`).
- **Library tools:** folder browser (`Apps → Folder`), optional two-level subfolder scanning (`scan_nested`), Library Check (`Apps → Library check`) for duplicate titles, missing playlist tracks, and stale entries, a multi-disc `.m3u` helper (`Apps → Multi-disc playlists`), a save-state manager with preview/delete/restore, and a random picker for all / unplayed / least-played games.
- **Visuals & accessibility:** full theme system (colors, backgrounds, 4 icon packs, fonts, sounds, folder/zip/catalog import), English & Chinese UI, 115% large text, high contrast, and reduced motion.
- **RetroAchievements, LAN Netplay & in-game safety:** native **Settings → Games → RetroAchievements** (`cheevos.conf`, mode `0600`, `osctl cheevos`) and **LAN Netplay** (`netplay.conf`, Host `-H` / Client `-C`, `osctl netplay`), `MENU + X` live in-game clock/battery/temperature OSD toast, automatic low-battery alerts + critical (`<= 5%`) auto-save, and safe auto-save before sleep.
- **Utilities & LAN tools:** optional metadata scraper, video previews, LAN save sharing (`:8787`), redesigned bilingual LAN Web Console (`:8765` with KPI cards, system ROM bar chart, playtime leaderboard, screenshots gallery, `/library` browser, and safe read-only APIs), and the in-game pause menu (`MENU + SELECT`) with static HUD.
- **PortMaster runtime prep:** bash, Python, and Mali fbdev SDL2 are bundled in the image and smoke-tested under QEMU (physical-screen validation still pending).

## Open gaps

Items that require real H700 hardware to confirm are explicitly marked as needing hardware testing rather than called finished.

| Area | Current status |
|---|---|
| **Expanded maintenance tasks** | **Apps → Maintenance** handles config checks, scan/catalog cache cleanup, free space, history clearing, settings backup, and rescanning. It does not yet include filesystem repair or the full muOS Task Toolkit. |
| **Write actions in Web Console** | The `:8765` Web Console provides KPI status cards, per-system ROM charts, playtime, screenshots gallery, `/library` browsing, and safe maintenance tasks. Launching games and destructive/backup tasks remain disabled over HTTP by design. |
| **Always-on in-game HUD** | Live clock/battery/temperature is available on demand via `MENU + X` and automatic low-battery OSD toasts via `SHOW_MSG`; a persistent live corner overlay still requires a display compositor. |
| **PortMaster on real hardware** | Userspace components pass offline QEMU checks, but 64-bit Mali `fb0` rendering, `uinput`, audio, and power-button exit still need verification on a physical CubeXX. |
| **Automatic save sync (Syncthing)** | Save transfer is currently manual over LAN (`:8787`). |
| **HDMI, RGB LED colors, Wi-Fi after sleep** | Implemented following muOS's H700 device-tree paths; awaiting final physical hardware sign-off. |

## Project boundaries

- **No proprietary redistribution:** RetroArch, cores, BIOS, ROMs, and vendor blobs are never committed to the repo or bundled in release images.
- **Framebuffer-first launcher:** TsuchiOS will keep its lightweight static C launcher rather than rewriting the UI on top of SDL.
- **Honest status tracking:** Nothing gets checked off in `docs/muos-gap.md` until it is genuinely verified.
