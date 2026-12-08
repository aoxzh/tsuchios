# Roadmap

The checklist we actually edit is
[`docs/muos-gap.md`](https://github.com/aoxzh/tsuchios/blob/main/docs/muos-gap.md)
in the repository (Chinese, one row per muOS feature).
[`docs/settings-parity.md`](https://github.com/aoxzh/tsuchios/blob/main/docs/settings-parity.md)
is the settings and power table, with the file each behaviour was copied from.
This page is the short English version. When they disagree, the repository
files win.

**About 60%** of MustardOS Andromeda, as a handheld you can play on. The main
path (boot, pick a game, play, come back) works. Boot time, A/B updates,
pinyin search, and agent control are ahead of muOS on purpose. We are not
trying to replace those with a slower, more portable stack.

## In this tree

- Letter jump on the game list: **L2 / R2**, grouped by pinyin when you sort by name.
- Recent, favourites, eight collections, three sort orders, play time.
- Per-game core and save-slot preview.
- Themes (colours, background, icon pack, font, sounds) and a theme manager for folders, zips, and a catalog URL you configure.
- Optional scraper, video preview, LAN save sharing on port 8787.
- In-game pause menu (MENU+SELECT) and a static HUD.
- Accessibility: large text, high contrast, reduced motion.
- English UI. PortMaster's bash, Python, and Mali fbdev SDL are in the image. They have not been proven on a panel.

## Still open

These are the gaps worth doing next. Anything that needs a physical H700 to
*know* if it works is listed as such, not as done.

| Gap | Why it is still open |
|---|---|
| Wider maintenance | Apps → 维护 covers a config check, the scan cache, the theme catalog, and a rescan. It does not repair a filesystem or offer the rest of muOS Task Toolkit. |
| A fuller web library | `osctl web` (port 8765) shows status, the last few history lines and collection names, and three safe tasks. It does not browse every ROM or change settings beyond those tasks. |
| Live in-game HUD | Battery and clock cannot ride a static PNG. RetroArch owns the GL screen. `SHOW_MSG` covers volume and brightness only. |
| PortMaster on a real panel | The image has the userspace pieces and an offline qemu test. The unknown is a 64-bit Mali window on `fb0`, plus `uinput`, audio, and the power-button quit path. Do not treat the offline test as a yes. |
| Browse by directory | The library is systems, collections, and recent. There is no “open this folder” browser. The stock file manager appears in Apps only when its binary was copied in. |
| Cheats, netplay, achievements in our UI | They exist inside RetroArch's menu. They are not launcher pages. |
| Syncthing | Save sharing is manual and LAN-only. |
| HDMI, LED colours, sleep Wi-Fi | Implemented from the muOS device tree. Not signed off on hardware. |

## What we will not fake

- No RetroArch, cores, ROMs, or vendor blobs in the repository or the release image.
- No second launcher written against SDL. The framebuffer C program stays the UI.
- A feature is not marked done in `docs/muos-gap.md` because a desktop demo looked right.
